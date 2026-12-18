// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.

/*
    Les titres des discussions préparés par le service (host/titles.h, Gulliver 7.35.0).

        test_titles                   quelques contrôles
        test_titles cas.json          {clean: [...], poor: [[titre, question]...], keep: [[texte, max]...],
                                      messages: [[question, again]...]} -> les résultats en JSON sur la sortie,
                                      pour les comparer aux fonctions de la page (web/js/background.js)
*/

#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>

#include "../host/titles.h"

using namespace gulliver;

static int failures = 0;

static void check(bool ok, const char* what)
{
    std::printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) ++failures;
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
            std::fprintf(stderr, "test_titles: unreadable %s\n", argv[1]);
            return 2;
        }
        json out = json::object(), clean = json::array(), poor = json::array(), keep = json::array(),
            tail = json::array(), messages = json::array();
        for (const auto& t : cases["clean"].elements()) clean.push_back(clean_title(t.as_string()));
        for (const auto& p : cases["poor"].elements()) poor.push_back(poor_title(p[0].as_string(), p[1].as_string()));
        for (const auto& k : cases["keep"].elements())
            keep.push_back(keep_start(k[0].as_string(), static_cast<size_t>(k[1].as_int(0))));
        for (const auto& k : cases["tail"].elements())
            tail.push_back(keep_end(k[0].as_string(), static_cast<size_t>(k[1].as_int(0))));
        for (const auto& m : cases["messages"].elements())
            messages.push_back(title_messages(m[0].as_string(), m[1].as_bool(false)));
        out["clean"] = clean;
        out["poor"] = poor;
        out["keep"] = keep;
        out["tail"] = tail;
        out["messages"] = messages;
        std::fwrite(out.dump().data(), 1, out.dump().size(), stdout);
        return 0;
    }
    check(clean_title("  \n Titre : « Recette de la tarte aux pommes. »\nautre") == "Recette de la tarte aux pommes",
        "le titre perd son étiquette, ses guillemets et sa ponctuation finale");
    check(clean_title("**ReverseWordsInSentence**") == "Reverse Words In Sentence", "un identifiant devient des mots");
    check(clean_title("définition du triage") == "Définition du triage", "la première lettre en majuscule");
    check(poor_title("Calculer 17,5 %", "Calcule 17,5 % de 80 et explique."), "un titre qui répète la question est mauvais");
    check(!poor_title("Calcul de pourcentage", "Calcule 17,5 % de 80 et explique."), "un vrai titre est bon");
    check(poor_title("", "Bonjour à toi"), "un titre vide est mauvais");
    check(keep_start("Une phrase. Une autre phrase bien plus longue qui dépasse.", 30) == "Une phrase. Une autre phrase …",
        "le début coupé à un espace quand la première phrase est courte");
    check(keep_end("Une phrase. Une autre phrase bien plus longue qui dépasse ici.", 30)
        == "… longue qui dépasse ici.",
        "la fin reprise au premier début de phrase après la place, précédée de points de suspension");
    check(keep_end("sansespaceniponctuationdutout", 8) == "… dutout", "sans espace ni ponctuation, coupée net");
    check(keep_end("court", 30) == "court", "un texte plus court que la place reste entier");
    check(title_messages("Q ?", true).size() == 12, "la demande : consigne, cinq exemples, question");
    if (failures)
    {
        std::printf("%d checks failed\n", failures);
        return 1;
    }
    std::printf("all checks passed\n");
    return 0;
}
