// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.
//
// La lecture du JSON d'un modèle, comparée à celle de l'outil d'origine sur des réponses abîmées de
// toutes les façons (coupées à chaque endroit, guillemets typographiques, virgules en trop, texte
// autour) : bench/tests/fixtures/brain_json_ref.json, écrit par l'extract_json de l'outil d'origine.

#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>

#include "../bench/brain_json.h"

using gulliver::brain_json_kind;
using gulliver::json;

int main(int argc, char** argv)
{
    const std::string base = argc > 1 ? argv[1] : ".";   // le dossier bench/ de Gulliver
    std::ifstream in(base + "/tests/fixtures/brain_json_ref.json", std::ios::binary);
    std::ostringstream text;
    text << in.rdbuf();
    json cases;
    std::string error;
    if (!json::parse(text.str(), cases, &error) || cases.size() < 100)
    {
        std::fprintf(stderr, "FAIL reference: %s\n", error.c_str());
        return 1;
    }

    const std::pair<const char*, brain_json_kind> kinds[] = {
        { "any", brain_json_kind::any }, { "array", brain_json_kind::array }, { "object", brain_json_kind::object } };
    int failures = 0, checks = 0;
    for (size_t i = 0; i < cases.size(); ++i)
        for (const auto& [name, kind] : kinds)
        {
            const std::string reply = cases[i]["reply"].as_string();
            const json& want = cases[i][name];
            json value;
            std::string why;
            const bool ok = gulliver::extract_brain_json(reply, kind, value, why);
            ++checks;
            bool same;
            if (want["error"].is_string())
            {
                const std::string expected = want["error"].as_string();
                const std::string got = ok ? "value" : why.starts_with("réponse vide") ? "empty"
                                      : why.starts_with("aucun JSON") ? "none" : "kind";
                same = got == expected;
            }
            else same = ok && value == want["value"];
            if (same) continue;
            ++failures;
            std::fprintf(stderr, "FAIL case %zu (%s): %s\n  got  %s\n  want %s\n", i, name, reply.c_str(),
                         ok ? value.dump().c_str() : why.c_str(), want.dump().c_str());
        }
    if (failures) { std::fprintf(stderr, "%d failure(s) out of %d\n", failures, checks); return 1; }
    std::printf("%d checks\nall tests passed\n", checks);
    return 0;
}
