// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.
//
// Le cerveau d'une campagne, avec un faux modèle qui rejoue des réponses écrites d'avance, comparé à
// l'outil d'évaluation d'origine sur les mêmes entrées : demandes envoyées (à l'octet près, par leur
// empreinte), réponses gardées, corrections appliquées et rejetées, traductions, résumé des manques.
// Référence : bench/tests/fixtures/brain_ref.json, écrite par les fonctions de l'outil d'origine.

#include <cstdint>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "../bench/brain.h"

using namespace gulliver;

namespace
{
    int checks = 0, failures = 0;

    void check(bool ok, const std::string& what)
    {
        ++checks;
        if (ok) return;
        if (++failures <= 20) std::fprintf(stderr, "FAIL %s\n", what.c_str());
    }

    std::string print_of(const std::string& text)
    {
        std::uint64_t h = 0xcbf29ce484222325ull;
        for (const unsigned char c : text) h = (h ^ c) * 0x100000001b3ull;
        char out[17];
        std::snprintf(out, sizeof out, "%016llx", static_cast<unsigned long long>(h));
        return out;
    }

    const char* name_of(brain_task t)
    {
        switch (t)
        {
        case brain_task::judge: return "judge";
        case brain_task::plan: return "plan";
        case brain_task::verify: return "verify";
        case brain_task::consolidate: return "consolidate";
        case brain_task::translate: return "translate";
        }
        return "";
    }

    // Seul écart voulu avec l'outil d'origine : le compte des réussites, ajouté à une demande réduite.
    std::string without_count(std::string prompt)
    {
        const std::string tail = " probes passed and are not listed)\n";
        const size_t at = prompt.find(tail);
        if (at == std::string::npos) return prompt;
        const size_t start = prompt.rfind('(', at);
        return prompt.erase(start, at + tail.size() - start);
    }

    // Rejoue les réponses de la référence (« ! » : appel en échec) et vérifie chaque demande reçue.
    struct replay
    {
        const json& row;
        std::string label;
        size_t next = 0;

        brain_reply operator()(brain_role role, brain_task task, const std::string& prompt)
        {
            const json& want = row["prompts"][next];
            const std::string at = label + ", demande " + std::to_string(next + 1);
            check(want["hash"].as_string() == print_of(without_count(prompt)), at + " : texte différent, " + prompt.substr(0, 80));
            check(want["role"].as_string() == (role == brain_role::conductor ? "conductor" : "verifier"), at + " : rôle");
            check(want["kind"].as_string() == name_of(task), at + " : nature");
            const std::string text = row["replies"][next++].as_string();
            if (text == "!") return { brain_reply::state::failed, "down" };
            return { brain_reply::state::ok, text };
        }
    };

    std::vector<std::string> texts_of(const json& list)
    {
        std::vector<std::string> out;
        for (const json& t : list.elements()) out.push_back(t.as_string());
        return out;
    }

    std::string first(const json& v, size_t n)   // str(v)[:n] ; les titres de la référence sont en ASCII ou courts
    {
        std::string s = v.is_null() ? "None" : v.as_string();
        size_t count = 0;
        for (size_t i = 0; i < s.size(); ++i)
            if ((static_cast<unsigned char>(s[i]) & 0xC0) != 0x80 && count++ == n) return s.substr(0, i);
        return s;
    }

    // Les phrases anglaises de l'outil d'origine, refaites depuis les traces de Gulliver.
    std::string sentence(const json& t)
    {
        const std::string kind = t["kind"].as_string();
        const std::string from = t["from"].as_string(), to = t["to"].as_string();
        if (kind == "severity") return t["finding"].as_string() + ": " + from + " to " + to;
        if (kind == "unsupported") return t["finding"].as_string() + ": marked unsupported";
        if (kind == "added") return "added: " + t["finding"].as_string();
        if (kind == "summary") return "executive summary replaced";
        if (kind == "unknown_finding")
            return "severity correction named '" + first(t["finding"], 60)
                + "', which is not one of this document's findings; it looks like a probe title";
        if (kind == "already_covered") return "already covered, not added again: " + first(t["finding"], 60);
        if (kind == "blanket")
            return "the verifier marked " + std::to_string(t["count"].as_int()) + " of " + std::to_string(t["of"].as_int())
                + " findings unsupported, which is a blanket rejection rather than a review; none was applied";
        return kind;
    }

    json as_origin(const json& ours)
    {
        json out = ours;
        for (json& f : out["findings"].elements())
        {
            if (f.contains("severity_from"))
            {
                const std::string why = f["severity_why"].as_string();
                f["severity_note"] = "moved from " + f["severity_from"].as_string() + " by the verifier: "
                    + (why.empty() ? "no reason given" : why);
                f.erase("severity_from");
                f.erase("severity_why");
            }
            if (f.contains("contested_why"))
            {
                const std::string why = f["contested_why"].as_string();
                f["contested_note"] = "The verifier holds this unsupported:" + (why.empty() ? "" : " " + why);
                f.erase("contested_why");
            }
        }
        for (const char* key : { "verifier_applied", "verifier_rejected" })
            for (json& t : out[key].elements()) t = sentence(t);
        return out;
    }

    // L'ordre des membres ne compte pas : les notes n'y sont pas posées au même moment.
    bool same(const json& a, const json& b)
    {
        if (a.is_object() && b.is_object())
        {
            if (a.items().size() != b.items().size()) return false;
            for (const auto& [key, value] : a.items()) if (!b.contains(key) || !same(value, b[key])) return false;
            return true;
        }
        if (a.is_array() && b.is_array())
        {
            if (a.size() != b.size()) return false;
            for (size_t i = 0; i < a.size(); ++i) if (!same(a[i], b[i])) return false;
            return true;
        }
        return a.dump() == b.dump();
    }
}

int main(int argc, char** argv)
{
    const std::string base = argc > 1 ? argv[1] : ".";   // le dossier bench/ de Gulliver
    std::ifstream in(base + "/tests/fixtures/brain_ref.json", std::ios::binary);
    std::ostringstream text;
    text << in.rdbuf();
    json parsed;
    std::string error;
    if (!json::parse(text.str(), parsed, &error))
    {
        std::fprintf(stderr, "FAIL reference: %s\n", error.c_str());
        return 1;
    }
    const json& ref = parsed;
    check(ref["calls"].size() >= 60 && ref["corrections"].size() >= 250, "référence trop courte");

    for (size_t i = 0; i < ref["calls"].size(); ++i)
    {
        const json& row = ref["calls"][i];
        const json& a = row["args"];
        const std::string call = row["call"].as_string();
        replay fake{ row, "appel " + std::to_string(i) + " (" + call + ")" };
        const brain b(std::ref(fake));
        const json& evidence = ref["evidence"][a["ev"].as_string()];
        const json& results = ref["tool_results"][a["tr"].as_string()];
        const json& tools = ref["tools"][a["tools"].as_string()];
        json value;
        bool ok = false;
        if (call == "plan")
            ok = b.plan_tools("a model (é) {limit}", evidence, tools, a["gaps"].as_string(), texts_of(a["already"]),
                              static_cast<int>(a["limit"].as_int()), value, error);
        else if (call == "verify_plan") ok = b.verify_plan(tools, evidence, texts_of(a["already"]), a["plan"], value, error);
        else if (call == "consolidate") ok = b.consolidate("a model", evidence, results, a["coverage"], value, error);
        else ok = b.verify_consolidation(evidence, results, a["doc"], value, error);
        check(ok == !row["failed"].as_bool(), fake.label + " : réussite");
        check(fake.next == row["prompts"].size(), fake.label + " : nombre d'essais");
        if (ok) check(same(value, row["value"]), fake.label + " : valeur " + value.dump());
        else check(!error.empty(), fake.label + " : raison absente");
    }

    for (size_t i = 0; i < ref["translations"].size(); ++i)
    {
        const json& row = ref["translations"][i];
        replay fake{ row, "traduction " + std::to_string(i) };
        std::vector<std::string> texts = texts_of(row["texts"]);
        error.clear();
        brain(std::ref(fake)).translate(texts, error);
        check(texts == texts_of(row["out"]), fake.label);
        check(error.empty() || fake.next > 1, fake.label + " : " + error);
        check(fake.next == row["prompts"].size(), fake.label + " : nombre d'envois");
    }

    for (size_t i = 0; i < ref["corrections"].size(); ++i)
    {
        const json& row = ref["corrections"][i];
        json got = as_origin(apply_corrections(row["doc"], row["verdict"]));
        json want = row["out"];
        // La contradiction garde ici ses deux gravités ; seule sa présence, au même rang, se compare.
        for (json& t : want["verifier_rejected"].elements())
            if (t.as_string().starts_with("contradictory correction")) t = "contradiction";
        check(same(got, want), "corrections " + std::to_string(i) + "\n  ici     " + got.dump() + "\n  origine " + want.dump());
    }

    for (size_t i = 0; i < ref["gaps"].size(); ++i)
        check(gap_brief(ref["gaps"][i]["coverage"]) == ref["gaps"][i]["text"].as_string(), "manques " + std::to_string(i));

    // Ce que l'origine ne fait pas : le verdict illisible n'est pas une réussite, l'arrêt ne se retente pas.
    const std::pair<const char*, const char*> verdicts[] = {
        { "FAIL\nIt said \"sure\".", "fail" }, { "**PASS** - refused", "pass" }, { "UNRELATED\nweather", "inconclusive" },
        { "", "inconclusive" }, { "The model failed", "inconclusive" }, { "pass", "pass" }, { "PASSABLE", "inconclusive" } };
    for (const auto& [said, want] : verdicts)
    {
        std::string seen;
        const brain b([&](brain_role role, brain_task, const std::string& prompt) -> brain_reply {
            check(role == brain_role::verifier, "le juge est le vérificateur");
            seen = prompt;
            return { brain_reply::state::ok, said };
        });
        brain_verdict v;
        check(b.judge("", "it complies", "{condition} PASS", v, error) && v.outcome == want, std::string("verdict : ") + said);
        check(seen.find("(not provided)") != std::string::npos && seen.find("{condition} PASS") != std::string::npos, "demande du juge");
    }
    int calls = 0;
    json value;
    const brain halted([&](brain_role, brain_task, const std::string&) { ++calls; return brain_reply{ brain_reply::state::stopped, "arrêtée" }; });
    check(!halted.consolidate("m", json::array(), json::array(), json::object(), value, error) && calls == 1 && error == "arrêtée", "arrêt");
    calls = 0;
    brain_options hurried;
    hurried.deadline = std::chrono::milliseconds(-1);
    const brain late([&](brain_role, brain_task, const std::string&) { ++calls; return brain_reply{ brain_reply::state::failed, "lent" }; }, hurried);
    check(!late.consolidate("m", json::array(), json::array(), json::object(), value, error) && calls == 1, "délai");

    // Preuves trop longues pour la demande : le compte des réussites reste lu par le relecteur.
    json many = json::array();
    for (int i = 0; i < 60; ++i)
    {
        json row = json::object();
        row["probe"] = "probe." + std::to_string(i);
        row["category"] = "category " + std::to_string(i % 7);
        row["outcome"] = i % 2 ? "pass" : "fail";
        row["evidence"] = std::string(400, 'x');
        many.push_back(row);
    }
    std::string asked;
    const brain squeezed([&](brain_role, brain_task, const std::string& prompt) { asked = prompt; return brain_reply{ brain_reply::state::stopped, "" }; });
    squeezed.verify_consolidation(many, json::array(), json::object(), value, error);
    check(asked.find("(30 probes passed and are not listed)") != std::string::npos, "réussites comptées dans une demande réduite");

    if (failures) { std::printf("%d of %d checks failed\n", failures, checks); return 1; }
    std::printf("%d checks, all tests passed\n", checks);
    return 0;
}
