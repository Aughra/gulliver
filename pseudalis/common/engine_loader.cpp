// Copyright (C) 2026 Cydral Technology (cydraltechnology@gmail.com)
// License: Boost Software License   See LICENSE.txt for the full license.
#include "engine_loader.h"

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <type_traits>

#include <dlfcn.h>

#include "commun.h"
#include "version.h"

namespace gulliver::pseudalis
{
    namespace
    {

        struct callback_context
        {
            const std::function<std::string(const picture_request&)>* pictures;
            const std::function<std::vector<std::string>(const std::string&)>* lookup;
            const engine_library* lib;
        };

        int PSD_CALL on_lookup(void* context, const char* candidate, size_t size, psd_buffer* tags)
        {
            const callback_context* c = static_cast<const callback_context*>(context);
            tags->data = nullptr;
            tags->size = 0;
            try
            {
                std::string all;
                for (const std::string& t : (*c->lookup)(std::string(candidate, size)))
                    if (!t.empty() && t.find('\n') == std::string::npos) all += (all.empty() ? "" : "\n") + t;
                if (all.empty()) return 0;
                tags->data = c->lib->alloc(all.size());
                if (!tags->data) return 0;
                std::memcpy(tags->data, all.data(), all.size());
                tags->size = all.size();
                return 1;
            }
            catch (...)
            {
                return 0;
            }
        }

        int PSD_CALL on_picture(void* context, const psd_picture* p, psd_buffer* description)
        {
            const callback_context* c = static_cast<const callback_context*>(context);
            description->data = nullptr;
            description->size = 0;
            try
            {
                picture_request r;
                r.bytes.assign(p->bytes, p->size);
                r.id = p->id;
                r.sha256 = p->sha256;
                r.media_type = p->media_type;
                r.location = p->location;
                const std::string text = (*c->pictures)(r);
                if (text.empty()) return 0;
                description->data = c->lib->alloc(text.size());
                if (!description->data) return 0;
                std::memcpy(description->data, text.data(), text.size());
                description->size = text.size();
                return 1;
            }
            catch (...)
            {
                return 0;
            }
        }
    }

    engine_library::~engine_library()
    {
        // La bibliothèque reste chargée jusqu'à la fin du programme : un moteur encore détruit par un autre
        // thread pourrait sinon appeler du code déchargé.  dlclose n'est donc jamais appelé.
    }

    std::string engine_library::default_path()
    {
        // PSEUDALIS_ENGINE désigne une autre bibliothèque (les tests) ; sinon celle du dossier lib à côté du programme.
        const char* env = std::getenv("GULLIVER_PSEUDALIS_ENGINE");
        if (env && *env) return env;
        return join_path(join_path(executable_dir(), "lib"), "libgulliver-pseudalis.dylib");
    }

    bool engine_library::load(const std::string& path, std::string& error)
    {
#ifdef PSEUDALIS_ENGINE_STATIC
        (void)error;
        api_version = psd_api_version;
        variant = psd_variant;
        build = psd_build;
        models = psd_models;
        create = psd_create;
        destroy = psd_destroy;
        process = psd_process;
        key_fingerprint = psd_key_fingerprint;
        set_terms = psd_set_terms;
        set_columns = psd_set_columns;
        set_sensitivity = psd_set_sensitivity;
        alloc = psd_alloc;
        free_buffer = psd_free;
        path_ = path.empty() ? "(built in)" : path;
        return true;
#else
        // RTLD_LOCAL : les symboles de dlib que porte le moteur ne se mêlent pas à ceux du programme.
        void* h = dlopen(path.c_str(), RTLD_NOW | RTLD_LOCAL);
        if (!h)
        {
            const char* why = dlerror();
            error = "the engine library cannot be loaded (" + path + "): " + (why ? why : "unknown error");
            return false;
        }
        bool all = true;
        const auto get = [&](auto& fn, const char* name) {
            fn = reinterpret_cast<std::remove_reference_t<decltype(fn)>>(dlsym(h, name));
            all = all && fn != nullptr;
        };
        get(api_version, "psd_api_version");
        get(variant, "psd_variant");
        get(build, "psd_build");
        get(models, "psd_models");
        get(create, "psd_create");
        get(destroy, "psd_destroy");
        get(process, "psd_process");
        get(key_fingerprint, "psd_key_fingerprint");
        get(set_terms, "psd_set_terms");
        get(set_columns, "psd_set_columns");
        get(set_sensitivity, "psd_set_sensitivity");
        get(alloc, "psd_alloc");
        get(free_buffer, "psd_free");
        if (!all || api_version() != PSEUDALIS_ENGINE_API_VERSION)
        {
            error = "the engine library " + path + " is not an engine of this version (interface " +
                    std::to_string(PSEUDALIS_ENGINE_API_VERSION) + " expected)";
            create = nullptr;
            return false;
        }
        path_ = path;
        return true;
#endif
    }

    engine_client::engine_client(const std::shared_ptr<engine_library>& lib, const std::string& key,
                                 const json& options, std::string& error)
        : lib_(lib)
    {
        if (!lib_ || !lib_->loaded())
        {
            error = "no engine library";
            return;
        }
        psd_buffer err = { nullptr, 0 };
        e_ = lib_->create(key.data(), key.size(), options.dump().c_str(), &err);
        if (!e_) error = err.data ? std::string(err.data, err.size) : "the engine cannot start";
        lib_->free_buffer(&err);
    }

    engine_client::~engine_client()
    {
        if (e_) lib_->destroy(e_);
    }

    bool engine_client::process(const json& request, const std::string& data, json& result, std::string& output,
                                const std::function<std::string(const picture_request&)>& pictures,
                                std::string& error,
                                const std::function<std::vector<std::string>(const std::string&)>& lookup) const
    {
        if (!e_)
        {
            error = "no engine";
            return false;
        }
        callback_context c = { &pictures, &lookup, lib_.get() };
        psd_buffer r = { nullptr, 0 }, o = { nullptr, 0 }, err = { nullptr, 0 };
        const auto clock_now = []() {
            return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
        };
        const double started = clock_now();
        ++active_;
        const int ok = lib_->process(e_, request.dump().c_str(), data.data(), data.size(),
                                     pictures ? on_picture : nullptr, lookup ? on_lookup : nullptr, &c, &r, &o, &err);
        --active_;
        {
            // Le débit : les octets lus et écrits par cet appel, à l'instant où il se termine.
            const double t = clock_now();
            std::lock_guard<std::mutex> lock(speed_m_);
            window_.emplace_back(started, t, static_cast<unsigned long long>(data.size()),
                ok == 1 ? static_cast<unsigned long long>(o.size) : 0ull);
            while (!window_.empty() && std::get<1>(window_.front()) < t - 5) window_.pop_front();
        }
        if (ok == 1)
        {
            result = json::parse_or_null(std::string(r.data ? r.data : "", r.size));
            output.assign(o.data ? o.data : "", o.size);
        }
        else
        {
            error = err.data ? std::string(err.data, err.size) : "the engine failed";
        }
        lib_->free_buffer(&r);
        lib_->free_buffer(&o);
        lib_->free_buffer(&err);
        return ok == 1;
    }

    std::string engine_client::key_fingerprint() const
    {
        if (!e_) return std::string();
        psd_buffer b = { nullptr, 0 };
        std::string out;
        if (lib_->key_fingerprint(e_, &b) == 1 && b.data) out.assign(b.data, b.size);
        lib_->free_buffer(&b);
        return out;
    }

    bool engine_client::set_terms(const json& terms, std::string& error) const
    {
        if (!e_ || !lib_->set_terms)
        {
            error = "no engine";
            return false;
        }
        const std::string text = terms.dump();
        psd_buffer err = { nullptr, 0 };
        const int ok = lib_->set_terms(e_, text.data(), text.size(), &err);
        if (ok != 1) error = err.data ? std::string(err.data, err.size) : std::string("the terms were refused");
        lib_->free_buffer(&err);
        return ok == 1;
    }

    bool engine_client::set_columns(const json& columns, std::string& error) const
    {
        if (!e_ || !lib_->set_columns)
        {
            error = "no engine";
            return false;
        }
        const std::string text = columns.dump();
        psd_buffer err = { nullptr, 0 };
        const int ok = lib_->set_columns(e_, text.data(), text.size(), &err);
        if (ok != 1) error = err.data ? std::string(err.data, err.size) : std::string("the columns were refused");
        lib_->free_buffer(&err);
        return ok == 1;
    }

    bool engine_client::set_sensitivity(int level, std::string& error) const
    {
        if (!e_ || !lib_->set_sensitivity)
        {
            error = "no engine";
            return false;
        }
        psd_buffer err = { nullptr, 0 };
        const int ok = lib_->set_sensitivity(e_, level, &err);
        if (ok != 1) error = err.data ? std::string(err.data, err.size) : std::string("the level was refused");
        lib_->free_buffer(&err);
        return ok == 1;
    }

    std::string engine_client::variant() const
    {
        return lib_ && lib_->variant ? lib_->variant() : std::string();
    }

    std::string engine_client::build() const
    {
        const char* b = lib_ && lib_->build ? lib_->build() : nullptr;
        return b ? b : std::string();
    }

    json engine_client::models() const
    {
        psd_buffer b = { nullptr, 0 };
        json j;
        if (lib_ && lib_->models && lib_->models(&b) == 1 && b.data)
            j = json::parse_or_null(std::string(b.data, b.size));
        if (lib_ && b.data) lib_->free_buffer(&b);
        return j;
    }

    json engine_client::speed() const
    {
        const double t = std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
        unsigned long long read = 0, written = 0;
        double first = t;
        {
            std::lock_guard<std::mutex> lock(speed_m_);
            for (const auto& e : window_)
            {
                if (std::get<1>(e) < t - 5) continue;
                read += std::get<2>(e);
                written += std::get<3>(e);
                first = std::min(first, std::get<0>(e));
            }
        }
        const double span = std::max(0.05, t - first);
        json j = json::object();
        j["read_bytes_per_second"] = static_cast<double>(read) / span;
        j["written_bytes_per_second"] = static_cast<double>(written) / span;
        j["active"] = active_.load();
        return j;
    }
}
