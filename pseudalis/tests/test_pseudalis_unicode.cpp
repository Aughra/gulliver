// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.

/*
    Les outils de texte de Pseudalis (common/unicode_text.h, Pseudalis 3.6.0), copie de ceux de dlib/privacy : chaque
    caractère d'Unicode passe par chaque test et chaque changement de casse, et des textes au hasard (UTF-8 valide ou
    abîmé) par le décodage, les clés des lexiques et les changements de casse des textes.  Jusqu'à Pseudalis 4.0.7,
    chaque résultat était comparé à celui de dlib ; depuis la phase 3 de la fusion (étape 3.2), le test garde
    l'empreinte des résultats de dlib sur les mêmes entrées (tests/empreinte.h), relevée par ce test compilé contre
    dlib.  Les termes et les colonnes imposés en dépendent : leurs doublons doivent se reconnaître comme avant.
*/

#include <cstdio>
#include <random>
#include <string>

#include "../common/unicode_text.h"
#include "empreinte.h"

// Pseudalis vit dans gulliver::pseudalis depuis 4.1.0 (un seul code avec Gulliver).
namespace pseudalis = gulliver::pseudalis;

namespace a = pseudalis::unicode;

namespace
{
    // L'empreinte des résultats de dlib/privacy (Pseudalis 4.0.7, dlib du dépôt).
    const char* const reference = "12faa392b5be02d5e7b47ba1e0acec8cdd71cace105d46b0da95f10f99d7f93a";
}

int main()
{
    pseudalis_tests::empreinte results;
    // Les réponses de chaque caractère, un bit par test, puis ses changements de casse et son encodage.
    for (char32_t c = 0; c <= 0x10FFFF; ++c)
    {
        const unsigned bits = a::is_invisible_mark(c) | a::is_ascii_digit(c) << 1 | a::is_space(c) << 2
            | a::is_line_break(c) << 3 | a::is_apostrophe(c) << 4 | a::is_hyphen(c) << 5 | a::is_letter(c) << 6
            | a::is_word_char(c) << 7 | a::is_upper(c) << 8 | a::is_lower(c) << 9;
        results.number("tests", bits);
        results.number("minuscule", static_cast<std::uint32_t>(a::to_lower(c)));
        results.number("majuscule", static_cast<std::uint32_t>(a::to_upper(c)));
        results.number("sans accent", static_cast<std::uint32_t>(a::strip_accent(c)));
        std::string x;
        a::utf8_append(x, c);
        results.add("utf-8", x);
    }
    // Des textes faits de morceaux choisis : ASCII, lettres accentuées, grec, cyrillique, espaces et marques
    // invisibles, apostrophes, ligatures, octets isolés ou tronqués, et caractères au hasard.
    const char* pieces[] = { "a", "Z", " ", "  ", "\t", "\n", "\r\n", "'", "-", "é", "É", "ß", "Œ", "æ", "İ", "ı", "ſ",
                             "Ÿ", "ÿ", "Ω", "ς", "Ά", "Ж", "Ѐ", "ѣ", "Ḁ", "ẞ", "\xE2\x80\x99", "\xCA\xBC", "\xE2\x80\x90",
                             "\xC2\xA0", "\xE2\x80\xAF", "\xE2\x80\x8B", "\xC2\xAD", "\xEF\xBB\xBF", "\xEF\xBF\xBD",
                             "\x80", "\xC3", "\xE2\x82", "\xF0\x9F\x98", "\xF0\x9F\x98\x80", "\xED\xA0\x80",
                             "\xC0\xAF", "\xF4\x90\x80\x80", "0", "9", "中", "한" };
    const size_t npieces = sizeof(pieces) / sizeof(pieces[0]);
    std::mt19937_64 rng(20261201);
    for (int i = 0; i < 200000; ++i)
    {
        std::string s;
        const int n = static_cast<int>(rng() % 12);
        for (int k = 0; k < n; ++k)
        {
            if (rng() % 4 == 0)
            {
                char32_t c = static_cast<char32_t>(rng() % 0x110000);
                if (c >= 0xD800 && c <= 0xDFFF) c = 'x';
                a::utf8_append(s, c);
            }
            else
                s += pieces[rng() % npieces];
        }
        results.number("valide", static_cast<int>(a::utf8_valid(s)));
        results.add("clé", a::fold_key(s));
        results.add("minuscules", a::lowercase(s));
        results.add("majuscules", a::uppercase(s));
        results.add("titre", a::titlecase(s));
        for (bool detection : { false, true })
        {
            const a::utf8_text t(s, detection);
            results.add("points", t.cps.data(), t.cps.size() * sizeof(t.cps[0]));
            results.add("positions", t.offsets.data(), t.offsets.size() * sizeof(t.offsets[0]));
        }
        std::size_t at = 0;
        while (at < s.size())
        {
            results.number("suivant", static_cast<std::uint32_t>(a::utf8_next(s, at)));
            results.number("à", static_cast<std::uint64_t>(at));
        }
    }
    const long kept = results.count();
    const std::string found = results.hex();
    std::printf("%ld results, fingerprint %s\n", kept, found.c_str());
    if (found != reference)
    {
        std::printf("FAIL the fingerprint differs from the one of dlib/privacy (%s)\n", reference);
        return 1;
    }
    std::printf("all checks passed\n");
    return 0;
}
