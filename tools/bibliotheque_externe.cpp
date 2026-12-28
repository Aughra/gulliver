// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.
/*
    Copie dans Gulliver les textes d'autres projets du Mac, pour sa bibliothèque (2026-12-28, host/external_library.h).

        bibliotheque_externe actualiser GULLIVER_HOME
        bibliotheque_externe etat       GULLIVER_HOME
        bibliotheque_externe oublier    GULLIVER_HOME tortuetech|mails|articles

    « actualiser » lit la collection Qdrant de Tortue Tech et la base de Robby, ne classe que ce qui a changé (par le
    modèle de recherche du service), et retire ce qui a disparu.  Il attend tant qu'Eux est ouvert ou que quelqu'un se sert
    de Gulliver.  « oublier » efface une source de la base, et
    l'écrit dans sources.json pour que le passage suivant ne la recopie pas.

    Les sources sont dans externe/sources.json du dossier de données :
        {"tortuetech": {"url", "collection", "key_file"}, "robby": {"env_file"}, "oubliees": ["mails"]}
    Aucun secret n'y est : la clé et les réglages de Robby sont lus à leur place à chaque passage, jamais recopiés ni
    affichés.  Les deux bases ne sont que lues.
*/
#include <cstdio>
#include <cstring>
#include <ctime>
#include <set>
#include <stdexcept>
#include <thread>

#include <fcntl.h>
#include <libproc.h>
#include <spawn.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#include "../host/crypto.h"
#include "bibliotheque_externe.h"
#include "client_service.h"

using namespace gulliver;

namespace
{
    std::string home;

    void say(const std::string& s)
    {
        char t[32];
        const std::time_t now = std::time(nullptr);
        std::strftime(t, sizeof t, "%Y-%m-%d %H:%M:%S", std::localtime(&now));
        std::printf("%s %s\n", t, s.c_str());
        std::fflush(stdout);
    }

    std::string folder() { return join_path(home, "externe"); }
    std::string sources_file() { return join_path(folder(), "sources.json"); }

    std::string read(const std::string& path, size_t most)
    {
        std::string s;
        if (!read_file(path, s, most)) throw std::runtime_error("cannot read " + path);
        return s;
    }

    json read_sources()
    {
        const json j = json::parse_or_null(read(sources_file(), 1 << 20));
        if (!j.is_object()) throw std::runtime_error("sources.json is not a JSON object");
        return j;
    }

    // Le jeu ouvert, l'application ou l'éditeur Unity : il passe d'abord (demande de l'humain, 2026-12-24).
    bool game_open()
    {
        std::vector<pid_t> pids(static_cast<size_t>(proc_listallpids(nullptr, 0)) + 64);
        const int n = proc_listallpids(pids.data(), static_cast<int>(pids.size() * sizeof(pid_t)));
        const std::string unity = "Unity.app/Contents/MacOS/Unity";
        for (int i = 0; i < n; ++i)
        {
            char path[PROC_PIDPATHINFO_MAXSIZE];
            if (proc_pidpath(pids[static_cast<size_t>(i)], path, sizeof path) <= 0) continue;
            const std::string p = path;
            if (p.find("/eux/v2/unity/Builds/") != std::string::npos
                || (p.size() > unity.size() && p.compare(p.size() - unity.size(), unity.size(), unity) == 0))
                return true;
        }
        return false;
    }

    // Le service, dont on ne se sert que quand personne d'autre ne s'en sert.
    class embedder
    {
    public:
        embedder()
        {
            target_.home = home;
            target_.port = essai::service_port(home);
            target_.timeout_seconds = 120;
            model_ = embedding_model();
            total_ = requests();
            if (total_ < 0) throw std::runtime_error("the service does not say how many requests it answered");
        }

        const std::string& model() const { return model_; }

        std::vector<std::vector<float>> vectors(const std::vector<std::string>& texts)
        {
            json body = json::object();
            body["model"] = "gulliver-embedding";
            body["encoding_format"] = "base64";
            json input = json::array();
            for (const std::string& t : texts) input.push_back(t);
            body["input"] = input;
            for (int attempt = 0;; ++attempt)
            {
                wait_for_calm();
                const essai::service_reply r = essai::service_call(target_, "POST", "/v1/embeddings", body);
                if (r.status == 200)
                {
                    ++total_;
                    std::vector<std::vector<float>> out(texts.size());
                    for (const json& d : r.body["data"].elements())
                    {
                        const std::string bytes = base64_decode(d["embedding"].str());
                        const size_t i = static_cast<size_t>(d["index"].as_int(-1));
                        if (i >= out.size()) throw std::runtime_error("the service gave a vector for no text");
                        out[i].resize(bytes.size() / sizeof(float));
                        std::memcpy(out[i].data(), bytes.data(), out[i].size() * sizeof(float));
                    }
                    for (const auto& v : out)
                        if (v.empty()) throw std::runtime_error("the service gave no vector for a text");
                    return out;
                }
                if (attempt == 5) throw std::runtime_error("the service refused the texts: " + std::to_string(r.status));
                std::this_thread::sleep_for(std::chrono::seconds(20));
                total_ = requests();
            }
        }

    private:
        std::string embedding_model()
        {
            for (const json& m : essai::service_call(target_, "GET", "/v1/models").body["data"].elements())
                for (const json& role : m["roles"].elements())
                    if (role.str() == "embedding") return m["id"].str();
            throw std::runtime_error("the service has no embedding model loaded");
        }

        long long requests()
        {
            return essai::service_call(target_, "GET", "/gulliver/v1/status").body["engine"]["stats"]["requests_total"].as_int(-1);
        }

        void wait_for_calm()
        {
            bool told = false;
            for (int calm = 0;;)
            {
                const long long now = requests();
                const bool busy = now < 0 || now != total_ || game_open();
                if (!busy && (!told || ++calm >= 6)) return;     // une minute de calme après une occupation
                if (busy) calm = 0;
                if (!told) say("Gulliver ou Eux sert : j'attends");
                told = true;
                total_ = now;
                std::this_thread::sleep_for(std::chrono::seconds(10));
            }
        }

        essai::service_target target_;
        std::string model_;
        long long total_ = 0;
    };

    std::string embedded_text(const external_passage& p)
    {
        // Comme les documents déposés : nom (où), puis le texte.
        return p.name + (p.where.empty() ? std::string() : " (" + p.where + ")") + "\n" + p.text;
    }

    // Classe des passages et les range.
    void store(external_library& lib, embedder& e, std::vector<external_passage>& batch)
    {
        std::vector<std::string> texts;
        for (external_passage& p : batch) { externe::check(p); texts.push_back(embedded_text(p)); }
        const std::vector<std::vector<float>> v = e.vectors(texts);
        for (size_t i = 0; i < batch.size(); ++i) batch[i].vector = v[i];
        lib.put(batch);
        batch.clear();
    }

    void remove_gone(external_library& lib, const std::string& source, const std::map<std::string, std::string>& before,
        const std::map<std::string, std::string>& now)
    {
        std::vector<std::string> keys;
        if (!externe::gone(before, now, keys))
            say(source + " : plus de la moitié des passages manque, rien n'est retiré");
        else if (!keys.empty())
        {
            lib.remove(source, keys);
            say(source + " : " + std::to_string(keys.size()) + " passages retirés");
        }
    }

    json qdrant(httplib::Client& c, const httplib::Headers& h, const std::string& path, const json& body)
    {
        httplib::Result r = c.Post(path, h, body.dump(), "application/json");
        // Le conteneur de Tortue Tech qui redémarre : trois autres essais, sur une minute et demie.
        for (int again = 0; !r && again < 3; ++again)
        {
            std::this_thread::sleep_for(std::chrono::seconds(30));
            r = c.Post(path, h, body.dump(), "application/json");
        }
        if (!r || r->status != 200)
            throw std::runtime_error("Qdrant of Tortue Tech: " + (r ? std::to_string(r->status) : "no answer (" + httplib::to_string(r.error()) + ")"));
        const json j = json::parse_or_null(r->body);
        if (!j.is_object()) throw std::runtime_error("Qdrant of Tortue Tech: not JSON");
        return j["result"];
    }

    void tortuetech(external_library& lib, embedder& e, const json& s)
    {
        const std::string url = s["url"].str(), points = "/collections/" + s["collection"].str() + "/points";
        std::string key = read(s["key_file"].str(), 1 << 16);
        while (!key.empty() && std::isspace(static_cast<unsigned char>(key.back()))) key.pop_back();
        httplib::Client c(url);
        c.set_read_timeout(120, 0);
        const httplib::Headers h{ { "api-key", key } };

        // D'abord les empreintes seules, puis le texte de ce qui a changé.
        std::map<std::string, std::string> now;
        json ask = json::object();
        ask["limit"] = 4000LL;
        ask["with_vector"] = false;
        json fields = json::array();
        for (const char* f : { "chunk_hash", "document_title" }) fields.push_back(f);
        ask["with_payload"] = fields;
        for (;;)
        {
            const json r = qdrant(c, h, points + "/scroll", ask);
            for (const json& p : r["points"].elements())
                now[p["id"].str()] = p["payload"]["chunk_hash"].str() + ":" + p["payload"]["document_title"].str();
            if (r["next_page_offset"].is_null()) break;
            ask["offset"] = r["next_page_offset"];
        }
        const std::map<std::string, std::string> before = lib.hashes("tortuetech");
        std::vector<std::string> todo;
        for (const auto& [k, hash] : now)
        {
            const auto b = before.find(k);
            if (b == before.end() || b->second != hash) todo.push_back(k);
        }
        say("tortuetech : " + std::to_string(now.size()) + " passages, " + std::to_string(todo.size()) + " à classer");
        const size_t batch_size = 64;
        for (size_t i = 0; i < todo.size(); i += batch_size)
        {
            json want = json::object(), ids = json::array();
            for (size_t k = i; k < std::min(i + batch_size, todo.size()); ++k) ids.push_back(todo[k]);
            want["ids"] = ids;
            want["with_payload"] = true;
            std::vector<external_passage> batch;
            const json found = qdrant(c, h, points, want);
            for (const json& p : found.elements())
            {
                const json& q = p["payload"];
                external_passage x;
                x.source = "tortuetech";
                x.key = p["id"].str();
                x.hash = q["chunk_hash"].str() + ":" + q["document_title"].str();
                x.doc = q["source_name"].str();
                x.name = q["document_title"].str().empty() || q["document_title"].str() == x.doc ? x.doc
                    : q["document_title"].str() + " (" + x.doc + ")";
                x.ordinal = std::atoll(q["chunk_index"].is_string() ? q["chunk_index"].str().c_str()
                    : std::to_string(q["chunk_index"].as_int()).c_str());
                x.text = q["text"].str();
                if (!externe::blank(x.text)) batch.push_back(std::move(x));
            }
            if (!batch.empty()) store(lib, e, batch);
            if ((i / batch_size + 1) % 100 == 0)
            {
                lib.publish();
                say("tortuetech : " + std::to_string(std::min(i + batch_size, todo.size())) + " sur " + std::to_string(todo.size()));
            }
        }
        remove_gone(lib, "tortuetech", before, now);
        lib.finished("tortuetech", std::time(nullptr));
    }

    // Lance psql avec les réglages de Robby dans son seul environnement, en lecture seule ; rend ce qu'il écrit.
    std::string psql(const std::map<std::string, std::string>& env, const std::string& query)
    {
        const auto of = [&env](const char* k) { const auto i = env.find(k); return i == env.end() ? std::string() : i->second; };
        std::vector<std::string> vars = { "PATH=/usr/bin:/bin", "LC_ALL=fr_FR.UTF-8", "PGCLIENTENCODING=UTF8", "PGCONNECT_TIMEOUT=10",
            "PGOPTIONS=-c default_transaction_read_only=on", "PGHOST=" + of("ROBBY_POSTGRES_HOTE"),
            "PGPORT=" + of("ROBBY_POSTGRES_PORT"), "PGDATABASE=" + of("ROBBY_POSTGRES_BASE"),
            "PGUSER=" + of("ROBBY_POSTGRES_UTILISATEUR"), "PGPASSWORD=" + of("ROBBY_POSTGRES_MOT_DE_PASSE") };
        std::vector<std::string> args = { "/opt/homebrew/bin/psql", "-X", "-A", "-t", "-q", "-w", "-v", "ON_ERROR_STOP=1", "-c", query };
        std::vector<char*> ev, av;
        for (std::string& v : vars) ev.push_back(v.data());
        for (std::string& a : args) av.push_back(a.data());
        ev.push_back(nullptr);
        av.push_back(nullptr);
        int fd[2];
        if (pipe(fd) != 0) throw std::runtime_error("no pipe");
        posix_spawn_file_actions_t fa;
        posix_spawn_file_actions_init(&fa);
        posix_spawn_file_actions_adddup2(&fa, fd[1], 1);
        posix_spawn_file_actions_addclose(&fa, fd[0]);
        posix_spawn_file_actions_addclose(&fa, fd[1]);
        pid_t pid = 0;
        const int failed = posix_spawn(&pid, args[0].c_str(), &fa, nullptr, av.data(), ev.data());
        posix_spawn_file_actions_destroy(&fa);
        close(fd[1]);
        std::string out;
        char buffer[1 << 16];
        for (ssize_t n; !failed && (n = ::read(fd[0], buffer, sizeof buffer)) > 0;) out.append(buffer, static_cast<size_t>(n));
        close(fd[0]);
        int status = 1;
        if (!failed) waitpid(pid, &status, 0);
        if (failed || status != 0) throw std::runtime_error("the base of Robby could not be read");
        return out;
    }

    void robby(external_library& lib, embedder& e, const json& s, const std::set<std::string>& forgotten)
    {
        const std::map<std::string, std::string> env = externe::read_env(read(s["env_file"].str(), 1 << 20), "ROBBY_POSTGRES_");
        const std::string rows = psql(env,
            "SELECT json_build_object('cle', c.chunk_id, 'document', c.document_id, 'ordre', c.ordre_chunk, 'empreinte', "
            "c.hash_contenu, 'titre', d.titre, 'texte', c.contenu_texte, 'type', d.metadonnees->>'type_source', 'de', "
            "d.metadonnees->>'from_text', 'date', d.metadonnees->>'date', 'flux', d.metadonnees->>'feed_name') "
            "FROM chunks c JOIN documents d USING (document_id) ORDER BY c.document_id, c.ordre_chunk");
        std::map<std::string, std::vector<external_passage>> all{ { "mails", {} }, { "articles", {} } };
        for (size_t a = 0; a < rows.size();)
        {
            const size_t b = std::min(rows.find('\n', a), rows.size());
            const std::string line = rows.substr(a, b - a);
            a = b + 1;
            if (line.empty()) continue;
            json j;
            if (!json::parse(line, j)) throw std::runtime_error("the base of Robby gave a line that is not JSON");
            external_passage p = externe::robby_passage(j);
            all[p.source].push_back(std::move(p));
        }
        for (auto& [source, passages] : all)
        {
            if (forgotten.count(source)) continue;
            const std::map<std::string, std::string> before = lib.hashes(source);
            std::map<std::string, std::string> now;
            std::vector<external_passage> todo;
            for (external_passage& p : passages)
            {
                now[p.key] = p.hash;
                const auto b = before.find(p.key);
                if ((b == before.end() || b->second != p.hash) && !externe::blank(p.text)) todo.push_back(std::move(p));
            }
            say(source + " : " + std::to_string(now.size()) + " passages, " + std::to_string(todo.size()) + " à classer");
            for (size_t i = 0; i < todo.size(); i += 64)
            {
                std::vector<external_passage> batch(std::make_move_iterator(todo.begin() + static_cast<std::ptrdiff_t>(i)),
                    std::make_move_iterator(todo.begin() + static_cast<std::ptrdiff_t>(std::min(i + 64, todo.size()))));
                store(lib, e, batch);
            }
            remove_gone(lib, source, before, now);
            lib.finished(source, std::time(nullptr));
        }
    }

    int update()
    {
        const json s = read_sources();
        // Un seul passage à la fois.
        const int lock = open(join_path(folder(), ".en-cours").c_str(), O_CREAT | O_RDWR | O_CLOEXEC, 0600);
        if (lock < 0 || flock(lock, LOCK_EX | LOCK_NB) != 0) { say("un passage est déjà en cours"); return 0; }
        std::set<std::string> forgotten;
        for (const json& f : s["oubliees"].elements()) forgotten.insert(f.str());
        external_library lib(join_path(folder(), "bibliotheque.db"));
        embedder e;
        lib.use_model(e.model());
        int failures = 0;
        // Une source en panne n'empêche pas l'autre.
        const auto attempt = [&failures](const char* name, const auto& f) {
            try { f(); }
            catch (const std::exception& x) { ++failures; say(std::string(name) + " : " + x.what()); }
        };
        if (s.contains("robby")) attempt("robby", [&] { robby(lib, e, s["robby"], forgotten); });
        if (s.contains("tortuetech") && !forgotten.count("tortuetech"))
            attempt("tortuetech", [&] { tortuetech(lib, e, s["tortuetech"]); });
        say(failures ? "fini, avec une source en panne" : "fini");
        return failures ? 1 : 0;
    }

    int state()
    {
        external_library lib(join_path(folder(), "bibliotheque.db"));
        for (const external_source& s : lib.sources())
        {
            char t[32] = "jamais finie";
            const std::time_t at = static_cast<std::time_t>(s.updated);
            if (at) std::strftime(t, sizeof t, "%Y-%m-%d %H:%M", std::localtime(&at));
            std::printf("%-11s %6lld documents, %7lld passages, %lld écartés ; à jour : %s\n", s.source.c_str(),
                static_cast<long long>(s.documents), static_cast<long long>(s.passages), static_cast<long long>(s.flagged), t);
        }
        return 0;
    }

    int forget(const std::string& source)
    {
        if (source != "tortuetech" && source != "mails" && source != "articles") return 2;
        json s = read_sources();
        bool known = false;
        for (const json& f : s["oubliees"].elements()) known = known || f.str() == source;
        if (!known)
        {
            json list = s["oubliees"].is_array() ? s["oubliees"] : json::array();
            list.push_back(source);
            s["oubliees"] = list;
            if (!write_file_atomic(sources_file(), s.dump())) throw std::runtime_error("cannot write sources.json");
        }
        external_library lib(join_path(folder(), "bibliotheque.db"));
        if (lib.exists()) lib.forget(source);
        say(source + " : effacé, et plus recopié");
        return 0;
    }
}

int main(int argc, char** argv)
{
    try
    {
        const std::string c = argc > 2 ? argv[1] : "";
        if (argc > 2) home = argv[2];
        if (c == "actualiser" && argc == 3) return update();
        if (c == "etat" && argc == 3) return state();
        if (c == "oublier" && argc == 4) if (const int r = forget(argv[3]); r != 2) return r;
        std::printf("usage: bibliotheque_externe actualiser GULLIVER_HOME\n"
                    "       bibliotheque_externe etat GULLIVER_HOME\n"
                    "       bibliotheque_externe oublier GULLIVER_HOME tortuetech|mails|articles\n");
        return 2;
    }
    catch (const std::exception& e) { say(std::string("échec : ") + e.what()); return 1; }
}
