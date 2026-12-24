// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.
#ifndef GULLIVER_TEXT_SAFE_H_
#define GULLIVER_TEXT_SAFE_H_

#include <cstdio>
#include <string>

#include "json.h"

/*
    Deux protections du texte, d'après une idée de l'original (Albireo 1.1.9) :
      - log_text() garde un message du journal sur une ligne : un texte venu d'ailleurs ne peut pas y imiter une autre
        ligne, ni en renverser la lecture ;
      - without_nul() remplace le caractère nul d'un texte rendu, que le service refuserait quand il lui revient.
*/
namespace gulliver
{
    inline std::string log_text(const std::string& s)
    {
        std::string out;
        out.reserve(s.size());
        const unsigned char* p = reinterpret_cast<const unsigned char*>(s.data());
        char code[8];
        for (size_t i = 0; i < s.size();)
        {
            const unsigned char c = p[i];
            const size_t len = json::utf8_sequence_length(p + i, s.size() - i);
            unsigned cp = c;
            if (len == 2) cp = (c & 0x1Fu) << 6 | (p[i + 1] & 0x3Fu);
            else if (len == 3) cp = (c & 0x0Fu) << 12 | (p[i + 1] & 0x3Fu) << 6 | (p[i + 2] & 0x3Fu);
            code[0] = '\0';
            if (c == '\n') std::snprintf(code, sizeof code, "\\n");
            else if (c == '\r') std::snprintf(code, sizeof code, "\\r");
            else if (len == 0 || (c < 0x20 && c != '\t') || c == 0x7F) std::snprintf(code, sizeof code, "\\x%02X", unsigned(c));
            else if ((len == 2 && cp < 0xA0) || cp == 0x061C || cp == 0x200E || cp == 0x200F || (cp >= 0x2028 && cp <= 0x202E)
                     || (cp >= 0x2066 && cp <= 0x2069))
                std::snprintf(code, sizeof code, "\\u%04X", cp);
            if (code[0]) out += code;
            else out.append(s, i, len);
            i += len ? len : 1;
        }
        return out;
    }

    inline std::string without_nul(std::string s)
    {
        for (size_t at = 0; (at = s.find('\0', at)) != std::string::npos; at += 3) s.replace(at, 1, "\xEF\xBF\xBD");
        return s;
    }
}

#endif // GULLIVER_TEXT_SAFE_H_
