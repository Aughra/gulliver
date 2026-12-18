// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.

/*
    Le juge de la phase 2 de la fusion (docs/pseudalis/fusion-plan.md) : le moteur de Pseudalis se réécrit sans dlib,
    morceau par morceau, et chaque morceau doit donner exactement ce que donnait le moteur d'avant.

        pseudalis_juge REFERENCE.dylib NOUVEAU.dylib CORPUS [--detail]

    Les deux bibliothèques sont des moteurs du juge (cible pseudalis-engine-juge : leur hasard est une suite figée,
    la même pour les deux).  Chaque fichier du corpus, dans l'ordre des noms, passe dans les deux moteurs, créés avec
    la même clé et les mêmes options, par les mêmes demandes : protection avec et sans étiquettes, restauration de ce
    qui a été protégé, nom du fichier, et, pour un texte, détection et protection du texte.  Les résultats (JSON) et
    les octets écrits doivent être identiques.  Écrit une ligne par fichier, puis le total ; le code de sortie est le
    nombre de fichiers qui diffèrent (2 pour une erreur d'usage ou de chargement).
*/

#include <algorithm>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

#include <dirent.h>

#include "../common/engine_loader.h"
#include "../common/commun.h"

using namespace gulliver;
using namespace gulliver::pseudalis;

namespace
{
    struct outcome
    {
        bool ok = false;
        std::string result;   // le JSON du résultat, ou l'erreur
        std::string output;   // les octets écrits
    };

    outcome run(const engine_client& e, const json& request, const std::string& data)
    {
        outcome o;
        json result;
        std::string error;
        o.ok = e.process(request, data, result, o.output, std::function<std::string(const picture_request&)>(), error);
        o.result = o.ok ? result.dump() : "error: " + error;
        return o;
    }

    json request(const char* operation, const std::string& name, bool tags = true)
    {
        json r = json::object();
        r["operation"] = operation;
        r["name"] = name;
        r["tags"] = tags;
        return r;
    }

    bool text_like(const std::string& name)
    {
        static const char* const ext[] = { ".txt", ".csv", ".md", ".json", ".html", ".xml", ".tsv", ".yaml", ".log" };
        for (const char* x : ext)
        {
            const std::string e(x);
            if (name.size() > e.size() && name.compare(name.size() - e.size(), e.size(), e) == 0) return true;
        }
        return false;
    }

    std::unique_ptr<engine_client> open(const char* path, std::shared_ptr<engine_library>& lib)
    {
        lib = std::make_shared<engine_library>();
        std::string error;
        if (!lib->load(path, error))
        {
            std::fprintf(stderr, "pseudalis_juge: %s\n", error.c_str());
            return nullptr;
        }
        json options = json::object();
        options["date_order"] = "dmy";
        const std::string key(32, '\x42');
        std::unique_ptr<engine_client> e(new engine_client(lib, key, options, error));
        if (!e->ok())
        {
            std::fprintf(stderr, "pseudalis_juge: %s\n", error.c_str());
            return nullptr;
        }
        return e;
    }
}

int main(int argc, char** argv)
{
    if (argc < 4)
    {
        std::fprintf(stderr, "usage: pseudalis_juge REFERENCE.dylib NOUVEAU.dylib CORPUS [--detail]\n");
        return 2;
    }
    const bool detail = argc > 4 && std::string(argv[4]) == "--detail";
    std::shared_ptr<engine_library> la, lb;
    const auto a = open(argv[1], la), b = open(argv[2], lb);
    if (!a || !b) return 2;
    std::vector<std::string> files;
    if (DIR* d = opendir(argv[3]))
    {
        while (dirent* x = readdir(d))
            if (x->d_name[0] != '.') files.push_back(x->d_name);
        closedir(d);
    }
    std::sort(files.begin(), files.end());
    int differ = 0;
    long steps = 0;
    for (const std::string& name : files)
    {
        std::string data;
        if (!read_file(join_path(argv[3], name), data)) continue;
        // Les demandes de ce fichier, dans le même ordre pour les deux moteurs.
        std::vector<std::pair<std::string, std::pair<outcome, outcome>>> results;
        const auto both = [&](const std::string& what, const json& r, const std::string& in) {
            results.push_back({ what, { run(*a, r, in), run(*b, r, in) } });
            ++steps;
            return results.back().second;
        };
        for (bool tags : { true, false })
        {
            const auto p = both(tags ? "anonymize" : "anonymize, sans étiquettes", request("anonymize", name, tags), data);
            if (!p.first.ok) continue;
            json r = request("restore", json::parse_or_null(p.first.result)["name"].str(name));
            r["substitutions"] = json::parse_or_null(p.first.result)["substitutions"];
            both(tags ? "restore" : "restore, sans étiquettes", r, p.first.output);
        }
        both("anonymize_name", request("anonymize_name", ""), name);
        if (text_like(name))
        {
            both("detect", request("detect", name), data);
            both("anonymize_text", request("anonymize_text", name), data);
            both("anonymize_text, sans étiquettes", request("anonymize_text", name, false), data);
        }
        std::string first;
        for (const auto& r : results)
            if (r.second.first.result != r.second.second.result || r.second.first.output != r.second.second.output)
            {
                first = r.first;
                break;
            }
        if (first.empty())
        {
            std::printf("ok    %s (%zu demandes)\n", name.c_str(), results.size());
            continue;
        }
        ++differ;
        std::printf("DIFF  %s : %s\n", name.c_str(), first.c_str());
        if (detail)
            for (const auto& r : results)
                if (r.first == first)
                {
                    std::printf("  référence : %.600s\n  nouveau   : %.600s\n  octets : %zu contre %zu\n",
                        r.second.first.result.c_str(), r.second.second.result.c_str(), r.second.first.output.size(),
                        r.second.second.output.size());
                }
    }
    std::printf("%zu fichiers, %ld demandes, %d qui diffèrent\n", files.size(), steps, differ);
    return differ > 0 ? 1 : 0;
}
