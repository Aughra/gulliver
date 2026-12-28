// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.
#include "external_library.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <sstream>

#include <sys/stat.h>

#include "../common/platform.h"

namespace gulliver
{
    namespace
    {
        // Un vecteur sur 8 bits : son plus grand nombre devient 127.  Le cosinus ne dépend pas de cette échelle.
        std::vector<int8_t> on_8_bits(const std::vector<float>& v)
        {
            float top = 0;
            for (const float x : v) top = std::max(top, std::fabs(x));
            std::vector<int8_t> out(v.size(), 0);
            if (top > 0)
                for (size_t i = 0; i < v.size(); ++i) out[i] = static_cast<int8_t>(std::lrint(v[i] * 127.0f / top));
            return out;
        }

        int32_t dot(const int8_t* a, const int8_t* b, size_t n)
        {
            int32_t s = 0;
            for (size_t i = 0; i < n; ++i) s += static_cast<int32_t>(a[i]) * b[i];
            return s;
        }

        // Des écritures toutes faites ou toutes défaites.
        template <typename F>
        void together(gulliver::database& db, F&& f)
        {
            db.exec("BEGIN IMMEDIATE");
            try { f(); }
            catch (...) { db.exec("ROLLBACK"); throw; }
            db.exec("COMMIT");
        }
    }

    bool external_library::exists() const { return file_exists(path_); }

    gulliver::database& external_library::db()
    {
        if (db_.is_open()) return db_;
        // Des mails y sont copiés : le fichier n'est lisible que par son propriétaire, dès sa création.
        const mode_t before = umask(0077);
        try { db_.open(path_); }
        catch (...) { umask(before); throw; }
        umask(before);
        chmod(path_.c_str(), 0600);
        db_.exec("PRAGMA busy_timeout = 20000");
        db_.exec("PRAGMA journal_mode = WAL");
        db_.exec("CREATE TABLE IF NOT EXISTS meta (key TEXT PRIMARY KEY, value TEXT NOT NULL)");
        db_.exec("CREATE TABLE IF NOT EXISTS passages ("
            " id INTEGER PRIMARY KEY AUTOINCREMENT, source TEXT NOT NULL, key TEXT NOT NULL, hash TEXT NOT NULL,"
            " doc TEXT NOT NULL, name TEXT NOT NULL, where_ TEXT NOT NULL, ordinal INTEGER NOT NULL, text TEXT NOT NULL,"
            " flagged INTEGER NOT NULL, vector BLOB NOT NULL, UNIQUE (source, key))");
        return db_;
    }

    std::string external_library::meta(const std::string& key)
    {
        gulliver::statement st(db(), "SELECT value FROM meta WHERE key = ?");
        st.bind(1, key);
        st.exec();
        return st.move_next() ? st.get_column_as_text(0) : std::string();
    }

    void external_library::set_meta(const std::string& key, const std::string& value)
    {
        gulliver::statement st(db(), "INSERT OR REPLACE INTO meta (key, value) VALUES (?, ?)");
        st.bind(1, key);
        st.bind(2, value);
        st.exec();
    }

    void external_library::use_model(const std::string& model)
    {
        std::lock_guard<std::mutex> lock(m_);
        const std::string before = meta("model");
        if (before == model) return;
        together(db(), [&]() {
            if (!before.empty()) db().exec("DELETE FROM passages");
            set_meta("model", model);
            set_meta("revision", std::to_string(std::atoll(meta("revision").c_str()) + 1));
        });
    }

    std::map<std::string, std::string> external_library::hashes(const std::string& source)
    {
        std::lock_guard<std::mutex> lock(m_);
        std::map<std::string, std::string> out;
        gulliver::statement st(db(), "SELECT key, hash FROM passages WHERE source = ?");
        st.bind(1, source);
        st.exec();
        while (st.move_next()) out[st.get_column_as_text(0)] = st.get_column_as_text(1);
        return out;
    }

    void external_library::put(const std::vector<external_passage>& passages)
    {
        std::lock_guard<std::mutex> lock(m_);
        together(db(), [&]() {
            for (const external_passage& p : passages)
            {
                const std::vector<int8_t> v = on_8_bits(p.vector);
                gulliver::statement st(db(), "INSERT OR REPLACE INTO passages (source, key, hash, doc, name, where_, ordinal,"
                    " text, flagged, vector) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?)");
                st.bind(1, p.source);
                st.bind(2, p.key);
                st.bind(3, p.hash);
                st.bind(4, p.doc);
                st.bind(5, p.name);
                st.bind(6, p.where);
                st.bind_int64(7, p.ordinal);
                st.bind(8, p.text);
                st.bind_int64(9, p.flagged ? 1 : 0);
                st.bind_blob(10, std::vector<char>(v.begin(), v.end()));
                st.exec();
            }
        });
    }

    void external_library::remove(const std::string& source, const std::vector<std::string>& keys)
    {
        std::lock_guard<std::mutex> lock(m_);
        together(db(), [&]() {
            for (const std::string& k : keys)
            {
                gulliver::statement st(db(), "DELETE FROM passages WHERE source = ? AND key = ?");
                st.bind(1, source);
                st.bind(2, k);
                st.exec();
            }
        });
    }

    void external_library::forget(const std::string& source)
    {
        {
            std::lock_guard<std::mutex> lock(m_);
            // Effacé pour de bon : les octets aussi, pas seulement les lignes.
            db().exec("PRAGMA secure_delete = ON");
            together(db(), [&]() {
                gulliver::statement st(db(), "DELETE FROM passages WHERE source = ?");
                st.bind(1, source);
                st.exec();
                gulliver::statement date(db(), "DELETE FROM meta WHERE key = ?");
                date.bind(1, "updated:" + source);
                date.exec();
            });
        }
        publish();
        std::lock_guard<std::mutex> lock(m_);
        gulliver::statement st(db(), "PRAGMA wal_checkpoint(TRUNCATE)");
        st.exec();
    }

    void external_library::publish()
    {
        std::lock_guard<std::mutex> lock(m_);
        // Les comptes, faits ici une fois : le service n'a pas à relire toute la base pour les dire.
        std::map<std::string, std::string> counts;
        {
            gulliver::statement st(db(), "SELECT source, COUNT(DISTINCT doc), COUNT(*), SUM(flagged) FROM passages GROUP BY source");
            st.exec();
            while (st.move_next())
                counts[st.get_column_as_text(0)] = st.get_column_as_text(1) + " " + st.get_column_as_text(2) + " "
                    + st.get_column_as_text(3);
        }
        together(db(), [&]() {
            db().exec("DELETE FROM meta WHERE key LIKE 'counts:%'");
            for (const auto& [source, c] : counts) set_meta("counts:" + source, c);
            set_meta("revision", std::to_string(std::atoll(meta("revision").c_str()) + 1));
        });
    }

    void external_library::finished(const std::string& source, int64_t now)
    {
        {
            std::lock_guard<std::mutex> lock(m_);
            set_meta("updated:" + source, std::to_string(now));
        }
        publish();
    }

    std::vector<external_source> external_library::sources()
    {
        std::vector<external_source> out;
        if (!exists()) return out;
        std::lock_guard<std::mutex> lock(m_);
        gulliver::statement st(db(), "SELECT substr(key, 8), value FROM meta WHERE key LIKE 'counts:%' ORDER BY key DESC");
        st.exec();
        while (st.move_next())
        {
            external_source s;
            s.source = st.get_column_as_text(0);
            std::istringstream(st.get_column_as_text(1)) >> s.documents >> s.passages >> s.flagged;
            s.updated = std::atoll(meta("updated:" + s.source).c_str());
            out.push_back(std::move(s));
        }
        return out;
    }

    // Appelé sous m_.
    std::shared_ptr<const external_library::table> external_library::loaded()
    {
        const int64_t revision = std::atoll(meta("revision").c_str());
        if (table_ && table_->revision == revision) return table_;
        auto t = std::make_shared<table>();
        t->revision = revision;
        t->model = meta("model");
        size_t rows = 0;
        {
            gulliver::statement st(db(), "SELECT COUNT(*) FROM passages WHERE flagged = 0");
            st.exec();
            if (st.move_next()) rows = static_cast<size_t>(st.get_column_as_int64(0));
        }
        gulliver::statement st(db(), "SELECT id, source, vector FROM passages WHERE flagged = 0");
        st.exec();
        while (st.move_next())
        {
            const std::vector<char> v = st.get_column_as_blob(2);
            if (v.empty()) continue;
            if (t->dimension == 0)
            {
                t->dimension = v.size();
                t->ids.reserve(rows);
                t->source.reserve(rows);
                t->norms.reserve(rows);
                t->vectors.reserve(rows * v.size());
            }
            if (v.size() != t->dimension) continue;
            const std::string name = st.get_column_as_text(1);
            size_t s = static_cast<size_t>(std::find(t->names.begin(), t->names.end(), name) - t->names.begin());
            if (s == t->names.size()) t->names.push_back(name);
            const size_t at = t->vectors.size();
            t->vectors.insert(t->vectors.end(), v.begin(), v.end());
            t->ids.push_back(st.get_column_as_int64(0));
            t->source.push_back(static_cast<uint8_t>(s));
            t->norms.push_back(std::sqrt(static_cast<float>(dot(&t->vectors[at], &t->vectors[at], t->dimension))));
        }
        table_ = t;
        return table_;
    }

    std::vector<chunk_record> external_library::search(const std::vector<float>& question, const std::string& model,
        const std::vector<std::string>& sources, size_t limit, double floor)
    {
        std::vector<chunk_record> out;
        if (question.empty() || sources.empty() || limit == 0 || !exists()) return out;
        std::shared_ptr<const table> t;
        {
            std::lock_guard<std::mutex> lock(m_);
            t = loaded();
        }
        if (t->model != model || t->dimension != question.size()) return out;

        const std::vector<int8_t> q = on_8_bits(question);
        const float qn = std::sqrt(static_cast<float>(dot(q.data(), q.data(), q.size())));
        std::vector<char> wanted(t->names.size(), 0);
        for (size_t s = 0; s < t->names.size(); ++s)
            wanted[s] = std::find(sources.begin(), sources.end(), t->names[s]) != sources.end();
        std::vector<std::pair<float, size_t>> near;
        for (size_t i = 0; i < t->ids.size(); ++i)
        {
            if (!wanted[t->source[i]] || t->norms[i] <= 0 || qn <= 0) continue;
            const float c = static_cast<float>(dot(q.data(), &t->vectors[i * t->dimension], t->dimension)) / (qn * t->norms[i]);
            if (c >= floor) near.emplace_back(-c, i);
        }
        const size_t kept = std::min(limit, near.size());
        std::partial_sort(near.begin(), near.begin() + static_cast<std::ptrdiff_t>(kept), near.end());

        std::lock_guard<std::mutex> lock(m_);
        for (size_t k = 0; k < kept; ++k)
        {
            gulliver::statement st(db(), "SELECT source, doc, name, where_, ordinal, text FROM passages WHERE id = ?");
            st.bind_int64(1, t->ids[near[k].second]);
            st.exec();
            if (!st.move_next()) continue;     // retiré depuis le chargement
            chunk_record c;
            c.id = "externe:" + std::to_string(t->ids[near[k].second]);
            c.owner = "externe";
            c.doc = "externe:" + st.get_column_as_text(0) + ":" + st.get_column_as_text(1);
            c.name = st.get_column_as_text(2);
            c.where = st.get_column_as_text(3);
            c.ordinal = st.get_column_as_int64(4);
            c.text = st.get_column_as_text(5);
            c.model = model;
            // Longueur 1, comme les vecteurs du service.
            std::vector<float> v(t->dimension);
            for (size_t d = 0; d < v.size(); ++d) v[d] = t->vectors[near[k].second * t->dimension + d] / t->norms[near[k].second];
            c.vector.resize(v.size() * sizeof(float));
            std::memcpy(c.vector.data(), v.data(), c.vector.size());
            out.push_back(std::move(c));
        }
        return out;
    }
}
