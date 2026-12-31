// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.
#include "request_book.h"

#include <algorithm>
#include <ctime>

#include "../common/engine_api.h"

namespace gulliver
{
    struct request_book::entry
    {
        long long id = 0;
        uint64_t engine = 0;
        std::string state = "active", model, origin, code, message;
        bool from_private = false;
        long long started = 0, ended = 0;
        json done;
        std::string question, thinking, answer;
        json calls = json::array(), request;
    };

    struct request_book::shelf
    {
        mutable std::mutex m;
        std::deque<std::shared_ptr<entry>> entries;     // la plus récente en tête
        long long last_id = 0;
        uint64_t revision = 0;
        double best_read = 0, best_write = 0;

        // Sous le verrou : les plus anciennes demandes finies partent ; celles en cours restent.
        void trim()
        {
            for (size_t i = entries.size(); i > 0 && entries.size() > kept; --i)
                if (entries[i - 1]->state != "active") entries.erase(entries.begin() + static_cast<long>(i - 1));
        }
    };

    namespace
    {
        // Un texte d'au plus most octets, coupé entre deux caractères.
        std::string shortened(const std::string& s, size_t most)
        {
            if (s.size() <= most) return s;
            size_t end = most;
            while (end > 0 && (static_cast<unsigned char>(s[end]) & 0xC0) == 0x80) --end;
            return s.substr(0, end) + "…";
        }

        // Ajoute à text, sans dépasser de beaucoup la longueur gardée : shortened() la coupe à la lecture.
        void append(std::string& text, const std::string& more)
        {
            if (text.size() <= request_book::longest) text += more;
        }

        // Une copie de v dont les textes tiennent dans room octets en tout, sans image ni son.
        json trimmed(const json& v, size_t& room, const std::string& key = std::string())
        {
            if (v.is_string())
            {
                const std::string& s = v.as_string();
                const bool media = s.compare(0, 5, "data:") == 0 || (key == "data" && s.size() > 1024);
                if (media)
                    return json((key == "data" ? std::string("data") : s.substr(0, std::min(s.find_first_of(";,"), size_t(64))))
                        + " (" + std::to_string(s.size()) + " octets)");
                std::string out = shortened(s, std::min(request_book::longest, room));
                room -= std::min(room, out.size());
                return json(std::move(out));
            }
            if (v.is_array())
            {
                json out = json::array();
                for (const auto& e : v.elements()) out.push_back(trimmed(e, room, key));
                return out;
            }
            if (v.is_object())
            {
                json out = json::object();
                for (const auto& kv : v.items()) out[kv.first] = trimmed(kv.second, room, kv.first);
                return out;
            }
            return v;
        }

        long long now() { return static_cast<long long>(std::time(nullptr)); }
    }

    std::string last_question(const json& request)
    {
        if (request["prompt"].is_string()) return request["prompt"].as_string();
        std::string out;
        for (const auto& m : request["messages"].elements())
        {
            if (m["role"].as_string() != "user") continue;
            const json& content = m["content"];
            if (content.is_string())
            {
                out = content.as_string();
                continue;
            }
            out.clear();
            for (const auto& part : content.elements())
            {
                if (!out.empty()) out += "\n";
                out += part["type"].as_string() == "text" ? part["text"].as_string() : std::string("[image ou son]");
            }
        }
        return out;
    }

    request_book::request_book() : shelf_(std::make_shared<shelf>()) {}

    std::shared_ptr<request_book::ticket> request_book::open(const std::string& model, const std::string& origin,
        bool from_private, const json& request)
    {
        auto e = std::make_shared<entry>();
        e->model = model;
        e->origin = origin;
        e->from_private = from_private;
        e->started = now();
        e->question = shortened(last_question(request), longest);
        size_t room = request_most;
        e->request = trimmed(request, room);
        std::lock_guard<std::mutex> lock(shelf_->m);
        e->id = ++shelf_->last_id;
        shelf_->entries.push_front(e);
        shelf_->trim();
        ++shelf_->revision;
        return std::make_shared<ticket>(shelf_, e);
    }

    request_book::ticket::~ticket()
    {
        std::lock_guard<std::mutex> lock(shelf_->m);
        if (entry_->state != "active") return;
        entry_->state = "cancelled";
        entry_->ended = now();
        ++shelf_->revision;
        shelf_->trim();
    }

    void request_book::ticket::engine_id(uint64_t id)
    {
        std::lock_guard<std::mutex> lock(shelf_->m);
        entry_->engine = id;
    }

    void request_book::ticket::event(int kind, const std::string& data)
    {
        std::lock_guard<std::mutex> lock(shelf_->m);
        if (kind == GULLIVER_EVENT_CONTENT) append(entry_->answer, data);
        else if (kind == GULLIVER_EVENT_REASONING) append(entry_->thinking, data);
        else if (kind == GULLIVER_EVENT_TOOL_CALL && entry_->calls.size() < 64)
        {
            size_t room = longest;
            entry_->calls.push_back(trimmed(json::parse_or_null(data), room));
        }
    }

    void request_book::ticket::done(const json& done)
    {
        std::lock_guard<std::mutex> lock(shelf_->m);
        if (entry_->state != "active") return;
        entry_->state = done["finish_reason"].as_string() == "cancelled" ? "cancelled" : "done";
        entry_->ended = now();
        entry_->done = done;
        const json& usage = done["usage"];
        // Les seuils des moyennes du moteur (engine.cpp) : une réponse de deux mots donne une vitesse trompeuse.
        if (usage["prompt_tokens"].as_int(0) - usage["cached_tokens"].as_int(0) >= 64)
            shelf_->best_read = std::max(shelf_->best_read, done["timings"]["prompt_per_second"].as_double(0));
        if (usage["completion_tokens"].as_int(0) >= 8)
            shelf_->best_write = std::max(shelf_->best_write, done["timings"]["generation_per_second"].as_double(0));
        ++shelf_->revision;
        shelf_->trim();
    }

    void request_book::ticket::fail(const std::string& code, const std::string& message)
    {
        std::lock_guard<std::mutex> lock(shelf_->m);
        if (entry_->state != "active") return;
        entry_->state = "error";
        entry_->ended = now();
        entry_->code = code;
        entry_->message = shortened(message, 2000);
        ++shelf_->revision;
        shelf_->trim();
    }

    namespace
    {
        template <typename entry_type>
        json numbers(const entry_type& e)
        {
            const json& usage = e.done["usage"];
            const json& timings = e.done["timings"];
            json r = json::object();
            r["id"] = e.id;
            r["state"] = e.state;
            r["t"] = e.ended ? e.ended : e.started;
            r["started"] = e.started;
            r["model"] = e.model;
            r["origin"] = e.origin;
            r["private"] = e.from_private;
            r["finish_reason"] = e.done["finish_reason"].as_string();
            r["prompt_tokens"] = usage["prompt_tokens"].as_int(0);
            r["cached_tokens"] = usage["cached_tokens"].as_int(0);
            r["generated_tokens"] = usage["completion_tokens"].as_int(0);
            for (const char* k : { "queued_ms", "prompt_ms", "generation_ms", "prompt_per_second", "generation_per_second" })
                r[k] = timings[k].as_double(0);
            return r;
        }
    }

    json request_book::list(bool texts) const
    {
        json o = json::object(), best = json::object(), out = json::array();
        std::lock_guard<std::mutex> lock(shelf_->m);
        for (const auto& e : shelf_->entries)
        {
            json r = numbers(*e);
            if (texts) r["question"] = shortened(e->question, 400);
            out.push_back(r);
        }
        best["prompt_per_second"] = shelf_->best_read;
        best["generation_per_second"] = shelf_->best_write;
        o["best"] = best;
        o["requests"] = out;
        return o;
    }

    json request_book::detail(long long id) const
    {
        std::lock_guard<std::mutex> lock(shelf_->m);
        for (const auto& e : shelf_->entries)
        {
            if (e->id != id) continue;
            json r = numbers(*e);
            r["question"] = e->question;
            r["thinking"] = shortened(e->thinking, longest);
            r["answer"] = shortened(e->answer, longest);
            r["tool_calls"] = e->calls;
            r["request"] = e->request;
            r["done"] = e->done;
            r["error_code"] = e->code;
            r["error_message"] = e->message;
            return r;
        }
        return json();
    }

    uint64_t request_book::revision() const
    {
        std::lock_guard<std::mutex> lock(shelf_->m);
        return shelf_->revision;
    }

    json request_book::of_engine(uint64_t id) const
    {
        std::lock_guard<std::mutex> lock(shelf_->m);
        for (const auto& e : shelf_->entries)
            if (e->engine == id && e->state == "active")
            {
                json o = json::object();
                o["id"] = e->id;
                o["origin"] = e->origin;
                return o;
            }
        return json();
    }
}
