// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.

// L'instantané du tableau de bord (web/tableau/, docs/plan-monitoring.md) : le moteur, les demandes et le matériel.
#include "service.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "../common/system_info.h"
#include "../common/version.h"
#include "thermal.h"

namespace gulliver
{
    json service::hardware_state(bool tick)
    {
        // Appelée sous state_m_.
        const auto now = std::chrono::steady_clock::now();
        const double gap = std::chrono::duration<double>(now - counters_at_).count();
        // Hors du flux (GET /state), une mesure sur moins d'une demi-seconde ne voudrait rien dire.
        if (hardware_.is_null() || (tick && gap >= 0.5) || gap >= 2)
        {
            const machine_counters c = read_machine_counters();
            const chip_thermal t = read_chip_thermal();
            const memory_info mem = read_memory_info();
            json h = json::object();
            h["t"] = now_unix();
            // Un processeur et un disque se mesurent entre deux lectures : pas à la première, ni après un long sommeil.
            const bool known = counters_at_.time_since_epoch().count() != 0 && gap < 30;
            if (known && c.cpu_total > counters_.cpu_total)
                h["cpu"] = 100.0 * static_cast<double>(c.cpu_busy - counters_.cpu_busy)
                    / static_cast<double>(c.cpu_total - counters_.cpu_total);
            if (known && c.disk_read >= counters_.disk_read)
                h["disk_read"] = static_cast<double>(c.disk_read - counters_.disk_read) / gap;
            if (c.gpu >= 0) h["gpu"] = c.gpu;
            if (c.watts > 0) h["watts"] = c.watts;
            if (t.max_c > 0) h["chip"] = t.max_c;
            h["memory_used"] = static_cast<unsigned long long>(mem.total - std::min(mem.total, mem.available));
            counters_ = c;
            counters_at_ = now;
            hardware_history_.push_back(h);
            while (hardware_history_.size() > 60) hardware_history_.pop_front();
            h["memory_total"] = static_cast<unsigned long long>(mem.total);
            h["thermal_state"] = t.state;
            hardware_ = h;
        }
        json out = hardware_;
        json list = json::array();
        for (const json& h : hardware_history_) list.push_back(h);
        out["history"] = list;
        return out;
    }

    json service::experts_map(bool tick)
    {
        // Appelée sous state_m_, à chaque seconde du flux.
        if (!tick && !experts_.is_null()) return experts_;
        json query = json::object();
        query["op"] = "experts";
        const json all = engine_.query(query)["models"];
        if (all.size() == 0) return experts_ = json();
        // Le modèle suivi reste, sauf si un autre vient d'écrire et pas lui.
        const json* chosen = nullptr;
        for (const auto& m : all.elements())
            if (m["model"].as_string() == std::as_const(experts_)["model"].as_string()) chosen = &m;
        if (!chosen) chosen = &all[size_t{0}];
        const auto wrote = [&](const json& m) { return m["sum"].as_int(0) != expert_sums_[m["model"].as_string()]; };
        if (!wrote(*chosen))
            for (const auto& m : all.elements())
                if (wrote(m)) chosen = &m;
        for (const auto& m : all.elements()) expert_sums_[m["model"].as_string()] = m["sum"].as_int(0);

        json o = json::object();
        for (const char* k : { "model", "total", "layers", "layer", "expert" }) o[k] = (*chosen)[k];
        const json& uses = (*chosen)["uses"];
        const size_t n = uses.size();
        const auto now = std::chrono::steady_clock::now();
        const double gap = std::max(1e-3, std::chrono::duration<double>(now - experts_at_).count());
        const bool same = expert_uses_.size() == n && o["model"].as_string() == std::as_const(experts_)["model"].as_string();
        if (!same)
        {
            expert_uses_.assign(n, 0);
            expert_recent_.assign(n, 0);
        }
        json recent = json::array(), routed = json::array();
        for (size_t i = 0; i < n; ++i)
        {
            const double u = uses[i].as_double(0);
            // Un compte qui recule est celui d'un modèle rechargé.
            const double more = !same ? 0 : u >= expert_uses_[i] ? u - expert_uses_[i] : u;
            expert_uses_[i] = u;
            expert_recent_[i] = expert_recent_[i] * std::pow(0.85, gap) + more;
            recent.push_back(std::round(100 * expert_recent_[i]) / 100);
            routed.push_back(std::round(10 * more / gap) / 10);
        }
        experts_at_ = now;
        o["recent"] = recent;
        o["routed"] = routed;
        return experts_ = o;
    }

    std::string service::state_signature()
    {
        json query = json::object();
        query["op"] = "stats";
        query["detail"] = true;
        const json stats = engine_.running() ? engine_.query(query) : json::object();
        std::string s = std::to_string(book_.revision()) + "/" + starting_phase();
        for (const auto& m : stats["models"].elements())
        {
            s += "/" + m["id"].as_string() + ":" + std::to_string(m["active"].as_int(0)) + ":" + std::to_string(m["waiting"].as_int(0));
            for (const auto& r : m["requests"].elements()) s += "," + r["phase"].as_string();
        }
        std::lock_guard<std::mutex> lock(m_);
        for (const auto& kv : load_state_) s += "/" + kv.first + "=" + kv.second;
        return s;
    }

    json service::state(bool tick, bool remote)
    {
        std::lock_guard<std::mutex> only(state_m_);
        json o = json::object();
        o["time"] = now_unix();
        o["started_at"] = static_cast<long long>(started_at_);
        o["version"] = GULLIVER_VERSION;
        const std::string starting = starting_phase();
        o["state"] = starting.empty() ? "ready" : "starting";

        json query = json::object();
        query["op"] = "stats";
        query["detail"] = true;
        const bool running = engine_.running();
        const json stats = running ? engine_.query(query) : json::object();
        query = json::object();
        query["op"] = "models";
        const json infos = running ? engine_.query(query)["models"] : json::array();

        json models = json::array(), slots = json::array(), queue = json::array();
        long busy = 0, reading = 0;
        std::string phase;
        unsigned long long kv_used = 0, kv_budget = 0;
        long long sequences = 0;
        for (const auto& m : stats["models"].elements())
        {
            json e = json::object();
            const std::string id = m["id"].as_string();
            for (const char* k : { "id", "active", "waiting", "max_sequences", "cached_sequences", "kv_used", "kv_budget",
                     "drafted_total", "draft_kept_total" })
                e[k] = m[k];
            for (const auto& i : infos.elements())
                if (i["id"].as_string() == id)
                    for (const char* k : { "name", "context", "bytes", "quantization", "experts", "experts_used", "layers", "embedding" })
                        e[k] = i[k];
            models.push_back(e);
            kv_used += static_cast<unsigned long long>(m["kv_used"].as_int(0));
            kv_budget += static_cast<unsigned long long>(m["kv_budget"].as_int(0));
            sequences += m["cached_sequences"].as_int(0);
            for (const auto& r : m["requests"].elements())
            {
                json slot = r;
                slot["model"] = id;
                const json known = book_.of_engine(static_cast<uint64_t>(r["engine_id"].as_int(0)));
                if (!known.is_null())
                {
                    slot["id"] = known["id"];
                    slot["origin"] = known["origin"];
                }
                if (r["phase"].as_string() == "queued") queue.push_back(slot);
                else
                {
                    slots.push_back(slot);
                    if (r["phase"].as_string() == "reading") ++reading;
                    if (!r["ahead"].as_bool(false))
                    {
                        ++busy;
                        phase = r["phase"].as_string();
                    }
                }
            }
        }
        o["models"] = models;
        json loading = json::object();
        {
            std::lock_guard<std::mutex> lock(m_);
            for (const auto& kv : load_state_) loading[kv.first] = kv.second;
        }
        o["loading"] = loading;

        json live = json::object();
        // Le mot de l'en-tête n'a de sens que pour une seule demande.
        live["phase"] = busy == 1 ? json(phase) : json();
        live["read"] = stats["prompt_tokens_per_second"].as_double(0);
        live["write"] = stats["generation_tokens_per_second"].as_double(0);
        live["active"] = stats["active"].as_int(0);
        // Les vitesses portent sur cinq secondes : celle d'une lecture finie traîne pendant l'écriture.
        live["reading"] = static_cast<long long>(reading);
        live["waiting"] = stats["waiting"].as_int(0);
        o["live"] = live;
        json cache = json::object();
        cache["conversations"] = sequences;
        cache["bytes"] = kv_used;
        cache["budget"] = kv_budget;
        o["cache"] = cache;
        json totals = json::object();
        totals["requests"] = usage_requests_.load();
        totals["prompt_tokens"] = usage_prompt_.load();
        totals["generated_tokens"] = usage_generated_.load();
        o["totals"] = totals;
        o["hardware"] = hardware_state(tick);
        const json experts = running ? experts_map(tick) : json();
        if (!experts.is_null()) o["experts_map"] = experts;
        const json book = book_.list(false);
        o["best"] = book["best"];
        // Quand Gulliver a servi, et pour quoi : jamais par Internet.
        if (!remote)
        {
            o["queue"] = queue;
            o["slots"] = slots;
            o["requests"] = book["requests"];
        }
        return o;
    }
}
