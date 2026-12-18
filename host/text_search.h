// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.
#ifndef GULLIVER_HOST_TEXT_SEARCH_H_
#define GULLIVER_HOST_TEXT_SEARCH_H_

/*
    La recherche par les mots dans des documents qu'on lui donne, sans index (Gulliver 7.30.0) : celle que
    la page faisait elle-même sur les documents joints en entier à une discussion (searchPassages de
    web/js/documents.js, retiré de la page), reprise ici à l'identique :
      - les passages : le texte coupé en tranches de 1 200 unités UTF-16, qui se chevauchent de 200
        (comme String.slice de JavaScript) ;
      - les mots : minuscules (casse Unicode par défaut), décomposition NFKD, diacritiques U+0300 à
        U+036F retirés, coupure sur ce qui n'est ni lettre, ni chiffre, ni « _ », mots d'une unité et
        mots vides écartés ;
      - le score : BM25 (k1 = 1,2, b = 0,75), statistiques calculées sur les passages donnés ;
      - les passages de score positif, du meilleur au moins bon (tri stable), limit au plus.
    Les mots ne sont pas ceux de l'index du service (rag_terms), qui ne met en minuscules que l'alphabet
    latin : la page cherchait ainsi, et la réponse ne change pas.
*/

#include <string>
#include <vector>

namespace gulliver
{
    struct named_text
    {
        std::string name;
        std::string text;   // UTF-8
    };

    struct text_hit
    {
        std::string name;
        long long start = 0;   // en unités UTF-16 depuis le début du document, comme dans la page
        std::string text;      // UTF-8
        double score = 0;
    };

    std::vector<text_hit> search_texts(const std::vector<named_text>& documents, const std::string& query,
        int limit);

    // Les mots d'un texte, en UTF-8 (pour les tests).
    std::vector<std::string> text_search_terms(const std::string& text);
}

#endif // GULLIVER_HOST_TEXT_SEARCH_H_
