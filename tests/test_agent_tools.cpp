// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.
/*
    test_agent_tools : les outils de l'agent exécutés par le service et le garde-fou des appels (host/agent_tools).
      - sans argument, ou avec le dossier web/js, dont le budget de recherches est alors comparé : les contrôles ;
      - avec un fichier JSON, liste de corps de POST /gulliver/v1/agent/call : écrit la réponse à chacun
        [{status, ok, text, file?}], pour les comparer à celles de l'ancienne page.
*/
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

#include "../host/agent_tools.h"

using namespace gulliver;

namespace
{
    int failures = 0;

    void check(bool ok, const std::string& what)
    {
        std::printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str());
        if (!ok) ++failures;
    }

    void same(const std::string& got, const std::string& expected, const std::string& what)
    {
        check(got == expected, what + (got == expected ? "" : " (got: " + got + ")"));
    }

    agent_reply call(const std::string& name, const json& args, const std::vector<agent_document>& documents = {})
    {
        agent_request r;
        r.name = name;
        r.arguments = args.dump();
        r.documents = documents;
        return agent_call(r);
    }

    std::string calc(const std::string& expression)
    {
        json a = json::object();
        a["expression"] = expression;
        return call("calculator", a).text;
    }

    std::string query(const std::string& q)
    {
        json a = json::object();
        a["query"] = q;
        return a.dump();
    }

    int compare(const char* file)
    {
        std::ifstream in(file, std::ios::binary);
        std::stringstream ss;
        ss << in.rdbuf();
        json cases, out = json::array();
        if (!json::parse(ss.str(), cases, nullptr, 128, size_t(1) << 24) || !cases.is_array())
        {
            std::fprintf(stderr, "test_agent_tools: %s is not a JSON list\n", file);
            return 2;
        }
        for (const json& c : cases.elements())
        {
            agent_request r;
            r.name = c["name"].str();
            r.arguments = c["arguments"].str();
            r.offered = c["offered"].as_bool(true);
            for (const json& p : c["step"].elements()) r.step.push_back({ p["name"].str(), p["arguments"].str() });
            for (const json& p : c["calls"].elements())
                r.calls.push_back({ p["name"].str(), p["arguments"].str(), p["ok"].as_bool(), p["seen"].as_bool() });
            for (const json& d : c["documents"].elements()) r.documents.push_back({ d["name"].str(), d["text"].str(), true });
            const agent_reply a = agent_call(r);
            json o = json::object();
            o["status"] = a.status; o["ok"] = a.ok; o["text"] = a.text;
            if (a.has_file)
            {
                json f = json::object();
                f["name"] = a.file_name; f["content"] = a.file_content;
                o["file"] = f;
            }
            out.push_back(o);
        }
        std::printf("%s\n", out.dump().c_str());
        return 0;
    }
}

int main(int argc, char** argv)
{
    if (argc == 2 && !std::filesystem::is_directory(argv[1])) return compare(argv[1]);
    if (argc == 2)
    {
        // La page dit le même nombre de recherches que le service.
        std::ifstream in(std::string(argv[1]) + "/tools.js", std::ios::binary);
        std::stringstream ss;
        ss << in.rdbuf();
        check(ss.str().find("export const searchBudget = " + std::to_string(agent_search_budget) + ";") != std::string::npos,
            "the page tells the same search budget");
    }

    same(calc("(3.5 + 2) * 4 ^ 2"), "88", "calculator: operators and parentheses");
    same(calc("17,5 % de 2 340"), "409.5", "calculator: French percentage, decimal comma, thousands");
    same(calc("2340 * 17.5%"), "409.5", "calculator: a trailing percentage");
    same(calc("17 mod 5 + 17 % 5"), "4", "calculator: remainders");
    same(calc("0.1 + 0.2"), "0.3", "calculator: fifteen digits");
    same(calc("2^3^2"), "512", "calculator: powers from the right");
    same(calc("max(1, 5; 3) - min(2,1)"), "4", "calculator: commas of a function are not decimal");
    same(calc("170!"), "7.25741561530799e+306", "calculator: a large number as JavaScript writes it");
    same(calc("1/10^7"), "1e-7", "calculator: a small number as JavaScript writes it");
    same(calc("round(-2.5) + round(2.5)"), "1", "calculator: halves round up");
    same(calc("1/0"), "Not a finite number", "calculator: a division by zero");
    same(calc("2 + foo"), "Error: unknown name foo at position 7", "calculator: an unknown name");
    same(calc(std::string(100000, '(') + "1"), "Error: too many nested operations at position 200",
        "calculator: hostile nesting is refused");
    same(calc(std::string(100000, '-') + "1"), "Error: too many nested operations at position 200",
        "calculator: hostile signs are refused");
    same(call("calculator", json::object()).text, "Error: unknown name undefined at position 9", "calculator: no expression");

    const std::string text = "Avant\n## Slide 1: Début\nun 😀\n## Slide 2 (hidden): Fin\ndeux";
    const std::vector<agent_document> docs = { { "Notes.txt", "rien", true }, { "Plan.pptx", text, true } };
    json a = json::object();
    a["name"] = "plan";
    same(call("document_outline", a, docs).text, "[Plan.pptx, 59 characters, 3 parts]\n(beginning): 6 characters\n"
        "Slide 1: Début: 24 characters\nSlide 2 (hidden): Fin: 29 characters", "outline: parts and sizes in UTF-16 units");
    a["part"] = "slide 2";
    same(call("read_document", a, docs).text, "[Plan.pptx, slide 2, characters 0 to 29 of 29]\n## Slide 2 (hidden): Fin\ndeux",
        "read: a part by the start of its title");
    a["part"] = "Slide 9";
    same(call("read_document", a, docs).text, "No part \"Slide 9\" in Plan.pptx. Parts: Slide 1: Début, Slide 2 (hidden): Fin",
        "read: an unknown part lists the parts");
    a.erase("part");
    a["offset"] = "6";
    a["length"] = "all";
    same(call("read_document", a, docs).text.substr(0, 45), "[Plan.pptx, characters 6 to 59 of 59]\n## Slid", "read: an offset written as a text");
    a["name"] = "absent";
    same(call("read_document", a, docs).text, "No document named \"absent\". Documents: Notes.txt, Plan.pptx", "read: an unknown document");
    a["name"] = "notes.txt";
    const agent_reply missing = call("read_document", a, { { "Plan.pptx", "", false }, { "Notes.txt", "", false } });
    check(missing.status == "document" && missing.document == 1, "read: the service asks for the text it needs");

    same(agent_file_name("a.command"), "a.command.txt", "file: a macOS program");
    same(agent_file_name("b.exe . "), "b.exe.txt", "file: a Windows program behind dots and spaces");
    same(agent_file_name("../x/y.md"), ".._x_y.md", "file: no path");
    same(agent_file_name(""), "file.txt", "file: no name");
    json f = json::object();
    f["name"] = "r.md";
    f["content"] = "😀é";
    const agent_reply made = call("create_file", f);
    check(made.ok && made.has_file && made.file_content == "😀é", "file: the content");
    same(made.text, "The file r.md (3 characters) is offered to the user.", "file: its length in UTF-16 units");

    agent_request r;
    r.name = "search_documents";
    r.arguments = query("Vitamine D  hiver");
    same(agent_call(r).status, "page", "guard: a first search runs in the page");
    r.step = { { "search_documents", "{ \"query\": \"vitamine d hiver \" }" } };
    same(agent_call(r).status, "duplicate", "guard: the same call twice in a step");
    r.step.clear();
    r.calls = { { "search_documents", query("vitamine d hiver"), true, true } };
    same(agent_call(r).status, "repeat", "guard: a call already run");
    r.calls[0].seen = false;
    same(agent_call(r).status, "page", "guard: its result left the request");
    r.calls = { { "search_documents", query("vitamine d hiver"), false, true } };
    same(agent_call(r).status, "page", "guard: a failed call runs once more");
    r.calls.push_back(r.calls[0]);
    same(agent_call(r).status, "repeat", "guard: not twice more");
    r.calls = { { "search_documents", query("l'hiver et la vitamine D 2026"), true, true },
        { "search_documents", query("la vitamine D"), true, true } };
    same(agent_call(r).status, "repeat", "guard: a third search on the same subject");
    r.arguments = query("vitamine C hiver");
    same(agent_call(r).status, "page", "guard: another vitamin is another subject");
    r.calls.clear();
    for (int i = 0; i < 8; ++i) r.calls.push_back({ "search_documents", query("sujet" + std::to_string(i)), true, true });
    same(agent_call(r).status, "budget", "guard: the ninth search");
    r.name = "calculator";
    r.offered = false;
    check(agent_call(r).status == "done" && !agent_call(r).ok, "a tool that is not offered does not run");
    std::printf("%s\n", failures ? "some checks failed" : "all checks passed");
    return failures ? 1 : 0;
}
