// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.
#ifndef GULLIVER_BENCH_BRAIN_JSON_H_
#define GULLIVER_BENCH_BRAIN_JSON_H_

#include <string>

#include "../common/json.h"

namespace gulliver
{

    // Ce que l'appelant attend de la réponse : une liste, un objet, ou l'un des deux.
    enum class brain_json_kind { any, array, object };

    // Retire une valeur JSON de la réponse d'un modèle, en réparant ce qui se répare sans changer
    // ce qu'il a dit : texte autour, blocs de code, guillemets typographiques, virgule en trop,
    // réponse coupée en route (l'élément inachevé est abandonné, les précédents sont gardés).
    // Quand la réponse en contient plusieurs du type attendu, la dernière est rendue : un modèle qui
    // s'explique d'abord répond à la fin.  Rend false, avec la raison dans `error`, si rien n'est lisible.
    bool extract_brain_json(const std::string& reply, brain_json_kind expect, json& out, std::string& error);

}

#endif  // GULLIVER_BENCH_BRAIN_JSON_H_
