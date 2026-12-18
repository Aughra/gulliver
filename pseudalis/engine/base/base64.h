// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.
#ifndef PSD_BASE64_H_
#define PSD_BASE64_H_

/*
    Le décodage base64 des modèles compilés dans le moteur (phase 2 de la fusion, étape 2.1), à la place de la classe
    base64 de dlib (dlib/base64/base64_kernel_1.cpp), dont il garde exactement les règles :

      - les caractères hors de l'alphabet (retours à la ligne, espaces...) sont sautés ;
      - '=' compte comme un caractère d'un groupe de quatre, sauf tout au début du texte ;
      - un groupe qui finit par "=" donne deux octets, par "==" un seul ;
      - un groupe incomplet à la fin est une erreur, avec le message de dlib.

    Une différence, voulue : la table de dlib a 255 cases (UCHAR_MAX), et l'octet 0xFF la lisait une case après la
    fin ; ici, il est sauté comme tout caractère hors de l'alphabet (docs/notes-pour-l-auteur.md).
*/

#include <array>
#include <string>

#include "error.h"

namespace psd
{
    class base64_decode_error : public error
    {
    public:
        explicit base64_decode_error(const std::string& message) : error(message) {}
    };

    inline std::string base64_decode(const std::string& in)
    {
        static constexpr unsigned char bad = 100;
        static const std::array<unsigned char, 256> table = []() {
            std::array<unsigned char, 256> t;
            t.fill(bad);
            const char* alphabet = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
            for (unsigned char i = 0; i < 64; ++i) t[static_cast<unsigned char>(alphabet[i])] = i;
            return t;
        }();

        std::string out;
        out.reserve(in.size() / 4 * 3);
        unsigned char group[4];
        int pos = 0;
        bool first = true;
        for (const char ch : in)
        {
            const unsigned char c = static_cast<unsigned char>(ch);
            group[pos] = c;
            if (table[c] != bad || (c == '=' && !first)) ++pos;
            first = false;
            if (pos < 4) continue;
            pos = 0;
            int size = 3;
            if (group[3] == '=') size = group[2] == '=' ? 1 : 2;
            const unsigned char a = table[group[0]], b = table[group[1]], d = table[group[2]], e = table[group[3]];
            const unsigned char bytes[3] = {
                static_cast<unsigned char>((a << 2) | (b >> 4)),
                static_cast<unsigned char>((b << 4) | (d >> 2)),
                static_cast<unsigned char>((d << 6) | e)
            };
            out.append(reinterpret_cast<const char*>(bytes), static_cast<std::size_t>(size));
        }
        if (pos != 0)
            throw base64_decode_error(std::to_string(pos) + " extra characters were found at the end of the encoded data." +
                "  This may indicate that the data stream has been truncated.");
        return out;
    }
}

#endif // PSD_BASE64_H_
