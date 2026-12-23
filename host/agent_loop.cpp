// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.
#include "agent_loop.h"

#include <stdexcept>
#include <utility>

#include "titles.h"

namespace gulliver
{
    agent_loop::next agent_loop::step_done(const std::string& content, std::vector<agent_loop_call> calls,
        const std::string& finish)
    {
        steps_.push_back(std::move(calls));
        at_ = 0;
        std::vector<agent_loop_call>& now = steps_.back();
        // Les appels qu'un modèle écrit encore une fois les outils arrêtés ne s'exécutent pas.
        if (!stopped_.empty())
        {
            for (agent_loop_call& c : now) c.status = "skipped";
            // Une étape qui ne fait qu'appeler fait passer la suivante sans outils ; les autres terminent.
            if (now.empty() || closing_ || !js_trim(content).empty()) return next::end;
            closing_ = true;
            return next::step;
        }
        if (tools_ && !now.empty() && (finish == "tool_calls" || finish == "stop")) return next::run_calls;
        return next::end;
    }

    void agent_loop::call_done(const std::string& reply, bool ok, bool aborted)
    {
        if (steps_.empty() || at_ >= steps_.back().size()) throw std::logic_error("no tool call is waiting for a result");
        const bool twin = reply == "duplicate";
        const bool refused = reply == "repeat" || reply == "budget";
        if (refused)
        {
            // Une recherche au-delà du budget arrête les outils aussitôt, les autres appels refusés au second.
            ++refusals_;
            if (stopped_.empty() && (reply == "budget" || refusals_ > 1)) stopped_ = reply;
        }
        if (!refused && !twin) executed_.push_back({ steps_.size() - 1, at_, ok });
        agent_loop_call& c = steps_.back()[at_++];
        c.ok = ok;
        c.status = aborted ? "stopped" : refused || twin ? "skipped" : "done";
    }

    agent_loop::next agent_loop::calls_done()
    {
        if (steps_.empty() || at_ != steps_.back().size()) throw std::logic_error("a tool call still waits for its result");
        // La dernière étape permise arrête les outils, pour que le modèle réponde avec ce que ses appels ont donné.
        if (steps_.size() >= max_steps_ && stopped_.empty())
        {
            limit_ = true;
            stopped_ = "limit";
        }
        return next::step;
    }

    void agent_loop::finish()
    {
        for (auto& step : steps_)
            for (agent_loop_call& c : step)
                if (c.status == "pending") c.status = "stopped";
    }
}
