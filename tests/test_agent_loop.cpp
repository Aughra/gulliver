// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.

/*
    La décision de la boucle de l'agent (host/agent_loop.h).

        test_agent_loop [web/js]      les contrôles ; avec le dossier de la page, le nombre d'étapes permis est aussi
                                      comparé au sien (state.js)
        test_agent_loop --cas f.json  [{tools, steps: [{content, finish, broken, calls: [{reply, ok, abort}]}]}] ->
                                      les décisions de chaque réponse en JSON, pour les comparer à runTurn de la page
                                      (web/js/generation.js)
*/

#include <cstdio>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <string>
#include <vector>

#include "../common/json.h"
#include "../host/agent_loop.h"

using namespace gulliver;

static int failures = 0;

static void check(bool ok, const char* what)
{
    std::printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) ++failures;
}

static std::string read_text(const std::string& path)
{
    std::ifstream in(path, std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
}

static std::vector<agent_loop_call> calls(size_t n)
{
    return std::vector<agent_loop_call>(n, agent_loop_call{ "search_web", "{}" });
}

// Une réponse écrite d'avance, jouée comme la page la joue ; un modèle à court d'étapes écrit « fin ».
static json play(const json& one)
{
    agent_loop loop(one["tools"].as_bool(false));
    json asked = json::array();
    std::string end = "done";
    bool aborted = false;
    for (size_t at = 0; ; ++at)
    {
        asked.push_back(loop.with_tools());
        if (aborted)
        {
            end = "cancelled";
            loop.step_done("", {}, "");
            break;
        }
        const bool written = at < one["steps"].size();
        const json step = written ? one["steps"][at] : json::object();
        std::vector<agent_loop_call> wanted;
        if (written) wanted = calls(step["calls"].size());
        if (written && step["broken"].as_bool(false))
        {
            // Le flux s'est coupé : l'étape reste telle qu'elle est, sans décision.
            end = "error";
            break;
        }
        agent_loop::next next = loop.step_done(written ? step["content"].as_string() : "fin", wanted,
            written ? step["finish"].as_string() : "stop");
        if (next == agent_loop::next::run_calls)
        {
            for (const json& c : step["calls"].elements())
            {
                if (aborted) break;
                aborted = c["abort"].as_bool(false);
                loop.call_done(c["reply"].as_string(), c["ok"].as_bool(false), aborted);
            }
            if (aborted && loop.steps().back().back().status == "pending")
            {
                end = "cancelled";
                break;
            }
            next = loop.calls_done();
        }
        if (next == agent_loop::next::end) break;
    }
    loop.finish();
    json out = json::object(), status = json::array(), ran = json::array();
    for (const auto& step : loop.steps())
    {
        json line = json::array();
        for (const auto& c : step) line.push_back(c.status);
        status.push_back(line);
    }
    if (end == "error") status.push_back(json::array());
    for (const auto& e : loop.executed())
    {
        json line = json::array();
        line.push_back(static_cast<int64_t>(e.step));
        line.push_back(static_cast<int64_t>(e.call));
        line.push_back(e.ok);
        ran.push_back(line);
    }
    out["asked"] = asked;
    out["status"] = status;
    out["executed"] = ran;
    out["limit"] = loop.limit_reached();
    out["stopped"] = end == "done" ? loop.tools_stopped() : std::string();
    out["end"] = end;
    return out;
}

int main(int argc, char** argv)
{
    if (argc > 2 && std::string(argv[1]) == "--cas")
    {
        json cases;
        if (!json::parse(read_text(argv[2]), cases))
        {
            std::fprintf(stderr, "test_agent_loop: unreadable %s\n", argv[2]);
            return 2;
        }
        json out = json::array();
        for (const json& one : cases.elements()) out.push_back(play(one));
        const std::string text = out.dump();
        std::fwrite(text.data(), 1, text.size(), stdout);
        return 0;
    }

    using next = agent_loop::next;
    {
        agent_loop l(false);
        check(!l.with_tools() && l.step_done("", calls(1), "tool_calls") == next::end, "without tools no call runs");
        l.finish();
        check(l.steps()[0][0].status == "stopped", "a call that never ran ends stopped");
    }
    {
        agent_loop l(true);
        check(l.with_tools() && l.step_done("Bonjour.", {}, "stop") == next::end, "a step without calls ends the answer");
    }
    {
        agent_loop l(true);
        check(l.step_done("", calls(1), "length") == next::end, "calls of a cut step do not run");
        agent_loop m(true);
        check(m.step_done("", calls(1), "") == next::end, "calls of a step without an end do not run");
    }
    {
        agent_loop l(true);
        check(l.step_done("Je cherche.", calls(2), "stop") == next::run_calls, "calls run whatever text comes with them");
        l.call_done("done", true);
        l.call_done("page", false);
        check(l.calls_done() == next::step && l.executed().size() == 2 && !l.executed()[1].ok, "their results are kept");
        l.step_done("", calls(2), "tool_calls");
        l.call_done("repeat", false);
        l.call_done("duplicate", true);
        l.calls_done();
        check(l.with_tools() && l.tools_stopped().empty() && l.executed().size() == 2,
            "one refused call and a twin do not stop the tools");
        l.step_done("", calls(1), "tool_calls");
        l.call_done("repeat", false);
        l.calls_done();
        check(l.tools_stopped() == "repeat" && l.with_tools(), "a second refused call stops them, the prompt keeps them");
        check(l.step_done(" \n\xC2\xA0", calls(2), "tool_calls") == next::step && !l.with_tools(),
            "a step that only calls is followed by one without tools");
        check(l.steps().back()[1].status == "skipped", "its calls are skipped");
        check(l.step_done("", calls(1), "tool_calls") == next::end, "the step without tools is the last one");
    }
    {
        agent_loop l(true);
        l.step_done("", calls(1), "tool_calls");
        l.call_done("budget", false);
        l.calls_done();
        check(l.tools_stopped() == "budget", "a search beyond the budget stops the tools at once");
        check(l.step_done("Voici.", calls(1), "tool_calls") == next::end, "a step that writes then ends the answer");
    }
    {
        agent_loop l(true, 2);
        for (int i = 0; i < 2; ++i)
        {
            check(!l.limit_reached() && l.step_done("", calls(1), "tool_calls") == next::run_calls, "a step within the limit runs");
            l.call_done("done", true);
            l.calls_done();
        }
        check(l.limit_reached() && l.tools_stopped().empty(), "the last step allowed stops the tools");
    }
    {
        agent_loop l(true);
        l.step_done("", calls(2), "tool_calls");
        l.call_done("done", true, true);
        bool refused = false;
        try { l.calls_done(); }
        catch (const std::logic_error&) { refused = true; }
        l.finish();
        check(refused && l.steps()[0][0].status == "stopped" && l.steps()[0][1].status == "stopped",
            "a stopped answer leaves its calls stopped");
        agent_loop none(true);
        refused = false;
        try { none.call_done("done", true); }
        catch (const std::logic_error&) { refused = true; }
        check(refused, "a result without a call is refused");
    }
    if (argc > 1)
        check(read_text(std::string(argv[1]) + "/state.js").find("export const maxAgentSteps = " + std::to_string(agent_max_steps) + ";")
            != std::string::npos, "the page allows as many steps");
    std::printf(failures ? "\n%d checks failed\n" : "\nall checks passed\n", failures);
    return failures ? 1 : 0;
}
