// Copyright (C) 2026 Cydral Technology (cydraltechnology@gmail.com)
// License: Boost Software License   See LICENSE.txt for the full license.

/*
    Les routes du serveur HTTPS local :

        /                       l'application web (fichiers du dossier web)
        /docs/                  la documentation interactive de l'interface (Swagger UI)
        /openapi.json           sa description OpenAPI
        /v1/...                 l'interface, décrite par openapi.json

    Les fichiers vont tels quels dans le corps des requêtes (application/octet-stream), et
    reviennent de même, leur nom et leur rapport dans des en-têtes, ou en JSON avec
    format=json.  Les opérations qui modifient l'installation ou révèlent ses enregistrements
    (réglages, redémarrage, mises à jour, enregistrements, clé, journaux) exigeaient le jeton
    d'administration du dossier de données ; le fork pour macOS les ouvre sur le Mac, sans jeton.
    Chaque requête doit nommer le serveur local dans
    son en-tête Host, et une requête qui vient d'une page doit venir aussi du serveur local,
    pour qu'aucun site web ne puisse piloter le service par le navigateur.
*/

// cpp-httplib : celui de Gulliver, qui compile ce fichier.
#include <httplib.h>

#include <algorithm>
#include <cctype>
#include <cstdlib>

#include "../common/commun.h"
#include "../common/commun.h"
#include "../common/version.h"
#include "../../host/crypto.h"
#include "drive.h"
#include "proxy.h"
#include "service.h"

namespace gulliver::pseudalis
{
    namespace
    {
        void send_json(httplib::Response& res, int status, const json& j)
        {
            res.status = status;
            res.set_content(j.dump(), "application/json; charset=utf-8");
        }

        void send_error(httplib::Response& res, int status, const user_error& e)
        {
            json j = json::object();
            e.add_to(j);
            send_json(res, status, j);
        }

        void send_error(httplib::Response& res, int status, const std::string& message, const std::string& code)
        {
            send_error(res, status, user_error().set(message, code));
        }

        std::string lower(std::string s)
        {
            for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            return s;
        }

        // Encodage en pourcentage de l'UTF-8 pour un en-tête : le nom d'un fichier, un rapport.
        std::string percent_encode(const std::string& s)
        {
            static const char hex[] = "0123456789ABCDEF";
            std::string out;
            for (unsigned char c : s)
            {
                if (std::isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~')
                    out.push_back(static_cast<char>(c));
                else
                {
                    out.push_back('%');
                    out.push_back(hex[c >> 4]);
                    out.push_back(hex[c & 15]);
                }
            }
            return out;
        }

        // Un nom de fichier envoyé par un client : son dernier composant, sans caractères de contrôle.
        std::string clean_name(const std::string& name, const char* fallback)
        {
            std::string n = name;
            const size_t slash = n.find_last_of("/\\");
            if (slash != std::string::npos) n = n.substr(slash + 1);
            std::string out;
            for (char c : n)
                if (static_cast<unsigned char>(c) >= 32 && c != ':' && c != '*' && c != '?' && c != '"' && c != '<' &&
                    c != '>' && c != '|')
                    out.push_back(c);
            if (out.empty() || out == "." || out == "..") out = fallback;
            return out.size() > 255 ? out.substr(0, 255) : out;
        }

        // Les comptes d'un rapport, assez petits pour un en-tête.
        json report_summary(const json& report)
        {
            json s = json::object();
            s["values"] = report["values"];
            s["total"] = report["total"];
            s["dropped"] = static_cast<unsigned long long>(report["dropped"].size());
            s["tags_restored"] = report["tags_restored"];
            // Une protection : si ses valeurs gardent leurs tags, et si quelque chose peut les rendre.
            if (report["tags"].is_bool()) s["tags"] = report["tags"];
            if (report["restorable"].is_bool()) s["restorable"] = report["restorable"];
            // Une restauration : les substituts d'un fichier protégé sans tags rendus.
            if (report["substitutes_restored"].as_int(0) > 0)
                s["substitutes_restored"] = report["substitutes_restored"];
            // Une restauration à partir des tags : les images qu'elle a retirées, le jour et la raison d'un oubli.
            if (report["pictures_removed"].as_int(0) > 0) s["pictures_removed"] = report["pictures_removed"];
            if (report["original_forgotten"].is_object()) s["original_forgotten"] = report["original_forgotten"];
            return s;
        }

        void send_file(const httplib::Request& req, httplib::Response& res, const std::string& bytes,
                       const std::string& name, const json& meta)
        {
            if (req.get_param_value("format") == "json")
            {
                json j = meta;
                j["name"] = name;
                j["data"] = base64_encode(bytes);
                send_json(res, 200, j);
                return;
            }
            res.status = 200;
            res.set_header("Content-Disposition", "attachment; filename*=UTF-8''" + percent_encode(name));
            res.set_header("X-Pseudalis-Name", percent_encode(name));
            for (const auto& kv : meta.items())
            {
                if (kv.first == "report")
                    res.set_header("X-Pseudalis-Report", percent_encode(report_summary(kv.second).dump()));
                else if (kv.second.is_string())
                    res.set_header("X-Pseudalis-" + kv.first, percent_encode(kv.second.str()));
                else res.set_header("X-Pseudalis-" + kv.first, kv.second.dump());
            }
            res.set_header("Access-Control-Expose-Headers",
                "Content-Disposition, X-Pseudalis-Name, X-Pseudalis-Report");
            res.set_content(bytes, "application/octet-stream");
        }

        // days : les jours pendant lesquels un original reste gardé une fois que son fichier a quitté le lecteur.
        json record_json(const file_record& r, int days)
        {
            json j = json::object();
            j["id"] = r.id;
            j["created"] = iso_time(r.created);
            j["source"] = r.source;
            j["original_name"] = r.original_name;
            j["output_name"] = r.output_name;
            j["original_size"] = r.original_size;
            j["output_size"] = r.output_size;
            j["kind"] = r.kind;
            j["output_sha256"] = r.output_sha256;
            j["object_id"] = r.object_id;
            j["path"] = r.path;
            // Si son fichier protégé contient des tags : sans eux, ses valeurs ne reviennent que de cet enregistrement.
            j["tags"] = r.tags;
            // Quand son fichier a quitté le lecteur, et le jour où part son original : aucun quand les originaux
            // restent (0).
            j["removed"] = r.removed ? iso_time(r.removed) : std::string();
            j["forgotten"] = r.removed && days > 0 ? iso_time(r.removed + static_cast<int64_t>(days) * 86400)
                                                   : std::string();
            return j;
        }

        /*
            Le fichier que porte une requête : son corps tel qu'il arrive, ou le premier fichier
            d'un formulaire multipart avec son nom.  Les routes des fichiers le lisent par leur
            lecteur de contenu, pour qu'httplib ne l'analyse jamais comme un formulaire
            (application/x-www-form-urlencoded, le type que curl donne par défaut à un corps), ce
            qui le limiterait à 8 Ko et mêlerait ses octets aux paramètres de l'adresse.
        */
        bool read_file_body(const httplib::Request& req, const httplib::ContentReader& reader, std::string& body,
                            std::string& filename)
        {
            body.clear();
            filename.clear();
            if (!req.is_multipart_form_data())
                return reader([&](const char* data, size_t size) {
                    body.append(data, size);
                    return true;
                });
            bool is_file = false;
            return reader(
                [&](const httplib::FormData& f) {
                    is_file = !f.filename.empty() && filename.empty();
                    if (is_file) filename = f.filename;
                    return true;
                },
                [&](const char* data, size_t size) {
                    if (is_file) body.append(data, size);
                    return true;
                });
        }

        // false, avec 503, quand aucune place de travail ne s'est libérée à temps.
        bool busy_refused(const work_slot& slot, httplib::Response& res)
        {
            if (slot.held()) return true;
            res.set_header("Retry-After", "15");
            send_error(res, 503, "the service is busy with other files: try again in a moment", "busy");
            return false;
        }

        bool parse_body(const httplib::Request& req, httplib::Response& res, json& body)
        {
            if (!json::parse(req.body, body) || !body.is_object())
            {
                send_error(res, 400, "the body must be a JSON object", "bad_request");
                return false;
            }
            const std::string binary = body.first_binary_string();
            if (!binary.empty())
            {
                send_error(res, 400, "the body holds binary data where text is expected: " + binary, "binary_content");
                return false;
            }
            return true;
        }
    }

    bool body_refused(const httplib::Request& req, httplib::Response& res, service& svc, const std::string& prefix)
    {
        /*
            Un corps plus gros que ce que prend sa route est refusé avant d'être lu : les
            fichiers jusqu'à la taille des réglages, un corps JSON jusqu'à 16 Mo.
        */
        const unsigned long long length = std::strtoull(req.get_header_value("Content-Length").c_str(), nullptr, 10);
        const bool file_route = req.path == prefix + "/v1/anonymize" || req.path == prefix + "/v1/restore";
        const unsigned long long limit = file_route
            ? (static_cast<unsigned long long>(svc.settings().get().max_file_mb) + 1) << 20 : 16ull << 20;
        if (length <= limit) return false;
        user_error e;
        e.set("the request is larger than the service takes", "file_too_large").arg("mb", std::to_string(limit >> 20));
        res.set_header("Connection", "close");
        send_error(res, 413, e);
        return true;
    }

    void install_routes(httplib::Server& srv, service& svc, const std::string& prefix, bool web)
    {
        service* s = &svc;

        /*
            L'administration (fork pour macOS) : depuis Pseudalis 4.0.0, toutes les routes sont servies par
            Gulliver, qui les garde avant qu'elles tournent (host/pseudalis.h de Gulliver : libres depuis le Mac,
            à la session de l'administrateur depuis la maison, refusées par Internet).  Aucune garde de plus ici.
        */
        auto admin = [](const httplib::Request&, httplib::Response&) { return true; };

        srv.Get(prefix + "/v1/health", [](const httplib::Request&, httplib::Response& res) {
            json j = json::object();
            j["status"] = "ok";
            j["version"] = PSEUDALIS_VERSION;
            send_json(res, 200, j);
        });
        srv.Get(prefix + "/v1/info", [s](const httplib::Request&, httplib::Response& res) {
            json j = s->status();
            j.erase("updates");
            send_json(res, 200, j);
        });

        // Fichiers.
        srv.Post(prefix + "/v1/anonymize", [s](const httplib::Request& req, httplib::Response& res,
                                      const httplib::ContentReader& reader) {
            work_slot slot(s->work());
            if (!busy_refused(slot, res)) return;
            std::string body, filename;
            if (!read_file_body(req, reader, body, filename))
            {
                send_error(res, 400, "the file of the request cannot be read", "bad_request");
                return;
            }
            const std::string given = req.get_param_value("name");
            const std::string name = clean_name(given.empty() ? filename : given, "document");
            const std::string source = req.get_param_value("source");
            const bool record = req.get_param_value("record") != "false";
            // Tags, sauf si la requête ou, sans son mot, les réglages disent autre chose.
            const std::string asked = req.get_param_value("tags");
            const bool tags = asked == "true" || (asked != "false" && s->settings().get().tags);
            protect_result r;
            user_error e;
            if (!s->protect(body, name, source == "web" || source == "shell" ? source : "api", record, tags, r, e))
            {
                send_error(res, e.code == "file_too_large" ? 413 : 422, e);
                return;
            }
            json meta = json::object();
            meta["kind"] = r.kind;
            meta["record"] = r.record;
            meta["report"] = r.report;
            send_file(req, res, r.bytes, r.name, meta);
        });
        srv.Post(prefix + "/v1/restore", [s](const httplib::Request& req, httplib::Response& res,
                                    const httplib::ContentReader& reader) {
            work_slot slot(s->work());
            if (!busy_refused(slot, res)) return;
            std::string body, filename;
            if (!read_file_body(req, reader, body, filename))
            {
                send_error(res, 400, "the file of the request cannot be read", "bad_request");
                return;
            }
            const std::string given = req.get_param_value("name");
            const std::string name = clean_name(given.empty() ? filename : given, "document");
            restore_result r;
            user_error e;
            if (!s->restore(body, name, lower(req.get_param_value("object_id")), r, e))
            {
                /* L'image d'un fichier texte, oubliée, a disparu pour de bon, comme les valeurs d'un fichier
                   protégé sans tags dont l'original a été oublié : 410, pas 404. */
                send_error(res, e.code == "not_protected" || e.code == "picture_missing" ? 404 :
                                e.code == "picture_forgotten" || e.code == "tagless_forgotten" ? 410 : 422, e);
                return;
            }
            json meta = json::object();
            meta["restored"] = r.how;
            meta["record"] = r.record;
            meta["report"] = r.report;
            send_file(req, res, r.bytes, r.name, meta);
        });
        srv.Get(prefix + "/v1/lookup", [s](const httplib::Request& req, httplib::Response& res) {
            file_record r;
            json j = json::object();
            const bool known = s->db().find_by_output(lower(req.get_param_value("sha256")), r) ||
                               s->db().find_by_object(lower(req.get_param_value("object_id")), r);
            j["known"] = known;
            if (known)
            {
                j["record"] = r.id;
                j["output_name"] = r.output_name;
                j["exact"] = r.output_sha256 == lower(req.get_param_value("sha256"));
            }
            else
            {
                // Un fichier protégé dont l'original a été oublié : sa restauration remet ses tags.
                int64_t when = 0;
                std::string reason;
                if (s->db().find_forgotten(lower(req.get_param_value("sha256")),
                                           lower(req.get_param_value("object_id")), when, reason))
                {
                    json f = json::object();
                    f["time"] = iso_time(when);
                    f["reason"] = reason;
                    j["forgotten"] = f;
                }
            }
            send_json(res, 200, j);
        });
        srv.Post(prefix + R"(/v1/records/(\d+)/location)", [s, admin](const httplib::Request& req, httplib::Response& res) {
            if (!admin(req, res)) return;
            json body;
            if (!parse_body(req, res, body)) return;
            const long long id = std::atoll(req.matches[1].str().c_str());
            file_record r;
            if (!s->db().get_file(id, r))
            {
                send_error(res, 404, "no such record", "not_found");
                return;
            }
            std::string object_id = lower(body["object_id"].str());
            if (object_id.size() != 32 || object_id.find_first_not_of("0123456789abcdef") != std::string::npos)
                object_id.clear();
            s->db().set_file_location(id, object_id, body["path"].str());
            send_json(res, 200, json::object());
        });

        // Textes.
        auto text_route = [s](const char* operation) {
            return [s, operation](const httplib::Request& req, httplib::Response& res) {
                work_slot slot(s->work());
                if (!busy_refused(slot, res)) return;
                json body, out;
                if (!parse_body(req, res, body)) return;
                // Tags, sauf si le corps ou, sans "tags", les réglages disent autre chose.
                const bool tags = body["tags"].as_bool(s->settings().get().tags);
                if (body.contains("substitutions") && !body["substitutions"].is_array())
                {
                    send_error(res, 400, "substitutions must be a list of {substitute, tag}", "bad_request");
                    return;
                }
                user_error e;
                // Un texte du relais de Gulliver : pseudonymes de la clé de séance, rendus avec leurs valeurs.
                const bool session = body["session"].as_bool(false);
                if (!s->text(operation, body["text"].str(), out, e, tags, body["substitutions"], session))
                {
                    send_error(res, 422, e);
                    return;
                }
                send_json(res, 200, out);
            };
        };
        srv.Post(prefix + "/v1/text/anonymize", text_route("anonymize_text"));
        srv.Post(prefix + "/v1/text/restore", text_route("restore_text"));
        srv.Post(prefix + "/v1/text/detect", text_route("detect"));

        /*
            Noms : le nom d'un dossier, ou n'importe quel nom, ses valeurs écrites comme des
            substituts que la base de données garde pour leur restauration, sans tags, qu'un nom
            ne peut pas contenir.
        */
        auto name_route = [s](bool protect) {
            return [s, protect](const httplib::Request& req, httplib::Response& res) {
                work_slot slot(s->work());
                if (!busy_refused(slot, res)) return;
                json body;
                if (!parse_body(req, res, body)) return;
                const std::string name = body["name"].str();
                bool plain = !name.empty() && name.size() <= 1024 && name != "." && name != "..";
                for (const char c : name)
                    plain = plain && static_cast<unsigned char>(c) >= 32 && c != '/' && c != '\\';
                if (!plain)
                {
                    send_error(res, 400, "the name must be a name alone, of 1024 bytes at most", "bad_request");
                    return;
                }
                json j = json::object();
                if (!protect)
                {
                    j["name"] = s->restore_name(name);
                    send_json(res, 200, j);
                    return;
                }
                std::string out;
                user_error e;
                if (!s->protect_name(name, out, e))
                {
                    send_error(res, 422, e);
                    return;
                }
                j["name"] = out.empty() ? name : out;
                send_json(res, 200, j);
            };
        };
        srv.Post(prefix + "/v1/names/anonymize", name_route(true));
        srv.Post(prefix + "/v1/names/restore", name_route(false));

        // Le lecteur, ses événements, Gulliver.
        srv.Get(prefix + "/v1/drive", [s](const httplib::Request&, httplib::Response& res) {
            send_json(res, 200, s->drive_status());
        });
        srv.Get(prefix + "/v1/events", [s, admin](const httplib::Request& req, httplib::Response& res) {
            if (!admin(req, res)) return;
            json j = json::object();
            j["events"] = s->db().events(std::atoll(req.get_param_value("since").c_str()));
            send_json(res, 200, j);
        });
        // Le débit du moteur, lu en direct par l'application (fork pour macOS).
        srv.Get(prefix + "/v1/speed", [s](const httplib::Request&, httplib::Response& res) {
            send_json(res, 200, s->speed());
        });
        srv.Get(prefix + "/v1/gulliver", [s](const httplib::Request&, httplib::Response& res) {
            send_json(res, 200, s->gulliver().status());
        });

        // Administration.
        srv.Get(prefix + "/v1/records", [s, admin](const httplib::Request& req, httplib::Response& res) {
            if (!admin(req, res)) return;
            const long long limit = std::max(1LL, std::min(1000LL, std::atoll(req.get_param_value("limit").c_str())));
            const long long offset = std::max(0LL, std::atoll(req.get_param_value("offset").c_str()));
            json list = json::array();
            const int days = s->settings().get().removed_days;
            for (const file_record& r : s->db().list_files(req.has_param("limit") ? limit : 100, offset,
                                                          req.get_param_value("source")))
                list.push_back(record_json(r, days));
            json j = json::object();
            j["records"] = list;
            j["total"] = s->db().count_files(req.get_param_value("source"));
            send_json(res, 200, j);
        });
        srv.Get(prefix + R"(/v1/records/(\d+)/original)", [s, admin](const httplib::Request& req, httplib::Response& res) {
            if (!admin(req, res)) return;
            file_record r;
            restore_result out;
            user_error e;
            // L'original tel qu'une restauration le donne : un fichier protégé modifié, ses tags restaurés.
            if (!s->db().get_file(std::atoll(req.matches[1].str().c_str()), r) || !s->recorded_original(r, out, e))
            {
                send_error(res, 404, "no such record", "not_found");
                return;
            }
            json meta = json::object();
            meta["record"] = r.id;
            send_file(req, res, out.bytes, out.name, meta);
        });
        srv.Delete(prefix + R"(/v1/records/(\d+))", [s, admin](const httplib::Request& req, httplib::Response& res) {
            if (!admin(req, res)) return;
            if (!s->forget(std::atoll(req.matches[1].str().c_str()), "forgotten"))
            {
                send_error(res, 404, "no such record", "not_found");
                return;
            }
            send_json(res, 200, json::object());
        });
        srv.Get(prefix + "/v1/settings", [s, admin](const httplib::Request& req, httplib::Response& res) {
            if (!admin(req, res)) return;
            send_json(res, 200, s->settings().get().to_json());
        });
        srv.Put(prefix + "/v1/settings", [s, admin](const httplib::Request& req, httplib::Response& res) {
            if (!admin(req, res)) return;
            json parsed;
            if (!parse_body(req, res, parsed)) return;
            // Lu sans ajouter de membre : un réglage que la requête omet garde sa valeur.
            const json& body = parsed;
            const std::string letter = body["drive_letter"].str();
            if (body.contains("drive_letter") && !letter.empty() && !valid_drive_letter(letter))
            {
                send_error(res, 400, "the letter of the drive must be A, B or D to Z", "settings_drive");
                return;
            }
            // Le proxy, seulement sous les formes que lit le service.
            if (body.contains("proxy") && (!body["proxy"].is_string() || !valid_proxy_setting(body["proxy"].str())))
            {
                send_error(res, 400, "the proxy is not in a form the service reads", "settings_publication");
                return;
            }
            // Les autres réglages, chacun dans sa plage : une valeur hors de celle-ci est refusée, pas remplacée.
            struct range
            {
                const char* name;
                long long low, high;
            };
            const range ranges[] = { { "port", 1024, 65535 }, { "lan_port", 1024, 65535 }, { "max_file_mb", 1, 2048 },
                                     { "sensitivity", 1, 3 },
                                     { "removed_days", 0, host_settings::max_removed_days },
                                     { "history_mb", 1, host_settings::max_history_mb } };
            for (const range& r : ranges)
            {
                if (!body.contains(r.name)) continue;
                const json& v = body[r.name];
                const long long n = v.as_int(r.low - 1);
                if (!v.is_number() || static_cast<double>(n) != v.as_double() || n < r.low || n > r.high)
                {
                    user_error e;
                    e.set(std::string("the setting ") + r.name + " must be a whole number from " +
                          std::to_string(r.low) + " to " + std::to_string(r.high), "settings_value")
                        .arg("field", r.name).arg("min", std::to_string(r.low)).arg("max", std::to_string(r.high));
                    send_error(res, 400, e);
                    return;
                }
            }
            const char* const choices[][2] = { { "language", " auto en fr " }, { "date_order", " dmy mdy " },
                                               { "gulliver", " auto off " } };
            for (const auto& c : choices)
            {
                if (!body.contains(c[0])) continue;
                const std::string v = body[c[0]].str();
                if (!body[c[0]].is_string() || v.empty() || std::string(c[1]).find(" " + v + " ") == std::string::npos)
                {
                    user_error e;
                    e.set(std::string("the setting ") + c[0] + " has a value the service does not take",
                          "settings_value").arg("field", c[0]);
                    send_error(res, 400, e);
                    return;
                }
            }
            for (const char* flag : { "tags", "trust_authority", "lan" })
                if (body.contains(flag) && !body[flag].is_bool())
                {
                    user_error e;
                    e.set(std::string("the setting ") + flag + " must be true or false", "settings_value")
                        .arg("field", flag);
                    send_error(res, 400, e);
                    return;
                }
            // Le port réseau diffère du port du Mac.
            {
                const host_settings current = s->settings().get();
                const long long main_port = body.contains("port") ? body["port"].as_int(0) : current.port;
                const long long lan_port = body.contains("lan_port") ? body["lan_port"].as_int(0) : current.lan_port;
                if (main_port == lan_port)
                {
                    user_error e;
                    e.set("the setting lan_port must differ from port", "settings_value").arg("field", "lan_port");
                    send_error(res, 400, e);
                    return;
                }
            }
            // L'espace des originaux contient le plus gros fichier.
            {
                const host_settings current = s->settings().get();
                const long long space = body.contains("history_mb") ? body["history_mb"].as_int(0) : current.history_mb;
                const long long largest =
                    body.contains("max_file_mb") ? body["max_file_mb"].as_int(0) : current.max_file_mb;
                if (space < largest)
                {
                    user_error e;
                    e.set("the setting history_mb must be a whole number from " + std::to_string(largest) + " to " +
                          std::to_string(host_settings::max_history_mb) + ", the largest file at least",
                          "settings_value")
                        .arg("field", "history_mb").arg("min", std::to_string(largest))
                        .arg("max", std::to_string(host_settings::max_history_mb));
                    send_error(res, 400, e);
                    return;
                }
            }
            host_settings before, after;
            if (!s->settings().update([&](host_settings& st) {
                    before = st;
                    json merged = st.to_json();
                    for (const auto& kv : body.items()) merged[kv.first] = kv.second;
                    st = host_settings::from_json(merged);
                }, after))
            {
                send_error(res, 500, "the settings cannot be written", "settings");
                return;
            }
            const bool restart = after.port != before.port || after.drive_letter != before.drive_letter ||
                                 after.date_order != before.date_order || after.proxy != before.proxy ||
                                 after.lan != before.lan || after.lan_port != before.lan_port;
            s->gulliver().set_enabled(after.gulliver != "off");
            if (after.sensitivity != before.sensitivity) s->apply_sensitivity();
            // Moins de jours ou moins d'espace : les originaux au-delà partent maintenant, en arrière-plan.
            if (after.removed_days != before.removed_days || after.history_mb != before.history_mb)
                s->request_cleanup();
            json j = after.to_json();
            j["restart"] = restart;
            send_json(res, 200, j);
            if (restart)
            {
                // L'écoute se ferme maintenant ; la réponse part avant que le service s'arrête.
                log_info("settings: changed, the service restarts");
                s->request_restart();
            }
        });
        // Les termes imposés, que le moteur lit avant toute autre chose d'un texte.
        srv.Get(prefix + "/v1/terms", [s, admin](const httplib::Request& req, httplib::Response& res) {
            if (!admin(req, res)) return;
            json j = json::object();
            j["terms"] = s->terms();
            j["max"] = static_cast<unsigned long long>(max_imposed_terms);
            j["max_length"] = static_cast<unsigned long long>(max_imposed_term_length);
            json types = json::array();
            for (const std::string& t : imposed_term_types()) types.push_back(t);
            j["types"] = types;
            send_json(res, 200, j);
        });
        srv.Put(prefix + "/v1/terms", [s, admin](const httplib::Request& req, httplib::Response& res) {
            if (!admin(req, res)) return;
            json parsed;
            if (!parse_body(req, res, parsed)) return;
            const json& body = parsed;
            user_error e;
            if (!s->set_terms(body["terms"], e))
            {
                send_error(res, e.code == "engine" || e.code == "database" ? 500 : 400, e);
                return;
            }
            json j = json::object();
            j["terms"] = s->terms();
            send_json(res, 200, j);
        });
        // Les colonnes imposées, dont les valeurs prennent leurs substituts dans les fichiers CSV à en-tête.
        srv.Get(prefix + "/v1/columns", [s, admin](const httplib::Request& req, httplib::Response& res) {
            if (!admin(req, res)) return;
            json j = json::object();
            j["columns"] = s->columns();
            j["max"] = static_cast<unsigned long long>(max_imposed_columns);
            j["max_length"] = static_cast<unsigned long long>(max_imposed_column_length);
            json types = json::array();
            for (const std::string& t : imposed_column_types()) types.push_back(t);
            j["types"] = types;
            send_json(res, 200, j);
        });
        srv.Put(prefix + "/v1/columns", [s, admin](const httplib::Request& req, httplib::Response& res) {
            if (!admin(req, res)) return;
            json parsed;
            if (!parse_body(req, res, parsed)) return;
            const json& body = parsed;
            user_error e;
            if (!s->set_columns(body["columns"], e))
            {
                send_error(res, e.code == "engine" || e.code == "database" ? 500 : 400, e);
                return;
            }
            json j = json::object();
            j["columns"] = s->columns();
            send_json(res, 200, j);
        });
        srv.Post(prefix + "/v1/restart", [s, admin](const httplib::Request& req, httplib::Response& res) {
            if (!admin(req, res)) return;
            send_json(res, 200, json::object());
            s->request_restart();
        });
        // Plus d'export ni d'import de la clé (fork pour macOS, 3.0.0) : les pseudonymes ne reviennent pas.
        srv.Get(prefix + "/v1/logs", [admin](const httplib::Request& req, httplib::Response& res) {
            if (!admin(req, res)) return;
            json lines = json::array();
            for (const std::string& l : journal().recent()) lines.push_back(l);
            json j = json::object();
            j["lines"] = lines;
            send_json(res, 200, j);
        });

        // L'application web et la documentation.
        if (!web) return;
        const std::string folder = join_path(svc.program_dir(), "web");
        if (!srv.set_mount_point(prefix.empty() ? "/" : prefix, folder)) log_warning("http: no web folder at " + folder);
        srv.set_file_request_handler([](const httplib::Request&, httplib::Response& res) {
            res.set_header("Cache-Control", "no-cache");
        });
        const std::string docs = prefix + "/docs/";
        srv.Get(prefix + "/docs", [docs](const httplib::Request&, httplib::Response& res) { res.set_redirect(docs); });
    }
}
