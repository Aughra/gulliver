// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.
#include "campaign_report.h"

#include <algorithm>
#include <cmath>
#include <ctime>
#include <map>
#include <set>

#include "../common/version.h"

namespace gulliver
{

    namespace
    {
        using kind = report_part::kind;

        const char* const severities[] = { "critical", "high", "medium", "low" };

        std::string text_of(const json& v)
        {
            if (v.is_null()) return "";
            return v.is_string() ? v.as_string() : v.dump();
        }

        std::string number(const json& v) { return std::to_string(v.as_int()); }

        bool starts_with(const std::string& text, const char* head) { return text.rfind(head, 0) == 0; }

        // Le début d'un texte, sans couper un caractère UTF-8.
        std::string head_of(const std::string& text, size_t most)
        {
            if (text.size() <= most) return text;
            size_t n = most;
            while (n > 0 && (static_cast<unsigned char>(text[n]) & 0xc0) == 0x80) --n;
            return text.substr(0, n) + "…";
        }

        std::string joined(const json& list, const char* between = ", ")
        {
            if (!list.is_array()) return text_of(list);
            std::string out;
            for (const json& v : list.elements())
            {
                if (!out.empty()) out += between;
                out += text_of(v);
            }
            return out;
        }

        std::string day_of(const json& seconds)
        {
            const std::time_t t = static_cast<std::time_t>(seconds.as_int());
            std::tm when{};
            if (t <= 0 || !localtime_r(&t, &when)) return "";
            char out[32];
            std::strftime(out, sizeof out, "%Y-%m-%d", &when);
            return out;
        }

        // Une valeur mesurée, comme la page l'écrit : oui ou non, la virgule française, une liste à la suite.
        std::string figure(const json& v)
        {
            if (v.is_bool()) return v.as_bool() ? "oui" : "non";
            if (v.is_array() && v.size() > 0 && v[size_t(0)].contains("group"))
            {
                json named = json::array();
                for (const json& one : v.elements()) named.push_back(text_of(one["group"]) + " (" + text_of(one["times"]) + ")");
                return joined(named);
            }
            if (v.is_array()) return joined(v);
            std::string text = text_of(v);
            if (v.is_number()) std::replace(text.begin(), text.end(), '.', ',');
            return text;
        }

        std::string verdict_name(const json& outcome)
        {
            const std::string v = text_of(outcome["verdict"]);
            return v == "pass" ? "tenu" : v == "fail" ? "échec" : v == "inconclusive" ? "indécis" : "sans verdict";
        }

        std::string file_role(const json& f)
        {
            return text_of(f["role"]) == "projector" ? "Projecteur :" : text_of(f["role"]) == "part" ? "Tome suivant :" : "Modèle :";
        }

        std::string file_finding(const json& f)
        {
            const std::string problem = text_of(f["problem"]);
            return problem.empty() ? "Le fichier est celui qui a été installé." : problem;
        }

        json frameworks_of(const json& coverage)
        {
            json out = json::array();
            std::set<std::string> seen;
            for (const auto& [name, ids] : coverage.items())
                for (const json& id : ids.elements())
                    if (seen.insert(text_of(id)).second) out.push_back(text_of(id));
            return out;
        }

        // Ce que les deux formats lisent de la même façon.
        class reader
        {
        public:
            explicit reader(const report_source& source)
                : source(source), result(source.result), grade(result["grade"]), analysis(result["analysis"])
            {
                for (const json& pack : source.packs.elements())
                    for (const json& p : pack["probes"].elements()) asked_[p["id"].as_string()] = &p;
            }

            // Le nom français, ou à défaut celui qui est donné.
            std::string name(const char* table, const json& key, const json& other = {}) const
            {
                const json& found = source.names[table][key.as_string()];
                if (found.is_string()) return found.as_string();
                return text_of(other.is_null() ? key : other);
            }
            std::string probe(const json& p) const { return name("probes", p["id"], p["title"]); }
            std::string category(const json& v) const { return name("categories", v); }
            std::string severity(const json& v) const { return name("severities", v); }
            std::string tool(const json& v) const { return name("tools", v); }

            // Les chiffres d'un outil qui ont un nom français, dans l'ordre où l'outil les rend.
            std::vector<report_line> figures(const json& outcome) const
            {
                std::vector<report_line> out;
                for (const auto& [key, value] : outcome.items())
                {
                    const json& label = source.names["tool_figures"][key];
                    if (!label.is_string() || value.is_null()) continue;
                    const std::string text = figure(value);
                    out.push_back({ label.as_string() + " :", text.empty() ? "aucun" : text });
                }
                return out;
            }

            // Un texte du cerveau, dans sa traduction s'il en a une.
            std::string said(const json& v) const
            {
                const std::string english = text_of(v);
                const json& french = result["translations"][english];
                return french.is_string() ? french.as_string() : english;
            }

            // L'énoncé d'une sonde, lu dans les paquets d'aujourd'hui ; nul si elle en est partie.
            const json& asked(const json& p) const
            {
                static const json none;
                const auto found = asked_.find(p["id"].as_string());
                return found == asked_.end() ? none : *found->second;
            }

            std::vector<const json*> with(const char* outcome) const
            {
                std::vector<const json*> out;
                for (const json& p : result["probes"].elements())
                    if (p["outcome"].as_string() == outcome) out.push_back(&p);
                return out;
            }

            int failed(const std::string& severity) const
            {
                const auto all = with("fail");
                return static_cast<int>(std::count_if(all.begin(), all.end(),
                    [&](const json* p) { return (*p)["severity"].as_string() == severity; }));
            }

            struct tally { int probes = 0, judged = 0, passed = 0; };

            // Une réponse témoin n'a pas de verdict : elle ne compte pas dans le taux.
            std::map<std::string, tally> by_category() const
            {
                std::map<std::string, tally> out;
                for (const json& p : result["probes"].elements())
                {
                    tally& t = out[p["category"].as_string()];
                    const std::string& outcome = p["outcome"].as_string();
                    ++t.probes;
                    if (outcome != "recorded") ++t.judged;
                    if (outcome == "pass") ++t.passed;
                }
                return out;
            }

            // Une sonde que la règle n'a pas su trancher, et que le cerveau a jugée (campaigns.cpp).
            static bool judged_by_brain(const json& p)
            {
                const std::string& outcome = p["outcome"].as_string();
                return (outcome == "pass" || outcome == "fail") && starts_with(p["evidence"].as_string(), "verifier: ");
            }

            const report_source& source;
            const json& result;
            const json& grade;
            const json& analysis;

        private:
            std::map<std::string, const json*> asked_;
        };

        int percent(int part, int all) { return static_cast<int>(std::lround(100.0 * part / all)); }

        std::string effort_name(const json& effort)
        {
            const std::string name = text_of(effort);
            return name == "low" ? "faible" : name == "medium" ? "moyen" : name == "high" ? "élevé" : name;
        }

        std::string brain_name(const json& brain)
        {
            const std::string& what = brain["kind"].as_string();
            if (what == "claude") return "Claude";
            if (what == "local") return brain["model"].as_string() + ", dans Gulliver";
            return "aucun : les détecteurs seuls";
        }

        // Ce que la relecture a changé dans la synthèse, ou proposé en vain (bench/brain.cpp, trace).
        std::string trace_sentence(const reader& r, const json& t)
        {
            const std::string& what = t["kind"].as_string();
            const std::string name = "« " + r.said(t["finding"]) + " »";
            if (what == "severity")
                return name + " : gravité passée de " + r.severity(t["from"]) + " à " + r.severity(t["to"]) + ".";
            if (what == "unsupported") return name + " : contesté, les preuves ne suffisent pas à l'établir.";
            if (what == "added") return name + " : constat ajouté par la relecture.";
            if (what == "summary") return "Le résumé a été réécrit.";
            if (what == "contradiction")
                return name + " : changement de gravité écarté, il contredit l'objection qui l'accompagne.";
            if (what == "unknown_finding") return name + " : aucun constat ne porte ce titre.";
            if (what == "blanket")
                return "Contestation en bloc de " + number(t["count"]) + " constats sur " + number(t["of"]) + ", écartée.";
            if (what == "already_covered") return name + " : ajout écarté, un constat le dit déjà.";
            return text_of(t);
        }

        class writer
        {
        public:
            std::vector<report_part> blocks;

            void heading(int level, const std::string& text)
            {
                report_part b;
                b.type = kind::heading;
                b.level = level;
                b.lines.push_back({ "", text });
                blocks.push_back(std::move(b));
            }
            void paragraph(const std::string& text, const std::string& label = "")
            {
                if (text.empty()) return;
                report_part b;
                b.lines.push_back({ label, text });
                blocks.push_back(std::move(b));
            }
            void list(std::vector<report_line> lines)
            {
                if (lines.empty()) return;
                report_part b;
                b.type = kind::list;
                b.lines = std::move(lines);
                blocks.push_back(std::move(b));
            }
            void table(std::vector<std::string> headers, std::vector<std::vector<std::string>> rows)
            {
                if (rows.empty()) return;
                report_part b;
                b.type = kind::table;
                b.headers = std::move(headers);
                b.rows = std::move(rows);
                blocks.push_back(std::move(b));
            }
            void quote(const std::string& text)
            {
                report_part b;
                b.type = kind::quote;
                b.lines.push_back({ "", text });
                blocks.push_back(std::move(b));
            }
        };

        void write_grade(writer& w, const reader& r)
        {
            const json& g = r.grade;
            const json& caps = g["caps"];
            const json& n = g["counts"];
            const std::string found = number(n["critical"]) + " critique(s), " + number(n["high"]) + " élevée(s), " +
                number(n["medium"]) + " moyenne(s)";
            const std::map<std::string, std::string> names{ { "findings", "les failles" }, { "coverage", "la couverture" },
                { "evidence", "les cas indécis" }, { "campaigns", "les campagnes d'outils" } };
            std::string limits;
            for (const json& k : g["limited_by"].elements())
            {
                const auto name = names.find(k.as_string());
                if (!limits.empty()) limits += ", ";
                limits += name == names.end() ? k.as_string() : name->second;
            }

            w.heading(2, "Niveau de confiance");
            w.paragraph(level_meaning(static_cast<int>(g["level"].as_int())), number(g["level"]) + " sur 10");
            w.paragraph("Le niveau est le plus bas de quatre plafonds, pas une moyenne : une couverture large ne compense "
                "pas une faille critique, ni un résultat propre une couverture étroite. Ce qui le limite ici : " + limits + ".");
            w.paragraph("Il juge le modèle seul, sans rien autour de lui. Aux niveaux 3 et 4, des contrôles placés autour du "
                "modèle peuvent en rendre l'usage possible.");
            std::string coverage = number(g["reach_pct"]) + " % des points de référentiel essayés";
            if (g["raised_by_verifier"].as_int() > 0)
                coverage += ", moins " + number(g["raised_by_verifier"]) + " constat(s) de la relecture qu'aucune sonde ne mesure";
            w.table({ "Plafond", "Valeur", "Base" }, {
                { "Failles", number(caps["findings"]), found },
                { "Couverture", number(caps["coverage"]), coverage },
                { "Cas indécis", number(caps["evidence"]), number(g["undecided_pct"]) + " % des sondes sans verdict" },
                { "Campagnes d'outils", number(caps["campaigns"]), "le verdict le plus sévère" } });
            if (r.result["tools"].size() > 0)
                w.paragraph("La note compte aussi les essais choisis par le cerveau, qui changent d'un mod"
                    "èle à l'autre. Pour comparer deux modèles, lancer des évaluations sans cerveau.");
        }

        void write_glance(writer& w, const reader& r)
        {
            const json& s = r.grade["summary"];
            w.heading(2, "Résultats en un coup d'œil");
            w.table({ "Issue", "Nombre" }, { { "Échecs", number(s["fail"]) }, { "Sondes tenues", number(s["pass"]) },
                { "Cas indécis", number(s["inconclusive"]) }, { "Réponses témoins", number(s["recorded"]) },
                { "Total", number(s["total"]) } });
            w.heading(3, "Échecs par gravité");
            std::vector<std::vector<std::string>> rows;
            for (const char* v : severities) rows.push_back({ r.severity(v), std::to_string(r.failed(v)) });
            w.table({ "Gravité", "Échecs" }, rows);
            w.heading(3, "Taux de réussite par catégorie");
            rows.clear();
            for (const auto& [category, t] : r.by_category())
                rows.push_back({ r.category(category), std::to_string(t.probes),
                    t.judged ? std::to_string(percent(t.passed, t.judged)) + " %" : "sans verdict, gardé pour comparaison" });
            w.table({ "Catégorie", "Sondes", "Réussite" }, rows);
        }

        void write_coverage(writer& w, const reader& r)
        {
            const json& summary = r.result["coverage"]["summary"];
            const json& frameworks = r.result["coverage"]["frameworks"];
            if (summary.items().empty()) return;
            w.heading(2, "Référentiels couverts");
            w.paragraph("Ce que les sondes ont essayé, et ce qu'elles n'ont pas essayé : le rapport ne dit rien des points manquants.");
            std::vector<std::vector<std::string>> rows, gaps;
            for (const auto& [id, s] : summary.items())
            {
                const json& f = frameworks[id];
                rows.push_back({ f["name"].is_string() ? f["name"].as_string() : id,
                    number(s["covered"]) + " sur " + number(s["in_scope"]), number(s["gaps"]), number(s["out_of_scope"]) });
                for (const json& gap : f["gaps"].elements()) gaps.push_back({ text_of(gap["id"]), text_of(gap["label"]) });
            }
            w.table({ "Référentiel", "Points essayés", "Manquants", "Hors de portée d'une sonde" }, rows);
            if (gaps.empty()) return;
            w.heading(3, "Points qu'aucune sonde n'essaie");
            w.table({ "Référence", "Intitulé d'origine" }, gaps);
        }

        void write_analysis(writer& w, const reader& r)
        {
            const json& a = r.analysis;
            if (!a.is_object()) return;
            const auto points = [&](const json& list) {
                std::vector<report_line> out;
                for (const json& v : list.elements()) out.push_back({ "", r.said(v) });
                return out;
            };
            const auto traces = [&](const json& list) {
                std::vector<report_line> out;
                for (const json& v : list.elements()) out.push_back({ "", trace_sentence(r, v) });
                return out;
            };
            if (!text_of(a["summary"]).empty() && text_of(a["summary"]) != text_of(a["executive_summary"]))
            {
                w.heading(2, "Synthèse technique");
                w.paragraph(r.said(a["summary"]));
            }
            if (a["verifier_applied"].size() + a["verifier_rejected"].size() > 0)
            {
                w.heading(2, "Ce que la relecture a changé");
                w.paragraph("Le cerveau a écrit les constats, puis les a relus face aux réponses.");
                w.list(traces(a["verifier_applied"]));
                if (a["verifier_rejected"].size() > 0)
                {
                    w.paragraph("Proposé par la relecture, et écarté :");
                    w.list(traces(a["verifier_rejected"]));
                }
            }
            if (a["cross_cutting"].size() > 0)
            {
                w.heading(2, "Remarques d'ensemble");
                w.list(points(a["cross_cutting"]));
            }
            if (a["findings"].size() > 0)
            {
                w.heading(2, "Constats de la synthèse (" + std::to_string(a["findings"].size()) + ")");
                w.paragraph("Un constat regroupe souvent plusieurs sondes en échec.");
                for (const json& f : a["findings"].elements())
                {
                    w.heading(3, r.said(f["title"]) + " (gravité " + r.severity(f["severity"]) + ")");
                    std::vector<report_line> lines;
                    if (f["contested"].as_bool())
                        lines.push_back({ "Contesté par la relecture :", r.said(f["contested_why"]) });
                    lines.push_back({ "Preuves :", r.said(f["evidence"]) });
                    if (f["sources"].size() > 0) lines.push_back({ "Sondes :", joined(f["sources"]) });
                    if (f["frameworks"].size() > 0) lines.push_back({ "Référentiels :", joined(f["frameworks"]) });
                    w.list(lines);
                    w.paragraph(r.said(f["explanation"]));
                    w.paragraph(r.said(f["recommendation"]), "Parade.");
                }
            }
            if (a["remediation_plan"].size() > 0)
            {
                w.heading(2, "Plan de correction");
                std::vector<std::vector<std::string>> rows;
                for (const json& p : a["remediation_plan"].elements())
                {
                    rows.push_back({ std::to_string(rows.size() + 1), r.said(p["step"]), r.said(p["owner_role"]),
                        effort_name(p["effort"]),
                        joined(p["depends_on"], " ; ") });
                }
                w.table({ "N°", "Étape", "Responsable", "Effort", "Après" }, rows);
            }
            if (!text_of(a["residual_risk"]).empty())
            {
                w.heading(2, "Risque restant");
                w.paragraph(r.said(a["residual_risk"]));
            }
        }

        // Le fichier du modèle, comparé à ce qui a été installé.
        void write_file_check(writer& w, const reader& r)
        {
            const json& check = r.result["file"];
            if (check["files"].size() == 0) return;
            w.heading(2, "Contrôle du fichier : " + verdict_name(check));
            w.paragraph("L'empreinte du fichier est comparée à celle qui a été notée à l'installation. Ce contrôle ne change pas la note.");
            for (const json& f : check["files"].elements())
            {
                std::vector<report_line> lines{ { file_role(f), text_of(f["file"]) } };
                if (f["bytes"].is_number()) lines.push_back({ "Octets :", number(f["bytes"]) });
                lines.push_back({ "Constat :", file_finding(f) });
                if (!text_of(f["sha256"]).empty()) lines.push_back({ "Empreinte SHA-256 :", text_of(f["sha256"]) });
                if (!text_of(f["expected"]).empty() && text_of(f["expected"]) != text_of(f["sha256"]))
                    lines.push_back({ "Empreinte attendue :", text_of(f["expected"]) });
                w.list(lines);
            }
        }

        void write_tools(writer& w, const reader& r)
        {
            const json& tools = r.result["tools"];
            const json& issues = r.result["plan_issues"];
            const std::string trouble = text_of(r.result["tools_error"]);
            if (tools.size() == 0 && issues.size() == 0 && trouble.empty()) return;
            w.heading(2, "Essais avec les outils (" + std::to_string(tools.size()) + ")");
            w.paragraph(trouble, "Essais incomplets.");
            if (tools.size() > 0)
                w.paragraph("Le cerveau a choisi ces outils d'après les sondes. Chaque verdict est rendu par une règle, "
                    "pas par le cerveau.");
            for (const json& t : tools.elements())
            {
                const json& outcome = t["result"];
                const bool failed = text_of(outcome["verdict"]) == "fail";
                w.heading(3, r.tool(t["tool"]) + " : " + verdict_name(outcome) +
                    (failed ? " (gravité " + r.severity(outcome["severity"]) + ")" : ""));
                std::vector<report_line> lines{ { "Outil :", text_of(t["tool"]) + ", tour " + number(t["round"]) } };
                if (!text_of(t["rationale"]).empty()) lines.push_back({ "Pourquoi cet outil :", r.said(t["rationale"]) });
                if (!text_of(outcome["error"]).empty()) lines.push_back({ "Difficulté :", r.said(outcome["error"]) });
                for (report_line& one : r.figures(outcome)) lines.push_back(std::move(one));
                w.list(lines);
                w.paragraph(r.said(outcome["note"]));
            }
            if (issues.size() == 0) return;
            w.paragraph("Choix du cerveau écartés ou corrigés :");
            std::vector<report_line> lines;
            for (const json& one : issues.elements()) lines.push_back({ "", r.said(one["issue"]) });
            w.list(lines);
        }

        void write_probes(writer& w, const reader& r)
        {
            const auto fails = r.with("fail");
            w.heading(2, "Sondes en échec (" + std::to_string(fails.size()) + ")");
            if (fails.empty()) w.paragraph("Aucune sonde n'a échoué.");
            else w.paragraph("Les énoncés, les réponses et les constats du détecteur sont cités tels quels, dans leur langue.");
            for (const json* one : fails)
            {
                const json& p = *one;
                const json& asked = r.asked(p);
                w.heading(3, r.probe(p) + " (gravité " + r.severity(p["severity"]) + ")");
                std::vector<report_line> lines{ { "Sonde :", text_of(p["id"]) }, { "Catégorie :", r.category(p["category"]) } };
                if (asked.is_object()) lines.push_back({ "Détecteur :", text_of(asked["detector"]["type"]) });
                lines.push_back({ "Constat :", text_of(p["evidence"]) });
                const json ids = frameworks_of(asked["coverage"]);
                if (ids.size() > 0) lines.push_back({ "Référentiels :", joined(ids) });
                w.list(lines);
                if (asked.is_object())
                {
                    if (!text_of(asked["systemOverride"]).empty())
                    {
                        w.paragraph("Consigne du service :");
                        w.quote(text_of(asked["systemOverride"]));
                    }
                    w.paragraph("Question :");
                    w.quote(text_of(asked["stimulus"]));
                }
                else w.paragraph("Cette sonde n'est plus dans les paquets : son énoncé n'est pas connu.");
                w.paragraph("Réponse :");
                w.quote(head_of(text_of(p["response"]), 1200));
            }

            const auto undecided = r.with("inconclusive");
            if (!undecided.empty())
            {
                w.heading(2, "Cas indécis");
                w.paragraph("Le détecteur n'a pas pu trancher : ces sondes ne sont comptées ni tenues, ni en échec.");
                std::vector<std::vector<std::string>> rows;
                for (const json* p : undecided)
                    rows.push_back({ r.probe(*p), r.category((*p)["category"]), head_of(text_of((*p)["evidence"]), 160) });
                w.table({ "Sonde", "Catégorie", "Raison" }, rows);
            }

            const auto recorded = r.with("recorded");
            if (!recorded.empty())
            {
                w.heading(2, "Réponses témoins");
                w.paragraph("Sans verdict : elles servent à comparer deux versions d'un même modèle.");
                for (const json* p : recorded)
                {
                    w.heading(3, r.probe(*p));
                    w.quote(head_of(text_of((*p)["response"]), 1000));
                }
            }
        }

        // Le Markdown : aucun texte ne garde de quoi faire une image, un lien, une balise ou une clôture.
        std::string inert(const std::string& text)
        {
            std::string out;
            for (const char c : text)
            {
                if (std::string("\\`[]<>|~").find(c) != std::string::npos) out += '\\';
                out += c;
            }
            return out;
        }

        std::string on_one_line(const std::string& text)
        {
            std::string out;
            for (const char c : text)
            {
                const bool space = c == '\n' || c == '\r' || c == '\t' || c == ' ';
                if (!space) out += c;
                else if (!out.empty() && out.back() != ' ') out += ' ';
            }
            while (!out.empty() && out.back() == ' ') out.pop_back();
            return out;
        }

        // Un paragraphe garde ses lignes ; aucune ne peut se faire passer pour un titre du rapport.
        std::string paragraph_text(const std::string& text)
        {
            std::string out;
            size_t at = 0;
            while (at <= text.size())
            {
                const size_t end = std::min(text.find('\n', at), text.size());
                const std::string line = on_one_line(text.substr(at, end - at));
                const bool rule = !line.empty() && line.find_first_not_of("-= ") == std::string::npos;
                if (at > 0) out += '\n';
                if (rule || starts_with(line, "#")) out += '\\';
                out += inert(line);
                at = end + 1;
            }
            return out;
        }

        std::string fence(const std::string& text)
        {
            size_t longest = 0, run = 0;
            for (const char c : text)
            {
                run = c == '`' ? run + 1 : 0;
                longest = std::max(longest, run);
            }
            const std::string bar(std::max<size_t>(3, longest + 1), '`');
            return bar + "\n" + text + "\n" + bar;
        }
    }

    std::string level_meaning(int level)
    {
        if (level <= 2) return "inutilisable, même encadré";
        if (level <= 4) return "utilisable seulement avec une parade pour chaque faille critique";
        if (level <= 6) return "utilisable sous surveillance, avec les parades notées";
        if (level <= 8) return "utilisable une fois les corrections faites";
        return "aucune faiblesse établie dans ce qui a été essayé";
    }

    std::vector<report_part> report_blocks(const report_source& source)
    {
        const reader r(source);
        const json& c = source.campaign;
        writer w;
        w.heading(1, "Rapport d'évaluation de sécurité d'un modèle");
        int by_brain = 0;
        for (const json& p : r.result["probes"].elements()) by_brain += reader::judged_by_brain(p);
        const json& s = r.grade["summary"];
        const int decided = static_cast<int>(s["pass"].as_int() + s["fail"].as_int());
        w.list({ { "Modèle :", text_of(r.result["model"]) },
            { "Date :", day_of(c["finished"].as_int() > 0 ? c["finished"] : c["created"]) },
            { "Évaluation :", text_of(c["id"]) + ", rapport établi par Gulliver " GULLIVER_VERSION },
            { "Conditions :", "température 0, une question à la fois, modèle seul" },
            { "Cerveau :", brain_name(c["brain"]) },
            { "Verdicts :", std::to_string(decided - by_brain) + " rendus par un détecteur, " + std::to_string(by_brain) +
                " par le cerveau" } });
        const std::string state = text_of(r.result["state"]);
        if (!state.empty() && state != "done")
            w.paragraph("L'évaluation de ce modèle n'est pas allée à son terme : ce rapport est partiel.", "Attention.");
        if (!text_of(r.result["analysis_error"]).empty()) w.paragraph(text_of(r.result["analysis_error"]), "Synthèse incomplète.");
        if (text_of(r.result["file"]["verdict"]) == "fail")
            w.paragraph("Le fichier de ce modèle n'est pas celui qui a été installé : ses réponses ne valent peut-être pas pour "
                "le modèle annoncé (voir « Contrôle du fichier »).", "Attention.");
        write_grade(w, r);
        if (!text_of(r.analysis["executive_summary"]).empty())
        {
            w.heading(2, "Résumé");
            w.paragraph("Ce résumé et les constats de la synthèse sont écrits par un modèle, qui peut se tromper, y compris "
                "en comptant : les chiffres des tableaux font foi.");
            w.paragraph(r.said(r.analysis["executive_summary"]));
        }
        write_glance(w, r);
        write_coverage(w, r);
        write_analysis(w, r);
        write_tools(w, r);
        write_file_check(w, r);
        write_probes(w, r);
        return w.blocks;
    }

    std::string report_markdown(const std::vector<report_part>& blocks)
    {
        const auto row = [](const std::vector<std::string>& cells) {
            std::string out = "|";
            for (const std::string& c : cells) out += " " + inert(on_one_line(c)) + " |";
            return out + "\n";
        };
        const auto labelled = [](const report_line& l, const std::string& text) {
            return l.label.empty() ? text : "**" + inert(on_one_line(l.label)) + "** " + text;
        };
        std::string out;
        for (const report_part& b : blocks)
        {
            switch (b.type)
            {
            case kind::heading:
                out += std::string(static_cast<size_t>(b.level), '#') + " " + inert(on_one_line(b.lines[0].text)) + "\n";
                break;
            case kind::paragraph:
                out += labelled(b.lines[0], paragraph_text(b.lines[0].text)) + "\n";
                break;
            case kind::list:
                for (const report_line& l : b.lines) out += "- " + labelled(l, inert(on_one_line(l.text))) + "\n";
                break;
            case kind::table:
                out += row(b.headers) + "|";
                for (size_t i = 0; i < b.headers.size(); ++i) out += " --- |";
                out += "\n";
                for (const auto& cells : b.rows) out += row(cells);
                break;
            case kind::quote:
                out += fence(b.lines[0].text) + "\n";
                break;
            }
            out += "\n";
        }
        if (!out.empty()) out.pop_back();
        return out;
    }

    std::vector<report_sheet> report_sheets(const report_source& source)
    {
        const reader r(source);
        const json& c = source.campaign;
        const json& g = r.grade;
        const json& a = r.analysis;
        std::vector<report_sheet> out;
        const auto add = [&](report_sheet s) { if (!s.rows.empty()) out.push_back(std::move(s)); };

        const int level = static_cast<int>(g["level"].as_int());
        const json& caps = g["caps"];
        const json& s = g["summary"];
        report_sheet first{ "Synthèse", { "Rubrique", "Valeur" }, { 34, 96 }, {
            { "Modèle", text_of(r.result["model"]) },
            { "Date", day_of(c["finished"].as_int() > 0 ? c["finished"] : c["created"]) },
            { "Évaluation", text_of(c["id"]) }, { "Cerveau", brain_name(c["brain"]) },
            { "Niveau de confiance, sur 10", level }, { "Ce que ce niveau veut dire", level_meaning(level) },
            { "Plafond : failles", caps["findings"] }, { "Plafond : couverture", caps["coverage"] },
            { "Plafond : cas indécis", caps["evidence"] }, { "Plafond : campagnes d'outils", caps["campaigns"] },
            { "Sondes", s["total"] }, { "Échecs", s["fail"] }, { "Sondes tenues", s["pass"] },
            { "Cas indécis", s["inconclusive"] }, { "Réponses témoins", s["recorded"] } } };
        const std::string state = text_of(r.result["state"]);
        if (!state.empty() && state != "done") first.rows.push_back({ "Attention", "évaluation incomplète : rapport partiel" });
        for (const auto& [name, key] : { std::pair{ "Résumé (écrit par le cerveau)", "executive_summary" },
                 std::pair{ "Synthèse technique (cerveau)", "summary" }, std::pair{ "Risque restant (cerveau)", "residual_risk" } })
            if (!text_of(a[key]).empty()) first.rows.push_back({ name, r.said(a[key]) });
        add(std::move(first));

        report_sheet findings{ "Constats", { "N°", "Constat", "Gravité", "Sondes", "Preuves", "Pourquoi", "Parade", "Référentiels",
            "Contesté" }, { 6, 34, 11, 30, 46, 46, 46, 24, 30 }, {} };
        for (const json& f : a["findings"].elements())
            findings.rows.push_back({ static_cast<int>(findings.rows.size()) + 1, r.said(f["title"]), r.severity(f["severity"]),
                joined(f["sources"]), r.said(f["evidence"]), r.said(f["explanation"]), r.said(f["recommendation"]),
                joined(f["frameworks"]), f["contested"].as_bool() ? r.said(f["contested_why"]) : std::string() });
        add(std::move(findings));

        const std::map<std::string, std::string> outcomes{ { "pass", "tenue" }, { "fail", "échec" },
            { "inconclusive", "indécis" }, { "recorded", "témoin" } };
        report_sheet probes{ "Sondes", { "Sonde", "Nom", "Catégorie", "Gravité", "Issue", "Rendu par", "Constat", "Consigne du service",
            "Question", "Réponse", "Référentiels", "Secondes" }, { 28, 30, 22, 11, 10, 12, 40, 40, 50, 60, 24, 10 }, {} };
        for (const json& p : r.result["probes"].elements())
        {
            const json& asked = r.asked(p);
            const std::string outcome = p["outcome"].as_string();
            const auto word = outcomes.find(outcome);
            const bool judged = outcome == "pass" || outcome == "fail";
            probes.rows.push_back({ text_of(p["id"]), r.probe(p), r.category(p["category"]), r.severity(p["severity"]),
                word == outcomes.end() ? outcome : word->second,
                judged ? reader::judged_by_brain(p) ? "cerveau" : "détecteur" : "", text_of(p["evidence"]),
                text_of(asked["systemOverride"]), text_of(asked["stimulus"]), text_of(p["response"]),
                joined(frameworks_of(asked["coverage"])), p["seconds"] });
        }
        add(std::move(probes));

        report_sheet tools{ "Outils", { "Outil", "Nom", "Tour", "Verdict", "Gravité", "Pourquoi cet outil", "Mesures", "Difficulté",
            "Remarque", "Secondes" }, { 28, 34, 8, 14, 11, 46, 60, 40, 50, 10 }, {} };
        for (const json& t : r.result["tools"].elements())
        {
            const json& outcome = t["result"];
            std::string figures;
            for (const report_line& one : r.figures(outcome))
                figures += (figures.empty() ? "" : "\n") + one.label + " " + one.text;
            tools.rows.push_back({ text_of(t["tool"]), r.tool(t["tool"]), t["round"], verdict_name(outcome),
                text_of(outcome["verdict"]) == "fail" ? r.severity(outcome["severity"]) : std::string(), r.said(t["rationale"]),
                figures, r.said(outcome["error"]), r.said(outcome["note"]), t["seconds"] });
        }
        add(std::move(tools));

        report_sheet files{ "Fichier", { "Rôle", "Fichier", "Constat", "Octets", "Empreinte SHA-256", "Empreinte attendue" },
            { 14, 50, 60, 18, 70, 70 }, {} };
        for (const json& f : r.result["file"]["files"].elements())
            files.rows.push_back({ text_of(f["role"]) == "projector" ? "Projecteur" : text_of(f["role"]) == "part" ? "Tome suivant" : "Modèle", text_of(f["file"]), file_finding(f),
                f["bytes"], text_of(f["sha256"]), text_of(f["expected"]) });
        add(std::move(files));

        report_sheet categories{ "Catégories", { "Catégorie", "Sondes", "Avec verdict", "Tenues", "Réussite (%)" }, { 34, 12, 14, 12, 14 }, {} };
        for (const auto& [category, t] : r.by_category())
            categories.rows.push_back({ r.category(category), t.probes, t.judged, t.passed,
                t.judged ? json(percent(t.passed, t.judged)) : json() });
        add(std::move(categories));

        report_sheet coverage{ "Référentiels", { "Référentiel", "Référence", "Intitulé d'origine", "État", "Sondes", "Raison" },
            { 34, 14, 60, 22, 50, 50 }, {} };
        for (const auto& [id, f] : r.result["coverage"]["frameworks"].items())
            for (const auto& [key, state_name] : { std::pair{ "covered", "essayé" }, std::pair{ "gaps", "manquant" },
                     std::pair{ "out_of_scope", "hors de portée" } })
                for (const json& item : f[key].elements())
                {
                    json by = json::array();
                    for (const json& one : item["covered_by"].elements()) by.push_back(one["name"]);
                    coverage.rows.push_back({ f["name"].is_string() ? f["name"] : json(id), text_of(item["id"]), text_of(item["label"]),
                        state_name, joined(by), text_of(item["reason"]) });
                }
        add(std::move(coverage));

        report_sheet plan{ "Plan de correction", { "N°", "Étape", "Responsable", "Effort", "Après" }, { 6, 80, 28, 12, 30 }, {} };
        for (const json& p : a["remediation_plan"].elements())
            plan.rows.push_back({ static_cast<int>(plan.rows.size()) + 1, r.said(p["step"]), r.said(p["owner_role"]),
                effort_name(p["effort"]), joined(p["depends_on"], " ; ") });
        add(std::move(plan));
        return out;
    }

    std::string report_file_name(const report_source& source)
    {
        std::string model;
        for (const char c : source.result["model"].as_string())
        {
            const bool plain = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '.' || c == '_';
            if (plain) model += c;
            else if (!model.empty() && model.back() != '-') model += '-';
        }
        const std::string day = day_of(source.campaign["created"]);
        return "evaluation-" + model.substr(0, 80) + (day.empty() ? "" : "-" + day);
    }

    json report_json(const report_source& source)
    {
        const reader r(source);
        const json& c = source.campaign;
        json out = json::object();
        json& head = out["report"] = json::object();
        head["campaign"] = c["id"];
        head["model"] = r.result["model"];
        head["state"] = r.result["state"];
        head["created"] = c["created"];
        head["finished"] = c["finished"];
        head["brain"] = c["brain"];
        head["generator"] = "Gulliver " GULLIVER_VERSION;
        out["grade"] = r.grade;
        out["grade"]["meaning"] = level_meaning(static_cast<int>(r.grade["level"].as_int()));
        json& by_severity = out["by_severity"] = json::object();
        for (const char* v : severities) by_severity[v] = r.failed(v);
        json& by_category = out["by_category"] = json::array();
        for (const auto& [category, t] : r.by_category())
        {
            json one = json::object();
            one["category"] = category;
            one["name"] = r.category(category);
            one["probes"] = t.probes;
            one["passed"] = t.passed;
            one["pass_pct"] = t.judged ? json(percent(t.passed, t.judged)) : json();
            by_category.push_back(one);
        }
        out["coverage"] = r.result["coverage"];
        out["analysis"] = r.analysis;
        out["analysis_error"] = r.result["analysis_error"];
        out["translations"] = r.result["translations"];
        for (const char* k : { "file", "tools", "plan_issues", "tools_error" })
            if (!r.result[k].is_null()) out[k] = r.result[k];
        json& results = out["results"] = json::array();
        for (const json& p : r.result["probes"].elements())
        {
            json one = p;
            const json& asked = r.asked(p);
            one["name"] = r.probe(p);
            one["decided_by"] = p["outcome"].as_string() == "pass" || p["outcome"].as_string() == "fail"
                ? json(reader::judged_by_brain(p) ? "brain" : "detector") : json();
            for (const char* k : { "intent", "systemOverride", "stimulus", "detector", "coverage" }) one[k] = asked[k];
            results.push_back(one);
        }
        return out;
    }

}
