// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.
#ifndef GULLIVER_PSEUDALIS_COMMON_COMMUN_H_
#define GULLIVER_PSEUDALIS_COMMON_COMMUN_H_

/*
    Ce que Pseudalis prend du code commun de Gulliver (Pseudalis 4.1.0, demande de l'humain du 2026-12-03 : un seul
    code pour les deux) : le JSON, le journal, la plate-forme, les erreurs à montrer et le chiffrement sont ceux de
    Gulliver (common/, host/), et Pseudalis vit dans gulliver::pseudalis, où ils se lisent sans préfixe.

    Seuls deux points restent à Pseudalis, parce qu'il partage le service de Gulliver sans partager ses fichiers :
      - son journal, un autre exemplaire du journal de Gulliver, écrit dans son dossier (logs/service.log) ;
        log_info() et ses voisins, déclarés ici, cachent ceux de Gulliver dans tout le code de Pseudalis ;
      - son dossier de données, pseudalis/ dans celui de Gulliver (8.0.0 ; avant, PSEUDALIS_HOME).
    Chaque fichier de Pseudalis qui écrit au journal inclut ce fichier, jamais common/log.h seul.
*/

#include "../../common/json.h"
#include "../../common/log.h"
#include "../../common/platform.h"

namespace gulliver::pseudalis
{

    // Le journal de Pseudalis, distinct de celui de Gulliver (log_file::instance()).
    log_file& journal();

    inline void log_debug(const std::string& m) { journal().write(log_level::debug, m); }
    inline void log_info(const std::string& m) { journal().write(log_level::info, m); }
    inline void log_warning(const std::string& m) { journal().write(log_level::warning, m); }
    inline void log_error(const std::string& m) { journal().write(log_level::error, m); }

    // Le dossier de données de Pseudalis : pseudalis/ dans celui de Gulliver (GULLIVER_HOME), qui l'ouvre
    // seulement quand ce dossier existe (host/pseudalis.cpp).  Un dossier anonymisation/ laissé par Gulliver
    // 8.0.0 à 8.11.2 est renommé au démarrage, base comprise.
    inline std::string data_dir() { return join_path(::gulliver::data_dir(), "pseudalis"); }
    // Le nom que ce dossier portait de Gulliver 8.0.0 à 8.11.2, pour la migration seule.
    inline std::string data_dir_8_0() { return join_path(::gulliver::data_dir(), "anonymisation"); }

}

#endif // GULLIVER_PSEUDALIS_COMMON_COMMUN_H_
