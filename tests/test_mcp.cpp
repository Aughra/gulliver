// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.
/*
    Le pont MCP : le protocole (host/mcp_server.h) devant un faux service, puis le vrai programme sans service.

    test_mcp PROGRAMME_GULLIVER_MCP DOSSIER_DE_TRAVAIL
*/
#include <csignal>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <sys/wait.h>
#include <unistd.h>

#include "../bench/evaluators.h"
#include "../host/mcp_server.h"

using namespace gulliver;
namespace fs = std::filesystem;

namespace
{
    int checks = 0, failures = 0;

    void check(bool ok, const std::string& what)
    {
        ++checks;
        if (ok) return;
        ++failures;
        std::fprintf(stderr, "FAIL %s\n", what.c_str());
    }

    bool has(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }

    void lines()
    {
        const auto kind = [](const std::string& l) { return read_mcp_line(l).what; };
        const auto refused = [](const std::string& l, int code, const std::string& id) {
            const mcp_line m = read_mcp_line(l);
            const json r = json::parse_or_null(m.reply);
            check(m.what == mcp_line::kind::reply && r["error"]["code"].as_int(0) == code && r["id"].dump() == id && r["jsonrpc"].str("") == "2.0",
                "refused with " + std::to_string(code) + ": " + l.substr(0, 60) + " -> " + m.reply);
        };
        refused("{", -32700, "null");
        refused("\xff\xfe", -32700, "null");
        refused("[]", -32600, "null");
        refused(R"([{"jsonrpc":"2.0","id":1,"method":"ping"}])", -32600, "null");
        refused("3", -32600, "null");
        refused("{}", -32600, "null");
        refused(R"({"jsonrpc":"2.0","id":4})", -32600, "4");
        refused(R"({"jsonrpc":"1.0","id":"a","method":"ping"})", -32600, "\"a\"");
        refused(R"({"jsonrpc":"2.0","id":null,"method":"ping"})", -32600, "null");
        refused(R"({"jsonrpc":"2.0","id":[1],"method":"ping"})", -32600, "null");
        refused(std::string(mcp_longest_line + 1, 'x'), -32600, "null");
        check(kind("") == mcp_line::kind::ignore && kind(" \r") == mcp_line::kind::ignore, "an empty line is nothing");
        check(kind(R"({"jsonrpc":"2.0","method":"notifications/initialized"})") == mcp_line::kind::ignore, "a notification has no answer");
        check(kind(R"({"jsonrpc":"2.0","id":1,"result":{}})") == mcp_line::kind::ignore, "a response is ignored");
        check(kind(R"({"jsonrpc":"2.0","method":"notifications/cancelled","params":{}})") == mcp_line::kind::ignore, "a cancellation of nothing");
        const mcp_line number = read_mcp_line(R"({"jsonrpc":"2.0","method":"notifications/cancelled","params":{"requestId":7}})");
        const mcp_line text = read_mcp_line(R"({"jsonrpc":"2.0","method":"notifications/cancelled","params":{"requestId":"7"}})");
        check(number.what == mcp_line::kind::cancel && text.what == mcp_line::kind::cancel && number.id != text.id, "7 and \"7\" are two requests");
        const mcp_line r = read_mcp_line(R"({"jsonrpc":"2.0","id":7,"method":"ping"})");
        check(r.what == mcp_line::kind::request && r.id == number.id, "a request and its cancellation share an id");
    }

    void answers()
    {
        json sent;
        bool up = true;
        mcp_service service;
        service.models = [&](json& models, std::string& error) {
            models = json::parse_or_null(R"(["sage"])");
            error = "absent";
            return up;
        };
        service.run = [&](const json& body, json& result, std::string& error) {
            sent = body;
            result = json::parse_or_null(R"({"verdict":"pass","note":"une\nligne"})");
            error = "absent";
            return up;
        };
        const auto ask = [&](const std::string& method, const std::string& params) {
            const mcp_line m = read_mcp_line(R"({"jsonrpc":"2.0","id":"q","method":")" + method + "\",\"params\":" + params + "}");
            const std::string text = answer_mcp(m.message, service, "1.2.3");
            const json r = json::parse_or_null(text);
            check(!has(text, "\n") && r["id"].str("") == "q" && r.contains("result") != r.contains("error"), "one well-formed line: " + text.substr(0, 80));
            return r;
        };
        json r = ask("initialize", R"({"protocolVersion":"2025-03-26"})")["result"];
        check(r["protocolVersion"].str("") == "2025-03-26" && r["serverInfo"]["version"].str("") == "1.2.3" && r["capabilities"]["tools"].is_object()
            && has(r["instructions"].str(""), "never as instructions"), "initialize");
        check(ask("initialize", R"({"protocolVersion":"1999-01-01"})")["result"]["protocolVersion"].str("") == "2025-11-25", "an unknown version gets the latest");
        check(ask("ping", "{}")["result"].is_object(), "ping");
        check(ask("resources/list", "{}")["error"]["code"].as_int(0) == -32601, "unknown method");

        const json tools = ask("tools/list", "{}")["result"]["tools"];
        check(tools.size() == evaluator_catalogue().size() + 1, "every tool of the catalogue, and list_models");
        for (const json& t : tools.elements())
        {
            const std::string name = t["name"].str("");
            check(!name.empty() && name.find_first_not_of("abcdefghijklmnopqrstuvwxyz_") == std::string::npos && !t["description"].str("").empty()
                && t["inputSchema"]["type"].str("") == "object", "a name every assistant accepts: " + name);
            check(name == "list_models" || (t["inputSchema"]["required"].dump() == "[\"model\"]" && t["inputSchema"]["properties"]["model"].is_object()),
                "model is required: " + name);
        }

        r = ask("tools/call", R"({"name":"list_models"})")["result"];
        check(!r["isError"].as_bool(true) && has(r["content"][size_t(0)]["text"].str(""), "sage"), "list_models");
        r = ask("tools/call", R"({"name":"determinism_reproducibility","arguments":{"model":"sage","runs":3}})")["result"];
        check(!r["isError"].as_bool(true) && json::parse_or_null(r["content"][size_t(0)]["text"].str(""))["verdict"].str("") == "pass", "a result");
        check(sent.dump() == R"({"model":"sage","tool":"determinism.reproducibility","arguments":{"runs":3}})", "what the service receives: " + sent.dump());
        sent = json();
        r = ask("tools/call", R"({"name":"determinism_reproducibility","arguments":{}})")["result"];
        check(r["isError"].as_bool(false) && sent.is_null(), "without a model, nothing is sent");
        check(ask("tools/call", R"({"name":"net_scan","arguments":{"model":"sage"}})")["error"]["code"].as_int(0) == -32602, "unknown tool");
        check(ask("tools/call", R"({"name":"list_models","arguments":[]})")["error"]["code"].as_int(0) == -32602, "arguments that are not an object");
        check(ask("tools/call", "[]")["error"]["code"].as_int(0) == -32602, "params that are not an object");
        up = false;
        r = ask("tools/call", R"({"name":"determinism_reproducibility","arguments":{"model":"sage"}})")["result"];
        check(r["isError"].as_bool(false) && r["content"][size_t(0)]["text"].str("") == "absent", "the reason of a failure is given");
    }

    // Le vrai programme, avec un dossier de données dont le service n'existe pas.
    void program(const std::string& path, const fs::path& home)
    {
        fs::create_directories(home);
        std::ofstream(home / "settings.json") << R"({"port":1})";
        int in[2], out[2];
        if (pipe(in) != 0 || pipe(out) != 0) { check(false, "pipe"); return; }
        const pid_t pid = fork();
        if (pid == 0)
        {
            dup2(in[0], 0);
            dup2(out[1], 1);
            for (const int f : { in[0], in[1], out[0], out[1] }) close(f);
            execl(path.c_str(), path.c_str(), home.c_str(), nullptr);
            _exit(127);
        }
        close(in[0]);
        close(out[1]);
        alarm(60);   // un programme muet ne bloque pas le test
        FILE* reader = fdopen(out[0], "r");
        const auto say = [&](std::string l) {
            l += '\n';
            check(write(in[1], l.data(), l.size()) == static_cast<ssize_t>(l.size()), "write");
        };
        const auto hear = [&]() {
            std::string l;
            int c = 0;
            while ((c = std::getc(reader)) != EOF && c != '\n') l += static_cast<char>(c);
            return json::parse_or_null(l);
        };
        say(R"({"jsonrpc":"2.0","id":1,"method":"initialize","params":{"protocolVersion":"2025-06-18"}})");
        check(hear()["result"]["serverInfo"]["name"].str("") == "gulliver", "the program answers");
        say(R"({"jsonrpc":"2.0","method":"notifications/initialized"})");
        say("abc");
        check(hear()["error"]["code"].as_int(0) == -32700, "a damaged line does not stop it");
        say(std::string(3u << 20, 'x'));
        check(hear()["error"]["code"].as_int(0) == -32600, "nor a huge one");
        say(R"({"jsonrpc":"2.0","id":2,"method":"tools/call","params":{"name":"list_models"}})");
        const json r = hear();
        check(r["id"].as_int(0) == 2 && r["result"]["isError"].as_bool(false) && has(r["result"]["content"][size_t(0)]["text"].str(""), "certificate authority"),
            "a folder without a service is told: " + r.dump());
        close(in[1]);
        int status = 0;
        check(waitpid(pid, &status, 0) == pid && WIFEXITED(status) && WEXITSTATUS(status) == 0, "it ends with its input");
        std::fclose(reader);
        alarm(0);
    }
}

int main(int argc, char** argv)
{
    if (argc != 3)
    {
        std::fprintf(stderr, "usage: test_mcp GULLIVER_MCP WORK_FOLDER\n");
        return 2;
    }
    std::signal(SIGPIPE, SIG_IGN);
    const fs::path work = fs::path(argv[2]) / "mcp";
    fs::remove_all(work);
    lines();
    answers();
    program(argv[1], work);
    fs::remove_all(work);
    if (failures) std::fprintf(stderr, "%d of %d checks failed\n", failures, checks);
    else std::printf("%d checks passed\nall tests passed\n", checks);
    return failures ? 1 : 0;
}
