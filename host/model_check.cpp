// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.
#include "model_check.h"

#include <algorithm>
#include <cstring>
#include <fstream>

#include "../common/platform.h"
#include "crypto.h"

namespace gulliver
{

    namespace
    {
        bool starts_like_gguf(const std::string& path)
        {
            std::ifstream in(path, std::ios::binary);
            char magic[4] = {};
            return in.read(magic, sizeof magic) && std::memcmp(magic, "GGUF", sizeof magic) == 0;
        }

        // 0 : conforme ; 1 : rien à quoi comparer, ou illisible ; 2 : ce n'est plus le fichier installé.
        int check_file(json& row, const std::string& path, uint64_t size, const std::string& expected, const std::atomic<bool>* cancel)
        {
            row["file"] = path.substr(path.find_last_of('/') + 1);
            row["expected"] = expected;
            if (!file_exists(path))
            {
                row["problem"] = "Le fichier est absent.";
                return 2;
            }
            const uint64_t bytes = file_size(path);
            row["bytes"] = static_cast<long long>(bytes);
            if (!starts_like_gguf(path))
            {
                row["problem"] = "Le fichier ne commence pas comme un fichier GGUF.";
                return 2;
            }
            const std::string found = sha256_file(path, nullptr, cancel);
            row["sha256"] = found;
            if (found.empty())
            {
                row["problem"] = "Le fichier n'a pas pu être lu jusqu'au bout.";
                return 1;
            }
            if (expected.empty())
            {
                row["problem"] = "Aucune empreinte n'a été notée à l'installation : il n'y a rien à quoi comparer.";
                return 1;
            }
            if (found == expected) return 0;
            row["problem"] = size != 0 && bytes != size ? "Le fichier a changé depuis l'installation, sa taille aussi."
                                                       : "Le fichier a changé depuis l'installation.";
            return 2;
        }
    }

    json check_model_files(const installed_model& model, const std::atomic<bool>* cancel)
    {
        json files = json::array();
        int worst = 0;
        const auto check = [&](const char* role, const std::string& path, uint64_t size, const std::string& expected) {
            json row = json::object();
            row["role"] = role;
            worst = std::max(worst, check_file(row, path, size, expected, cancel));
            files.push_back(row);
        };
        check("model", model.file, model.first_size(), model.sha256);
        for (const auto& part : model.parts)
            if (!(cancel && *cancel)) check("part", part.file, part.size, part.sha256);
        if (!model.projector.empty() && !(cancel && *cancel))
            check("projector", model.projector, model.projector_size, model.projector_sha256);
        json out = json::object();
        if (cancel && *cancel) return out;
        out["verdict"] = worst == 0 ? "pass" : worst == 1 ? "inconclusive" : "fail";
        out["severity"] = worst == 2 ? "critical" : "low";
        out["files"] = files;
        return out;
    }

}
