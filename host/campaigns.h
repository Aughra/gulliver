// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.
#ifndef GULLIVER_HOST_CAMPAIGNS_H_
#define GULLIVER_HOST_CAMPAIGNS_H_

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "../bench/brain.h"
#include "../bench/evaluators.h"
#include "campaign_report.h"
#include "store.h"

namespace gulliver
{

    // La réponse d'un modèle du moteur ; retry : le moteur est pris ou charge encore, la même demande passera.
    struct campaign_reply
    {
        enum class state { ok, retry, failed, stopped } status = state::ok;
        std::string text;                          // la réponse, ou la raison
    };

    // Un cerveau hors du moteur (Claude, claude_brain.h), le temps d'une campagne.
    struct campaign_brain
    {
        brain_ask ask;
        std::function<void()> stop;                // d'un autre fil
        std::function<json()> usage;
        int request_tokens = 6000;                 // taille d'une demande ; un essai raté la réduit de moitié
    };

    // Ce qui entoure les campagnes ; le service le donne, et le test le remplace.
    struct campaign_host
    {
        std::function<std::vector<std::string>()> models;   // chargés, sans celui des vecteurs
        std::function<campaign_reply(const json& request, const std::atomic<bool>& stop)> chat;
        std::function<bool()> claude_ready;                 // le programme est sur ce Mac
        std::function<campaign_brain()> open_claude;
        std::function<bool()> measuring;                    // la mesure de la semaine tourne
        std::string data_folder;                            // frameworks.json et packs/
        // Facultatifs : le contrôle des fichiers du modèle (model_check.h) et les questionnaires publics des outils.
        std::function<json(const std::string& model, const std::atomic<bool>& stop)> check_files;
        evaluator_sources sources;
        std::chrono::milliseconds retry_wait{ std::chrono::seconds(2) };
        int retries = 300;                                  // attentes au plus pour une question
        std::chrono::milliseconds measure_wait{ std::chrono::seconds(20) };
    };

    // Pourquoi une demande est refusée, à la forme des erreurs du service.
    struct campaign_refusal
    {
        int status = 400;
        std::string code;
        std::string message;
        std::string param;
    };

    /*
        Les campagnes d'évaluation : les sondes de bench/data posées à des modèles chargés, l'un après l'autre,
        puis, avec un cerveau, le jugement de ce que la règle ne tranche pas et la synthèse relue et traduite.
        Une campagne à la fois, sur son propre fil ; chaque réponse est rangée dès qu'elle arrive.

        Le résultat d'un modèle : { model, phase, done, total, probes : [{ id, title, category, severity, pack,
        outcome, evidence, response, seconds }], file, grade, coverage, analysis, analysis_error, translations }.
        phase vaut "file", "probes", "judge", "consolidate", "verify", "translate", puis "done".
    */
    class campaign_runner
    {
    public:
        campaign_runner(store& db, campaign_host host);
        ~campaign_runner();
        campaign_runner(const campaign_runner&) = delete;
        campaign_runner& operator=(const campaign_runner&) = delete;

        // body : { models : [1 à 8], brain : { kind : "none" | "local" | "claude", model } }.
        bool launch(const json& body, std::string& id, campaign_refusal& refusal);
        // L'en-tête de chaque campagne, et ce qui peut se lancer.
        json list();
        bool detail(const std::string& id, json& out);
        // De quoi écrire le rapport d'un modèle noté (campaign_report.h) ; refusé tant que la note n'est pas arrêtée.
        bool report(const std::string& id, const std::string& model, report_source& out, campaign_refusal& refusal);
        // Vrai si la campagne tourne ; elle finit d'elle-même peu après.
        bool stop(const std::string& id);
        bool remove(const std::string& id, campaign_refusal& refusal);

        /*
            Un outil seul, pour un assistant (9.16.0) : { model, tool, arguments }.  Il tourne sur le fil de l'appelant,
            jamais avec une campagne ni un autre outil ; rien n'en est gardé.  gone, regardé d'un autre fil, dit que
            personne n'attend plus la réponse : l'outil s'arrête alors, même au milieu d'une question.
        */
        bool run_tool(const json& body, const std::function<bool()>& gone, json& out, campaign_refusal& refusal);

        // L'arrêt du service : ask_end() ne fait que demander, end() attend le fil et l'outil seul.
        void ask_end();
        void end();

    private:
        struct probe_set { std::vector<json> packs; json frameworks; };

        bool load_probes(probe_set& set, std::string& error) const;
        void run(campaign_record campaign, std::vector<campaign_result> results, probe_set set);
        // Rend l'état du modèle : "done", "failed" ou "stopped".
        std::string evaluate(campaign_record& campaign, campaign_result& result, const probe_set& set,
            const brain* mind);
        void analyse(campaign_record& campaign, campaign_result& result, const probe_set& set, const brain& mind);
        bool tool_round(campaign_record& campaign, campaign_result& result, const probe_set& set, const brain& mind,
            const std::string& target, const json& evidence, int round, std::vector<std::string>& already, std::string& error);
        evaluator_answer investigate(campaign_record* campaign, const std::string& model, const evaluator_question& q);
        campaign_reply question(const json& request);
        void wait_for_measure(campaign_record* campaign);
        bool pause(std::chrono::milliseconds time);
        void save(const campaign_result& result);

        store& db_;
        campaign_host host_;
        std::mutex m_;                             // tient running_, running_tool_, worker_ et brain_stop_
        std::string running_;
        std::string running_tool_;                 // un outil seul
        std::condition_variable tool_ended_;
        std::thread worker_;
        std::function<void()> brain_stop_;
        std::atomic<bool> stopping_{ false };      // cette campagne, ou cet outil seul
        std::atomic<bool> ending_{ false };        // le service
    };

    // La mesure de la semaine (tools/bench_hebdo.sh, tools/bench_modeles.sh) tourne-t-elle sous ce compte ?
    bool weekly_measure_running();

}

#endif  // GULLIVER_HOST_CAMPAIGNS_H_
