// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.
#ifndef GULLIVER_HOST_AGENT_TOOLS_H_
#define GULLIVER_HOST_AGENT_TOOLS_H_

/*
    Les outils du mode agent que le service exécute, et le garde-fou des appels qu'un modèle répète (morceau 14 de
    docs/inventaire-javascript.md), à l'identique de la page qui les faisait (web/js/tools.js) :
      - calculator : l'arithmétique, par une descente récursive, sans rien exécuter d'autre ;
      - document_outline et read_document : le plan et la lecture d'un document, partie par partie ;
      - create_file : le nom sans danger d'un fichier, et son contenu ;
      - le garde-fou : un appel écrit deux fois dans l'étape, un appel déjà fait dans la réponse, une recherche sur un
        sujet déjà cherché, ou de trop.
    Le service ne garde rien d'un appel à l'autre : la page envoie les appels déjà faits.  Les longueurs se comptent
    comme en JavaScript, en unités UTF-16, et les nombres s'écrivent comme lui.
*/

#include <string>
#include <vector>

#include "../common/json.h"

namespace gulliver
{
    // Le nombre de recherches d'un même outil dans une réponse.
    constexpr size_t agent_search_budget = 8;

    struct agent_past_call
    {
        std::string name;
        std::string arguments;
        bool ok = true;
        bool seen = true;   // le modèle lit encore tout son résultat
    };

    struct agent_document
    {
        std::string name;
        std::string text;
        bool has_text = false;
    };

    struct agent_request
    {
        std::string name;
        std::string arguments;                 // le texte JSON que le modèle a écrit
        bool offered = true;                   // l'outil est proposé dans la réponse
        std::vector<agent_past_call> step;     // les appels antérieurs de la même étape
        std::vector<agent_past_call> calls;    // les appels exécutés de la réponse, dans l'ordre
        std::vector<agent_document> documents;
    };

    struct agent_reply
    {
        /*
            done : exécuté ; duplicate, repeat, budget : refusé par le garde-fou ; page : permis, à exécuter par la
            page ; document : le texte du document numéro `document` manque, à renvoyer avec le même appel.
        */
        std::string status = "done";
        bool ok = false;
        std::string text;
        int document = -1;
        bool has_file = false;
        std::string file_name, file_content;
    };

    agent_reply agent_call(const agent_request& request);

    // Le nom d'un fichier que crée l'agent, qu'aucun système n'ouvre comme un programme.
    std::string agent_file_name(const std::string& name);
}

#endif  // GULLIVER_HOST_AGENT_TOOLS_H_
