// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.
#ifndef PSEUDALIS_TESTS_EMPREINTE_H_
#define PSEUDALIS_TESTS_EMPREINTE_H_

/*
    L'empreinte d'une suite de résultats (fusion, phase 3, étape 3.2) : un SHA-256 de chaque résultat, précédé de
    son nom et de sa longueur, dans l'ordre où le test les donne.  Les tests qui comparaient Pseudalis à dlib, une
    entrée à la fois, gardent l'empreinte des résultats de dlib sur les mêmes entrées, relevée une fois pour toutes
    (le même test compilé contre dlib, hors du dépôt) : une seule différence d'un octet change l'empreinte, et le
    test n'a plus besoin de dlib.
*/

#include <CommonCrypto/CommonDigest.h>

#include <cstdint>
#include <cstdio>
#include <string>
#include <string_view>
#include <type_traits>

namespace pseudalis_tests
{
    class empreinte
    {
    public:
        empreinte() { CC_SHA256_Init(&c_); }

        void add(std::string_view what, const void* data, std::size_t n)
        {
            word(what.size());
            CC_SHA256_Update(&c_, what.data(), static_cast<CC_LONG>(what.size()));
            word(n);
            const unsigned char* p = static_cast<const unsigned char*>(data);
            // CC_LONG compte sur 32 bits : les gros résultats passent par morceaux.
            while (n)
            {
                const std::size_t k = n > (1u << 30) ? (1u << 30) : n;
                CC_SHA256_Update(&c_, p, static_cast<CC_LONG>(k));
                p += k;
                n -= k;
            }
            ++count_;
        }

        void add(std::string_view what, std::string_view s) { add(what, s.data(), s.size()); }

        // Un nombre, entier ou flottant, par ses octets (petit-boutiste sur le Mac) : un flottant au bit près.
        template <typename T, typename = std::enable_if_t<std::is_arithmetic_v<T>>>
        void number(std::string_view what, T v)
        {
            add(what, &v, sizeof(v));
        }

        long count() const { return count_; }

        // L'empreinte en hexadécimal ; l'objet ne sert plus après.
        std::string hex()
        {
            unsigned char d[CC_SHA256_DIGEST_LENGTH];
            CC_SHA256_Final(d, &c_);
            std::string out;
            char b[3];
            for (unsigned char x : d)
            {
                std::snprintf(b, sizeof(b), "%02x", x);
                out += b;
            }
            return out;
        }

    private:
        void word(std::uint64_t n) { CC_SHA256_Update(&c_, &n, sizeof(n)); }

        CC_SHA256_CTX c_;
        long count_ = 0;
    };
}

#endif // PSEUDALIS_TESTS_EMPREINTE_H_
