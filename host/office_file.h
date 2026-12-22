// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.
#ifndef GULLIVER_HOST_OFFICE_FILE_H_
#define GULLIVER_HOST_OFFICE_FILE_H_

#include <string>
#include <vector>

#include "campaign_report.h"

namespace gulliver
{

    /*
        Le rapport d'une évaluation en document Word (.docx) et en classeur (.xlsx), écrits à la main : un ZIP de
        fichiers XML, sans bibliothèque.  Aucun lien, aucune image, aucune formule, aucune macro n'y est jamais
        écrit : les textes d'un modèle, hostiles par nature, n'y sont que des caractères.
    */
    std::string office_document(const std::vector<report_part>& blocks);
    std::string office_workbook(const std::vector<report_sheet>& sheets);

    // Un texte sûr dans du XML : UTF-8 réparé, caractères interdits retirés, « & < > " » échappés.
    std::string office_text(const std::string& text);

}

#endif  // GULLIVER_HOST_OFFICE_FILE_H_
