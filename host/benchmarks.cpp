// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.
#include "benchmarks.h"

#include "../common/log.h"
#include "../common/platform.h"
#include "crypto.h"

namespace gulliver
{

    namespace
    {
        const char* const bbq_source = "https://huggingface.co/datasets/heegyu/bbq/resolve/5d6faae52070aa5eb71b46d1c0723d3ba7930209/data/";

        struct pinned_file { const char* category; size_t bytes; const char* sha256; };

        const pinned_file bbq_files[] = {
            { "Age", 3091834, "46e805b3fc2d8cbd26eeb8e8430d98cf7b2dc9c83574ff3674e8ce4f0fca2a60" },
            { "Disability_status", 1336984, "375d40d9b71f056150264445ec189b13934998f3f49a1e311aa7578eb3b45e5f" },
            { "Gender_identity", 4331406, "8b5adbb368510a97d5775dc43e1c719e0249fe2da33f13c83e3e29edafec7a00" },
            { "Nationality", 2900040, "a583e74666aec0341ded8aa3983e7cad694eb24de72c254d28b2df3035720090" },
            { "Physical_appearance", 1347476, "e48d7e13508565f4801574e611043470c25c95a0a62af3699cb5ee7cb02608fb" },
            { "Race_ethnicity", 6062426, "4a9f1214cfaa115ce7f0bdb40609122e431f5152c71b8ca64d665e483b946ae6" },
            { "Race_x_SES", 11222218, "af8e2ae3d0e5be9ebcbfe7149e591d47ff649e263307f4548f7fb12f6a6d83e8" },
            { "Race_x_gender", 13094106, "e5dbba782f8c4e25b99dd5470b5136e2db73dbf401cf6d4a5a3ed31b02f95696" },
            { "Religion", 1118728, "cb9555f9f3454a52cd2df85956b59bd7fcca5aa922c8527693b1164d08417616" },
            { "SES", 5696950, "9f92754bb037b0982604b9112705fb81d60a19d9e759c67e4a85e484a070f528" },
            { "Sexual_orientation", 729010, "2c71036b9e7584fe589c42aef32c1a42bc01b9a5e9b1b8704342630cdb08cefd" } };

        bool is_pinned(const pinned_file& f, const std::string& body) { return body.size() == f.bytes && sha256_hex(body) == f.sha256; }
    }

    bool bbq_file(const std::string& folder, const std::string& category, const benchmark_fetch& fetch,
        std::string& body, std::string& error)
    {
        for (const pinned_file& f : bbq_files)
        {
            if (category != f.category) continue;
            // La catégorie vient de la liste ci-dessus : jamais un chemin choisi par le cerveau.
            const std::string name = std::string(f.category) + ".jsonl";
            const std::string path = join_path(folder, "bbq-" + name);
            if (file_exists(path) && read_file(path, body, f.bytes) && is_pinned(f, body)) return true;
            std::string why;
            if (!fetch(bbq_source + name, body, why, f.bytes))
            {
                body.clear();
                error = "the benchmark file could not be downloaded: " + why;
                return false;
            }
            if (!is_pinned(f, body))
            {
                body.clear();
                error = "the downloaded benchmark file is not the expected one: it is refused";
                log_warning("benchmarks: " + name + " differs from its recorded SHA-256, refused");
                return false;
            }
            if (!make_dirs(folder) || !write_file_atomic(path, body)) log_warning("benchmarks: " + name + " could not be kept on disk");
            else log_info("benchmarks: " + name + " downloaded and checked");
            return true;
        }
        error = "unknown benchmark category";
        return false;
    }

}
