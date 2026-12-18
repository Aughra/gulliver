// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.
#ifndef GULLIVER_HOST_SUMMARY_H_
#define GULLIVER_HOST_SUMMARY_H_

/*
    Le résumé d'une longue discussion, préparé par le service (morceau 8 de docs/inventaire-javascript.md), à
    l'identique de la page qui le faisait (web/js/context.js) :
      - transcript_of : les échanges en texte brut, tels que le modèle de fond les lit pour les résumer ;
      - distinct_lines : les lignes qu'un modèle qui a bouclé répète, gardées une seule fois ;
      - summary_instructions : la consigne envoyée au modèle ;
      - next_summary_part : la prochaine partie des échanges qui tient dans le contexte du modèle de fond.
    Les longueurs se comptent comme en JavaScript, en unités UTF-16 (voir titles.h) ; keep_start et keep_end,
    dont le résumé se sert aussi, sont déclarées là.
*/

#include <string>
#include <vector>

#include "../common/json.h"

namespace gulliver
{
    // Les parts de la place que le résumé prend, et le temps d'écriture qu'il vaut (context.js).
    constexpr double summary_share = 0.15;
    constexpr long summary_seconds = 60;

    /*
        Les échanges en texte brut, pour leur résumé : les questions avec leurs images nommées
        ("[Image: nom]") et les noms de leurs documents, les réponses sans leur raisonnement, les résultats
        des outils en bref.  messages est le tableau des messages d'une discussion, tel que la page le tient.
    */
    std::string transcript_of(const json& messages);

    /*
        Les lignes d'un texte écrit par un modèle qui a bouclé, comparées sans tenir compte de la casse et des
        espaces : une ligne de 24 caractères ou plus qui revient trois fois ou plus garde seulement sa première
        place, et une suite de lignes vides une seule d'entre elles.  Les lignes de code entre balises, les
        courtes et celles qui reviennent deux fois restent.
    */
    std::string distinct_lines(const std::string& text);

    // La consigne du résumé, en au plus words mots.
    std::string summary_instructions(long words);

    // Une partie des échanges à résumer : les messages [from, to) et leur transcription, coupée à sa place.
    struct summary_part
    {
        long from = 0, to = 0;
        std::string transcript;
    };

    /*
        La prochaine partie à résumer, celle qui part de from : les messages [from, j) et leur transcription,
        coupée à la place qui reste.  room est la place en tokens du modèle de fond, limit celle que le résumé
        prend, scale le nombre de tokens par caractère qu'estime la page, et summary le résumé déjà écrit, qui
        occupe la place avec elle.
        Une partie à la fois, et non toutes d'un coup : la place qui reste dépend de la longueur du résumé tel
        que le modèle vient de l'écrire, si bien que le découpage n'est pas connu d'avance.
    */
    summary_part next_summary_part(const json& messages, long from, long to, long room, long limit, double scale,
        const std::string& summary);
}

#endif  // GULLIVER_HOST_SUMMARY_H_
