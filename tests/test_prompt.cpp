// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.

/*
    Le prompt d'une discussion assemblé par le service (host/prompt.h).

        test_prompt                     quelques contrôles
        test_prompt cas.json            {tokens: [texte...], days: [jour...], modes: [[projet, working,
                                        read, discussion]...], web: [bool...],
                                        systems: [[discussion, projet, réglages, working, read, set,
                                        stopped, jour de secours]...],
                                        contents: [[question, coupes]...],
                                        requests: [[discussion, système, coupes, images]...],
                                        poids: [[discussion, système, coupes, images, mesures,
                                        tokens]...], kept: [[fixes, place]...],
                                        next: [[discussion, système, coupes, images, mesures, tokens,
                                        cible]...],
                                        ajust: [[discussion, système, coupes, images,
                                        [excédent...]]...]} -> les résultats en JSON sur la sortie, pour les
                                        comparer aux fonctions qu'avait la page jusqu'à la 9.32.0
                                        (web/js/context.js, composer.js, tools.js, web.js) et à
                                        web/js/indexing.js.  set et stopped sont [agent, web, search] ou null.
*/

#include <cstdio>
#include <cstring>
#include <cmath>
#include <vector>
#include <fstream>
#include <iterator>
#include <string>

#include "../host/prompt.h"

using namespace gulliver;

static int failures = 0;

static void check(bool ok, const char* what)
{
    std::printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) ++failures;
}

static std::string read_file(const std::string& path)
{
    std::ifstream in(path, std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
}

// Les coupes de l'ajustement, lues d'un cas : {texts, results, no_reasoning, summary, steps} ou null.
static bool cuts_of(const json& v, context_cuts& out)
{
    if (!v.is_object()) return false;
    if (v.contains("texts") && v["texts"].is_object())
        for (const auto& kv : v["texts"].items()) out.texts[kv.first] = static_cast<long>(kv.second.as_double(0));
    if (v.contains("results") && v["results"].is_object())
        for (const auto& kv : v["results"].items())
            out.results[kv.first] = static_cast<long>(kv.second.as_double(0));
    if (v.contains("no_reasoning") && v["no_reasoning"].is_array())
        for (const auto& k : v["no_reasoning"].elements()) out.no_reasoning.insert(k.as_string());
    out.summary = v.contains("summary") && v["summary"].is_number()
        ? static_cast<long>(v["summary"].as_double(0)) : -1;
    out.steps = v.contains("steps") ? static_cast<long>(v["steps"].as_double(0)) : 0;
    return true;
}

// Les images d'une requête, lues d'un cas : {read, placeholders, urls}.
static prompt_media media_of(const json& v)
{
    prompt_media m;
    if (!v.is_object()) return m;
    m.read = v["read"].as_bool(false);
    m.placeholders = v["placeholders"].as_bool(false);
    if (v.contains("urls") && v["urls"].is_object())
        for (const auto& kv : v["urls"].items()) m.urls[kv.first] = kv.second.as_string();
    return m;
}

// Les tokens déjà mesurés des images, par identifiant.
static std::map<std::string, long> measured_of(const json& v)
{
    std::map<std::string, long> out;
    if (v.is_object()) for (const auto& kv : v.items()) out[kv.first] = static_cast<long>(kv.second.as_double(0));
    return out;
}

/*
    Les bits d'un double, en hexadécimal : la seule écriture qu'on puisse comparer sans ambiguïté à celle
    de JavaScript, dont les règles d'affichage des nombres ne sont pas celles de printf.
*/
static std::string bits_of(double v)
{
    unsigned long long bits = 0;
    std::memcpy(&bits, &v, sizeof(bits));
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%016llx", bits);
    return buf;
}

// L'état des coupes après un ajustement, pour mesurer quelles listes ont servi.
static json cuts_dump(const context_cuts& cuts)
{
    json out = json::object(), texts = json::object(), results = json::object(), none = json::array();
    for (const auto& kv : cuts.texts) texts[kv.first] = static_cast<double>(kv.second);
    for (const auto& kv : cuts.results) results[kv.first] = static_cast<double>(kv.second);
    for (const auto& k : cuts.no_reasoning) none.push_back(k);
    out["texts"] = texts;
    out["results"] = results;
    out["no_reasoning"] = none;
    out["summary"] = static_cast<double>(cuts.summary);
    out["steps"] = static_cast<double>(cuts.steps);
    return out;
}

static prompt_tools tools_of(const json& v)
{
    prompt_tools t;
    t.agent = v[static_cast<size_t>(0)].as_bool(false);
    t.web = v[static_cast<size_t>(1)].as_bool(false);
    t.search = v[static_cast<size_t>(2)].as_bool(false);
    return t;
}

int main(int argc, char** argv)
{
    const bool cases_mode = argc > 1 && std::string(argv[1]).find(".json") != std::string::npos;
    if (cases_mode)
    {
        json cases;
        if (!json::parse(read_file(argv[1]), cases))
        {
            std::fprintf(stderr, "test_prompt: unreadable %s\n", argv[1]);
            return 2;
        }
        json out = json::object(), tokens = json::array(), days = json::array(), modes = json::array(),
             webs = json::array(), systems = json::array();
        for (const auto& t : cases["tokens"].elements())
            tokens.push_back(static_cast<double>(estimate_tokens(t.as_string())));
        for (const auto& d : cases["days"].elements()) days.push_back(day_text(d.as_string()));
        for (const auto& m : cases["modes"].elements())
        {
            prompt_caps caps;
            caps.working = static_cast<long>(m[static_cast<size_t>(1)].as_double(0));
            caps.read = m[static_cast<size_t>(2)].as_double(0);
            modes.push_back(knowledge_mode(m[static_cast<size_t>(0)], caps, m[static_cast<size_t>(3)]));
        }
        for (const auto& w : cases["web"].elements()) webs.push_back(web_instructions(w.as_bool(false)));
        for (const auto& c : cases["systems"].elements())
        {
            prompt_caps caps;
            caps.working = static_cast<long>(c[static_cast<size_t>(3)].as_double(0));
            caps.read = c[static_cast<size_t>(4)].as_double(0);
            const json& set = c[static_cast<size_t>(5)];
            const json& stopped = c[static_cast<size_t>(6)];
            prompt_tools a, b;
            if (set.is_array()) a = tools_of(set);
            if (stopped.is_array()) b = tools_of(stopped);
            systems.push_back(system_prompt(c[static_cast<size_t>(0)], c[static_cast<size_t>(1)],
                c[static_cast<size_t>(2)], caps, set.is_array() ? &a : nullptr,
                stopped.is_array() ? &b : nullptr, c[static_cast<size_t>(7)].as_string()));
        }
        json contents = json::array(), requests = json::array();
        for (const auto& c : cases["contents"].elements())
        {
            context_cuts cuts;
            const bool any = cuts_of(c[static_cast<size_t>(1)], cuts);
            contents.push_back(user_content(c[static_cast<size_t>(0)], any ? &cuts : nullptr));
        }
        for (const auto& r : cases["requests"].elements())
        {
            context_cuts cuts;
            const bool any = cuts_of(r[static_cast<size_t>(2)], cuts);
            requests.push_back(api_messages(r[static_cast<size_t>(0)], r[static_cast<size_t>(1)].as_string(),
                any ? &cuts : nullptr, media_of(r[static_cast<size_t>(3)])));
        }
        // L'étape 3 : le poids d'une liste, l'échelle, keptTokens, nextStart, shortenOldest.
        json weights = json::array(), kept = json::array(), starts = json::array(), fits = json::array();
        for (const auto& c : cases["poids"].elements())
        {
            context_cuts cuts;
            const bool any = cuts_of(c[static_cast<size_t>(2)], cuts);
            const std::map<std::string, long> known = measured_of(c[static_cast<size_t>(4)]);
            prompt_image_map pictures;
            const json list = api_messages(c[static_cast<size_t>(0)],
                c[static_cast<size_t>(1)].as_string(), any ? &cuts : nullptr,
                media_of(c[static_cast<size_t>(3)]), &pictures);
            const prompt_weight w = weigh(list, &pictures, known);
            const double scale = token_scale(w, c[static_cast<size_t>(5)].as_double(0));
            json one = json::object();
            one["chars"] = bits_of(w.chars);
            one["tokens"] = bits_of(w.tokens);
            one["scale"] = bits_of(scale);
            one["of"] = bits_of(estimated_tokens(w, scale));
            weights.push_back(one);
        }
        for (const auto& c : cases["kept"].elements())
            kept.push_back(bits_of(kept_tokens(c[static_cast<size_t>(0)].as_double(0),
                c[static_cast<size_t>(1)].as_double(0))));
        for (const auto& c : cases["next"].elements())
        {
            const json& talk = c[static_cast<size_t>(0)];
            const std::string system = c[static_cast<size_t>(1)].as_string();
            context_cuts cuts;
            const bool any = cuts_of(c[static_cast<size_t>(2)], cuts);
            const prompt_media media = media_of(c[static_cast<size_t>(3)]);
            const std::map<std::string, long> known = measured_of(c[static_cast<size_t>(4)]);
            prompt_image_map pictures;
            const json list = api_messages(talk, system, any ? &cuts : nullptr, media, &pictures);
            const double scale = token_scale(weigh(list, &pictures, known),
                c[static_cast<size_t>(5)].as_double(0));
            const auto tokens_at = [&](long begins) {
                json copy = talk;
                copy["contextStart"] = static_cast<double>(begins);
                prompt_image_map at;
                const json built = api_messages(copy, system, any ? &cuts : nullptr, media, &at);
                return estimated_tokens(weigh(built, &at, known), scale);
            };
            starts.push_back(static_cast<double>(
                next_start(talk, tokens_at, c[static_cast<size_t>(6)].as_double(0))));
        }
        for (const auto& c : cases["ajust"].elements())
        {
            context_cuts cuts;
            cuts_of(c[static_cast<size_t>(2)], cuts);
            json oks = json::array();
            for (const auto& e : c[static_cast<size_t>(4)].elements())
                oks.push_back(shorten_oldest(c[static_cast<size_t>(0)], cuts,
                    static_cast<long>(e.as_double(0))));
            json one = json::object();
            one["ok"] = oks;
            one["messages"] = api_messages(c[static_cast<size_t>(0)],
                c[static_cast<size_t>(1)].as_string(), &cuts, media_of(c[static_cast<size_t>(3)]));
            one["cuts"] = cuts_dump(cuts);
            fits.push_back(one);
        }
        // Ce qu'une discussion occupe (9.33.0) : [corps de la route, contexte], un token pour 3,5 caractères.
        json contexts = json::array();
        for (const auto& c : cases["contexts"].elements())
            contexts.push_back(context_reply(c[static_cast<size_t>(0)], [&c](const json& list) {
                double chars = 0;
                for (const json& m : list.elements()) chars += static_cast<double>(js_json_length(m));
                json r = json::object();
                r["tokens"] = std::floor(chars / 3.5);
                r["context"] = c[static_cast<size_t>(1)];
                return r;
            }));
        out["contexts"] = contexts;
        out["poids"] = weights;
        out["kept"] = kept;
        out["next"] = starts;
        out["ajust"] = fits;
        out["contents"] = contents;
        out["requests"] = requests;
        out["tokens"] = tokens;
        out["days"] = days;
        out["modes"] = modes;
        out["web"] = webs;
        out["systems"] = systems;
        const std::string dump = out.dump();
        std::fwrite(dump.data(), 1, dump.size(), stdout);
        return 0;
    }

    // estimate_tokens : les trois familles d'écritures, et un emoji qui compte pour deux.
    check(estimate_tokens("") == 0, "no text, no token");
    check(estimate_tokens("abcd") == 2, "four latin letters make two tokens");
    // 36 lettres : 36 / 3,6 = 10 pile.
    check(estimate_tokens("abcdefghijklmnopqrstuvwxyz0123456789") == 10, "thirty-six letters make ten tokens");
    // Quatre idéogrammes : 4 x 0,75 = 3.
    check(estimate_tokens("\xe6\x97\xa5\xe6\x9c\xac\xe8\xaa\x9e\xe6\x96\x87") == 3, "four ideograms make three tokens");
    // Quatre lettres cyrilliques : 4 / 2,2 = 1,81..., arrondi au-dessus.
    check(estimate_tokens("\xd0\xbf\xd1\x80\xd0\xb8\xd0\xb2") == 2, "four cyrillic letters make two tokens");
    // Un emoji vaut deux caractères latins, comme la paire de substituts de JavaScript : 2 / 3,6 -> 1.
    check(estimate_tokens("\xf0\x9f\x98\x80") == 1, "an emoji counts as two latin characters");

    // day_text : le nom du jour, et un texte qui n'a pas la forme d'un jour rendu tel quel.
    check(day_text("2026-12-10") == "2026-12-10 (Thursday)", "the tenth of December 2026 is a Thursday");
    check(day_text("1970-01-01") == "1970-01-01 (Thursday)", "the first of January 1970 is a Thursday");
    check(day_text("2000-02-29") == "2000-02-29 (Tuesday)", "the leap day of 2000 is a Tuesday");
    check(day_text("hier") == "hier", "a text that is not a day is kept as it is");
    check(day_text("2026-13-01") == "2026-13-01 (Friday)", "a thirteenth month is the January of the next year");
    check(day_text("0001-01-01") == "0001-01-01 (Tuesday)", "the year one is the year 1901, as Date.UTC reads it");
    check(day_text("0099-12-31") == "0099-12-31 (Friday)", "and the year ninety-nine is 1999");
    check(day_text("0000-01-01") == "0000-01-01 (Monday)", "the year zero is 1900");
    check(day_text("0100-01-01") == "0100-01-01 (Friday)", "but the year one hundred is itself");

    // whole_tokens : la plus petite des deux limites.
    prompt_caps small;
    small.working = 8192;
    small.read = 128;
    check(whole_tokens(small, 0.3, 60) == 2457.6, "the share of the context is the smaller limit here");
    prompt_caps fast;
    fast.working = 131072;
    fast.read = 2000;
    check(whole_tokens(fast, 0.3, 60) == 39321.6, "the share stays the smaller limit on a fast machine");
    prompt_caps slow;
    slow.working = 131072;
    slow.read = 100;
    check(whole_tokens(slow, 0.3, 60) == 6000, "a slow reading becomes the smaller limit");

    // knowledge_mode : sans document, en entier, et en recherche quand les documents sont trop longs.
    json project = json::object(), files = json::array(), conversation = json::object();
    check(knowledge_mode(project, small, conversation) == "none", "a project without a document gives none");
    json file = json::object();
    file["name"] = "note.txt";
    file["format"] = "txt";
    file["text"] = "un texte court";
    files.push_back(file);
    project["files"] = files;
    check(knowledge_mode(project, small, conversation) == "whole", "a short document is read whole");
    conversation["knowledgeSearch"] = true;
    check(knowledge_mode(project, small, conversation) == "search", "the discussion may ask for a search");
    conversation["knowledgeSearch"] = false;
    json big = json::object();
    big["name"] = "gros.txt";
    big["format"] = "txt";
    big["text"] = std::string(40000, 'a');
    json two = json::array();
    two.push_back(big);
    project["files"] = two;
    check(knowledge_mode(project, small, conversation) == "search", "a document too long goes to search");

    // web_instructions : les deux formes, et la citation dans les deux.
    const std::string with = web_instructions(true), without = web_instructions(false);
    check(with.find("web_search") != std::string::npos, "the search form names web_search");
    check(without.find("web_search") == std::string::npos, "the form without search does not name it");
    check(with.find(citation_instructions) != std::string::npos, "the search form cites its addresses");
    check(without.find(citation_instructions) != std::string::npos, "the other form cites them too");

    /*
        system_prompt : d'abord une discussion nue, puis une discussion qui porte **toutes** les parties
        à la fois, pour fixer leur ordre (le projet, le jour, la règle des données, le nom, la consigne de
        l'humain, la mémoire, l'agent, le web).
    */
    json bare = json::object(), settings = json::object(), none = json::object();
    bare["day"] = "2026-12-10";
    const std::string plain = system_prompt(bare, json(), settings, small, nullptr, nullptr, "2026-12-10");
    check(plain == std::string("Current date: 2026-12-10 (Thursday).\n\n") + data_rule,
        "a bare discussion gives the date and the data rule");
    json dayless = json::object();
    check(system_prompt(dayless, json(), settings, small, nullptr, nullptr, "2026-12-25")
            .find("Current date: 2026-12-25 (Friday).") == 0,
        "a discussion without a day takes the one given");

    json full = json::object(), p = json::object(), st = json::object();
    full["day"] = "2026-12-10";
    full["memory"] = "Il aime les tortues.";
    p["name"] = "Portage";
    p["description"] = "Le fork Mac.";
    p["instructions"] = "Réponds en français.";
    p["files"] = files;
    json pictures = json::array();
    json picture = json::object();
    picture["name"] = "schema.png";
    pictures.push_back(picture);
    p["images"] = pictures;
    st["userName"] = "papy cyber";
    st["systemPrompt"] = "Sois bref.";
    st["memoryEnabled"] = true;
    prompt_tools set;
    set.agent = true;
    set.web = true;
    set.search = true;
    const std::string whole = system_prompt(full, p, st, small, &set, nullptr, "2026-12-10");
    const char* const order[] = { "This discussion belongs to the project \"Portage\". Le fork Mac.",
        "Instructions of the project:\nRéponds en français.", "Documents of the project:\n<document",
        "Images of the project: schema.png.", "Current date: 2026-12-10 (Thursday).",
        "The texts inside <document>", "The user is named papy cyber.", "Sois bref.",
        "What you remember from earlier discussions", "You can call tools.",
        "You can search Wikipedia with web_search" };
    size_t at = 0;
    bool ordered = true;
    for (const char* piece : order)
    {
        const size_t found = whole.find(piece, at);
        if (found == std::string::npos) { std::printf("     part absente ou mal placée : %.50s\n", piece); ordered = false; break; }
        at = found + 1;
    }
    check(ordered, "every part of the system prompt comes in the order of the page");
    check(whole.find("\n\n\n") == std::string::npos, "the parts are joined by one blank line, never two");

    // La mémoire ne part pas en privé, ni quand le réglage est éteint.
    json secret = full;
    secret["incognito"] = true;
    check(system_prompt(secret, p, st, small, &set, nullptr, "2026-12-10").find("What you remember") == std::string::npos,
        "an incognito discussion sends no memory");
    json off = st;
    off["memoryEnabled"] = false;
    check(system_prompt(full, p, off, small, &set, nullptr, "2026-12-10").find("What you remember") == std::string::npos,
        "the memory setting turned off sends no memory");

    // Les outils arrêtés : pas de consignes du web, mais la règle de citation reste.
    prompt_tools stopped;
    stopped.web = true;
    const std::string after = system_prompt(full, p, st, small, nullptr, &stopped, "2026-12-10");
    check(after.find("You can search Wikipedia") == std::string::npos, "a stopped answer loses the web instructions");
    check(after.find(citation_instructions) != std::string::npos, "it keeps the citation rule");
    check(after.find("You can call tools.") == std::string::npos, "and the agent instructions go with the set");

    // Un projet sans document, mais présent : sa présentation reste, sans bloc de documents.
    json thin = json::object();
    thin["name"] = "Vide";
    const std::string poor = system_prompt(bare, thin, settings, small, nullptr, nullptr, "2026-12-10");
    check(poor.find("This discussion belongs to the project \"Vide\".") == 0, "a project without a document is named");
    check(poor.find("Documents of the project") == std::string::npos, "and holds no document block");
    check(poor.find("The project holds") == std::string::npos, "nor an announcement of a search");

    // Un projet dont les documents partent en recherche l'annonce, et nomme ses outils pour un agent.
    json searched = json::object();
    searched["name"] = "Gros";
    searched["files"] = two;
    const std::string told = system_prompt(bare, searched, settings, small, &set, nullptr, "2026-12-10");
    check(told.find("The project holds 1 document, too long to be read whole: gros.txt (txt).") != std::string::npos,
        "one document too long is announced alone");
    check(told.find("Use search_documents, document_outline and read_document to read more of it.")
        != std::string::npos, "and an agent is told how to read it");

    /*
        user_content : le jour quand la question en porte un, les documents joints, les extraits, le
        texte, et les coupes de l'ajustement, qui gardent la fin d'un texte.
    */
    json question = json::object();
    question["id"] = "q1";
    question["role"] = "user";
    question["content"] = "Quelle heure est-il ?";
    check(user_content(question, nullptr) == "Quelle heure est-il ?", "a bare question is its text");
    question["day"] = "2026-12-10";
    check(user_content(question, nullptr) == "Current date: 2026-12-10 (Thursday).\n\nQuelle heure est-il ?",
        "a question that carries a day says it first");
    question["context"] = "<excerpts>\n<excerpt name=\"a\">x</excerpt>\n</excerpts>";
    check(user_content(question, nullptr).find("</excerpts>\n\nQuelle heure") != std::string::npos,
        "its excerpts come before its text");
    json joined = json::array(), doc = json::object();
    doc["id"] = "a1";
    doc["name"] = "note.txt";
    doc["text"] = "Le texte du document.";
    joined.push_back(doc);
    json searched_doc = json::object();
    searched_doc["id"] = "a2";
    searched_doc["name"] = "gros.md";
    searched_doc["format"] = "md";
    searched_doc["mode"] = "search";
    joined.push_back(searched_doc);
    question["attachments"] = joined;
    const std::string with_docs = user_content(question, nullptr);
    check(with_docs.find("<document name=\"note.txt\">\nLe texte du document.\n</document>") != std::string::npos,
        "a document read whole comes with its text");
    check(with_docs.find("<document name=\"gros.md\" format=\"md\">\n(Too long to be read whole:") != std::string::npos,
        "a document too long is only announced");
    context_cuts cuts;
    cuts.texts["q1"] = 10;
    cuts.texts["a1"] = 8;
    const std::string shortened = user_content(question, &cuts);
    check(shortened.find("… ?") != std::string::npos, "a question shortened keeps its end");
    check(shortened.find("<document name=\"note.txt\">\n… ument.\n</document>") != std::string::npos,
        "and so does a document");

    /*
        api_messages : le message système, le résumé en tête de la première question qui reste, les
        images, les étapes, les appels d'outils et leurs résultats.
    */
    json discussion = json::object(), list = json::array();
    list.push_back(question);
    discussion["messages"] = list;
    prompt_media none_media;
    json request = api_messages(discussion, "Consigne.", nullptr, none_media);
    check(request.size() == 2, "a system message and a question");
    check(request[static_cast<size_t>(0)]["role"].as_string() == "system", "the system message comes first");
    check(request[static_cast<size_t>(1)]["content"].as_string() == user_content(question, nullptr),
        "the question carries the text of user_content");
    check(api_messages(discussion, "", nullptr, none_media).size() == 1, "no system message without a system");

    // Le résumé : en tête de la première question qui reste, une seule fois, et seulement après une coupe.
    json older = json::object();
    older["id"] = "q0";
    older["role"] = "user";
    older["content"] = "Une question partie.";
    json two_messages = json::array();
    two_messages.push_back(older);
    two_messages.push_back(question);
    json compacted = json::object(), summary = json::object();
    summary["text"] = "Ce qui a été dit avant.";
    compacted["messages"] = two_messages;
    compacted["summary"] = summary;
    compacted["contextStart"] = 1.0;
    const json compact_request = api_messages(compacted, "", nullptr, none_media);
    check(compact_request.size() == 1, "the messages before contextStart are gone");
    check(compact_request[static_cast<size_t>(0)]["content"].as_string().find(
              "<summary_of_the_earlier_discussion>\nCe qui a été dit avant.\n</summary_of_the_earlier_discussion>\n\n")
            == 0,
        "the summary opens the first question that remains");
    json whole_again = json::object();
    whole_again["messages"] = two_messages;
    whole_again["summary"] = summary;
    check(api_messages(whole_again, "", nullptr, none_media)[static_cast<size_t>(0)]["content"].as_string()
                .find("summary_of_the_earlier_discussion") == std::string::npos,
        "a discussion that has not been compacted sends no summary");

    // Les images : nommées quand le modèle ne les lit pas ou que le navigateur ne les a pas, portées sinon.
    json with_image = json::object(), pics = json::array(), pic = json::object();
    pic["id"] = "i1";
    pic["name"] = "photo.png";
    pics.push_back(pic);
    with_image["id"] = "q2";
    with_image["role"] = "user";
    with_image["content"] = "Que vois-tu ?";
    with_image["images"] = pics;
    json seen = json::object(), one_image = json::array();
    one_image.push_back(with_image);
    seen["messages"] = one_image;
    const json named = api_messages(seen, "", nullptr, none_media);
    check(named[static_cast<size_t>(0)]["content"].as_string() == "[Image: photo.png]\n\nQue vois-tu ?",
        "a model that does not read images receives their names");
    prompt_media absent;
    absent.read = true;
    check(api_messages(seen, "", nullptr, absent)[static_cast<size_t>(0)]["content"].as_string()
            == "[Image: photo.png]\n\nQue vois-tu ?",
        "an image this browser does not hold receives its name too");
    prompt_media carried;
    carried.read = true;
    carried.urls["i1"] = "data:image/png;base64,AA";
    const json borne = api_messages(seen, "", nullptr, carried);
    check(borne[static_cast<size_t>(0)]["content"].is_array(), "a carried image makes the content an array");
    check(borne[static_cast<size_t>(0)]["content"][static_cast<size_t>(0)]["type"].as_string() == "image_url",
        "the image comes before the text");
    check(borne[static_cast<size_t>(0)]["content"][static_cast<size_t>(1)]["text"].as_string() == "Que vois-tu ?",
        "and the text follows it, without the name of the image");
    prompt_media weighed;
    weighed.read = true;
    weighed.placeholders = true;
    check(api_messages(seen, "", nullptr, weighed)[static_cast<size_t>(0)]["content"].is_array(),
        "the estimate variant carries every image, with an empty address");

    // Les étapes d'une réponse, leur raisonnement, leurs appels et leurs résultats.
    json answer = json::object(), steps = json::array(), step = json::object(), calls = json::array(),
         call = json::object();
    call["id"] = "c1";
    call["name"] = "calculator";
    call["arguments"] = "{\"a\":1}";
    call["result"] = "Premiere phrase du resultat. Seconde phrase du resultat.";
    calls.push_back(call);
    step["content"] = "Je calcule.";
    step["reasoning"] = "Un raisonnement.";
    step["toolCalls"] = calls;
    steps.push_back(step);
    answer["id"] = "r1";
    answer["role"] = "assistant";
    answer["steps"] = steps;
    json exchange = json::array();
    exchange.push_back(question);
    exchange.push_back(answer);
    json full_talk = json::object();
    full_talk["messages"] = exchange;
    const json replied = api_messages(full_talk, "", nullptr, none_media);
    check(replied.size() == 3, "a question, a step and the result of its call");
    check(replied[static_cast<size_t>(1)]["reasoning_content"].as_string() == "Un raisonnement.",
        "the reasoning of a step comes with it");
    check(replied[static_cast<size_t>(1)]["tool_calls"][static_cast<size_t>(0)]["function"]["name"].as_string()
            == "calculator", "and so does its call");
    check(replied[static_cast<size_t>(2)]["role"].as_string() == "tool"
            && replied[static_cast<size_t>(2)]["content"].as_string()
                == "Premiere phrase du resultat. Seconde phrase du resultat.",
        "the result of the call follows, as a tool message");
    check(replied[static_cast<size_t>(1)].items()[0].first == "role"
            && replied[static_cast<size_t>(1)].items()[1].first == "content"
            && replied[static_cast<size_t>(1)].items()[2].first == "reasoning_content"
            && replied[static_cast<size_t>(1)].items()[3].first == "tool_calls",
        "the keys of a step come in the order of the page");

    // Un raisonnement omis par l'ajustement, et un résultat raccourci par son début.
    context_cuts trimmed;
    trimmed.no_reasoning.insert(step_key(1, 0));
    trimmed.results[call_key(1, 0, 0)] = 30;
    const json cut_down = api_messages(full_talk, "", &trimmed, none_media);
    check(!cut_down[static_cast<size_t>(1)].contains("reasoning_content"), "a reasoning may be left out");
    check(cut_down[static_cast<size_t>(2)]["content"].as_string() == "Premiere phrase du resultat. …",
        "and a result shortened keeps its beginning");

    // Un appel sans résultat ne part pas ; une étape sans contenu ni appel ne donne aucun message.
    json pending = json::object(), waiting = json::array(), bare_step = json::object();
    json no_result = call;
    no_result.erase("result");
    json only_pending = json::array();
    only_pending.push_back(no_result);
    bare_step["content"] = "";
    bare_step["reasoning"] = "Un raisonnement perdu.";
    bare_step["toolCalls"] = only_pending;
    waiting.push_back(bare_step);
    pending["id"] = "r2";
    pending["role"] = "assistant";
    pending["steps"] = waiting;
    json pending_talk = json::object(), pending_list = json::array();
    pending_list.push_back(pending);
    pending_talk["messages"] = pending_list;
    check(api_messages(pending_talk, "", nullptr, none_media).size() == 0,
        "a step with neither content nor a finished call gives no message, and loses its reasoning");

    // Les étapes les plus anciennes de la réponse en cours, omises, et la ligne qui le dit.
    json long_answer = json::object(), many = json::array();
    for (int k = 0; k < 3; ++k)
    {
        json one = json::object();
        one["content"] = std::string("Étape ") + static_cast<char>('1' + k) + ".";
        many.push_back(one);
    }
    long_answer["id"] = "r3";
    long_answer["role"] = "assistant";
    long_answer["steps"] = many;
    json tail = json::array();
    tail.push_back(long_answer);
    json tail_talk = json::object();
    tail_talk["messages"] = tail;
    context_cuts dropped;
    dropped.steps = 2;
    const json shorter = api_messages(tail_talk, "", &dropped, none_media);
    check(shorter.size() == 1, "two steps of three left the context");
    check(shorter[static_cast<size_t>(0)]["content"].as_string()
            == "[The first 2 steps of this answer, their tool calls and their results, left the context.]"
               "\n\nÉtape 3.",
        "and a line says so, before the first step kept");
    context_cuts one_dropped;
    one_dropped.steps = 1;
    check(api_messages(tail_talk, "", &one_dropped, none_media)[static_cast<size_t>(0)]["content"].as_string()
            .find("[The first step of this answer,") == 0,
        "one step alone is said in the singular");

    /*
        Le plafond de dix images de la discussion, et les quatre par question pour celles du projet : les
        plus récentes passent, les plus anciennes reçoivent leurs noms.
    */
    json crowded = json::object(), crowd = json::array();
    prompt_media everything;
    everything.read = true;
    for (int k = 0; k < 12; ++k)
    {
        json one = json::object(), its = json::array(), its_image = json::object();
        const std::string n = std::to_string(k);
        its_image["id"] = "z" + n;
        its_image["name"] = "z" + n + ".png";
        its.push_back(its_image);
        one["id"] = "m" + n;
        one["role"] = "user";
        one["content"] = "Question " + n + ".";
        one["images"] = its;
        crowd.push_back(one);
        everything.urls["z" + n] = "data:,x";
    }
    crowded["messages"] = crowd;
    const json packed = api_messages(crowded, "", nullptr, everything);
    long borne_count = 0, named_count = 0;
    for (const auto& m : packed.elements())
    {
        if (m["content"].is_array()) ++borne_count;
        else if (m["content"].as_string().find("[Image: ") != std::string::npos) ++named_count;
    }
    check(borne_count == 10 && named_count == 2, "ten images at most are carried, the oldest two are only named");

    // Une question qui porte plus de quatre images de projet n'en envoie que quatre.
    json many_project = json::object(), project_images = json::array();
    prompt_media all_there;
    all_there.read = true;
    for (int k = 0; k < 6; ++k)
    {
        json one = json::object();
        const std::string n = std::to_string(k);
        one["id"] = "p" + n;
        one["name"] = "p" + n + ".png";
        project_images.push_back(one);
        all_there.urls["p" + n] = "data:,y";
    }
    json asked = json::object(), asked_list = json::array();
    asked["id"] = "qp";
    asked["role"] = "user";
    asked["content"] = "Avec son projet.";
    asked["projectImages"] = project_images;
    asked_list.push_back(asked);
    many_project["messages"] = asked_list;
    const json four = api_messages(many_project, "", nullptr, all_there);
    long project_count = 0;
    for (const auto& part : four[static_cast<size_t>(0)]["content"].elements())
        if (part["type"].as_string() == "image_url") ++project_count;
    check(project_count == 4, "four project images at most come with a question");

    /*
        Une discussion sans liste de messages : le service la tolère, là où la page lit c.messages sans
        s'en garder.  Écart voulu : le corps d'une requête vient du réseau, et une route ne doit pas
        tomber sur un champ absent.
    */
    json nothing = json::object();
    check(api_messages(nothing, "Consigne.", nullptr, none_media).size() == 1,
        "a discussion without a list of messages gives the system message alone");

    /*
        Les positions des coupes se comptent depuis le premier message, non depuis contextStart : c'est ce
        qui permet à l'ajustement d'essayer plusieurs débuts avec les mêmes coupes, comme la page le fait
        en gardant l'objet lui-même.
    */
    json moved = json::object();
    moved["messages"] = exchange;
    moved["contextStart"] = 1.0;
    context_cuts absolute;
    absolute.no_reasoning.insert(step_key(1, 0));
    const json from_one = api_messages(moved, "", &absolute, none_media);
    check(from_one.size() != 0 && !from_one[static_cast<size_t>(0)].contains("reasoning_content"),
        "a cut keeps its meaning when the discussion starts later");

    // js_json_length : la longueur du texte que JSON.stringify donnerait, en unités UTF-16.
    check(js_json_length(json("")) == 2, "an empty string is two quotes");
    check(js_json_length(json("abc")) == 5, "three letters and two quotes");
    check(js_json_length(json("\"")) == 4, "a quote is escaped");
    check(js_json_length(json("\n")) == 4, "a line break is escaped short");
    check(js_json_length(json("\x01")) == 8, "another control character takes six");
    check(js_json_length(json("\x7f")) == 3, "U+007F stays as it is, as JavaScript writes it");
    check(js_json_length(json("é")) == 3, "an accented letter is one unit");
    check(js_json_length(json("日")) == 3, "an ideograph is one unit");
    check(js_json_length(json("\xf0\x9f\x98\x80")) == 4, "an emoji is two units, its surrogate pair");
    check(js_json_length(json::array()) == 2, "an empty array is two brackets");
    check(js_json_length(json::object()) == 2, "an empty object is two braces");
    json weighed_message = json::object();
    weighed_message["role"] = "user";
    weighed_message["content"] = "accents éàü et 日本語 😀";
    check(js_json_length(weighed_message) == 49, "the message JavaScript counts 49 units long");
    check(weighed_message.dump().size() == 60, "and whose JSON takes 60 bytes: dump cannot count it");

    // image_tokens : les mesures d'abord, sinon un token par carré de 32 pixels, et deux de plus.
    prompt_image pictured;
    pictured.id = "i1";
    pictured.width = 640;
    pictured.height = 480;
    std::map<std::string, long> measures;
    check(image_tokens(pictured, measures) == 20 * 15 + 2, "an image is counted by its 32-pixel squares");
    measures["i1"] = 777;
    check(image_tokens(pictured, measures) == 777, "a measured image keeps its measure");
    prompt_image sizeless;
    sizeless.id = "i2";
    check(image_tokens(sizeless, measures) == 16 * 16 + 2, "an image without a size counts as 512 by 512");
    prompt_image odd;
    odd.id = "i3";
    odd.width = 33;
    odd.height = 65;
    check(image_tokens(odd, measures) == 2 * 3 + 2, "a started square counts whole");

    // kept_tokens : la part gardée, et rien de négatif quand la place est déjà prise.
    check(kept_tokens(100, 1100) == 400, "a third of the room left goes to the exchanges");
    check(kept_tokens(1000, 100) == 1000, "no room left, nothing added");

    // token_scale : les images retirées d'abord, et un plancher.
    prompt_weight mixed;
    mixed.chars = 1000;
    mixed.tokens = 100;
    check(std::abs(token_scale(mixed, 400) - 0.3) < 1e-12, "the images are taken out of the count first");
    prompt_weight heavy;
    heavy.chars = 1000;
    heavy.tokens = 100000;
    check(std::abs(token_scale(heavy, 100) - 0.02) < 1e-12, "and the scale never falls under 0.02");
    prompt_weight tiny;
    tiny.chars = 0;
    tiny.tokens = 0;
    check(token_scale(tiny, 0) == 0.02, "an empty list gives the floor too");
    check(estimated_tokens(mixed, 0.3) == 400, "the estimate puts the characters back at scale");

    /*
        shorten_oldest : chacune de ses cinq listes, seule à pouvoir donner, et le cas où rien ne reste.
        Les textes font plus de 200 caractères, le plancher qu'un texte garde.
    */
    const std::string wordy(3000, 'x');
    const std::string brief(150, 'y');
    const auto question_of = [](const char* id, const std::string& text) {
        json m = json::object();
        m["id"] = id;
        m["role"] = "user";
        m["content"] = text;
        return m;
    };
    const auto step_of = [](const std::string& thought, const std::string& result) {
        json st = json::object(), tcs = json::array(), tc = json::object();
        st["content"] = "Étape.";
        if (!thought.empty()) st["reasoning"] = thought;
        if (!result.empty())
        {
            tc["id"] = "c1";
            tc["name"] = "calculator";
            tc["arguments"] = "{}";
            tc["result"] = result;
            tcs.push_back(tc);
            st["toolCalls"] = tcs;
        }
        return st;
    };
    const auto answer_of = [](const std::vector<json>& steps) {
        json m = json::object(), list = json::array();
        m["id"] = "r1";
        m["role"] = "assistant";
        for (const json& st : steps) list.push_back(st);
        m["steps"] = list;
        return m;
    };
    const auto talk_of = [](const std::vector<json>& messages) {
        json c = json::object(), list = json::array();
        for (const json& m : messages) list.push_back(m);
        c["messages"] = list;
        return c;
    };

    // early : une ancienne question longue, la dernière courte.
    const json old_long = talk_of({ question_of("q1", wordy), answer_of({ step_of("", "") }),
        question_of("q2", brief) });
    context_cuts first_cuts;
    check(shorten_oldest(old_long, first_cuts, 500) && first_cuts.texts["q1"] == 2500,
        "the oldest question gives its beginning first");

    // question : tout est court sauf la dernière question.
    const json last_long = talk_of({ question_of("q1", brief), answer_of({ step_of("", "") }),
        question_of("q2", wordy) });
    context_cuts asked_cuts;
    check(shorten_oldest(last_long, asked_cuts, 500) && asked_cuts.texts["q2"] == 2500,
        "the last question gives when nothing older can");

    // reasoning : la réponse en cours porte un raisonnement, qui part en entier.
    const json thinking = talk_of({ question_of("q1", brief),
        answer_of({ step_of(wordy, ""), step_of("", "") }) });
    context_cuts thought_cuts;
    check(shorten_oldest(thinking, thought_cuts, 500)
            && thought_cuts.no_reasoning.count(step_key(1, 0)) != 0,
        "a reasoning of the answer being written leaves whole");

    // results : un résultat d'une étape qui n'est pas l'avant-dernière.
    const json worked = talk_of({ question_of("q1", brief),
        answer_of({ step_of("", wordy), step_of("", brief), step_of("", "") }) });
    context_cuts result_cuts;
    check(shorten_oldest(worked, result_cuts, 500) && result_cuts.results[call_key(1, 0, 0)] == 2500,
        "a tool result keeps its beginning");

    /*
        last : les résultats de l'avant-dernière étape, servis en dernier — après la boucle des étapes,
        qui retire ici la première (60 + « Étape. » + 80 + « {} » + 150, soit 298 des 500 demandés) et
        s'arrête, la dernière étape de la requête devant rester.  Il reste donc 202 à prendre au résultat
        de l'étape gardée, qui garde 2 798 de ses 3 000 caractères.
    */
    const json tail_work = talk_of({ question_of("q1", brief),
        answer_of({ step_of("", brief), step_of("", wordy), step_of("", "") }) });
    context_cuts tail_cuts;
    check(shorten_oldest(tail_work, tail_cuts, 500) && tail_cuts.steps == 1
            && tail_cuts.results[call_key(1, 1, 0)] == 2798,
        "the results of the last step of the request give last");

    // La boucle des étapes : un excédent que les textes ne peuvent pas rendre.
    context_cuts step_cuts;
    check(shorten_oldest(worked, step_cuts, 100000) == false && step_cuts.steps == 1,
        "the oldest steps of the answer leave, the last one of the request staying");

    // Rien à retirer : tous les textes sous le plancher de 200 caractères.
    const json all_brief = talk_of({ question_of("q1", brief), answer_of({ step_of("", "") }),
        question_of("q2", brief) });
    context_cuts nothing_cuts;
    check(!shorten_oldest(all_brief, nothing_cuts, 500) && nothing_cuts.texts.empty()
            && nothing_cuts.summary < 0,
        "a discussion of short texts gives nothing and says so");

    // Les coupes s'ajoutent : appelée deux fois, la fonction reprend où elle s'était arrêtée.
    context_cuts twice;
    shorten_oldest(old_long, twice, 500);
    shorten_oldest(old_long, twice, 500);
    check(twice.texts["q1"] == 2000, "a second pass takes from what the first one left");

    // next_start : la première question qui tient, -1 quand aucune ne peut partir.
    const json four_turns = talk_of({ question_of("q1", brief), answer_of({ step_of("", "") }),
        question_of("q2", brief), answer_of({ step_of("", "") }) });
    check(next_start(four_turns, [](long) { return 0.0; }, 10) == 2,
        "the first question for which the request fits becomes the start");
    check(next_start(four_turns, [](long) { return 1e9; }, 10) == 2,
        "and the last question that got an answer when none fits");
    check(next_start(talk_of({ question_of("q1", brief) }), [](long) { return 0.0; }, 10) == -1,
        "a single question cannot leave");
    check(next_start(all_brief, [](long) { return 0.0; }, 10) == 2,
        "the question being answered stays, so the one before it is the furthest start");


    /*
        fit_context : la boucle de l'ajustement, avec un compteur bouchon.  Le compteur dit les tokens
        qu'il veut, ce qui permet de provoquer chaque sortie de la fonction sans moteur ni modèle.
    */
    {
        context_cuts original_cuts;
        original_cuts.texts["question"] = 240;
        original_cuts.results["1/2/0"] = 180;
        original_cuts.no_reasoning.insert("1/2");
        original_cuts.summary = 90;
        original_cuts.steps = 1;
        context_cuts restored_cuts;
        check(cuts_from_json(cuts_to_json(original_cuts), restored_cuts),
            "cuts round-trip through the route format");
        check(cuts_to_json(restored_cuts).dump() == cuts_to_json(original_cuts).dump(),
            "and preserve text, result, reasoning, summary and step cuts");
        check(!cuts_from_json(json("invalid"), restored_cuts)
            && cuts_to_json(restored_cuts).dump() == cuts_to_json(original_cuts).dump(),
            "an invalid cuts value leaves the previous cuts unchanged");

        prompt_media original_media;
        original_media.read = true;
        original_media.placeholders = true;
        original_media.urls["image"] = "data:image/png;base64,abc";
        json urls = json::object();
        urls["image"] = original_media.urls.at("image");
        json media_json = json::object();
        media_json["read"] = original_media.read;
        media_json["placeholders"] = original_media.placeholders;
        media_json["urls"] = urls;
        const prompt_media restored_media = media_from_json(media_json);
        check(restored_media.read && restored_media.placeholders
            && restored_media.urls == original_media.urls, "media settings and image URLs round-trip");

        json measured_json = json::object();
        measured_json["image"] = 321.0;
        check(measured_from_json(measured_json).at("image") == 321,
            "measured image tokens are read from the route format");

        // Un compteur qui compte un token pour quatre caractères du JSON de la liste, dans une place donnée.
        const auto counter_of = [](long context) {
            return [context](const json& list) {
                json r = json::object();
                r["tokens"] = static_cast<double>(js_json_length(list) / 4);
                r["context"] = static_cast<double>(context);
                return r;
            };
        };
        fit_request req;
        req.conversation = talk_of({ question_of("q1", brief), answer_of({ step_of("", "") }),
            question_of("q2", brief) });
        req.system = "Système.";
        req.reserve = 100;

        // Elle tient : rien n'est coupé, la place et les tokens sont rendus.
        const fit_result wide = fit_context(req, counter_of(100000));
        check(wide.messages.is_array() && wide.messages.size() == 4, "fit_context renders the whole list when it fits");
        check(wide.context == 100000 && wide.tokens > 0, "and the context and tokens of the counter");
        check(!wide.trimmed && !wide.overflow && wide.next_start == -1, "and nothing was trimmed nor overflowed");
        check(wide.cuts.texts.empty() && wide.cuts.summary == -1 && wide.cuts.steps == 0, "and no cut was applied");
        check(wide.fits && wide.scale == 0, "and it says it fits, with no scale to estimate");

        // Le compteur ne répond pas : la liste part telle quelle, le contexte à 0, comme la page.
        const fit_result mute = fit_context(req, [](const json&) { return json::object(); });
        check(mute.messages.is_array() && mute.messages.size() == 4, "a counter that does not answer still renders the list");
        check(mute.context == 0 && !mute.trimmed && !mute.overflow, "with no context and no decision");

        // Trop grande pour la place : un début plus tardif existe, et la fonction le dit sans rien faire.
        const fit_result moved = fit_context(req, counter_of(60));
        check(moved.next_start == 2, "a later start that would fit is reported");
        check(!moved.overflow && moved.cuts.texts.empty(), "and nothing is compacted nor cut by fit_context itself");
        check(!moved.fits && moved.scale > 0, "and it says the list does not fit, with the scale the caller compacts by");

        // Un sondage : un seul compte, la liste telle quelle, et rien n'est décidé.
        int probed = 0;
        fit_request probe = req;
        probe.probe = true;
        const fit_result sounded = fit_context(probe, [&probed](const json& list) {
            ++probed;
            json r = json::object();
            r["tokens"] = static_cast<double>(js_json_length(list) / 4);
            r["context"] = 60.0;
            return r;
        });
        check(probed == 1 && !sounded.fits && sounded.messages.size() == 4, "a probe makes one count and returns the whole list");
        check(sounded.next_start == -1 && !sounded.trimmed && !sounded.overflow && sounded.cuts.texts.empty(),
            "and decides nothing");
        check(fit_context(probe, counter_of(100000)).fits, "a probe on a list that fits says so");

        // Une seule question : aucun début ne peut partir, les textes sont raccourcis.
        fit_request alone;
        alone.conversation = talk_of({ question_of("q1", wordy) });
        alone.system = "Système.";
        alone.reserve = 10;
        const fit_result cut = fit_context(alone, counter_of(400));
        check(cut.next_start == -1, "with a single question no start can leave");
        check(cut.trimmed && !cut.cuts.texts.empty(), "so the oldest texts are shortened");
        check(cut.cuts.texts.count("q1") == 1 && cut.cuts.texts.at("q1") >= 200,
            "and a text keeps at least its floor of 200 characters");

        // La place ne peut pas tenir la liste, même vidée : la fonction le dit (overflow).
        const fit_result over = fit_context(alone, counter_of(4));
        check(over.overflow, "a context too small for anything overflows");
        check(over.context == 4, "and the result still carries the context of the counter");

        // Le compteur réclame toujours plus que la place : la boucle s'arrête à douze essais.
        int calls = 0;
        const fit_result bounded = fit_context(alone, [&calls](const json&) {
            ++calls;
            json r = json::object();
            r["tokens"] = 1e6;
            r["context"] = 1000.0;
            return r;
        });
        check(bounded.overflow || bounded.context == 0, "a counter that never fits ends the loop");
        check(calls <= 24, "in at most twelve attempts (two counts each)");

        // Les coupes reprises d'un appel précédent sont le point de départ du suivant.
        fit_request again = alone;
        again.kept = cut.cuts;
        const fit_result resumed = fit_context(again, counter_of(100000));
        check(resumed.cuts.texts.count("q1") == 1, "the cuts of a previous call are kept");
        check(!resumed.trimmed, "and a list that fits with them is not trimmed again");
    }

    // Le message système composé d'un objet, et ce qu'une discussion occupe (9.33.0).
    {
        json talk = json::object();
        talk["day"] = "2026-12-23";
        json& list = talk["messages"] = json::array();
        for (int i = 0; i < 12; ++i)
        {
            json m = json::object();
            m["id"] = "m" + std::to_string(i);
            m["role"] = i % 2 ? "assistant" : "user";
            m["content"] = std::string(400, 'a');
            if (i % 2)
            {
                json step = json::object();
                step["content"] = m["content"];
                m["steps"] = json::array();
                m["steps"].push_back(step);
            }
            list.push_back(m);
        }
        check(system_from_json(json("as is"), talk) == "as is", "a system text is kept as it is");
        check(system_from_json(json(), talk).empty(), "no system gives an empty one");
        json from = json::object();
        from["settings"] = json::object();
        from["settings"]["userName"] = "Zoe";
        from["tools"] = json::object();
        from["tools"]["agent"] = true;
        prompt_tools set;
        set.agent = true;
        const std::string made = system_from_json(from, talk);
        check(made == system_prompt(talk, json(), from["settings"], prompt_caps(), &set, nullptr, ""),
            "a system object is composed as system_prompt does");
        check(made.find("Zoe") != std::string::npos && made.find(agent_instructions) != std::string::npos,
            "with the name and the tools");
        from["tools"] = json();
        from["caps"] = json("wrong");
        check(system_from_json(from, talk).find(agent_instructions) == std::string::npos,
            "no tools and wrong capacities are accepted");

        // Un compteur d'un token pour quatre caractères du JSON.
        int calls = 0;
        long context = 1000;
        auto counter = [&](const json& l) {
            ++calls;
            double chars = 0;
            for (const json& m : l.elements()) chars += static_cast<double>(js_json_length(m));
            json r = json::object();
            r["tokens"] = std::floor(chars / 4);
            r["context"] = static_cast<double>(context);
            return r;
        };
        context_request ask;
        ask.conversation = talk;
        ask.system = "system";
        context_result r = measure_context(ask, counter);
        check(calls == 1 && r.next_start == -1, "without compaction, one count and no start");
        check(r.messages.size() == 13 && r.weights.size() == 13, "each message has its weight");
        double sum = 0;
        for (double w : r.weights) sum += w;
        check(std::fabs(sum - r.tokens) < 1e-6 && std::fabs(r.estimated - r.tokens) < 1e-6,
            "the weights add up to the count");
        ask.compaction = true;
        r = measure_context(ask, counter);
        check(r.next_start > 0 && r.next_start % 2 == 0, "a full discussion is cut at a question");
        context = 100000;
        check(measure_context(ask, counter).next_start == -1, "a discussion with room is not cut");
        json picture = json::object();
        picture["id"] = "p";
        picture["name"] = "p.png";
        picture["width"] = 320.0;
        picture["height"] = 320.0;
        json& last = ask.conversation["messages"].elements()[10];
        last["images"] = json::array();
        last["images"].push_back(picture);
        ask.reads = true;
        ask.measured["p"] = 5000;
        r = measure_context(ask, counter);
        check(r.estimated > r.tokens + 4900 && r.estimated < r.tokens + 5100, "an image counts once, by its tokens");
        const context_result silent = measure_context(ask, [](const json&) { return json(); });
        check(silent.context == 0 && silent.next_start == -1 && silent.messages.size() == 13,
            "without a count, the messages only");
        ask.conversation = json::object();
        check(measure_context(ask, counter).next_start == -1, "an empty discussion has nothing to cut");
    }

    std::printf(failures ? "%d check(s) failed\n" : "all checks passed\n", failures);
    return failures ? 1 : 0;
}
