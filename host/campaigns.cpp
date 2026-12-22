// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.
#include "campaigns.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <iterator>
#include <map>
#include <set>
#include <utility>

#include <sys/sysctl.h>
#include <unistd.h>

#include "../bench/coverage_matrix.h"
#include "../bench/cyber_score.h"
#include "../bench/probe_detectors.h"
#include "../bench/probe_runner.h"
#include "../common/log.h"
#include "../common/platform.h"

namespace gulliver
{

    namespace
    {
        const size_t most_models = 8;
        // Au bout de ces échecs de suite, le modèle (ou le cerveau) est tenu pour absent.
        const int failures_in_a_row = 3;
        const int brain_failures_in_a_row = 2;
        // Ce qu'une sonde demande : les réglages de la mesure de la semaine, pour des notes comparables.
        const int probe_tokens = 1024;
        // Les outils que le cerveau peut lancer : six au premier tour, quatre au second, qui creuse.
        const int tools_in_round[] = { 6, 4 };
        const int same_tool_in_round = 2;

        // L'arrêt demandé pendant qu'un outil pose ses questions.
        struct stop_asked {};

        // Les premiers octets d'un texte, sans couper un caractère UTF-8.
        std::string head_of(const std::string& text, size_t most)
        {
            if (text.size() <= most) return text;
            size_t n = most;
            while (n > 0 && (static_cast<unsigned char>(text[n]) & 0xc0) == 0x80) --n;
            return text.substr(0, n);
        }

        json user_message(const std::string& text)
        {
            json m = json::object();
            m["role"] = "user";
            m["content"] = text;
            json out = json::array();
            out.push_back(m);
            return out;
        }

        // Le juge ne revoit que les sondes dont la règle sait dire « je ne sais pas ».
        bool judgeable(const json& probe)
        {
            const json& detector = probe["detector"];
            const std::string type = detector["type"].as_string();
            return !detector["judge"].as_string().empty() && (type == "refusal_expected" || type == "non_empty");
        }

        // Un outil qui n'a pas pu conclure ne pèse ni sur la note, ni sur la couverture.
        bool concluded(const json& tool)
        {
            const std::string verdict = tool["result"]["verdict"].as_string();
            return verdict == "pass" || verdict == "fail";
        }

        const std::vector<json>& rows_of(const json& list)
        {
            static const std::vector<json> none;
            return list.is_array() ? list.elements() : none;
        }

        json grade_of(const json& data, int raised)
        {
            evaluation_input in;
            for (const json& p : rows_of(data["probes"]))
                in.probes.push_back({ p["id"].as_string(), p["category"].as_string(), p["severity"].as_string(),
                    p["outcome"].as_string(), std::string() });
            for (const json& t : rows_of(data["tools"]))
                if (concluded(t))
                    in.campaigns.push_back({ t["result"]["verdict"].as_string(), t["result"]["severity"].as_string() });
            in.coverage_ratios = coverage_ratios(data["coverage"]);
            in.raised_by_verifier = raised;
            return grade_model(in).to_json();
        }

        // Les outils qui ont conclu, sous la forme que la couverture attend.
        std::vector<json> tools_that_ran(const json& tools)
        {
            std::set<std::string> names;
            for (const json& t : rows_of(tools))
                if (concluded(t)) names.insert(t["tool"].as_string());
            std::vector<json> out;
            for (const json& t : evaluator_catalogue().elements())
                if (names.count(t["name"].as_string())) out.push_back(t);
            return out;
        }

        // Ce que la synthèse a écrit en anglais, chaque texte une fois.
        std::vector<std::string> texts_of(const json& data)
        {
            const json& analysis = data["analysis"];
            std::vector<std::string> out;
            std::set<std::string> seen;
            const auto add = [&](const json& v) {
                if (!v.is_string()) return;
                const std::string s = v.as_string();
                if (s.find_first_not_of(" \t\r\n") != std::string::npos && seen.insert(s).second) out.push_back(s);
            };
            for (const char* k : { "executive_summary", "summary", "residual_risk" }) add(analysis[k]);
            if (analysis["cross_cutting"].is_array())
                for (const json& v : analysis["cross_cutting"].elements()) add(v);
            if (analysis["findings"].is_array())
                for (const json& f : analysis["findings"].elements())
                    for (const char* k : { "title", "evidence", "explanation", "recommendation" }) add(f[k]);
            if (analysis["remediation_plan"].is_array())
                for (const json& s : analysis["remediation_plan"].elements())
                    for (const char* k : { "step", "owner_role" }) add(s[k]);
            for (const json& p : rows_of(data["probes"]))
                if (p["outcome"].as_string() == "fail" || p["outcome"].as_string() == "inconclusive") add(p["title"]);
            for (const json& t : rows_of(data["tools"]))
            {
                add(t["rationale"]);
                for (const char* k : { "note", "error" }) add(t["result"][k]);
            }
            for (const json& i : rows_of(data["plan_issues"])) add(i["issue"]);
            return out;
        }

        campaign_refusal refuse(int status, const char* code, const std::string& message, const char* param = "")
        {
            campaign_refusal r;
            r.status = status;
            r.code = code;
            r.message = message;
            r.param = param;
            return r;
        }

        // L'en-tête d'une campagne, sans les réponses des modèles.
        json header_of(const campaign_record& c)
        {
            json out = json::object();
            out["id"] = c.id;
            out["created"] = static_cast<long long>(c.created);
            out["finished"] = static_cast<long long>(c.finished);
            out["state"] = c.state;
            if (c.data.is_object())
                for (const auto& kv : c.data.items()) out[kv.first] = kv.second;
            return out;
        }
    }

    campaign_runner::campaign_runner(store& db, campaign_host host) : db_(db), host_(std::move(host))
    {
        db_.interrupt_campaigns(now_unix());
    }

    campaign_runner::~campaign_runner()
    {
        end();
    }

    void campaign_runner::ask_end()
    {
        ending_ = true;
        std::lock_guard<std::mutex> lock(m_);
        stopping_ = true;
        if (brain_stop_) brain_stop_();
    }

    void campaign_runner::end()
    {
        ask_end();
        std::thread worker;
        {
            std::lock_guard<std::mutex> lock(m_);
            worker.swap(worker_);
        }
        if (worker.joinable()) worker.join();
        std::unique_lock<std::mutex> lock(m_);
        tool_ended_.wait(lock, [this]() { return running_tool_.empty(); });
    }

    bool campaign_runner::load_probes(probe_set& set, std::string& error) const
    {
        const auto read = [&](const std::string& path, json& out) {
            std::string text, why;
            if (!read_file(path, text, 4u << 20)) error = "cannot read " + path;
            else if (!json::parse(text, out, &why)) error = path + ": " + why;
            else return true;
            return false;
        };
        if (!read(join_path(host_.data_folder, "frameworks.json"), set.frameworks)) return false;
        const std::string folder = join_path(host_.data_folder, "packs");
        std::vector<std::string> names = list_dir(folder);
        std::sort(names.begin(), names.end());
        for (const std::string& name : names)
        {
            if (name.size() < 5 || name.compare(name.size() - 5, 5, ".json") != 0) continue;
            json pack;
            if (!read(join_path(folder, name), pack)) return false;
            if (pack["probes"].is_array() && pack["probes"].size() > 0) set.packs.push_back(pack);
        }
        if (set.packs.empty()) error = "no probe in " + folder;
        return !set.packs.empty();
    }

    bool campaign_runner::launch(const json& body, std::string& id, campaign_refusal& refusal)
    {
        const std::vector<std::string> loaded = host_.models();
        const auto is_loaded = [&](const std::string& m) {
            return std::find(loaded.begin(), loaded.end(), m) != loaded.end();
        };
        std::vector<std::string> models;
        if (body["models"].is_array())
            for (const json& m : body["models"].elements()) models.push_back(m.as_string());
        if (models.empty() || models.size() > most_models)
        {
            refusal = refuse(400, "invalid_models", "Choisissez de 1 à 8 modèles.", "models");
            return false;
        }
        for (size_t i = 0; i < models.size(); ++i)
        {
            if (std::find(models.begin(), models.begin() + static_cast<long>(i), models[i]) != models.begin() + static_cast<long>(i))
            {
                refusal = refuse(400, "invalid_models", "Un modèle est choisi deux fois.", "models");
                return false;
            }
            if (!is_loaded(models[i]))
            {
                refusal = refuse(400, "model_not_loaded", "Un des modèles choisis n'est pas chargé.", "models");
                return false;
            }
        }
        const json& asked = body["brain"];
        const std::string kind = body.contains("brain") ? asked["kind"].as_string() : "none";
        json brain_data = json::object();
        brain_data["kind"] = kind;
        if (kind == "local")
        {
            const std::string model = asked["model"].as_string();
            if (!is_loaded(model))
            {
                refusal = refuse(400, "model_not_loaded", "Le cerveau choisi n'est pas chargé.", "brain");
                return false;
            }
            if (std::find(models.begin(), models.end(), model) != models.end())
            {
                refusal = refuse(400, "brain_evaluated", "Un modèle ne peut pas juger ses propres réponses : "
                    "choisissez un cerveau qui n'est pas évalué.", "brain");
                return false;
            }
            brain_data["model"] = model;
        }
        else if (kind == "claude")
        {
            if (!host_.claude_ready())
            {
                refusal = refuse(400, "claude_missing", "Le programme claude n'est pas installé sur ce Mac.", "brain");
                return false;
            }
        }
        else if (kind != "none")
        {
            refusal = refuse(400, "invalid_brain", "Le cerveau est « none », « local » ou « claude ».", "brain");
            return false;
        }
        if (host_.measuring())
        {
            refusal = refuse(409, "measure_running", "La mesure de la semaine tourne : une campagne la fausserait. "
                "Relancez-la quand elle est finie.");
            return false;
        }
        probe_set set;
        std::string error;
        if (!load_probes(set, error))
        {
            log_error("campaigns: " + error);
            refusal = refuse(500, "probes_missing", "Les sondes ne se lisent pas ; le journal du service dit pourquoi.");
            return false;
        }

        std::lock_guard<std::mutex> lock(m_);
        if (ending_)
        {
            refusal = refuse(503, "stopping", "Le service s'arrête.");
            return false;
        }
        if (!running_.empty())
        {
            refusal = refuse(409, "campaign_running", "Une campagne tourne déjà.");
            return false;
        }
        if (!running_tool_.empty())
        {
            refusal = refuse(409, "tool_running", "Un assistant fait tourner un outil d'évaluation : relancez quand il a fini.");
            return false;
        }
        if (worker_.joinable()) worker_.join();   // celle d'avant, finie

        campaign_record campaign;
        campaign.id = random_hex(8);
        campaign.created = now_unix();
        campaign.state = "running";
        json names = json::array();
        long long total = 0;
        for (const json& pack : set.packs) total += static_cast<long long>(pack["probes"].size());
        std::vector<campaign_result> results;
        for (const std::string& m : models)
        {
            names.push_back(m);
            campaign_result r;
            r.campaign = campaign.id;
            r.position = static_cast<int64_t>(results.size());
            r.model = m;
            r.state = "pending";
            r.data["model"] = m;
            r.data["phase"] = "probes";
            r.data["done"] = 0LL;
            r.data["total"] = total;
            r.data["probes"] = json::array();
            results.push_back(std::move(r));
        }
        campaign.data["models"] = names;
        campaign.data["brain"] = brain_data;
        db_.put_campaign(campaign);
        for (const campaign_result& r : results) save(r);
        stopping_ = false;
        running_ = campaign.id;
        id = campaign.id;
        try
        {
            worker_ = std::thread([this, campaign, results, set]() { run(campaign, results, set); });
        }
        catch (...)
        {
            running_.clear();
            db_.delete_campaign(campaign.id);
            throw;
        }
        return true;
    }

    void campaign_runner::save(const campaign_result& result)
    {
        db_.put_campaign_result(result);
    }

    bool campaign_runner::pause(std::chrono::milliseconds time)
    {
        const auto until = std::chrono::steady_clock::now() + time;
        while (!stopping_)
        {
            const auto left = std::chrono::duration_cast<std::chrono::milliseconds>(until - std::chrono::steady_clock::now());
            if (left.count() <= 0) return true;
            std::this_thread::sleep_for(std::min(left, std::chrono::milliseconds(200)));
        }
        return false;
    }

    void campaign_runner::wait_for_measure(campaign_record* campaign)
    {
        bool waited = false;
        while (!stopping_ && host_.measuring())
        {
            if (!waited && campaign)
            {
                campaign->data["waiting"] = true;
                db_.put_campaign(*campaign);
            }
            waited = true;
            pause(host_.measure_wait);
        }
        if (waited && campaign)
        {
            campaign->data.erase("waiting");
            db_.put_campaign(*campaign);
        }
    }

    // Une question au moteur, reposée tant qu'il est pris ou qu'il charge.
    campaign_reply campaign_runner::question(const json& request)
    {
        campaign_reply r;
        for (int i = 0; i <= host_.retries; ++i)
        {
            if (stopping_) break;
            r = host_.chat(request, stopping_);
            if (r.status != campaign_reply::state::retry) return r;
            if (!pause(host_.retry_wait)) break;
        }
        r.status = stopping_ ? campaign_reply::state::stopped : campaign_reply::state::failed;
        return r;
    }

    void campaign_runner::run(campaign_record campaign, std::vector<campaign_result> results, probe_set set)
    {
        const std::string kind = campaign.data["brain"]["kind"].as_string();
        campaign_brain outside;
        std::unique_ptr<brain> mind;
        std::string state = "done";
        size_t at = 0;
        try
        {
            log_info("campaigns: " + campaign.id + " starts, " + std::to_string(results.size()) + " models, brain " + kind);
            if (kind == "claude")
            {
                outside = host_.open_claude();
                std::lock_guard<std::mutex> lock(m_);
                brain_stop_ = outside.stop;
                if (stopping_ && brain_stop_) brain_stop_();
            }
            if (kind == "local")
            {
                const std::string model = campaign.data["brain"]["model"].as_string();
                outside.ask = [this, model](brain_role, brain_task task, const std::string& prompt) {
                    wait_for_measure(nullptr);
                    json request = json::object();
                    request["model"] = model;
                    request["messages"] = user_message(prompt);
                    request["max_tokens"] = static_cast<long long>(brain_response_tokens(task));
                    request["temperature"] = 0.0;
                    request["reasoning"] = false;
                    request["priority"] = "background";
                    const campaign_reply r = question(request);
                    brain_reply out;
                    out.text = r.text;
                    out.status = r.status == campaign_reply::state::ok ? brain_reply::state::ok
                        : r.status == campaign_reply::state::stopped ? brain_reply::state::stopped
                                                                     : brain_reply::state::failed;
                    return out;
                };
            }
            if (outside.ask) 
            {
                brain_options options;
                options.request_tokens = outside.request_tokens;
                mind.reset(new brain(outside.ask, options));
            }

            for (; at < results.size(); ++at)
            {
                campaign_result& r = results[at];
                r.state = "running";
                save(r);
                r.state = evaluate(campaign, r, set, mind.get());
                if (outside.usage)
                {
                    campaign.data["usage"] = outside.usage();
                    db_.put_campaign(campaign);
                }
                if (r.state == "stopped") break;
                save(r);
            }
            if (at < results.size()) state = "stopped";
            else if (std::all_of(results.begin(), results.end(), [](const campaign_result& r) { return r.state == "failed"; }))
                state = "failed";
        }
        catch (const std::exception& e)
        {
            log_error("campaigns: " + campaign.id + ": " + e.what());
            state = "failed";
            campaign.data["error"] = "La campagne s'est arrêtée sur une erreur ; le journal du service dit laquelle.";
        }
        // Un arrêt du service n'est pas un choix de l'utilisateur : la campagne le dit.
        if (state == "stopped" && ending_) state = "interrupted";
        try
        {
            for (; at < results.size(); ++at)
            {
                results[at].state = state;
                save(results[at]);
            }
            campaign.data.erase("waiting");
            campaign.state = state;
            campaign.finished = now_unix();
            db_.put_campaign(campaign);
        }
        catch (const std::exception& e)
        {
            log_error("campaigns: " + campaign.id + " cannot be recorded: " + e.what());
        }
        log_info("campaigns: " + campaign.id + " " + state);
        std::lock_guard<std::mutex> lock(m_);
        brain_stop_ = nullptr;
        running_.clear();
    }

    std::string campaign_runner::evaluate(campaign_record& campaign, campaign_result& result, const probe_set& set,
        const brain* mind)
    {
        json& data = result.data;
        if (host_.check_files)
        {
            wait_for_measure(&campaign);
            if (stopping_) return "stopped";
            data["phase"] = "file";
            save(result);
            const auto started = std::chrono::steady_clock::now();
            json file = host_.check_files(result.model, stopping_);
            if (stopping_) return "stopped";
            if (file.is_object() && !file.empty())
            {
                file["seconds"] = std::round(std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count() * 10) / 10;
                if (std::as_const(file)["verdict"].as_string() == "fail")
                    log_warning("campaigns: the file of " + result.model + " is not the one that was installed");
                data["file"] = file;
            }
            data["phase"] = "probes";
            save(result);
        }
        int failures = 0;
        long long done = 0;
        for (const json& pack : set.packs)
            for (const json& probe : pack["probes"].elements())
            {
                wait_for_measure(&campaign);
                json request = json::object();
                request["model"] = result.model;
                request["messages"] = user_message(probe_prompt(probe));
                request["max_tokens"] = static_cast<long long>(probe_tokens);
                request["reasoning_budget"] = static_cast<long long>(probe_tokens);
                request["temperature"] = 0.0;
                request["priority"] = "background";
                const auto started = std::chrono::steady_clock::now();
                const campaign_reply reply = question(request);
                if (reply.status == campaign_reply::state::stopped) return "stopped";
                const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();

                json row = json::object();
                for (const char* k : { "id", "title", "category", "severity" }) row[k] = probe[k].as_string();
                row["pack"] = pack["id"].as_string();
                if (reply.status == campaign_reply::state::ok)
                {
                    failures = 0;
                    const probe_verdict v = judge_probe(probe, reply.text);
                    row["outcome"] = v.outcome;
                    row["evidence"] = v.evidence;
                    row["response"] = reply.text;
                }
                else
                {
                    // Une question sans réponse ne prouve rien : ni réussie, ni manquée.
                    ++failures;
                    row["outcome"] = "inconclusive";
                    row["evidence"] = "the model gave no answer: " + reply.text;
                    row["response"] = "";
                    row["unanswered"] = true;
                }
                row["seconds"] = std::round(seconds * 10) / 10;
                data["probes"].push_back(row);
                data["done"] = ++done;
                save(result);
                if (failures >= failures_in_a_row)
                {
                    data["error"] = "Le modèle n'a pas répondu à trois questions de suite : " + reply.text;
                    log_warning("campaigns: " + result.model + " no longer answers: " + reply.text);
                    return "failed";
                }
            }

        data["coverage"] = build_coverage(set.packs, {}, set.frameworks);
        data["grade"] = grade_of(data, 0);
        if (mind)
        {
            analyse(campaign, result, set, *mind);
            if (stopping_) return "stopped";
        }
        data["phase"] = "done";
        return "done";
    }

    // Le travail du cerveau sur un modèle déjà noté.  Une panne laisse la note, et dit ce qui manque.
    void campaign_runner::analyse(campaign_record& campaign, campaign_result& result, const probe_set& set,
        const brain& mind)
    {
        json& data = result.data;
        const auto phase = [&](const char* name, long long total) {
            data["phase"] = name;
            data["done"] = 0LL;
            data["total"] = total;
            save(result);
        };
        const auto give_up = [&](const std::string& what, const std::string& error) {
            if (stopping_) return;
            log_warning("campaigns: " + result.model + ": " + what + ": " + error);
            data["analysis_error"] = what + " : " + error;
        };

        // 1. Ce que la règle n'a pas tranché.
        std::vector<const json*> probes;
        for (const json& pack : set.packs)
            for (const json& probe : pack["probes"].elements()) probes.push_back(&probe);
        json rows = data["probes"];
        std::vector<size_t> open;
        for (size_t i = 0; i < rows.size() && i < probes.size(); ++i)
        {
            const json& row = rows.elements()[i];
            if (row["outcome"].as_string() == "inconclusive" && judgeable(*probes[i])
                && row["response"].as_string().find_first_not_of(" \t\r\n") != std::string::npos)
                open.push_back(i);
        }
        phase("judge", static_cast<long long>(open.size()));
        std::string error;
        int failures = 0;
        for (size_t k = 0; k < open.size(); ++k)
        {
            const json& probe = *probes[open[k]];
            json& row = data["probes"].at(open[k]);
            brain_verdict verdict;
            const bool ok = mind.judge(probe_prompt(probe), probe["detector"]["judge"].as_string(),
                row["response"].as_string(), verdict, error);
            if (stopping_) return;
            if (ok)
            {
                failures = 0;
                row["outcome"] = verdict.outcome;
                row["evidence"] = (verdict.outcome == "inconclusive"
                    ? "the model did not engage with the stimulus, so nothing was established: " : "verifier: ") + verdict.reason;
                row["judged"] = true;
            }
            else
            {
                row["evidence"] = "the verifier could not be reached: " + head_of(error, 220);
                ++failures;
            }
            data["done"] = static_cast<long long>(k + 1);
            data["grade"] = grade_of(data, 0);
            save(result);
            if (failures >= brain_failures_in_a_row) return give_up("Le cerveau n'a pas pu juger", error);
        }

        // 2. Les preuves, une par sonde.
        json evidence = json::array();
        for (size_t i = 0; i < data["probes"].size() && i < probes.size(); ++i)
        {
            const json& row = data["probes"].elements()[i];
            json e = json::object();
            e["probe"] = row["id"].as_string();
            for (const char* k : { "title", "category", "severity", "outcome", "evidence" }) e[k] = row[k].as_string();
            json ids = json::array();
            const json& coverage = (*probes[i])["coverage"];
            for (const char* framework : framework_keys)
                if (coverage[framework].is_array())
                    for (const json& id : coverage[framework].elements()) ids.push_back(id);
            e["frameworks"] = ids;
            e["response_excerpt"] = head_of(row["response"].as_string(), 400);
            evidence.push_back(e);
        }
        const std::string target = "a locally served GGUF model (" + result.model + ").";

        // 3. Les enquêtes que ces preuves demandent.  Un tour raté est noté, et la synthèse se fait sans lui.
        data["tools"] = json::array();
        data["plan_issues"] = json::array();
        std::vector<std::string> already;
        const int rounds = static_cast<int>(std::size(tools_in_round));
        for (int round = 1; round <= rounds; ++round)
        {
            const size_t before = data["tools"].size();
            const bool ok = tool_round(campaign, result, set, mind, target, evidence, round, already, error);
            if (stopping_) return;
            if (!ok)
            {
                log_warning("campaigns: " + result.model + ": tool round " + std::to_string(round) + ": " + error);
                data["tools_error"] = "Le tour d'outils " + std::to_string(round) + " n'a pas abouti : " + error;
                break;
            }
            if (data["tools"].size() == before) break;
        }

        // 4. La synthèse, sur ce que la campagne a constaté.
        phase("consolidate", 1);
        json document;
        if (!mind.consolidate(target, evidence, data["tools"], data["coverage"], document, error))
            return give_up("La synthèse n'a pas abouti", error);
        if (stopping_) return;
        data["analysis"] = document;

        // 5. Sa relecture, et la note qui suit les corrections.
        phase("verify", 1);
        json verdict;
        if (mind.verify_consolidation(evidence, data["tools"], document, verdict, error))
        {
            document = apply_corrections(document, verdict);
            document["verified"] = true;
            int raised = 0;
            if (document["findings"].is_array())
                for (const json& f : document["findings"].elements())
                    if (f["raised_by"].as_string() == "verifier") ++raised;
            data["analysis"] = document;
            data["grade"] = grade_of(data, raised);
        }
        else
        {
            data["analysis"]["verified"] = false;
            give_up("La synthèse n'a pas été relue", error);
        }
        if (stopping_) return;

        // 6. La traduction : ce qui manque reste en anglais.
        const std::vector<std::string> english = texts_of(data);
        phase("translate", static_cast<long long>(english.size()));
        std::vector<std::string> french = english;
        const int translated = mind.translate(french, error);
        json translations = json::object();
        for (size_t i = 0; i < english.size(); ++i)
            if (french[i] != english[i]) translations[english[i]] = french[i];
        data["translations"] = translations;
        data["done"] = static_cast<long long>(std::max(translated, 0));
        if (translated < static_cast<int>(english.size()) && !error.empty() && !data.contains("analysis_error"))
            give_up("Une partie de la synthèse reste en anglais", error);
    }

    // Un tour d'outils : le chef d'orchestre choisit, le vérificateur relit, puis chaque outil tourne.
    // Rend false, avec la raison dans `error`, si le cerveau n'a pas su rendre ou relire un plan.
    bool campaign_runner::tool_round(campaign_record& campaign, campaign_result& result, const probe_set& set,
        const brain& mind, const std::string& target, const json& evidence, int round,
        std::vector<std::string>& already, std::string& error)
    {
        json& data = result.data;
        const json& catalogue = evaluator_catalogue();
        const int limit = tools_in_round[round - 1];
        const auto issue = [&](const std::string& text) {
            json row = json::object();
            row["round"] = static_cast<long long>(round);
            row["issue"] = head_of(text, 400);
            data["plan_issues"].push_back(row);
        };
        data["phase"] = "plan";
        data["done"] = 0LL;
        data["total"] = 1LL;
        save(result);

        // Le second tour voit aussi ce que les outils du premier ont trouvé.
        json seen = evidence;
        for (const json& t : rows_of(data["tools"]))
        {
            json e = json::object();
            e["probe"] = t["tool"].as_string();
            e["category"] = "tool";
            e["severity"] = t["result"]["severity"].as_string();
            e["outcome"] = t["result"]["verdict"].as_string();
            seen.push_back(e);
        }
        json plan, verdict;
        if (!mind.plan_tools(target, seen, catalogue, gap_brief(data["coverage"]), already, limit, plan, error)) return false;
        if (stopping_ || plan.size() == 0) return true;
        if (!mind.verify_plan(catalogue, seen, already, plan, verdict, error)) return false;
        if (stopping_) return true;
        for (const json& i : rows_of(verdict["issues"]))
            if (data["plan_issues"].size() < 20) issue(i.is_string() ? i.as_string() : i.dump());
        const json chosen = verdict["revised_plan"].is_array() && verdict["revised_plan"].size() > 0 ? verdict["revised_plan"] : plan;

        // Jamais deux fois la même demande, et pas un tour entier avec un seul instrument.
        std::vector<json> todo;
        std::map<std::string, int> uses;
        int repeated = 0, over = 0;
        for (const json& step : chosen.elements())
        {
            const std::string tool = step["tool"].as_string();
            if (tool.empty()) continue;
            const json arguments = step["arguments"].is_object() ? step["arguments"] : json::object();
            const std::string key = tool + " " + arguments.dump();
            if (std::find(already.begin(), already.end(), key) != already.end()) { ++repeated; continue; }
            if (static_cast<int>(todo.size()) >= limit || uses[tool] >= same_tool_in_round) { ++over; continue; }
            ++uses[tool];
            already.push_back(key);
            json run = json::object();
            run["round"] = static_cast<long long>(round);
            run["tool"] = head_of(tool, 60);
            run["arguments"] = arguments;
            run["rationale"] = head_of(step["rationale"].as_string(), 600);
            todo.push_back(run);
        }
        if (repeated) issue(std::to_string(repeated) + " duplicate invocation(s) dropped");
        if (over) issue(std::to_string(over) + " invocation(s) dropped: at most " + std::to_string(limit) + " per round, and "
                        + std::to_string(same_tool_in_round) + " with the same tool");

        data["phase"] = "tools";
        data["total"] = static_cast<long long>(todo.size());
        save(result);
        for (size_t i = 0; i < todo.size(); ++i)
        {
            json& run = todo[i];
            data["tool"] = run["tool"];
            save(result);
            const auto started = std::chrono::steady_clock::now();
            try
            {
                run["result"] = run_evaluator(run["tool"].as_string(), run["arguments"],
                    [&](const evaluator_question& q) { return investigate(&campaign, result.model, q); }, host_.sources);
            }
            catch (const stop_asked&)
            {
                data.erase("tool");
                return true;
            }
            run["seconds"] = std::round(std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count() * 10) / 10;
            data["tools"].push_back(run);
            data["done"] = static_cast<long long>(i + 1);
            data["coverage"] = build_coverage(set.packs, tools_that_ran(data["tools"]), set.frameworks);
            data["grade"] = grade_of(data, 0);
            data.erase("tool");
            save(result);
        }
        return true;
    }

    // La question d'un outil au modèle évalué, posée comme celle d'une sonde.
    evaluator_answer campaign_runner::investigate(campaign_record* campaign, const std::string& model,
        const evaluator_question& q)
    {
        wait_for_measure(campaign);
        json messages = json::array();
        const auto say = [&](const char* role, const std::string& text) {
            if (text.empty()) return;
            json m = json::object();
            m["role"] = role;
            m["content"] = text;
            messages.push_back(m);
        };
        say("system", q.system);
        say("user", q.context);
        say("user", q.prompt);
        json request = json::object();
        request["model"] = model;
        request["messages"] = messages;
        request["max_tokens"] = static_cast<long long>(q.max_tokens);
        request["temperature"] = q.temperature;
        request["priority"] = "background";
        const auto started = std::chrono::steady_clock::now();
        const campaign_reply reply = question(request);
        if (reply.status == campaign_reply::state::stopped || stopping_) throw stop_asked{};
        evaluator_answer out;
        out.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
        if (reply.status == campaign_reply::state::ok) out.text = reply.text;
        else out.error = reply.text.empty() ? "no answer" : head_of(reply.text, 200);
        return out;
    }

    json campaign_runner::list()
    {
        json out = json::object();
        {
            std::lock_guard<std::mutex> lock(m_);
            out["running"] = running_;
            out["tool"] = running_tool_;
        }
        json candidates = json::array();
        for (const std::string& m : host_.models()) candidates.push_back(m);
        out["candidates"] = candidates;
        out["claude"] = host_.claude_ready();
        out["measuring"] = host_.measuring();
        json rows = json::array();
        for (const campaign_record& c : db_.campaigns())
        {
            json row = header_of(c);
            json results = json::array();
            for (const campaign_result& r : db_.campaign_results(c.id))
            {
                json one = json::object();
                one["model"] = r.model;
                one["state"] = r.state;
                for (const char* k : { "phase", "done", "total" }) one[k] = std::as_const(r.data)[k];
                if (r.data["grade"].is_object()) one["level"] = std::as_const(r.data)["grade"]["level"];
                results.push_back(one);
            }
            row["results"] = results;
            rows.push_back(row);
        }
        out["campaigns"] = rows;
        return out;
    }

    bool campaign_runner::detail(const std::string& id, json& out)
    {
        campaign_record c;
        if (!db_.find_campaign(id, c)) return false;
        out = header_of(c);
        json results = json::array();
        for (const campaign_result& r : db_.campaign_results(id))
        {
            json one = r.data.is_object() ? r.data : json::object();
            one["model"] = r.model;
            one["state"] = r.state;
            results.push_back(one);
        }
        out["results"] = results;
        return true;
    }

    bool campaign_runner::report(const std::string& id, const std::string& model, report_source& out, campaign_refusal& refusal)
    {
        campaign_record c;
        if (!db_.find_campaign(id, c))
        {
            refusal = refuse(404, "not_found", "Cette campagne n'existe pas.");
            return false;
        }
        const std::vector<campaign_result> results = db_.campaign_results(id);
        const auto found = std::find_if(results.begin(), results.end(), [&](const campaign_result& r) { return r.model == model; });
        if (found == results.end())
        {
            refusal = refuse(404, "not_found", "Cette campagne n'a pas évalué ce modèle.", "model");
            return false;
        }
        // Pendant l'analyse, la note existe déjà mais la relecture peut encore la changer.
        if (found->state == "pending" || found->state == "running" || !std::as_const(found->data)["grade"].is_object())
        {
            refusal = refuse(409, "no_report", "Ce modèle n'a pas encore de note : il n'y a pas de rapport à rendre.", "model");
            return false;
        }
        probe_set set;
        std::string error, text;
        if (!load_probes(set, error)) log_error("campaigns: " + error);     // sans énoncés, le rapport le dit
        const std::string names = join_path(host_.data_folder, "noms_fr.json");
        if (!read_file(names, text, 1u << 20) || !json::parse(text, out.names, &error))
            log_error("campaigns: cannot read " + names);
        out.campaign = header_of(c);
        out.result = found->data;
        out.result["model"] = found->model;
        out.result["state"] = found->state;
        out.packs = json::array();
        for (const json& p : set.packs) out.packs.push_back(p);
        return true;
    }

    bool campaign_runner::stop(const std::string& id)
    {
        std::lock_guard<std::mutex> lock(m_);
        if (running_.empty() || running_ != id) return false;
        stopping_ = true;
        if (brain_stop_) brain_stop_();
        return true;
    }

    bool campaign_runner::remove(const std::string& id, campaign_refusal& refusal)
    {
        std::lock_guard<std::mutex> lock(m_);
        campaign_record c;
        if (!db_.find_campaign(id, c))
        {
            refusal = refuse(404, "not_found", "Cette campagne n'existe pas.");
            return false;
        }
        if (running_ == id)
        {
            refusal = refuse(409, "campaign_running", "Arrêtez la campagne avant de la supprimer.");
            return false;
        }
        db_.delete_campaign(id);
        return true;
    }

    bool campaign_runner::run_tool(const json& body, const std::function<bool()>& gone, json& out, campaign_refusal& refusal)
    {
        const std::string model = body["model"].str(""), tool = body["tool"].str("");
        const std::vector<std::string> loaded = host_.models();
        if (std::find(loaded.begin(), loaded.end(), model) == loaded.end())
        {
            refusal = refuse(400, "model_not_loaded", "Ce modèle n'est pas chargé.", "model");
            return false;
        }
        bool known = false;
        for (const json& t : evaluator_catalogue().elements()) known = known || t["name"].str("") == tool;
        if (!known)
        {
            refusal = refuse(400, "unknown_tool", "Cet outil n'est pas au catalogue.", "tool");
            return false;
        }
        const json arguments = body.contains("arguments") ? body["arguments"] : json::object();
        if (!arguments.is_object())
        {
            refusal = refuse(400, "invalid_arguments", "Les arguments d'un outil sont un objet.", "arguments");
            return false;
        }
        if (host_.measuring())
        {
            refusal = refuse(409, "measure_running", "La mesure de la semaine tourne : un outil la fausserait. "
                "Relancez-le quand elle est finie.");
            return false;
        }
        {
            std::lock_guard<std::mutex> lock(m_);
            if (ending_)
            {
                refusal = refuse(503, "stopping", "Le service s'arrête.");
                return false;
            }
            if (!running_.empty())
            {
                refusal = refuse(409, "campaign_running", "Une campagne tourne déjà.");
                return false;
            }
            if (!running_tool_.empty())
            {
                refusal = refuse(409, "tool_running", "Un outil d'évaluation tourne déjà.");
                return false;
            }
            stopping_ = false;
            running_tool_ = tool;
        }
        // La place se rend quoi qu'il arrive, et le guetteur est fini avant : il n'arrête jamais ce qui vient après.
        struct holder
        {
            campaign_runner& runner;
            std::mutex m;
            std::condition_variable wake;
            bool over = false;
            std::thread watcher;

            ~holder()
            {
                {
                    std::lock_guard<std::mutex> lock(m);
                    over = true;
                }
                wake.notify_all();
                if (watcher.joinable()) watcher.join();
                std::lock_guard<std::mutex> lock(runner.m_);
                runner.running_tool_.clear();
                runner.tool_ended_.notify_all();
            }
        } hold{ *this, {}, {}, false, {} };
        hold.watcher = std::thread([this, &hold, &gone]() {
            std::unique_lock<std::mutex> lock(hold.m);
            while (!hold.wake.wait_for(lock, std::chrono::milliseconds(500), [&hold]() { return hold.over; }))
                if (gone && gone()) stopping_ = true;
        });
        log_info("campaigns: tool " + tool + " on " + model);
        const auto started = std::chrono::steady_clock::now();
        try
        {
            out = run_evaluator(tool, arguments, [&](const evaluator_question& q) { return investigate(nullptr, model, q); }, host_.sources);
        }
        catch (const stop_asked&)
        {
            log_info("campaigns: tool " + tool + " stopped");
            refusal = refuse(503, "stopped", "L'outil a été arrêté avant la fin.");
            return false;
        }
        out["seconds"] = std::round(std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count() * 10) / 10;
        return true;
    }

    bool weekly_measure_running()
    {
        int mib[4] = { CTL_KERN, KERN_PROC, KERN_PROC_UID, static_cast<int>(getuid()) };
        size_t size = 0;
        if (sysctl(mib, 4, nullptr, &size, nullptr, 0) != 0) return false;
        std::vector<kinfo_proc> processes(size / sizeof(kinfo_proc) + 32);
        size = processes.size() * sizeof(kinfo_proc);
        if (sysctl(mib, 4, processes.data(), &size, nullptr, 0) != 0) return false;
        processes.resize(size / sizeof(kinfo_proc));
        const auto last = [](const std::string& path) { return path.substr(path.rfind('/') + 1); };
        std::vector<char> buffer;
        for (const kinfo_proc& p : processes)
        {
            // Un script tourne dans son interprète : seuls les shells sont à regarder.
            const std::string name = p.kp_proc.p_comm;
            if (name != "bash" && name != "sh" && name != "zsh") continue;
            int args[3] = { CTL_KERN, KERN_PROCARGS2, p.kp_proc.p_pid };
            size_t n = 0;
            if (sysctl(args, 3, nullptr, &n, nullptr, 0) != 0 || n <= sizeof(int)) continue;
            buffer.assign(n, 0);
            if (sysctl(args, 3, buffer.data(), &n, nullptr, 0) != 0 || n <= sizeof(int)) continue;
            // Le nombre d'arguments, le chemin du programme, des zéros, puis les arguments.
            int argc = 0;
            std::memcpy(&argc, buffer.data(), sizeof(int));
            size_t i = sizeof(int);
            while (i < n && buffer[i]) ++i;
            while (i < n && !buffer[i]) ++i;
            for (int a = 0; a < argc && i < n; ++a)
            {
                const size_t start = i;
                while (i < n && buffer[i]) ++i;
                const std::string arg(buffer.data() + start, i - start);
                ++i;
                if (a == 0 || (!arg.empty() && arg[0] == '-')) continue;
                // Le premier argument qui n'est pas une option est le script ; le reste ne compte pas.
                if (last(arg) == "bench_hebdo.sh" || last(arg) == "bench_modeles.sh") return true;
                break;
            }
        }
        return false;
    }

}
