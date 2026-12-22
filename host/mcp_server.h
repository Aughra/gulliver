// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.
#ifndef GULLIVER_HOST_MCP_SERVER_H_
#define GULLIVER_HOST_MCP_SERVER_H_

#include <functional>
#include <string>

#include "../common/json.h"

namespace gulliver
{

    /*
        Le protocole MCP (Model Context Protocol) : un assistant demande la liste des outils, puis en appelle un.
        Ici, des lignes de JSON-RPC 2.0 sans réseau ni fil ; tools/gulliver_mcp.cpp les lit et les écrit.
    */

    struct mcp_line
    {
        enum class kind
        {
            ignore,                 // une notification sans effet, la réponse à une demande qu'on n'a pas faite
            reply,                  // la ligne est fautive : renvoyer reply telle quelle
            request,                // message est une demande ; answer_mcp() y répond
            cancel                  // l'assistant n'attend plus la demande id
        } what = kind::ignore;
        std::string id;             // sous sa forme JSON : 1 et "1" sont deux demandes
        std::string reply;
        json message;
    };

    // La plus longue ligne admise, en octets.
    constexpr size_t mcp_longest_line = 1u << 20;

    mcp_line read_mcp_line(const std::string& line);

    // Une réponse d'erreur, sur une ligne ; id sous sa forme JSON.
    std::string mcp_error(const std::string& id, int code, const std::string& message);

    // Ce que le service fait pour l'assistant ; faux : error dit pourquoi, en une phrase.
    struct mcp_service
    {
        std::function<bool(json& models, std::string& error)> models;
        // body : { model, tool, arguments }, avec le nom de l'outil dans le catalogue.
        std::function<bool(const json& body, json& result, std::string& error)> run;
    };

    // La réponse à une demande, sur une ligne.
    std::string answer_mcp(const json& request, const mcp_service& service, const std::string& version);

}

#endif  // GULLIVER_HOST_MCP_SERVER_H_
