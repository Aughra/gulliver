// Copyright (C) 2026 Cydral Technology (cydraltechnology@gmail.com)
// License: Boost Software License   See LICENSE.txt for the full license.

// L'interface C des bibliothèques du moteur (common/engine_api.h).

#ifndef PSEUDALIS_ENGINE_BUILD
#define PSEUDALIS_ENGINE_BUILD
#endif
#include "../common/engine_api.h"

#include <cstdlib>
#include <cstring>
#include <exception>
#include <memory>
#include <new>
#include <string>
#include <utility>
#include <vector>

#include "build_stamp.h"
#include "../common/version.h"
#include "engine.h"

// Pseudalis vit dans gulliver::pseudalis depuis 4.1.0 (un seul code avec Gulliver).
namespace pseudalis = gulliver::pseudalis;

// Le hasard figé ne sert qu'au moteur du juge (tools/pseudalis_juge.cpp, phase 2 de la fusion) : celui du moteur
// (crypto/secure_random.h) vient avec PSEUDALIS_JUDGE_BUILD, que seule la cible pseudalis-engine-juge définit ; celui
// de dlib ne doit pas entrer non plus.  Un vrai moteur qui le prendrait donnerait des clés prévisibles.
#if defined(PSEUDALIS_DETERMINISTIC_RANDOM_FOR_TESTS) && !defined(PSEUDALIS_JUDGE_BUILD)
#error "the fixed random stream is for the engine of the judge only"
#endif

struct psd_engine
{
    std::unique_ptr<pseudalis::engine> e;
};

namespace
{
    bool put(psd_buffer* b, const std::string& s)
    {
        if (!b) return true;
        b->data = nullptr;
        b->size = 0;
        b->data = static_cast<char*>(std::malloc(s.size() + 1));
        if (!b->data) return false;
        std::memcpy(b->data, s.data(), s.size());
        b->data[s.size()] = '\0';
        b->size = s.size();
        return true;
    }

    void clear(psd_buffer* b)
    {
        if (b)
        {
            b->data = nullptr;
            b->size = 0;
        }
    }

    gulliver::json substitutions_of(const std::vector<pseudalis::substitution>& made)
    {
        gulliver::json list = gulliver::json::array();
        for (const pseudalis::substitution& s : made)
        {
            gulliver::json one = gulliver::json::object();
            one["substitute"] = s.substitute;
            one["tag"] = s.tag;
            if (s.text) one["text"] = true;
            list.push_back(one);
        }
        return list;
    }

    // Les substituts du texte que donne une requête : [{"substitute", "tag"}].
    std::vector<pseudalis::substitution> substitutions_in(const gulliver::json& list)
    {
        std::vector<pseudalis::substitution> out;
        for (const gulliver::json& one : list.elements())
        {
            pseudalis::substitution s;
            s.substitute = one["substitute"].str();
            s.tag = one["tag"].str();
            s.text = true;
            if (!s.substitute.empty() && !s.tag.empty()) out.push_back(s);
        }
        return out;
    }

    gulliver::json result_of(const pseudalis::engine_result& r)
    {
        gulliver::json j = gulliver::json::object();
        j["name"] = r.name;
        j["kind"] = r.kind;
        j["report"] = r.report;
        gulliver::json ids = gulliver::json::array();
        for (const std::string& id : r.pictures) ids.push_back(id);
        j["pictures"] = ids;
        j["substitutions"] = substitutions_of(r.substitutions);
        if (!r.entries.empty())
        {
            gulliver::json entries = gulliver::json::array();
            for (const pseudalis::entry_written& w : r.entries)
            {
                gulliver::json e = gulliver::json::object();
                e["original"] = w.original;
                e["name"] = w.name;
                e["sha256"] = w.sha256;
                e["kind"] = w.kind;
                entries.push_back(e);
            }
            j["entries"] = entries;
        }
        return j;
    }
}

extern "C" {

PSD_API int PSD_CALL psd_api_version(void)
{
    return PSEUDALIS_ENGINE_API_VERSION;
}

PSD_API const char* PSD_CALL psd_variant(void)
{
    return "baseline";
}

PSD_API const char* PSD_CALL psd_build(void)
{
    return PSEUDALIS_VERSION "+" PSEUDALIS_BUILD_STAMP;
}

PSD_API int PSD_CALL psd_models(psd_buffer* description)
{
    clear(description);
    try
    {
        return put(description, pseudalis::engine::models().dump()) ? 1 : 0;
    }
    catch (...)
    {
        return 0;
    }
}

PSD_API psd_engine* PSD_CALL psd_create(const char* key, size_t key_size, const char* options, psd_buffer* error)
{
    clear(error);
    try
    {
        pseudalis::engine_options o;
        gulliver::json j;
        if (options && *options && !gulliver::json::parse(options, j))
        {
            put(error, "the options of the engine are not JSON");
            return nullptr;
        }
        o.date_order = j["date_order"].str("dmy");
        o.context = j["context"].str("default");
        std::unique_ptr<psd_engine> e(new psd_engine);
        e->e.reset(new pseudalis::engine(std::string(key ? key : "", key ? key_size : 0), o));
        return e.release();
    }
    catch (const std::exception& x)
    {
        put(error, x.what());
    }
    catch (...)
    {
        put(error, "unexpected error");
    }
    return nullptr;
}

PSD_API void PSD_CALL psd_destroy(psd_engine* engine)
{
    delete engine;
}

PSD_API int PSD_CALL psd_process(psd_engine* engine, const char* request, const char* data, size_t size,
    psd_picture_fn picture, psd_lookup_fn lookup, void* context, psd_buffer* result, psd_buffer* output,
    psd_buffer* error)
{
    clear(result);
    clear(output);
    clear(error);
    if (!engine || !engine->e)
    {
        put(error, "no engine");
        return 0;
    }
    try
    {
        gulliver::json req;
        if (!request || !gulliver::json::parse(request, req) || !req.is_object())
        {
            put(error, "the request is not a JSON object");
            return 0;
        }
        const std::string op = req["operation"].str();
        const std::string name = req["name"].str("document");
        const std::string bytes(data ? data : "", data ? size : 0);
        pseudalis::picture_handler handler;
        if (picture)
            handler = [picture, context](const pseudalis::picture_found& f) {
                psd_picture p;
                p.bytes = f.bytes->data();
                p.size = f.bytes->size();
                p.id = f.id.c_str();
                p.sha256 = f.sha256.c_str();
                p.media_type = f.media_type.c_str();
                p.location = f.location.c_str();
                psd_buffer d = { nullptr, 0 };
                std::string text;
                if (picture(context, &p, &d) == 1 && d.data) text.assign(d.data, d.size);
                psd_free(&d);
                return text;
            };
        pseudalis::substitute_lookup tags_of;
        if (lookup)
            tags_of = [lookup, context](const std::string& candidate) {
                std::vector<std::string> tags;
                psd_buffer b = { nullptr, 0 };
                if (lookup(context, candidate.data(), candidate.size(), &b) == 1 && b.data)
                {
                    const std::string all(b.data, b.size);
                    std::size_t start = 0;
                    while (start < all.size())
                    {
                        std::size_t end = all.find('\n', start);
                        if (end == std::string::npos) end = all.size();
                        if (end > start) tags.push_back(all.substr(start, end - start));
                        start = end + 1;
                    }
                }
                psd_free(&b);
                return tags;
            };
        gulliver::json res = gulliver::json::object();
        std::string out;
        // Sans étiquettes, les valeurs du texte prennent des substituts ; les substituts du texte
        // déjà connus.
        const bool tags = req["tags"].as_bool(true);
        const std::vector<pseudalis::substitution> known = substitutions_in(req["substitutions"]);
        // Une protection sous une clé jetable (fork pour macOS) : des pseudonymes qui ne reviennent plus.
        std::unique_ptr<pseudalis::engine::one_time_key> one_time;
        // Un texte du relais de Gulliver (fork pour macOS) : sous la clé de séance, ses valeurs rendues avec lui.
        const bool session = req["session"].as_bool(false) && op == "anonymize_text";
        std::unique_ptr<pseudalis::engine::session_key> session_scope;
        if (session)
            session_scope.reset(new pseudalis::engine::session_key(*engine->e));
        else if (req["one_time_key"].as_bool(false) && op.compare(0, 9, "anonymize") == 0)
            one_time.reset(new pseudalis::engine::one_time_key(*engine->e));
        if (op == "anonymize" || op == "restore")
        {
            pseudalis::engine_result r = op == "anonymize"
                ? engine->e->anonymize(bytes, name, handler, tags_of, tags, known)
                : engine->e->restore(bytes, name, tags_of, known, req["ascii_encoding"].str() == "windows-1252");
            res = result_of(r);
            out = std::move(r.bytes);
        }
        else if (op == "anonymize_name" || op == "restore_name")
        {
            gulliver::json report;
            std::vector<pseudalis::substitution> made;
            out = op == "anonymize_name" ? engine->e->anonymize_name(bytes, tags_of, made, report)
                                         : engine->e->restore_name(bytes, tags_of, report);
            res["name"] = out;
            res["kind"] = "name";
            res["report"] = report;
            res["pictures"] = gulliver::json::array();
            res["substitutions"] = substitutions_of(made);
        }
        else if (op == "anonymize_text" || op == "restore_text")
        {
            gulliver::json report;
            std::vector<pseudalis::substitution> made;
            out = op == "anonymize_text" ? engine->e->anonymize_text(bytes, report, tags, &made)
                                         : engine->e->restore_text(bytes, report, known);
            res["name"] = name;
            res["kind"] = "text";
            res["report"] = report;
            res["pictures"] = gulliver::json::array();
            // Les emplacements des étiquettes ou des substituts écrits, ou des valeurs restaurées, pour
            // la coloration.
            if (op == "anonymize_text")
            {
                res["tags"] = engine->e->tag_spans(out, made);
                if (session) res["values"] = engine->e->session_values(made);
                else if (!tags) res["substitutions"] = substitutions_of(made);
            }
            else
            {
                res["restored"] = engine->e->restored_spans(bytes, out, known);
            }
        }
        else if (op == "detect")
        {
            res["spans"] = engine->e->detect(bytes);
        }
        else if (op == "extract")
        {
            const std::string entry = req["entry"].str();
            out = engine->e->extract(bytes, name, entry);
            const std::size_t cut = entry.find_last_of("!/");
            res["name"] = cut == std::string::npos ? entry : entry.substr(cut + 1);
            res["kind"] = "entry";
            res["report"] = gulliver::json::object();
            res["pictures"] = gulliver::json::array();
        }
        else
        {
            put(error, "unknown operation: " + op);
            return 0;
        }
        if (!put(result, res.dump()) || !put(output, out))
        {
            psd_free(result);
            psd_free(output);
            put(error, "out of memory");
            return 0;
        }
        return 1;
    }
    catch (const std::bad_alloc&)
    {
        put(error, "out of memory");
    }
    catch (const std::exception& x)
    {
        put(error, x.what());
    }
    catch (...)
    {
        put(error, "unexpected error");
    }
    return 0;
}

PSD_API int PSD_CALL psd_key_fingerprint(psd_engine* engine, psd_buffer* fingerprint)
{
    clear(fingerprint);
    if (!engine || !engine->e) return 0;
    // Aucune exception ne traverse l'interface de la bibliothèque.
    try
    {
        return put(fingerprint, engine->e->key_fingerprint()) ? 1 : 0;
    }
    catch (...)
    {
        return 0;
    }
}

PSD_API int PSD_CALL psd_set_terms(psd_engine* engine, const char* terms, size_t size, psd_buffer* error)
{
    clear(error);
    if (!engine || !engine->e)
    {
        put(error, "no engine");
        return 0;
    }
    try
    {
        gulliver::json list;
        if (!gulliver::json::parse(std::string(terms ? terms : "", terms ? size : 0), list))
        {
            put(error, "the terms are not JSON");
            return 0;
        }
        std::vector<pseudalis::imposed_term> parsed;
        std::string message, code;
        long long index = -1;
        if (!pseudalis::parse_imposed_terms(list, parsed, message, code, index))
        {
            put(error, message);
            return 0;
        }
        engine->e->set_terms(parsed);
        return 1;
    }
    catch (const std::exception& x)
    {
        put(error, x.what());
    }
    catch (...)
    {
        put(error, "unexpected error");
    }
    return 0;
}

PSD_API int PSD_CALL psd_set_sensitivity(psd_engine* engine, int level, psd_buffer* error)
{
    clear(error);
    if (!engine || !engine->e || level < 1 || level > 3)
    {
        put(error, !engine || !engine->e ? "no engine" : "the sensitivity goes from 1 to 3");
        return 0;
    }
    engine->e->set_sensitivity(level);
    return 1;
}

PSD_API int PSD_CALL psd_set_columns(psd_engine* engine, const char* columns, size_t size, psd_buffer* error)
{
    clear(error);
    if (!engine || !engine->e)
    {
        put(error, "no engine");
        return 0;
    }
    try
    {
        gulliver::json list;
        if (!gulliver::json::parse(std::string(columns ? columns : "", columns ? size : 0), list))
        {
            put(error, "the columns are not JSON");
            return 0;
        }
        std::vector<pseudalis::imposed_column> parsed;
        std::string message, code;
        long long index = -1;
        if (!pseudalis::parse_imposed_columns(list, parsed, message, code, index))
        {
            put(error, message);
            return 0;
        }
        engine->e->set_columns(parsed);
        return 1;
    }
    catch (const std::exception& x)
    {
        put(error, x.what());
    }
    catch (...)
    {
        put(error, "unexpected error");
    }
    return 0;
}

PSD_API char* PSD_CALL psd_alloc(size_t size)
{
    return static_cast<char*>(std::malloc(size + 1));
}

PSD_API void PSD_CALL psd_free(psd_buffer* buffer)
{
    if (!buffer) return;
    std::free(buffer->data);
    buffer->data = nullptr;
    buffer->size = 0;
}

}
