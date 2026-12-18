// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.

/*
    Les petits outils du moteur (phase 2 de la fusion, étape 2.1), sur des entrées tirées au hasard : SHA-256, HMAC,
    HKDF, PBKDF2 et AES (CommonCrypto), FF1 et le chiffrement des adresses IP (sur cet AES), CRC-32 (zlib de macOS),
    décodage base64 (réécrit).  Jusqu'à Pseudalis 4.0.7, chaque résultat était comparé à celui de dlib ; depuis la
    phase 3 (étape 3.2), le test garde l'empreinte des résultats de dlib sur les mêmes entrées (tests/empreinte.h),
    relevée par ce test compilé contre dlib : identique octet pour octet, ou l'empreinte change.

        test_pseudalis_outils [graine]   une autre graine donne l'empreinte de ses entrées, sans la comparer
*/

#include <algorithm>
#include <array>
#include <cstdio>
#include <random>
#include <sstream>
#include <string>
#include <vector>

#include "../engine/base/base64.h"
#include "../engine/base/crc32.h"
#include "../engine/crypto.h"
#include "empreinte.h"

namespace
{
    std::mt19937_64 rng;
    pseudalis_tests::empreinte results;
    long failures = 0;

    // Un contrôle propre au moteur (aller et retour), sans référence.
    void check(bool same, const char* what, long i)
    {
        if (!same && failures++ < 20) std::fprintf(stderr, "ECHEC %s (cas %ld)\n", what, i);
    }

    template <typename A>
    void keep(const char* what, const A& a)
    {
        results.add(what, a.data(), a.size() * sizeof(a[0]));
    }

    // L'empreinte des résultats de dlib pour la graine 20261202 (Pseudalis 4.0.7, dlib du dépôt).
    const char* const reference = "c204ea32012fb5fc015f70ae39bcad2179a026ebd9ef1183d28d08e8bc8a1fc2";

    std::string bytes(std::size_t n)
    {
        std::string s(n, '\0');
        for (char& c : s) c = static_cast<char>(rng() & 0xFF);
        return s;
    }

    std::size_t below(std::size_t n) { return static_cast<std::size_t>(rng() % n); }

    // Le résultat d'un appel, ou le texte de son erreur.
    template <typename F>
    std::string outcome(F f)
    {
        try { return "ok:" + f(); }
        catch (std::exception& e) { return std::string("erreur:") + e.what(); }
    }

    // Le base64 qu'écrit dlib (alphabet standard, '=' de bourrage, une fin de ligne LF toutes les 19 fois 4 caractères).
    std::string base64_encode_like_dlib(const std::string& data)
    {
        static const char t[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
        std::string out;
        int groups = 0;
        for (std::size_t i = 0; i < data.size(); i += 3)
        {
            if (groups == 19)
            {
                out += '\n';
                groups = 0;
            }
            ++groups;
            const unsigned char a = static_cast<unsigned char>(data[i]);
            const unsigned char b = i + 1 < data.size() ? static_cast<unsigned char>(data[i + 1]) : 0;
            const unsigned char c = i + 2 < data.size() ? static_cast<unsigned char>(data[i + 2]) : 0;
            out += t[a >> 2];
            out += t[((a & 3) << 4) | (b >> 4)];
            out += i + 1 < data.size() ? t[((b & 15) << 2) | (c >> 6)] : '=';
            out += i + 2 < data.size() ? t[c & 63] : '=';
        }
        return out;
    }
}

int main(int argc, char** argv)
{
    const bool default_seed = argc < 2;
    rng.seed(default_seed ? 20261202 : std::stoull(argv[1]));

    // SHA-256 : d'un coup, puis par morceaux, puis un gros texte.
    for (long i = 0; i < 3000; ++i)
    {
        const std::string m = bytes(below(i < 2900 ? 300 : 200000));
        keep("sha256", psd::sha256_digest(m));
        psd::sha256 a;
        for (std::size_t p = 0; p < m.size();)
        {
            const std::size_t n = std::min(m.size() - p, below(130));
            a.update(m.data() + p, n);
            p += n;
        }
        keep("sha256 par morceaux", a.finalize());
        // Après finalize(), l'objet repart de zéro.
        a.update(m);
        keep("sha256 après finalize", a.finalize());
    }

    // HMAC : clés de 0 à 150 octets (au-delà de 64, la clé est d'abord hachée), plusieurs MAC par objet.
    for (long i = 0; i < 3000; ++i)
    {
        const std::string k = bytes(below(151)), m = bytes(below(400));
        keep("hmac", psd::hmac_sha256_digest(k, m));
        psd::hmac_sha256 a(k);
        for (int round = 0; round < 3; ++round)
        {
            const std::string part = bytes(below(100));
            a.update(part);
            keep("hmac répété", a.finalize());
        }
        psd::hmac_sha256 c = a;
        c.update(m);
        keep("hmac copié", c.finalize());
    }

    // HKDF, sel vide compris, longueurs jusqu'au refus.
    for (long i = 0; i < 2000; ++i)
    {
        const std::string ikm = bytes(below(80)), salt = i % 5 == 0 ? std::string() : bytes(below(60)),
            info = bytes(below(60));
        const std::size_t length = i == 0 ? 255 * 32 + 1 : 1 + below(300);
        results.add("hkdf", outcome([&] { return psd::hkdf_sha256(ikm, salt, info, length); }));
    }

    // PBKDF2, refus compris (zéro tour, longueur nulle).
    for (long i = 0; i < 400; ++i)
    {
        const std::string password = bytes(below(100)), salt = bytes(below(40));
        const unsigned long iterations = i == 0 ? 0 : i == 1 ? 2000 : 1 + below(40);
        const std::size_t length = i == 2 ? 0 : 1 + below(100);
        results.add("pbkdf2", outcome([&] { return psd::pbkdf2_hmac_sha256(password, salt, iterations, length); }));
    }

    // AES, clés de 16, 24 et 32 octets ; un bloc chiffré sur lui-même.
    for (long i = 0; i < 3000; ++i)
    {
        const std::string key = bytes(i % 3 == 0 ? 16 : i % 3 == 1 ? 24 : 32), block = bytes(16);
        const psd::aes_block_cipher a(key.data(), key.size());
        unsigned char x[16];
        a.encrypt_block(reinterpret_cast<const unsigned char*>(block.data()), x);
        results.add("aes", x, 16);
        a.encrypt_block(x, x);
        results.add("aes sur place", x, 16);
    }

    // FF1 : les bases du pseudonymiseur (10, 16, 26, 36, 62) et d'autres, longueurs du minimum à 40.
    const std::uint32_t radices[] = { 10, 16, 26, 36, 62, 2, 7, 1000, 65536 };
    for (long i = 0; i < 3000; ++i)
    {
        const std::uint32_t radix = radices[below(sizeof(radices) / sizeof(radices[0]))];
        const std::string key = bytes(i % 2 ? 32 : 16), tweak = bytes(below(20));
        const psd::ff1_cipher a(key.data(), key.size(), radix);
        results.number("ff1 longueur minimale", static_cast<std::uint64_t>(a.min_length()));
        const std::size_t n = a.min_length() + below(40);
        std::vector<std::uint32_t> x(n);
        for (auto& v : x) v = static_cast<std::uint32_t>(rng() % radix);
        const auto ya = a.encrypt(x, tweak);
        keep("ff1 chiffrement", ya);
        check(a.decrypt(ya, tweak) == x, "ff1 aller et retour", i);
        keep("ff1 déchiffrement", a.decrypt(x, tweak));
    }

    // Chiffrement des adresses IP qui garde les préfixes.
    for (long i = 0; i < 2000; ++i)
    {
        const std::string key = bytes(32);
        const psd::prefix_preserving_ip_cipher a(key.data(), key.size());
        const std::uint32_t v4 = static_cast<std::uint32_t>(rng());
        results.number("ip v4", a.encrypt_ipv4(v4));
        results.number("ip v4 retour", a.decrypt_ipv4(v4));
        std::array<unsigned char, 16> v6;
        for (auto& c : v6) c = static_cast<unsigned char>(rng());
        keep("ip v6", a.encrypt_ipv6(v6));
        keep("ip v6 retour", a.decrypt_ipv6(v6));
    }

    // CRC-32 : texte entier, octet par octet, vecteur.
    for (long i = 0; i < 3000; ++i)
    {
        const std::string m = bytes(below(i < 2990 ? 500 : 300000));
        results.number("crc32", psd::crc32(m).get_checksum());
        psd::crc32 a;
        for (const char c : m.substr(0, 64)) a.add(static_cast<unsigned char>(c));
        a.add(m);
        results.number("crc32 par morceaux", a.get_checksum());
        const std::vector<char> v(m.begin(), m.end());
        results.number("crc32 vecteur", psd::crc32(v).get_checksum());
    }

    // Base64 : ce qu'écrirait dlib (lignes coupées), puis du désordre (caractères hors de l'alphabet, '=' partout,
    // groupes incomplets).  L'octet 0xFF est laissé de côté : dlib le lit hors de sa table.
    const std::string noise = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/=== \r\n\t-_.!\x80\xfe";
    for (long i = 0; i < 6000; ++i)
    {
        std::string text;
        if (i % 2 == 0)
        {
            text = base64_encode_like_dlib(bytes(below(i < 5990 ? 400 : 500000)));
        }
        else
        {
            text.resize(below(60));
            for (char& c : text) c = noise[below(noise.size())];
        }
        results.add("base64", outcome([&] { return psd::base64_decode(text); }));
    }

    const long kept = results.count();
    const std::string found = results.hex();
    std::printf("test_pseudalis_outils: %ld résultats, empreinte %s\n", kept, found.c_str());
    if (failures) return 1;
    if (!default_seed) return 0;
    if (found != reference)
    {
        std::printf("test_pseudalis_outils: empreinte différente de celle de dlib (%s)\n", reference);
        return 1;
    }
    std::printf("test_pseudalis_outils: identique à dlib, 0 différence\n");
    return 0;
}
