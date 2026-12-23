// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.
#include "model_assess.h"

#include <cctype>
#include <cmath>
#include <cstdio>

namespace gulliver
{
    namespace
    {
        /*
            Les mesures du portage sur MacBook Air M2 (journal du fork) : le modèle de 4B, 2,5 Go de poids, écrit
            21,5 tokens/s sur le GPU et 18,5 sur le processeur.  La vitesse d'écriture suit à peu près la taille
            des poids, que chaque token relit en entier.
        */
        constexpr double measured_bytes = 2497281472.0;
        constexpr double measured_gpu = 21.5;
        constexpr double measured_cpu = 18.5;

        std::string lower(std::string s)
        {
            for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            return s;
        }

        bool word_char(char c)
        {
            return std::isalnum(static_cast<unsigned char>(c)) || c == '_';
        }

        bool starts_with(const std::string& s, const char* prefix)
        {
            return s.rfind(prefix, 0) == 0;
        }

        // Math.round de JavaScript : la moitié va vers le haut, même pour un nombre négatif.
        double js_round(double x)
        {
            return std::floor(x + 0.5);
        }

        // Un nombre à la française avec au plus un chiffre après la virgule (toLocaleString('fr-FR')).
        std::string decimal_fr(double x)
        {
            const double r = js_round(x * 10) / 10;
            char buf[64];
            if (r == std::floor(r)) std::snprintf(buf, sizeof buf, "%.0f", r);
            else std::snprintf(buf, sizeof buf, "%.1f", r);
            std::string s = buf;
            for (char& c : s)
                if (c == '.') c = ',';
            return s;
        }
    }

    bool model_is_moe(const std::string& id, const std::string& arch)
    {
        const std::string l = lower(id);
        // /-a\d+b\b/i : un tiret, « a », des chiffres, « b », puis la fin d'un mot.
        for (size_t i = 0; i < l.size(); ++i)
        {
            if (l[i] != '-' || i + 1 >= l.size() || l[i + 1] != 'a') continue;
            size_t j = i + 2;
            while (j < l.size() && std::isdigit(static_cast<unsigned char>(l[j]))) ++j;
            if (j == i + 2 || j >= l.size() || l[j] != 'b') continue;
            if (j + 1 == l.size() || !word_char(l[j + 1])) return true;
        }
        return lower(arch).find("moe") != std::string::npos || arch == "nemochonk" || arch == "olala";
    }

    bool model_on_gpu(const std::string& arch, const std::string& quantization, bool moe)
    {
        if (moe && arch == "gemma4") return false;
        if (arch == "olala") return false;   // ses couches restent sur le processeur
        const bool wide = moe || starts_with(arch, "qwen35") || starts_with(arch, "lfm2") || arch == "qwen4exp";
        const std::string q = lower(quantization);
        // Les formats serrés des experts de Mistral 5, et celui que les fichiers de Qwen 4 emploient.
        if (arch == "nemochonk")
            for (const char* f : { "q2_k", "q3_k", "iq2_s", "iq3_xxs", "iq3_s", "mxfp4", "q4_k", "q5_k", "q6_k", "q8_0" })
                if (starts_with(q, f)) return true;
        if (arch == "qwen4exp" && starts_with(q, "iq4_xs")) return true;
        if (wide)
            return starts_with(q, "q4_k") || starts_with(q, "q5_k") || starts_with(q, "q6_k") || starts_with(q, "q5_0")
                || starts_with(q, "q8_0");
        return starts_with(q, "q4_k") || starts_with(q, "q6_k");
    }

    std::string gib_text(double bytes)
    {
        return decimal_fr(bytes / 1073741824.0) + " Go";
    }

    json assess_model(const json& m, uint64_t ram)
    {
        const double size = m["size"].as_double(0);
        const double total = m["total_size"].as_double(0);
        const double bytes = total > 0 ? total : size;
        const bool moe = model_is_moe(m["id"].str(), m["arch"].str());
        const bool gpu = model_on_gpu(m["arch"].str(), m["quantization"].str(), moe);
        const bool estimated = !moe && size > 0;
        const double speed = estimated ? (gpu ? measured_gpu : measured_cpu) * measured_bytes / size : 0;
        const double r = static_cast<double>(ram);
        std::string level = "conseille", reason = "tient largement dans la mémoire et écrit vite sur ce Mac";
        if (!ram)
        {
            level = "inconnu";
            reason = "mémoire du Mac inconnue";
        }
        else if (bytes > r * 0.5)
        {
            level = "deconseille";
            reason = "occupe plus de la moitié de la mémoire du Mac (" + gib_text(r) + ")";
        }
        else if (moe && !gpu)
        {
            level = "possible";
            reason = "mélange d’experts dont les experts tournent sur le processeur seulement, sans le GPU";
        }
        else if (bytes > r * 0.25 || (estimated && speed < 10))
        {
            level = "possible";
            reason = estimated && speed < 10
                ? "plus lent : environ " + std::to_string(static_cast<long long>(js_round(speed))) + " tokens/s attendus"
                : "prend une bonne part de la mémoire du Mac";
        }
        json o = json::object();
        o["ram"] = static_cast<unsigned long long>(ram);
        o["bytes"] = bytes;
        o["moe"] = moe;
        o["gpu"] = gpu;
        o["speed"] = estimated ? json(speed) : json();
        o["level"] = level;
        o["reason"] = reason;
        // Les mesures d'où vient la vitesse estimée, que la fiche du modèle cite.
        json basis = json::object();
        basis["bytes"] = measured_bytes;
        basis["gpu"] = measured_gpu;
        basis["cpu"] = measured_cpu;
        o["measured"] = basis;
        return o;
    }

    bool model_fits(uint64_t bytes, uint64_t loaded, uint64_t ram)
    {
        return loaded == 0 || ram == 0 || bytes + loaded <= ram / 100 * 81;
    }
}
