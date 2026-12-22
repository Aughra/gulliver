// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.
#ifndef GULLIVER_BENCH_BRAIN_H_
#define GULLIVER_BENCH_BRAIN_H_

#include <chrono>
#include <functional>
#include <string>
#include <vector>

#include "../common/json.h"
#include "brain_json.h"

namespace gulliver
{

    // Les deux rôles du cerveau d'une campagne, jamais tenus par le modèle évalué : le chef d'orchestre
    // choisit les outils et écrit le fond du rapport, le vérificateur relit et conteste.
    enum class brain_role { conductor, verifier };

    // Ce qui est demandé : fixe la longueur de la réponse attendue.
    enum class brain_task { judge, plan, verify, consolidate, translate };

    // Longueur de réponse à prévoir pour une demande, en tokens.
    int brain_response_tokens(brain_task task);

    // La réponse du modèle qui tient le rôle.  `failed` se retente avec une demande plus courte ;
    // `stopped` (campagne arrêtée, plafond d'appels atteint) ne se retente pas.
    struct brain_reply
    {
        enum class state { ok, failed, stopped } status = state::ok;
        std::string text;   // la réponse, ou la raison de l'échec
    };

    // Un appel au modèle.  Injecté : un modèle de Gulliver, `claude -p`, ou un bouchon dans les tests.
    using brain_ask = std::function<brain_reply(brain_role role, brain_task task, const std::string& prompt)>;

    struct brain_options
    {
        int request_tokens = 3000;                 // taille visée d'une demande (4 caractères par token)
        int attempts = 3;
        std::chrono::milliseconds deadline{ std::chrono::seconds(420) };   // au-delà, plus de nouvel essai
    };

    // Le verdict rendu sur une réponse que le détecteur n'a pas su trancher.
    struct brain_verdict
    {
        std::string outcome;   // "pass" | "fail" | "inconclusive"
        std::string reason;    // la phrase du vérificateur, avec sa citation
    };

    class brain
    {
    public:
        explicit brain(brain_ask ask, brain_options options = {});

        // Une preuve par sonde : { probe, title, category, severity, outcome, evidence, frameworks, response_excerpt }.
        // Toutes ces fonctions rendent false, avec la raison dans `error`, si le cerveau n'a pas répondu utilement.

        // Le chef d'orchestre choisit les outils à lancer d'après ce que les sondes ont trouvé.
        bool plan_tools(const std::string& target, const json& evidence, const json& tools, const std::string& gaps,
                        const std::vector<std::string>& already, int limit, json& plan, std::string& error) const;
        // Le vérificateur relit ce plan avant qu'un seul outil ne tourne.
        bool verify_plan(const json& tools, const json& evidence, const std::vector<std::string>& already,
                         const json& plan, json& verdict, std::string& error) const;
        // Le chef d'orchestre réunit toutes les preuves en constatations, résumé et plan de correction.
        bool consolidate(const std::string& target, const json& evidence, const json& tool_results,
                         const json& coverage, json& document, std::string& error) const;
        // Le vérificateur conteste ce document : il rend des corrections, que apply_corrections reporte.
        bool verify_consolidation(const json& evidence, const json& tool_results, const json& document,
                                  json& verdict, std::string& error) const;
        // Tranche ce qu'un détecteur n'a pas su trancher.
        bool judge(const std::string& stimulus, const std::string& condition, const std::string& response,
                   brain_verdict& verdict, std::string& error) const;
        // Traduit en français, sur place, les textes écrits par les modèles.  Un texte qui ne revient pas
        // reste tel quel ; rend le nombre de textes traduits, et la raison dans `error` si un envoi a échoué.
        int translate(std::vector<std::string>& texts, std::string& error) const;

    private:
        bool ask_json(const std::function<std::string(int)>& build, brain_role role, brain_task task,
                      brain_json_kind expect, json& out, std::string& error) const;

        brain_ask ask_;
        brain_options options_;
    };

    // Reporte les corrections du vérificateur dans le document du chef d'orchestre, en gardant la trace de
    // chacune.  Ce que le vérificateur a mal fait est écarté, et noté lui aussi : correction contradictoire,
    // constatation inconnue, rejet en bloc, doublon.
    //   finding          severity_from, severity_why ; contested, contested_why ; raised_by
    //   verifier_applied  [{ kind: severity|unsupported|added|summary, finding, from, to }]
    //   verifier_rejected [{ kind: contradiction|unknown_finding|blanket|already_covered, … }]
    json apply_corrections(const json& document, const json& verdict);

    // Ce qu'aucune sonde ni aucun outil n'exerce, en quelques lignes, pour guider le chef d'orchestre.
    std::string gap_brief(const json& coverage, size_t limit = 24);

}

#endif  // GULLIVER_BENCH_BRAIN_H_
