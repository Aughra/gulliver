// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.
#ifndef GULLIVER_HOST_MODEL_CHECK_H_
#define GULLIVER_HOST_MODEL_CHECK_H_

#include <atomic>

#include "store.h"

namespace gulliver
{

    /*
        Les fichiers d'un modèle installé sont-ils ceux de l'installation ?  Signature GGUF, taille, puis SHA-256 du
        fichier entier, projecteur compris.  Rend { verdict, severity, files : [{ file, role, bytes, sha256, expected,
        problem }] } : "fail" pour un fichier absent, changé ou d'un autre format ; "inconclusive" pour un fichier
        sans empreinte de référence, ou qui ne se lit pas.  Un objet vide : cancel est devenu vrai.
    */
    json check_model_files(const installed_model& model, const std::atomic<bool>* cancel = nullptr);

}

#endif  // GULLIVER_HOST_MODEL_CHECK_H_
