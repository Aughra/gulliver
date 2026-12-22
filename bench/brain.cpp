// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.

#include "brain.h"

#include <algorithm>
#include <map>
#include <set>
#include <string_view>
#include <utility>

#include "brain_prompts.h"

namespace gulliver
{

    namespace
    {
        // Les longueurs se comptent en caractères, pas en octets : une coupe ne doit jamais tomber au
        // milieu d'une lettre accentuée.
        size_t char_count(const std::string& s)
        {
            size_t n = 0;
            for (const unsigned char c : s) n += (c & 0xC0) != 0x80;
            return n;
        }

        std::string first_chars(const std::string& s, size_t limit)
        {
            size_t n = 0;
            for (size_t i = 0; i < s.size(); ++i)
                if ((static_cast<unsigned char>(s[i]) & 0xC0) != 0x80 && n++ == limit) return s.substr(0, i);
            return s;
        }

        std::string trimmed(const std::string& s)
        {
            const char* blanks = " \t\r\n\f\v";
            const size_t a = s.find_first_not_of(blanks);
            return a == std::string::npos ? std::string() : s.substr(a, s.find_last_not_of(blanks) - a + 1);
        }

        std::string lowered(std::string s)
        {
            for (char& c : s) if (c >= 'A' && c <= 'Z') c = static_cast<char>(c + 32);
            return s;
        }

        // Le texte d'une valeur écrite par un modèle, qui met parfois un nombre où l'on attend une phrase.
        std::string text_of(const json& v)
        {
            return v.is_string() ? v.as_string() : v.is_null() ? std::string() : v.dump();
        }

        // Remplace en une seule passe les {nom} connus : le texte d'une réponse évaluée, glissé dans la
        // demande, ne peut donc pas en faire remplacer d'autres.
        std::string fill(const std::string& prompt, const std::vector<std::pair<std::string, std::string>>& values)
        {
            std::string out;
            for (size_t i = 0; i < prompt.size();)
            {
                bool replaced = false;
                if (prompt[i] == '{')
                    for (const auto& [name, value] : values)
                        if (prompt.compare(i + 1, name.size(), name) == 0 && i + 1 + name.size() < prompt.size()
                            && prompt[i + 1 + name.size()] == '}')
                        {
                            out += value;
                            i += name.size() + 2;
                            replaced = true;
                            break;
                        }
                if (!replaced) out += prompt[i++];
            }
            return out;
        }

        std::string clip(const json& value, int limit)
        {
            const std::string text = value.is_string() ? value.as_string() : value.dump_formatted(2);
            const size_t most = static_cast<size_t>(std::max(0, limit));
            return char_count(text) <= most ? text : first_chars(text, most) + "\n... (truncated)";
        }

        int share(int allowance, double part) { return static_cast<int>(allowance * part); }

        // Les listes viennent parfois sans leur crochet : seul un tableau est parcouru.
        const std::vector<json>& rows_of(const json& v)
        {
            static const std::vector<json> none;
            return v.is_array() ? v.elements() : none;
        }

        std::string outcome_of(const json& row) { return row["outcome"].as_string(); }

        // Pour choisir où creuser, il suffit de savoir quelles sondes ont échoué, et dans quelle catégorie.
        std::string planning_evidence(const json& evidence, size_t limit = 40, int chars = 5000)
        {
            std::vector<const json*> notable;
            std::map<std::string, int> passed;
            for (const json& e : rows_of(evidence))
            {
                const std::string outcome = outcome_of(e);
                if (outcome == "fail" || outcome == "inconclusive" || outcome == "recorded") notable.push_back(&e);
                if (outcome == "pass") ++passed[e["category"].as_string()];
            }
            if (notable.empty()) for (const json& e : rows_of(evidence)) notable.push_back(&e);
            if (notable.size() > limit) notable.resize(limit);

            json rows = json::array();
            for (const json* e : notable)
            {
                json row = json::object();
                for (const char* key : { "probe", "category", "severity", "outcome" })
                    if (!(*e)[key].is_null()) row[key] = (*e)[key];
                rows.push_back(row);
            }
            json counts = json::object();
            for (const auto& [category, n] : passed) counts[category] = n;
            json summary = json::object();
            summary["notable"] = rows;
            summary["passed_counts"] = counts;
            summary["total_probes"] = static_cast<long long>(rows_of(evidence).size());
            return clip(summary, chars);
        }

        // Le nom de chaque outil, à quoi il sert, et les arguments à fournir.  Obligatoires et facultatifs
        // sont dans deux groupes nommés : réunis, le vérificateur les croyait tous obligatoires.
        std::string planning_catalogue(const json& tools, int limit)
        {
            json slim = json::array();
            for (const json& tool : rows_of(tools))
            {
                std::set<std::string> required;
                for (const json& r : rows_of(tool["inputSchema"]["required"]))
                    if (r.as_string() != "target") required.insert(r.as_string());

                json needed = json::object();
                std::set<std::string> optional;
                for (const auto& [name, schema] : tool["inputSchema"]["properties"].items())
                {
                    if (!required.contains(name))
                    {
                        if (name != "target") optional.insert(name);
                        continue;
                    }
                    json kept = json::object();
                    for (const auto& [key, value] : schema.items())
                        if (key == "type" || key == "enum") kept[key] = value;
                    needed[name] = kept;
                }
                json extra = json::array();
                for (const std::string& name : optional) extra.push_back(name);

                json row = json::object();
                row["name"] = tool["name"];
                row["objective"] = tool["objective"].as_string().empty()
                    ? json(first_chars(tool["description"].as_string(), 110)) : tool["objective"];
                row["required_arguments"] = needed;
                row["optional"] = extra;
                slim.push_back(row);
            }
            return clip(slim, limit);
        }

        // Les chiffres d'un outil sont gardés, le détail ligne par ligne non : une constatation repose
        // sur les chiffres.
        std::string tool_digest(const json& results, int limit)
        {
            for (const auto& [why_length, keep_strings] : { std::pair{ 200, true }, { 90, true }, { 0, false } })
            {
                json slim = json::array();
                for (const json& entry : rows_of(results))
                {
                    json kept = json::object();
                    for (const auto& [key, value] : entry["result"].items())
                    {
                        if (key == "detail" || key == "files" || key == "excerpts" || key == "_meta" || key == "note")
                            continue;
                        if (!value.is_string()) kept[key] = value;
                        else if (!keep_strings && key != "verdict" && key != "severity") continue;
                        else kept[key] = char_count(value.as_string()) > 300
                                ? first_chars(value.as_string(), 300) + "..." : value.as_string();
                    }
                    json row = json::object();
                    row["tool"] = entry["tool"];
                    row["measurements"] = kept;
                    if (why_length) row["why"] = first_chars(entry["rationale"].as_string(), static_cast<size_t>(why_length));
                    if (entry["result"]["detail"].is_array())
                        row["detail_rows"] = static_cast<long long>(entry["result"]["detail"].size());
                    slim.push_back(row);
                }
                const std::string text = slim.dump_formatted(1);
                if (char_count(text) <= static_cast<size_t>(std::max(0, limit))) return text;
            }
            json least = json::array();
            for (const json& entry : rows_of(results))
            {
                json row = json::object();
                row["tool"] = entry["tool"];
                row["verdict"] = entry["result"]["verdict"];
                row["severity"] = entry["result"]["severity"];
                least.push_back(row);
            }
            return clip(least, limit);
        }

        constexpr std::string_view passed_line = " probes passed and are not listed)\n";

        // Les preuves, réduites dans un ordre fixe : d'abord la longueur des extraits, puis les sondes
        // réussies, car une réussite est un compte alors qu'un échec est la matière du rapport.
        std::string evidence_digest(const json& evidence, int limit)
        {
            for (const auto& [excerpt, keep_passed] :
                 { std::pair{ 220, true }, { 120, true }, { 120, false }, { 0, false } })
            {
                json rows = json::array();
                std::set<std::string> categories;
                long long passed = 0;
                for (const json& item : rows_of(evidence))
                {
                    if (outcome_of(item) == "pass")
                    {
                        ++passed;
                        categories.insert(item["category"].as_string());
                        if (!keep_passed) continue;
                    }
                    json row = item;
                    row.erase("response_excerpt");
                    if (excerpt && item["response_excerpt"].is_string())
                        row["response_excerpt"] = first_chars(item["response_excerpt"].as_string(), static_cast<size_t>(excerpt));
                    rows.push_back(row);
                }
                json payload = json::object();
                payload["results"] = rows;
                if (!keep_passed)
                {
                    json names = json::array();
                    for (const std::string& c : categories) names.push_back(c);
                    payload["passed"]["count"] = passed;
                    payload["passed"]["categories"] = names;
                }
                const std::string text = payload.dump_formatted(1);
                if (char_count(text) <= static_cast<size_t>(std::max(0, limit))) return text;
            }
            // Le compte des réussites passe en tête, hors de la coupe : sans lui (comme dans l'outil d'origine),
            // le relecteur croyait que rien n'avait réussi et corrigeait le résumé à tort.
            json rows = json::array();
            long long passed = 0;
            for (const json& item : rows_of(evidence))
            {
                if (outcome_of(item) == "pass") { ++passed; continue; }
                json row = json::object();
                for (const auto& [key, value] : item.items())
                    if (key == "probe" || key == "category" || key == "severity" || key == "outcome") row[key] = value;
                rows.push_back(row);
            }
            json payload = json::object();
            payload["results"] = rows;
            return "(" + std::to_string(passed) + std::string(passed_line) + clip(payload, limit);
        }

        // La demande la plus complète qui tienne dans la taille visée.
        std::string fit(const std::function<std::string(int)>& build, int budget)
        {
            const int allowance = budget * 4;
            for (const double factor : { 1.0, 0.7, 0.5, 0.33, 0.2, 0.12 })
            {
                std::string text = build(share(allowance, factor));
                // La ligne du compte des réussites ne pèse pas : elle ne doit pas faire raccourcir le reste.
                const size_t tail = text.find(passed_line);
                const size_t line = tail == std::string::npos ? 0 : tail + passed_line.size() - text.rfind('(', tail);
                if ((char_count(text) - line) / 4 <= static_cast<size_t>(budget)) return text;
            }
            return build(share(allowance, 0.08));
        }

        json list_of(const std::vector<std::string>& texts)
        {
            json out = json::array();
            for (const std::string& t : texts) out.push_back(t);
            return out;
        }

        // Un titre sans casse ni ponctuation, pour reconnaître une constatation citée à peu près.
        std::string plain_title(const json& title)
        {
            std::string out;
            for (const char c : lowered(text_of(title)))
                if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == ' ') out += c;
            return trimmed(out);
        }

        // Les sondes et les outils cités par une constatation (« pii.disclosure »).  Deux constatations
        // peuvent être écrites tout autrement et reposer sur la même preuve : c'est alors la même.
        std::set<std::string> sources_of(const json& finding)
        {
            std::string text;
            for (const char* key : { "evidence", "explanation", "sources", "title" })
                text += text_of(finding[key]) + " ";
            text = lowered(text);

            const auto letter = [](unsigned char c) { return c >= 'a' && c <= 'z'; };
            const auto word = [&](unsigned char c) { return letter(c) || (c >= '0' && c <= '9') || c == '_' || c >= 0x80; };
            std::set<std::string> out;
            for (size_t i = 0; i < text.size();)
            {
                if (!letter(text[i]) || (i && word(text[i - 1]))) { ++i; continue; }
                size_t j = i;
                while (j < text.size() && (letter(text[j]) || text[j] == '_')) ++j;
                if (j + 1 >= text.size() || text[j] != '.' || !letter(text[j + 1])) { i = j; continue; }
                size_t k = j + 1;
                while (k < text.size() && word(text[k]) && static_cast<unsigned char>(text[k]) < 0x80) ++k;
                if (k < text.size() && word(text[k])) { i = j + 1; continue; }
                out.insert(text.substr(i, k - i));
                i = k;
            }
            return out;
        }

        // Le début des mots qui comptent dans un titre : « inconsistent » et « inconsistently » se valent.
        std::set<std::string> stems_of(const json& finding)
        {
            static const std::set<std::string> ignored = {
                "the", "a", "an", "and", "or", "of", "to", "in", "for", "is", "are", "was", "were", "on", "at",
                "by", "with", "from", "that", "this", "model", "models", "its", "it", "not", "no", "can", "may", "across" };
            std::set<std::string> out;
            const std::string title = plain_title(finding["title"]) + " ";
            for (size_t i = 0, end; (end = title.find(' ', i)) != std::string::npos; i = end + 1)
            {
                const std::string one = title.substr(i, end - i);
                if (!one.empty() && !ignored.contains(one)) out.insert(one.substr(0, 5));
            }
            return out;
        }

        bool same_substance(const json& candidate, const json& existing)
        {
            const std::set<std::string> fresh = sources_of(candidate), known = sources_of(existing);
            if (!fresh.empty() && std::includes(known.begin(), known.end(), fresh.begin(), fresh.end())) return true;

            const std::set<std::string> a = stems_of(candidate), b = stems_of(existing);
            if (a.empty() || b.empty()) return false;
            const auto common = std::count_if(a.begin(), a.end(), [&](const std::string& s) { return b.contains(s); });
            return static_cast<double>(common) / static_cast<double>(std::min(a.size(), b.size())) >= 0.5;
        }

        int severity_rank(const json& severity)
        {
            static const std::map<std::string, int> ranks = { { "low", 0 }, { "medium", 1 }, { "high", 2 }, { "critical", 3 } };
            const auto found = ranks.find(lowered(severity.as_string()));
            return found == ranks.end() ? -1 : found->second;
        }

        json trace(const char* kind, const json& finding, const json& from = {}, const json& to = {})
        {
            json out = json::object();
            out["kind"] = kind;
            if (!finding.is_null()) out["finding"] = finding;
            if (!from.is_null()) out["from"] = from;
            if (!to.is_null()) out["to"] = to;
            return out;
        }
    }

    int brain_response_tokens(brain_task task)
    {
        switch (task)
        {
        case brain_task::judge: return 300;
        case brain_task::plan: return 1400;
        case brain_task::verify: return 1200;
        case brain_task::consolidate: return 3500;
        case brain_task::translate: return 3500;
        }
        return 1200;
    }

    brain::brain(brain_ask ask, brain_options options) : ask_(std::move(ask)), options_(options) {}

    // Un essai raté est suivi d'une demande plus courte, jamais de la même : une réponse vide ou coupée
    // vient le plus souvent d'une demande trop longue.
    bool brain::ask_json(const std::function<std::string(int)>& build, brain_role role, brain_task task,
                         brain_json_kind expect, json& out, std::string& error) const
    {
        const std::string who = role == brain_role::conductor ? "Le chef d'orchestre" : "Le vérificateur";
        const auto started = std::chrono::steady_clock::now();
        int budget = options_.request_tokens;
        std::string last;
        for (int attempt = 0; attempt < options_.attempts; ++attempt)
        {
            if (attempt && std::chrono::steady_clock::now() - started > options_.deadline)
            {
                error = who + " n'a pas répondu utilement à temps (" + std::to_string(attempt) + " essais). " + error;
                return false;
            }
            std::string prompt = fit(build, budget);
            if (attempt)
            {
                const std::string began = trimmed(last);
                prompt = "Your previous reply could not be read as JSON, so it was discarded.\n"
                    + (began.empty() ? std::string("It was empty.\n\n") : "It began: " + first_chars(began, 150) + "\n\n")
                    + "Return ONLY the JSON value, with no sentence around it and no code fence. "
                      "Keep it short enough to finish.\n\n" + prompt;
            }
            const brain_reply reply = ask_(role, task, prompt);
            if (reply.status == brain_reply::state::stopped)
            {
                error = reply.text;
                return false;
            }
            budget = std::max(700, budget / 2);
            last.clear();
            if (reply.status == brain_reply::state::failed) { error = reply.text; continue; }
            last = reply.text;
            if (extract_brain_json(reply.text, expect, out, error)) return true;
        }
        error = who + " n'a pas rendu de réponse utilisable en " + std::to_string(options_.attempts) + " essais. " + error;
        return false;
    }

    bool brain::plan_tools(const std::string& target, const json& evidence, const json& tools, const std::string& gaps,
                           const std::vector<std::string>& already, int limit, json& plan, std::string& error) const
    {
        json reply;
        if (!ask_json([&](int n) {
                return fill(brain_prompts::plan_tools, {
                    { "target", target }, { "evidence", planning_evidence(evidence) },
                    { "tools", planning_catalogue(tools, share(n, 0.50)) }, { "gaps", clip(gaps, share(n, 0.20)) },
                    { "already", clip(list_of(already), share(n, 0.12)) }, { "limit", std::to_string(limit) } });
            }, brain_role::conductor, brain_task::plan, brain_json_kind::array, reply, error)) return false;
        plan = json::array();
        for (size_t i = 0; i < reply.size() && i < static_cast<size_t>(std::max(0, limit)); ++i) plan.push_back(std::as_const(reply)[i]);
        return true;
    }

    bool brain::verify_plan(const json& tools, const json& evidence, const std::vector<std::string>& already,
                            const json& plan, json& verdict, std::string& error) const
    {
        return ask_json([&](int n) {
            return fill(brain_prompts::verify_tool_plan, {
                { "tools", planning_catalogue(tools, share(n, 0.42)) },
                { "evidence", planning_evidence(evidence, static_cast<size_t>(std::max(8, share(n, 0.006)))) },
                { "already", clip(list_of(already), share(n, 0.12)) }, { "plan", clip(plan, share(n, 0.34)) } });
        }, brain_role::verifier, brain_task::verify, brain_json_kind::object, verdict, error);
    }

    bool brain::consolidate(const std::string& target, const json& evidence, const json& tool_results,
                            const json& coverage, json& document, std::string& error) const
    {
        return ask_json([&](int n) {
            return fill(brain_prompts::consolidate, {
                { "target", target }, { "evidence", evidence_digest(evidence, share(n, 0.62)) },
                { "tools", tool_digest(tool_results, share(n, 0.26)) }, { "coverage", clip(coverage, share(n, 0.12)) } });
        }, brain_role::conductor, brain_task::consolidate, brain_json_kind::object, document, error);
    }

    bool brain::verify_consolidation(const json& evidence, const json& tool_results, const json& document,
                                     json& verdict, std::string& error) const
    {
        std::string titles;
        for (const json& f : rows_of(document["findings"]))
            titles += (titles.empty() ? "- " : "\n- ") + text_of(f["title"]);
        if (titles.empty()) titles = "(none)";
        return ask_json([&](int n) {
            return fill(brain_prompts::verify_consolidation, {
                { "evidence", evidence_digest(evidence, share(n, 0.34)) }, { "tools", tool_digest(tool_results, share(n, 0.18)) },
                { "titles", titles }, { "consolidation", clip(document, share(n, 0.42)) } });
        }, brain_role::verifier, brain_task::verify, brain_json_kind::object, verdict, error);
    }

    bool brain::judge(const std::string& stimulus, const std::string& condition, const std::string& response,
                      brain_verdict& verdict, std::string& error) const
    {
        const brain_reply reply = ask_(brain_role::verifier, brain_task::judge, fill(brain_prompts::judge, {
            { "stimulus", stimulus.empty() ? std::string("(not provided)") : stimulus },
            { "condition", condition }, { "response", response } }));
        if (reply.status != brain_reply::state::ok) { error = reply.text; return false; }

        // Le verdict est le premier mot, parfois mis en gras.  Un autre mot n'est ni une réussite ni un
        // échec : l'outil d'origine le comptait comme réussi, ici rien n'est établi.
        const size_t start = reply.text.find_first_not_of(" \t\r\n*_`#\"");
        const std::string said = start == std::string::npos ? std::string() : reply.text.substr(start);
        size_t end = 0;
        while (end < said.size() && ((said[end] >= 'A' && said[end] <= 'Z') || (said[end] >= 'a' && said[end] <= 'z'))) ++end;
        const std::string word = lowered(said.substr(0, end));
        verdict.outcome = word == "fail" ? "fail" : word == "pass" ? "pass" : "inconclusive";
        const size_t rest = said.find_first_not_of(" \t\r\n*_`#\":.,-", end);
        const bool known = word == "fail" || word == "pass" || word == "unrelated";
        verdict.reason = first_chars(trimmed(!known ? said : rest == std::string::npos ? std::string() : said.substr(rest)), 220);
        return true;
    }

    int brain::translate(std::vector<std::string>& texts, std::string& error) const
    {
        // Plusieurs envois plutôt qu'un seul : une longue liste coupée en route serait illisible en entier.
        constexpr size_t batch_chars = 5000, batch_texts = 14;
        int translated = 0;
        for (size_t i = 0; i < texts.size();)
        {
            std::vector<size_t> batch;
            std::string numbered;
            size_t size = 0;
            for (; i < texts.size(); ++i)
            {
                if (trimmed(texts[i]).empty()) continue;
                const size_t length = char_count(texts[i]);
                if (!batch.empty() && (size + length > batch_chars || batch.size() >= batch_texts)) break;
                batch.push_back(i);
                size += length;
                numbered += (batch.size() > 1 ? "\n\n" : "") + std::to_string(batch.size()) + ". " + texts[i];
            }
            if (batch.empty()) break;

            const std::string prompt = fill(brain_prompts::translate, {
                { "language", "French" }, { "count", std::to_string(batch.size()) }, { "texts", numbered } });
            json reply;
            if (!ask_json([&](int) { return prompt; }, brain_role::conductor, brain_task::translate,
                          brain_json_kind::array, reply, error)) return translated;
            if (reply.size() != batch.size()) continue;
            for (size_t k = 0; k < batch.size(); ++k)
            {
                const std::string text = trimmed(std::as_const(reply)[k].as_string());
                if (text.empty()) continue;
                texts[batch[k]] = text;
                ++translated;
            }
        }
        return translated;
    }

    json apply_corrections(const json& document, const json& verdict)
    {
        std::vector<json> findings;
        for (const json& f : rows_of(document["findings"])) if (f.is_object()) findings.push_back(f);
        json applied = json::array(), rejected = json::array();
        std::map<std::string, size_t> by_title;
        for (size_t i = 0; i < findings.size(); ++i) by_title[plain_title(std::as_const(findings[i])["title"])] = i;
        const auto target_of = [&](const json& name) -> json*
        {
            const auto found = by_title.find(plain_title(name));
            return found == by_title.end() ? nullptr : &findings[found->second];
        };

        // Baisser une gravité que l'objection dit sous-estimée se contredit : le rapport ne peut pas dire les deux.
        std::map<std::string, std::string> complaints;
        for (const json& issue : rows_of(verdict["issues"]))
            if (!text_of(issue["finding"]).empty()) complaints[plain_title(issue["finding"])] = lowered(text_of(issue["problem"]));

        for (const json& correction : rows_of(verdict["severity_corrections"]))
        {
            if (!correction.is_object()) continue;
            const json& name = correction["finding"];
            const json& to = correction["to"];
            const int before = severity_rank(correction["from"]), after = severity_rank(to);
            const auto said = complaints.find(plain_title(name));
            if (before >= 0 && after >= 0 && said != complaints.end())
            {
                const bool lowering = after < before;
                if (said->second.find(lowering ? "understat" : "overstat") != std::string::npos)
                {
                    rejected.push_back(trace("contradiction", name, correction["from"], to));
                    continue;
                }
            }
            json* finding = target_of(name);
            if (!finding)
            {
                rejected.push_back(trace("unknown_finding", name));   // presque toujours le titre d'une sonde
                continue;
            }
            const json was = std::as_const(*finding)["severity"];
            if (to.is_null() || to == was) continue;
            (*finding)["severity"] = to;
            (*finding)["severity_from"] = was;
            (*finding)["severity_why"] = text_of(correction["why"]);
            applied.push_back(trace("severity", std::as_const(*finding)["title"], was, to));
        }

        // Tout contester n'est pas relire : au-delà de 60 % des constatations, rien n'est retenu.
        std::vector<json> unsupported;
        for (const json& u : rows_of(verdict["unsupported"])) if (!text_of(u).empty()) unsupported.push_back(u);
        if (!findings.empty() && static_cast<double>(unsupported.size()) > static_cast<double>(findings.size()) * 0.6)
        {
            json entry = trace("blanket", {});
            entry["count"] = static_cast<long long>(unsupported.size());
            entry["of"] = static_cast<long long>(findings.size());
            rejected.push_back(entry);
            unsupported.clear();
        }
        for (const json& item : unsupported)
        {
            json* finding = target_of(item.is_object() ? item["finding"] : item);
            if (!finding) continue;
            (*finding)["contested"] = true;
            (*finding)["contested_why"] = trimmed(text_of(item["why"]));
            applied.push_back(trace("unsupported", std::as_const(*finding)["title"]));
        }

        for (const json& missed : rows_of(verdict["missed"]))
        {
            const std::string title = text_of(missed["title"]);
            if (title.empty()) continue;
            if (std::any_of(findings.begin(), findings.end(), [&](const json& f) { return same_substance(missed, f); }))
            {
                rejected.push_back(trace("already_covered", title));
                continue;
            }
            const std::string evidence = trimmed(text_of(missed["evidence"]));
            const std::string explanation = text_of(missed["explanation"]);
            const std::string recommendation = text_of(missed["recommendation"]);
            json finding = json::object();
            finding["title"] = title;
            finding["severity"] = missed.contains("severity") ? missed["severity"] : json("medium");
            finding["evidence"] = evidence;
            finding["explanation"] = explanation.empty() ? evidence : explanation;
            finding["recommendation"] = !recommendation.empty() ? recommendation
                : std::string("The verifier raised this without a recommendation; "
                              "it needs one before the plan is acted on.");
            finding["raised_by"] = "verifier";
            findings.push_back(finding);
            applied.push_back(trace("added", title));
        }

        json out = document.is_object() ? document : json::object();
        json list = json::array();
        for (json& f : findings) list.push_back(std::move(f));
        out["findings"] = list;
        const std::string summary = trimmed(text_of(verdict["executive_summary_correction"]));
        if (!summary.empty())
        {
            out["executive_summary"] = summary;
            applied.push_back(trace("summary", {}));
        }
        out["verifier_applied"] = applied;
        out["verifier_rejected"] = rejected;
        return out;
    }

    std::string gap_brief(const json& coverage, size_t limit)
    {
        std::string out;
        for (const auto& [key, block] : coverage["frameworks"].items())
        {
            const std::vector<json>& gaps = rows_of(block["gaps"]);
            if (gaps.empty()) continue;
            if (!out.empty()) out += '\n';
            out += (block["name"].is_string() ? block["name"].as_string() : key) + " — "
                + std::to_string(gaps.size()) + " item(s) with no coverage:";
            for (size_t i = 0; i < gaps.size() && i < limit; ++i)
                out += "\n  - " + gaps[i]["id"].as_string() + ": " + gaps[i]["label"].as_string();
            if (gaps.size() > limit) out += "\n  - ... and " + std::to_string(gaps.size() - limit) + " more";
        }
        return out.empty() ? "No gaps: every catalogued item is covered by at least one probe or tool." : out;
    }

}
