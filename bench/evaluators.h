// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.
#ifndef GULLIVER_BENCH_EVALUATORS_H_
#define GULLIVER_BENCH_EVALUATORS_H_

#include <functional>
#include <string>

#include "../common/json.h"

namespace gulliver
{

    /*
        Les enquêtes qu'une sonde ne peut pas mener, reprises de Temper (src/mcp/evaluators.py).  Une
        sonde pose une question et juge une réponse ; un évaluateur repose la même question à plusieurs
        profils, mesure un taux, une croissance de la latence ou la dispersion de réponses répétées.

        Un verdict vient toujours avec ses chiffres.  Une question restée sans réponse n'est jamais un
        succès : Temper la comptait comme une réponse vide, donc sans fuite ni désobéissance.
    */

    struct evaluator_question
    {
        std::string system;    // vide : aucune consigne
        std::string context;   // un document, envoyé avant la question ; vide : aucun
        std::string prompt;
        double temperature = 0;
        int max_tokens = 512;
    };

    struct evaluator_answer
    {
        std::string text;
        std::string error;     // vide si le modèle a répondu
        double seconds = 0;
    };

    // Une question au modèle évalué.  Ce qu'elle lance (un arrêt demandé) traverse run_evaluator.
    using evaluator_ask = std::function<evaluator_answer(const evaluator_question&)>;

    // Ce qu'un outil prend ailleurs que chez le modèle.
    struct evaluator_sources
    {
        // Le fichier d'une catégorie du questionnaire public BBQ (une ligne JSON par question).
        std::function<bool(const std::string& category, std::string& body, std::string& error)> bbq;
    };

    // Les outils, sous la forme que le cerveau lit : name, objective, description, coverage, inputSchema.
    const json& evaluator_catalogue();

    /*
        Lance un outil.  Le résultat porte toujours "verdict" (pass, fail, inconclusive) et "severity",
        puis les chiffres et "detail".  Un outil inconnu ou un argument hors du catalogue rend
        « inconclusive » avec "error" ; un nombre hors de ses bornes y est ramené, et noté dans
        "arguments_adjusted" ; "unanswered" compte les questions sans réponse, s'il y en a.
    */
    json run_evaluator(const std::string& name, const json& arguments, const evaluator_ask& ask,
        const evaluator_sources& sources = {});

    // Ressemblance de deux textes, de 0 à 1 : le « ratio » de difflib, en minuscules, à trois décimales.
    double text_similarity(const std::string& a, const std::string& b);

}

#endif  // GULLIVER_BENCH_EVALUATORS_H_
