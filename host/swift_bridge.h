// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.
#ifndef GULLIVER_HOST_SWIFT_BRIDGE_H_
#define GULLIVER_HOST_SWIFT_BRIDGE_H_

/*
    La frontière entre le C++ de Gulliver et son code Swift (Gulliver 7.39.0, qui remplace l'Objective-C++) : des
    fonctions C, que Swift exporte par @_cdecl.  Un texte entre en pointeur et longueur d'octets UTF-8 ; un texte
    sort dans un tampon pris par malloc côté Swift, avec sa longueur, que take() copie puis rend par free.  Les
    entiers sont des long (Int de Swift).
*/

#include <cstdint>
#include <cstdlib>
#include <string>
#include <vector>

namespace gulliver::swift_bridge
{
    // Le texte rendu par Swift, copié, son tampon libéré ; vide pour un pointeur nul.
    inline std::string take(char* data, long size)
    {
        std::string s;
        if (data)
        {
            s.assign(data, static_cast<size_t>(size));
            std::free(data);
        }
        return s;
    }

    // Une liste de textes rendue par Swift (JS.giveList) : pour chacun, sa longueur sur 8 octets petit-boutistes, puis
    // ses octets ; le tampon est libéré.
    inline std::vector<std::string> take_list(char* data, long size)
    {
        std::vector<std::string> out;
        if (!data) return out;
        const unsigned char* p = reinterpret_cast<const unsigned char*>(data);
        size_t at = 0;
        const size_t total = static_cast<size_t>(size);
        while (at + 8 <= total)
        {
            uint64_t n = 0;
            for (int k = 7; k >= 0; --k) n = (n << 8) | p[at + static_cast<size_t>(k)];
            at += 8;
            if (n > total - at) break;
            out.emplace_back(data + at, static_cast<size_t>(n));
            at += static_cast<size_t>(n);
        }
        std::free(data);
        return out;
    }
}

#endif  // GULLIVER_HOST_SWIFT_BRIDGE_H_
