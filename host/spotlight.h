// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.
#ifndef GULLIVER_HOST_SPOTLIGHT_H_
#define GULLIVER_HOST_SPOTLIGHT_H_

/*
    Les contenus donnés au modèle, délimités par des balises (spotlighting, R34 du guide ANSSI-PA-119),
    mis en forme par le service (Gulliver 7.31.0), à l'identique de la page (asData et asAttr de
    web/js/context.js, et le bloc <excerpts> de web/js/composer.js, retiré de la page) :
      - as_data : un texte ne peut ni fermer ni ouvrir lui-même les balises <excerpts>, <excerpt>,
        <document> et <tool_result> (casse ignorée) : leur « < » devient « &lt; » ;
      - as_attr : une valeur d'attribut (un nom de fichier, un endroit) reste entre ses guillemets ;
      - excerpts_block : le bloc des extraits trouvés pour une question, vide sans extrait.
*/

#include <string>
#include <vector>

namespace gulliver
{
    std::string as_data(const std::string& text);
    std::string as_attr(const std::string& value);

    struct block_excerpt
    {
        std::string name;
        std::string where;
        std::string text;
        bool image = false;   // la description d'une image du projet
    };

    std::string excerpts_block(const std::vector<block_excerpt>& excerpts);
}

#endif // GULLIVER_HOST_SPOTLIGHT_H_
