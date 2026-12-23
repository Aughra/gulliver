// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.
#ifndef GULLIVER_HOST_AGENT_LOOP_H_
#define GULLIVER_HOST_AGENT_LOOP_H_

/*
    La décision de la boucle de l'agent (morceau 16a, logs/plan-boucle-agent.md), à l'identique de la page qui la
    tient (runTurn, web/js/generation.js) : après chaque étape du modèle, exécuter ses appels, faire une étape de plus,
    en faire une dernière sans outils, ou finir.  Rien ici ne lit le réseau ni n'exécute un outil.

    Les appels qu'un modèle répète ne s'exécutent pas (garde-fou, host/agent_tools.h).  Une recherche au-delà du
    budget, un second appel refusé ou la dernière étape permise arrêtent les outils : l'étape suivante les garde, pour
    que le moteur réutilise le prompt qu'il a lu, mais n'exécute aucun de ses appels, et une étape qui ne fait
    qu'appeler est suivie d'une dernière sans outils, pour que le modèle réponde avec les résultats qu'il a.

    Dans l'ordre, pour chaque étape : with_tools(), l'écriture du modèle, step_done(), puis, si elle rend run_calls,
    call_done() pour chaque appel dans l'ordre et calls_done().  Une étape recommencée avant d'être écrite (documents
    du projet trop longs) ne se dit pas à la boucle : elle ne compte pas.
*/

#include <cstddef>
#include <string>
#include <vector>

namespace gulliver
{
    // Le nombre d'étapes d'une réponse (maxAgentSteps de web/js/state.js).
    constexpr size_t agent_max_steps = 100;

    struct agent_loop_call
    {
        std::string name;
        std::string arguments;
        std::string status = "pending";   // pending, done, skipped ou stopped
        bool ok = false;
    };

    class agent_loop
    {
    public:
        enum class next { run_calls, step, end };

        // Un appel exécuté : l'étape et le rang de l'appel dans l'étape.
        struct executed_call
        {
            size_t step = 0, call = 0;
            bool ok = true;
        };

        explicit agent_loop(bool tools, size_t max_steps = agent_max_steps) : tools_(tools), max_steps_(max_steps) {}

        // L'étape à venir propose les outils (faux : la dernière étape, ou une réponse sans outils).
        bool with_tools() const { return tools_ && !closing_; }

        // Une étape que le modèle a finie d'écrire ; finish est vide quand le flux n'en a pas donné.
        next step_done(const std::string& content, std::vector<agent_loop_call> calls, const std::string& finish);

        /*
            L'appel suivant de l'étape a répondu.  reply est l'état que rend agent_call (done, duplicate, repeat,
            budget, page), ok le succès du résultat, aborted l'arrêt de la réponse pendant l'appel.
        */
        void call_done(const std::string& reply, bool ok, bool aborted = false);

        // Tous les appels de l'étape ont répondu.
        next calls_done();

        // La fin de la réponse, quelle qu'elle soit : un appel jamais exécuté reste arrêté.
        void finish();

        const std::vector<std::vector<agent_loop_call>>& steps() const { return steps_; }
        const std::vector<executed_call>& executed() const { return executed_; }

        // La dernière étape permise a appelé des outils.
        bool limit_reached() const { return limit_; }

        // Pourquoi le garde-fou a arrêté les outils : repeat, budget, ou vide.  Se lit à la fin normale de la réponse.
        std::string tools_stopped() const { return stopped_ == "limit" ? std::string() : stopped_; }

    private:
        bool tools_ = false;
        size_t max_steps_ = agent_max_steps;
        std::vector<std::vector<agent_loop_call>> steps_;
        std::vector<executed_call> executed_;
        size_t at_ = 0;          // l'appel de l'étape qui attend sa réponse
        size_t refusals_ = 0;
        std::string stopped_;    // repeat, budget ou limit
        bool closing_ = false;
        bool limit_ = false;
    };
}

#endif  // GULLIVER_HOST_AGENT_LOOP_H_
