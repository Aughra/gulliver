// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.

#include "brain_json.h"

#include <optional>
#include <utility>
#include <vector>

namespace gulliver
{
    namespace
    {
        // Longueur en octets du blanc qui commence à `i`, 0 si ce n'en est pas un : les blancs d'Unicode,
        // comme \s dans l'outil d'origine (un modèle glisse volontiers une espace insécable).
        size_t blank_at(const std::string& s, size_t i)
        {
            if (i >= s.size()) return 0;
            const auto byte = [&s](size_t k) { return k < s.size() ? static_cast<unsigned char>(s[k]) : 0u; };
            const unsigned a = byte(i), b = byte(i + 1), c = byte(i + 2);
            if (a == ' ' || (a >= 0x09 && a <= 0x0D) || (a >= 0x1C && a <= 0x1F)) return 1;
            if (a == 0xC2 && (b == 0x85 || b == 0xA0)) return 2;
            if (a == 0xE1 && b == 0x9A && c == 0x80) return 3;
            if (a == 0xE2 && b == 0x80 && ((c >= 0x80 && c <= 0x8A) || c == 0xA8 || c == 0xA9 || c == 0xAF)) return 3;
            if (a == 0xE2 && b == 0x81 && c == 0x9F) return 3;
            if (a == 0xE3 && b == 0x80 && c == 0x80) return 3;
            return 0;
        }

        size_t skip_blanks(const std::string& s, size_t i)
        {
            while (const size_t n = blank_at(s, i)) i += n;
            return i;
        }

        // Le début de la réponse, pour le message d'erreur : 220 caractères, jamais coupés au milieu d'un.
        std::string beginning(const std::string& s)
        {
            size_t i = skip_blanks(s, 0), count = 0;
            const size_t start = i;
            while (i < s.size() && count < 220)
            {
                ++i;
                while (i < s.size() && (static_cast<unsigned char>(s[i]) & 0xC0) == 0x80) ++i;
                ++count;
            }
            return s.substr(start, i - start);
        }

        std::string repair(const std::string& candidate)
        {
            std::string text;
            text.reserve(candidate.size());
            for (size_t i = 0; i < candidate.size();)
            {
                const std::string three = candidate.substr(i, 3), two = candidate.substr(i, 2);
                if (three == "\xE2\x80\x9C" || three == "\xE2\x80\x9D") { text += '"'; i += 3; }
                else if (three == "\xE2\x80\x98" || three == "\xE2\x80\x99") { text += '\''; i += 3; }
                else if (two == "\xC2\xAB" || two == "\xC2\xBB") { text += '"'; i += 2; }
                else text += candidate[i++];
            }
            // La virgule en trop avant une fermeture.
            std::string out;
            out.reserve(text.size());
            for (size_t i = 0; i < text.size();)
            {
                if (text[i] == ',')
                {
                    const size_t next = skip_blanks(text, i + 1);
                    if (next < text.size() && (text[next] == '}' || text[next] == ']')) { out += text[next]; i = next + 1; continue; }
                }
                out += text[i++];
            }
            return out;
        }

        // Ferme une réponse coupée en route, en abandonnant l'élément où elle s'est arrêtée.  Les
        // crochets refermés sont ceux qui étaient ouverts à la coupure, pas à la fin du texte : ce que
        // l'élément abandonné avait ouvert part avec lui.
        std::optional<std::string> close_truncated(const std::string& text)
        {
            bool in_string = false, escape = false;
            std::string open;
            std::optional<std::pair<size_t, std::string>> cut;
            for (size_t i = 0; i < text.size(); ++i)
            {
                const char c = text[i];
                if (escape) { escape = false; continue; }
                if (c == '\\') { escape = true; continue; }
                if (c == '"') { in_string = !in_string; continue; }
                if (in_string) continue;
                if (c == '[' || c == '{') open += c == '[' ? ']' : '}';
                else if ((c == ']' || c == '}') && !open.empty()) open.pop_back();
                else if (c == ',' && open.size() == 1) cut.emplace(i, open);
            }
            if (open.empty()) return std::nullopt;
            if (cut) return text.substr(0, cut->first) + std::string(cut->second.rbegin(), cut->second.rend());
            return text + std::string(open.rbegin(), open.rend());
        }

        // Les blocs de code qui tiennent une liste ou un objet : ```json … ```.
        void fenced(const std::string& text, std::vector<std::string>& found)
        {
            const std::string fence = "```";
            size_t from = 0;
            while ((from = text.find(fence, from)) != std::string::npos)
            {
                size_t i = from + fence.size();
                if (text.compare(i, 4, "json") == 0) i += 4;
                i = skip_blanks(text, i);
                size_t next = from + 1;
                if (i < text.size() && (text[i] == '[' || text[i] == '{'))
                    for (size_t end = text.find_first_of("]}", i + 1); end != std::string::npos;
                         end = text.find_first_of("]}", end + 1))
                    {
                        const size_t after = skip_blanks(text, end + 1);
                        if (text.compare(after, fence.size(), fence) != 0) continue;
                        found.push_back(text.substr(i, end + 1 - i));
                        next = after + fence.size();
                        break;
                    }
                from = next;
            }
        }

        // La première liste ou le premier objet du texte, jusqu'à sa fermeture, ou jusqu'au bout quand
        // il n'est pas fermé (la réparation peut encore le sauver).
        void balanced(const std::string& text, char opener, char closer, std::vector<std::string>& found)
        {
            const size_t start = text.find(opener);
            if (start == std::string::npos) return;
            int depth = 0;
            bool in_string = false, escape = false;
            for (size_t i = start; i < text.size(); ++i)
            {
                const char c = text[i];
                if (escape) { escape = false; continue; }
                if (c == '\\') { escape = true; continue; }
                if (c == '"') { in_string = !in_string; continue; }
                if (in_string) continue;
                if (c == opener) ++depth;
                else if (c == closer && --depth == 0) { found.push_back(text.substr(start, i + 1 - start)); return; }
            }
            found.push_back(text.substr(start));
        }
    }

    bool extract_brain_json(const std::string& reply, brain_json_kind expect, json& out, std::string& error)
    {
        if (skip_blanks(reply, 0) == reply.size())
        {
            error = "réponse vide : la demande dépassait sans doute ce que le modèle accepte";
            return false;
        }

        std::vector<std::string> spans;
        fenced(reply, spans);
        balanced(reply, '[', ']', spans);
        balanced(reply, '{', '}', spans);

        bool read = false, matched = false;
        for (const std::string& span : spans)
        {
            json value;
            const std::string repaired = repair(span);
            bool ok = json::parse(span, value) || json::parse(repaired, value);
            if (!ok)
                if (const auto closed = close_truncated(repaired)) ok = json::parse(*closed, value);
            if (!ok) continue;
            read = true;
            if ((expect == brain_json_kind::array && !value.is_array()) ||
                (expect == brain_json_kind::object && !value.is_object())) continue;
            matched = true;
            out = std::move(value);
        }
        if (matched) return true;
        if (!read) error = "aucun JSON lisible dans la réponse, qui commence par : " + beginning(reply);
        else error = std::string("la réponse contient du JSON, mais pas ") +
                     (expect == brain_json_kind::array ? "la liste attendue" : "l'objet attendu") +
                     ". Elle commence par : " + beginning(reply);
        return false;
    }

}
