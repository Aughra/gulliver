// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.

/*
    Le résumé des longues discussions préparé par le service (host/summary.h).

        test_summary                  quelques contrôles
        test_summary cas.json         {lines: [...], transcripts: [[message...]...],
                                      parts: [[messages, from, to, room, limit, scale, summary]...]}
                                      -> les résultats en JSON sur la sortie, pour les comparer aux fonctions
                                      de la page (web/js/context.js)
*/

#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>

#include "../host/summary.h"

using namespace gulliver;

static int failures = 0;

static void check(bool ok, const char* what)
{
    std::printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) ++failures;
}

static json one_user(const char* content)
{
    json m = json::object();
    m["role"] = "user";
    m["content"] = content;
    return m;
}

int main(int argc, char** argv)
{
    if (argc > 1)
    {
        std::ifstream in(argv[1], std::ios::binary);
        const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        json cases;
        if (!json::parse(text, cases))
        {
            std::fprintf(stderr, "test_summary: unreadable %s\n", argv[1]);
            return 2;
        }
        json out = json::object(), lines = json::array(), transcripts = json::array(), parts = json::array();
        for (const auto& t : cases["lines"].elements()) lines.push_back(distinct_lines(t.as_string()));
        for (const auto& t : cases["transcripts"].elements()) transcripts.push_back(transcript_of(t));
        for (const auto& p : cases["parts"].elements())
        {
            const summary_part r = next_summary_part(p[0], p[1].as_int(0), p[2].as_int(0), p[3].as_int(0),
                p[4].as_int(0), p[5].as_double(0), p[6].as_string());
            json o = json::object();
            o["to"] = static_cast<double>(r.to);
            o["transcript"] = r.transcript;
            parts.push_back(o);
        }
        out["lines"] = lines;
        out["transcripts"] = transcripts;
        out["parts"] = parts;
        std::fwrite(out.dump().data(), 1, out.dump().size(), stdout);
        return 0;
    }
    {
        json messages = json::array();
        json user = json::object();
        user["role"] = "user";
        user["content"] = "Bonjour";
        json images = json::array();
        json img = json::object();
        img["name"] = "chat.png";
        images.push_back(img);
        user["images"] = images;
        messages.push_back(user);
        json answer = json::object();
        answer["role"] = "assistant";
        json steps = json::array();
        json step = json::object();
        step["content"] = "Salut";
        steps.push_back(step);
        answer["steps"] = steps;
        messages.push_back(answer);
        check(transcript_of(messages) == "User: [Image: chat.png]\nBonjour\n\nAssistant: Salut",
            "la transcription nomme les images et laisse le raisonnement");
    }
    check(transcript_of(json::array()).empty(), "aucun message, aucune transcription");
    {
        // L'écart voulu avec la page : un nom absent donne une chaîne vide, non le mot « undefined ».
        json messages = json::array();
        json user = json::object();
        user["role"] = "user";
        user["content"] = "q";
        json images = json::array();
        images.push_back(json::object());
        user["images"] = images;
        messages.push_back(user);
        check(transcript_of(messages) == "User: [Image: ]\nq", "une image sans nom ne donne pas « undefined »");
    }
    {
        // Une ligne longue répétée trois fois n'en garde qu'une ; répétée deux fois, elle reste.
        const std::string three = "une ligne assez longue pour compter, oui\n";
        check(distinct_lines(three + three + three) == "une ligne assez longue pour compter, oui",
            "une ligne longue répétée trois fois ne reste qu'une fois");
        check(distinct_lines(three + three) == "une ligne assez longue pour compter, oui\n"
            "une ligne assez longue pour compter, oui", "répétée deux fois, elle reste");
    }
    check(distinct_lines("a\n\n\n\nb") == "a\n\nb", "une suite de lignes vides n'en garde qu'une");
    check(summary_instructions(120).find("at most 120 words") != std::string::npos,
        "la consigne porte le nombre de mots");
    {
        json messages = json::array();
        for (int i = 0; i < 6; ++i) messages.push_back(one_user("une question de longueur moyenne"));
        const summary_part p = next_summary_part(messages, 0, 6, 4096, 256, 1.0 / 3.6, "");
        check(p.from == 0 && p.to == 6, "six courtes questions tiennent dans une seule partie");
        const summary_part q = next_summary_part(messages, 0, 6, 64, 8, 1.0, "");
        check(q.to == 1, "une place minuscule ne prend qu'un message, jamais zéro");
    }
    if (failures)
    {
        std::printf("%d checks failed\n", failures);
        return 1;
    }
    std::printf("all checks passed\n");
    return 0;
}
