// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.
#ifndef GULLIVER_COMMON_ARCHITECTURES_H_
#define GULLIVER_COMMON_ARCHITECTURES_H_

#include <algorithm>
#include <array>
#include <string_view>

namespace gulliver
{
    /*
        Les architectures (general.architecture d'un GGUF) que le moteur sait calculer (Gulliver 7.27.0).
        Une seule liste pour le moteur (engine/model_config.cpp, qui refuse les autres au chargement) et
        pour le service (host/models.cpp, qui écarte du catalogue les modèles qu'il ne pourrait pas charger
        et refuse de les télécharger).  Une architecture ajoutée au moteur s'ajoute ici.
    */
    inline constexpr std::array<std::string_view, 21> supported_architectures = {
        "llama", "mistral", "mistral3", "granite",
        "qwen2", "qwen3", "qwen3vl",
        "mixtral", "granitemoe", "qwen3moe", "qwen3vlmoe",
        "phi3",
        "qwen35", "qwen35moe", "qwen4exp",
        "nemochonk",
        "olala",
        "gemma4", "gemma3",
        "lfm2", "lfm2moe",
    };

    // Vrai pour une architecture de décodeur que le moteur sait lire (les projecteurs d'images, « clip »,
    // passent par l'encodeur de vision et ne sont pas concernés).
    constexpr bool architecture_supported(std::string_view arch)
    {
        return std::find(supported_architectures.begin(), supported_architectures.end(), arch)
            != supported_architectures.end();
    }
}

#endif
