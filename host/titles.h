// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.
#ifndef GULLIVER_HOST_TITLES_H_
#define GULLIVER_HOST_TITLES_H_

/*
    Le titre d'une discussion écrit par le modèle de fond, préparé et vérifié par le service (Gulliver 7.35.0,
    morceau 8 de docs/inventaire-javascript.md), à l'identique de la page qui le faisait (web/js/background.js) :
      - title_messages : la demande au modèle (consigne, exemples, question) ;
      - clean_title : le titre tel que le modèle l'écrit, sans ses guillemets, ses marques et sa ponctuation finale ;
      - poor_title : vrai quand le titre est vide, trop long, ou répète les premiers mots de la question ;
      - keep_start : le début d'un texte, coupé à une fin de phrase (keepStart de web/js/context.js).
    Les longueurs se comptent comme en JavaScript, en unités UTF-16, et les espaces sont ceux de JavaScript.
*/

#include <string>

#include "../common/json.h"

namespace gulliver
{
    json title_messages(const std::string& question, bool again);
    std::string clean_title(const std::string& text);
    bool poor_title(const std::string& title, const std::string& question);
    std::string keep_start(const std::string& text, size_t max);
    // La fin d'un texte, reprise à un début de phrase et précédée de « … » (keepEnd de web/js/context.js).
    std::string keep_end(const std::string& text, size_t max);
    // La trim de JavaScript : les espaces et fins de ligne au sens d'ECMAScript, aux deux bouts.
    std::string js_trim(const std::string& text);
    // La longueur d'un texte en JavaScript, en unités UTF-16.
    size_t js_length(const std::string& text);
}

#endif  // GULLIVER_HOST_TITLES_H_
