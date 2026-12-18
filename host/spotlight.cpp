// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.
#include "spotlight.h"

#include <array>
#include <string_view>

namespace gulliver
{
    namespace
    {
        bool word_char(char c)
        {
            // \b de JavaScript sans le drapeau u : seuls les caractères ASCII [A-Za-z0-9_] sont des lettres de mot.
            return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
        }

        char lower(char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; }

        // Le nom de balise protégé qui commence à text[i] et s'arrête en fin de mot, comme
        // /(excerpts?|document|tool_result)\b/i.
        bool tag_at(const std::string& text, size_t i)
        {
            static constexpr std::array<std::string_view, 4> names = { "excerpts", "excerpt", "document", "tool_result" };
            for (std::string_view n : names)
            {
                if (i + n.size() > text.size()) continue;
                bool same = true;
                for (size_t k = 0; k < n.size() && same; ++k) same = lower(text[i + k]) == n[k];
                if (same && (i + n.size() == text.size() || !word_char(text[i + n.size()]))) return true;
            }
            return false;
        }
    }

    std::string as_data(const std::string& text)
    {
        std::string out;
        out.reserve(text.size());
        for (size_t i = 0; i < text.size(); ++i)
        {
            if (text[i] == '<')
            {
                const size_t name = i + 1 < text.size() && text[i + 1] == '/' ? i + 2 : i + 1;
                if (tag_at(text, name)) { out += "&lt;"; continue; }
            }
            out += text[i];
        }
        return out;
    }

    std::string as_attr(const std::string& value)
    {
        std::string out;
        out.reserve(value.size());
        for (char c : value)
        {
            switch (c)
            {
                case '<': out += "&lt;"; break;
                case '>': out += "&gt;"; break;
                case '"': out += "&quot;"; break;
                case '&': out += "&amp;"; break;
                default: out += c;
            }
        }
        return out;
    }

    std::string excerpts_block(const std::vector<block_excerpt>& excerpts)
    {
        if (excerpts.empty()) return std::string();
        std::string out = "<excerpts>\n";
        for (size_t i = 0; i < excerpts.size(); ++i)
        {
            const block_excerpt& x = excerpts[i];
            if (i) out += '\n';
            if (x.image) out += "<excerpt image=\"" + as_attr(x.name) + "\"";
            else
            {
                out += "<excerpt document=\"" + as_attr(x.name) + "\"";
                if (!x.where.empty()) out += " location=\"" + as_attr(x.where) + "\"";
            }
            out += ">\n" + as_data(x.text) + "\n</excerpt>";
        }
        return out + "\n</excerpts>";
    }
}
