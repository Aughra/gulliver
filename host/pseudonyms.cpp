// Copyright (C) 2026 Cydral Technology (cydraltechnology@gmail.com)
// License: Boost Software License   See LICENSE.txt for the full license.
#include <httplib.h>

#include "pseudonyms.h"

#include <algorithm>
#include <cstdlib>
#include <memory>
#include <thread>

#include "../common/log.h"
#include "../common/platform.h"
#include "certificates.h"   // wipe_secret
#include "crypto.h"

namespace gulliver
{

    namespace
    {
        // Le faux Pseudalis des tests (direct_for_tests), pris par les clients sans accès direct à eux.
        std::mutex test_direct_m;
        pseudalis_client::direct_access test_direct;

        // La raison de ne pas joindre Pseudalis, que la page traduit.
        const char* const pseudalis_not_open = "Pseudalis is not opened in this service";

        // Si le point de code cp compte comme un caractère de mot : une lettre, un chiffre ou '_'.
        bool word_code_point(uint32_t cp)
        {
            if (cp < 0x80) return (cp >= '0' && cp <= '9') || (cp >= 'a' && cp <= 'z') || (cp >= 'A' && cp <= 'Z')
                || cp == '_';
            // La ponctuation, les espaces et les symboles du Latin-1, de la ponctuation générale et du CJK.
            if (cp < 0xC0 || cp == 0xD7 || cp == 0xF7) return false;
            if (cp >= 0x2000 && cp <= 0x2BFF) return false;
            if (cp >= 0x3000 && cp <= 0x303F) return false;
            if (cp >= 0xFE30 && cp <= 0xFE4F) return false;
            if (cp >= 0xFF00 && cp <= 0xFF0F) return false;
            return true;
        }

        // Le point de code qui commence en s[i], avec sa longueur dans n ; U+FFFD pour une séquence invalide.
        uint32_t code_point_at(const std::string& s, size_t i, size_t& n)
        {
            const unsigned char c = static_cast<unsigned char>(s[i]);
            n = 1;
            if (c < 0x80) return c;
            size_t len = c >= 0xF0 ? 4 : c >= 0xE0 ? 3 : c >= 0xC0 ? 2 : 0;
            if (len == 0 || i + len > s.size()) return 0xFFFD;
            uint32_t cp = c & (0x7F >> len);
            for (size_t k = 1; k < len; ++k)
            {
                const unsigned char d = static_cast<unsigned char>(s[i + k]);
                if ((d & 0xC0) != 0x80) return 0xFFFD;
                cp = (cp << 6) | (d & 0x3F);
            }
            n = len;
            return cp;
        }

        // Le dernier point de code de s, 0 quand s est vide.
        uint32_t last_code_point(const std::string& s)
        {
            if (s.empty()) return 0;
            size_t i = s.size() - 1;
            while (i > 0 && (static_cast<unsigned char>(s[i]) & 0xC0) == 0x80 && s.size() - i < 4) --i;
            size_t n = 0;
            const uint32_t cp = code_point_at(s, i, n);
            return i + n == s.size() ? cp : 0xFFFD;
        }

        bool begins_with_word(const std::string& token)
        {
            size_t n = 0;
            return !token.empty() && word_code_point(code_point_at(token, 0, n));
        }

        bool ends_with_word(const std::string& token)
        {
            return word_code_point(last_code_point(token));
        }

        // Les mots d'un texte séparés par des espaces.
        std::vector<std::string> words_of(const std::string& text)
        {
            std::vector<std::string> words;
            size_t i = 0;
            while (i < text.size())
            {
                const size_t b = text.find_first_not_of(' ', i);
                if (b == std::string::npos) break;
                const size_t e = std::min(text.find(' ', b), text.size());
                words.push_back(text.substr(b, e - b));
                i = e;
            }
            return words;
        }

        // Le texte d'une étiquette [[TYPE:body#CHECK]], vide quand token n'est pas une étiquette.
        std::string tag_body(const std::string& token)
        {
            if (token.size() < 8 || token.compare(0, 2, "[[") != 0 || token.compare(token.size() - 2, 2, "]]") != 0)
                return std::string();
            const size_t colon = token.find(':');
            const size_t hash = token.rfind('#');
            if (colon == std::string::npos || hash == std::string::npos || hash <= colon + 1) return std::string();
            return token.substr(colon + 1, hash - colon - 1);
        }

    }

    // ----------------------------------------------------------------------------------------

    namespace
    {
        // Arrête un client depuis un thread à lui, ou sur place quand le système refuse le thread.
        void stop_client(const std::shared_ptr<httplib::Client>& c)
        {
            try
            {
                std::thread([c]() { c->stop(); }).detach();
            }
            catch (const std::exception&)
            {
                c->stop();
            }
        }
    }

    void cancellable::cancel()
    {
        cancelled_ = true;
        std::shared_ptr<httplib::Client> c;
        {
            std::lock_guard<std::mutex> lock(m_);
            c = client_;
        }
        if (c) stop_client(c);
    }

    void cancellable::hold(const std::shared_ptr<httplib::Client>& c)
    {
        {
            std::lock_guard<std::mutex> lock(m_);
            client_ = c;
        }
        // Soit cancel() trouve le client, soit le client trouve le drapeau.
        if (cancelled_) stop_client(c);
    }

    void cancellable::release()
    {
        std::lock_guard<std::mutex> lock(m_);
        client_.reset();
    }

    // ----------------------------------------------------------------------------------------

    void pseudalis_client::direct_for_tests(direct_access d)
    {
        std::lock_guard<std::mutex> lock(test_direct_m);
        test_direct = std::move(d);
    }

    void pseudalis_client::set_direct(direct_access d)
    {
        std::lock_guard<std::mutex> lock(m_);
        direct_ = std::move(d);
    }

    bool pseudalis_client::direct(direct_access& d)
    {
        {
            std::lock_guard<std::mutex> lock(m_);
            d = direct_;
        }
        if (!d.available)
        {
            std::lock_guard<std::mutex> lock(test_direct_m);
            d = test_direct;
        }
        return d.available && d.anonymize && d.available();
    }

    json pseudalis_client::status()
    {
        direct_access d;
        const bool inside = direct(d);
        json j = json::object();
        j["found"] = inside;
        j["inside"] = inside;
        j["port"] = 0LL;
        j["reason"] = inside ? std::string() : std::string(pseudalis_not_open);
        j["code"] = inside ? std::string() : std::string("not_open");
        return j;
    }

    bool pseudalis_client::protect(const std::string& text, bool tags, cancellable* cancel, std::string& out,
        std::vector<std::pair<std::string, std::string>>& values, std::string& error)
    {
        // Des pseudonymes seuls, sans étiquettes (fork pour macOS, Pseudalis 3.1.0) : tags est toujours faux ici.
        (void)tags;
        values.clear();
        direct_access d;
        if (!direct(d))
        {
            error = std::string("the pseudonymization is unavailable: ") + pseudalis_not_open;
            return false;
        }
        /*
            La clé de séance de Pseudalis (fork pour macOS) : une même valeur garde le même
            pseudonyme d'un texte à l'autre tant que Pseudalis tourne, et la réponse donne la valeur
            de chaque pseudonyme écrit, en un seul appel.  L'original demandait ces valeurs par un
            second appel à /v1/text/restore, que les pseudonymes sans retour de Pseudalis 3.0.0 ne
            permettent plus.
        */
        std::string text_answer;
        if (!d.anonymize(text, cancel, text_answer, error)) return false;
        const json answer = json::parse_or_null(text_answer);
        out = answer["text"].as_string();
        if (!answer["values"].is_array())
        {
            // Sans les valeurs, les pseudonymes ne reviendraient pas, et une réponse les montrerait : le texte ne part pas.
            out.clear();
            error = "the pseudonymization is unavailable: Pseudalis gave no values for its pseudonyms";
            return false;
        }
        for (const json& v : answer["values"].elements())
        {
            const std::string substitute = v["substitute"].as_string(), value = v["value"].as_string();
            if (!substitute.empty() && !value.empty() && substitute != value
                && out.find(substitute) != std::string::npos)
                values.emplace_back(substitute, value);
        }
        return true;
    }

    // ----------------------------------------------------------------------------------------

    pseudonym_memory::pseudonym_memory() {}

    pseudonym_memory::pseudonym_memory(const limits& l) : limits_(l) {}

    pseudonym_memory::~pseudonym_memory()
    {
        clear();
    }

    int64_t pseudonym_memory::now() const
    {
        return time_for_tests_ ? time_for_tests_ : now_unix();
    }

    void pseudonym_memory::set_time_for_tests(int64_t t)
    {
        std::lock_guard<std::mutex> lock(m_);
        time_for_tests_ = t;
    }

    void pseudonym_memory::drop_text(std::map<std::string, text_entry>::iterator it)
    {
        text_bytes_ -= it->second.bytes;
        text_lru_.erase(it->second.lru);
        texts_.erase(it);
    }

    void pseudonym_memory::drop_value(std::map<std::string, value_entry>::iterator it)
    {
        value_bytes_ -= it->second.bytes;
        value_lru_.erase(it->second.lru);
        wipe_secret(it->second.value);
        values_.erase(it);
    }

    void pseudonym_memory::trim()
    {
        const int64_t t = now();
        while (!text_lru_.empty())
        {
            auto it = texts_.find(text_lru_.back());
            if (texts_.size() <= limits_.texts && text_bytes_ <= limits_.text_bytes
                && t - it->second.used < limits_.max_idle)
                break;
            drop_text(it);
        }
        while (!value_lru_.empty())
        {
            auto it = values_.find(value_lru_.back());
            if (values_.size() <= limits_.values && value_bytes_ <= limits_.value_bytes
                && t - it->second.used < limits_.max_idle)
                break;
            drop_value(it);
        }
    }

    bool pseudonym_memory::protect(const std::string& text, bool tags, pseudalis_client& client,
        cancellable* cancel, std::string& out, std::map<std::string, std::string>& values, std::string& error)
    {
        const std::string key = sha256_hex(std::string(tags ? "1" : "0") + text);
        {
            std::lock_guard<std::mutex> lock(m_);
            trim();
            auto it = texts_.find(key);
            if (it != texts_.end())
            {
                // Un texte dont toutes les valeurs restent : celles des autres ont été oubliées depuis.
                bool whole = true;
                for (const std::string& token : it->second.tokens) whole = whole && values_.count(token) > 0;
                if (whole)
                {
                    const int64_t t = now();
                    it->second.used = t;
                    text_lru_.splice(text_lru_.begin(), text_lru_, it->second.lru);
                    for (const std::string& token : it->second.tokens)
                    {
                        value_entry& v = values_[token];
                        v.used = t;
                        value_lru_.splice(value_lru_.begin(), value_lru_, v.lru);
                        values[token] = v.value;
                    }
                    out = it->second.out;
                    return true;
                }
                drop_text(it);
            }
        }
        std::vector<std::pair<std::string, std::string>> found;
        if (!client.protect(text, tags, cancel, out, found, error)) return false;
        std::lock_guard<std::mutex> lock(m_);
        const int64_t t = now();
        text_entry entry;
        entry.out = out;
        entry.used = t;
        entry.bytes = key.size() + out.size();
        for (auto& f : found)
        {
            values[f.first] = f.second;
            entry.tokens.push_back(f.first);
            entry.bytes += f.first.size();
            auto v = values_.find(f.first);
            if (v == values_.end())
            {
                value_entry ve;
                ve.value = f.second;
                ve.bytes = f.first.size() + f.second.size();
                value_lru_.push_front(f.first);
                ve.lru = value_lru_.begin();
                ve.used = t;
                value_bytes_ += ve.bytes;
                values_.emplace(f.first, std::move(ve));
            }
            else
            {
                if (v->second.value != f.second)
                {
                    value_bytes_ = value_bytes_ - v->second.bytes + f.first.size() + f.second.size();
                    wipe_secret(v->second.value);
                    v->second.value = f.second;
                    v->second.bytes = f.first.size() + f.second.size();
                }
                v->second.used = t;
                value_lru_.splice(value_lru_.begin(), value_lru_, v->second.lru);
            }
            wipe_secret(f.second);
        }
        // Un texte plus grand que la mémoire elle-même est protégé à chacun de ses envois.
        if (entry.bytes <= limits_.text_bytes)
        {
            auto old = texts_.find(key);
            if (old != texts_.end()) drop_text(old);
            text_lru_.push_front(key);
            entry.lru = text_lru_.begin();
            text_bytes_ += entry.bytes;
            texts_.emplace(key, std::move(entry));
        }
        trim();
        return true;
    }

    void pseudonym_memory::clear()
    {
        std::lock_guard<std::mutex> lock(m_);
        for (auto& v : values_) wipe_secret(v.second.value);
        values_.clear();
        value_lru_.clear();
        value_bytes_ = 0;
        texts_.clear();
        text_lru_.clear();
        text_bytes_ = 0;
    }

    json pseudonym_memory::stats()
    {
        std::lock_guard<std::mutex> lock(m_);
        trim();
        json j = json::object();
        j["texts"] = static_cast<long long>(texts_.size());
        j["values"] = static_cast<long long>(values_.size());
        j["bytes"] = static_cast<long long>(text_bytes_ + value_bytes_);
        return j;
    }

    // ----------------------------------------------------------------------------------------

    stream_restorer::stream_restorer(const std::map<std::string, std::string>& values) : by_byte_(256)
    {
        for (const auto& kv : values)
        {
            // Un substitut d'un octet remplacerait des lettres : sa valeur reste à l'écart.
            if (kv.first.size() >= 2 && kv.first != kv.second) add(kv.first, kv.second, true);
            const std::string body = tag_body(kv.first);
            if (body.size() >= 4 && body != kv.second) add(body, kv.second, true);
        }
        // Les mots des substituts de plusieurs mots, chacun avec le mot de sa valeur.
        for (const auto& kv : values)
        {
            const std::string body = tag_body(kv.first);
            const std::vector<std::string> from = words_of(body.empty() ? kv.first : body);
            const std::vector<std::string> to = words_of(kv.second);
            if (from.size() < 2 || from.size() != to.size()) continue;
            for (size_t i = 0; i < from.size(); ++i)
                if (from[i].size() >= 4 && from[i] != to[i]) add(from[i], to[i], false);
        }
        for (size_t i = 0; i < tokens_.size(); ++i)
            if (!ambiguous_[i]) by_byte_[static_cast<unsigned char>(tokens_[i].first[0])].push_back(i);
        for (auto& list : by_byte_)
            std::stable_sort(list.begin(), list.end(),
                [this](size_t a, size_t b) { return tokens_[a].first.size() > tokens_[b].first.size(); });
    }

    stream_restorer::~stream_restorer()
    {
        for (auto& t : tokens_) wipe_secret(t.second);
        wipe_secret(pending_);
        wipe_secret(tail_);
    }

    void stream_restorer::add(const std::string& token, const std::string& value, bool whole)
    {
        auto it = index_.find(token);
        if (it == index_.end())
        {
            index_[token] = tokens_.size();
            tokens_.emplace_back(token, value);
            ambiguous_.push_back(false);
            whole_.push_back(whole);
            return;
        }
        // Un substitut entier garde sa valeur ; un mot qui représente deux valeurs n'en représente aucune.
        const size_t i = it->second;
        if (whole_[i] || tokens_[i].second == value) return;
        ambiguous_[i] = true;
    }

    std::string stream_restorer::feed(const std::string& chunk)
    {
        pending_ += chunk;
        return run(false);
    }

    std::string stream_restorer::finish()
    {
        std::string out = run(true);
        pending_.clear();
        return out;
    }

    std::string stream_restorer::run(bool end)
    {
        std::string out;
        size_t i = 0;
        const size_t n = pending_.size();
        while (i < n)
        {
            const auto& candidates = by_byte_[static_cast<unsigned char>(pending_[i])];
            bool matched = false, wait = false;
            if (!candidates.empty())
            {
                const bool word_before = word_code_point(last_code_point(tail_));
                for (size_t c : candidates)
                {
                    const std::string& token = tokens_[c].first;
                    if (word_before && begins_with_word(token)) continue;
                    const size_t left = n - i;
                    if (left < token.size())
                    {
                        // Le début d'un substitut plus long, que le morceau suivant peut compléter.
                        if (!end && token.compare(0, left, pending_, i, left) == 0)
                        {
                            wait = true;
                            break;
                        }
                        continue;
                    }
                    if (pending_.compare(i, token.size(), token) != 0) continue;
                    if (ends_with_word(token))
                    {
                        if (i + token.size() == n && !end)
                        {
                            // Le caractère qui suit dit si le mot finit là.
                            wait = true;
                            break;
                        }
                        size_t len = 0;
                        if (i + token.size() < n && word_code_point(code_point_at(pending_, i + token.size(), len)))
                            continue;
                    }
                    out += tokens_[c].second;
                    tail_ = token.substr(token.size() >= 4 ? token.size() - 4 : 0);
                    i += token.size();
                    matched = true;
                    break;
                }
            }
            if (wait) break;
            if (matched) continue;
            out += pending_[i];
            tail_ += pending_[i];
            if (tail_.size() > 8) tail_.erase(0, tail_.size() - 4);
            ++i;
        }
        pending_.erase(0, i);
        return out;
    }

}
