// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.
/*
    Le pont MCP de Gulliver (9.16.0) : un assistant installé sur ce Mac lance les outils d'évaluation sur un modèle
    chargé.  L'assistant lance ce programme et lui parle par son entrée et sa sortie ; aucun port n'est ouvert.

        build/macos-gulliver/bin/gulliver_mcp [GULLIVER_HOME]

    Une ligne reçue, une ligne rendue ; le protocole est dans host/mcp_server.h.  Le service fait le travail.
*/
#include <atomic>
#include <chrono>
#include <cstdio>
#include <list>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

#include "../common/version.h"
#include "../host/mcp_server.h"
#include "client_service.h"

using namespace gulliver;

namespace
{
    std::string home;

    // Un appel en cours, sur son propre fil : l'assistant peut l'annuler pendant qu'il tourne.
    struct call
    {
        std::string id;
        std::atomic<bool> cancelled{ false }, done{ false };
        std::mutex m;                               // tient client
        std::shared_ptr<httplib::Client> client;
        std::thread worker;

        // Couper la connexion : le service s'en aperçoit et arrête l'outil.  Répété, car la demande peut partir juste après.
        void cancel()
        {
            cancelled = true;
            while (!done)
            {
                {
                    std::lock_guard<std::mutex> lock(m);
                    if (client) client->stop();
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
            }
        }
    };

    void write_line(const std::string& text)
    {
        static std::mutex m;
        std::lock_guard<std::mutex> lock(m);
        std::fwrite(text.data(), 1, text.size(), stdout);
        std::fputc('\n', stdout);
        std::fflush(stdout);
    }

    // Une demande au service de ce Mac ; faux : error dit pourquoi.
    bool ask_service(call& c, const json* body, const std::string& path, json& out, std::string& error)
    {
        tls_route route;
        route.host = "localhost";
        route.port = essai::service_port(home);
        route.address = "127.0.0.1";
        route.ca_path = join_path(home, "certificates/gulliver-authority.crt");
        const std::shared_ptr<httplib::Client> client = https_client(route, error);
        if (!client) return false;
        client->set_keep_alive(false);
        client->set_read_timeout(std::chrono::hours(2));   // un outil long, ou qui attend la fin d'une mesure
        {
            std::lock_guard<std::mutex> lock(c.m);
            c.client = client;
        }
        if (c.cancelled) return false;
        const httplib::Result r = body ? client->Post(path, body->dump(), "application/json") : client->Get(path);
        if (!r)
        {
            error = "Gulliver does not answer on this Mac (port " + std::to_string(route.port) + ", data folder " + home
                + "). Is the service running, and is this its data folder?";
            return false;
        }
        const json reply = json::parse_or_null(r->body);
        if (r->status == 200 && reply.is_object())
        {
            out = reply;
            return true;
        }
        error = reply["error"]["message"].str("");
        error = "Gulliver refused (" + std::to_string(r->status) + ")" + (error.empty() ? "." : ": " + error);
        return false;
    }

    void answer(call& c, const json& request)
    {
        mcp_service service;
        service.models = [&](json& models, std::string& error) {
            json list;
            if (!ask_service(c, nullptr, "/gulliver/v1/campaigns", list, error)) return false;
            models = list["candidates"];
            return true;
        };
        service.run = [&](const json& body, json& result, std::string& error) {
            return ask_service(c, &body, "/gulliver/v1/evaluators/run", result, error);
        };
        std::string reply;
        try
        {
            reply = answer_mcp(request, service, GULLIVER_VERSION);
        }
        catch (const std::exception& e)
        {
            reply = mcp_error(c.id, -32603, e.what());
        }
        // Une demande annulée ne reçoit pas de réponse.
        if (!c.cancelled) write_line(reply);
        c.done = true;
    }

    // Une ligne, gardée jusqu'à un octet de plus que la limite, le reste jeté ; faux à la fin de l'entrée.
    bool next_line(std::string& line)
    {
        line.clear();
        int ch = 0;
        while ((ch = std::getc(stdin)) != EOF && ch != '\n')
            if (line.size() <= mcp_longest_line) line += static_cast<char>(ch);
        return ch != EOF || !line.empty();
    }
}

int main(int argc, char** argv)
{
    if (argc > 2 || (argc == 2 && argv[1][0] == '-'))
    {
        std::fprintf(stderr, "usage: gulliver_mcp [GULLIVER_HOME]\n");
        return 2;
    }
    home = argc == 2 ? argv[1] : data_dir();
    std::list<call> calls;
    const auto forget_done = [&]() {
        for (auto it = calls.begin(); it != calls.end();)
        {
            if (!it->done) { ++it; continue; }
            it->worker.join();
            it = calls.erase(it);
        }
    };
    std::string line;
    while (next_line(line))
    {
        forget_done();
        const mcp_line m = read_mcp_line(line);
        if (m.what == mcp_line::kind::reply) write_line(m.reply);
        else if (m.what == mcp_line::kind::cancel)
        {
            for (call& c : calls)
                if (c.id == m.id) c.cancel();
        }
        else if (m.what == mcp_line::kind::request)
        {
            if (calls.size() >= 16)
            {
                write_line(mcp_error(m.id, -32603, "too many requests at once"));
                continue;
            }
            call& c = calls.emplace_back();
            c.id = m.id;
            c.worker = std::thread([&c, request = m.message]() { answer(c, request); });
        }
    }
    // L'assistant est parti : rien n'a plus à finir.
    for (call& c : calls)
    {
        c.cancel();
        c.worker.join();
    }
    return 0;
}
