// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.
#ifndef GULLIVER_HOST_CLAUDE_BRAIN_H_
#define GULLIVER_HOST_CLAUDE_BRAIN_H_

#include <atomic>
#include <chrono>
#include <mutex>
#include <string>
#include <vector>

#include "../bench/brain.h"

namespace gulliver
{

    struct claude_options
    {
        std::string program;                       // chemin complet ; vide : find_claude()
        std::string conductor_model = "opus";
        std::string verifier_model = "sonnet";
        std::chrono::milliseconds deadline{ std::chrono::seconds(170) };   // pour un appel
        int max_calls = 80;                        // pour une campagne
        double plan_share = 0.80;                  // part du forfait au-delà de laquelle on n'appelle plus
    };

    // Ce qu'une campagne a demandé à Claude.
    struct claude_usage
    {
        int calls = 0;
        long long input_tokens = 0;                // cache compris
        long long output_tokens = 0;
        double plan_used = 0;                      // la fenêtre du forfait la plus entamée, de 0 à 1
    };

    // Le programme `claude` installé sur ce Mac, cherché à des endroits fixes ; vide s'il n'y est pas.
    std::string find_claude();

    // Le cerveau d'une campagne tenu par Claude, au moyen du programme `claude` et de l'abonnement déjà
    // connecté sur ce Mac.  L'appel n'a ni outil, ni serveur MCP, ni réglage, ni souvenir, et part d'un
    // dossier vide.  Il ne doit jamais coûter plus que l'abonnement : une clé d'API ou un dépassement payant
    // arrête tout.  Les réponses des modèles évalués partent chez Anthropic : c'est à la page de le dire.
    class claude_brain
    {
    public:
        explicit claude_brain(claude_options options = {});
        ~claude_brain();
        claude_brain(const claude_brain&) = delete;
        claude_brain& operator=(const claude_brain&) = delete;

        // Un appel, à la forme de `brain_ask`.  Un appel à la fois.
        brain_reply ask(brain_role role, brain_task task, const std::string& prompt);

        // Arrête l'appel en cours et refuse les suivants.  Se demande d'un autre fil.
        void stop() { stopping_ = true; }

        claude_usage usage() const;

    private:
        bool check_login(std::string& error);
        brain_reply refuse(const std::string& why);

        claude_options options_;
        std::vector<std::string> environment_;
        std::string folder_;                       // vide, retiré à la fin
        std::string closed_;                       // pourquoi plus aucun appel ne part
        bool login_checked_ = false;
        std::atomic<bool> stopping_{ false };
        std::mutex calling_;
        mutable std::mutex usage_lock_;
        claude_usage usage_;
    };

}

#endif  // GULLIVER_HOST_CLAUDE_BRAIN_H_
