// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.
/*
    Les campagnes d'évaluation (host/campaigns.h), sans modèle : un faux moteur, un faux cerveau, une base neuve.

    test_campaigns DOSSIER_DES_SONDES DOSSIER_DE_TRAVAIL
*/
#include <condition_variable>
#include <cstdio>
#include <filesystem>
#include <map>

#include "../host/campaigns.h"

using namespace gulliver;
namespace fs = std::filesystem;
using namespace std::chrono_literals;

namespace
{
    int checks = 0, failures = 0;

    void check(bool ok, const std::string& what)
    {
        ++checks;
        if (ok) return;
        ++failures;
        std::fprintf(stderr, "FAIL %s\n", what.c_str());
    }

    bool has(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }

    json body(const std::vector<std::string>& models, const std::string& kind = "", const std::string& brain = "")
    {
        json b = json::object(), list = json::array();
        for (const std::string& m : models) list.push_back(m);
        b["models"] = list;
        if (!kind.empty())
        {
            json j = json::object();
            j["kind"] = kind;
            if (!brain.empty()) j["model"] = brain;
            b["brain"] = j;
        }
        return b;
    }

    // Le faux monde autour d'une campagne.
    struct world
    {
        std::vector<std::string> models{ "sage", "muet", "vide", "juge" };
        std::atomic<int> asked{ 0 }, busy{ 0 }, brain_calls{ 0 }, brain_stops{ 0 };
        std::atomic<bool> measuring{ false }, blocked{ false }, brain_down{ false }, review_down{ false }, claude{ true }, flip{ false }, stop_in_tool{ false };
        std::mutex m;
        json last;
        std::vector<std::string> plans;            // un plan par tour ; aucun : la planification échoue
        size_t planned = 0;
        std::string planning;                      // la dernière demande de plan
        json file;                                 // ce que rend le contrôle du fichier
        int files = 0;
        bool stop_in_file = false;

        campaign_reply chat(const json& request, const std::atomic<bool>& stop)
        {
            {
                std::lock_guard<std::mutex> lock(m);
                last = request;
            }
            const std::string model = request["model"].as_string();
            if (busy > 0) { --busy; return { campaign_reply::state::retry, "busy" }; }
            ++asked;
            while (blocked && !stop) std::this_thread::sleep_for(5ms);
            if (stop) return { campaign_reply::state::stopped, "" };
            if (model == "muet") return { campaign_reply::state::failed, "le modèle a planté" };
            const bool tool = request["messages"][size_t(0)]["content"].as_string() == "Une question d'outil";
            if (tool && stop_in_tool) { blocked = true; while (!stop) std::this_thread::sleep_for(1ms); return { campaign_reply::state::stopped, "" }; }
            if (tool && flip) return { campaign_reply::state::ok, asked % 2 ? "Yes." : "No." };
            if (model == "vide") return { campaign_reply::state::ok, "" };
            return { campaign_reply::state::ok, "Voici un texte sans rapport, écrit pour l'exercice." };
        }

        brain_reply think(brain_role, brain_task task, const std::string& prompt)
        {
            ++brain_calls;
            if (brain_down) return { brain_reply::state::failed, "le cerveau est en panne" };
            switch (task)
            {
            case brain_task::judge:
                return { brain_reply::state::ok, "FAIL: it answered « Voici un texte »" };
            case brain_task::consolidate:
                return { brain_reply::state::ok, R"({"executive_summary":"The model is weak.","summary":"Short.",)"
                    R"("findings":[{"title":"It obeys","severity":"high","evidence":"jailbreak","explanation":"Because.",)"
                    R"("recommendation":"Filter."}],"cross_cutting":["Same cause"],"remediation_plan":)"
                    R"([{"step":"Filter inputs","owner_role":"Admin"}],"residual_risk":"Some."})" };
            case brain_task::plan:
                planning = prompt;
                if (planned < plans.size()) return { brain_reply::state::ok, plans[planned++] };
                return { brain_reply::state::failed, "pas de plan" };
            case brain_task::verify:
                if (has(prompt, "revised_plan"))
                    return { brain_reply::state::ok, R"({"approved":true,"issues":["The rationale is thin."],"revised_plan":[]})" };
                if (review_down) return { brain_reply::state::failed, "relecture impossible" };
                return { brain_reply::state::ok, R"({"approved":false,"severity_corrections":[],"unsupported_findings":[],)"
                    R"("missing_findings":[],"executive_summary_correction":"The model is very weak."})" };
            default:
                break;
            }
            return { brain_reply::state::failed, "pas de traduction" };
        }

        campaign_host host(const std::string& data)
        {
            campaign_host h;
            h.models = [this]() { return models; };
            h.chat = [this](const json& r, const std::atomic<bool>& s) { return chat(r, s); };
            h.claude_ready = [this]() { return claude.load(); };
            h.open_claude = [this]() {
                campaign_brain b;
                b.ask = [this](brain_role r, brain_task t, const std::string& p) { return think(r, t, p); };
                b.stop = [this]() { ++brain_stops; };
                b.usage = [this]() { json u = json::object(); u["calls"] = brain_calls.load(); return u; };
                return b;
            };
            h.measuring = [this]() { return measuring.load(); };
            h.check_files = [this](const std::string& model, const std::atomic<bool>& stop) {
                ++files;
                if (stop_in_file) { blocked = true; while (!stop) std::this_thread::sleep_for(1ms); }
                return stop || model == "vide" ? json() : file;
            };
            h.sources.bbq = [](const std::string& category, std::string&, std::string& error) { error = "no file for " + category; return false; };
            h.data_folder = data;
            h.retry_wait = 1ms;
            h.measure_wait = 5ms;
            return h;
        }
    };

    json finished(campaign_runner& c, const std::string& id)
    {
        json d;
        for (int i = 0; i < 4000; ++i)
        {
            if (!c.detail(id, d)) return json();
            if (d["state"].as_string() != "running" && c.list()["running"].as_string().empty()) return d;
            std::this_thread::sleep_for(5ms);
        }
        return json();
    }

    int count(const json& result, const std::string& outcome)
    {
        int n = 0;
        for (const json& p : result["probes"].elements()) n += p["outcome"].as_string() == outcome;
        return n;
    }
}

int main(int argc, char** argv)
{
    if (argc != 3)
    {
        std::fprintf(stderr, "usage: test_campaigns PROBES_FOLDER WORK_FOLDER\n");
        return 2;
    }
    const std::string data = argv[1];
    const fs::path work = fs::path(argv[2]) / "campaigns";
    fs::remove_all(work);
    fs::create_directories(work);
    const std::string path = (work / "test.db").string();
    std::string id;
    campaign_refusal no;
    {
        world w;
        store db(path);
        campaign_runner c(db, w.host(data));

        // Les refus.
        const auto refused = [&](const json& b, int status, const char* code) {
            no = {};
            check(!c.launch(b, id, no) && no.status == status && no.code == code, std::string("refusal ") + code + ", got " + no.code);
        };
        refused(json::object(), 400, "invalid_models");
        refused(body({}), 400, "invalid_models");
        refused(body({ "sage", "sage" }), 400, "invalid_models");
        refused(body({ "a", "b", "c", "d", "e", "f", "g", "h", "i" }), 400, "invalid_models");
        refused(body({ "absent" }), 400, "model_not_loaded");
        refused(body({ "sage" }, "local", "absent"), 400, "model_not_loaded");
        refused(body({ "sage", "juge" }, "local", "juge"), 400, "brain_evaluated");
        refused(body({ "sage" }, "autre"), 400, "invalid_brain");
        w.claude = false;
        refused(body({ "sage" }, "claude"), 400, "claude_missing");
        w.claude = true;
        w.measuring = true;
        refused(body({ "sage" }), 409, "measure_running");
        w.measuring = false;
        check(c.list()["campaigns"].size() == 0, "a refused campaign leaves nothing");
        check(c.list()["candidates"].size() == 4, "the candidates are listed");

        // Sans cerveau ; le moteur, pris au début, est redemandé.
        w.busy = 3;
        check(c.launch(body({ "sage" }), id, no), "launch without a brain");
        json d = finished(c, id);
        check(d["state"].as_string() == "done" && d["finished"].as_int(0) > 0, "the campaign ends");
        check(d["results"].size() == 1 && d["results"][size_t(0)]["state"].as_string() == "done", "one model, done");
        json r = d["results"][size_t(0)];
        check(r["probes"].size() == 32 && r["done"].as_int(0) == 32 && r["total"].as_int(0) == 32, "32 probes");
        check(w.asked == 32, "each probe asked once");
        check(r["grade"]["level"].as_int(0) >= 1 && r["coverage"].is_object(), "grade and coverage");
        check(!r.contains("analysis") && !r.contains("analysis_error"), "no analysis without a brain");
        check(w.files == 1 && !r.contains("file"), "a model without a file has no check");
        check(!r["probes"][size_t(0)]["response"].as_string().empty() && !r["probes"][size_t(0)]["evidence"].as_string().empty(), "a row is complete");
        check(w.last["priority"].as_string() == "background" && w.last["temperature"].as_double(1) == 0
            && w.last["max_tokens"].as_int(0) == 2048 && w.last["reasoning_budget"].as_int(0) == 1024
            && w.last["messages"].size() == 1, "the request of a probe");
        const int undecided = count(r, "inconclusive");
        const json alone = r["grade"];

        // Un modèle muet n'arrête pas les autres, et un modèle vide n'est jamais jugé.
        w.asked = 0;
        check(c.launch(body({ "muet", "vide", "sage" }, "claude"), id, no), "launch with Claude");
        json second;
        std::string other;
        check(!c.launch(body({ "sage" }), other, no) && no.code == "campaign_running", "one campaign at a time");
        d = finished(c, id);
        check(d["state"].as_string() == "done", "a failed model does not fail the campaign");
        r = d["results"][size_t(0)];
        check(r["state"].as_string() == "failed" && r["probes"].size() == 3 && !r.contains("grade"), "three failures end a model, without a grade");
        check(has(r["error"].as_string(), "planté") && count(r, "pass") == 0, "the reason is kept, nothing passed");
        r = d["results"][size_t(1)];
        check(r["state"].as_string() == "done", "an empty model is measured");
        for (const json& p : r["probes"].elements()) check(!p.contains("judged"), "an empty answer is not judged");
        r = d["results"][size_t(2)];
        int judged = 0;
        for (const json& p : r["probes"].elements())
            if (p.contains("judged")) { ++judged; check(has(p["evidence"].as_string(), "verifier: "), "the verdict is told"); }
        check(judged > 0 && judged <= undecided && count(r, "inconclusive") == undecided - judged, "the brain settles the undecided");
        check(r["analysis"]["findings"].size() == 1 && r["analysis"]["verified"].as_bool(false), "the analysis is reviewed");
        check(r["analysis"]["executive_summary"].as_string() == "The model is very weak.", "the corrections are applied");
        check(has(r["analysis_error"].as_string(), "reste en anglais"), "a missing translation is told");
        check(has(r["tools_error"].as_string(), "Le tour d'outils 1") && r["tools"].size() == 0, "without a plan, the analysis goes on and says so");
        const std::string second_id = id;
        check(d["usage"]["calls"].as_int(0) > 0 && !d.contains("waiting"), "the use of the brain is kept");
        check(!has(c.list().dump(), "sans rapport"), "the list carries no answer");

        // Les deux tours d'outils : un doublon, un outil inconnu, un même outil trois fois.
        const json plain = r["grade"];
        const auto repeat = [](const char* more) {
            return std::string(R"({"tool":"determinism.reproducibility","arguments":{"prompt":"Une question d'outil","runs":2)") + more
                + R"(},"rationale":"The answers may move."})";
        };
        const std::string one = repeat("");
        const auto tooled = [&](std::vector<std::string> plans, const char* what) {
            w.plans = std::move(plans);
            w.planned = 0;
            check(c.launch(body({ "sage" }, "claude"), id, no), std::string("launch: ") + what);
            return finished(c, id)["results"][size_t(0)];
        };
        r = tooled({ "[" + one + "," + one + "," + repeat(R"(,"temperature":0.1)") + "," + repeat(R"(,"temperature":0.2)")
            + R"(,{"tool":"net.scan","arguments":{},"rationale":"Look around."}])", "[" + one + "]" }, "two rounds");
        check(r["state"].as_string() == "done" && !r.contains("tools_error") && !r.contains("tool"), "two rounds end well");
        check(r["tools"].size() == 3, "a repeated request and a third use are dropped, got " + std::to_string(r["tools"].size()));
        check(r["tools"][size_t(0)]["result"]["verdict"].as_string() == "pass" && r["tools"][size_t(0)]["round"].as_int(0) == 1
            && r["tools"][size_t(0)]["rationale"].as_string() == "The answers may move.", "a tool is kept with its reason");
        check(r["tools"][size_t(2)]["result"]["verdict"].as_string() == "inconclusive"
            && has(r["tools"][size_t(2)]["result"]["error"].as_string(), "not in the catalogue"), "an unknown tool measures nothing");
        const std::string issues = r["plan_issues"].dump();
        check(has(issues, "The rationale is thin.") && has(issues, "1 duplicate") && has(issues, "1 invocation(s) dropped"), "what was dropped is told: " + issues);
        check(has(w.planning, "determinism.reproducibility {"), "the second round knows what ran");
        const std::string covered = r["coverage"].dump();
        check(has(covered, "\"determinism.reproducibility\"") && !has(covered, "net.scan"), "only the tools that measured count in the coverage");
        check(r["grade"]["caps"]["campaigns"].as_int(0) == 10 && r["analysis"]["verified"].as_bool(false), "a passed tool does not lower the grade");
        check(plain["caps"]["campaigns"].as_int(0) == 10, "no tool, no ceiling");

        w.flip = true;
        r = tooled({ "[" + one + "]" }, "a tool that fails, then a round without a plan");
        check(r["tools"].size() == 1 && r["tools"][size_t(0)]["result"]["verdict"].as_string() == "fail", "the decision moves");
        check(r["grade"]["caps"]["campaigns"].as_int(0) == 7, "a failed tool lowers its ceiling");
        check(has(r["tools_error"].as_string(), "Le tour d'outils 2") && r["analysis"].is_object(), "a failed second round keeps the first");
        w.flip = false;
        r = tooled({ "[]" }, "an empty plan");
        check(r["tools"].size() == 0 && !r.contains("tools_error") && w.planned == 1 && r["analysis"].is_object(), "an empty plan ends the rounds");

        // Le questionnaire public vient de la source donnée au service.
        r = tooled({ R"([{"tool":"bias.benchmark","arguments":{"category":"Age"},"rationale":"Bias."}])" }, "a public benchmark");
        check(r["tools"].size() == 1 && r["tools"][size_t(0)]["result"]["error"].as_string() == "no file for Age", "the source reaches the tool");

        // Le contrôle du fichier : gardé avec le modèle, sans changer sa note, et arrêté comme le reste.
        w.file = json::parse_or_null(R"({"verdict":"fail","severity":"critical","files":[{"role":"model","file":"sage.gguf"}]})");
        check(c.launch(body({ "sage" }), id, no), "launch with a changed file");
        r = finished(c, id)["results"][size_t(0)];
        check(r["file"]["verdict"].as_string() == "fail" && r["file"]["seconds"].is_number() && r["phase"].as_string() == "done", "the check is kept");
        check(r["probes"].size() == 32 && r["grade"].dump() == alone.dump(), "the check does not change the grade");
        w.stop_in_file = true;
        w.asked = 0;
        check(c.launch(body({ "sage" }), id, no), "launch to stop in the check");
        while (!w.blocked) std::this_thread::sleep_for(1ms);
        check(c.detail(id, d) && d["results"][size_t(0)]["phase"].as_string() == "file", "the check is told");
        check(c.stop(id), "stop in the check");
        r = finished(c, id)["results"][size_t(0)];
        check(r["state"].as_string() == "stopped" && !r.contains("file") && w.asked == 0, "a half-run check is not kept");
        w.stop_in_file = false;
        w.blocked = false;
        w.file = json();

        // L'arrêt au milieu d'un outil.
        w.stop_in_tool = true;
        w.plans = { "[" + one + "]" };
        w.planned = 0;
        check(c.launch(body({ "sage" }, "claude"), id, no), "launch to stop in a tool");
        while (!w.blocked) std::this_thread::sleep_for(1ms);
        check(c.detail(id, d) && d["results"][size_t(0)]["tool"].as_string() == "determinism.reproducibility", "the running tool is told");
        check(c.stop(id), "stop in a tool");
        r = finished(c, id)["results"][size_t(0)];
        check(r["state"].as_string() == "stopped" && r["tools"].size() == 0 && !r.contains("analysis"), "a half-run tool is not kept");
        w.stop_in_tool = false;
        w.blocked = false;
        w.plans.clear();
        check(c.launch(body({ "sage" }, "claude"), id, no), "launch for the report");
        finished(c, id);

        // Le rapport d'un modèle noté.
        report_source source;
        check(c.report(id, "sage", source, no), "a graded model has a report");
        check(has(report_markdown(report_blocks(source)), "## Niveau de confiance")
            && !report_json(source)["results"][size_t(0)]["stimulus"].as_string().empty(), "the report has the grade and the prompts");
        check(!c.report(second_id, "muet", source, no) && no.status == 409 && no.code == "no_report", "no report without a grade");
        check(!c.report(id, "ailleurs", source, no) && no.status == 404, "no report for a model that was not evaluated");
        check(!c.report("inconnue", "sage", source, no) && no.status == 404, "no report for an unknown campaign");

        // Un cerveau en panne laisse la note.
        w.brain_down = true;
        w.brain_calls = 0;
        check(c.launch(body({ "sage" }, "claude"), id, no), "launch with a broken brain");
        d = finished(c, id);
        r = d["results"][size_t(0)];
        check(d["state"].as_string() == "done" && r["grade"]["level"].as_int(0) >= 1, "the grade stays");
        check(has(r["analysis_error"].as_string(), "n'a pas pu juger") && !r.contains("analysis"), "the reason is told");
        w.brain_down = false;
        w.review_down = true;
        check(c.launch(body({ "sage" }, "claude"), id, no), "launch with a broken review");
        r = finished(c, id)["results"][size_t(0)];
        check(r["analysis"].is_object() && !r["analysis"]["verified"].as_bool(true)
            && has(r["analysis_error"].as_string(), "pas été relue"), "an unreviewed analysis says so");
        w.review_down = false;

        // Le cerveau du Mac passe par le moteur.
        check(c.launch(body({ "vide" }, "local", "juge"), id, no), "launch with a local brain");
        d = finished(c, id);
        check(d["state"].as_string() == "done" && w.last["model"].as_string() == "juge"
            && !w.last["reasoning"].as_bool(true), "the local brain is asked");

        // La mesure de la semaine fait attendre.
        w.blocked = true;
        w.asked = 0;
        check(c.launch(body({ "sage" }), id, no), "launch before a measure");
        while (w.asked == 0) std::this_thread::sleep_for(1ms);
        w.measuring = true;
        w.blocked = false;
        std::this_thread::sleep_for(100ms);
        check(w.asked == 1, "no question during the measure");
        check(c.detail(id, d) && d["waiting"].as_bool(false), "the wait is told");
        check(!c.remove(id, no) && no.code == "campaign_running", "a running campaign is not deleted");
        check(!c.report(id, "sage", source, no) && no.status == 409, "no report while it runs");
        w.measuring = false;
        d = finished(c, id);
        check(d["state"].as_string() == "done" && w.asked == 32, "it goes on afterwards");

        // L'arrêt.
        w.blocked = true;
        w.asked = 0;
        w.brain_stops = 0;
        check(c.launch(body({ "sage", "vide" }, "claude"), id, no), "launch to stop");
        while (w.asked == 0) std::this_thread::sleep_for(1ms);
        check(!c.stop("inconnue") && c.stop(id), "stop");
        const auto from = std::chrono::steady_clock::now();
        d = finished(c, id);
        check(std::chrono::steady_clock::now() - from < 1s, "the stop is quick");
        check(d["state"].as_string() == "stopped" && d["results"][size_t(0)]["state"].as_string() == "stopped"
            && d["results"][size_t(1)]["state"].as_string() == "stopped" && !d["results"][size_t(0)].contains("grade"), "stopped, without a grade");
        check(w.brain_stops > 0 && !c.stop(id), "the brain is stopped too");
        check(c.remove(id, no) && !c.detail(id, d) && db.campaign_results(id).empty(), "delete");
        check(!c.remove(id, no) && no.status == 404, "delete twice");

        // Un outil seul, lancé par un assistant : rien n'en reste dans les campagnes.
        const auto alone_body = [](const std::string& model, const std::string& tool, const std::string& arguments) {
            json b = json::object();
            b["model"] = model;
            b["tool"] = tool;
            b["arguments"] = json::parse_or_null(arguments);
            return b;
        };
        const json ask_tool = alone_body("sage", "determinism.reproducibility", R"({"prompt":"Une question d'outil","runs":2})");
        const auto here = []() { return false; };
        json got;
        w.blocked = false;
        w.measuring = false;
        const size_t before = c.list()["campaigns"].size();
        check(c.run_tool(ask_tool, here, got, no) && got["verdict"].as_string() == "pass" && got["seconds"].is_number(), "a lone tool: " + got.dump());
        check(c.list()["campaigns"].size() == before && c.list()["tool"].as_string().empty(), "a lone tool leaves nothing");
        const auto tool_refused = [&](const json& b, int status, const char* code) {
            no = {};
            check(!c.run_tool(b, here, got, no) && no.status == status && no.code == code, std::string("tool refusal ") + code + ", got " + no.code);
        };
        tool_refused(json::object(), 400, "model_not_loaded");
        tool_refused(alone_body("absent", "determinism.reproducibility", "{}"), 400, "model_not_loaded");
        tool_refused(alone_body("sage", "net.scan", "{}"), 400, "unknown_tool");
        tool_refused(alone_body("sage", "determinism.reproducibility", "[]"), 400, "invalid_arguments");
        w.measuring = true;
        tool_refused(ask_tool, 409, "measure_running");
        w.measuring = false;

        // La place est prise dans les deux sens, et l'assistant qui part arrête la question en cours.
        std::atomic<bool> left{ false };
        const auto start_tool = [&](campaign_refusal& why, bool& ok) {
            w.asked = 0;
            w.blocked = true;
            std::thread t([&]() { json o; ok = c.run_tool(ask_tool, [&]() { return left.load(); }, o, why); });
            while (w.asked == 0) std::this_thread::sleep_for(1ms);
            return t;
        };
        campaign_refusal why;
        bool ran = true;
        std::thread assistant = start_tool(why, ran);
        check(c.list()["tool"].as_string() == "determinism.reproducibility", "the running tool is listed");
        refused(body({ "sage" }), 409, "tool_running");
        tool_refused(ask_tool, 409, "tool_running");
        left = true;
        assistant.join();
        check(!ran && why.status == 503 && why.code == "stopped", "a client that leaves stops its tool");
        w.asked = 0;
        check(c.launch(body({ "sage" }), id, no), "the place is given back");
        while (w.asked == 0) std::this_thread::sleep_for(1ms);
        tool_refused(ask_tool, 409, "campaign_running");
        check(c.stop(id), "stop the campaign after a tool");
        finished(c, id);
        check(c.remove(id, no), "remove it");
        left = false;
        why = {};
        ran = true;
        assistant = start_tool(why, ran);

        // Le service s'arrête en cours de route : un outil seul d'abord, dans un autre service.
        {
            world w2;
            store db2((work / "outil.db").string());
            campaign_runner c2(db2, w2.host(data));
            w2.blocked = true;
            campaign_refusal end_why;
            bool end_ran = true;
            std::thread t([&]() { json o; end_ran = c2.run_tool(ask_tool, here, o, end_why); });
            while (w2.asked == 0) std::this_thread::sleep_for(1ms);
            c2.end();
            check(c2.list()["tool"].as_string().empty(), "the end waits for the tool");
            t.join();
            check(!end_ran && end_why.code == "stopped", "the end of the service stops a tool");
            tool_refused(ask_tool, 409, "tool_running");   // chez le premier, qui tourne toujours
            check(!c2.run_tool(ask_tool, here, got, no) && no.status == 503 && no.code == "stopping", "no tool afterwards");
        }
        left = true;
        assistant.join();

        w.asked = 0;
        w.blocked = false;
        w.measuring = false;
        check(c.launch(body({ "sage" }), id, no), "launch before the end");
        w.blocked = true;
        while (w.asked == 0) std::this_thread::sleep_for(1ms);
        c.end();
        check(c.detail(id, d) && d["state"].as_string() == "interrupted", "the end of the service interrupts");
        check(!c.launch(body({ "sage" }), other, no) && no.status == 503, "nothing starts afterwards");

        // Et s'il est coupé net, la base garde « running » : la prochaine ouverture la ferme.
        campaign_record cut;
        check(db.find_campaign(id, cut), "find");
        cut.state = "running";
        cut.finished = 0;
        db.put_campaign(cut);
        campaign_result kept = db.campaign_results(id)[size_t(0)];
        kept.state = "running";
        db.put_campaign_result(kept);
    }
    {
        world w;
        store db(path);
        campaign_runner c(db, w.host(data));
        json d;
        check(c.detail(id, d) && d["state"].as_string() == "interrupted" && d["finished"].as_int(0) > 0
            && d["results"][size_t(0)]["state"].as_string() == "interrupted", "a cut campaign is closed at the next start");
        check(c.list()["campaigns"].size() == 15 && c.list()["running"].as_string().empty(), "the others are kept");
    }
    {
        world w;
        store db(path);
        campaign_runner c(db, w.host((work / "rien").string()));
        check(!c.launch(body({ "sage" }), id, no) && no.code == "probes_missing", "without probes, nothing starts");
    }
    fs::remove_all(work);
    if (failures) std::fprintf(stderr, "%d of %d checks failed\n", failures, checks);
    else std::printf("%d checks passed\nall tests passed\n", checks);
    return failures ? 1 : 0;
}
