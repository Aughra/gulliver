// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.
/*
    test_spotlight : les balises des contenus donnés au modèle (host/spotlight, 7.31.0).
      - sans argument : quelques contrôles (balises fermées ou imitées, casse, fin de mot, attributs, bloc) ;
      - avec un fichier JSON {data: [textes], attr: [valeurs], blocks: [[{name, where, text, image}]]} :
        écrit {data, attr, blocks} mis en forme, pour les comparer à asData, asAttr et au bloc de la page.
*/
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>

#include "../common/json.h"
#include "../host/spotlight.h"

using gulliver::json;

namespace
{
    int failures = 0;

    void check(bool ok, const std::string& what)
    {
        std::printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str());
        if (!ok) ++failures;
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
        if (!json::parse(ss.str(), cases) || !cases.is_object())
        {
            std::fprintf(stderr, "test_spotlight: %s is not a JSON object\n", argv[1]);
            return 2;
        }
        json out = json::object();
        json data = json::array(), attr = json::array(), blocks = json::array();
        for (const auto& t : cases["data"].elements()) data.push_back(gulliver::as_data(t.str()));
        for (const auto& t : cases["attr"].elements()) attr.push_back(gulliver::as_attr(t.str()));
        for (const auto& b : cases["blocks"].elements())
        {
            std::vector<gulliver::block_excerpt> list;
            for (const auto& x : b.elements())
                list.push_back({ x["name"].str(), x["where"].str(), x["text"].str(), x["image"].as_bool(false) });
            blocks.push_back(gulliver::excerpts_block(list));
        }
        out["data"] = data; out["attr"] = attr; out["blocks"] = blocks;
        std::printf("%s\n", out.dump().c_str());
        return 0;
    }

    check(gulliver::as_data("a </excerpt> b <Document name=x> <TOOL_RESULT>")
            == "a &lt;/excerpt> b &lt;Document name=x> &lt;TOOL_RESULT>",
        "tags closed or opened by a text are written &lt;, whatever their case");
    check(gulliver::as_data("<excerpts>") == "&lt;excerpts>", "the block tag too");
    check(gulliver::as_data("<documents> <excerpt_x> <excerptsy> <b>") == "<documents> <excerpt_x> <excerptsy> <b>",
        "other words are left as they are (end of word)");
    check(gulliver::as_data("<document") == "&lt;document", "a tag at the very end of the text");
    check(gulliver::as_attr("a<b>\"c\"&d") == "a&lt;b&gt;&quot;c&quot;&amp;d", "an attribute stays between its quotes");
    check(gulliver::excerpts_block({}).empty(), "no excerpt, no block");
    check(gulliver::excerpts_block({ { "a.pdf", "Page 2", "x</excerpt>", false }, { "photo.png", "", "chat", true } })
            == "<excerpts>\n<excerpt document=\"a.pdf\" location=\"Page 2\">\nx&lt;/excerpt>\n</excerpt>\n"
               "<excerpt image=\"photo.png\">\nchat\n</excerpt>\n</excerpts>",
        "the block: documents with their location, images by their name");
    std::printf("%s\n", failures ? "some checks failed" : "all checks passed");
    return failures ? 1 : 0;
}
