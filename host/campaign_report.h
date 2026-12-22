// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.
#ifndef GULLIVER_HOST_CAMPAIGN_REPORT_H_
#define GULLIVER_HOST_CAMPAIGN_REPORT_H_

#include <string>
#include <vector>

#include "../common/json.h"

namespace gulliver
{

    /*
        Le rapport d'un modèle évalué (campaigns.h), en français : une suite de blocs, que chaque format écrit à sa
        façon.  Les blocs portent du texte brut : une réponse de modèle est hostile par nature, et c'est à celui qui
        écrit le fichier de la rendre inerte.
    */
    struct report_line
    {
        std::string label;                         // en gras, devant ; souvent vide
        std::string text;
    };

    struct report_part
    {
        enum class kind { heading, paragraph, list, table, quote } type = kind::paragraph;
        int level = 0;                             // d'un titre : 1 à 3
        std::vector<report_line> lines;            // titre, paragraphe, citation : une ligne ; liste : une par point
        std::vector<std::string> headers;          // d'un tableau
        std::vector<std::vector<std::string>> rows;
    };

    struct report_source
    {
        json campaign;                             // l'en-tête : id, created, finished, brain
        json result;                               // le résultat d'un modèle, avec sa note
        json packs;                                // les paquets de sondes d'aujourd'hui, pour les énoncés
        json names;                                // bench/data/noms_fr.json
    };

    // Une feuille du classeur : une ligne de titres, puis des cellules ; un nombre y reste un nombre.
    struct report_sheet
    {
        std::string name;
        std::vector<std::string> headers;
        std::vector<int> widths;                   // en caractères, une par titre
        std::vector<std::vector<json>> rows;
    };

    std::vector<report_part> report_blocks(const report_source& source);
    std::string report_markdown(const std::vector<report_part>& blocks);
    json report_json(const report_source& source);
    std::vector<report_sheet> report_sheets(const report_source& source);

    // « evaluation-<modèle>-<date> », sans extension : lettres, chiffres, point, tiret et souligné seulement.
    std::string report_file_name(const report_source& source);

    // Ce que vaut un niveau de 1 à 10 ; les mots de la page (web/js/probes.js, levelMeaning).
    std::string level_meaning(int level);

}

#endif  // GULLIVER_HOST_CAMPAIGN_REPORT_H_
