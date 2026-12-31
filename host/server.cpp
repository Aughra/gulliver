// Copyright (C) 2026 Cydral Technology (cydraltechnology@gmail.com)
// License: Boost Software License   See LICENSE.txt for the full license.

/*
    Les routes du serveur HTTPS local :

        /                         l'application web (fichiers du dossier web)
        /docs/                    la documentation interactive de l'interface
        /openapi.json             sa description OpenAPI
        /v1/models                interface compatible OpenAI
        /v1/chat/completions
        /v1/completions
        /v1/embeddings
        /gulliver/v1/...           l'interface de l'application web

    Une version personnelle : le service n'écoute que sur 127.0.0.1, et toute requête qu'il
    reçoit peut tout faire, l'application web changeant les réglages, les modèles et
    l'installation.  Il ne demande plus
    de jeton d'administration, et ne vérifie plus les en-têtes Host et Origin (un choix du
    propriétaire de ce fork, qui sait qu'un site web ouvert dans le navigateur pourrait alors
    piloter le service).
*/


#include <httplib.h>
#include <sqlite3.h>
#include <zlib.h>

#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <functional>
#include <memory>
#include <ctime>
#include <cmath>
#include <condition_variable>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <thread>

#include <arpa/inet.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <unistd.h>
#include <fstream>
#include <cstdio>
#include <mutex>
#include <optional>
#include <set>

#include "../common/engine_api.h"
#include "../common/log.h"
#include "../common/platform.h"
#include "../common/text_safe.h"
#include "../common/system_info.h"
#include "../common/version.h"
#include "accounts.h"
#include "mailer.h"
#include "office_file.h"
#include "carnet.h"
#include "certificates.h"
#include "thermal.h"
#include "crypto.h"
#include "http_fetch.h"
#include "hub.h"
#include "rag_engine.h"
#include "doc_extract.h"
#include "pdf_render.h"
#include "highlight.h"
#include "markdown.h"
#include "content_guard.h"
#include "spotlight.h"
#include "summary.h"
#include "titles.h"
#include "memory.h"
#include "agent_tools.h"
#include "text_search.h"
#include "model_assess.h"
#include "prompt.h"
#include "pseudalis.h"
#include "relay.h"
#include "service.h"
#include "campaigns.h"
#include "web_access.h"

namespace gulliver
{

    namespace
    {
        // Corps des routes JSON ; un modèle est envoyé à sa propre route, sans cette limite.
        const uint64_t max_json_body = 64u << 20;
        // Les valeurs d'un corps, chacune occupant une centaine d'octets une fois lue : plus que les
        // 300 000 tokens qu'une requête d'embeddings peut lister.
        const size_t max_body_values = size_t(1) << 19;
        /*
            Les corps au-delà de large_body sont lus pour max_large_bodies requêtes à la fois : un
            corps de 64 Mo, gardé et analysé par chacun des 64 threads du serveur, prendrait plus de
            mémoire que l'ordinateur n'en a.  Le compte est pris avant la lecture du corps, par le
            thread qui le lit (holding_large_body), et rendu une fois la réponse écrite ou
            abandonnée, réponse en flux comprise : la requête garde son texte en mémoire jusque-là
            (give_back_after_answer()).
        */
        const uint64_t large_body = 8u << 20;
        const int max_large_bodies = 4;
        std::atomic<int> large_bodies{0};
        thread_local bool holding_large_body = false;
        /*
            Les valeurs des documents construits et gardés à la fois, chacune occupant une centaine
            d'octets quelle que soit sa longueur dans le texte : un corps d'un mégaoctet de petites
            valeurs en construit quelque 60 Mo, que les threads du serveur ensemble multiplieraient.
            Un corps réserve les valeurs que son texte peut contenir avant d'être analysé
            (parse_body()), et les rend une fois son document libéré, par le même thread
            (holding_values).
        */
        const size_t max_held_values = 4 * (max_body_values + 1);
        std::atomic<size_t> held_values{0};
        thread_local size_t holding_values = 0;
        // Les événements d'une réponse en flux qui attendent un client lisant bien plus lentement que le moteur
        // n'écrit.
        const size_t max_backlog = 16384;

        const char* const upload_route = "/gulliver/v1/models/upload";
        // Les documents du Mac (documents_dir()), envoyés dans leurs propres octets à cette route.
        const char* const documents_route = "/gulliver/v1/documents";
        const uint64_t max_document_bytes = 512ull << 20;

        void send_json(httplib::Response& res, int status, const json& j)
        {
            res.status = status;
            res.set_content(j.dump(), "application/json; charset=utf-8");
        }

        // Le corps d'erreur de l'interface OpenAI, param nommant le membre de la requête qu'elle concerne.
        void send_error(httplib::Response& res, int status, const std::string& type, const std::string& message,
            const std::string& code = std::string(), const std::string& param = std::string())
        {
            json e = json::object();
            json inner = json::object();
            inner["message"] = message;
            inner["type"] = type;
            inner["param"] = param.empty() ? json() : json(param);
            inner["code"] = code.empty() ? json() : json(code);
            e["error"] = inner;
            send_json(res, status, e);
        }

        // Un profil rendu à la page : son id, son nom et ses dates ; son adresse mail pour lui-même et
        // pour l'administrateur seulement (with_email).
        json profile_json(const profile& p, bool with_email = false)
        {
            json o = json::object();
            o["id"] = p.id;
            o["name"] = p.name;
            o["created"] = static_cast<long long>(p.created);
            o["last_used"] = static_cast<long long>(p.last_used);
            o["admin"] = p.admin;
            o["has_password"] = !p.password.empty();
            o["has_email"] = !p.email.empty();
            if (with_email) o["email"] = p.email;
            return o;
        }

        // Un index nommé rendu à la page.
        json index_json(const index_record& r)
        {
            json o = json::object();
            o["id"] = r.id;
            o["name"] = r.name;
            o["embed_model"] = r.embed_model;
            o["passage_chars"] = static_cast<long long>(r.passage_chars);
            o["overlap_chars"] = static_cast<long long>(r.overlap_chars);
            o["created"] = static_cast<long long>(r.created);
            o["active"] = r.active;
            return o;
        }

        // Les métadonnées d'une image rendues à la page (sans les octets, qui se lisent par /blob et /thumb).
        json image_json(const image_record& r)
        {
            json o = json::object();
            o["id"] = r.id;
            o["owner"] = r.owner;
            o["name"] = r.name;
            o["type"] = r.type;
            o["size"] = static_cast<long long>(r.size);
            o["width"] = static_cast<long long>(r.width);
            o["height"] = static_cast<long long>(r.height);
            o["added"] = static_cast<long long>(r.added);
            o["bytes"] = static_cast<long long>(r.blob_bytes + r.thumb_bytes);
            return o;
        }

        // Un passage (chunk) rendu à la page : ses champs, et son vecteur en base64 (vide si absent).
        json chunk_json(const chunk_record& c)
        {
            json o = json::object();
            o["id"] = c.id;
            o["owner"] = c.owner;
            o["doc"] = c.doc;
            o["ordinal"] = static_cast<long long>(c.ordinal);
            o["name"] = c.name;
            o["where"] = c.where;
            o["start"] = static_cast<long long>(c.start);
            o["end"] = static_cast<long long>(c.end);
            o["text"] = c.text;
            o["model"] = c.model;
            o["vector"] = c.vector.empty() ? std::string()
                : base64_encode(std::string(c.vector.begin(), c.vector.end()));
            return o;
        }

        // Un passage lu d'un objet JSON du corps : le vecteur arrive en base64.
        chunk_record chunk_of_json(const json& j)
        {
            chunk_record c;
            c.id = j.contains("id") ? j["id"].as_string() : std::string();
            c.owner = j.contains("owner") ? j["owner"].as_string() : std::string();
            c.doc = j.contains("doc") ? j["doc"].as_string() : std::string();
            c.ordinal = j.contains("ordinal") ? j["ordinal"].as_int(0) : 0;
            c.name = j.contains("name") ? j["name"].as_string() : std::string();
            c.where = j.contains("where") ? j["where"].as_string() : std::string();
            c.start = j.contains("start") ? j["start"].as_int(0) : 0;
            c.end = j.contains("end") ? j["end"].as_int(0) : 0;
            c.text = j.contains("text") ? j["text"].as_string() : std::string();
            c.model = j.contains("model") ? j["model"].as_string() : std::string();
            if (j.contains("vector") && !j["vector"].as_string().empty())
            {
                const std::string bytes = base64_decode(j["vector"].as_string());
                c.vector.assign(bytes.begin(), bytes.end());
            }
            return c;
        }

        // Le nom d'un profil pris dans un corps de requête : coupé de ses espaces de bord, de 1 à 80
        // caractères.  Renvoie une chaîne vide quand il manque ou qu'il est hors bornes.
        std::string profile_name_of(const json& body)
        {
            if (!body.contains("name")) return std::string();
            std::string name = body["name"].as_string();
            const auto not_space = [](unsigned char c) { return !std::isspace(c); };
            name.erase(name.begin(), std::find_if(name.begin(), name.end(), not_space));
            name.erase(std::find_if(name.rbegin(), name.rend(), not_space).base(), name.end());
            if (name.empty() || name.size() > 80) return std::string();
            return name;
        }

        /*
            Les comptes (fork pour macOS, 2026-11-22, host/accounts.h).  Depuis le 2026-11-23, on se
            connecte par son adresse mail et son mot de passe (/gulliver/v1/login), puis par le code à
            8 chiffres reçu par mail (/gulliver/v1/login/code) ; un mot de passe oublié, ou le premier,
            se choisit par le lien d'un mail (/gulliver/v1/password/forgot, puis /password/reset).
            Une session est ouverte par /login/code ou /password/reset ; la page envoie son
            jeton dans l'en-tête X-Gulliver-Session (pas de cookie : la passerelle de Cloudflare les
            retire).  Une session non servie depuis 30 jours expire.  Une requête venue par la
            passerelle porte X-Gulliver-Remote: 1, que la passerelle pose elle-même : la création du
            premier mot de passe et la gestion des comptes lui sont refusées.
        */
        constexpr int64_t session_idle = 30LL * 24 * 3600;
        login_throttle throttle;

        bool is_remote(const httplib::Request& req)
        {
            return req.get_header_value("X-Gulliver-Remote") == "1";
        }

        /*
            Les appareils de la maison restent reconnus (demande de l'humain, 2026-12-01 : « un appareil connu est
            reconnu une fois pour toutes ») : leur session dure un an sans servir, celles ouvertes par la passerelle
            de Cloudflare 30 jours.  Les jetons ne passent pas d'une adresse à l'autre (chaque page garde le sien).
        */
        constexpr int64_t home_session_idle = 365LL * 24 * 3600;

        // Le profil de la session de la requête, ou false sans session valable.
        bool session_of(service& svc, const httplib::Request& req, profile& out)
        {
            const std::string token = req.get_header_value("X-Gulliver-Session");
            if (token.size() != 64) return false;
            const std::string id = svc.db().session_profile(session_key(token), now_unix(),
                is_remote(req) ? session_idle : home_session_idle);
            return !id.empty() && svc.db().find_profile(id, out);
        }

        /*
            TEMPORAIRE (demande de l'humain, 2026-12-14 : « enlever : on le remettera plus tard ») : la connexion
            est suspendue partout, Internet compris.  La page ne montre plus l'écran de connexion : elle demande
            à /login, avec {open: true}, une session de l'administrateur principal, sans adresse, mot de passe
            ni code.  Les comptes, les mots de passe et les routes restent tels quels ; seules les actions de
            l'administrateur restent fermées par la passerelle (require_admin).  Pour remettre la connexion :
            false, et rien d'autre.
        */
        constexpr bool login_suspended = true;

        login_codes codes;
        reset_links resets;
        // TEMPORAIRE (essais de l'humain, 2026-11-26) : les sessions ouvertes par une bascule directe
        // (/session/switch), qui peuvent rebasculer.  En mémoire : un redémarrage les oublie.
        std::mutex switched_lock;
        std::set<std::string> switched_sessions;
        mail_limiter mail_brake;

        // Faut-il créer le premier compte ?  Sans aucun profil, ou quand l'administrateur n'a pas encore
        // d'adresse mail (une base d'avant les adresses).
        bool setup_needed(service& svc)
        {
            // Avec plusieurs administrateurs (un administrateur de secours, 2026-11-26), il suffit que l'un
            // d'eux ait une adresse.
            for (const profile& p : svc.db().profiles())
                if (p.admin && !p.email.empty()) return false;
            return true;
        }

        // L'administrateur principal : le plus ancien des administrateurs (l'humain).  Les autres sont des
        // administrateurs de secours, qui ne peuvent pas lui retirer son rôle.
        std::string principal_admin(service& svc)
        {
            return svc.db().principal_admin();
        }

        // L'adresse mail d'un corps, en minuscules ; vide quand elle manque ou n'est pas valable.
        std::string email_of(const json& body)
        {
            if (!body.contains("email")) return std::string();
            const std::string e = normalized_mail_address(body["email"].as_string());
            return valid_mail_address(e) ? e : std::string();
        }

        // Une base d'avant les comptes : le plus ancien profil devient l'administrateur.
        void ensure_admin(service& svc)
        {
            std::vector<profile> all = svc.db().profiles();
            if (all.empty()) return;
            for (const profile& p : all)
                if (p.admin) return;
            profile* first = &all[0];
            for (profile& p : all)
                if (p.created < first->created) first = &p;
            first->admin = true;
            svc.db().put_profile(*first);
            log_info("accounts: the profile " + first->id + " is the administrator");
        }

        // Ouvre une session pour p et rend {token, profile}.
        json open_session(service& svc, const profile& p)
        {
            const std::string token = new_session_token();
            svc.db().add_session(session_key(token), p.id, now_unix());
            svc.db().touch_profile(p.id, now_unix());
            json o = json::object();
            o["token"] = token;
            o["profile"] = profile_json(p, true);
            return o;
        }

        // Le mot de passe d'un corps, vérifié par la règle (longueur ET composition) ; envoie
        // l'erreur et rend false sinon.  Le code d'erreur est celui que la page affiche
        // (password_too_short, password_too_long, password_needs_lowercase, …).
        bool password_of(const json& body, const char* key, httplib::Response& res, std::string& out)
        {
            out = body.contains(key) ? body[key].as_string() : std::string();
            const std::string code = password_valid(out);
            if (!code.empty())
            {
                const std::string msg = code == "password_too_short"
                        ? "a password of " + std::to_string(password_min) + " characters or more is required"
                    : code == "password_too_long"
                        ? "a password of " + std::to_string(password_max) + " characters or less is required"
                    : code == "password_needs_lowercase" ? "the password needs a lowercase letter (a-z)"
                    : code == "password_needs_uppercase" ? "the password needs an uppercase letter (A-Z)"
                    : code == "password_needs_digit" ? "the password needs a digit (0-9)"
                    : "the password needs a special character";
                send_error(res, 400, "invalid_request_error", msg, code);
                return false;
            }
            return true;
        }

        /*
            Le profil d'une requête de données : celui de sa session (en-tête X-Gulliver-Session).
            Renvoie true et remplit `out` (dont il note l'usage), sinon envoie l'erreur et renvoie
            false : 401 session_required sans session valable, 403 profile_mismatch quand l'en-tête
            X-Gulliver-Profile, s'il est envoyé, nomme un autre profil que celui de la session (on ne
            lit jamais les données d'un autre).  Les routes de données d'un profil commencent toutes
            par cet appel.
        */
        bool resolve_profile(service& svc, const httplib::Request& req, httplib::Response& res, profile& out)
        {
            if (!session_of(svc, req, out))
            {
                send_error(res, 401, "invalid_request_error",
                    "this request needs a session: log in and send its token in the X-Gulliver-Session header",
                    "session_required");
                return false;
            }
            const std::string named = req.get_header_value("X-Gulliver-Profile");
            if (!named.empty() && named != out.id)
            {
                send_error(res, 403, "invalid_request_error", "the session belongs to another profile",
                    "profile_mismatch");
                return false;
            }
            svc.db().touch_profile(out.id, now_unix());
            return true;
        }

        // L'administrateur de la requête : 401 sans session, 403 pour un autre profil ou par la passerelle.
        bool require_admin(service& svc, const httplib::Request& req, httplib::Response& res, profile& me)
        {
            if (!session_of(svc, req, me))
            {
                send_error(res, 401, "invalid_request_error", "this request needs a session", "session_required");
                return false;
            }
            if (!me.admin || is_remote(req))
            {
                send_error(res, 403, "invalid_request_error",
                    "only the administrator manages the profiles, from the Mac or the home network", "admin_required");
                return false;
            }
            return true;
        }

        /*
            Les actions qui changent le service pour tous (modèles, réglages, redémarrage, mesures,
            journal) : permises depuis le Mac lui-même (le service principal n'écoute que sur
            127.0.0.1, et les agents et outils du Mac s'en servent sans session), et depuis le réseau
            de la maison à la seule session de l'administrateur ; jamais par la passerelle.  Avant
            les comptes, tout appareil du Wi-Fi pouvait changer les réglages (fork pour macOS,
            2026-11-22).
        */
        bool from_home_network(service& svc, const httplib::Request& req)
        {
            const host_settings st = svc.settings().get();
            if (!st.lan || req.local_port != st.lan_port) return false;
            return req.remote_addr != "127.0.0.1" && req.remote_addr != "::1" && req.remote_addr != "::ffff:127.0.0.1";
        }

        /*
            Une requête venue par la passerelle de Cloudflare : marquée par elle (X-Gulliver-Remote), et arrivée par
            le tunnel sur le port du Mac lui-même, jamais sur celui du réseau de la maison, où un appareil du Wi-Fi
            pourrait imiter l'en-tête.  Cloudflare Access a déjà demandé son code à usage unique (décision de
            l'humain, 2026-12-01) : Gulliver ne demande alors que le mot de passe.
        */
        bool through_cloudflare(service& svc, const httplib::Request& req)
        {
            if (!is_remote(req)) return false;
            const host_settings st = svc.settings().get();
            if (st.lan && req.local_port == st.lan_port) return false;
            // Le port principal passe par le portier TLS (host/tls_gate.mm), qui n'écoute que sur 127.0.0.1 et
            // transmet par une prise locale : l'adresse y est vide.
            return req.remote_addr.empty() || req.remote_addr == "127.0.0.1" || req.remote_addr == "::1"
                || req.remote_addr == "::ffff:127.0.0.1";
        }

        // Refuse par Internet ce qui ne se lit qu'à la maison.
        bool at_home(const httplib::Request& req, httplib::Response& res)
        {
            if (!is_remote(req)) return true;
            send_error(res, 403, "invalid_request_error", "this is not served through the Internet", "home_only");
            return false;
        }

        bool require_manager(service& svc, const httplib::Request& req, httplib::Response& res)
        {
            if (!is_remote(req) && !from_home_network(svc, req)) return true;
            profile me;
            if (!is_remote(req) && !session_of(svc, req, me))
            {
                send_error(res, 401, "invalid_request_error", "this request needs a session", "session_required");
                return false;
            }
            if (is_remote(req) || !me.admin)
            {
                send_error(res, 403, "invalid_request_error",
                    "only the administrator changes the service, from the Mac or the home network", "admin_required");
                return false;
            }
            return true;
        }

        /*
            La réponse à une requête dont le modèle n'est pas encore dans le moteur, parce que
            le service démarre ou que le modèle se charge : 503 avec un code et le délai après
            lequel réessayer.  Renvoie false quand le modèle manque définitivement.
        */
        bool send_not_ready(service& svc, httplib::Response& res, const std::string& requested)
        {
            const std::string phase = svc.starting_phase();
            if (!phase.empty())
            {
                send_error(res, 503, "server_error", "the service is starting (" + phase + ")", "starting");
            }
            else if (svc.model_loading(requested))
            {
                send_error(res, 503, "server_error", "the model is loading", "model_loading");
            }
            else
            {
                return false;
            }
            res.set_header("Retry-After", "5");
            return true;
        }

        /*
            Les réponses de Hugging Face gardées dans la base (fork pour macOS), pour les montrer hors ligne ou
            quand Hugging Face ne répond pas : les 30 dernières recherches ("search", par texte cherché) et
            listes de fichiers ("files", par dépôt), chacune avec sa date ("at", en secondes Unix).
        */
        std::mutex hub_cache_m;

        void hub_cache_put(store& db, const char* kind, const std::string& key, const json& value)
        {
            std::lock_guard<std::mutex> lock(hub_cache_m);
            json all;
            if (!json::parse(db.value("hub_cache", "{}"), all) || !all.is_object()) all = json::object();
            if (!all[kind].is_object()) all[kind] = json::object();
            json entry = json::object();
            entry["at"] = static_cast<long long>(std::time(nullptr));
            entry["value"] = value;
            all[kind][key] = entry;
            while (all[kind].size() > 30)
            {
                std::string oldest;
                long long at = 0;
                for (const auto& kv : all[kind].items())
                    if (oldest.empty() || kv.second["at"].as_int(0) < at)
                    {
                        oldest = kv.first;
                        at = kv.second["at"].as_int(0);
                    }
                all[kind].erase(oldest);
            }
            db.set_value("hub_cache", all.dump());
        }

        bool hub_cache_get(store& db, const char* kind, const std::string& key, json& value)
        {
            std::lock_guard<std::mutex> lock(hub_cache_m);
            json all;
            if (!json::parse(db.value("hub_cache", "{}"), all) || !all[kind][key].is_object()) return false;
            value = all[kind][key]["value"];
            value["cached_at"] = all[kind][key]["at"].as_int(0);
            return true;
        }

        // Les recherches gardées, la plus récente d'abord : {"query", "at"}.
        json hub_cache_recent(store& db)
        {
            std::lock_guard<std::mutex> lock(hub_cache_m);
            json all, out = json::array();
            if (!json::parse(db.value("hub_cache", "{}"), all)) return out;
            std::vector<std::pair<long long, std::string>> list;
            for (const auto& kv : all["search"].items()) list.emplace_back(kv.second["at"].as_int(0), kv.first);
            std::sort(list.rbegin(), list.rend());
            for (const auto& e : list)
            {
                json o = json::object();
                o["query"] = e.second;
                o["at"] = e.first;
                out.push_back(o);
            }
            return out;
        }

        json ok_result(bool ok, const std::string& error = std::string())
        {
            json o = json::object();
            o["ok"] = ok;
            if (!error.empty()) o["error"] = error;
            return o;
        }

        // Le résultat d'une opération des fenêtres, avec le code de son erreur.
        json ok_result(bool ok, const user_error& error)
        {
            json o = json::object();
            o["ok"] = ok;
            if (!ok) error.add_to(o);
            return o;
        }

        // Le maximum de valeurs que contient un texte JSON : une, plus une par virgule, crochet et accolade hors
        // de ses chaînes.
        size_t value_bound(const std::string& text)
        {
            size_t n = 1;
            bool in_string = false, escaped = false;
            for (const char c : text)
            {
                if (in_string)
                {
                    if (escaped) escaped = false;
                    else if (c == '\\') escaped = true;
                    else if (c == '"') in_string = false;
                }
                else if (c == '"')
                {
                    in_string = true;
                }
                else if (c == ',' || c == '[' || c == '{')
                {
                    ++n;
                }
            }
            return n;
        }

        /*
            Rend le compte du gros corps de req une fois qu'httplib a écrit sa réponse, ce qui suit
            le gestionnaire post-routage, ou l'a abandonnée : la libération du contenu de la
            réponse, quand res disparaît, le rend.  Les octets d'une réponse qui n'est pas un
            contenu en deviennent un ; une réponse en flux le rend après sa propre libération.
            Une réponse à une requête de plages d'octets le rend aussitôt.
        */
        void give_back_after_answer(const httplib::Request& req, httplib::Response& res)
        {
            if (!req.ranges.empty())
            {
                --large_bodies;
                return;
            }
            if (res.content_provider_)
            {
                auto release = std::move(res.content_provider_resource_releaser_);
                res.content_provider_resource_releaser_ = [release](bool success) {
                    if (release) release(success);
                    --large_bodies;
                };
                return;
            }
            auto text = std::make_shared<std::string>(std::move(res.body));
            const std::string type = res.get_header_value("Content-Type");
            res.set_content_provider(text->size(), type,
                [text](size_t offset, size_t length, httplib::DataSink& sink) {
                    return sink.write(text->data() + offset, length);
                },
                [](bool) { --large_bodies; });
            if (type.empty()) res.headers.erase("Content-Type");
        }

        // Rend les valeurs que le corps de la requête de ce thread a réservées.
        void release_values()
        {
            if (holding_values == 0) return;
            held_values -= holding_values;
            holding_values = 0;
        }

        // Réserve n valeurs pour le corps de la requête de ce thread ; false quand le budget n'a pas de place pour
        // elles.
        bool reserve_values(size_t n)
        {
            release_values();
            size_t current = held_values.load();
            do
            {
                if (current + n > max_held_values) return false;
            } while (!held_values.compare_exchange_weak(current, current + n));
            holding_values = n;
            return true;
        }

        bool parse_body(const httplib::Request& req, httplib::Response& res, json& body)
        {
            std::string error;
            if (req.body.empty())
            {
                body = json::object();
                return true;
            }
            // L'analyseur s'arrête après max_body_values valeurs : aucun document n'en contient plus.
            if (!reserve_values(std::min(value_bound(req.body), max_body_values + 1)))
            {
                res.set_header("Retry-After", "2");
                send_error(res, 503, "server_error", "too many large documents are being read at once: try again",
                    "busy");
                return false;
            }
            if (!json::parse(req.body, body, &error, 64, max_body_values) || !body.is_object())
            {
                send_error(res, 400, "invalid_request_error", "the body is not a JSON object: " + error);
                return false;
            }
            const std::string binary = body.first_binary_string();
            if (!binary.empty())
            {
                send_error(res, 400, "invalid_request_error", "the body holds binary data where text is expected: " + binary,
                    "binary_content");
                return false;
            }
            return true;
        }

        std::string lower(std::string s)
        {
            for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            return s;
        }

        // Les réglages que contient un instantané de /gulliver/v1/settings/profiles : ceux que change l'application
        // web.
        const char* const profile_keys[] = { "accelerator", "threads", "max_sequences", "context", "kv_mb", "kv_type",
            "warm_history", "spin_us", "gpu_prompt_tokens", "gpu_prompt_context", "draft_tokens", "apprentice", "lan", "lan_port",
            "port",
            "models_dir", "offline", "web_access", "web_search", "proxy" };
        std::mutex profiles_m;

        json read_profiles(service& svc)
        {
            std::string text;
            json list;
            if (!read_file(join_path(svc.data_dir(), "settings-profiles.json"), text, 4u << 20)
                || !json::parse(text, list) || !list.is_array())
                return json::array();
            return list;
        }

        // Un document du dossier des documents : un simple nom de fichier, ni caché ni dossier.
        bool document_name(const std::string& name)
        {
            if (name.empty() || name.size() > 255 || name[0] == '.' || name == "..") return false;
            for (const unsigned char c : name)
                if (c < 32 || c == '/' || c == '\\' || c == 127) return false;
            return true;
        }

        // Le type d'un document, d'après son extension, pour le navigateur qui le lit.
        std::string document_type(const std::string& name)
        {
            const size_t dot = name.rfind('.');
            const std::string ext = dot == std::string::npos ? std::string() : lower(name.substr(dot + 1));
            static const std::pair<const char*, const char*> types[] = {
                { "pdf", "application/pdf" }, { "txt", "text/plain; charset=utf-8" }, { "md", "text/markdown; charset=utf-8" },
                { "csv", "text/csv; charset=utf-8" }, { "json", "application/json" }, { "html", "text/html; charset=utf-8" },
                { "htm", "text/html; charset=utf-8" }, { "xml", "application/xml" },
                { "docx", "application/vnd.openxmlformats-officedocument.wordprocessingml.document" },
                { "xlsx", "application/vnd.openxmlformats-officedocument.spreadsheetml.sheet" },
                { "pptx", "application/vnd.openxmlformats-officedocument.presentationml.presentation" },
                { "odt", "application/vnd.oasis.opendocument.text" }, { "rtf", "application/rtf" },
                { "png", "image/png" }, { "jpg", "image/jpeg" }, { "jpeg", "image/jpeg" }, { "gif", "image/gif" },
                { "webp", "image/webp" }, { "heic", "image/heic" }, { "wav", "audio/wav" }, { "mp3", "audio/mpeg" },
                { "m4a", "audio/mp4" } };
            for (const auto& t : types)
                if (ext == t.first) return t.second;
            return "application/octet-stream";
        }

        // Les adresses IPv4 du Mac sur ses réseaux, hormis celles de bouclage et de lien local.
        json lan_addresses()
        {
            json out = json::array();
            ifaddrs* list = nullptr;
            if (getifaddrs(&list) != 0) return out;
            for (ifaddrs* a = list; a; a = a->ifa_next)
            {
                if (!a->ifa_addr || a->ifa_addr->sa_family != AF_INET || (a->ifa_flags & IFF_LOOPBACK)
                    || !(a->ifa_flags & IFF_UP))
                    continue;
                char text[INET_ADDRSTRLEN] = {};
                const in_addr ip = reinterpret_cast<const sockaddr_in*>(a->ifa_addr)->sin_addr;
                if (!inet_ntop(AF_INET, &ip, text, sizeof(text))) continue;
                const std::string t = text;
                if (t.compare(0, 8, "169.254.") == 0) continue;
                bool seen = false;
                for (const auto& e : out.elements()) seen = seen || e.as_string() == t;
                if (!seen) out.push_back(t);
            }
            freeifaddrs(list);
            return out;
        }

        // Les réglages tels que les lit l'application web, avec les adresses de l'accès réseau.
        json public_settings(service& svc)
        {
            json j = svc.settings().get().to_json();
            j["lan_addresses"] = lan_addresses();
            return j;
        }

        /*
            Les mails des comptes (fork pour macOS, 2026-11-23, host/mailer.h).  L'adresse de la page
            dans les liens vient du réglage mail_link, jamais de la requête : un en-tête Host choisi
            par un autre enverrait sinon le jeton chez lui.  Vide, c'est l'accès du réseau de la maison
            (http, première adresse du Mac) quand il est ouvert, sinon la page du Mac lui-même.
        */
        bool mail_ready(service& svc)
        {
            return valid_mail_address(svc.settings().get().mail_from);
        }

        std::string page_link(service& svc)
        {
            const host_settings st = svc.settings().get();
            std::string base = st.mail_link;
            if (base.empty() && st.lan)
            {
                const json addresses = lan_addresses();
                if (!addresses.elements().empty())
                    base = "http://" + addresses.elements().front().as_string() + ":" + std::to_string(st.lan_port) + "/";
            }
            if (base.empty()) base = "https://localhost:" + std::to_string(st.port) + "/";
            if (base.back() != '/') base += '/';
            return base;
        }

        // Envoie un mail des comptes ; un échec est noté au journal (sans le code ni le lien).
        bool account_mail(service& svc, const std::string& to, const std::string& subject, const std::string& body)
        {
            const host_settings st = svc.settings().get();
            mail_server server;
            server.from = st.mail_from;
            server.port = st.mail_port;
            server.secret = st.mail_secret;
            std::string error;
            const bool sent = send_mail(server, to, subject, body, error);
            wipe_secret(server.secret);
            if (!sent) log_warning("accounts: a mail cannot be sent: " + error);
            return sent;
        }

        bool send_code(service& svc, const profile& p, const std::string& to, const std::string& code)
        {
            return account_mail(svc, to, "Votre code de connexion à Gulliver",
                "Bonjour " + p.name + ",\n\n"
                "Voici votre code de connexion à Gulliver :\n\n"
                "    " + code + "\n\n"
                "Il vaut 10 minutes et ne sert qu'une fois.\n\n"
                "Si vous n'avez pas essayé de vous connecter, quelqu'un connaît votre mot de passe : "
                "changez-le dans l'onglet Profils des paramètres.\n\n"
                "Gulliver\n");
        }

        /*
            Un profil bloqué par le frein (7 mauvais mots de passe de suite) : un mail à l'administrateur
            principal, dans un fil à part pour que la réponse de la connexion n'attende pas l'envoi (et ne
            le trahisse pas par sa durée).  who est le nom du profil, ou une adresse inconnue.
        */
        void report_block(service& svc, const std::string& who)
        {
            profile admin;
            const std::string id = svc.db().principal_admin();
            if (id.empty() || !svc.db().find_profile(id, admin) || admin.email.empty()) return;
            service* sp = &svc;
            const std::string to = admin.email, name = admin.name;
            std::thread([sp, to, name, who]() {
                account_mail(*sp, to, "Gulliver : connexion bloquée pour " + who,
                    "Bonjour " + name + ",\n\n"
                    "Sept mauvais mots de passe de suite ont été tapés pour " + who + " : sa connexion est bloquée. "
                    "La page n'en a rien montré.\n\n"
                    "Pour le débloquer : choisissez-lui un nouveau mot de passe dans l'onglet Profils, ou qu'il "
                    "demande le lien « Mot de passe oublié ». Un redémarrage du service lève aussi le blocage.\n\n"
                    "Si ce n'était pas lui, quelqu'un essaie de deviner son mot de passe.\n\n"
                    "Gulliver\n");
            }).detach();
            log_warning("accounts: the login of " + who + " is blocked after "
                + std::to_string(login_throttle::block_after) + " wrong passwords");
        }

        bool send_reset_link(service& svc, const profile& p)
        {
            const std::string token = resets.issue(p.id, now_unix());
            const bool first = p.password.empty();
            return account_mail(svc, p.email,
                first ? "Choisir votre mot de passe Gulliver" : "Remettre à neuf votre mot de passe Gulliver",
                "Bonjour " + p.name + ",\n\n"
                + (first ? std::string("Pour choisir le mot de passe de votre profil Gulliver, ouvrez ce lien :\n\n")
                         : std::string("Pour choisir un nouveau mot de passe Gulliver, ouvrez ce lien :\n\n"))
                + "    " + page_link(svc) + "#reset=" + token + "\n\n"
                "Il vaut 30 minutes et ne sert qu'une fois.\n\n"
                "Si vous n'avez rien demandé, ignorez ce message : votre mot de passe ne change pas.\n\n"
                "Gulliver\n");
        }


        struct event_channel
        {
            std::mutex m;
            std::condition_variable cv;
            std::deque<std::pair<int, std::string>> q;
            bool finished = false;

            void push(int kind, const std::string& data)
            {
                std::lock_guard<std::mutex> lock(m);
                q.emplace_back(kind, data);
                if (kind == GULLIVER_EVENT_DONE || kind == GULLIVER_EVENT_ERROR) finished = true;
                cv.notify_all();
            }

            bool pop(std::pair<int, std::string>& e, int ms)
            {
                std::unique_lock<std::mutex> lock(m);
                if (!cv.wait_for(lock, std::chrono::milliseconds(ms), [&]() { return !q.empty(); })) return false;
                e = std::move(q.front());
                q.pop_front();
                return true;
            }

            size_t pending()
            {
                std::lock_guard<std::mutex> lock(m);
                return q.size();
            }
        };

        /*
            Indique si le client d'une requête est parti : sa connexion fermée, ou terminée par un
            close_notify TLS, dont les octets attendent sur la socket là où la vérification
            d'httplib voit un client vivant.  La sonde TLS est celle qu'httplib fait pour les
            réponses qu'il envoie en flux, et rend à la lecture suivante l'octet qu'elle prend
            d'une requête qui suit.
        */
        bool client_left(const httplib::Request& req)
        {
            // Le serveur reçoit du HTTP en clair du portier TLS (tls_gate.h) : sa prise suffit.
            return req.is_connection_closed();
        }

        /*
            Termine la requête d'une réponse envoyée en entier, par cancel, quand le service
            s'arrête, avec 503, ou quand son client est parti.  Les examine au plus une fois par
            seconde, que les événements du moteur arrivent ou non ; renvoie true quand elle a
            terminé la requête.
        */
        bool end_abandoned(service& svc, const httplib::Request& req, httplib::Response& res,
            const std::function<void()>& cancel, std::chrono::steady_clock::time_point& next_look)
        {
            const auto now = std::chrono::steady_clock::now();
            if (now < next_look) return false;
            next_look = now + std::chrono::seconds(1);
            if (svc.stopping())
            {
                cancel();
                send_error(res, 503, "server_error", "the service is stopping");
                return true;
            }
            // Un client parti termine sa requête, dont les autres prennent la place dans le moteur.
            if (client_left(req))
            {
                cancel();
                return true;
            }
            return false;
        }

        /*
            La requête moteur d'une complétion de l'interface OpenAI.  Les membres qu'elle prend
            sont déplacés hors de source, le corps de la requête, pour que les images et les
            conversations d'une grosse requête ne restent qu'une fois en mémoire ; source garde les
            membres qu'elle ne prend pas.
        */
        bool engine_request(service& svc, json& source, json& out, std::string& error, std::string& model_name)
        {
            // Lu par une référence const, qui n'ajoute aucun membre au corps.
            const json& body = source;
            const std::string requested = body["model"].as_string();
            const std::string model = svc.resolve_model(requested);
            if (model.empty())
            {
                error = requested.empty() || requested == "auto" ? std::string("no model is active")
                    : "the model '" + requested + "' is not active";
                return false;
            }
            model_name = requested.empty() ? model : requested;
            if (body["n"].as_int(1) != 1)
            {
                error = "only one choice per request (n = 1) is supported";
                return false;
            }
            // La plage de top_k dans le moteur, qui borne la valeur qu'il reçoit : une valeur hors de cette
            // plage est refusée ici, pour que le client l'apprenne.
            const json& top_k = body["top_k"];
            if (!top_k.is_null() && !(top_k.is_number() && top_k.as_double() >= 0 && top_k.as_double() <= 1024
                && top_k.as_double() == std::floor(top_k.as_double())))
            {
                error = "top_k must be an integer from 0 to 1024, 0 for no limit";
                return false;
            }
            out = json::object();
            out["model"] = model;
            static const char* const taken[] = { "messages", "prompt", "tools", "tool_choice", "max_tokens",
                "max_completion_tokens", "temperature", "top_p", "top_k", "min_p", "stop", "seed", "presence_penalty",
                "frequency_penalty", "repeat_penalty", "repetition_penalty", "repeat_last_n", "logit_bias",
                "reasoning_effort", "reasoning", "reasoning_budget", "chat_template_kwargs" };
            for (const char* k : taken)
                for (auto& member : source.items())
                    if (member.first == k)
                    {
                        out[k] = std::move(member.second);
                        break;
                    }
            if (body["think"].is_bool()) out["reasoning"] = body["think"];
            // Le travail de fond de l'application web, dont les réponses laissent aux prompts leur passe entière.
            if (requested == "gulliver-background") out["priority"] = "background";
            return true;
        }

        // Le maximum d'images d'une requête, que le moteur lit dans le prompt.
        const size_t max_images = 16;

        // Une requête refusée avant d'atteindre le moteur, sous la forme de l'interface OpenAI.
        struct refusal
        {
            std::string message;
            std::string code;
            std::string param;
        };

        /*
            Les parties des messages au-delà du texte : "image_url", une image fournie comme URL
            data d'un fichier PNG ou JPEG, puisque le service ne télécharge rien (un ordinateur sans
            réseau lit les mêmes requêtes), max_images au plus, et "input_audio".  Les compte ;
            renvoie false avec le refus de la première partie qui ne peut pas être lue.
        */
        bool check_media(const json& messages, size_t& images, size_t& sounds, refusal& r)
        {
            images = 0;
            sounds = 0;
            for (size_t i = 0; i < messages.size(); ++i)
            {
                const json& content = messages[i]["content"];
                for (size_t k = 0; k < content.size() && content.is_array(); ++k)
                {
                    const json& part = content[k];
                    const std::string kind = part["type"].as_string();
                    const std::string at = "messages[" + std::to_string(i) + "].content[" + std::to_string(k) + "]";
                    if (kind == "input_audio") ++sounds;
                    if (kind != "image_url") continue;
                    ++images;
                    const json& image = part["image_url"];
                    const std::string url = image.is_string() ? image.as_string() : image["url"].as_string();
                    if (lower(url.substr(0, 5)) != "data:")
                    {
                        r.message = "the service fetches no image: an image is given in the request as a data URL, "
                            "data:image/png;base64,... or data:image/jpeg;base64,...";
                        r.code = "invalid_image_url";
                        r.param = at + ".image_url.url";
                        return false;
                    }
                    // data:<media type>;base64,<data>, d'un fichier PNG ou JPEG d'après ses premiers octets.
                    const size_t comma = url.find(',');
                    const std::string header = lower(url.substr(5, comma == std::string::npos ? 0 : comma - 5));
                    const std::string data = comma == std::string::npos ? std::string() : url.substr(comma + 1, 16);
                    const std::string bytes = base64_decode(data.substr(0, data.size() / 4 * 4));
                    const bool png = bytes.compare(0, 8, std::string("\x89PNG\r\n\x1a\n", 8)) == 0;
                    const bool jpeg = bytes.compare(0, 3, std::string("\xFF\xD8\xFF", 3)) == 0;
                    if ((header != "image/png;base64" || !png) && (header != "image/jpeg;base64" || !jpeg))
                    {
                        r.message = "an image is a PNG or JPEG file in base64: data:image/png;base64,... or "
                            "data:image/jpeg;base64,...";
                        r.code = "invalid_image_format";
                        r.param = at + ".image_url.url";
                        return false;
                    }
                    const std::string detail = image["detail"].as_string();
                    if (!detail.empty() && detail != "auto" && detail != "low" && detail != "high")
                    {
                        r.message = "the detail of an image is auto, low or high";
                        r.code = "invalid_value";
                        r.param = at + ".image_url.detail";
                        return false;
                    }
                }
            }
            if (images > max_images)
            {
                r.message = "a request carries " + std::to_string(max_images) + " images at most, this one "
                    + std::to_string(images);
                r.code = "too_many_images";
                r.param = "messages";
                return false;
            }
            return true;
        }

        json usage_of(const json& done)
        {
            const json& u = done["usage"];
            json usage = json::object();
            usage["prompt_tokens"] = u["prompt_tokens"];
            usage["completion_tokens"] = u["completion_tokens"];
            usage["total_tokens"] = u["total_tokens"];
            json details = json::object();
            details["cached_tokens"] = u["cached_tokens"];
            usage["prompt_tokens_details"] = details;
            return usage;
        }

        json tool_call_of(const json& c, int index)
        {
            json call = json::object();
            if (index >= 0) call["index"] = index;
            call["id"] = c["id"];
            call["type"] = "function";
            json fn = json::object();
            fn["name"] = c["name"];
            fn["arguments"] = c["arguments"];
            call["function"] = fn;
            return call;
        }

        /*
            Écrit la réponse dont ch reçoit les événements, en entier ou en flux d'événements, sous
            la forme de l'interface OpenAI : la réponse du moteur, ou celle du relais (relay.h).
            cancel termine sa requête quand le client part ou que le service s'arrête ; count_usage
            ajoute ses tokens à l'usage du moteur.
        */
        void write_answer(service& svc, const httplib::Request& req, httplib::Response& res,
            const std::shared_ptr<event_channel>& ch, const std::string& model_name, bool chat, bool stream,
            bool include_usage, const std::function<void()>& cancel, bool count_usage,
            const std::shared_ptr<request_book::ticket>& kept = nullptr)
        {
            const std::string cid = std::string(chat ? "chatcmpl-" : "cmpl-") + random_hex(24);
            const long long created = static_cast<long long>(now_unix());

            if (!stream)
            {
                std::string content, reasoning;
                json calls = json::array();
                json done;
                bool failed = false;
                auto next_look = std::chrono::steady_clock::now();
                for (;;)
                {
                    std::pair<int, std::string> e;
                    if (ch->pop(e, 1000))
                    {
                        if (kept) kept->event(e.first, e.second);
                        if (e.first == GULLIVER_EVENT_CONTENT) content += e.second;
                        else if (e.first == GULLIVER_EVENT_REASONING) reasoning += e.second;
                        else if (e.first == GULLIVER_EVENT_TOOL_CALL)
                            calls.push_back(tool_call_of(json::parse_or_null(e.second), -1));
                        else if (e.first == GULLIVER_EVENT_DONE || e.first == GULLIVER_EVENT_ERROR)
                        {
                            done = json::parse_or_null(e.second);
                            failed = e.first == GULLIVER_EVENT_ERROR;
                            break;
                        }
                    }
                    if (end_abandoned(svc, req, res, cancel, next_look)) return;
                }
                if (failed)
                {
                    /*
                        Les échecs du moteur extérieur du relais sont ceux d'une passerelle ; un
                        Pseudalis absent ou un moteur hors de portée du mode hors ligne rendent le
                        relais indisponible, et une image qu'aucun modèle du Mac ne décrit est
                        refusée comme une image du moteur.
                    */
                    const std::string code = done["code"].as_string();
                    if (kept) kept->fail(code, done["message"].as_string());
                    const int status = code.compare(0, 6, "relay_") == 0 ? 502
                        : code == "pseudonymization_failed" || code == "offline" ? 503
                        : code == "image_input_not_supported" ? 400 : 500;
                    send_error(res, status, status == 400 ? "invalid_request_error" : "server_error",
                        done["message"].as_string(), code);
                    return;
                }
                if (kept) kept->done(done);
                if (count_usage) svc.record_usage(done);
                json out = json::object();
                out["id"] = cid;
                out["object"] = chat ? "chat.completion" : "text_completion";
                out["created"] = created;
                out["model"] = model_name;
                json choice = json::object();
                choice["index"] = 0;
                if (chat)
                {
                    json msg = json::object();
                    msg["role"] = "assistant";
                    msg["content"] = content.empty() && !calls.empty() ? json() : json(content);
                    if (!reasoning.empty()) msg["reasoning_content"] = reasoning;
                    if (!calls.empty()) msg["tool_calls"] = calls;
                    choice["message"] = msg;
                }
                else
                {
                    choice["text"] = content;
                }
                choice["logprobs"] = nullptr;
                choice["finish_reason"] = done["finish_reason"];
                json choices = json::array();
                choices.push_back(choice);
                out["choices"] = choices;
                out["usage"] = usage_of(done);
                out["timings"] = done["timings"];
                // Une réponse que le moteur a arrêtée parce qu'elle se répétait.
                if (done["repetition"].as_bool(false)) out["repetition"] = true;
                out["system_fingerprint"] = std::string("gulliver-") + GULLIVER_VERSION;
                send_json(res, 200, out);
                return;
            }

            // Le gestionnaire post-routage marque les réponses de l'interface "no-store".
            res.set_header("X-Accel-Buffering", "no");
            auto first = std::make_shared<bool>(true);
            auto tool_index = std::make_shared<int>(0);
            service* s = &svc;
            res.set_chunked_content_provider("text/event-stream",
                [ch, cid, created, model_name, chat, include_usage, first, tool_index, s, cancel, count_usage, kept](
                    size_t, httplib::DataSink& sink) {
                    auto chunk = [&](const json& delta, const json& finish, bool repetition) {
                        json c = json::object();
                        c["id"] = cid;
                        c["object"] = chat ? "chat.completion.chunk" : "text_completion";
                        c["created"] = created;
                        c["model"] = model_name;
                        // Le dernier morceau d'une réponse que le moteur a arrêtée parce qu'elle se répétait.
                        if (repetition) c["repetition"] = true;
                        json choice = json::object();
                        choice["index"] = 0;
                        if (chat) choice["delta"] = delta;
                        else choice["text"] = delta["content"].is_string() ? delta["content"] : json("");
                        choice["logprobs"] = nullptr;
                        choice["finish_reason"] = finish;
                        json choices = json::array();
                        choices.push_back(choice);
                        c["choices"] = choices;
                        const std::string line = "data: " + c.dump() + "\n\n";
                        return sink.write(line.data(), line.size());
                    };
                    /*
                        Un service qui s'arrête termine les réponses en cours, dont les tokens
                        peuvent couler sans pause, et un client qui lit bien plus lentement que le
                        moteur n'écrit termine la sienne : les événements qui l'attendent restent
                        bornés, et sa place dans le moteur va aux autres requêtes.
                    */
                    if (s->stopping() || ch->pending() > max_backlog)
                    {
                        cancel();
                        return false;
                    }
                    std::pair<int, std::string> e;
                    if (!ch->pop(e, 2000))
                    {
                        if (!sink.is_writable() || s->stopping())
                        {
                            cancel();
                            return false;
                        }
                        static const char ping[] = ": keep-alive\n\n";
                        return sink.write(ping, sizeof(ping) - 1);
                    }
                    if (kept) kept->event(e.first, e.second);
                    if (*first && chat)
                    {
                        *first = false;
                        json delta = json::object();
                        delta["role"] = "assistant";
                        delta["content"] = "";
                        if (!chunk(delta, json(), false)) return false;
                    }
                    json delta = json::object();
                    switch (e.first)
                    {
                    case GULLIVER_EVENT_CONTENT:
                        delta["content"] = e.second;
                        return chunk(delta, json(), false);
                    case GULLIVER_EVENT_REASONING:
                        delta["reasoning_content"] = e.second;
                        return chunk(delta, json(), false);
                    case GULLIVER_EVENT_TOOL_CALL:
                    {
                        json list = json::array();
                        list.push_back(tool_call_of(json::parse_or_null(e.second), (*tool_index)++));
                        delta["tool_calls"] = list;
                        return chunk(delta, json(), false);
                    }
                    case GULLIVER_EVENT_PROGRESS:
                    {
                        // La progression d'un long prompt, sous forme d'une ligne de commentaire que
                        // les clients du standard ignorent et que l'application web affiche.
                        const std::string line = ": progress " + e.second + "\n\n";
                        return sink.write(line.data(), line.size());
                    }
                    case GULLIVER_EVENT_DONE:
                    {
                        const json done = json::parse_or_null(e.second);
                        if (kept) kept->done(done);
                        if (count_usage) s->record_usage(done);
                        const bool repetition = done["repetition"].as_bool(false);
                        if (!chunk(json::object(), done["finish_reason"], repetition)) return false;
                        if (include_usage)
                        {
                            json c = json::object();
                            c["id"] = cid;
                            c["object"] = chat ? "chat.completion.chunk" : "text_completion";
                            c["created"] = created;
                            c["model"] = model_name;
                            c["choices"] = json::array();
                            c["usage"] = usage_of(done);
                            c["timings"] = done["timings"];
                            const std::string line = "data: " + c.dump() + "\n\n";
                            if (!sink.write(line.data(), line.size())) return false;
                        }
                        static const char end[] = "data: [DONE]\n\n";
                        sink.write(end, sizeof(end) - 1);
                        sink.done();
                        return true;
                    }
                    default:
                    {
                        const json err = json::parse_or_null(e.second);
                        if (kept) kept->fail(err["code"].as_string(), err["message"].as_string());
                        json body = json::object();
                        json inner = json::object();
                        inner["message"] = err["message"];
                        inner["type"] = "server_error";
                        inner["code"] = err["code"];
                        body["error"] = inner;
                        const std::string line = "data: " + body.dump() + "\n\n";
                        sink.write(line.data(), line.size());
                        sink.done();
                        return true;
                    }
                    }
                },
                [ch, cancel](bool) {
                    // Annulée hors du verrou des événements, que la réponse prend pour donner les siens.
                    bool finished = false;
                    {
                        std::lock_guard<std::mutex> lock(ch->m);
                        finished = ch->finished;
                    }
                    if (!finished) cancel();
                });
        }

        /*
            Une complétion de chat du modèle gulliver-relay, que le relais envoie à son moteur
            extérieur (relay.h) : ses images vérifiées comme celles du moteur, sa réponse écrite
            comme les réponses du moteur, ses tokens laissés hors de l'usage du moteur.
        */
        void handle_relay(service& svc, const httplib::Request& req, httplib::Response& res, json& body, bool chat)
        {
            if (!chat)
            {
                send_error(res, 400, "invalid_request_error", "the relay serves the chat completions "
                    "(/v1/chat/completions) only", "relay_chat_only");
                return;
            }
            if (!body["messages"].is_array())
            {
                send_error(res, 400, "invalid_request_error", "messages must be an array");
                return;
            }
            size_t images = 0, sounds = 0;
            refusal refused;
            if (!check_media(body["messages"], images, sounds, refused))
            {
                send_error(res, 400, "invalid_request_error", refused.message, refused.code, refused.param);
                return;
            }
            // Un relais coupé ou incomplet, puis des images que ni le modèle extérieur ni un modèle du Mac ne prennent.
            const json relay = svc.relay_status();
            if (!relay["ready"].as_bool(false))
            {
                send_error(res, 404, "invalid_request_error", relay["reason"].as_string(), "relay_unavailable");
                return;
            }
            if (images > 0 && relay["image_mode"].as_string() == "none")
            {
                send_error(res, 400, "invalid_request_error", "the model of the relay reads no image, and no model of "
                    "this computer that reads images can describe them", "image_input_not_supported", "messages");
                return;
            }
            const bool stream = body["stream"].as_bool(false);
            const bool include_usage = body["stream_options"]["include_usage"].as_bool(false);
            auto ch = std::make_shared<event_channel>();
            uint64_t id = 0;
            std::string error, code;
            int status = 0;
            if (!svc.relay().submit(body, [ch](int kind, const std::string& data) { ch->push(kind, data); }, id, error,
                    status, code))
            {
                send_error(res, status, status >= 500 ? "server_error" : "invalid_request_error", error, code);
                if (status == 503) res.set_header("Retry-After", "5");
                return;
            }
            body = json();
            release_values();
            write_answer(svc, req, res, ch, relay_model_id, chat, stream, include_usage,
                [&svc, id]() { svc.relay().cancel(id); }, false);
        }

        void handle_completion(service& svc, const httplib::Request& req, httplib::Response& res, bool chat)
        {
            json body;
            if (!parse_body(req, res, body)) return;
            if (body["model"].as_string() == relay_model_id)
            {
                handle_relay(svc, req, res, body, chat);
                return;
            }
            json request;
            std::string error, model_name;
            if (!engine_request(svc, body, request, error, model_name))
            {
                // Un modèle résolu et une option invalide, ou aucun modèle dans le moteur.
                if (!model_name.empty()) send_error(res, 400, "invalid_request_error", error);
                else if (!send_not_ready(svc, res, body["model"].as_string()))
                    send_error(res, 404, "invalid_request_error", error, "model_not_found");
                return;
            }
            if (chat && !request["messages"].is_array())
            {
                send_error(res, 400, "invalid_request_error", "messages must be an array");
                return;
            }
            if (chat)
            {
                // Les images et les sons vont à un modèle qui les lit, tel que le moteur l'a chargé.
                const json& r = request;
                size_t images = 0, sounds = 0;
                refusal refused;
                if (!check_media(r["messages"], images, sounds, refused))
                {
                    send_error(res, 400, "invalid_request_error", refused.message, refused.code, refused.param);
                    return;
                }
                if (images > 0 || sounds > 0)
                {
                    bool image = false, audio = false;
                    const std::map<std::string, json> traits = svc.loaded_traits();
                    const auto t = traits.find(r["model"].as_string());
                    if (t != traits.end())
                        for (const auto& s : t->second["inputs"].elements())
                        {
                            image = image || s.as_string() == "image";
                            audio = audio || s.as_string() == "audio";
                        }
                    if (images > 0 && !image)
                    {
                        send_error(res, 400, "invalid_request_error", "the model " + model_name + " reads text only: "
                            "the images go to a model that reads them", "image_input_not_supported", "messages");
                        return;
                    }
                    if (sounds > 0 && !audio)
                    {
                        send_error(res, 400, "invalid_request_error", "the model " + model_name + " reads no sound",
                            "audio_input_not_supported", "messages");
                        return;
                    }
                }
            }
            if (!chat && !request["prompt"].is_string())
            {
                send_error(res, 400, "invalid_request_error", "prompt must be a string");
                return;
            }
            const bool stream = body["stream"].as_bool(false);
            const bool include_usage = body["stream_options"]["include_usage"].as_bool(false);
            auto ch = std::make_shared<event_channel>();
            uint64_t id = 0;
            auto sink = [ch](int kind, const std::string& data) { ch->push(kind, data); };
            // Le registre des demandes, qui signale une discussion privée ("private", que la page pose).
            const auto kept = svc.book().open(request["model"].as_string(), model_name == "gulliver-background" ? "background"
                    : model_name.compare(0, 9, "gulliver-") == 0 ? "chat" : "api",
                std::as_const(body)["private"].as_bool(false), request);
            int code = GULLIVER_OK;
            if (!svc.engine().submit(request, sink, id, error, &code))
            {
                kept->fail(code == GULLIVER_E_BUSY ? "engine_busy" : "refused", error);
                if (code == GULLIVER_E_BUSY)
                {
                    // Refusée pour un temps, les images en file d'attente pour le modèle occupant la mémoire qui
                    // leur est réservée.
                    send_error(res, 503, "server_error", error, "engine_busy");
                    res.set_header("Retry-After", "5");
                    return;
                }
                const bool overflow = error.find("context") != std::string::npos;
                send_error(res, 400, "invalid_request_error", error, overflow ? "context_length_exceeded" : "");
                return;
            }
            kept->engine_id(id);
            // Le moteur garde sa propre copie de la requête : les documents construits ici disparaissent, avec leurs valeurs.
            body = json();
            request = json();
            release_values();
            write_answer(svc, req, res, ch, model_name, chat, stream, include_usage,
                [&svc, id]() { svc.engine().cancel(id); }, true, kept);
        }

        // Indique si un texte des réglages du relais est court et ne contient aucun caractère de contrôle.
        bool plain_text(const json& v, size_t max_bytes)
        {
            if (!v.is_string() || v.as_string().size() > max_bytes) return false;
            for (const char c : v.as_string())
                if (static_cast<unsigned char>(c) < 0x20 || c == 0x7F) return false;
            return true;
        }

        /*
            Vérifie les membres du relais (relay_settings) que donne un changement : le secret et
            l'utilisateur vont dans les en-têtes des requêtes, où aucun caractère de contrôle ne
            peut se trouver.
        */
        bool validate_relay(const json& r, std::string& error)
        {
            static const char* const keys[] = { "enabled", "provider", "url", "model", "auth", "user", "secret",
                "context", "max_output", "images", "reasoning", "pseudonymize", "keep_substitutes" };
            if (!r.is_object())
            {
                error = "relay must be an object";
                return false;
            }
            for (const auto& kv : r.items())
                if (std::find_if(std::begin(keys), std::end(keys), [&](const char* k) { return kv.first == k; })
                    == std::end(keys))
                {
                    error = "the setting 'relay." + kv.first + "' does not exist";
                    return false;
                }
            auto fail = [&](const char* key) {
                error = std::string("invalid value for relay.") + key;
                return false;
            };
            for (const char* key : { "enabled", "images", "reasoning", "pseudonymize", "keep_substitutes" })
                if (r.contains(key) && !r[key].is_bool()) return fail(key);
            const std::string provider = r["provider"].as_string();
            if (r.contains("provider") && provider != "openai" && provider != "ollama" && provider != "claude")
                return fail("provider");
            const std::string auth = r["auth"].as_string();
            if (r.contains("auth") && auth != "key" && auth != "basic" && auth != "none") return fail("auth");
            if (r.contains("url") && !(plain_text(r["url"], 2048)
                    && (r["url"].as_string().empty() || valid_relay_url(r["url"].as_string()))))
                return fail("url");
            if (r.contains("model") && !plain_text(r["model"], 256)) return fail("model");
            if (r.contains("user")
                && !(plain_text(r["user"], 256) && r["user"].as_string().find(':') == std::string::npos))
                return fail("user");
            if (r.contains("secret") && !plain_text(r["secret"], 4096)) return fail("secret");
            const json& context = r["context"];
            if (r.contains("context")
                && !(context.is_integer() && context.as_int() >= 1024 && context.as_int() <= (1 << 24)))
                return fail("context");
            const json& output = r["max_output"];
            if (r.contains("max_output")
                && !(output.is_integer() && output.as_int() >= 16 && output.as_int() <= (1 << 20)))
                return fail("max_output");
            return true;
        }

        /*
            Le relais de current avec les membres que donne changes.  Le masque du secret tient lieu
            du secret enregistré seulement avec le fournisseur, l'adresse et l'utilisateur pour
            lesquels il a été donné, pour qu'il n'aille jamais à un autre serveur : false quand ils
            ont changé.
        */
        bool merge_relay(const relay_settings& current, const json& changes, relay_settings& out)
        {
            json merged = current.to_json();
            for (const auto& kv : changes.items()) merged[kv.first] = kv.second;
            out.from_json(merged);
            if (out.provider == "openai" && out.auth == "none")
            {
                out.secret.clear();
                return true;
            }
            if (out.secret != relay_secret_mask) return true;
            if (current.secret.empty() || out.secret_scope() != current.secret_scope()) return false;
            out.secret = current.secret;
            return true;
        }

        // Vérifie un changement des réglages envoyé par l'application web ; les clés hors de cette
        // liste ne se règlent qu'à la main dans settings.json.
        bool validate_settings(const json& body, std::string& error)
        {
            static const char* const keys[] = { "port", "language", "engine", "accelerator",
                "device_mb", "threads", "context", "max_sequences", "kv_mb", "kv_type", "offline",
                "proxy", "web_access", "web_search", "lan", "lan_port", "warm_history", "spin_us",
                "gpu_prompt_tokens", "gpu_prompt_context", "draft_tokens", "apprentice", "models_dir", "reserve_gb", "library_dir", "relay",
                "rag_engine", "rag_top_k", "rag_rerank", "external_library", "mail_from", "mail_port", "mail_link", "mail_secret" };
            for (const auto& kv : body.items())
            {
                if (std::find_if(std::begin(keys), std::end(keys), [&](const char* k) { return kv.first == k; })
                    == std::end(keys))
                {
                    error = "the setting '" + kv.first + "' cannot be changed through this interface";
                    return false;
                }
            }
            auto one_of = [&](const char* key, std::initializer_list<const char*> values) {
                if (!body.contains(key)) return true;
                for (const char* v : values)
                    if (body[key].as_string() == v) return true;
                error = std::string("invalid value for ") + key;
                return false;
            };
            auto in_range = [&](const char* key, long long lo, long long hi) {
                if (!body.contains(key)) return true;
                if (body[key].is_integer() && body[key].as_int() >= lo && body[key].as_int() <= hi) return true;
                error = std::string("invalid value for ") + key;
                return false;
            };
            auto boolean = [&](const char* key) {
                if (!body.contains(key) || body[key].is_bool()) return true;
                error = std::string("invalid value for ") + key;
                return false;
            };
            const json& proxy = body["proxy"];
            if (body.contains("proxy") && !(proxy.is_string() && valid_proxy_setting(proxy.as_string())))
            {
                error = "invalid value for proxy: http://host:port, \"none\" or empty";
                return false;
            }
            const json& models_dir = body["models_dir"];
            if (body.contains("models_dir") && !(models_dir.is_string()
                && (models_dir.as_string().empty() || dir_exists(models_dir.as_string()))))
            {
                error = "invalid value for models_dir: an existing folder, or empty for the folder of the data";
                return false;
            }
            // La bibliothèque du Mac : un dossier existant, nommé par son chemin complet, ou vide.
            const json& library_dir = body["library_dir"];
            if (body.contains("library_dir") && !(library_dir.is_string() && (library_dir.as_string().empty()
                || (library_dir.as_string()[0] == '/' && dir_exists(library_dir.as_string())))))
            {
                error = "invalid value for library_dir: an existing folder named by its full path, or empty for the "
                    "folder of the data";
                return false;
            }
            if (body.contains("relay") && !validate_relay(body["relay"], error)) return false;
            // Le mail des comptes (2026-11-23) : une adresse d'envoi valable ou rien, une page en http(s) sans
            // fragment (le lien y ajoute « #reset=… »), un mot de passe sans caractère de contrôle.
            const json& from = body["mail_from"];
            if (body.contains("mail_from") && !(from.is_string()
                && (from.as_string().empty() || valid_mail_address(normalized_mail_address(from.as_string())))))
            {
                error = "invalid value for mail_from: a mail address, or empty";
                return false;
            }
            const json& link = body["mail_link"];
            if (body.contains("mail_link"))
            {
                const std::string l = link.as_string();
                const bool web = l.compare(0, 7, "http://") == 0 || l.compare(0, 8, "https://") == 0;
                if (!(link.is_string() && plain_text(link, 2048) && (l.empty() || (web && l.find(' ') == std::string::npos
                    && l.find('#') == std::string::npos && l.find('?') == std::string::npos))))
                {
                    error = "invalid value for mail_link: an http(s) address without ? or #, or empty";
                    return false;
                }
            }
            if (body.contains("mail_secret") && !(body["mail_secret"].is_string() && plain_text(body["mail_secret"], 4096)))
            {
                error = "invalid value for mail_secret";
                return false;
            }
            return in_range("mail_port", 1, 65535) && one_of("web_search", { "wikipedia", "none" }) && boolean("web_access") && boolean("lan")
                && in_range("lan_port", 1024, 65535) && boolean("warm_history") && in_range("spin_us", 0, 100000)
                && in_range("gpu_prompt_tokens", 9, 1 << 20) && in_range("gpu_prompt_context", 0, 1 << 20)
                && in_range("draft_tokens", 0, 7) && boolean("apprentice")
                && one_of("language", { "auto", "fr" })
                && one_of("external_library", { "off", "docs", "all" })
                && one_of("kv_type", { "auto", "q8", "f16" })
                && one_of("engine", { "auto" })
                && one_of("accelerator", { "auto", "none" })
                && in_range("port", 1024, 65535) && in_range("threads", 0, 1024) && in_range("context", 0, 1 << 20)
                && in_range("max_sequences", 1, 64) && in_range("kv_mb", 0, 1 << 24)
                && in_range("device_mb", 0, 1 << 24)
                && in_range("reserve_gb", 0, 100000)
                && boolean("offline");
        }

        // Les flottants de la forme base64 d'un vecteur.
        std::vector<float> floats_of(const std::string& text)
        {
            const std::string bytes = base64_decode(text);
            std::vector<float> v(bytes.size() / sizeof(float));
            if (!v.empty()) std::memcpy(v.data(), bytes.data(), v.size() * sizeof(float));
            return v;
        }

        /*
            Calcule les vecteurs d'une liste de textes avec un modèle d'embedding déjà résolu, en
            bloquant jusqu'au résultat.  Même mécanique que handle_embeddings (soumission au moteur,
            attente des événements, abandon du client), mais sans HTTP : la route d'indexation
            (index_document) s'en sert pour embarquer le découpage ET les vecteurs côté service.
            Renvoie true et remplit vectors (un vecteur d'octets float par texte, dans l'ordre) ;
            renvoie false et remplit error en cas d'échec, true avec vectors vide si le client est
            parti (should_stop).  should_stop() est consulté entre les attentes pour arrêter tôt.
        */
        /*
            La question telle que la lit le modèle d'embedding (7.29.0, reprise de questionText de web/js/rag.js) :
            Qwen3 Embedding attend une consigne avant la question ; les passages, eux, sont lus tels quels.
        */
        std::string embedding_question(const std::string& model, const std::string& question)
        {
            std::string low = model;
            for (char& c : low) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            if (low.find("qwen3-embedding") != std::string::npos)
                return "Instruct: Given a question, retrieve the passages of the documents that answer it\nQuery:" + question;
            return question;
        }

        /*
            Les sources de la bibliothèque externe (external_library.h) que cette session peut chercher.  Les mails sont
            ceux de l'humain : à l'administrateur principal seulement, et jamais par la passerelle d'Internet.
        */
        std::vector<std::string> external_sources(service& svc, const httplib::Request& req, const profile& prof)
        {
            const std::string choice = svc.settings().get().external_library;
            std::vector<std::string> out;
            if (choice == "off") return out;
            out = { "tortuetech", "articles" };
            if (choice == "all" && !is_remote(req) && prof.id == svc.db().principal_admin()) out.push_back("mails");
            return out;
        }

        bool embed_texts(service& svc, const std::string& model, const std::vector<std::string>& texts,
            std::vector<std::vector<char>>& vectors, std::string& error,
            const std::function<bool()>& should_stop)
        {
            vectors.assign(texts.size(), {});
            if (texts.empty()) return true;
            json request = json::object();
            request["model"] = model;
            request["encoding_format"] = "base64";
            json input = json::array();
            for (const std::string& t : texts) input.push_back(t);
            request["input"] = std::move(input);
            auto ch = std::make_shared<event_channel>();
            uint64_t id = 0;
            if (!svc.engine().submit(request, [ch](int kind, const std::string& data) { ch->push(kind, data); }, id,
                    error))
                return false;
            std::pair<int, std::string> e;
            for (;;)
            {
                if (should_stop && should_stop())
                {
                    svc.engine().cancel(id);
                    vectors.clear();
                    return true;
                }
                if (ch->pop(e, 1000) && (e.first == GULLIVER_EVENT_DONE || e.first == GULLIVER_EVENT_ERROR)) break;
            }
            const json done = json::parse_or_null(e.second);
            if (e.first == GULLIVER_EVENT_ERROR)
            {
                error = done["message"].as_string();
                return false;
            }
            for (const auto& d : done["data"].elements())
            {
                const long long idx = d["index"].as_int(0);
                if (idx < 0 || static_cast<size_t>(idx) >= vectors.size()) continue;
                const std::string bytes = base64_decode(d["embedding"].as_string());
                vectors[idx].assign(bytes.begin(), bytes.end());
            }
            svc.record_usage(done);
            return true;
        }

        /*
            Une réponse entière du modèle de fond, pour le travail que le service fait lui-même (titres, 7.35.0) : la
            requête que la page envoyait (backgroundChat de web/js/status.js : gulliver-background, sans raisonnement,
            presence_penalty 0, température seulement quand elle est donnée), son texte rassemblé puis rogné comme
            en JavaScript.  En cas d'échec, status et code disent quoi répondre au client : 503 pendant que le
            service démarre ou que le modèle se charge (le client réessaie), 503 engine_busy, 404 sans modèle.
        */
        struct background_failure
        {
            int status = 500;
            std::string code;
            std::string message;
        };

        /*
            finish, quand il est donné, reçoit la raison d'arrêt du modèle ("stop", "length"…) : la page
            s'en sert pour couper un résumé arrêté par sa longueur à sa dernière phrase entière.
        */
        bool background_chat(service& svc, const json& messages, int max_tokens, double temperature, std::string& text,
            background_failure& failure, const std::function<bool()>& stop = {}, std::string* finish = nullptr)
        {
            json body = json::object();
            body["model"] = "gulliver-background";
            body["reasoning"] = false;
            body["max_tokens"] = static_cast<long long>(max_tokens);
            body["messages"] = messages;
            body["presence_penalty"] = 0LL;
            if (temperature >= 0) body["temperature"] = temperature;
            json request;
            std::string model_name;
            if (!engine_request(svc, body, request, failure.message, model_name))
            {
                const std::string phase = svc.starting_phase();
                if (!phase.empty() || svc.model_loading("gulliver-background"))
                {
                    failure.status = 503;
                    failure.code = phase.empty() ? "model_loading" : "starting";
                }
                else
                {
                    failure.status = model_name.empty() ? 404 : 400;
                    failure.code = model_name.empty() ? "model_not_found" : "";
                }
                return false;
            }
            auto ch = std::make_shared<event_channel>();
            uint64_t id = 0;
            int code = GULLIVER_OK;
            const auto kept = svc.book().open(std::as_const(request)["model"].as_string(), "background", false, request);
            if (!svc.engine().submit(request, [ch](int kind, const std::string& data) { ch->push(kind, data); }, id,
                    failure.message, &code))
            {
                kept->fail(code == GULLIVER_E_BUSY ? "engine_busy" : "refused", failure.message);
                failure.status = code == GULLIVER_E_BUSY ? 503 : 400;
                failure.code = code == GULLIVER_E_BUSY ? "engine_busy" : "";
                return false;
            }
            kept->engine_id(id);
            std::string out;
            std::pair<int, std::string> e;
            // Dix minutes au plus, comme backgroundTimeout de la page.
            const auto limit = std::chrono::steady_clock::now() + std::chrono::minutes(10);
            for (;;)
            {
                if (std::chrono::steady_clock::now() > limit)
                {
                    svc.engine().cancel(id);
                    failure.status = 504;
                    failure.code = "timeout";
                    failure.message = "the background model did not answer in time";
                    return false;
                }
                if (stop && stop())
                {
                    svc.engine().cancel(id);
                    failure.status = 499;
                    failure.code = "aborted";
                    failure.message = "the client left";
                    return false;
                }
                if (!ch->pop(e, 1000)) continue;
                kept->event(e.first, e.second);
                if (e.first == GULLIVER_EVENT_CONTENT) out += e.second;
                else if (e.first == GULLIVER_EVENT_DONE || e.first == GULLIVER_EVENT_ERROR) break;
            }
            const json done = json::parse_or_null(e.second);
            if (e.first == GULLIVER_EVENT_ERROR)
            {
                failure.status = 500;
                failure.code = done["code"].as_string();
                failure.message = done["message"].as_string();
                kept->fail(failure.code, failure.message);
                return false;
            }
            kept->done(done);
            svc.record_usage(done);
            if (finish) *finish = done["finish_reason"].as_string();
            text = js_trim(out);
            return true;
        }

        void send_background_failure(httplib::Response& res, const background_failure& f)
        {
            send_error(res, f.status, f.status == 400 ? "invalid_request_error" : "server_error", f.message, f.code);
            if (f.status == 503) res.set_header("Retry-After", "5");
        }

        /*
            Les vecteurs de textes, tels que les calcule l'interface OpenAI : "input" un texte ou
            une liste de textes (ou de listes de tokens), "encoding_format" float ou base64, et
            "dimensions" pour les modèles qui gardent leur sens une fois raccourcis.  Les
            requêtes de tous les clients partagent les passes du modèle d'embeddings.
        */
        void handle_embeddings(service& svc, const httplib::Request& req, httplib::Response& res)
        {
            json body;
            if (!parse_body(req, res, body)) return;
            const std::string requested = body["model"].as_string();
            const std::string model = svc.resolve_embedding_model(requested);
            if (model.empty())
            {
                const bool alias = requested.empty() || requested == "auto" || requested == "embedding"
                    || requested == "gulliver-embedding";
                if (send_not_ready(svc, res, alias ? std::string("embedding") : requested)) return;
                send_error(res, 404, "invalid_request_error", requested.empty() || requested == "auto"
                    ? std::string("no embedding model is active")
                    : "the embedding model '" + requested + "' is not active", "model_not_found");
                return;
            }
            const std::string format = body["encoding_format"].str("float");
            if (format != "float" && format != "base64")
            {
                send_error(res, 400, "invalid_request_error", "encoding_format must be float or base64");
                return;
            }
            json request = json::object();
            request["model"] = model;
            // Déplacés, non copiés : les textes d'une grosse requête ne restent qu'une fois en mémoire.
            request["input"] = std::move(body["input"]);
            if (body.contains("dimensions")) request["dimensions"] = body["dimensions"];
            auto ch = std::make_shared<event_channel>();
            uint64_t id = 0;
            std::string error;
            if (!svc.engine().submit(request, [ch](int kind, const std::string& data) { ch->push(kind, data); }, id,
                    error))
            {
                send_error(res, 400, "invalid_request_error", error);
                return;
            }
            // Le moteur garde sa propre copie de la requête : les documents construits ici disparaissent, avec leurs valeurs.
            body = json();
            request = json();
            release_values();
            std::pair<int, std::string> e;
            auto next_look = std::chrono::steady_clock::now();
            const std::function<void()> cancel = [&svc, id]() { svc.engine().cancel(id); };
            for (;;)
            {
                if (ch->pop(e, 1000) && (e.first == GULLIVER_EVENT_DONE || e.first == GULLIVER_EVENT_ERROR)) break;
                if (end_abandoned(svc, req, res, cancel, next_look)) return;
            }
            const json done = json::parse_or_null(e.second);
            if (e.first == GULLIVER_EVENT_ERROR)
            {
                send_error(res, 500, "server_error", done["message"].as_string(), done["code"].as_string());
                return;
            }
            json data = json::array();
            for (const auto& d : done["data"].elements())
            {
                json item = json::object();
                item["object"] = "embedding";
                item["index"] = d["index"];
                if (format == "base64")
                {
                    item["embedding"] = d["embedding"];
                }
                else
                {
                    json values = json::array();
                    for (float x : floats_of(d["embedding"].as_string())) values.push_back(static_cast<double>(x));
                    item["embedding"] = values;
                }
                data.push_back(item);
            }
            svc.record_usage(done);
            json out = json::object();
            out["object"] = "list";
            out["data"] = data;
            out["model"] = requested.empty() ? model : requested;
            json usage = json::object();
            usage["prompt_tokens"] = done["usage"]["prompt_tokens"];
            usage["total_tokens"] = done["usage"]["total_tokens"];
            out["usage"] = usage;
            send_json(res, 200, out);
        }

        uint64_t content_length(const httplib::Request& req)
        {
            const std::string v = req.get_header_value("Content-Length");
            return v.empty() ? 0 : std::strtoull(v.c_str(), nullptr, 10);
        }

        // Refuse une opération qui a besoin du réseau sur un ordinateur réglé hors ligne.
        bool refuse_offline(service& svc, httplib::Response& res)
        {
            if (!svc.settings().get().offline) return false;
            send_json(res, 409, ok_result(false, user_error().set("offline mode: the catalog, the updates and the "
                "models come from files (import)", "offline")));
            return true;
        }

        /*
            Les tokens de messages ou d'un texte pour un modèle, par le moteur ; la route /count et l'ajustement du
            prompt s'en servent.  status vaut 200, 400 quand le moteur refuse le compte, et 404 quand le relais n'est
            pas prêt (la réponse porte alors « reason »).
        */
        json count_tokens(service& svc, const json& body, int& status)
        {
            status = 200;
            json q = json::object();
            q["op"] = body["messages"].is_array() ? "count" : "tokenize";
            if (body["model"].as_string() == relay_model_id)
            {
                /*
                    Les tokens d'une discussion du relais tels que le modèle général du Mac les compte,
                    ou environ quatre octets par token sans lui, dans le contexte du modèle extérieur.
                */
                const json r = svc.relay_status();
                if (!r["ready"].as_bool(false))
                {
                    status = 404;
                    return r;
                }
                q["model"] = svc.resolve_model("general");
                if (body["messages"].is_array()) q["messages"] = body["messages"];
                if (body["text"].is_string()) q["text"] = body["text"];
                json counted = q["model"].as_string().empty() ? json() : svc.engine().query(q);
                json out = json::object();
                long long tokens = counted["tokens"].is_array() ? static_cast<long long>(counted["tokens"].size())
                    : counted["tokens"].as_int(-1);
                if (tokens < 0 || counted.contains("error"))
                {
                    const size_t bytes = body["messages"].is_array() ? body["messages"].dump().size()
                        : body["text"].as_string().size();
                    tokens = static_cast<long long>((bytes + 3) / 4);
                }
                out["tokens"] = tokens;
                out["context"] = r["context"];
                out["estimated"] = true;
                return out;
            }
            q["model"] = svc.resolve_model(body["model"].as_string());
            if (body["messages"].is_array()) q["messages"] = body["messages"];
            if (body["tools"].is_array()) q["tools"] = body["tools"];
            if (body["text"].is_string()) q["text"] = body["text"];
            json r = svc.engine().query(q);
            if (q["op"].as_string() == "tokenize" && r["tokens"].is_array())
                r["tokens"] = static_cast<long long>(r["tokens"].size());
            if (r.contains("error")) status = 400;
            return r;
        }

        // La réponse d'une route de l'accès au web (web_access.h) : son corps, ou son erreur avec son code.
        void send_web_reply(httplib::Response& res, const web_reply& r)
        {
            if (r.status == 200)
            {
                send_json(res, 200, r.body);
                return;
            }
            send_error(res, r.status, r.status >= 500 ? "server_error" : "invalid_request_error", r.message, r.code,
                r.param);
            if (r.retry_after > 0) res.set_header("Retry-After", std::to_string(r.retry_after));
        }

        /*
            Les textes de licence de l'installation se trouvent dans le dossier licenses des
            programmes : ceux des composants que contiennent les programmes (cmake/payload.cmake) et
            des runtimes des moteurs.  Un texte est désigné par son fichier, une entrée de ce
            dossier lue sans passer par aucun lien.
        */
        const uint64_t max_license_bytes = 1u << 20;

        struct license_component
        {
            const char* file;
            const char* name;
            const char* version;    // la version avec laquelle le service a été construit, vide s'il n'en a pas
        };

        const license_component license_components[] = {
            {"gulliver.txt", "Gulliver", GULLIVER_VERSION},
            {"dlib.txt", "dlib", ""},
            {"cpp-httplib.txt", "cpp-httplib", CPPHTTPLIB_VERSION},
            {"zlib.txt", "zlib", ZLIB_VERSION},
            {"sqlite.txt", "SQLite", SQLITE_VERSION}
        };

        // Indique si name peut être une entrée du dossier licenses : aucun séparateur, deux-points,
        // caractère de contrôle ni point initial, ce qui exclut "." et "..".
        bool license_file_name(const std::string& name)
        {
            if (name.empty() || name.size() > 255 || name[0] == '.') return false;
            for (const char ch : name)
            {
                const unsigned char c = static_cast<unsigned char>(ch);
                if (c < 0x20 || c == 0x7f || c == '/' || c == '\\' || c == ':') return false;
            }
            return true;
        }

        // Ouvre l'entrée name du dossier licenses sans passer par aucun lien : un fichier d'un seul nom
        // (aucun lien physique) et de max_license_bytes au plus.
        bool open_license(const std::string& folder, const std::string& name, link_free_file& f)
        {
            std::string why;
            return license_file_name(name) && f.open(join_path(folder, name), folder, why) && f.links() == 1
                && f.size() <= max_license_bytes;
        }

        // Les textes de licence de folder : [{"file", "name", "size", "version"}], "version" quand elle est connue.
        json license_list(const std::string& folder)
        {
            std::vector<std::string> entries = list_dir(folder);
            std::sort(entries.begin(), entries.end());
            json list = json::array();
            for (const auto& file : entries)
            {
                link_free_file f;
                if (!open_license(folder, file, f)) continue;
                json e = json::object();
                e["file"] = file;
                e["name"] = file.substr(0, file.rfind('.'));
                for (const auto& c : license_components)
                    if (file == c.file)
                    {
                        e["name"] = c.name;
                        if (*c.version) e["version"] = c.version;
                    }
                e["size"] = static_cast<unsigned long long>(f.size());
                list.push_back(e);
            }
            return list;
        }

        // Lit le texte entier d'une licence ouverte par open_license().
        bool read_license(link_free_file& f, std::string& text)
        {
            text.resize(static_cast<size_t>(f.size()));
            size_t done = 0;
            while (done < text.size())
            {
                const long long n = f.read(&text[done], text.size() - done);
                if (n <= 0) return false;
                done += static_cast<size_t>(n);
            }
            return true;
        }

        // Le dossier d'une portée de la bibliothèque : celui du profil, ou le dossier commun (portée vide).
        std::string library_dir(service& svc, const std::string& scope)
        {
            return scope.empty() ? svc.documents_dir() : svc.profile_documents_dir(scope);
        }

        // L'identifiant de document d'un fichier de la bibliothèque, distinct entre perso et commun.
        std::string library_doc_id(const std::string& scope, const std::string& name)
        {
            return (scope.empty() ? "commun/" : "perso/") + name;
        }

        /*
            Le disque du Mac est-il chiffré (FileVault) ?  R33 du guide ANSSI-PA-119 : les documents, les
            passages et leurs vecteurs sont rangés en clair dans le dossier de données ; seul le
            chiffrement du disque les protège d'un vol du Mac ou de son disque.  Lu par fdesetup (sans
            droits d'administration) au plus une fois par heure ; un disque non chiffré est signalé au
            journal et dans l'onglet Service.
        */
        bool disk_encrypted()
        {
            static std::mutex m;
            static int64_t checked = 0;
            static bool encrypted = true;
            std::lock_guard<std::mutex> lock(m);
            const int64_t now = now_unix();
            if (checked && now - checked < 3600) return encrypted;
            const bool first = checked == 0;
            checked = now;
            std::string out;
            if (FILE* f = popen("/usr/bin/fdesetup isactive 2>/dev/null", "r"))
            {
                char buf[64];
                while (fgets(buf, sizeof buf, f)) out += buf;
                pclose(f);
            }
            const bool was = encrypted;
            encrypted = out.compare(0, 4, "true") == 0;
            if (!encrypted && (first || was))
                log_warning("security: FileVault is off: the documents, passages and vectors of the data folder are "
                            "stored unencrypted on the disk (ANSSI-PA-119, R33)");
            return encrypted;
        }

        // Un événement de l'historique des documents (R26 du guide ANSSI-PA-119).
        void library_log(service& svc, const std::string& scope, const std::string& name, const std::string& action,
                         const std::string& by, const std::string& sha256, int64_t passages, const std::string& detail)
        {
            library_event e;
            e.time = now_unix(); e.scope = scope; e.name = name; e.action = action; e.by = by;
            e.sha256 = sha256; e.passages = passages; e.detail = detail;
            svc.db().add_library_event(e);
        }

        /*
            Un document dont l'entrée doit être validée avant qu'on y cherche (R25+ et R30 du guide
            ANSSI-PA-119) : un document où le contrôle d'entrée a trouvé un signe d'injection, et un
            document commun déposé par un profil qui n'est pas administrateur (il serait lu par tous).
            Un fichier posé par le Finder (by vide) l'a été par l'utilisateur du Mac.
        */
        bool needs_review(service& svc, const std::string& scope, const std::string& by, const guard_report& report)
        {
            if (!report.signs.empty()) return true;
            if (!scope.empty() || by.empty()) return false;
            profile p;
            return !(svc.db().find_profile(by, p) && p.admin);
        }

        // Indexe un fichier de la bibliothèque : extraction du texte, contrôle d'entrée, découpage, vecteurs,
        // rangement.  Un document à valider est rangé en quarantaine : ses passages sont prêts, mais la
        // recherche ne les lit qu'une fois cette empreinte validée.
        void index_library_file(service& svc, const std::string& scope, const std::string& name,
                                int64_t size, int64_t mtime, const std::string& model, const std::string& by)
        {
            library_doc prev;
            const bool known = svc.db().find_library_doc(scope, name, prev);
            library_doc d;
            d.scope = scope; d.name = name; d.size = size; d.mtime = mtime; d.by = by; d.indexed = now_unix();
            std::string bytes, text;
            if (size > static_cast<int64_t>(100ull << 20) || !read_file(join_path(library_dir(svc, scope), name), bytes, 100ull << 20))
            {
                d.state = "error"; d.error = "too-large";
                svc.db().put_library_doc(d, {});
                return;
            }
            d.sha256 = sha256_hex(bytes);
            // Une validation vaut pour ces octets-là : un fichier changé se valide de nouveau.
            if (known && prev.approved == d.sha256) { d.approved = prev.approved; d.approved_by = prev.approved_by; }
            guard_report report;
            try
            {
                text = guard_document(without_nul(extract_text(name, bytes)), report);
            }
            catch (const doc_error& e)
            {
                // Une image, un son : pas de texte à chercher.  Un PDF scanné se lit en le joignant.
                d.state = e.code == "unsupported" ? "skipped" : "error";
                d.error = e.code;
                svc.db().put_library_doc(d, {});
                return;
            }
            const std::string doc = library_doc_id(scope, name);
            const std::vector<rag_piece> pieces = rag_chunk(text);
            std::vector<chunk_record> records;
            for (size_t i = 0; i < pieces.size(); ++i)
            {
                chunk_record c;
                c.id = doc + ":" + std::to_string(i);
                c.owner = "library"; c.doc = doc; c.ordinal = static_cast<int64_t>(i);
                c.name = name; c.where = pieces[i].where; c.start = pieces[i].start; c.end = pieces[i].end;
                c.text = pieces[i].text;
                records.push_back(std::move(c));
            }
            int64_t vectors = 0;
            if (!model.empty())
            {
                // Le même texte que pour les pièces jointes (passage_text de l'indexation) : nom (où)\ntexte.
                for (size_t i = 0; i < records.size() && !svc.stopping(); i += 16)
                {
                    const size_t end = std::min(i + 16, records.size());
                    std::vector<std::string> texts;
                    for (size_t k = i; k < end; ++k)
                        texts.push_back(records[k].name + (records[k].where.empty() ? std::string() : " (" + records[k].where + ")")
                            + "\n" + records[k].text);
                    std::vector<std::vector<char>> vecs;
                    std::string error;
                    if (!embed_texts(svc, model, texts, vecs, error, [&svc]() { return svc.stopping(); })) break;
                    for (size_t k = 0; k < vecs.size(); ++k)
                    {
                        if (vecs[k].empty()) continue;
                        records[i + k].vector = std::move(vecs[k]);
                        records[i + k].model = model;
                        ++vectors;
                    }
                }
                if (svc.stopping()) return;   // rien de rangé : la passe suivante reprendra ce document
            }
            d.model = model; d.passages = static_cast<int64_t>(records.size()); d.vectors = vectors;
            d.warning = guard_codes(report);
            const bool review = needs_review(svc, scope, by, report) && d.approved != d.sha256;
            d.state = review ? "quarantine" : "indexed";
            svc.db().put_library_doc(d, records);
            // L'historique ne note un document qu'à son premier passage avec ces octets (pas à chaque modèle).
            if (!known || prev.sha256 != d.sha256 || prev.state != d.state)
                library_log(svc, scope, name, review ? "quarantined" : "indexed", by, d.sha256,
                    d.passages, d.warning.empty() ? std::string() : "signs: " + d.warning);
            log_info("library: " + doc + (review ? " put in quarantine" : " indexed") + ", "
                + std::to_string(records.size()) + " passages, " + std::to_string(vectors) + " vectors"
                + (d.warning.empty() ? std::string() : ", signs: " + d.warning)
                + (report.removed ? ", " + std::to_string(report.removed) + " invisible characters removed" : std::string()));
        }
    }

    void library_pass(service& svc)
    {
        const std::string model = svc.resolve_embedding_model(std::string());
        std::vector<std::string> scopes{ std::string() };
        for (const profile& p : svc.db().profiles()) scopes.push_back(p.id);
        for (const std::string& scope : scopes)
        {
            const std::string dir = library_dir(svc, scope);
            std::set<std::string> present;
            for (const std::string& name : dir_exists(dir) ? list_dir(dir) : std::vector<std::string>())
            {
                if (svc.stopping()) return;
                if (!document_name(name)) continue;
                struct stat st;
                if (stat(join_path(dir, name).c_str(), &st) != 0 || !S_ISREG(st.st_mode)) continue;
                present.insert(name);
                library_doc d;
                const bool known = svc.db().find_library_doc(scope, name, d);
                // Un document échoué ou sans texte n'est repris que si le fichier change ; un document
                // indexé l'est aussi quand le modèle d'embedding n'est plus le même.
                if (known && d.size == st.st_size && d.mtime == st.st_mtime
                    && (d.state != "indexed" || d.model == model))
                    continue;
                index_library_file(svc, scope, name, st.st_size, st.st_mtime, model, known ? d.by : std::string());
            }
            for (const library_doc& d : svc.db().library_docs(scope))
                if (!present.count(d.name))
                {
                    svc.db().remove_library_doc(scope, d.name);
                    library_log(svc, scope, d.name, "removed", std::string(), d.sha256, 0, "file gone from the folder");
                }
        }
    }

    void install_routes(httplib::Server& srv, service& svc)
    {
        service* s = &svc;

        // Les corps que les routes acceptent ; l'accès réseau est ouvert, sans mot de passe (fork pour macOS).
        srv.set_pre_routing_handler([s](const httplib::Request& req, httplib::Response& res) {
            auto refuse = [&](int status, const char* message) {
                res.status = status;
                res.set_header("Connection", "close");
                res.set_content(message, "text/plain");
                return httplib::Server::HandlerResponse::Handled;
            };
            /*
                Pseudalis (7.37.0) : ses routes changent des documents et lisent le coffre des
                originaux de tous, sans séparation par profil.  Elles suivent donc la règle des réglages
                (require_manager) : libres depuis le Mac, à l'administrateur depuis le réseau de la maison, jamais par
                la passerelle de Cloudflare, ni pour sa page.  Leurs corps sont ceux de Pseudalis (fichiers envoyés en
                multipart, jusqu'à la taille de ses réglages), vérifiés par lui.
            */
            if (pseudalis_host::is_route(req.path))
            {
                if (is_remote(req))
                {
                    send_error(res, 403, "invalid_request_error", "Pseudalis is not served through the Internet",
                        "admin_required");
                    return httplib::Server::HandlerResponse::Handled;
                }
                if (pseudalis_host::is_api(req.path)
                    && (!require_manager(*s, req, res) || s->pseudalis().body_refused(req, res)))
                    return httplib::Server::HandlerResponse::Handled;
                return httplib::Server::HandlerResponse::Unhandled;
            }
            // Les méthodes qui n'envoient pas de données ne prennent aucun corps, qu'httplib lirait en
            // entier avant que leurs gestionnaires tournent.  Tout autre corps est du JSON de longueur
            // connue, de 64 Mo au plus, hormis les modèles envoyés à leur propre route.
            const bool no_body = req.method == "GET" || req.method == "HEAD" || req.method == "DELETE"
                || req.method == "OPTIONS";
            if (no_body && (req.has_header("Transfer-Encoding") || content_length(req) > 0))
                return refuse(400, "this method takes no body");
            if (!(req.method == "POST" && (req.path == upload_route || req.path == documents_route)))
            {
                if (req.has_header("Transfer-Encoding")) return refuse(411, "the body must have a length");
                if (content_length(req) > max_json_body) return refuse(413, "the body is too large");
                if (content_length(req) > 0 && req.get_header_value("Content-Type").find("application/json") != 0)
                    return refuse(415, "the body must be application/json");
                // Un compte que ce thread a gardé d'une requête dont la réponse n'a jamais été écrite est rendu.
                if (holding_large_body)
                {
                    holding_large_body = false;
                    --large_bodies;
                }
                release_values();
                if (content_length(req) > large_body)
                {
                    if (large_bodies.fetch_add(1) >= max_large_bodies)
                    {
                        --large_bodies;
                        res.set_header("Retry-After", "2");
                        return refuse(503, "too many large bodies are being read at once: try again");
                    }
                    holding_large_body = true;
                }
            }
            return httplib::Server::HandlerResponse::Unhandled;
        });
        srv.set_post_routing_handler([](const httplib::Request& req, httplib::Response& res) {
            // Le corps de la requête est traité : les valeurs de son document sont rendues, son compte après la
            // réponse.
            release_values();
            if (holding_large_body)
            {
                holding_large_body = false;
                give_back_after_answer(req, res);
            }
            res.set_header("X-Content-Type-Options", "nosniff");
            res.set_header("Referrer-Policy", "no-referrer");
            res.set_header("Cross-Origin-Opener-Policy", "same-origin");
            if (req.path == "/sandbox.html")
            {
                /*
                    La page dans laquelle l'application web exécute le code de l'agent : encadrée
                    par l'application seule, dans une iframe dont le sandbox lui donne une origine
                    propre, pour que le code n'atteigne ni les données de l'application ni le
                    réseau.  Son script et les workers qu'il démarre peuvent évaluer du code.
                */
                res.set_header("X-Frame-Options", "SAMEORIGIN");
                res.set_header("Cross-Origin-Resource-Policy", "same-origin");
                res.set_header("Content-Security-Policy", "default-src 'none'; script-src 'self' blob: 'unsafe-eval'; "
                    "worker-src blob:; style-src 'unsafe-inline'; frame-ancestors 'self'; base-uri 'none'; "
                    "form-action 'none'");
                return;
            }
            res.set_header("X-Frame-Options", "DENY");
            // Le script du sandbox est chargé par une page d'une autre origine (opaque).
            const bool sandbox = req.path == "/js/sandbox.js";
            res.set_header("Cross-Origin-Resource-Policy", sandbox ? "cross-origin" : "same-origin");
            if (req.path.compare(0, 5, "/docs") == 0)
                res.set_header("Content-Security-Policy", "default-src 'self'; img-src 'self' data:; "
                    "style-src 'self' 'unsafe-inline'; script-src 'self'; connect-src 'self'; frame-ancestors 'none'");
            else
                res.set_header("Content-Security-Policy", "default-src 'self'; img-src 'self' data: blob:; "
                    "media-src 'self' blob:; style-src 'self' 'unsafe-inline'; script-src 'self'; font-src 'self' "
                    "data:; connect-src 'self'; worker-src 'self' blob:; frame-ancestors 'none'; base-uri 'none'; "
                    "form-action 'none'");
            if (req.path.compare(0, 4, "/v1/") == 0 || req.path.compare(0, 11, "/gulliver/v1") == 0
                || pseudalis_host::is_api(req.path))
                res.set_header("Cache-Control", "no-store");
        });
        srv.set_exception_handler([](const httplib::Request& req, httplib::Response& res, std::exception_ptr ep) {
            std::string what = "internal error";
            try
            {
                std::rethrow_exception(ep);
            }
            catch (const std::exception& e)
            {
                what = e.what();
            }
            catch (...)
            {
            }
            log_error("http: " + req.method + " " + req.path + ": " + what);
            send_error(res, 500, "server_error", what);
        });

        // Pseudalis, sous /pseudalis (7.37.0, host/pseudalis.h).
        s->pseudalis().install_routes(srv);

        // Interface compatible OpenAI.
        srv.Get("/v1/models", [s](const httplib::Request&, httplib::Response& res) {
            json list = json::array();
            const host_settings st = s->settings().get();
            const long long now = static_cast<long long>(now_unix());
            // Ce que lit chaque modèle et l'entreprise qui l'a fait ; un alias donne ceux de son modèle.
            const std::map<std::string, json> traits = s->loaded_traits();
            auto add_traits = [&traits](json& m, const std::string& id) {
                const auto t = traits.find(id);
                json inputs = json::array();
                inputs.push_back("text");
                m["inputs"] = t != traits.end() ? t->second["inputs"] : inputs;
                m["publisher"] = t != traits.end() ? t->second["publisher"] : json("");
            };
            for (const auto& id : s->engine().loaded_models())
            {
                json m = json::object();
                m["id"] = id;
                m["object"] = "model";
                m["created"] = now;
                m["owned_by"] = "gulliver";
                json roles = json::array();
                for (const auto& kv : st.active)
                    if (kv.second == id) roles.push_back(kv.first);
                m["roles"] = roles;
                add_traits(m, id);
                list.push_back(m);
            }
            for (const char* role : model_roles)
            {
                const std::string target = s->resolve_model(role);
                if (target.empty()) continue;
                json m = json::object();
                m["id"] = std::string("gulliver-") + role;
                m["object"] = "model";
                m["created"] = now;
                m["owned_by"] = "gulliver";
                m["alias_of"] = target;
                add_traits(m, target);
                list.push_back(m);
            }
            const std::string background = s->resolve_model("background");
            if (!background.empty())
            {
                json m = json::object();
                m["id"] = "gulliver-background";
                m["object"] = "model";
                m["created"] = now;
                m["owned_by"] = "gulliver";
                m["alias_of"] = background;
                add_traits(m, background);
                list.push_back(m);
            }
            const std::string embedder = s->resolve_embedding_model(std::string());
            if (!embedder.empty())
            {
                json m = json::object();
                m["id"] = std::string("gulliver-") + embedding_role;
                m["object"] = "model";
                m["created"] = now;
                m["owned_by"] = "gulliver";
                m["alias_of"] = embedder;
                add_traits(m, embedder);
                list.push_back(m);
            }
            // Le modèle extérieur du relais, une fois le relais prêt, sans son adresse.
            const json relay = s->relay_status();
            if (relay["ready"].as_bool(false))
            {
                json m = json::object();
                m["id"] = relay_model_id;
                m["object"] = "model";
                m["created"] = now;
                m["owned_by"] = relay["provider"];
                m["relay_of"] = relay["model"];
                json inputs = json::array();
                inputs.push_back("text");
                if (relay["image_mode"].as_string() != "none") inputs.push_back("image");
                m["inputs"] = inputs;
                m["publisher"] = relay["provider_name"];
                m["context_length"] = relay["context"];
                list.push_back(m);
            }
            json out = json::object();
            out["object"] = "list";
            out["data"] = list;
            send_json(res, 200, out);
        });
        srv.Post("/v1/chat/completions", [s](const httplib::Request& req, httplib::Response& res) {
            handle_completion(*s, req, res, true);
        });
        srv.Post("/v1/completions", [s](const httplib::Request& req, httplib::Response& res) {
            handle_completion(*s, req, res, false);
        });
        srv.Post("/v1/embeddings", [s](const httplib::Request& req, httplib::Response& res) {
            handle_embeddings(*s, req, res);
        });

        // Interface de l'application web.  Le statut dit à l'application web
        // si l'accès au web est disponible et quel est son fournisseur de recherche (web_capability()).
        srv.Get("/gulliver/v1/status", [s](const httplib::Request&, httplib::Response& res) {
            json status = s->status();
            status["web"] = web_capability(s->settings().get());
            status["disk_encrypted"] = disk_encrypted();
            send_json(res, 200, status);
        });
        // Le conseil de la dernière mesure de la semaine (fork pour macOS, 2026-11-22) : build/bench/hebdo/conseil.json
        // du dépôt (programme conseil, bench/conseil_main.cpp), pour la carte « Conseil » de l'onglet Modèles ; found false sans lui.
        srv.Get("/gulliver/v1/models/advice", [](const httplib::Request&, httplib::Response& res) {
            json o = json::object();
            o["found"] = false;
            // GULLIVER_ADVICE_FILE : un autre fichier, pour le banc de la page (son service d'essai a ses propres modèles).
            std::string root = carnet_root(), path = root.empty() ? std::string() : join_path(root, "build/bench/hebdo/conseil.json");
            if (const char* f = std::getenv("GULLIVER_ADVICE_FILE"))
            {
                path = f;
                const size_t slash = path.find_last_of('/');
                root = slash == std::string::npos ? std::string(".") : path.substr(0, slash);
            }
            std::string body;
            json advice;
            if (!path.empty() && read_file_link_free(path, root, body, 1u << 20)
                && json::parse(body, advice) && advice.is_object() && advice["advice"].is_array())
            {
                o = advice;
                o["found"] = true;
            }
            send_json(res, 200, o);
        });
        srv.Get("/gulliver/v1/models", [s](const httplib::Request& req, httplib::Response& res) {
            std::string lang = req.get_param_value("lang");
            if (lang.empty() || lang == "auto") lang = "fr";
            json o = s->models().overview(lang);
            // L'avis sur chaque modèle pour ce Mac (9.5.0, host/model_assess.h), que la page calculait elle-même.
            const uint64_t ram = read_memory_info().total;
            for (const char* key : { "models", "embedding_models" })
                if (o[key].is_array())
                    for (auto& m : o[key].elements()) m["assessment"] = assess_model(m, ram);
            const host_settings st = s->settings().get();
            o["free"] = static_cast<unsigned long long>(free_disk_space(s->models().models_dir()));
            o["offline"] = st.offline;
            json active = json::object(), selected = json::object();
            for (const auto& kv : s->effective_models(st)) active[kv.first] = kv.second;
            for (const auto& kv : st.active) selected[kv.first] = kv.second;
            o["active"] = active;
            o["selected"] = selected;
            json loaded = json::array();
            for (const auto& id : s->engine().loaded_models()) loaded.push_back(id);
            o["loaded"] = loaded;
            o["leaving"] = s->leaving_models();
            o["background"] = s->background_model();
            send_json(res, 200, o);
        });
        // Le débit du moteur, lu en direct par l'application (fork pour macOS).
        // Avec la température de la puce (host/thermal.h), pour l'affichage en direct.
        srv.Get("/gulliver/v1/speed", [s](const httplib::Request&, httplib::Response& res) {
            json o = s->speed();
            const chip_thermal t = read_chip_thermal();
            o["thermal_state"] = t.state;
            if (t.sensors > 0)
            {
                o["chip_temp_max"] = std::round(t.max_c * 10) / 10;
                o["chip_temp_mean"] = std::round(t.mean_c * 10) / 10;
            }
            send_json(res, 200, o);
        });
        // L'historique de la température de la puce (host/thermal.h), pour la page /temperature/.
        start_thermal_history(join_path(s->data_dir(), "thermal.tsv"));
        srv.Get("/gulliver/v1/thermal/history", [](const httplib::Request& req, httplib::Response& res) {
            int minutes = 60;
            if (req.has_param("minutes")) minutes = std::atoi(req.get_param_value("minutes").c_str());
            minutes = std::max(1, std::min(thermal_keep_minutes, minutes));
            json samples = json::array();
            for (const auto& t : thermal_history(minutes))
            {
                json o = json::object();
                o["t"] = t.time;
                o["max"] = std::round(t.max_c * 10) / 10;
                o["mean"] = std::round(t.mean_c * 10) / 10;
                o["state"] = t.state;
                if (t.cpu >= 0) o["cpu"] = std::round(t.cpu * 10) / 10;
                if (t.gpu >= 0) o["gpu"] = std::round(t.gpu * 10) / 10;
                samples.push_back(o);
            }
            json o = json::object();
            o["period"] = thermal_period;
            o["minutes"] = minutes;
            o["samples"] = samples;
            send_json(res, 200, o);
        });
        // Pseudalis ouvert dans ce service (7.38.0), pour passer d'une application à l'autre : sa page est /pseudalis/,
        // jamais par Internet.  Le service séparé de Pseudalis n'existe plus (7.46.0, fusion, phase 3).
        srv.Get("/gulliver/v1/pseudalis", [s](const httplib::Request& req, httplib::Response& res) {
            json o = json::object();
            o["inside"] = !is_remote(req) && s->pseudalis().is_open();
            send_json(res, 200, o);
        });
        // Le carnet du portage (fork pour macOS, host/carnet.h) : son sommaire, puis un fichier de sa liste.
        srv.Get("/gulliver/v1/carnet", [](const httplib::Request&, httplib::Response& res) {
            send_json(res, 200, carnet_index());
        });
        srv.Get("/gulliver/v1/carnet/file", [](const httplib::Request& req, httplib::Response& res) {
            std::string data, type;
            if (!carnet_file(req.get_param_value("path"), data, type))
            {
                send_error(res, 404, "invalid_request_error", "no such document in the notebook", "not_found");
                return;
            }
            res.set_content(data, type);
        });
        // La réserve des modèles (fork pour macOS) : ce qu'elle garde, et son vidage.
        srv.Get("/gulliver/v1/reserve", [s](const httplib::Request&, httplib::Response& res) {
            send_json(res, 200, s->models().reserve_status());
        });
        srv.Delete("/gulliver/v1/reserve", [s](const httplib::Request& req, httplib::Response& res) {
            if (!require_manager(*s, req, res)) return;
            uint64_t freed = 0;
            const size_t removed = s->models().clear_reserve(freed);
            json o = ok_result(true);
            o["removed"] = static_cast<unsigned long long>(removed);
            o["freed"] = static_cast<unsigned long long>(freed);
            send_json(res, 200, o);
        });
        srv.Get("/gulliver/v1/usage", [s](const httplib::Request&, httplib::Response& res) {
            json o = json::object();
            o["days"] = s->db().usage(30);
            send_json(res, 200, o);
        });
        /*
            Le tableau de bord (web/tableau/, docs/plan-monitoring.md).  Ce qui dit quand Gulliver a servi ne sort pas de la
            maison : par Internet, state perd les demandes, et les autres routes sont refusées.  Les textes des demandes,
            de tous les profils et programmes, suivent la règle de l'administration (demande de l'humain, 2026-12-31, qui
            accepte que toute la maison les lise tant que la connexion est suspendue) : ils se réserveront à
            l'administrateur dès que les mots de passe reviendront.
        */
        srv.Get("/gulliver/v1/state", [s](const httplib::Request& req, httplib::Response& res) {
            send_json(res, 200, s->state(false, is_remote(req)));
        });
        srv.Get("/gulliver/v1/state/stream", [s](const httplib::Request& req, httplib::Response& res) {
            if (!at_home(req, res)) return;
            if (!s->feed().subscribe())
            {
                send_error(res, 503, "server_error", "too many pages follow the state", "too_many_pages");
                res.set_header("Retry-After", "30");
                return;
            }
            res.set_header("X-Accel-Buffering", "no");
            auto seen = std::make_shared<uint64_t>(0);
            res.set_chunked_content_provider("text/event-stream",
                [s, seen](size_t, httplib::DataSink& sink) {
                    const auto text = s->feed().next(*seen, std::chrono::seconds(5));
                    if (s->stopping() || !sink.is_writable()) return false;
                    const std::string line = text ? "data: " + *text + "\n\n" : std::string(": keep-alive\n\n");
                    return sink.write(line.data(), line.size());
                },
                [s](bool) { s->feed().unsubscribe(); });
        });
        srv.Get("/gulliver/v1/requests", [s](const httplib::Request& req, httplib::Response& res) {
            if (!at_home(req, res)) return;
            const bool texts = req.get_param_value("texts") == "1";
            if (texts && !require_manager(*s, req, res)) return;
            send_json(res, 200, s->book().list(texts));
        });
        srv.Get(R"(/gulliver/v1/requests/(\d{1,12}))", [s](const httplib::Request& req, httplib::Response& res) {
            if (!at_home(req, res) || !require_manager(*s, req, res)) return;
            const json o = s->book().detail(std::stoll(req.matches[1].str()));
            if (o.is_null()) send_error(res, 404, "invalid_request_error", "this request is not kept", "not_found");
            else send_json(res, 200, o);
        });
        srv.Get("/gulliver/v1/engines", [s](const httplib::Request&, httplib::Response& res) {
            send_json(res, 200, s->engines());
        });
        // Les textes de licence de l'installation, en lecture seule : leur liste, et chaque texte par son fichier.
        const std::string licenses = join_path(svc.program_dir(), "licenses");
        srv.Get("/gulliver/v1/licenses", [licenses](const httplib::Request&, httplib::Response& res) {
            send_json(res, 200, license_list(licenses));
        });
        srv.Get(R"(/gulliver/v1/licenses/(.+))", [licenses](const httplib::Request& req, httplib::Response& res) {
            const std::string name = req.matches[1];
            if (!license_file_name(name))
            {
                send_error(res, 400, "invalid_request_error", "a license text is named by a file of the licenses "
                    "folder", "invalid_license");
                return;
            }
            const std::vector<std::string> entries = list_dir(licenses);
            link_free_file f;
            std::string text;
            if (std::find(entries.begin(), entries.end(), name) == entries.end() || !open_license(licenses, name, f)
                || !read_license(f, text))
            {
                send_error(res, 404, "invalid_request_error", "no license text " + name, "license_not_found");
                return;
            }
            res.status = 200;
            res.set_content(text, "text/plain; charset=utf-8");
        });
        /*
            L'extraction du texte d'un document, côté service (host/doc_extract.{h,cpp}) : le
            navigateur n'a plus à lire les formats lui-même.  Corps {name, bytes} (les octets du
            fichier en base64) → {text, format}.  En cas d'échec, 422 avec le code de doc_error
            (pdf-images, pdf-password, pdf-invalid, pdf-reader, legacy, unsupported, too-large, …),
            que la page connaît déjà (web/js/files.js).  Un PDF scanné lève "pdf-images" : la page
            demande alors ses pages en images pour le modèle de vision (route /extract/pages).

            Corps {document} à la place de {name, bytes} (fork) : le service lit lui-même ce fichier
            du dossier des documents du Mac, sans qu'il fasse l'aller-retour par le navigateur (un
            téléphone en 4G le téléchargeait puis le renvoyait).  Un nom invalide ou absent : 404 ;
            un fichier de plus de 100 Mo : 422 too-large, comme pour des octets envoyés.
        */
        // Le fichier d'une extraction : {document} (lu dans le dossier des documents du Mac) ou {name, bytes}.
        // Faux, la réponse d'erreur déjà écrite, quand le document est absent, piégé ou trop gros.
        auto extract_source = [s](const httplib::Request& req, const json& body, httplib::Response& res,
                                  std::string& name, std::string& bytes) {
            name = body.contains("name") ? body["name"].as_string() : std::string();
            if (!body.contains("document"))
            {
                bytes = base64_decode(body.contains("bytes") ? body["bytes"].as_string() : std::string());
                return true;
            }
            // Un document de la bibliothèque : celle du profil de la session, ou la commune ({shared: true}).
            profile prof;
            if (!resolve_profile(*s, req, res, prof)) return false;
            const bool shared = body.contains("shared") && body["shared"].as_bool(false);
            name = body["document"].as_string();
            const std::string path = join_path(shared ? s->documents_dir() : s->profile_documents_dir(prof.id), name);
            struct stat st;
            if (!document_name(name) || stat(path.c_str(), &st) != 0 || !S_ISREG(st.st_mode))
            {
                send_error(res, 404, "invalid_request_error", "no such document", "document_not_found");
                return false;
            }
            // La limite de doc_extract (max_file_bytes, 100 Mo), vérifiée avant de lire le fichier.
            if (static_cast<uint64_t>(st.st_size) > (100ull << 20))
            {
                send_error(res, 422, "invalid_request_error", "Fichier trop volumineux", "too-large");
                return false;
            }
            if (!read_file(path, bytes, 100ull << 20))
            {
                send_error(res, 404, "invalid_request_error", "no such document", "document_not_found");
                return false;
            }
            return true;
        };
        srv.Post("/gulliver/v1/extract", [extract_source](const httplib::Request& req, httplib::Response& res) {
            json body;
            if (!parse_body(req, res, body)) return;
            std::string name, bytes;
            if (!extract_source(req, body, res, name, bytes)) return;
            try
            {
                // Le contrôle d'entrée (R25 du guide ANSSI-PA-119) : le texte sans ses caractères invisibles,
                // et les signes d'injection trouvés, que la page signale avant d'envoyer le document.
                guard_report report;
                const std::string text = guard_document(without_nul(extract_text(name, bytes)), report);
                json out = json::object();
                out["text"] = text;
                if (!report.signs.empty())
                {
                    json signs = json::array();
                    for (const std::string& x : report.signs) signs.push_back(x);
                    out["warnings"] = signs;
                }
                // Le format affiché : l'extension en majuscules, PDF pour un PDF (nom ou octets).
                std::string fmt;
                const size_t dot = name.find_last_of('.');
                if (dot != std::string::npos) { fmt = name.substr(dot + 1); for (char& c : fmt) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c))); }
                if (bytes.size() >= 5 && bytes.compare(0, 5, "%PDF-") == 0) fmt = "PDF";
                if (fmt.empty()) fmt = "TXT";
                out["format"] = fmt;
                send_json(res, 200, out);
            }
            catch (const doc_error& e)
            {
                // Pour un PDF scanné (pdf-images), la page a besoin du nombre de pages pour les
                // rendre en images : on le remonte dans un champ "pages" de l'erreur (lu du message
                // « the PDF has N pages of images »).
                if (e.code == "pdf-images")
                {
                    long long pages = 0;
                    for (char c : std::string(e.what())) { if (c >= '0' && c <= '9') pages = pages * 10 + (c - '0'); else if (pages) break; }
                    json err = json::object();
                    json inner = json::object();
                    inner["message"] = std::string(e.what());
                    inner["type"] = "invalid_request_error";
                    inner["code"] = e.code;
                    inner["pages"] = pages;
                    err["error"] = inner;
                    res.status = 422;
                    res.set_content(err.dump(), "application/json");
                    return;
                }
                send_error(res, 422, "invalid_request_error", e.what(), e.code);
            }
        });
        /*
            Les pages d'un PDF en images (fork, 2026-11-25), pour un PDF numérisé que lit un modèle
            de vision : le service les dessine par CoreGraphics (host/pdf_render.{h,cpp}), à la
            place de pdf.js dans la page.  Corps {name, bytes} ou {document}, comme /extract, plus
            side (le plus grand côté en pixels, 64 à 4 096, 1 536 par défaut) et limit (le nombre de
            premières pages, 1 à 64, 64 par défaut) → {pages, images: [{data, width, height}]},
            pages comptant toutes les pages du fichier et data étant un JPEG en base64.  En cas
            d'échec, 422 avec le code de doc_error (pdf-invalid, pdf-password, pdf-render).
        */
        srv.Post("/gulliver/v1/extract/pages", [extract_source](const httplib::Request& req, httplib::Response& res) {
            json body;
            if (!parse_body(req, res, body)) return;
            std::string name, bytes;
            if (!extract_source(req, body, res, name, bytes)) return;
            const int side = body.contains("side") ? static_cast<int>(body["side"].as_int(1536)) : 1536;
            const int limit = body.contains("limit") ? static_cast<int>(body["limit"].as_int(64)) : 64;
            if (side < 64 || side > 4096 || limit < 1 || limit > 64)
            {
                send_error(res, 400, "invalid_request_error", "side must be 64 to 4096 and limit 1 to 64", "invalid_value");
                return;
            }
            try
            {
                int total = 0;
                const auto pages = render_pdf_pages(bytes, side, limit, total);
                json images = json::array();
                for (const auto& p : pages)
                {
                    json one = json::object();
                    one["data"] = base64_encode(p.jpeg);
                    one["width"] = p.width;
                    one["height"] = p.height;
                    images.push_back(one);
                }
                json out = json::object();
                out["pages"] = total;
                out["images"] = images;
                send_json(res, 200, out);
            }
            catch (const doc_error& e)
            {
                send_error(res, 422, "invalid_request_error", e.what(), e.code);
            }
        });

        /*
            La coloration du code des réponses (fork, 2026-11-25) : le service rend le HTML de chaque
            bloc (host/highlight.{h,cpp}), à la place de highlight.js dans la page.  Corps {blocks:
            [{code, language}]} → {blocks: [{html, language}]}, dans le même ordre ; language vide :
            le langage est deviné, et la réponse dit lequel ("" pour aucun, le texte échappé seul).
            Au plus 64 blocs et 2 Mo de code par requête (400 sinon).
        */
        /*
            Le Markdown des réponses en HTML (host/markdown.cpp, 2026-11-27) : {texts: [...], live?} →
            {html: [...]}, 64 textes et 8 Mo au plus (les documents du carnet passent aussi par là).  live pour une réponse en cours d'écriture.  Le HTML
            est sûr par construction ; la page le met tel quel dans le fil.
        */
        /*
            Le titre d'une discussion, écrit par le modèle de fond d'après sa première question (7.35.0, morceau 8 de
            l'inventaire du JavaScript ; askTitle de web/js/background.js, retiré de la page) : {question} ->
            {title}.  La demande et ses exemples, le nettoyage du titre et sa vérification sont ceux de la page
            (host/titles.h) ; un titre qui répète la question est redemandé une fois, avec d'autres mots et une
            température de 0,7.  Un titre vide laisse à la page le début de la question.
        */
        srv.Post("/gulliver/v1/title", [s](const httplib::Request& req, httplib::Response& res) {
            json body;
            if (!parse_body(req, res, body)) return;
            const std::string question = body["question"].as_string();
            if (question.empty() || question.size() > 64 * 1024)
            {
                send_error(res, 400, "invalid_request_error", "question must be a text of 1 to 65536 bytes", "", "question");
                return;
            }
            std::string answer;
            background_failure failure;
            if (!background_chat(*s, title_messages(question, false), 24, -1, answer, failure))
            {
                send_background_failure(res, failure);
                return;
            }
            const std::string first = clean_title(answer);
            std::string title = first;
            if (poor_title(first, question))
            {
                if (!background_chat(*s, title_messages(question, true), 24, 0.7, answer, failure))
                {
                    send_background_failure(res, failure);
                    return;
                }
                const std::string second = clean_title(answer);
                title = poor_title(second, question) && !first.empty() ? first : second;
            }
            json o = json::object();
            o["title"] = title;
            send_json(res, 200, o);
        });
        /*
            Le résumé d'une longue discussion, écrit par le modèle de fond (9.2.0, morceau 8 de l'inventaire du
            JavaScript ; compact et summarize de web/js/context.js, retirés de la page) :
            {messages, from, to, previous, room, scale, context, write_rate, conversation?} -> {summary, parts}.
            Les échanges [from, to) sont réécrits dans le résumé previous, par parties qui tiennent dans le
            contexte du modèle de fond, les plus anciennes d'abord ; la transcription, le découpage, la consigne
            et le nettoyage sont ceux de la page (host/summary.h).  room, scale, context et write_rate viennent
            de la page, qui tient le contexte de travail et le débit du modèle de fond (comme memory/update prend
            context et read_rate).  Un résumé vide est une erreur, comme dans la page.  La route s'arrête quand
            le client part, et deux onglets ouverts sur la même discussion n'en lancent pas deux à la fois.
        */
        srv.Post("/gulliver/v1/summary", [s](const httplib::Request& req, httplib::Response& res) {
            json body;
            if (!parse_body(req, res, body)) return;
            if (req.body.size() > 4 * 1024 * 1024)
            {
                send_error(res, 413, "invalid_request_error", "the exchanges must be 4 MiB at most", "", "messages");
                return;
            }
            /*
                Toutes les valeurs du corps sont lues d'abord : body["…"] sur une clé absente l'ajoute, ce qui
                invaliderait une référence prise avant sur un autre champ du même objet (voir la route markdown).
                La référence sur messages n'est donc prise qu'après.
            */
            const long from = static_cast<long>(body["from"].as_double(0));
            const long to = static_cast<long>(body["to"].as_double(0));
            const long room = static_cast<long>(body["room"].as_double(0));
            const double scale = body["scale"].as_double(0);
            const long context = static_cast<long>(body["context"].as_double(0));
            // Sans débit donné, celui que la page prend par défaut (writeRate de web/js/context.js).
            const double write_rate = body["write_rate"].as_double(10);
            const std::string previous = body["previous"].as_string();
            const std::string conversation = body["conversation"].as_string();
            if (!body["messages"].is_array() || body["messages"].size() > 4096)
            {
                send_error(res, 400, "invalid_request_error", "messages must be an array of 4096 messages at most",
                    "invalid_value", "messages");
                return;
            }
            const json& messages = body["messages"];
            const long count = static_cast<long>(messages.size());
            if (from < 0 || to <= from || to > count)
            {
                send_error(res, 400, "invalid_request_error", "from and to must bound the exchanges to summarize",
                    "invalid_value", "to");
                return;
            }
            if (room <= 0 || scale <= 0 || context <= 128 || write_rate < 0)
            {
                send_error(res, 400, "invalid_request_error",
                    "room, scale and context must be positive, and write_rate zero or more", "invalid_value", "room");
                return;
            }
            // Un seul résumé à la fois par discussion : deux onglets ouverts sur elle ne la compactent pas deux fois.
            static std::mutex busy_lock;
            static std::set<std::string> busy;
            if (!conversation.empty())
            {
                std::lock_guard<std::mutex> lock(busy_lock);
                if (!busy.insert(conversation).second)
                {
                    send_error(res, 409, "invalid_request_error", "this conversation is being summarized",
                        "summary_busy");
                    return;
                }
            }
            struct release_busy
            {
                std::string id;
                ~release_busy()
                {
                    if (id.empty()) return;
                    std::lock_guard<std::mutex> lock(busy_lock);
                    busy.erase(id);
                }
            } release{ conversation };
            // most, limit et le rabat de room dans l'ordre de la page : limit se mesure sur la place demandée,
            // et non sur celle que le contexte du modèle de fond laisse.
            const long most = std::max(384L,
                std::min(1536L, static_cast<long>(std::floor(summary_seconds * write_rate))));
            const long limit = std::max(128L,
                std::min(most, static_cast<long>(std::floor(summary_share * static_cast<double>(room)))));
            const long place = std::min(room, context - 64);
            const std::function<bool()> stop = [&req]() { return client_left(req); };
            std::string summary = previous;
            long parts = 0;
            for (long i = from; i < to;)
            {
                const summary_part part = next_summary_part(messages, i, to, place, limit, scale, summary);
                if (part.to <= i)
                {
                    send_error(res, 500, "api_error", "the exchanges could not be divided", "summary_failed");
                    return;
                }
                json request = json::array();
                json system = json::object(), user = json::object();
                system["role"] = "system";
                system["content"] = summary_instructions(static_cast<long>(std::floor(limit * 0.6)));
                user["role"] = "user";
                user["content"] = (summary.empty() ? std::string()
                                                   : "<previous_summary>\n" + summary + "\n</previous_summary>\n\n")
                    + "<exchanges>\n" + part.transcript + "\n</exchanges>";
                request.push_back(system);
                request.push_back(user);
                std::string answer, finish;
                background_failure failure;
                if (!background_chat(*s, request, static_cast<int>(limit), -1, answer, failure, stop, &finish))
                {
                    send_background_failure(res, failure);
                    return;
                }
                // Un résumé qui répète ses lignes, écrit par un modèle qui a bouclé, garde chacune d'elles une fois.
                std::string text = distinct_lines(answer);
                if (text.empty())
                {
                    send_error(res, 500, "api_error", "the background model wrote an empty summary", "empty_summary");
                    return;
                }
                // Un résumé arrêté par sa longueur se termine par sa dernière phrase entière.
                if (finish == "length") text = keep_start(text, js_length(text) - 1);
                summary = text;
                i = part.to;
                ++parts;
            }
            json o = json::object();
            o["summary"] = summary;
            o["parts"] = static_cast<long long>(parts);
            send_json(res, 200, o);
        });
        srv.Post("/gulliver/v1/markdown", [](const httplib::Request& req, httplib::Response& res) {
            json body;
            if (!parse_body(req, res, body)) return;
            // live est lu sans ajouter de clé : body["…"] sur une clé absente l'ajoute, et une référence prise
            // avant dans le même objet ne vaudrait plus rien.
            markdown_options options;
            options.live = body.contains("live") && body["live"].as_bool(false);
            if (!body.contains("texts"))
            {
                send_error(res, 400, "invalid_request_error", "texts must be an array of 64 texts at most", "invalid_value");
                return;
            }
            const json& texts = body["texts"];
            if (!texts.is_array() || texts.size() > 64)
            {
                send_error(res, 400, "invalid_request_error", "texts must be an array of 64 texts at most", "invalid_value");
                return;
            }
            size_t total = 0;
            json out = json::array();
            for (size_t i = 0; i < texts.size(); ++i)
            {
                const std::string text = texts[i].as_string();
                total += text.size();
                if (total > (8u << 20))
                {
                    send_error(res, 400, "invalid_request_error", "more than 8 MB of text", "too-large");
                    return;
                }
                out.push_back(json(markdown_to_html(text, options)));
            }
            json r = json::object();
            r["html"] = out;
            send_json(res, 200, r);
        });
        srv.Post("/gulliver/v1/highlight", [](const httplib::Request& req, httplib::Response& res) {
            json body;
            if (!parse_body(req, res, body)) return;
            const json& blocks = body["blocks"];
            if (!blocks.is_array() || blocks.size() > 64)
            {
                send_error(res, 400, "invalid_request_error", "blocks must be an array of 64 blocks at most", "invalid_value");
                return;
            }
            size_t total = 0;
            json out = json::array();
            for (size_t i = 0; i < blocks.size(); ++i)
            {
                const json& b = blocks[i];
                const std::string code = b["code"].as_string();
                total += code.size();
                if (total > (2u << 20))
                {
                    send_error(res, 400, "invalid_request_error", "more than 2 MB of code", "too-large");
                    return;
                }
                std::string used;
                json one = json::object();
                one["html"] = highlight_code(code, b["language"].as_string(), &used);
                one["language"] = used;
                out.push_back(one);
            }
            json r = json::object();
            r["blocks"] = out;
            send_json(res, 200, r);
        });

        srv.Post("/gulliver/v1/count", [s](const httplib::Request& req, httplib::Response& res) {
            json body;
            if (!parse_body(req, res, body)) return;
            int status = 200;
            const json r = count_tokens(*s, body, status);
            if (status == 404)
                send_error(res, 404, "invalid_request_error", r["reason"].as_string(), "relay_unavailable");
            else
                send_json(res, status, r);
        });
        /*
            Le prompt d'une discussion ajusté au contexte du modèle (9.3.1, host/prompt.h : fit_context), à la place de
            la page.  Corps {model, conversation: {messages, contextStart, summary, day, memory, incognito,
            knowledgeSearch}, system, media: {read, urls}, measured: {image: tokens}, reserve, cuts, spare, tools,
            probe} ; réponse {messages, tokens, context, cuts, trimmed, overflow, next_start, fits, scale}.  system
            est le texte du message système, ou ce qu'il faut pour le composer (system_from_json, 9.33.0).  Elle ne
            fait que le calcul : écrire un résumé, déplacer le début de la discussion et réindexer restent à la page,
            qui rappelle la route avec les coupes rendues.  Avec probe, un seul compte : la liste rendue, et fits dit
            si elle tient.
        */
        srv.Post("/gulliver/v1/profile/prompt", [s](const httplib::Request& req, httplib::Response& res) {
            profile prof;
            if (!resolve_profile(*s, req, res, prof)) return;
            json body;
            if (!parse_body(req, res, body)) return;
            if (!body["conversation"].is_object() || !body["conversation"]["messages"].is_array()
                || !body["model"].is_string() || body["model"].as_string().empty())
            {
                send_error(res, 400, "invalid_request_error", "conversation (with messages) and model are required");
                return;
            }
            fit_request fit;
            fit.conversation = body["conversation"];
            fit.system = system_from_json(body["system"], fit.conversation);
            fit.media = media_from_json(body["media"]);
            fit.measured = measured_from_json(body["measured"]);
            fit.reserve = static_cast<long>(body["reserve"].as_double(0));
            cuts_from_json(body["cuts"], fit.kept);
            fit.spare = body["spare"].as_double(0);
            fit.probe = body["probe"].as_bool(false);
            const std::string model = body["model"].as_string();
            const json tools = body["tools"].is_array() ? body["tools"] : json();
            const fit_result done = fit_context(fit, [&](const json& list) {
                json one = json::object();
                one["model"] = model;
                one["messages"] = list;
                if (tools.is_array()) one["tools"] = tools;
                int status = 200;
                return count_tokens(*s, one, status);
            });
            json out = json::object();
            out["messages"] = done.messages;
            out["tokens"] = done.tokens;
            out["context"] = static_cast<double>(done.context);
            out["cuts"] = cuts_to_json(done.cuts);
            out["trimmed"] = done.trimmed;
            out["overflow"] = done.overflow;
            out["next_start"] = static_cast<double>(done.next_start);
            out["fits"] = done.fits;
            out["scale"] = done.scale;
            send_json(res, 200, out);
        });
        /*
            La mesure du contexte d'une discussion (9.33.0, host/prompt.h : measure_context), sans rien raccourcir : la
            ligne du contexte sous la zone de saisie, l'aperçu de la prochaine question et la compression en
            arrière-plan.  Corps {model, conversation, system, images, measured, reserve, compaction, tools} ; réponse
            {messages, weights, tokens, estimated, context, room, scale, next_start}, context valant 0 quand le moteur
            n'a pas pu compter.  Avec compaction, next_start dit où la discussion devrait commencer, ou -1.
        */
        srv.Post("/gulliver/v1/profile/context", [s](const httplib::Request& req, httplib::Response& res) {
            profile prof;
            if (!resolve_profile(*s, req, res, prof)) return;
            json body;
            if (!parse_body(req, res, body)) return;
            if (!body["conversation"].is_object() || !body["conversation"]["messages"].is_array()
                || !body["model"].is_string() || body["model"].as_string().empty())
            {
                send_error(res, 400, "invalid_request_error", "conversation (with messages) and model are required");
                return;
            }
            const std::string model = body["model"].as_string();
            const json tools = body["tools"].is_array() ? body["tools"] : json();
            send_json(res, 200, context_reply(body, [&](const json& list) {
                json one = json::object();
                one["model"] = model;
                one["messages"] = list;
                if (tools.is_array()) one["tools"] = tools;
                int status = 200;
                return count_tokens(*s, one, status);
            }));
        });
        /*
            L'accès au web du mode agent (web_access.h) : routes locales de l'application web, de
            l'origine du reste de l'interface, refusées tant que le service travaille hors ligne
            ou une fois que l'administrateur a désactivé l'accès au web.
        */
        srv.Post("/gulliver/v1/web/search", [s](const httplib::Request& req, httplib::Response& res) {
            json body;
            if (!parse_body(req, res, body)) return;
            send_web_reply(res, web_search(body, s->settings().get()));
        });
        srv.Post("/gulliver/v1/web/fetch", [s](const httplib::Request& req, httplib::Response& res) {
            json body;
            if (!parse_body(req, res, body)) return;
            send_web_reply(res, web_fetch(body, s->settings().get()));
        });
        /*
            Le contrôle d'entrée du texte d'une page web (7.28.0, guide ANSSI-PA-119, R25) : la page lit le HTML
            (titre, texte, liens) et envoie ici ce qu'elle va donner au modèle, avant de le lui donner.  Corps
            {"texts": [chaîne…]} (16 au plus, 4 Mo en tout) ; réponse {"texts": [les mêmes, sans leurs caractères
            invisibles], "warnings": [signes trouvés dans l'un d'eux, sans doublon]}.  Les PDF du web passent par
            /extract, qui fait le même contrôle.
        */
        /*
            La recherche par les mots dans des documents donnés (7.30.0, host/text_search.h) : ceux qu'une discussion a
            joints en entier, que le service n'indexe pas.  Corps {"documents": [{"name", "text"}…] (64 au plus,
            16 Mo de texte en tout), "query", "limit" (40 au plus, 5 par défaut)} ; réponse {"passages": [{"name",
            "start", "text", "score"}…]}, le meilleur d'abord.
        */
        srv.Post("/gulliver/v1/texts/search", [](const httplib::Request& req, httplib::Response& res) {
            json body;
            if (!parse_body(req, res, body)) return;
            const json& docs = body["documents"];
            size_t total = 0;
            bool valid = docs.is_array() && docs.size() <= 64 && (!body.contains("query") || body["query"].is_string());
            std::vector<named_text> list;
            if (valid)
                for (const auto& d : docs.elements())
                {
                    valid = valid && d.is_object() && d["text"].is_string();
                    if (!valid) break;
                    total += d["text"].as_string().size();
                    list.push_back({ d["name"].str(), d["text"].as_string() });
                }
            if (!valid || total > (16u << 20))
            {
                send_error(res, 400, "invalid_request_error",
                    "documents must be a list of 64 objects {name, text} at most, 16 MB of text in all", "invalid_documents",
                    "documents");
                return;
            }
            const int limit = static_cast<int>(std::max<long long>(1, std::min<long long>(body["limit"].as_int(5), 40)));
            json passages = json::array();
            for (const text_hit& h : search_texts(list, body["query"].str(), limit))
            {
                json o = json::object();
                o["name"] = h.name; o["start"] = h.start; o["text"] = h.text; o["score"] = h.score;
                passages.push_back(o);
            }
            json out = json::object();
            out["passages"] = passages;
            send_json(res, 200, out);
        });
        /*
            Un appel d'outil du mode agent (9.32.0, host/agent_tools.h) : le garde-fou des appels répétés, puis les
            outils que le service exécute.  Corps {"name", "arguments" (le texte écrit par le modèle), "offered",
            "step": [{"name", "arguments"}…] (les appels antérieurs de l'étape), "calls": [{"name", "arguments", "ok",
            "seen"}…] (ceux déjà exécutés de la réponse), "documents": [{"name", "text" (facultatif)}…]} ; réponse
            {"status", "ok", "text", "document"?, "file"?: {"name", "content"}}.  Le service n'en garde rien.
        */
        srv.Post("/gulliver/v1/agent/call", [](const httplib::Request& req, httplib::Response& res) {
            json body;
            if (!parse_body(req, res, body)) return;
            agent_request r;
            const auto text_or_absent = [](const json& o, const char* key) { return !o.contains(key) || o[key].is_string(); };
            const auto list_ok = [&body](const char* key) {
                return !body.contains(key) || (body[key].is_array() && body[key].size() <= 4096);
            };
            bool valid = body.is_object() && body["name"].is_string() && text_or_absent(body, "arguments")
                && list_ok("step") && list_ok("calls") && list_ok("documents");
            if (valid)
            {
                r.name = body["name"].as_string();
                r.arguments = body["arguments"].str();
                r.offered = body["offered"].as_bool(true);
                const auto past = [&](const char* key, std::vector<agent_past_call>& out) {
                    if (!body.contains(key)) return;
                    for (const auto& c : body[key].elements())
                    {
                        valid = valid && c.is_object() && c["name"].is_string() && text_or_absent(c, "arguments");
                        if (!valid) return;
                        out.push_back({ c["name"].as_string(), c["arguments"].str(), c["ok"].as_bool(true),
                            c["seen"].as_bool(true) });
                    }
                };
                past("step", r.step);
                past("calls", r.calls);
                size_t total = 0;
                if (valid && body.contains("documents"))
                    for (const auto& d : body["documents"].elements())
                    {
                        valid = valid && d.is_object() && d["name"].is_string() && text_or_absent(d, "text");
                        if (!valid) break;
                        const bool has_text = d.contains("text");
                        r.documents.push_back({ d["name"].as_string(), has_text ? d["text"].as_string() : "", has_text });
                        total += r.documents.back().text.size();
                        valid = total <= (16u << 20);
                    }
            }
            if (!valid)
            {
                send_error(res, 400, "invalid_request_error",
                    "name is required; step, calls and documents are lists of 4096 objects at most, 16 MB of text in all",
                    "invalid_call", "name");
                return;
            }
            const agent_reply a = agent_call(r);
            json out = json::object();
            out["status"] = a.status; out["ok"] = a.ok; out["text"] = a.text;
            if (a.document >= 0) out["document"] = a.document;
            if (a.has_file)
            {
                json f = json::object();
                f["name"] = a.file_name; f["content"] = a.file_content;
                out["file"] = f;
            }
            send_json(res, 200, out);
        });
        srv.Post("/gulliver/v1/web/guard", [](const httplib::Request& req, httplib::Response& res) {
            json body;
            if (!parse_body(req, res, body)) return;
            const json& texts = body["texts"];
            size_t total = 0;
            bool valid = texts.is_array() && texts.size() <= 16;
            if (valid)
                for (const auto& t : texts.elements())
                {
                    valid = valid && t.is_string();
                    if (valid) total += t.as_string().size();
                }
            if (!valid || total > (4u << 20))
            {
                send_error(res, 400, "invalid_request_error", "texts must be a list of 16 strings at most, 4 MB in all",
                    "invalid_texts", "texts");
                return;
            }
            guard_report report;
            json cleaned = json::array();
            for (const auto& t : texts.elements()) cleaned.push_back(guard_document(t.as_string(), report));
            json signs = json::array();
            for (const std::string& x : report.signs) signs.push_back(x);
            json out = json::object();
            out["texts"] = cleaned;
            out["warnings"] = signs;
            send_json(res, 200, out);
        });
        /*
            Le relais (relay.h) : les fournisseurs et les modèles qu'il connaît, et son état, sans son
            adresse ni son secret, pour l'application web ; l'essai d'un fournisseur avec les réglages
            que l'application web s'apprête à enregistrer.
        */
        srv.Get("/gulliver/v1/relay", [s](const httplib::Request&, httplib::Response& res) {
            json o = relay_catalog();
            o["relay"] = s->relay_status();
            // Si Pseudalis répond sur ce Mac, pour l'application web, qui propose la pseudonymisation.
            o["pseudalis"] = s->relay().pseudonymization_status();
            send_json(res, 200, o);
        });
        srv.Post("/gulliver/v1/relay/test", [s](const httplib::Request& req, httplib::Response& res) {
            if (!require_manager(*s, req, res)) return;
            // L'essai joint le fournisseur avec la clé enregistrée.  (Le relais se règle et s'essaie
            // depuis n'importe quel appareil du Wi-Fi, téléphone compris : choix de l'humain, 2026-11-17.)
            json body;
            if (!parse_body(req, res, body)) return;
            std::string error;
            if (!validate_relay(body, error))
            {
                send_error(res, 400, "invalid_request_error", error);
                return;
            }
            relay_settings r;
            if (!merge_relay(s->settings().get().relay, body, r))
            {
                send_error(res, 400, "invalid_request_error", "the masked key of the relay applies to its stored "
                    "provider, address and user only: type the key or the password again", "relay_secret");
                return;
            }
            send_json(res, 200, s->relay().test(r));
        });

        /*
            Les campagnes d'évaluation (campaigns.h, 9.10.0) : elles occupent le moteur pour tous et, avec Claude,
            envoient les réponses des modèles à Anthropic ; à l'administrateur seul, jamais par la passerelle.
        */
        srv.Get("/gulliver/v1/campaigns", [s](const httplib::Request& req, httplib::Response& res) {
            if (!require_manager(*s, req, res)) return;
            send_json(res, 200, s->campaigns().list());
        });
        srv.Post("/gulliver/v1/campaigns", [s](const httplib::Request& req, httplib::Response& res) {
            if (!require_manager(*s, req, res)) return;
            json body;
            if (!parse_body(req, res, body)) return;
            // Tant que la connexion est suspendue, tout appareil du Wi-Fi a la session de l'administrateur :
            // rien ne part alors chez Anthropic, ni ne consomme son forfait, que depuis le Mac.
            if (login_suspended && from_home_network(*s, req) && std::as_const(body)["brain"]["kind"].as_string() == "claude")
            {
                send_error(res, 403, "invalid_request_error",
                    "while the login is suspended, Claude is used from the Mac only", "mac_only", "brain");
                return;
            }
            std::string id;
            campaign_refusal no;
            if (!s->campaigns().launch(body, id, no))
            {
                send_error(res, no.status, no.status >= 500 ? "server_error" : "invalid_request_error", no.message, no.code, no.param);
                return;
            }
            json o = ok_result(true);
            o["id"] = id;
            send_json(res, 202, o);
        });
        // Un outil d'évaluation seul, pour le pont MCP (9.16.0) : rendu à l'appelant, rangé nulle part.  L'appelant
        // qui raccroche l'arrête, à la question suivante.
        srv.Post("/gulliver/v1/evaluators/run", [s](const httplib::Request& req, httplib::Response& res) {
            if (!require_manager(*s, req, res)) return;
            json body;
            if (!parse_body(req, res, body)) return;
            json o;
            campaign_refusal no;
            if (!s->campaigns().run_tool(body, [&req]() { return client_left(req); }, o, no))
            {
                send_error(res, no.status, no.status >= 500 ? "server_error" : "invalid_request_error", no.message, no.code, no.param);
                return;
            }
            send_json(res, 200, o);
        });
        srv.Get(R"(/gulliver/v1/campaigns/([^/]+))", [s](const httplib::Request& req, httplib::Response& res) {
            if (!require_manager(*s, req, res)) return;
            json o;
            if (!s->campaigns().detail(req.matches[1].str(), o))
            {
                send_error(res, 404, "invalid_request_error", "no campaign has this id", "not_found", "id");
                return;
            }
            send_json(res, 200, o);
        });
        srv.Delete(R"(/gulliver/v1/campaigns/([^/]+))", [s](const httplib::Request& req, httplib::Response& res) {
            if (!require_manager(*s, req, res)) return;
            campaign_refusal no;
            if (!s->campaigns().remove(req.matches[1].str(), no))
            {
                send_error(res, no.status, "invalid_request_error", no.message, no.code, no.param);
                return;
            }
            send_json(res, 200, ok_result(true));
        });
        // Le rapport d'un modèle noté, à enregistrer : le navigateur ne l'ouvre jamais dans l'origine de la page.
        srv.Get(R"(/gulliver/v1/campaigns/([^/]+)/report)", [s](const httplib::Request& req, httplib::Response& res) {
            if (!require_manager(*s, req, res)) return;
            const std::string format = req.has_param("format") ? req.get_param_value("format") : "markdown";
            if (format != "markdown" && format != "json" && format != "docx" && format != "xlsx")
            {
                send_error(res, 400, "invalid_request_error", "format is markdown, json, docx or xlsx", "invalid_format", "format");
                return;
            }
            report_source source;
            campaign_refusal no;
            if (!s->campaigns().report(req.matches[1].str(), req.get_param_value("model"), source, no))
            {
                send_error(res, no.status, "invalid_request_error", no.message, no.code, no.param);
                return;
            }
            res.set_header("Content-Disposition", "attachment; filename=\"" + report_file_name(source) + "." + (format == "markdown" ? "md" : format) + "\"");
            res.set_header("X-Content-Type-Options", "nosniff");
            res.set_header("Cache-Control", "no-store");
            if (format == "json") res.set_content(report_json(source).dump_formatted(2), "application/json; charset=utf-8");
            else if (format == "docx")
                res.set_content(office_document(report_blocks(source)), "application/vnd.openxmlformats-officedocument.wordprocessingml.document");
            else if (format == "xlsx")
                res.set_content(office_workbook(report_sheets(source)), "application/vnd.openxmlformats-officedocument.spreadsheetml.sheet");
            else res.set_content(report_markdown(report_blocks(source)), "text/markdown; charset=utf-8");
        });
        srv.Post(R"(/gulliver/v1/campaigns/([^/]+)/stop)", [s](const httplib::Request& req, httplib::Response& res) {
            if (!require_manager(*s, req, res)) return;
            if (!s->campaigns().stop(req.matches[1].str()))
            {
                send_error(res, 409, "invalid_request_error", "this campaign is not running", "not_running", "id");
                return;
            }
            send_json(res, 202, ok_result(true));
        });

        // Le catalogue est téléchargé en arrière-plan ; son état est dans /gulliver/v1/models.
        srv.Post("/gulliver/v1/models/refresh", [s](const httplib::Request& req, httplib::Response& res) {
            if (!require_manager(*s, req, res)) return;
            if (refuse_offline(*s, res)) return;
            s->models().refresh_catalog_async();
            json o = ok_result(true);
            o["catalog"] = s->models().catalog_status();
            send_json(res, 202, o);
        });
        /*
            Hugging Face (fork pour macOS) : la recherche des modèles GGUF, les fichiers d'un dépôt, et l'ajout d'un
            fichier à la liste personnelle, dont le téléchargement démarre aussitôt.
        */
        /*
            Chaque réponse est gardée sur le Mac.  Hors ligne, avec local=1, ou quand Hugging Face ne répond pas,
            la dernière réponse gardée est rendue, avec sa date dans "cached_at" ; sans elle : 404 hub_not_cached
            (hors ligne ou local=1), 502 hub_unreachable sinon.
        */
        const auto hub_route = [s](const char* kind, const std::string& key, const httplib::Request& req,
            httplib::Response& res, const std::function<bool(json&, std::string&)>& ask) {
            const bool local = req.get_param_value("local") == "1" || s->settings().get().offline;
            json out;
            std::string error;
            if (!local && ask(out, error))
            {
                hub_cache_put(s->db(), kind, key, out);
                send_json(res, 200, out);
                return;
            }
            if (hub_cache_get(s->db(), kind, key, out))
            {
                send_json(res, 200, out);
                return;
            }
            if (local)
                send_error(res, 404, "invalid_request_error", "this answer of Hugging Face was never kept on this Mac",
                    "hub_not_cached");
            else
                send_error(res, 502, "server_error", "Hugging Face: " + error, "hub_unreachable");
        };
        srv.Get("/gulliver/v1/hub/search", [hub_route](const httplib::Request& req, httplib::Response& res) {
            const std::string q = req.get_param_value("q");
            // sort (fork pour macOS, 2026-11-24) : l'ordre de Hugging Face, pour la veille du lundi
            // (programme modeles_semaine, qui le donne toujours) ; les réponses d'une recherche avec sort sont gardées à
            // part, hors des « recherches gardées » de la page (qui ne le donne jamais).
            const bool sorted = req.has_param("sort");
            const std::string sort = sorted ? req.get_param_value("sort") : std::string("downloads");
            if (!hub_sort_known(sort))
            {
                send_error(res, 400, "invalid_request_error", "unknown order: downloads, trendingScore, likes, "
                    "createdAt or lastModified", "hub_sort_invalid");
                return;
            }
            hub_route(sorted ? ("search:" + sort).c_str() : "search", q, req, res,
                [&](json& out, std::string& error) { return hub_search(q, out, error, sort); });
        });
        srv.Get("/gulliver/v1/hub/files", [hub_route](const httplib::Request& req, httplib::Response& res) {
            const std::string repo = req.get_param_value("repo");
            hub_route("files", repo, req, res, [&](json& out, std::string& error) { return hub_files(repo, out, error); });
        });
        srv.Get("/gulliver/v1/hub/recent", [s](const httplib::Request&, httplib::Response& res) {
            json o = json::object();
            o["searches"] = hub_cache_recent(s->db());
            send_json(res, 200, o);
        });
        srv.Post("/gulliver/v1/hub/add", [s](const httplib::Request& req, httplib::Response& res) {
            if (!require_manager(*s, req, res)) return;
            if (refuse_offline(*s, res)) return;
            json body;
            if (!parse_body(req, res, body)) return;
            json entry;
            std::string error;
            // Lu en constant : sur un json modifiable, [] ajoute une clé absente (projector, facultatif), et cet ajout
            // peut déplacer les valeurs dont les autres arguments tiennent déjà une référence.
            const json& b = body;
            if (!hub_entry(b["repo"].as_string(), b["file"].as_string(), b["projector"].as_string(), entry, error)
                || !s->models().add_custom(entry, error))
            {
                send_error(res, 400, "invalid_request_error", error, "hub_entry");
                return;
            }
            user_error started;
            if (!s->models().start_download(entry["id"].as_string(), started))
            {
                send_json(res, 400, ok_result(false, started));
                return;
            }
            json o = ok_result(true);
            o["id"] = entry["id"];
            o["name"] = entry["name"];
            send_json(res, 200, o);
        });
        srv.Post(R"(/gulliver/v1/models/([A-Za-z0-9._-]+)/download)", [s](const httplib::Request& req,
                                                                               httplib::Response& res) {
            if (!require_manager(*s, req, res)) return;
            user_error error;
            const bool ok = s->models().start_download(req.matches[1], error, s->settings().get().offline);
            send_json(res, ok ? 202 : 400, ok_result(ok, error));
        });
        srv.Delete(R"(/gulliver/v1/models/([A-Za-z0-9._-]+)/download)", [s](const httplib::Request& req,
                                                                                 httplib::Response& res) {
            if (!require_manager(*s, req, res)) return;
            s->models().cancel_download(req.matches[1]);
            send_json(res, 200, ok_result(true));
        });
        srv.Post(R"(/gulliver/v1/models/([A-Za-z0-9._-]+)/activate)", [s](const httplib::Request& req,
                                                                               httplib::Response& res) {
            if (!require_manager(*s, req, res)) return;
            json body;
            if (!parse_body(req, res, body)) return;
            user_error error;
            const bool ok = s->activate(req.matches[1], body["role"].str("general"), error);
            send_json(res, ok ? 200 : 400, ok_result(ok, error));
        });
        srv.Post(R"(/gulliver/v1/models/([A-Za-z0-9._-]+)/deactivate)", [s](const httplib::Request& req,
                                                                                 httplib::Response& res) {
            if (!require_manager(*s, req, res)) return;
            user_error error;
            const bool ok = s->deactivate(req.matches[1], error);
            send_json(res, ok ? 200 : 400, ok_result(ok, error));
        });
        srv.Post(R"(/gulliver/v1/models/([A-Za-z0-9._-]+)/verify)", [s](const httplib::Request& req,
                                                                             httplib::Response& res) {
            if (!require_manager(*s, req, res)) return;
            send_json(res, 200, s->models().verify(req.matches[1]));
        });
        // La validation d'un modèle hors de tout catalogue signé par l'administrateur (7.17.0), signée par la clé
        // de la Secure Enclave ; DELETE la retire.  Les fichiers sont relus en entier : la réponse peut prendre
        // quelques secondes pour un gros modèle.
        srv.Post(R"(/gulliver/v1/models/([A-Za-z0-9._-]+)/approve)", [s](const httplib::Request& req,
                                                                              httplib::Response& res) {
            if (!require_manager(*s, req, res)) return;
            const std::string id = req.matches[1];
            std::string error;
            if (!s->models().approve(id, error))
            {
                send_error(res, 400, "invalid_request_error", error, "approve_failed");
                return;
            }
            s->model_approved(id);
            json o = ok_result(true);
            o["trust"] = "approved";
            send_json(res, 200, o);
        });
        srv.Delete(R"(/gulliver/v1/models/([A-Za-z0-9._-]+)/approve)", [s](const httplib::Request& req,
                                                                                httplib::Response& res) {
            if (!require_manager(*s, req, res)) return;
            std::string error;
            const bool ok = s->models().revoke(req.matches[1], error);
            send_json(res, ok ? 200 : 400, ok_result(ok, error));
        });
        srv.Delete(R"(/gulliver/v1/models/([A-Za-z0-9._-]+))", [s](const httplib::Request& req,
                                                                        httplib::Response& res) {
            if (!require_manager(*s, req, res)) return;
            const std::string id = req.matches[1];
            user_error error;
            bool pending = false;
            const bool ok = s->remove_model(id, error, pending);
            json o = ok_result(ok, error);
            if (ok) o["pending"] = pending;
            send_json(res, ok ? 200 : 400, o);
        });
        /*
            Les paquets hors ligne et le contenu du dossier d'import (service::import_folder()),
            que le service lit avec ses propres droits : un refus vient avec son code et le chemin.
        */
        auto import = [s](const httplib::Request& req, httplib::Response& res) {
            if (!require_manager(*s, req, res)) return;
            json body;
            if (!parse_body(req, res, body)) return;
            user_error refusal;
            json r;
            if (body["path"].is_string()) r = s->import_folder(body["path"].as_string(), refusal);
            else refusal.set("the body names no path", "import_path_invalid").arg("path", "");
            if (!refusal.code.empty())
            {
                send_json(res, 400, ok_result(false, refusal));
                return;
            }
            send_json(res, 200, r);
        };
        srv.Post("/gulliver/v1/import", import);
        srv.Post("/gulliver/v1/models/import", import);
        // La bibliothèque du Mac (fork pour macOS) : ses fichiers, et le chargement de l'un d'eux, sans réseau.
        srv.Get("/gulliver/v1/library", [s](const httplib::Request&, httplib::Response& res) {
            user_error refusal;
            const json r = s->library(refusal);
            if (!refusal.code.empty()) send_json(res, 400, ok_result(false, refusal));
            else send_json(res, 200, r);
        });
        srv.Post("/gulliver/v1/library/load", [s](const httplib::Request& req, httplib::Response& res) {
            if (!require_manager(*s, req, res)) return;
            json body;
            if (!parse_body(req, res, body)) return;
            user_error refusal;
            json r;
            if (body["file"].is_string()) r = s->load_from_library(body["file"].as_string(), refusal);
            else refusal.set("the body names no file", "library_not_found").arg("path", "");
            if (!refusal.code.empty())
            {
                send_json(res, 400, ok_result(false, refusal));
                return;
            }
            r["ok"] = true;
            send_json(res, 200, r);
        });
        // Un fichier de modèle envoyé par la page, lu avec les droits de son utilisateur, pour les fichiers
        // que le service ne lit jamais.
        srv.Post(upload_route, [s](const httplib::Request& req, httplib::Response& res,
                                    const httplib::ContentReader& reader) {
            if (!require_manager(*s, req, res)) return;
            const std::string name = file_name(req.get_param_value("name"));
            const uint64_t length = content_length(req);
            if (name.empty() || length == 0 || req.has_header("Transfer-Encoding"))
            {
                res.set_header("Connection", "close");
                send_error(res, 400, "invalid_request_error", "a file name and a length are required");
                return;
            }
            const std::string dir = s->models().models_dir();
            if (free_disk_space(dir) < length + (256u << 20))
            {
                res.set_header("Connection", "close");
                send_error(res, 507, "server_error", "not enough free space in " + dir);
                return;
            }
            // Un nouveau fichier du dossier des modèles atteint sans passer par aucun lien, comme tout fichier
            // qui y est écrit.
            const std::string tmp = join_path(dir, ".transfer-" + random_hex(16) + ".partial");
            new_file out;
            if (!direct_path(dir) || !out.create(tmp))
            {
                res.set_header("Connection", "close");
                send_error(res, 500, "server_error", "cannot create " + tmp);
                return;
            }
            sha256_stream hash;
            uint64_t received = 0;
            bool ok = reader([&](const char* data, size_t n) {
                received += n;
                if (received > length || s->stopping() || !out.write(data, n)) return false;
                hash.update(data, n);
                return true;
            });
            ok = out.close() && ok;
            if (!ok || received != length)
            {
                remove_file(tmp);
                res.set_header("Connection", "close");
                send_error(res, 400, "invalid_request_error", "the transfer did not complete");
                return;
            }
            // Un modèle déjà installé sous un autre fichier est aussi un succès ("already"), comme un
            // projecteur gardé jusqu'à l'arrivée de son décodeur ("pending").
            const json r = s->models().import_received(tmp, name, hash.hex());
            send_json(res, r["imported"].empty() && r["already"].empty() && r["pending"].empty() ? 400 : 200, r);
        });

        /*
            La bibliothèque (2026-11-26) : les documents de chaque profil (profiles/<id>/documents) et le
            dossier commun (documents_dir()), que la page liste, lit pour les joindre, envoie et supprime.
            Chaque route demande la session : on ne voit que ses documents et les communs.  Un document est
            commun avec ?shared=1.  Un commun se supprime par l'administrateur ou par le profil qui l'a
            déposé.  Un nom est un simple nom de fichier : aucun dossier, aucun fichier caché.  Chaque
            document est indexé par le service (library_pass), et chaque question y cherche.
        */
        srv.Get(documents_route, [s](const httplib::Request& req, httplib::Response& res) {
            profile prof;
            if (!resolve_profile(*s, req, res, prof)) return;
            json list = json::array();
            for (const std::string& scope : { prof.id, std::string() })
            {
                const std::string dir = library_dir(*s, scope);
                if (!dir_exists(dir)) continue;
                std::map<std::string, library_doc> known;
                for (const library_doc& d : s->db().library_docs(scope)) known[d.name] = d;
                for (const auto& name : list_dir(dir))
                {
                    if (!document_name(name)) continue;
                    const std::string path = join_path(dir, name);
                    struct stat st;
                    if (stat(path.c_str(), &st) != 0 || !S_ISREG(st.st_mode)) continue;
                    json d = json::object();
                    d["name"] = name;
                    d["size"] = static_cast<unsigned long long>(st.st_size);
                    d["modified"] = static_cast<long long>(st.st_mtime);
                    d["shared"] = scope.empty();
                    const auto k = known.find(name);
                    const bool current = k != known.end() && k->second.size == st.st_size && k->second.mtime == st.st_mtime;
                    d["state"] = current ? k->second.state : std::string("pending");
                    if (current && !k->second.error.empty()) d["error"] = k->second.error;
                    if (current) d["passages"] = static_cast<long long>(k->second.passages);
                    if (current && !k->second.warning.empty()) d["warning"] = k->second.warning;
                    if (current && !k->second.sha256.empty()) d["sha256"] = k->second.sha256;
                    d["deletable"] = !scope.empty() || prof.admin || (k != known.end() && k->second.by == prof.id);
                    // Un document en quarantaine se valide par son propriétaire, un commun par l'administrateur.
                    d["approvable"] = current && k->second.state == "quarantine" && (!scope.empty() || prof.admin);
                    list.push_back(d);
                }
            }
            // Ouvrir la liste réveille la bibliothèque : un fichier posé par le Finder s'indexe aussitôt.
            s->wake_library();
            json o = json::object();
            o["folder"] = s->profile_documents_dir(prof.id);
            o["shared_folder"] = s->documents_dir();
            // Ce que cette session peut chercher dans les textes d'autres projets (9.37.0).
            json external = json::array();
            try
            {
                const std::vector<std::string> allowed = external_sources(*s, req, prof);
                for (const external_source& x : s->external_texts().sources())
                {
                    if (std::find(allowed.begin(), allowed.end(), x.source) == allowed.end()) continue;
                    json e = json::object();
                    e["source"] = x.source;
                    e["documents"] = static_cast<long long>(x.documents);
                    e["passages"] = static_cast<long long>(x.passages);
                    e["updated"] = static_cast<long long>(x.updated);
                    external.push_back(e);
                }
            }
            catch (const std::exception& e) { log_warning(std::string("external library: ") + e.what()); }
            o["external"] = external;
            o["documents"] = list;
            send_json(res, 200, o);
        });
        srv.Get(R"(/gulliver/v1/documents/([^/]+))", [s](const httplib::Request& req, httplib::Response& res) {
            profile prof;
            if (!resolve_profile(*s, req, res, prof)) return;
            const bool shared = req.get_param_value("shared") == "1";
            const std::string name = req.matches[1];
            std::string data;
            if (!document_name(name) || !read_file(join_path(library_dir(*s, shared ? std::string() : prof.id), name), data,
                    max_document_bytes))
            {
                send_error(res, 404, "invalid_request_error", "no such document", "document_not_found");
                return;
            }
            res.set_header("Cache-Control", "no-store");
            res.set_content(data, document_type(name));
        });
        srv.Delete(R"(/gulliver/v1/documents/([^/]+))", [s](const httplib::Request& req, httplib::Response& res) {
            profile prof;
            if (!resolve_profile(*s, req, res, prof)) return;
            const bool shared = req.get_param_value("shared") == "1";
            const std::string scope = shared ? std::string() : prof.id;
            const std::string name = req.matches[1];
            const std::string path = join_path(library_dir(*s, scope), name);
            if (!document_name(name) || !file_exists(path))
            {
                send_error(res, 404, "invalid_request_error", "no such document", "document_not_found");
                return;
            }
            library_doc d;
            const bool found = s->db().find_library_doc(scope, name, d);
            if (shared && !prof.admin && !(found && d.by == prof.id))
            {
                send_error(res, 403, "invalid_request_error",
                    "a shared document is deleted by the administrator or by the profile that put it", "not_yours");
                return;
            }
            if (!remove_file(path))
            {
                send_error(res, 500, "server_error", "cannot delete " + name);
                return;
            }
            s->db().remove_library_doc(scope, name);
            library_log(*s, scope, name, "deleted", prof.id, d.sha256, 0, std::string());
            log_info("documents: " + name + " deleted from " + (shared ? std::string("the shared folder")
                : "the folder of " + prof.id));
            send_json(res, 200, ok_result(true));
        });
        srv.Post(documents_route, [s](const httplib::Request& req, httplib::Response& res,
                                      const httplib::ContentReader& reader) {
            profile prof;
            if (!resolve_profile(*s, req, res, prof))
            {
                res.set_header("Connection", "close");
                return;
            }
            const bool shared = req.get_param_value("shared") == "1";
            const std::string name = req.get_param_value("name");
            const uint64_t length = content_length(req);
            if (!document_name(name) || req.has_header("Transfer-Encoding") || length > max_document_bytes)
            {
                res.set_header("Connection", "close");
                send_error(res, 400, "invalid_request_error", "a plain file name and a length of 512 MB at most "
                    "are required", "document_name");
                return;
            }
            const std::string dir = library_dir(*s, shared ? std::string() : prof.id);
            if (!dir_exists(dir)) make_dirs(dir);
            const std::string tmp = join_path(dir, ".transfer-" + random_hex(16) + ".partial");
            new_file out;
            if (!out.create(tmp))
            {
                res.set_header("Connection", "close");
                send_error(res, 500, "server_error", "cannot create " + tmp);
                return;
            }
            sha256_stream hash;
            uint64_t received = 0;
            bool ok = reader([&](const char* data, size_t n) {
                received += n;
                if (received > length || s->stopping() || !out.write(data, n)) return false;
                hash.update(data, n);
                return true;
            });
            ok = out.close() && ok;
            if (!ok || received != length)
            {
                remove_file(tmp);
                res.set_header("Connection", "close");
                send_error(res, 400, "invalid_request_error", "the transfer did not complete");
                return;
            }
            /*
                Les mêmes octets sous le même nom, ou sous un nom qu'il leur a donné auparavant, ne sont
                gardés qu'une fois ("already") ; un autre fichier de ce nom le garde, et le nouveau prend
                "name (2).ext".
            */
            const std::string digest = hash.hex();
            const size_t dot = name.rfind('.');
            const std::string stem = dot == std::string::npos || dot == 0 ? name : name.substr(0, dot);
            const std::string ext = dot == std::string::npos || dot == 0 ? std::string() : name.substr(dot);
            std::string target = name;
            for (int k = 2; file_exists(join_path(dir, target)); ++k)
            {
                if (file_size(join_path(dir, target)) == length && sha256_file(join_path(dir, target)) == digest)
                {
                    remove_file(tmp);
                    json o = ok_result(true);
                    o["name"] = target;
                    o["already"] = true;
                    send_json(res, 200, o);
                    return;
                }
                target = stem + " (" + std::to_string(k) + ")" + ext;
            }
            if (!rename_file(tmp, join_path(dir, target)))
            {
                remove_file(tmp);
                send_error(res, 500, "server_error", "cannot write " + target);
                return;
            }
            // La fiche du document, avec qui l'a déposé ; la passe de la bibliothèque l'indexe aussitôt.
            library_doc d;
            d.scope = shared ? std::string() : prof.id;
            d.name = target;
            d.state = "pending";
            d.by = prof.id;
            d.sha256 = digest;
            s->db().set_library_doc(d);
            library_log(*s, d.scope, target, "received", prof.id, digest, 0,
                std::to_string(length) + " bytes" + (is_remote(req) ? std::string(", by the gateway") : std::string()));
            s->wake_library();
            log_info("documents: " + target + " received in " + (shared ? std::string("the shared folder")
                : "the folder of " + prof.id) + ", " + std::to_string(length) + " bytes");
            json o = ok_result(true);
            o["name"] = target;
            o["shared"] = shared;
            o["already"] = false;
            send_json(res, 200, o);
        });

        /*
            La quarantaine et l'historique de la bibliothèque (guide ANSSI-PA-119, R25+, R26, R30 ;
            2026-11-27).  POST documents/approve {name, shared?} valide un document en quarantaine : le
            sien pour un profil, un commun pour l'administrateur seulement (depuis le Mac ou la maison).
            La validation vaut pour l'empreinte du fichier : s'il change, il se valide de nouveau.
            GET documents-history?shared=1 : les 200 derniers événements de ses documents, ou des communs
            pour l'administrateur.
        */
        srv.Post("/gulliver/v1/documents/approve", [s](const httplib::Request& req, httplib::Response& res) {
            json body;
            if (!parse_body(req, res, body)) return;
            const bool shared = body.contains("shared") && body["shared"].as_bool(false);
            profile prof;
            if (shared ? !require_admin(*s, req, res, prof) : !resolve_profile(*s, req, res, prof)) return;
            const std::string scope = shared ? std::string() : prof.id;
            const std::string name = body.contains("name") ? body["name"].as_string() : std::string();
            library_doc d;
            if (!document_name(name) || !s->db().find_library_doc(scope, name, d))
            {
                send_error(res, 404, "invalid_request_error", "no such document", "document_not_found");
                return;
            }
            if (d.state != "quarantine")
            {
                send_error(res, 409, "invalid_request_error", "this document is not in quarantine", "not_in_quarantine");
                return;
            }
            d.approved = d.sha256;
            d.approved_by = prof.id;
            d.state = "indexed";
            s->db().set_library_doc(d);
            library_log(*s, scope, name, "approved", prof.id, d.sha256, d.passages, d.warning.empty() ? std::string()
                : "signs: " + d.warning);
            log_info("library: " + library_doc_id(scope, name) + " approved by " + prof.id);
            send_json(res, 200, ok_result(true));
        });
        srv.Get("/gulliver/v1/documents-history", [s](const httplib::Request& req, httplib::Response& res) {
            const bool shared = req.get_param_value("shared") == "1";
            profile prof;
            if (shared ? !require_admin(*s, req, res, prof) : !resolve_profile(*s, req, res, prof)) return;
            json list = json::array();
            for (const library_event& e : s->db().library_events(shared ? std::string() : prof.id))
            {
                json o = json::object();
                o["time"] = static_cast<long long>(e.time);
                o["name"] = e.name;
                o["action"] = e.action;
                o["by"] = e.by;
                o["sha256"] = e.sha256;
                o["passages"] = static_cast<long long>(e.passages);
                o["detail"] = e.detail;
                list.push_back(o);
            }
            json o = json::object();
            o["events"] = list;
            send_json(res, 200, o);
        });

        /*
            Les réglages enregistrés : des instantanés des réglages que change l'application web, sous une
            étiquette que donne l'utilisateur, dans settings-profiles.json du dossier de données.  Un
            instantané ne contient pas le mot de passe du proxy (seulement son masque).  En restaurer un est un changement des réglages, que l'application web envoie à
            /gulliver/v1/settings.
        */
        srv.Get("/gulliver/v1/settings/profiles", [s](const httplib::Request& req, httplib::Response& res) {
            json o = json::object();
            o["profiles"] = read_profiles(*s);
            send_json(res, 200, o);
        });
        srv.Post("/gulliver/v1/settings/profiles", [s](const httplib::Request& req, httplib::Response& res) {
            if (!require_manager(*s, req, res)) return;
            json body;
            if (!parse_body(req, res, body)) return;
            const std::string label = body["label"].as_string();
            if (label.empty() || label.size() > 120)
            {
                send_error(res, 400, "invalid_request_error", "a label of 1 to 120 characters is required", "label");
                return;
            }
            const json all = public_settings(*s);
            json snapshot = json::object();
            for (const char* k : profile_keys)
                if (all.contains(k)) snapshot[k] = all[k];
            std::lock_guard<std::mutex> lock(profiles_m);
            // Une liste nommée : elements() d'un temporaire lui survivrait dans la boucle.
            const json profiles = read_profiles(*s);
            json kept = json::array();
            for (const auto& p : profiles.elements())
                if (p["label"].as_string() != label) kept.push_back(p);
            json p = json::object();
            p["label"] = label;
            p["saved"] = static_cast<long long>(now_unix());
            p["settings"] = snapshot;
            kept.push_back(p);
            if (!write_file_atomic(join_path(s->data_dir(), "settings-profiles.json"), kept.dump_formatted(1)))
            {
                send_error(res, 500, "server_error", "the saved settings cannot be written");
                return;
            }
            log_info("settings: saved as " + label);
            send_json(res, 200, p);
        });
        srv.Delete("/gulliver/v1/settings/profiles", [s](const httplib::Request& req, httplib::Response& res) {
            if (!require_manager(*s, req, res)) return;
            const std::string label = req.get_param_value("label");
            std::lock_guard<std::mutex> lock(profiles_m);
            const json profiles = read_profiles(*s);
            json kept = json::array();
            bool found = false;
            for (const auto& p : profiles.elements())
            {
                if (p["label"].as_string() == label) found = true;
                else kept.push_back(p);
            }
            if (!found)
            {
                send_error(res, 404, "invalid_request_error", "no saved settings of that label", "label");
                return;
            }
            write_file_atomic(join_path(s->data_dir(), "settings-profiles.json"), kept.dump_formatted(1));
            send_json(res, 200, ok_result(true));
        });

        // Les profils d'utilisateur (l'espace de chacun : discussions, projets, documents, images).
        // À ne pas confondre avec /settings/profiles ci-dessus, qui sont des instantanés de réglages.
        // Lister ; créer avec un nom ; renommer par son id ; supprimer par son id (ses données
        // partent avec lui par la cascade des tables de profil).
        // Les comptes (fork pour macOS, 2026-11-22) : voir resolve_profile().
        ensure_admin(svc);
        // S'il faut créer le premier compte, et la liste des profils pour une session (avec les adresses
        // pour l'administrateur) ; sans session, la liste est vide : l'écran de connexion demande l'adresse.
        srv.Get("/gulliver/v1/profiles", [s](const httplib::Request& req, httplib::Response& res) {
            profile me;
            const bool signed_in = session_of(*s, req, me);
            json list = json::array();
            bool admin_has_password = false;
            for (const auto& p : s->db().profiles())
            {
                if (signed_in) list.push_back(profile_json(p, me.admin || p.id == me.id));
                if (p.admin) admin_has_password = !p.password.empty();
            }
            json o = json::object();
            o["profiles"] = list;
            if (signed_in) o["principal"] = s->db().principal_admin();
            o["setup"] = setup_needed(*s);
            // TEMPORAIRE : la connexion suspendue, dès que le premier compte existe.
            o["open"] = login_suspended && !o["setup"].as_bool(false);
            // Le premier compte d'une base d'avant les adresses : l'administrateur a un mot de passe à redonner.
            o["setup_password"] = admin_has_password;
            o["mail"] = mail_ready(*s);
            send_json(res, 200, o);
        });
        /*
            Le premier compte, depuis le Mac ou la maison seulement.  Sans profil : {name, email} crée
            l'administrateur sans mot de passe et lui envoie le lien pour le choisir.  Un administrateur
            d'avant les adresses donne la sienne : {email, password} avec son mot de passe actuel, puis
            le code envoyé à cette adresse la vérifie (/login/code) avant qu'elle soit rangée ; {email}
            seul quand il n'a pas de mot de passe (le lien suit).
        */
        srv.Post("/gulliver/v1/setup", [s](const httplib::Request& req, httplib::Response& res) {
            if (is_remote(req))
            {
                send_error(res, 403, "invalid_request_error",
                    "the first account is made from the Mac or the home network", "setup_remote");
                return;
            }
            json body;
            if (!parse_body(req, res, body)) return;
            const std::string email = email_of(body);
            if (email.empty())
            {
                send_error(res, 400, "invalid_request_error", "a valid mail address is required", "email");
                return;
            }
            if (!mail_ready(*s))
            {
                send_error(res, 503, "invalid_request_error", "no sending address is set (mail_from)", "mail_unconfigured");
                return;
            }
            static std::mutex setup_lock;
            std::lock_guard<std::mutex> lock(setup_lock);
            if (!setup_needed(*s))
            {
                send_error(res, 409, "invalid_request_error", "the administrator already has an address", "setup_done");
                return;
            }
            profile p, other;
            bool found = false;
            for (const profile& q : s->db().profiles())
                if (q.admin) { p = q; found = true; }
            if (s->db().find_profile_by_email(email, other) && other.id != p.id)
            {
                send_error(res, 409, "invalid_request_error", "another profile has this address", "email_taken");
                return;
            }
            if (found && !p.password.empty())
            {
                const int64_t wait = throttle.wait(p.id, now_unix());
                const std::string password = body.contains("password") ? body["password"].as_string() : std::string();
                if (wait > 0)
                {
                    res.set_header("Retry-After", std::to_string(wait));
                    send_error(res, 429, "invalid_request_error", "too many wrong passwords", "login_throttled");
                    return;
                }
                if (password.size() > password_max || !verify_password(password, p.password))
                {
                    throttle.failed(p.id, now_unix());
                    send_error(res, 401, "invalid_request_error", "the password of the administrator is wrong",
                        "wrong_password");
                    return;
                }
                throttle.succeeded(p.id);
                std::string code;
                const std::string challenge = codes.issue(p.id, email, now_unix(), code);
                if (!send_code(*s, p, email, code))
                {
                    send_error(res, 503, "invalid_request_error", "the mail cannot be sent", "mail_failed");
                    return;
                }
                json o = json::object();
                o["challenge"] = challenge;
                send_json(res, 200, o);
                return;
            }
            if (!found)
            {
                const std::string name = profile_name_of(body);
                if (name.empty())
                {
                    send_error(res, 400, "invalid_request_error", "a name of 1 to 80 characters is required", "name");
                    return;
                }
                p.id = random_hex(12);
                p.name = name;
                p.created = now_unix();
                p.last_used = p.created;
                p.admin = true;
            }
            p.email = email;
            s->db().put_profile(p);
            log_info("accounts: the administrator " + p.id + " has an address");
            if (!send_reset_link(*s, p))
            {
                send_error(res, 503, "invalid_request_error", "the mail cannot be sent", "mail_failed");
                return;
            }
            json o = json::object();
            o["sent"] = true;
            send_json(res, 200, o);
        });
        /*
            La connexion, premier temps : {email, password}.  Un bon mot de passe envoie un code à 8
            chiffres à l'adresse du profil et rend {challenge} ; le second temps est /login/code.  Par la
            passerelle de Cloudflare, qui a déjà demandé son propre code, il rend tout de suite {token,
            profile}.  Une adresse inconnue et un mauvais mot de passe donnent la même réponse.
        */
        srv.Post("/gulliver/v1/login", [s](const httplib::Request& req, httplib::Response& res) {
            json body;
            if (!parse_body(req, res, body)) return;
            // TEMPORAIRE (login_suspended) : la session de l'administrateur principal, sans rien demander.
            if (login_suspended && body["open"].as_bool(false) && !setup_needed(*s))
            {
                profile p;
                if (s->db().find_profile(principal_admin(*s), p))
                {
                    log_info(std::string("accounts: login suspended, a session is opened for the administrator")
                        + (is_remote(req) ? " through the gateway" : ""));
                    send_json(res, 200, open_session(*s, p));
                    return;
                }
            }
            const std::string email = email_of(body);
            const std::string password = body.contains("password") ? body["password"].as_string() : std::string();
            profile p;
            const bool known = s->db().find_profile_by_email(email, p);
            const std::string key = known ? p.id : std::string("?");
            /*
                Le frein est silencieux (demande de l'humain, 2026-11-26) : un essai trop tôt, un profil bloqué et
                un mauvais mot de passe reçoivent la même réponse, et la page n'affiche rien.  Un essai trop tôt
                n'est pas compté.
            */
            const auto neutral = [&res]() {
                send_error(res, 401, "invalid_request_error", "wrong address or password", "wrong_password");
            };
            if (throttle.wait(key, now_unix()) > 0)
            {
                neutral();
                return;
            }
            if (known && p.password.empty())
            {
                send_error(res, 403, "invalid_request_error",
                    "this profile has no password yet: ask for the link of a forgotten password", "password_not_set");
                return;
            }
            if (!known || password.size() > password_max || !verify_password(password, p.password))
            {
                if (throttle.failed(key, now_unix()))
                    report_block(*s, known ? "le profil « " + p.name + " »" : std::string("une adresse inconnue"));
                log_warning("accounts: a wrong password for " + (known ? p.id : std::string("an unknown address")));
                neutral();
                return;
            }
            throttle.succeeded(key);
            // Par Cloudflare, son code à usage unique tient lieu du code par mail : la session s'ouvre tout de suite.
            if (through_cloudflare(*s, req))
            {
                log_info("accounts: " + p.id + " logged in through Cloudflare (its one-time code, then the password)");
                send_json(res, 200, open_session(*s, p));
                return;
            }
            if (!mail_ready(*s))
            {
                send_error(res, 503, "invalid_request_error", "no sending address is set (mail_from)", "mail_unconfigured");
                return;
            }
            std::string code;
            const std::string challenge = codes.issue(p.id, std::string(), now_unix(), code);
            if (!send_code(*s, p, p.email, code))
            {
                send_error(res, 503, "invalid_request_error", "the mail cannot be sent", "mail_failed");
                return;
            }
            json o = json::object();
            o["challenge"] = challenge;
            send_json(res, 200, o);
        });
        // La connexion, second temps : {challenge, code} ; rend {token, profile}.
        srv.Post("/gulliver/v1/login/code", [s](const httplib::Request& req, httplib::Response& res) {
            json body;
            if (!parse_body(req, res, body)) return;
            const std::string challenge = body.contains("challenge") ? body["challenge"].as_string() : std::string();
            std::string code = body.contains("code") ? body["code"].as_string() : std::string();
            code.erase(std::remove_if(code.begin(), code.end(), [](unsigned char c) { return std::isspace(c); }), code.end());
            std::string id, pending;
            int left = 0;
            const login_codes::result r = codes.check(challenge, code, now_unix(), id, pending, left);
            profile p;
            if (r == login_codes::unknown || (r == login_codes::accepted && !s->db().find_profile(id, p)))
            {
                send_error(res, 401, "invalid_request_error", "this code is no longer valid: log in again", "code_expired");
                return;
            }
            if (r == login_codes::wrong)
            {
                log_warning("accounts: a wrong code");
                json e = json::object(), inner = json::object();
                inner["message"] = "wrong code";
                inner["type"] = "invalid_request_error";
                inner["param"] = json();
                inner["code"] = left > 0 ? "wrong_code" : "code_expired";
                inner["left"] = static_cast<long long>(left);
                e["error"] = inner;
                send_json(res, 401, e);
                return;
            }
            if (!pending.empty())
            {
                // La première adresse de l'administrateur, vérifiée par ce code.
                profile other;
                if (s->db().find_profile_by_email(pending, other) && other.id != p.id)
                {
                    send_error(res, 409, "invalid_request_error", "another profile has this address", "email_taken");
                    return;
                }
                p.email = pending;
                s->db().put_profile(p);
                log_info("accounts: the administrator " + p.id + " has an address");
            }
            send_json(res, 200, open_session(*s, p));
        });
        /*
            Mot de passe oublié, ou premier mot de passe : {email}.  Envoie le lien à l'adresse quand un
            profil l'a, et répond de même quand aucun ne l'a (la page ne sert pas à deviner les
            adresses).  Un mail par minute au plus vers une adresse (429 mail_throttled), 30 par heure
            pour tout le service.
        */
        srv.Post("/gulliver/v1/password/forgot", [s](const httplib::Request& req, httplib::Response& res) {
            json body;
            if (!parse_body(req, res, body)) return;
            const std::string email = email_of(body);
            if (email.empty())
            {
                send_error(res, 400, "invalid_request_error", "a valid mail address is required", "email");
                return;
            }
            if (!mail_ready(*s))
            {
                send_error(res, 503, "invalid_request_error", "no sending address is set (mail_from)", "mail_unconfigured");
                return;
            }
            if (!mail_brake.allow(email, now_unix()))
            {
                res.set_header("Retry-After", "60");
                send_error(res, 429, "invalid_request_error", "a mail has just been sent: wait a minute", "mail_throttled");
                return;
            }
            profile p;
            if (s->db().find_profile_by_email(email, p))
            {
                if (!send_reset_link(*s, p))
                {
                    send_error(res, 503, "invalid_request_error", "the mail cannot be sent", "mail_failed");
                    return;
                }
                log_info("accounts: a link to choose the password is sent to " + p.id);
            }
            json o = json::object();
            o["sent"] = true;
            send_json(res, 200, o);
        });
        // Le lien du mail : {token, password} choisit le mot de passe, ferme toutes les sessions du profil
        // et en ouvre une ; rend {token, profile}.
        srv.Post("/gulliver/v1/password/reset", [s](const httplib::Request& req, httplib::Response& res) {
            json body;
            if (!parse_body(req, res, body)) return;
            std::string password;
            if (!password_of(body, "password", res, password)) return;
            const std::string token = body.contains("token") ? body["token"].as_string() : std::string();
            std::string id;
            profile p;
            if (!resets.consume(token, now_unix(), id) || !s->db().find_profile(id, p))
            {
                send_error(res, 401, "invalid_request_error", "this link is no longer valid: ask for a new one",
                    "link_expired");
                return;
            }
            p.password = hash_password(password);
            s->db().put_profile(p);
            s->db().remove_sessions_of(p.id);
            throttle.succeeded(p.id);
            log_info("accounts: " + p.id + " chose its password by mail");
            send_json(res, 200, open_session(*s, p));
        });
        srv.Post("/gulliver/v1/logout", [s](const httplib::Request& req, httplib::Response& res) {
            const std::string token = req.get_header_value("X-Gulliver-Session");
            if (!token.empty()) s->db().remove_session(session_key(token));
            send_json(res, 200, ok_result(true));
        });
        // Le profil de la session.
        srv.Get("/gulliver/v1/session", [s](const httplib::Request& req, httplib::Response& res) {
            profile p;
            if (!session_of(*s, req, p))
            {
                send_error(res, 401, "invalid_request_error", "no session", "session_required");
                return;
            }
            json o = json::object();
            o["profile"] = profile_json(p, true);
            // TEMPORAIRE : la page montre la bascule directe à l'administrateur et aux sessions basculées.
            const std::string key = session_key(req.get_header_value("X-Gulliver-Session"));
            {
                std::lock_guard<std::mutex> lock(switched_lock);
                o["switch"] = (p.admin || switched_sessions.count(key) > 0) && !is_remote(req);
            }
            send_json(res, 200, o);
        });
        // Son propre mot de passe : {current, password} ; les autres sessions du profil sont fermées.
        srv.Post("/gulliver/v1/session/password", [s](const httplib::Request& req, httplib::Response& res) {
            profile p;
            if (!session_of(*s, req, p))
            {
                send_error(res, 401, "invalid_request_error", "this request needs a session", "session_required");
                return;
            }
            json body;
            if (!parse_body(req, res, body)) return;
            // Pas de frein ici : il ne sert qu'à la connexion.  Il faut déjà une session, et chaque
            // essai coûte un calcul PBKDF2 de 600 000 tours.
            const std::string current = body.contains("current") ? body["current"].as_string() : std::string();
            if (current.size() > password_max || !verify_password(current, p.password))
            {
                send_error(res, 401, "invalid_request_error", "the current password is wrong", "wrong_password");
                return;
            }
            std::string password;
            if (!password_of(body, "password", res, password)) return;
            resets.forget(p.id);
            p.password = hash_password(password);
            s->db().put_profile(p);
            s->db().remove_sessions_of(p.id, session_key(req.get_header_value("X-Gulliver-Session")));
            log_info("accounts: " + p.id + " changed its password");
            send_json(res, 200, ok_result(true));
        });
        /*
            TEMPORAIRE (essais de l'humain, 2026-11-26) : passer directement à un autre profil, sans mot
            de passe ni code.  Permis à la session de l'administrateur et aux sessions qu'une bascule a
            ouvertes (pour aller d'un profil à l'autre et revenir), jamais par la passerelle.  {profile}
            est l'identifiant visé ; la réponse est celle d'une connexion ({token, profile}).
        */
        srv.Post("/gulliver/v1/session/switch", [s](const httplib::Request& req, httplib::Response& res) {
            profile me;
            if (!session_of(*s, req, me))
            {
                send_error(res, 401, "invalid_request_error", "this request needs a session", "session_required");
                return;
            }
            const std::string key = session_key(req.get_header_value("X-Gulliver-Session"));
            bool switched;
            {
                std::lock_guard<std::mutex> lock(switched_lock);
                switched = switched_sessions.count(key) > 0;
            }
            if ((!me.admin && !switched) || is_remote(req))
            {
                send_error(res, 403, "invalid_request_error",
                    "only the administrator switches profiles, from the Mac or the home network", "admin_required");
                return;
            }
            json body;
            if (!parse_body(req, res, body)) return;
            const std::string id = body.contains("profile") ? body["profile"].as_string() : std::string();
            profile target;
            if (id.empty() || !s->db().find_profile(id, target))
            {
                send_error(res, 404, "invalid_request_error", "no profile of this id", "not_found");
                return;
            }
            json o = open_session(*s, target);
            {
                std::lock_guard<std::mutex> lock(switched_lock);
                switched_sessions.insert(session_key(o["token"].as_string()));
            }
            log_info("accounts: " + me.id + " switched directly to " + target.id + " (temporary switch)");
            send_json(res, 200, o);
        });
        // La gestion des profils, par l'administrateur seul : créer {name, email} (jamais un autre
        // administrateur ; la personne choisit son mot de passe par le lien « mot de passe oublié »),
        // renommer ou changer l'adresse {name?, email?}, supprimer (pas lui-même).  Depuis le 2026-11-23,
        // l'administrateur ne choisit plus le mot de passe des autres.
        srv.Post("/gulliver/v1/profiles", [s](const httplib::Request& req, httplib::Response& res) {
            profile me;
            if (!require_admin(*s, req, res, me)) return;
            json body;
            if (!parse_body(req, res, body)) return;
            const std::string name = profile_name_of(body);
            if (name.empty())
            {
                send_error(res, 400, "invalid_request_error",
                    "a name of 1 to 80 characters is required", "name");
                return;
            }
            const std::string email = email_of(body);
            if (email.empty())
            {
                send_error(res, 400, "invalid_request_error", "a valid mail address is required", "email");
                return;
            }
            profile exists;
            if (s->db().find_profile_by_name(name, exists))
            {
                send_error(res, 409, "invalid_request_error", "a profile already has this name", "name_taken");
                return;
            }
            if (s->db().find_profile_by_email(email, exists))
            {
                send_error(res, 409, "invalid_request_error", "another profile has this address", "email_taken");
                return;
            }
            profile p;
            p.id = random_hex(12);
            p.name = name;
            p.created = now_unix();
            p.last_used = p.created;
            p.email = email;
            try { s->db().put_profile(p); }
            catch (const std::exception&)
            {
                // Une collision de nom ou d'adresse au même instant, par exemple : la base l'a refusée.
                send_error(res, 409, "invalid_request_error", "a profile already has this name", "name_taken");
                return;
            }
            log_info("profiles: created " + p.id);
            send_json(res, 200, profile_json(p, true));
        });
        srv.Put(R"(/gulliver/v1/profiles/([^/]+))", [s](const httplib::Request& req, httplib::Response& res) {
            profile me;
            if (!require_admin(*s, req, res, me)) return;
            json body;
            if (!parse_body(req, res, body)) return;
            const std::string id = req.matches[1];
            profile p;
            if (!s->db().find_profile(id, p))
            {
                send_error(res, 404, "invalid_request_error", "no profile has this id", "profile_unknown");
                return;
            }
            // L'administrateur principal ne se change que par lui-même : un administrateur de secours qui
            // changerait son adresse ou son mot de passe prendrait sa place.
            if (p.id != me.id && p.id == principal_admin(*s))
            {
                send_error(res, 403, "invalid_request_error", "only the principal administrator changes his profile",
                    "principal_required");
                return;
            }
            if (body.contains("name"))
            {
                const std::string name = profile_name_of(body);
                if (name.empty())
                {
                    send_error(res, 400, "invalid_request_error", "a name of 1 to 80 characters is required", "name");
                    return;
                }
                profile other;
                if (s->db().find_profile_by_name(name, other) && other.id != id)
                {
                    send_error(res, 409, "invalid_request_error", "another profile already has this name", "name_taken");
                    return;
                }
                p.name = name;
            }
            // L'administrateur choisit le mot de passe d'un profil (demande de l'humain, 2026-11-26, qui revient
            // sur celle du 2026-11-23) : la règle des mots de passe s'applique, et les sessions du profil se
            // ferment (sauf celle de l'administrateur lui-même, s'il change le sien ici).
            std::string password;
            const bool new_password = body.contains("password");
            if (new_password && !password_of(body, "password", res, password)) return;
            // Nommer un administrateur de secours, ou le retirer : il en reste toujours un, et un administrateur
            // a une adresse pour se connecter.
            if (body.contains("admin"))
            {
                const bool admin = body["admin"].as_bool(p.admin);
                if (!admin && p.admin)
                {
                    const std::string principal = principal_admin(*s);
                    if (p.id == principal)
                    {
                        send_error(res, 409, "invalid_request_error", "the principal administrator is kept", "last_admin");
                        return;
                    }
                    if (me.id != principal)
                    {
                        send_error(res, 403, "invalid_request_error",
                            "only the principal administrator removes an administrator", "principal_required");
                        return;
                    }
                }
                if (admin && p.email.empty() && !body.contains("email"))
                {
                    send_error(res, 400, "invalid_request_error", "an administrator needs a mail address",
                        "admin_needs_email");
                    return;
                }
                if (admin != p.admin)
                    log_info("profiles: " + me.id + (admin ? " made " : " removed ") + p.id
                        + (admin ? " an administrator" : " from the administrators"));
                p.admin = admin;
            }
            if (body.contains("email"))
            {
                const std::string email = email_of(body);
                if (email.empty())
                {
                    send_error(res, 400, "invalid_request_error", "a valid mail address is required", "email");
                    return;
                }
                profile other;
                if (s->db().find_profile_by_email(email, other) && other.id != id)
                {
                    send_error(res, 409, "invalid_request_error", "another profile has this address", "email_taken");
                    return;
                }
                if (email != p.email) resets.forget(p.id);
                p.email = email;
            }
            if (new_password)
            {
                p.password = hash_password(password);
                resets.forget(p.id);
                throttle.succeeded(p.id);
            }
            try { s->db().put_profile(p); }
            catch (const std::exception&)
            {
                send_error(res, 409, "invalid_request_error", "another profile already has this name", "name_taken");
                return;
            }
            if (new_password)
            {
                s->db().remove_sessions_of(p.id, p.id == me.id ? session_key(req.get_header_value("X-Gulliver-Session"))
                                                               : std::string());
                log_info("accounts: " + me.id + " chose the password of " + p.id);
            }
            send_json(res, 200, profile_json(p, true));
        });
        srv.Delete(R"(/gulliver/v1/profiles/([^/]+))", [s](const httplib::Request& req, httplib::Response& res) {
            profile me;
            if (!require_admin(*s, req, res, me)) return;
            const std::string id = req.matches[1];
            profile p;
            if (!s->db().find_profile(id, p))
            {
                send_error(res, 404, "invalid_request_error", "no profile has this id", "profile_unknown");
                return;
            }
            if (p.admin)
            {
                send_error(res, 409, "invalid_request_error", "the administrator profile is kept", "admin_kept");
                return;
            }
            s->db().remove_profile(id);
            // Ses fichiers (images, documents de sa bibliothèque) et les passages de celle-ci, qui ne
            // suivent pas la clé étrangère des profils.
            s->db().remove_library_scope(id);
            s->forget_profile_models(id);
            remove_tree(join_path(s->profiles_dir(), id));
            log_info("profiles: removed " + id);
            send_json(res, 200, ok_result(true));
        });

        // Les données d'un profil : discussions et projets.  Chaque route commence par resolve_profile
        // (en-tête X-Gulliver-Profile).  Le corps et les réponses portent le JSON entier que la page
        // gère (champ "doc"), déjà parsé une fois ici pour vérifier qu'il tient dans les bornes.
        srv.Get("/gulliver/v1/profile/conversations", [s](const httplib::Request& req, httplib::Response& res) {
            profile p;
            if (!resolve_profile(*s, req, res, p)) return;
            json list = json::array();
            for (const std::string& doc : s->db().conversation_docs(p.id))
            {
                json d;
                if (json::parse(doc, d)) list.push_back(d);
            }
            json o = json::object();
            o["conversations"] = list;
            send_json(res, 200, o);
        });
        srv.Get(R"(/gulliver/v1/profile/conversations/([^/]+))", [s](const httplib::Request& req, httplib::Response& res) {
            profile p;
            if (!resolve_profile(*s, req, res, p)) return;
            std::string doc;
            if (!s->db().get_conversation(p.id, req.matches[1], doc))
            {
                send_error(res, 404, "invalid_request_error", "no conversation of this id in the profile", "not_found");
                return;
            }
            json d;
            json::parse(doc, d);
            send_json(res, 200, d);
        });
        srv.Put(R"(/gulliver/v1/profile/conversations/([^/]+))", [s](const httplib::Request& req, httplib::Response& res) {
            profile p;
            if (!resolve_profile(*s, req, res, p)) return;
            json body;
            if (!parse_body(req, res, body)) return;
            if (!body.contains("doc") || !body["doc"].is_object())
            {
                send_error(res, 400, "invalid_request_error", "a doc object is required", "doc");
                return;
            }
            const std::string id = req.matches[1];
            const std::string project = body.contains("project") ? body["project"].as_string() : std::string();
            const int64_t updated = body.contains("updated") ? body["updated"].as_int(0) : 0;
            // La révision optimiste : si le corps dit quelle valeur d'updated il croyait avoir, l'écriture
            // n'a lieu que si elle n'a pas changé entre-temps (409 sinon).  Sans ce champ, écriture forcée.
            const int64_t expected = body.contains("expected_updated") ? body["expected_updated"].as_int(-1) : -1;
            const bool ok = s->db().put_conversation(p.id, id, project, updated, body["doc"].dump(), expected);
            if (!ok)
            {
                send_error(res, 409, "invalid_request_error",
                    "the conversation changed since it was read; read it again and retry", "revision_conflict");
                return;
            }
            send_json(res, 200, ok_result(true));
        });
        srv.Delete(R"(/gulliver/v1/profile/conversations/([^/]+))", [s](const httplib::Request& req, httplib::Response& res) {
            profile p;
            if (!resolve_profile(*s, req, res, p)) return;
            s->db().delete_conversation(p.id, req.matches[1]);
            send_json(res, 200, ok_result(true));
        });

        srv.Get("/gulliver/v1/profile/projects", [s](const httplib::Request& req, httplib::Response& res) {
            profile p;
            if (!resolve_profile(*s, req, res, p)) return;
            json list = json::array();
            for (const std::string& doc : s->db().project_docs(p.id))
            {
                json d;
                if (json::parse(doc, d)) list.push_back(d);
            }
            json o = json::object();
            o["projects"] = list;
            send_json(res, 200, o);
        });
        srv.Get(R"(/gulliver/v1/profile/projects/([^/]+))", [s](const httplib::Request& req, httplib::Response& res) {
            profile p;
            if (!resolve_profile(*s, req, res, p)) return;
            std::string doc;
            if (!s->db().get_project(p.id, req.matches[1], doc))
            {
                send_error(res, 404, "invalid_request_error", "no project of this id in the profile", "not_found");
                return;
            }
            json d;
            json::parse(doc, d);
            send_json(res, 200, d);
        });
        srv.Put(R"(/gulliver/v1/profile/projects/([^/]+))", [s](const httplib::Request& req, httplib::Response& res) {
            profile p;
            if (!resolve_profile(*s, req, res, p)) return;
            json body;
            if (!parse_body(req, res, body)) return;
            if (!body.contains("doc") || !body["doc"].is_object())
            {
                send_error(res, 400, "invalid_request_error", "a doc object is required", "doc");
                return;
            }
            const std::string name = body["doc"].contains("name") ? body["doc"]["name"].as_string() : std::string();
            s->db().put_project(p.id, req.matches[1], name, body["doc"].dump());
            send_json(res, 200, ok_result(true));
        });
        srv.Delete(R"(/gulliver/v1/profile/projects/([^/]+))", [s](const httplib::Request& req, httplib::Response& res) {
            profile p;
            if (!resolve_profile(*s, req, res, p)) return;
            s->db().delete_project(p.id, req.matches[1]);
            send_json(res, 200, ok_result(true));
        });

        // Les réglages de la page, par profil (thème, nom, prompt système, mémoire…).  Chaque valeur
        // est un JSON quelconque, gardé sérialisé.  GET rend l'objet entier {clé: valeur} ; PUT écrit
        // les clés de l'objet du corps (une valeur null efface la clé, comme un oubli de réglage).
        srv.Get("/gulliver/v1/profile/page-settings", [s](const httplib::Request& req, httplib::Response& res) {
            profile p;
            if (!resolve_profile(*s, req, res, p)) return;
            const json stored = s->db().page_settings(p.id);
            json out = json::object();
            for (const auto& kv : stored.items())
            {
                json v;
                if (json::parse(kv.second.as_string(), v)) out[kv.first] = v;
            }
            send_json(res, 200, out);
        });
        srv.Put("/gulliver/v1/profile/page-settings", [s](const httplib::Request& req, httplib::Response& res) {
            profile p;
            if (!resolve_profile(*s, req, res, p)) return;
            json body;
            if (!parse_body(req, res, body)) return;
            for (const auto& kv : body.items())
            {
                // Les modèles du profil passent par /profile/models, qui les charge.
                if (kv.first == "chat_models") continue;
                s->db().set_page_setting(p.id, kv.first, kv.second.dump());
            }
            send_json(res, 200, ok_result(true));
        });
        /*
            La mise à jour de la mémoire de l'utilisateur (7.36.0, morceau 8 de l'inventaire du JavaScript ; updateMemory
            de web/js/memory.js, retiré de la page) : {force, context, read_rate} -> {ran, added, moved, rewritten,
            proposed, discarded, settings, marks}.  Le service lit les questions que la mémoire n'a pas lues dans les
            discussions du profil, demande les faits nouveaux au modèle de fond, garde ceux qu'appuient les mots de
            l'utilisateur, fusionne, raccourcit au besoin, enregistre la mémoire dans les réglages de la page et marque
            les discussions lues ; chaque étape est celle de la page (host/memory.h).  context et read_rate sont le
            contexte et la vitesse de lecture du modèle de fond tels que la page les connaît.  Une mise à jour à la
            fois par profil (409 memory_busy) : le service tient le rôle du bail que les onglets se passaient.
        */
        srv.Post("/gulliver/v1/profile/memory/update", [s](const httplib::Request& req, httplib::Response& res) {
            profile p;
            if (!resolve_profile(*s, req, res, p)) return;
            json body;
            if (!parse_body(req, res, body)) return;
            static std::mutex busy_lock;
            static std::set<std::string> busy;
            {
                std::lock_guard<std::mutex> lock(busy_lock);
                if (!busy.insert(p.id).second)
                {
                    send_error(res, 409, "invalid_request_error", "the memory of this profile is being updated", "memory_busy");
                    return;
                }
            }
            struct release_busy
            {
                std::string id;
                ~release_busy()
                {
                    std::lock_guard<std::mutex> lock(busy_lock);
                    busy.erase(id);
                }
            } release{ p.id };
            const bool force = body["force"].as_bool(false);
            const long context = std::max(0L, static_cast<long>(body["context"].as_double(0)));
            const double read_rate = std::max(0.0, body["read_rate"].as_double(0));
            const std::function<bool()> stop = [&req]() { return client_left(req); };

            // Les réglages de la mémoire tels qu'ils sont enregistrés (storedMemory), avec les valeurs par défaut de la page.
            struct stored_memory
            {
                bool enabled = true, sensitive = false;
                std::string memory, pinned, language;
                double reset = 0;
            };
            const auto read_settings = [&]() {
                stored_memory m;
                const json st = s->db().page_settings(p.id);
                const auto value = [&](const char* k) {
                    json v;
                    if (st.contains(k)) json::parse(st[k].as_string(), v);
                    return v;
                };
                const json enabled = value("memoryEnabled"), sensitive = value("memorySensitive");
                if (enabled.is_bool()) m.enabled = enabled.as_bool(true);
                else if (!enabled.is_null()) m.enabled = enabled.as_double(0) != 0 || (enabled.is_string() && !enabled.as_string().empty());
                if (sensitive.is_bool()) m.sensitive = sensitive.as_bool(false);
                m.memory = value("memory").as_string();
                m.pinned = value("memoryPinned").as_string();
                m.language = value("memoryLanguage").as_string();
                m.reset = value("memoryReset").as_double(0);
                return m;
            };
            json out = json::object();
            out["ran"] = false;
            const stored_memory stored = read_settings();
            if (!stored.enabled)
            {
                send_json(res, 200, out);
                return;
            }

            // Les questions que la mémoire n'a pas lues (pendingMemory), les discussions changées le moins récemment d'abord.
            struct pending_conversation
            {
                double updated = 0;
                memory_item item;
            };
            std::vector<pending_conversation> all;
            long questions = 0;
            double chars = 0;
            for (const std::string& doc : s->db().conversation_docs(p.id))
            {
                json c;
                if (!json::parse(doc, c) || c["incognito"].as_bool(false) || !c["messages"].is_array()) continue;
                const json& messages = c["messages"];
                const long mark = static_cast<long>(c["memoryMark"].as_double(0));
                if (static_cast<long>(messages.size()) <= mark) continue;
                pending_conversation pc;
                pc.updated = c["updated"].as_double(0);
                pc.item.id = c["id"].as_string();
                pc.item.to = static_cast<long>(messages.size());
                for (long i = std::max(0L, mark); i < static_cast<long>(messages.size()); ++i)
                {
                    const json& m = messages[static_cast<size_t>(i)];
                    const std::string text = m["content"].is_string() ? m["content"].as_string() : std::string();
                    if (m["role"].as_string() == "user" && !js_trim(text).empty())
                    {
                        pc.item.asked.push_back({ text, i + 1 });
                        chars += static_cast<double>(js_length(text));
                    }
                }
                questions += static_cast<long>(pc.item.asked.size());
                all.push_back(std::move(pc));
            }
            std::stable_sort(all.begin(), all.end(), [](const auto& a, const auto& b) { return a.updated < b.updated; });
            std::vector<memory_item> items;
            for (auto& pc : all) items.push_back(std::move(pc.item));
            const bool enough = !items.empty() && (force || questions >= 3 || chars >= 1200);
            // La mémoire est écrite en français, la langue de l'interface : une mémoire d'une autre langue est réécrite.
            const std::string target = "fr";
            const bool foreign = !stored.memory.empty() && !stored.language.empty() && stored.language != target;
            if (!enough && !foreign)
            {
                send_json(res, 200, out);
                return;
            }
            out["ran"] = true;
            const bool sensitive = stored.sensitive;
            const long words = memory_limit_words(context ? context : 8192);
            const std::string current = stored.memory;
            std::vector<std::string> pinned = memory_sentences(stored.pinned, true);
            // Vrai quand la mémoire a été remise à zéro, modifiée ou désactivée entre-temps : la mise à jour s'arrête.
            const auto changed = [&]() {
                const stored_memory now = read_settings();
                return !now.enabled || now.memory != current || now.reset != stored.reset;
            };
            const auto numbered = [](const std::vector<std::string>& lines) {
                std::string t;
                for (size_t k = 0; k < lines.size(); ++k) t += (k ? "\n" : "") + ("[" + std::to_string(k + 1) + "] ") + lines[k];
                return t;
            };
            const auto ask = [&](const std::string& system, const std::string& user, long max_tokens, std::string& text,
                background_failure& failure) {
                json messages = json::array();
                json a = json::object(), b = json::object();
                a["role"] = "system";
                a["content"] = system;
                b["role"] = "user";
                b["content"] = user;
                messages.push_back(a);
                messages.push_back(b);
                return background_chat(*s, messages, static_cast<int>(max_tokens), -1, text, failure, stop);
            };
            const auto leave = [&]() {
                out["ran"] = false;
                send_json(res, 200, out);
            };
            std::vector<std::string> lines = memory_sentences(current, true);
            bool rewritten = false;
            background_failure failure;
            if (!lines.empty() && foreign)
            {
                std::string answer;
                const bool ok = ask(memory_translate_instructions(), "<memory>\n" + numbered(lines)
                    + "\n</memory>\n\nRewrite every sentence in French.",
                    static_cast<long>(std::ceil(static_cast<double>(word_count(lines)) * 2.5)) + 8 * static_cast<long>(lines.size()) + 32,
                    answer, failure);
                if (!ok && failure.code == "aborted") return;
                if (changed()) return leave();
                std::vector<std::string> translated;
                if (ok && translated_sentences(lines, answer, translated))
                {
                    const std::set<std::string> kept(pinned.begin(), pinned.end());
                    std::vector<std::string> next;
                    for (size_t k = 0; k < translated.size(); ++k)
                        if (kept.count(lines[k])) next.push_back(translated[k]);
                    pinned = next;
                    lines = translated;
                    rewritten = true;
                }
            }
            long added = 0, moved = 0;
            std::vector<memory_mark> marks;
            if (enough && chars >= 40)
            {
                const double budget = std::floor(std::min(0.5 * static_cast<double>(context ? context : 8192),
                    std::max(2048.0, 30 * read_rate)) * 3.6);
                const std::string read = memory_reading(items, static_cast<long>(budget), marks);
                std::string answer;
                if (!ask(memory_delta_instructions(words, sensitive), "<memory>\n" + (lines.empty() ? std::string("(empty)") : numbered(lines))
                        + "\n</memory>\n\n<messages>\n" + read + "\n</messages>\n\nWrite the new facts in French, each with the words of the user.",
                        static_cast<long>(std::ceil(static_cast<double>(words) * 3.2)) + 32, answer, failure))
                {
                    if (failure.code != "aborted") send_background_failure(res, failure);
                    return;
                }
                if (changed()) return leave();
                const grounded delta = grounded_facts(answer, read, sensitive);
                out["proposed"] = static_cast<long long>(delta.proposed);
                out["discarded"] = static_cast<long long>(delta.discarded);
                log_info("memory: " + std::to_string(delta.proposed) + " facts proposed, " + std::to_string(delta.discarded)
                    + " left out, unsupported by the words of the user");
                // Un fait qui en remplace un prend sa place, un fait redit passe à la fin avec les nouveaux ; les phrases que
                // l'utilisateur a écrites restent, sauf si ses mots changent l'une d'elles.
                std::set<std::string> kept(pinned.begin(), pinned.end());
                std::vector<std::string> recent;
                std::vector<std::optional<std::string>> slots(lines.begin(), lines.end());
                for (const memory_fact& fact : delta.facts)
                {
                    const long long k = fact.replaces - 1;
                    if (k >= 0 && k < static_cast<long long>(slots.size()) && slots[static_cast<size_t>(k)])
                    {
                        auto& slot = slots[static_cast<size_t>(k)];
                        if (*slot != fact.text) ++added;
                        kept.erase(*slot);
                        slot.reset();
                        recent.push_back(fact.text);
                        continue;
                    }
                    const auto same = std::find_if(slots.begin(), slots.end(),
                        [&](const auto& l) { return l && same_fact(*l, fact.text); });
                    if (same != slots.end())
                    {
                        if (!kept.count(**same))
                        {
                            recent.push_back(**same);
                            same->reset();
                            ++moved;
                        }
                        continue;
                    }
                    if (std::any_of(recent.begin(), recent.end(), [&](const std::string& l) { return same_fact(l, fact.text); }))
                        continue;
                    recent.push_back(fact.text);
                    ++added;
                }
                if (added || moved)
                {
                    lines.clear();
                    for (const auto& l : slots)
                        if (l) lines.push_back(*l);
                    lines.insert(lines.end(), recent.begin(), recent.end());
                    std::vector<std::string> next;
                    for (const auto& x : pinned)
                        if (kept.count(x)) next.push_back(x);
                    pinned = next;
                }
                if (added && word_count(lines) > word_count(pinned) + learned_room(words, pinned))
                {
                    // Les faits appris réécrits dans la place que leur laissent les phrases de l'utilisateur.
                    std::string learned;
                    for (const auto& x : lines)
                        if (std::find(pinned.begin(), pinned.end(), x) == pinned.end()) learned += (learned.empty() ? "" : " ") + x;
                    const long room = learned_room(words, pinned);
                    std::string compact;
                    const bool ok = ask(memory_compact_instructions(room, sensitive), "<memory>\n" + learned + "\n</memory>",
                        static_cast<long>(std::ceil(static_cast<double>(room) * 2.2)) + 16, compact, failure);
                    if (!ok && failure.code == "aborted") return;
                    if (changed()) return leave();
                    const std::vector<std::string> compacted = ok ? memory_sentences(compact, sensitive) : std::vector<std::string>();
                    if (!compacted.empty() && static_cast<double>(word_count(compacted)) <= static_cast<double>(room) * 1.2)
                    {
                        lines = pinned;
                        lines.insert(lines.end(), compacted.begin(), compacted.end());
                    }
                }
            }
            // Les faits appris prennent la place que leur laissent les phrases de l'utilisateur, la moitié de la mémoire
            // au moins ; une mémoire que l'utilisateur a écrite peut prendre deux fois sa taille tant qu'aucun fait ne la
            // rejoint.
            if (added || moved || rewritten || list_memory(current))
            {
                const long limit = word_count(pinned) + learned_room(words, pinned);
                const std::set<std::string> pinned_set(pinned.begin(), pinned.end());
                std::string pinned_text;
                for (size_t k = 0; k < pinned.size(); ++k) pinned_text += (k ? " " : "") + pinned[k];
                json settings = json::object();
                settings["memory"] = memory_paragraph(lines, added ? limit : std::max(limit, words * 2), pinned_set);
                settings["memoryPinned"] = pinned_text;
                settings["memoryUpdated"] = static_cast<long long>(std::chrono::duration_cast<std::chrono::milliseconds>(
                    std::chrono::system_clock::now().time_since_epoch()).count());
                settings["memoryLanguage"] = target;
                for (const auto& kv : settings.items()) s->db().set_page_setting(p.id, kv.first, kv.second.dump());
                out["settings"] = settings;
            }
            // Les questions trop courtes pour dire quoi que ce soit sont lues malgré tout.
            if (enough && chars < 40)
            {
                marks.clear();
                for (const auto& item : items) marks.push_back({ item.id, item.to });
            }
            // Les discussions lues jusqu'aux questions prises : la marque change sur la discussion enregistrée, relue,
            // pour que les messages enregistrés entre-temps restent (révision optimiste, comme updateConversations).
            json done = json::array();
            for (const memory_mark& mk : marks)
            {
                for (int attempt = 0; attempt < 5; ++attempt)
                {
                    std::string doc;
                    json c;
                    if (!s->db().get_conversation(p.id, mk.id, doc) || !json::parse(doc, c)) break;
                    const long length = c["messages"].is_array() ? static_cast<long>(c["messages"].size()) : 0;
                    const long to = std::min(mk.to, length);
                    if (static_cast<long>(c["memoryMark"].as_double(0)) >= to) break;
                    c["memoryMark"] = static_cast<long long>(to);
                    const int64_t updated = static_cast<int64_t>(c["updated"].as_double(0));
                    if (s->db().put_conversation(p.id, mk.id, c["projectId"].as_string(), updated, c.dump(), updated)) break;
                }
                json one = json::object();
                one["id"] = mk.id;
                one["to"] = static_cast<long long>(mk.to);
                done.push_back(one);
            }
            out["marks"] = done;
            out["added"] = static_cast<long long>(added);
            out["moved"] = static_cast<long long>(moved);
            out["rewritten"] = rewritten;
            send_json(res, 200, out);
        });
        /*
            Les modèles de discussion du profil (2026-11-26) : GET rend {models: {rôle: modèle}} (les rôles sans
            choix suivent le modèle commun) ; PUT {role, model} choisit un modèle installé pour un rôle (general,
            code, security), chargé aussitôt, ou {role, model: ""} rend le rôle au modèle commun.  Depuis le Mac et
            le réseau de la maison seulement : un chargement prend de la mémoire du Mac.
        */
        srv.Get("/gulliver/v1/profile/models", [s](const httplib::Request& req, httplib::Response& res) {
            profile p;
            if (!resolve_profile(*s, req, res, p)) return;
            json m = json::object();
            for (const auto& kv : s->profile_models(p.id)) m[kv.first] = kv.second;
            json o = json::object();
            o["models"] = m;
            send_json(res, 200, o);
        });
        srv.Put("/gulliver/v1/profile/models", [s](const httplib::Request& req, httplib::Response& res) {
            profile p;
            if (!resolve_profile(*s, req, res, p)) return;
            if (is_remote(req))
            {
                send_error(res, 403, "invalid_request_error", "the models of a profile are chosen from the Mac or the "
                    "home network", "remote_refused");
                return;
            }
            json body;
            if (!parse_body(req, res, body)) return;
            user_error error;
            const bool ok = s->choose_profile_model(p.id, body["role"].str("general"), body["model"].str(""), error);
            send_json(res, ok ? 200 : 400, ok_result(ok, error));
        });

        // Les index nommés d'un profil (chaque combinaison modèle + découpage).  Lister, créer/mettre à
        // jour, rendre actif, supprimer.  L'index actif est celui où les passages sont rangés et cherchés.
        srv.Get("/gulliver/v1/profile/indexes", [s](const httplib::Request& req, httplib::Response& res) {
            profile p;
            if (!resolve_profile(*s, req, res, p)) return;
            json list = json::array();
            for (const index_record& r : s->db().indexes(p.id)) list.push_back(index_json(r));
            json o = json::object();
            o["indexes"] = list;
            o["active"] = s->db().active_index(p.id);
            send_json(res, 200, o);
        });
        srv.Post("/gulliver/v1/profile/indexes", [s](const httplib::Request& req, httplib::Response& res) {
            profile p;
            if (!resolve_profile(*s, req, res, p)) return;
            json body;
            if (!parse_body(req, res, body)) return;
            const std::string name = profile_name_of(body);  // mêmes bornes qu'un nom de profil
            if (name.empty())
            {
                send_error(res, 400, "invalid_request_error", "a name of 1 to 80 characters is required", "name");
                return;
            }
            index_record r;
            r.id = random_hex(12);
            r.name = name;
            r.embed_model = body.contains("embed_model") ? body["embed_model"].as_string() : std::string();
            r.passage_chars = body.contains("passage_chars") ? body["passage_chars"].as_int(1200) : 1200;
            r.overlap_chars = body.contains("overlap_chars") ? body["overlap_chars"].as_int(240) : 240;
            r.created = now_unix();
            r.active = s->db().indexes(p.id).empty();  // le premier index est actif d'office
            s->db().put_index(p.id, r);
            send_json(res, 200, index_json(r));
        });
        srv.Put(R"(/gulliver/v1/profile/indexes/([^/]+)/active)", [s](const httplib::Request& req, httplib::Response& res) {
            profile p;
            if (!resolve_profile(*s, req, res, p)) return;
            index_record r;
            if (!s->db().find_index(p.id, req.matches[1], r))
            {
                send_error(res, 404, "invalid_request_error", "no index of this id in the profile", "not_found");
                return;
            }
            s->db().set_active_index(p.id, req.matches[1]);
            send_json(res, 200, ok_result(true));
        });
        srv.Delete(R"(/gulliver/v1/profile/indexes/([^/]+))", [s](const httplib::Request& req, httplib::Response& res) {
            profile p;
            if (!resolve_profile(*s, req, res, p)) return;
            s->db().remove_index(p.id, req.matches[1]);
            send_json(res, 200, ok_result(true));
        });

        // L'index RAG d'un profil : les passages des documents, avec leurs vecteurs en base64.
        // GET chunks?owner=…  : les passages d'un propriétaire ; GET chunks?doc=… : ceux d'un document.
        // GET chunks/status?owner=…&model=… : les comptes par document, sans transférer les vecteurs.
        // GET chunks/documents : les couples (owner, doc) distincts (pour l'élagage au démarrage).
        // PUT chunks/<doc> {records:[…]} : remplace en bloc les passages d'un document.
        // DELETE chunks?owner=…  ou  ?doc=… : efface par propriétaire ou par document.
        srv.Get("/gulliver/v1/profile/chunks", [s](const httplib::Request& req, httplib::Response& res) {
            profile p;
            if (!resolve_profile(*s, req, res, p)) return;
            const std::string owner = req.get_param_value("owner");
            const std::string doc = req.get_param_value("doc");
            if (owner.empty() == doc.empty())
            {
                send_error(res, 400, "invalid_request_error", "exactly one of owner or doc is required", "owner_or_doc");
                return;
            }
            const std::vector<chunk_record> records = owner.empty()
                ? s->db().chunks_of_document(p.id, doc, s->db().active_index(p.id)) : s->db().chunks_of(p.id, owner, s->db().active_index(p.id));
            /*
                Les vecteurs ne sont pas rendus par défaut (R31 du guide ANSSI-PA-119 : un vecteur laisse
                deviner une partie du texte) : ?vectors=1 les demande, pour l'administrateur seulement,
                depuis le Mac ou la maison.  La page n'en a plus besoin (le service cherche lui-même).
            */
            profile admin;
            const bool with_vectors = req.get_param_value("vectors") == "1";
            if (with_vectors && !require_admin(*s, req, res, admin)) return;
            json list = json::array();
            for (const chunk_record& c : records)
            {
                json one = chunk_json(c);
                if (!with_vectors) one["vector"] = std::string();
                list.push_back(one);
            }
            json o = json::object();
            o["chunks"] = list;
            send_json(res, 200, o);
        });
        srv.Get("/gulliver/v1/profile/chunks/status", [s](const httplib::Request& req, httplib::Response& res) {
            profile p;
            if (!resolve_profile(*s, req, res, p)) return;
            const std::string owner = req.get_param_value("owner");
            const std::string model = req.get_param_value("model");
            json list = json::array();
            for (const chunk_status_row& r : s->db().chunk_status(p.id, owner, model, s->db().active_index(p.id)))
            {
                json o = json::object();
                o["doc"] = r.doc;
                o["passages"] = static_cast<long long>(r.passages);
                o["vectors"] = static_cast<long long>(r.vectors);
                o["model"] = r.model;
                list.push_back(o);
            }
            json o = json::object();
            o["status"] = list;
            send_json(res, 200, o);
        });
        srv.Get("/gulliver/v1/profile/chunks/documents", [s](const httplib::Request& req, httplib::Response& res) {
            profile p;
            if (!resolve_profile(*s, req, res, p)) return;
            json list = json::array();
            for (const auto& od : s->db().chunk_documents(p.id, s->db().active_index(p.id)))
            {
                json o = json::object();
                o["owner"] = od.first;
                o["doc"] = od.second;
                list.push_back(o);
            }
            json o = json::object();
            o["documents"] = list;
            send_json(res, 200, o);
        });
        srv.Put(R"(/gulliver/v1/profile/chunks/([^/]+))", [s](const httplib::Request& req, httplib::Response& res) {
            profile p;
            if (!resolve_profile(*s, req, res, p)) return;
            json body;
            if (!parse_body(req, res, body)) return;
            if (!body.contains("records") || !body["records"].is_array())
            {
                send_error(res, 400, "invalid_request_error", "a records array is required", "records");
                return;
            }
            std::vector<chunk_record> records;
            for (const auto& r : body["records"].elements()) records.push_back(chunk_of_json(r));
            s->db().replace_chunks(p.id, req.matches[1], records, s->db().active_index(p.id));
            send_json(res, 200, ok_result(true));
        });
        srv.Delete("/gulliver/v1/profile/chunks", [s](const httplib::Request& req, httplib::Response& res) {
            profile p;
            if (!resolve_profile(*s, req, res, p)) return;
            const std::string owner = req.get_param_value("owner");
            const std::string doc = req.get_param_value("doc");
            if (owner.empty() == doc.empty())
            {
                send_error(res, 400, "invalid_request_error", "exactly one of owner or doc is required", "owner_or_doc");
                return;
            }
            if (owner.empty()) s->db().delete_chunks_of_document(p.id, doc, s->db().active_index(p.id));
            else s->db().delete_chunks_of_owner(p.id, owner, s->db().active_index(p.id));
            send_json(res, 200, ok_result(true));
        });

        // La recherche documentaire côté service : corps {question, owners:[...], engine?}.  Charge les
        // passages des propriétaires, cherche avec le moteur choisi (lexical pour l'instant ; dense et
        // hybrid viennent ensuite) et renvoie les extraits.  Le moteur lexical n'a pas besoin de vecteur.
        srv.Post("/gulliver/v1/profile/search", [s](const httplib::Request& req, httplib::Response& res) {
            profile prof;
            if (!resolve_profile(*s, req, res, prof)) return;
            json body;
            if (!parse_body(req, res, body)) return;
            const std::string question = body.contains("question") ? body["question"].as_string() : std::string();
            /*
                Le vecteur de la question (7.29.0) : calculé ici avec le modèle d'embedding du service (celui de
                l'indexation), la question mise en forme comme le veut le modèle ; un vecteur fourni par une page
                d'avant reste lu.  Sans modèle chargé ou en cas d'échec, la recherche se fait par les mots.
            */
            std::vector<float> question_vec;
            std::string question_model = body["model"].str();
            if (!body["question_vector"].str().empty())
            {
                const std::string bytes = base64_decode(body["question_vector"].as_string());
                question_vec.resize(bytes.size() / sizeof(float));
                std::memcpy(question_vec.data(), bytes.data(), question_vec.size() * sizeof(float));
            }
            else if (question.find_first_not_of(" \t\r\n") != std::string::npos)
            {
                question_model = s->resolve_embedding_model(question_model);
                std::vector<std::vector<char>> vecs;
                std::string error;
                if (!question_model.empty()
                    && embed_texts(*s, question_model, { embedding_question(question_model, question) }, vecs, error,
                        [s, &req]() { return s->stopping() || req.is_connection_closed(); })
                    && vecs.size() == 1 && vecs[0].size() % sizeof(float) == 0)
                {
                    question_vec.resize(vecs[0].size() / sizeof(float));
                    std::memcpy(question_vec.data(), vecs[0].data(), vecs[0].size());
                }
            }
            std::vector<rag_passage> passages;
            // Les passages des pièces jointes (par propriétaire), puis ceux de la bibliothèque du profil et
            // de la bibliothèque commune avec {library: true}.
            std::vector<std::vector<chunk_record>> groups;
            if (body.contains("owners") && body["owners"].is_array())
                for (const auto& o : body["owners"].elements())
                    groups.push_back(s->db().chunks_of(prof.id, o.as_string(), s->db().active_index(prof.id)));
            if (body.contains("library") && body["library"].as_bool(false))
            {
                /*
                    La bibliothèque n'a pas été jointe à la question : un de ses passages n'est gardé que s'il s'en
                    approche vraiment, par le sens (cosinus d'au moins 0,5) ou par les mots (au moins la moitié des
                    mots de la question).  Sans ce tri, chaque question recevait les passages les « moins loin »,
                    même sans rapport (mesuré le 2026-11-27 avec Qwen3-Embedding 0.6B : 0,26 à 0,46 sans rapport,
                    0,54 à 0,62 pour ceux qui répondent).
                */
                const std::vector<std::string> qt = rag_terms(body.contains("question") ? body["question"].as_string()
                                                                                         : std::string());
                const std::set<std::string> qterms(qt.begin(), qt.end());
                const size_t need = std::max<size_t>(1, (qterms.size() + 1) / 2);
                const std::vector<float>& qv = question_vec;
                const std::string& qmodel = question_model;
                const auto close_enough = [&](const chunk_record& c) {
                    if (!qv.empty() && c.model == qmodel && c.vector.size() == qv.size() * sizeof(float))
                    {
                        std::vector<float> v(qv.size());
                        std::memcpy(v.data(), c.vector.data(), c.vector.size());
                        double dot = 0, na = 0, nb = 0;
                        for (size_t k = 0; k < v.size(); ++k) { dot += v[k] * qv[k]; na += v[k] * v[k]; nb += qv[k] * qv[k]; }
                        if (na > 0 && nb > 0 && dot / std::sqrt(na * nb) >= 0.5) return true;
                    }
                    if (qterms.empty()) return false;
                    size_t found = 0;
                    std::set<std::string> seen;
                    for (const std::string& t : rag_terms(c.text))
                        if (qterms.count(t) && seen.insert(t).second && ++found >= need) return true;
                    return false;
                };
                for (const std::string& scope : { prof.id, std::string() })
                {
                    std::vector<chunk_record> kept;
                    for (chunk_record& c : s->db().library_chunks(scope, true))
                        if (close_enough(c)) kept.push_back(std::move(c));
                    groups.push_back(std::move(kept));
                }
                /*
                    Les textes de Tortue Tech et de Robby (9.37.0).  Parmi des dizaines de milliers de passages, il s'en
                    trouve toujours un d'assez proche : le seuil est donc plus haut que pour les documents déposés.
                    Mesuré le 2026-12-28, le meilleur passage de 14 questions sans rapport : 0,45 au plus dans les
                    référentiels, 0,59 dans les mails ; celui de 12 questions de cybersécurité dans les référentiels : 0,56 au
                    moins.  Une base en panne ne prive pas la question de sa réponse.
                */
                try
                {
                    for (const std::string& source : external_sources(*s, req, prof))
                        groups.push_back(s->external_texts().search(question_vec, question_model, { source },
                            source == "mails" ? 20 : 40, source == "mails" ? 0.60 : 0.55));
                }
                catch (const std::exception& e) { log_warning(std::string("external library: ") + e.what()); }
            }
            {
                for (const auto& group : groups)
                {
                    for (const chunk_record& c : group)
                    {
                        rag_passage rp;
                        rp.id = c.id; rp.doc = c.doc; rp.name = c.name; rp.where = c.where;
                        rp.ordinal = c.ordinal; rp.text = c.text; rp.model = c.model;
                        // Le vecteur (octets float) repassé en floats pour les moteurs dense et hybrid.
                        if (!c.vector.empty())
                        {
                            rp.vector.resize(c.vector.size() / sizeof(float));
                            std::memcpy(rp.vector.data(), c.vector.data(), rp.vector.size() * sizeof(float));
                        }
                        passages.push_back(std::move(rp));
                    }
                }
            }
            const host_settings cfg = s->settings().get();
            rag_search_options opt;
            opt.limit = cfg.rag_top_k;
            opt.rerank = cfg.rag_rerank;
            if (body.contains("limit")) opt.limit = static_cast<int>(body["limit"].as_int(opt.limit));
            if (body.contains("budget")) opt.budget = body["budget"].as_int(opt.budget);
            /*
                Des bornes fixées par le service, quoi que demande la page (R18, R27 et R29 du guide
                ANSSI-PA-119) : 40 extraits et 200 000 caractères au plus par recherche.  La page en
                demande 24 et quelque 60 000 au plus (excerptBudget de web/js/context.js).
            */
            opt.limit = std::max(1, std::min(opt.limit, 40));
            opt.budget = std::max<long long>(1000, std::min<long long>(opt.budget, 200000));
            opt.model = question_model;
            if (body.contains("rerank")) opt.rerank = body["rerank"].as_bool(opt.rerank);
            // Le vecteur de la question (pour les moteurs dense et hybrid), calculé plus haut.
            opt.question_vector = question_vec;
            const std::string engine_name = body.contains("engine") ? body["engine"].as_string() : cfg.rag_engine;
            std::unique_ptr<rag_engine> engine = engine_for(engine_name);
            const std::vector<rag_excerpt> hits = engine->search(passages, question, opt);
            /*
                Les extraits que la page ne veut pas (7.29.0, filtrés jusqu'ici dans la page) : ceux d'un document de
                skip, et ceux dont tous les passages sont dans exclude (déjà donnés au modèle) ; un extrait dont une
                partie seulement des passages est exclue reste.  Comme dans la page, un extrait sans passage est
                écarté dès que exclude est donné.
            */
            std::set<std::string> skip, exclude, images;
            for (const auto& d : body["skip"].elements()) skip.insert(d.str());
            const bool excluding = body["exclude"].is_array();
            for (const auto& p : body["exclude"].elements()) exclude.insert(p.str());
            // Les documents qui sont les descriptions des images du projet, pour le bloc des extraits.
            for (const auto& d : body["images"].elements()) images.insert(d.str());
            std::vector<block_excerpt> block;
            json list = json::array();
            for (const rag_excerpt& e : hits)
            {
                if (skip.count(e.doc)) continue;
                if (excluding
                    && std::all_of(e.passages.begin(), e.passages.end(),
                        [&](const std::string& id) { return exclude.count(id) > 0; }))
                    continue;
                block.push_back({ e.name, e.where, e.text, images.count(e.doc) > 0 });
                json o = json::object();
                o["doc"] = e.doc; o["name"] = e.name; o["where"] = e.where; o["text"] = e.text;
                o["score"] = e.score;
                json ids = json::array();
                for (const std::string& id : e.passages) ids.push_back(id);
                o["passages"] = ids;
                list.push_back(o);
            }
            json out = json::object();
            out["excerpts"] = list;
            /*
                Avec {block: true} (7.31.0), le bloc <excerpts> que la page joint à la question, mis en forme ici :
                ses balises ne peuvent être ni fermées ni imitées par le texte des documents (host/spotlight, R34).
            */
            if (body["block"].as_bool(false)) out["context"] = excerpts_block(block);
            out["engine"] = engine->name();
            send_json(res, 200, out);
        });

        /*
            Indexe un document entièrement côté service : le navigateur envoie le texte brut, le
            service le découpe (rag_chunk) ET calcule les vecteurs (embed_texts), puis les range —
            plus aucun découpage ni orchestration d'embedding dans le navigateur.  La réponse est un
            flux d'événements (text/event-stream) qui porte la progression (": progress done total"),
            comme le chat, pour garder la barre de progression et l'annulation : un client parti
            arrête l'indexation en cours.  Corps {owner, doc, name, text, persistent?}.  Sans modèle
            d'embedding, les passages sont rangés sans vecteur (recherche par les mots).
        */
        srv.Post(R"(/gulliver/v1/profile/documents/([^/]+)/index)",
            [s](const httplib::Request& req, httplib::Response& res) {
            profile prof;
            if (!resolve_profile(*s, req, res, prof)) return;
            json body;
            if (!parse_body(req, res, body)) return;
            const std::string doc = req.matches[1];
            const std::string owner = body.contains("owner") ? body["owner"].as_string() : std::string();
            const std::string name = body.contains("name") ? body["name"].as_string() : std::string();
            const std::string text = body.contains("text") ? body["text"].as_string() : std::string();
            if (owner.empty())
            {
                send_error(res, 400, "invalid_request_error", "an owner is required", "owner");
                return;
            }
            // Le texte de chaque passage pour l'embedding, identique à passageText() de rag.js :
            // nom (où)\ntexte, pour que les vecteurs concordent avec ceux de la page.
            auto passage_text = [](const std::string& nm, const std::string& where, const std::string& t) {
                return nm + (where.empty() ? std::string() : " (" + where + ")") + "\n" + t;
            };
            // Le texte sans ses caractères invisibles (R25 du guide ANSSI-PA-119), avant le découpage.
            guard_report report;
            const std::vector<rag_piece> pieces = rag_chunk(guard_clean(text, report));
            const std::string index_id = s->db().active_index(prof.id);
            const std::string model = s->resolve_embedding_model(std::string());

            res.set_header("X-Accel-Buffering", "no");
            service* svc = s;
            // Capturées par valeur dans le fournisseur de flux (appelé plusieurs fois) via un état partagé.
            auto st = std::make_shared<json>(json::object());
            (*st)["profile"] = prof.id; (*st)["doc"] = doc; (*st)["owner"] = owner;
            (*st)["name"] = name; (*st)["index"] = index_id; (*st)["model"] = model;
            auto done_flag = std::make_shared<bool>(false);
            auto next_i = std::make_shared<size_t>(0);
            auto pieces_ptr = std::make_shared<std::vector<rag_piece>>(pieces);
            res.set_chunked_content_provider("text/event-stream",
                [svc, &req, st, done_flag, next_i, pieces_ptr, passage_text](size_t, httplib::DataSink& sink) {
                    const size_t total = pieces_ptr->size();
                    const std::string prof_id = (*st)["profile"].as_string();
                    const std::string doc_id = (*st)["doc"].as_string();
                    const std::string owner = (*st)["owner"].as_string();
                    const std::string name = (*st)["name"].as_string();
                    const std::string index_id = (*st)["index"].as_string();
                    const std::string model = (*st)["model"].as_string();
                    auto emit_progress = [&sink](size_t done, size_t total) {
                        json p = json::object();
                        p["done"] = static_cast<long long>(done);
                        p["total"] = static_cast<long long>(total);
                        const std::string line = ": progress " + p.dump() + "\n\n";
                        return sink.write(line.data(), line.size());
                    };
                    auto emit_done = [&sink](size_t passages, size_t vectors, const std::string& error) {
                        json d = json::object();
                        d["passages"] = static_cast<long long>(passages);
                        d["vectors"] = static_cast<long long>(vectors);
                        if (!error.empty()) d["error"] = error;
                        const std::string line = "data: " + d.dump() + "\n\ndata: [DONE]\n\n";
                        sink.write(line.data(), line.size());
                        sink.done();
                    };
                    if (*done_flag) { sink.done(); return false; }

                    // Un client parti arrête l'indexation sans rien ranger (le document reste à réindexer).
                    if (svc->stopping() || req.is_connection_closed())
                    {
                        *done_flag = true;
                        sink.done();
                        return false;
                    }

                    // Les passages (texte seul), construits une fois.
                    std::vector<chunk_record> records;
                    records.reserve(total);
                    for (size_t i = 0; i < total; ++i)
                    {
                        const rag_piece& pc = (*pieces_ptr)[i];
                        chunk_record c;
                        c.id = doc_id + ":" + std::to_string(i);
                        c.owner = owner; c.doc = doc_id; c.ordinal = static_cast<int64_t>(i);
                        c.name = name; c.where = pc.where; c.start = pc.start; c.end = pc.end; c.text = pc.text;
                        records.push_back(std::move(c));
                    }
                    size_t vectors = 0;
                    std::string error;
                    if (!model.empty())
                    {
                        const size_t batch = 16;
                        for (size_t i = 0; i < total; i += batch)
                        {
                            if (svc->stopping() || req.is_connection_closed()) { *done_flag = true; sink.done(); return false; }
                            const size_t end = std::min(i + batch, total);
                            std::vector<std::string> texts;
                            for (size_t k = i; k < end; ++k)
                                texts.push_back(passage_text(records[k].name, records[k].where, records[k].text));
                            std::vector<std::vector<char>> vecs;
                            const bool client_here = !req.is_connection_closed();
                            if (!embed_texts(*svc, model, texts, vecs, error,
                                    [svc, &req]() { return svc->stopping() || req.is_connection_closed(); }))
                                break;   // le modèle s'est arrêté : les passages restants seront cherchés par les mots
                            if (vecs.empty() && client_here) { *done_flag = true; sink.done(); return false; }
                            for (size_t k = 0; k < vecs.size(); ++k)
                            {
                                if (vecs[k].empty()) continue;
                                records[i + k].vector = std::move(vecs[k]);
                                records[i + k].model = model;
                                ++vectors;
                            }
                            if (!emit_progress(std::min(end, total), total)) { *done_flag = true; return false; }
                        }
                    }
                    // Les passages (avec leurs vecteurs calculés) rangés en une transaction.
                    svc->db().replace_chunks(prof_id, doc_id, records, index_id);
                    *done_flag = true;
                    emit_done(records.size(), vectors, error);
                    return true;
                },
                [](bool) {});
        });

        // Les images d'un profil.  Les métadonnées sont en base ; les octets (image pleine et vignette)
        // sont des fichiers sous <data>/profiles/<id>/images/<imageId>{,.thumb}.
        // GET images?owner=…  : les métadonnées d'un propriétaire.  GET images/usage : nombre et octets.
        // GET images/<id>/blob  et  /thumb : les octets, avec leur type.
        // PUT images/<id> {owner, name, type, size, width, height, blob(base64), thumb(base64)}.
        // DELETE images/<id>  ou  images?owner=… : efface la (les) ligne(s) et le(s) fichier(s).
        srv.Get("/gulliver/v1/profile/images", [s](const httplib::Request& req, httplib::Response& res) {
            profile p;
            if (!resolve_profile(*s, req, res, p)) return;
            json list = json::array();
            for (const image_record& r : s->db().images_of(p.id, req.get_param_value("owner")))
                list.push_back(image_json(r));
            json o = json::object();
            o["images"] = list;
            send_json(res, 200, o);
        });
        srv.Get("/gulliver/v1/profile/images/usage", [s](const httplib::Request& req, httplib::Response& res) {
            profile p;
            if (!resolve_profile(*s, req, res, p)) return;
            int64_t count = 0, bytes = 0;
            s->db().image_usage(p.id, count, bytes);
            json o = json::object();
            o["count"] = static_cast<long long>(count);
            o["bytes"] = static_cast<long long>(bytes);
            send_json(res, 200, o);
        });
        const auto serve_image_file = [s](const httplib::Request& req, httplib::Response& res, bool thumb) {
            profile p;
            if (!resolve_profile(*s, req, res, p)) return;
            image_record r;
            if (!s->db().find_image(p.id, req.matches[1], r))
            {
                send_error(res, 404, "invalid_request_error", "no image of this id in the profile", "not_found");
                return;
            }
            const std::string path = join_path(s->profile_images_dir(p.id), r.id + (thumb ? ".thumb" : ""));
            std::string data;
            if (!read_file(path, data, max_document_bytes))
            {
                send_error(res, 404, "invalid_request_error", "the image file is missing", "not_found");
                return;
            }
            res.set_content(data, r.type.empty() ? "application/octet-stream" : r.type.c_str());
        };
        srv.Get(R"(/gulliver/v1/profile/images/([^/]+)/blob)",
            [serve_image_file](const httplib::Request& req, httplib::Response& res) { serve_image_file(req, res, false); });
        srv.Get(R"(/gulliver/v1/profile/images/([^/]+)/thumb)",
            [serve_image_file](const httplib::Request& req, httplib::Response& res) { serve_image_file(req, res, true); });
        srv.Put(R"(/gulliver/v1/profile/images/([^/]+))", [s](const httplib::Request& req, httplib::Response& res) {
            profile p;
            if (!resolve_profile(*s, req, res, p)) return;
            json body;
            if (!parse_body(req, res, body)) return;
            const std::string id = req.matches[1];
            const std::string dir = s->profile_images_dir(p.id);
            if (!make_dirs(dir))
            {
                send_error(res, 500, "server_error", "the image folder cannot be created");
                return;
            }
            const std::string blob = body.contains("blob") ? base64_decode(body["blob"].as_string()) : std::string();
            const std::string thumb = body.contains("thumb") ? base64_decode(body["thumb"].as_string()) : std::string();
            if (!write_file_atomic(join_path(dir, id), blob)
                || !write_file_atomic(join_path(dir, id + ".thumb"), thumb))
            {
                send_error(res, 500, "server_error", "the image cannot be written");
                return;
            }
            image_record r;
            r.id = id;
            r.owner = body.contains("owner") ? body["owner"].as_string() : std::string();
            r.name = body.contains("name") ? body["name"].as_string() : std::string();
            r.type = body.contains("type") ? body["type"].as_string() : std::string();
            r.size = body.contains("size") ? body["size"].as_int(0) : 0;
            r.width = body.contains("width") ? body["width"].as_int(0) : 0;
            r.height = body.contains("height") ? body["height"].as_int(0) : 0;
            r.added = body.contains("added") ? body["added"].as_int(now_unix()) : now_unix();
            r.blob_bytes = static_cast<int64_t>(blob.size());
            r.thumb_bytes = static_cast<int64_t>(thumb.size());
            s->db().put_image(p.id, r);
            send_json(res, 200, ok_result(true));
        });
        srv.Delete(R"(/gulliver/v1/profile/images/([^/]+))", [s](const httplib::Request& req, httplib::Response& res) {
            profile p;
            if (!resolve_profile(*s, req, res, p)) return;
            const std::string id = req.matches[1];
            const std::string dir = s->profile_images_dir(p.id);
            remove_file(join_path(dir, id));
            remove_file(join_path(dir, id + ".thumb"));
            s->db().delete_image(p.id, id);
            send_json(res, 200, ok_result(true));
        });
        srv.Delete("/gulliver/v1/profile/images", [s](const httplib::Request& req, httplib::Response& res) {
            profile p;
            if (!resolve_profile(*s, req, res, p)) return;
            const std::string owner = req.get_param_value("owner");
            if (owner.empty())
            {
                send_error(res, 400, "invalid_request_error", "owner is required", "owner");
                return;
            }
            const std::string dir = s->profile_images_dir(p.id);
            for (const std::string& id : s->db().delete_images_of_owner(p.id, owner))
            {
                remove_file(join_path(dir, id));
                remove_file(join_path(dir, id + ".thumb"));
            }
            send_json(res, 200, ok_result(true));
        });

        // Le mot de passe du proxy est donné sous la forme proxy_password_mask (host_settings::to_json()).
        srv.Get("/gulliver/v1/settings", [s](const httplib::Request& req, httplib::Response& res) {
            send_json(res, 200, public_settings(*s));
        });
        srv.Put("/gulliver/v1/settings", [s](const httplib::Request& req, httplib::Response& res) {
            if (!require_manager(*s, req, res)) return;
            json body;
            if (!parse_body(req, res, body)) return;
            std::string error;
            if (!validate_settings(body, error))
            {
                send_error(res, 400, "invalid_request_error", error);
                return;
            }
            // Lu par une référence const, qui n'ajoute aucun membre au corps.
            const json& changes = body;
            // Un nouveau port est ouvert une fois avant d'être enregistré, pour qu'un port pris par un autre
            // programme ou réservé par le système ne laisse jamais le service sans adresse.
            const long long port = changes["port"].as_int(s->port());
            if (port != s->port() && !port_available(static_cast<int>(port)))
            {
                send_error(res, 409, "invalid_request_error", "the port " + std::to_string(port)
                    + " is in use or cannot be opened", "port_unavailable");
                return;
            }
            // Les réglages (relais compris) se changent depuis n'importe quel appareil du Wi-Fi, le
            // téléphone compris (choix de l'humain, 2026-11-17 : « tout est changeable par tél »).
            const host_settings now = s->settings().get();
            const long long lan_port = changes["lan_port"].as_int(now.lan_port);
            if (lan_port == port)
            {
                send_error(res, 400, "invalid_request_error", "the network port must differ from the port of the "
                    "service", "lan_port_same");
                return;
            }
            if (lan_port != now.lan_port && !port_available(static_cast<int>(lan_port), true))
            {
                send_error(res, 409, "invalid_request_error", "the port " + std::to_string(lan_port)
                    + " is in use or cannot be opened", "port_unavailable");
                return;
            }
            host_settings before;
            bool masked_elsewhere = false, relay_masked_elsewhere = false;
            const host_settings after = s->settings().update([&](host_settings& current) {
                before = current;
                // Le masque du mot de passe tient lieu du mot de passe enregistré, seulement avec l'adresse et
                // l'utilisateur pour lesquels il a été donné : il n'envoie jamais le mot de passe à un autre serveur.
                const std::string proxy = changes["proxy"].as_string();
                if (proxy_password_masked(proxy) && proxy != masked_proxy(current.proxy))
                {
                    masked_elsewhere = true;
                    return;
                }
                relay_settings relay = current.relay;
                if (changes.contains("relay") && !merge_relay(current.relay, changes["relay"], relay))
                {
                    relay_masked_elsewhere = true;
                    return;
                }
                json merged = current.to_json();
                for (const auto& kv : body.items())
                    if (kv.first != "relay") merged[kv.first] = kv.second;
                current.from_json(merged);
                if (current.proxy == masked_proxy(before.proxy)) current.proxy = before.proxy;
                current.relay = relay;
                // Le masque du mot de passe du facteur tient lieu de celui qui est enregistré.
                if (current.mail_secret == relay_secret_mask) current.mail_secret = before.mail_secret;
                current.mail_from = normalized_mail_address(current.mail_from);
            });
            if (masked_elsewhere)
            {
                send_error(res, 400, "invalid_request_error", "the masked password of the proxy applies to its "
                    "stored address and user only: type the password again", "proxy_password");
                return;
            }
            if (relay_masked_elsewhere)
            {
                send_error(res, 400, "invalid_request_error", "the masked key of the relay applies to its stored "
                    "provider, address and user only: type the key or the password again", "relay_secret");
                return;
            }
            s->apply_network_settings(after);
            // Les valeurs gardées pour la pseudonymisation s'en vont dès que le relais ou sa pseudonymisation s'arrête.
            if (!(after.relay.enabled && after.relay.pseudonymize)) s->relay().forget_pseudonyms();
            // Ce que le moteur ou le serveur en marche ne peut pas prendre sans redémarrage.
            const bool restart = after.port != before.port || after.engine != before.engine
                || after.accelerator != before.accelerator || after.device_mb != before.device_mb
                || after.threads != before.threads
                || after.context != before.context || after.max_sequences != before.max_sequences
                || after.kv_mb != before.kv_mb || after.kv_type != before.kv_type
                || after.lan != before.lan || after.lan_port != before.lan_port
                || after.warm_history != before.warm_history || after.spin_us != before.spin_us
                || after.gpu_prompt_tokens != before.gpu_prompt_tokens
                || after.gpu_prompt_context != before.gpu_prompt_context || after.draft_tokens != before.draft_tokens
                || after.apprentice != before.apprentice
                || after.models_dir != before.models_dir;
            json o = ok_result(true);
            o["restart"] = restart;
            send_json(res, 200, o);
            // Un plafond plus bas s'applique tout de suite.
            if (after.reserve_gb < before.reserve_gb) s->models().trim_reserve();
            if (restart) s->request_restart();
        });
        srv.Post("/gulliver/v1/restart", [s](const httplib::Request& req, httplib::Response& res) {
            if (!require_manager(*s, req, res)) return;
            send_json(res, 202, ok_result(true));
            s->request_restart();
        });
        srv.Post("/gulliver/v1/engines/benchmark", [s](const httplib::Request& req, httplib::Response& res) {
            if (!require_manager(*s, req, res)) return;
            // Une mesure déjà en cours refuse la seconde avec 409.
            const json r = s->benchmark_engines();
            send_json(res, r["code"].as_string() == "benchmark_running" ? 409 : 200, r);
        });
        // Le journal au fil de l'eau : {lines, lost}, d'abord les lignes en mémoire, puis chaque nouvelle ligne.
        srv.Get("/gulliver/v1/logs/stream", [s](const httplib::Request& req, httplib::Response& res) {
            if (!require_manager(*s, req, res)) return;
            static std::atomic<int> pages{0};
            if (++pages > state_feed::most)
            {
                --pages;
                send_error(res, 503, "server_error", "too many pages follow the log", "too_many_pages");
                res.set_header("Retry-After", "30");
                return;
            }
            res.set_header("X-Accel-Buffering", "no");
            auto seen = std::make_shared<uint64_t>(0);
            auto quiet = std::make_shared<int>(0);
            res.set_chunked_content_provider("text/event-stream",
                [s, seen, quiet](size_t, httplib::DataSink& sink) {
                    std::deque<std::string> lines;
                    uint64_t lost = 0;
                    const bool first = *seen == 0;
                    // Une attente courte, pour que l'arrêt du service n'attende pas une ligne.
                    log_file::instance().since(*seen, std::chrono::milliseconds(500), lines, lost);
                    if (s->stopping() || !sink.is_writable()) return false;
                    std::string text = ": keep-alive\n\n";
                    if (!lines.empty())
                    {
                        json o = json::object(), list = json::array();
                        for (const auto& l : lines) list.push_back(l);
                        o["lines"] = list;
                        o["lost"] = static_cast<unsigned long long>(first ? 0 : lost);
                        text = "data: " + o.dump() + "\n\n";
                    }
                    else if (++*quiet % 20 != 0) return true;
                    return sink.write(text.data(), text.size());
                },
                [](bool) { --pages; });
        });
        srv.Get("/gulliver/v1/logs", [s](const httplib::Request& req, httplib::Response& res) {
            if (!require_manager(*s, req, res)) return;
            json lines = json::array();
            for (const auto& l : log_file::instance().recent()) lines.push_back(l);
            json o = json::object();
            o["lines"] = lines;
            send_json(res, 200, o);
        });

        // L'application web, la visionneuse de documentation et leurs ressources.
        const std::string web = join_path(svc.program_dir(), "web");
        if (!srv.set_mount_point("/", web)) log_warning("http: no web folder at " + web);
        srv.set_file_extension_and_mimetype_mapping("mjs", "text/javascript");
        srv.set_file_extension_and_mimetype_mapping("woff2", "font/woff2");
        srv.set_file_extension_and_mimetype_mapping("webmanifest", "application/manifest+json");
        srv.set_file_request_handler([](const httplib::Request&, httplib::Response& res) {
            /*
                Chaque fichier de l'application est vérifié à chaque chargement, ses pages comme ses
                scripts et ses styles, pour qu'une mise à jour apparaisse aussitôt : sans cet en-tête,
                un navigateur peut garder les scripts de la version précédente pendant des heures.
                La vérification coûte une requête à laquelle répond 304 Not Modified tant que le
                fichier n'a pas changé.
            */
            res.set_header("Cache-Control", "no-cache");
        });
        srv.Get("/docs", [](const httplib::Request&, httplib::Response& res) { res.set_redirect("/docs/"); });
    }

}
