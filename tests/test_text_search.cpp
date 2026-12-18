// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.
/*
    test_text_search : la recherche par les mots dans des documents donnés (host/text_search, 7.30.0).
      - sans argument : quelques contrôles (mots, accents, mots vides, passages, ordre, limite) ;
      - avec un fichier JSON [{documents: [{name, text}], query, limit}] : écrit, pour chaque cas, les
        passages trouvés [{name, start, text, score}], pour les comparer à searchPassages de la page.
*/
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>

#include "../common/json.h"
#include "../host/text_search.h"

using gulliver::json;

namespace
{
    int failures = 0;

    void check(bool ok, const std::string& what)
    {
        std::printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str());
        if (!ok) ++failures;
    }

    std::string joined(const std::vector<std::string>& v)
    {
        std::string out;
        for (const auto& s : v) out += (out.empty() ? "" : "|") + s;
        return out;
    }
}

int main(int argc, char** argv)
{
    if (argc == 2)
    {
        std::ifstream in(argv[1], std::ios::binary);
        std::stringstream ss;
        ss << in.rdbuf();
        json cases;
        if (!json::parse(ss.str(), cases) || !cases.is_array())
        {
            std::fprintf(stderr, "test_text_search: %s is not a JSON list\n", argv[1]);
            return 2;
        }
        json out = json::array();
        for (const auto& c : cases.elements())
        {
            std::vector<gulliver::named_text> docs;
            for (const auto& d : c["documents"].elements()) docs.push_back({ d["name"].str(), d["text"].str() });
            json hits = json::array();
            for (const auto& h : gulliver::search_texts(docs, c["query"].str(), static_cast<int>(c["limit"].as_int(5))))
            {
                json o = json::object();
                o["name"] = h.name; o["start"] = h.start; o["text"] = h.text; o["score"] = h.score;
                hits.push_back(o);
            }
            out.push_back(hits);
        }
        std::printf("%s\n", out.dump().c_str());
        return 0;
    }

    check(joined(gulliver::text_search_terms("L'Été à Paris, déjà_vu 42 x")) == "ete|paris|deja_vu|42",
        "words: lowercase, accents removed, stop words and one-letter words dropped ("
            + joined(gulliver::text_search_terms("L'Été à Paris, déjà_vu 42 x")) + ")");
    check(joined(gulliver::text_search_terms("Ελληνικά Кириллица")) == "ελληνικα|кириллица",
        "words: Greek and Cyrillic lowercased (" + joined(gulliver::text_search_terms("Ελληνικά Кириллица")) + ")");
    std::string long_text;
    for (int i = 0; i < 300; ++i) long_text += "alpha beta ";
    long_text += "gamma";
    const auto hits = gulliver::search_texts({ { "a.txt", long_text }, { "b.txt", "nothing here" } }, "gamma", 5);
    check(hits.size() == 1 && hits[0].name == "a.txt" && hits[0].start == 3000,
        "the passage that holds the word, its start in UTF-16 units");
    check(gulliver::search_texts({ { "a.txt", long_text } }, "alpha", 2).size() == 2, "the limit holds");
    check(gulliver::search_texts({ { "a.txt", "" } }, "alpha", 5).empty(), "an empty document gives no passage");
    std::printf("%s\n", failures ? "some checks failed" : "all checks passed");
    return failures ? 1 : 0;
}
