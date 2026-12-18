// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.
#ifndef GULLIVER_HOST_MEMORY_H_
#define GULLIVER_HOST_MEMORY_H_

/*
    La mémoire de l'utilisateur tenue par le service (Gulliver 7.36.0, morceau 8 de docs/inventaire-javascript.md) :
    les règles de texte de web/js/memory.js, à l'identique (longueurs en unités UTF-16, espaces et limites de mots de
    JavaScript), que la mise à jour du service (host/server.cpp, /gulliver/v1/profile/memory/update) enchaîne comme
    la page le faisait.
      - memory_sentences : les phrases d'une mémoire, sans les secrets sauf si les réglages les gardent ;
      - grounded_facts : les faits nouveaux d'une réponse du modèle qu'appuient les mots de l'utilisateur ;
      - memory_paragraph, same_fact, word_count, learned_room : la place et la fusion des faits ;
      - memory_reading : les questions que lit une mise à jour, et les marques des discussions ;
      - les consignes au modèle (en anglais, comme toutes les consignes internes).
*/

#include <set>
#include <string>
#include <vector>

namespace gulliver
{
    // La mémoire tient en mots : 400 au plus, 4 % du contexte du modèle de fond (memoryLimitWords).
    long memory_limit_words(long context_tokens);

    std::vector<std::string> memory_sentences(const std::string& text, bool sensitive);
    std::string sentence_of(const std::string& text);
    bool list_memory(const std::string& text);
    long word_count(const std::vector<std::string>& lines);
    long learned_room(long words, const std::vector<std::string>& pinned);
    std::string memory_paragraph(const std::vector<std::string>& sentences, long words, const std::set<std::string>& pinned);
    bool same_fact(const std::string& a, const std::string& b);

    struct memory_fact
    {
        std::string text;
        long long replaces = 0;   // le numéro du fait de la mémoire qu'il remplace, 0 pour aucun
    };
    struct grounded
    {
        std::vector<memory_fact> facts;
        int proposed = 0;
        int discarded = 0;
    };
    grounded grounded_facts(const std::string& answer, const std::string& read, bool sensitive);

    // Les phrases traduites, à leur place ; false quand la réponse n'en a traduit aucune.
    bool translated_sentences(const std::vector<std::string>& lines, const std::string& answer,
        std::vector<std::string>& out);

    struct memory_question
    {
        std::string text;
        long to = 0;   // la marque après la question
    };
    struct memory_item
    {
        std::string id;
        long to = 0;   // la marque après la discussion
        std::vector<memory_question> asked;
    };
    struct memory_mark
    {
        std::string id;
        long to = 0;
    };
    // Ce que lit une mise à jour dans la limite de chars unités : le texte, et les discussions à marquer.
    std::string memory_reading(const std::vector<memory_item>& items, long chars, std::vector<memory_mark>& marks);

    std::string memory_delta_instructions(long words, bool sensitive);
    std::string memory_compact_instructions(long words, bool sensitive);
    std::string memory_translate_instructions();
}

#endif  // GULLIVER_HOST_MEMORY_H_
