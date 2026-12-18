// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.

/*
    Les règles de texte de la mémoire tenue par le service (host/memory.h, Gulliver 7.36.0).

        test_memory               quelques contrôles
        test_memory cas.json      les cas de chaque fonction -> leurs résultats en JSON sur la sortie, pour les comparer
                                  aux fonctions de la page (web/js/memory.js)
*/

#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>

#include "../common/json.h"
#include "../host/memory.h"

using namespace gulliver;

static int failures = 0;

static void check(bool ok, const char* what)
{
    std::printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) ++failures;
}

static std::vector<std::string> strings(const json& a)
{
    std::vector<std::string> out;
    for (const auto& x : a.elements()) out.push_back(x.as_string());
    return out;
}

static json array_of(const std::vector<std::string>& v)
{
    json out = json::array();
    for (const auto& x : v) out.push_back(x);
    return out;
}

static int file_mode(const char* path)
{
    std::ifstream in(path, std::ios::binary);
    const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    json c;
    if (!json::parse(text, c))
    {
        std::fprintf(stderr, "test_memory: unreadable %s\n", path);
        return 2;
    }
    json out = json::object();
    json a = json::array();
    for (const auto& x : c["sentences"].elements()) a.push_back(array_of(memory_sentences(x[0].as_string(), x[1].as_bool(false))));
    out["sentences"] = a;
    a = json::array();
    for (const auto& x : c["grounded"].elements())
    {
        const grounded g = grounded_facts(x[0].as_string(), x[1].as_string(), x[2].as_bool(false));
        json o = json::object(), facts = json::array();
        for (const auto& f : g.facts)
        {
            json one = json::object();
            one["text"] = f.text;
            one["replaces"] = f.replaces;
            facts.push_back(one);
        }
        o["facts"] = facts;
        o["proposed"] = static_cast<long long>(g.proposed);
        o["discarded"] = static_cast<long long>(g.discarded);
        a.push_back(o);
    }
    out["grounded"] = a;
    a = json::array();
    for (const auto& x : c["paragraph"].elements())
    {
        const std::vector<std::string> pinned = strings(x[2]);
        a.push_back(memory_paragraph(strings(x[0]), static_cast<long>(x[1].as_int(0)),
            std::set<std::string>(pinned.begin(), pinned.end())));
    }
    out["paragraph"] = a;
    a = json::array();
    for (const auto& x : c["same"].elements()) a.push_back(same_fact(x[0].as_string(), x[1].as_string()));
    out["same"] = a;
    a = json::array();
    for (const auto& x : c["list"].elements()) a.push_back(list_memory(x.as_string()));
    out["list"] = a;
    a = json::array();
    for (const auto& x : c["room"].elements())
        a.push_back(static_cast<long long>(learned_room(static_cast<long>(x[0].as_int(0)), strings(x[1]))));
    out["room"] = a;
    a = json::array();
    for (const auto& x : c["translated"].elements())
    {
        std::vector<std::string> t;
        if (translated_sentences(strings(x[0]), x[1].as_string(), t)) a.push_back(array_of(t));
        else a.push_back(json());
    }
    out["translated"] = a;
    a = json::array();
    for (const auto& x : c["reading"].elements())
    {
        std::vector<memory_item> items;
        for (const auto& it : x[0].elements())
        {
            memory_item item;
            item.id = it["id"].as_string();
            item.to = static_cast<long>(it["to"].as_int(0));
            for (const auto& q : it["asked"].elements())
                item.asked.push_back({ q["text"].as_string(), static_cast<long>(q["to"].as_int(0)) });
            items.push_back(item);
        }
        std::vector<memory_mark> marks;
        json o = json::object(), m = json::array();
        o["read"] = memory_reading(items, static_cast<long>(x[1].as_int(0)), marks);
        for (const auto& k : marks)
        {
            json one = json::object();
            one["id"] = k.id;
            one["to"] = static_cast<long long>(k.to);
            m.push_back(one);
        }
        o["marks"] = m;
        a.push_back(o);
    }
    out["reading"] = a;
    a = json::array();
    for (const auto& x : c["instructions"].elements())
    {
        const long w = static_cast<long>(x[0].as_int(0));
        const bool s = x[1].as_bool(false);
        json o = json::array();
        o.push_back(memory_delta_instructions(w, s));
        o.push_back(memory_compact_instructions(w, s));
        o.push_back(memory_translate_instructions());
        a.push_back(o);
    }
    out["instructions"] = a;
    a = json::array();
    for (const auto& x : c["limit"].elements()) a.push_back(static_cast<long long>(memory_limit_words(static_cast<long>(x.as_int(0)))));
    out["limit"] = a;
    const std::string s = out.dump();
    std::fwrite(s.data(), 1, s.size(), stdout);
    return 0;
}

int main(int argc, char** argv)
{
    if (argc > 1) return file_mode(argv[1]);
    const grounded g = grounded_facts("- Travaille comme infirmière à Lyon. | \"Je suis infirmière à Lyon\"\n"
        "- Aime le chocolat. | \"j'adore le chocolat\"\n- Écrit un poème. | \"Écris un poème sur la mer\"",
        "Je suis infirmière à Lyon et je préfère les réponses courtes. Écris un poème sur la mer.", false);
    check(g.proposed == 3 && g.discarded == 2 && g.facts.size() == 1
        && g.facts[0].text == "Travaille comme infirmière à Lyon.", "seuls les faits dits par l'utilisateur restent");
    check(memory_sentences("Mon mot de passe est xyz. Aime le vélo.", false) == std::vector<std::string>{ "Aime le vélo." },
        "un secret ne reste pas sans les informations sensibles");
    check(same_fact("Préfère les réponses courtes.", "Préfère les réponses très courtes.")
        && !same_fact("Préfère les réponses courtes.", "Préfère des réponses courtes."), "deux faits presque égaux, pas plus");
    check(memory_paragraph({ "Un deux trois.", "Quatre cinq.", "Six." }, 3, {}) == "Quatre cinq. Six.",
        "les phrases les plus anciennes partent d'abord");
    check(memory_limit_words(8192) == 229 && memory_limit_words(0) == 229 && memory_limit_words(100) == 30,
        "la taille de la mémoire suit le contexte");
    if (failures)
    {
        std::printf("%d checks failed\n", failures);
        return 1;
    }
    std::printf("all checks passed\n");
    return 0;
}
