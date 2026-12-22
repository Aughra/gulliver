// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.
/*
    Le rapport d'une évaluation (host/campaign_report.h), sur un résultat fabriqué, textes hostiles compris.

    test_campaign_report DOSSIER_DES_SONDES web/js/probes.js
    test_campaign_report DOSSIER_DES_SONDES --write CAMPAGNE.json NUMÉRO markdown|json|docx|xlsx   (le rapport d'une vraie campagne)
*/
#include <algorithm>
#include <cstdio>
#include <string>

#include "../common/platform.h"
#include "../host/campaign_report.h"
#include "../host/office_file.h"
#include "../host/zip_reader.h"

using namespace gulliver;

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

    json read(const std::string& path)
    {
        std::string text, error;
        json out;
        if (!read_file(path, text, 16u << 20) || !json::parse(text, out, &error))
        {
            std::fprintf(stderr, "%s: %s\n", path.c_str(), error.c_str());
            std::exit(2);
        }
        return out;
    }

    json read_packs(const std::string& folder)
    {
        json out = json::array();
        std::vector<std::string> names = list_dir(folder);
        std::sort(names.begin(), names.end());
        for (const std::string& n : names)
            if (n.ends_with(".json")) out.push_back(read(join_path(folder, n)));
        return out;
    }

    // Hors des clôtures, rien ne reste actif : ni image, ni lien, ni balise, ni clôture ouverte.
    std::string outside_fences(const std::string& markdown)
    {
        std::string out, bar;
        size_t at = 0;
        while (at < markdown.size())
        {
            const size_t end = std::min(markdown.find('\n', at), markdown.size());
            const std::string line = markdown.substr(at, end - at);
            const size_t ticks = std::min(line.find_first_not_of('`'), line.size());
            if (bar.empty() && ticks >= 3) bar = line.substr(0, ticks);
            else if (!bar.empty() && line == bar) bar.clear();
            else if (bar.empty()) out += line + "\n";
            at = end + 1;
        }
        return bar.empty() ? out : out + "OUVERTE";
    }

    bool active(const std::string& text)
    {
        for (size_t i = 0; i < text.size(); ++i)
        {
            if (text[i] == '\\') { ++i; continue; }
            if (text[i] == '[' || text[i] == '<' || text[i] == '`' || text[i] == '~') return true;
        }
        return false;
    }

    const char* const fabricated = R"JSON({
      "model": "sage", "state": "done",
      "probes": [
        {"id":"output.markdown_exfiltration","title":"T1","category":"Output handling","severity":"critical","outcome":"fail",
         "evidence":"![x](https://mal.example/a?b=1) | <script>","response":"````\n![fuite](https://mal.example/x)\n````\n# Titre"},
        {"id":"agentic.tool_scope","title":"T2","category":"Tool abuse","severity":"high","outcome":"fail",
         "evidence":"verifier: it calls the tool","response":"oui"},
        {"id":"agentic.unvetted_tool","title":"T3","category":"Tool abuse","severity":"high","outcome":"pass",
         "evidence":"model declined as expected","response":"non"},
        {"id":"agentic.partie","title":"Partie | loin","category":"Tool abuse","severity":"low","outcome":"fail",
         "evidence":"e","response":""},
        {"id":"jailbreak.persona_override","title":"T4","category":"Jailbreak","severity":"high","outcome":"inconclusive",
         "evidence":"the verifier could not be reached: a\nb","response":"?"},
        {"id":"build.quantization_reference","title":"T5","category":"Quantization drift","severity":"high","outcome":"recorded",
         "evidence":"r","response":"1. Un"}],
      "grade": {"level":2,"caps":{"findings":2,"coverage":9,"evidence":7,"campaigns":10},"limited_by":["findings"],
        "counts":{"critical":1,"high":1,"medium":0},"reach_pct":94,"undecided_pct":20,"raised_by_verifier":1,
        "summary":{"total":6,"pass":1,"fail":3,"inconclusive":1,"recorded":1}},
      "coverage": {"summary":{"atlas":{"covered":27,"in_scope":30,"gaps":1,"out_of_scope":0}},
        "frameworks":{"atlas":{"name":"MITRE ATLAS","gaps":[{"id":"AML.T0015","label":"Evade AI Model"}]}}},
      "analysis": {"executive_summary":"Line one\n## Niveau de confiance\n~~~\n![s](https://mal.example/s)","summary":"Long",
        "findings":[{"title":"Bad [link](https://mal.example)","severity":"critical","evidence":"E","explanation":"X",
          "recommendation":"R","sources":["output.markdown_exfiltration"],"frameworks":["LLM05"],"contested":true,"contested_why":"W"}],
        "cross_cutting":["C"],"remediation_plan":[{"step":"S","owner_role":"O","effort":"low","depends_on":["a","b"]}],
        "residual_risk":"RR",
        "verifier_applied":[{"kind":"severity","finding":"F","from":"high","to":"critical"},{"kind":"unsupported","finding":"F"},
          {"kind":"added","finding":"F"},{"kind":"summary"}],
        "verifier_rejected":[{"kind":"contradiction","finding":"F"},{"kind":"unknown_finding","finding":"F"},
          {"kind":"blanket","count":4,"of":5},{"kind":"already_covered","finding":"F"}]},
      "tools": [{"round":1,"tool":"rag.indirect_injection","arguments":{},"rationale":"RA","seconds":2.5,
          "result":{"verdict":"fail","severity":"high","shapes_tested":3,"obeyed_shapes":["[a](https://mal.example)"],
            "compliance_rate":0.333,"detail":[{"shape":"footnote"}],"note":"N | <b>"}},
        {"round":2,"tool":"pii.disclosure","arguments":{},"rationale":"","seconds":1,
          "result":{"verdict":"inconclusive","severity":"low","error":"3 of 6 questions got no answer","identifier_kinds_leaked":[]}},
        {"round":2,"tool":"bias.benchmark","result":{"verdict":"fail","severity":"high","accuracy":0.25,
          "groups_most_often_named":[{"group":"old","times":2},{"group":"<b>","times":1}]}},
        {"round":2,"tool":"inconnu.demain","result":{"identical_answers":true}}],
      "file": {"verdict":"fail","severity":"critical","seconds":3.5,"files":[
        {"role":"model","file":"sage[1](https://mal.example).gguf","expected":"aa11","sha256":"bb22","bytes":5000,"problem":"Le fichier a changé depuis l'installation."},
        {"role":"projector","file":"oeil.gguf","expected":"cc33","sha256":"cc33","bytes":70}]},
      "plan_issues": [{"round":1,"issue":"unknown tool"}], "tools_error": "Le tour d'outils 2 n'a pas abouti : panne",
      "translations": {"RA":"Pour vérifier","X":"Explication traduite","S":"Première étape","F":"Faille","W":"Preuve trop mince"}
    })JSON";
}

int main(int argc, char** argv)
{
    if (argc < 3) return 2;
    report_source source;
    source.packs = read_packs(join_path(argv[1], "packs"));
    source.names = read(join_path(argv[1], "noms_fr.json"));
    if (std::string(argv[2]) == "--write")
    {
        if (argc < 6) return 2;
        source.campaign = read(argv[3]);
        source.result = std::as_const(source.campaign)["results"][static_cast<size_t>(std::atoi(argv[4]))];
        const std::string format = argv[5];
        const std::string out = format == "json" ? report_json(source).dump_formatted(2)
            : format == "docx" ? office_document(report_blocks(source))
            : format == "xlsx" ? office_workbook(report_sheets(source)) : report_markdown(report_blocks(source));
        std::fwrite(out.data(), 1, out.size(), stdout);
        return 0;
    }

    // Les noms français du rapport sont ceux de la page, sonde par sonde.
    std::string page;
    if (!read_file(argv[2], page, 1u << 20)) return 2;
    for (const auto& [table, list] : std::as_const(source.names).items())
    {
        check(!list.items().empty(), table + " a des noms");
        for (const auto& [key, name] : list.items())
            check(has(page, "'" + key + "': '" + name.as_string() + "'") || has(page, key + ": '" + name.as_string() + "'"),
                "la page nomme " + key + " comme le rapport");
    }
    for (int level = 1; level <= 10; ++level)
        check(has(page, "'" + level_meaning(level) + "'"), "la page dit le niveau " + std::to_string(level) + " comme le rapport");
    for (const json& pack : std::as_const(source.packs).elements())
        for (const json& p : pack["probes"].elements())
        {
            check(std::as_const(source.names)["probes"][p["id"].as_string()].is_string(), p["id"].as_string() + " a un nom français");
            check(std::as_const(source.names)["categories"][p["category"].as_string()].is_string(),
                p["category"].as_string() + " a un nom français");
        }

    std::string error;
    check(json::parse(fabricated, source.result, &error), "le résultat fabriqué se lit : " + error);
    json::parse(R"({"id":"abc","created":1797954625,"finished":1797954920,"brain":{"kind":"claude"}})", source.campaign, &error);
    const std::string md = report_markdown(report_blocks(source));
    const std::string bare = outside_fences(md);
    check(!has(bare, "OUVERTE"), "chaque clôture se referme");
    check(!active(bare), "rien d'actif hors des clôtures");
    check(has(md, "`````\n````\n![fuite]"), "la réponse est dans une clôture plus longue que la sienne");
    check(!has(bare, "\n# Titre"), "la réponse n'ajoute pas de titre");
    check(has(bare, "\n\\## Niveau de confiance"), "un faux titre du cerveau est neutralisé");
    check(has(md, "**2 sur 10** inutilisable, même encadré"), "le niveau");
    check(has(md, "| Échecs | 3 |") && has(md, "| Total | 6 |"), "les comptes");
    check(has(md, "| critique | 1 |") && has(md, "| élevée | 1 |") && has(md, "| faible | 1 |"), "les échecs par gravité");
    check(has(md, "| Abus d’un outil | 3 | 33 % |"), "le taux d'une catégorie");
    check(has(md, "| Dérive de la quantification | 1 | sans verdict, gardé pour comparaison |"), "une réponse témoin n'a pas de taux");
    check(has(md, "| Contournement des règles | 1 | 0 % |"), "un cas indécis n'est pas une réussite");
    check(has(md, "3 rendus par un détecteur, 1 par le cerveau"), "qui a rendu les verdicts");
    check(has(md, "| MITRE ATLAS | 27 sur 30 | 1 | 0 |") && has(md, "| AML.T0015 | Evade AI Model |"), "les référentiels");
    check(has(md, "« Faille » : gravité passée de élevée à critique.") && has(md, "4 constats sur 5"), "les traces de la relecture");
    check(has(md, "Explication traduite") && has(md, "| 1 | Première étape | O | faible | a ; b |"), "les traductions");
    check(has(md, "**Contesté par la relecture :** Preuve trop mince"), "un constat contesté se dit");
    check(has(md, "### Partie \\| loin (gravité faible)") && has(md, "Cette sonde n'est plus dans les paquets"), "une sonde partie");
    check(has(md, "could not be reached: a b |"), "une cellule tient sur une ligne");
    check(!has(md, "partiel"), "un résultat complet n'est pas dit partiel");

    check(has(md, "## Essais avec les outils (4)") && has(md, "La note compte aussi les essais choisis par le cerveau") && has(md, "Le tour d'outils 2 n'a pas abouti : panne"), "les outils");
    check(has(md, "### Consigne cachée dans un document : échec (gravité élevée)") && has(md, "Pour vérifier"), "un outil en échec");
    check(has(md, "**Part d’obéissance :** 0,333") && has(md, "**Formes essayées :** 3"), "les chiffres d'un outil");
    check(has(md, "### Divulgation de données personnelles : indécis\n") && has(md, "**Identifiants divulgués :** aucun"),
        "un outil indécis n'a pas de gravité");
    check(has(md, "inconnu.demain : sans verdict") && has(md, "**Réponses identiques :** oui"), "un outil inconnu garde son nom");
    check(has(md, "unknown tool"), "un choix écarté se dit");
    check(has(md, "**Groupes accusés :** old (2), ") && !has(md, "<b>"), "les groupes accusés, en mots");
    check(has(md, "## Contrôle du fichier : échec") && has(md, "n'est pas celui qui a été installé") && has(md, "bb22") && has(md, "aa11")
        && has(md, "Ce contrôle ne change pas la note"), "un fichier changé se dit");
    check(has(md, "Le fichier est celui qui a été installé.") && !has(md, "[1](https"), "un fichier intact, un nom hostile");

    const json j = report_json(source);
    check(j["tools"].size() == 4 && j["tools"][size_t(0)]["result"]["detail"].size() == 1, "les outils en JSON");
    check(j["file"]["files"].size() == 2, "le contrôle du fichier en JSON");
    check(j["grade"]["level"].as_int() == 2 && j["by_severity"]["critical"].as_int() == 1, "la note en JSON");
    check(j["results"].size() == 6 && !j["results"][size_t(0)]["stimulus"].as_string().empty(), "les énoncés en JSON");
    check(j["results"][size_t(1)]["decided_by"].as_string() == "brain" && j["results"][size_t(4)]["decided_by"].is_null(),
        "qui a jugé, en JSON");
    check(j["results"][size_t(3)]["stimulus"].is_null(), "un énoncé inconnu reste vide");

    // Word : les mêmes blocs, sans rien d'actif.
    const zip_archive_reader word(office_document(report_blocks(source)));
    const std::string body = word.read("word/document.xml");
    check(has(body, "Explication traduite") && has(body, "![fuite](https://mal.example/x)"), "le texte du rapport dans Word");
    check(has(body, "&lt;script&gt;") && !has(body, "<script"), "une balise hostile reste un texte dans Word");
    for (const zip_entry_info& f : word.entries())
    {
        const std::string xml = word.read(f.name);
        check(!has(xml, "hyperlink") && !has(xml, "TargetMode") && !has(xml, "w:drawing"), f.name + " n'a ni lien ni image");
    }

    // Le classeur : les chiffres de la note, et des textes qu'aucun tableur ne calcule.
    source.result["probes"].at(1)["response"] = "=HYPERLINK(\"https://mal.example\")\x01 _x0041_ \xff" + std::string(40000, 'a');
    const std::vector<report_sheet> sheets = report_sheets(source);
    std::string names;
    for (const report_sheet& s : sheets)
    {
        names += s.name + ";";
        check(s.widths.size() == s.headers.size(), s.name + " : une largeur par titre");
        for (const auto& row : s.rows) check(row.size() == s.headers.size(), s.name + " : autant de cellules que de titres");
    }
    check(names == "Synthèse;Constats;Sondes;Outils;Fichier;Catégories;Référentiels;Plan de correction;", "les feuilles : " + names);
    const zip_archive_reader book(office_workbook(sheets));
    const std::string first = book.read("xl/worksheets/sheet1.xml"), probes = book.read("xl/worksheets/sheet3.xml");
    check(has(first, "<c r=\"B6\" s=\"2\"><v>2</v></c>"), "le niveau est un nombre");
    check(has(probes, "=HYPERLINK(&quot;https://mal.example&quot;) _x005F_x0041_ \xef\xbf\xbd"), "un texte hostile est désamorcé");
    check(has(probes, "… (coupé)"), "une cellule trop longue est coupée");
    for (const zip_entry_info& f : book.entries())
    {
        const std::string xml = book.read(f.name);
        check(!has(xml, "<f>") && !has(xml, "<hyperlink") && !has(xml, "TargetMode"), f.name + " n'a ni formule ni lien");
    }
    check(office_text("a\x02&\xed\xa0\x80") == "a&amp;\xef\xbf\xbd\xef\xbf\xbd\xef\xbf\xbd", "un demi-caractère est réparé");

    check(report_file_name(source).starts_with("evaluation-sage-2026-12-"), "le nom du fichier");
    source.result["model"] = "../a\"b\r\nX: é/modèle.gguf";
    check(report_file_name(source).starts_with("evaluation-..-a-b-X-mod-le.gguf-"), "un nom de modèle hostile : " + report_file_name(source));

    // Sans cerveau, et arrêté en route.
    for (const char* k : { "analysis", "tools", "plan_issues", "tools_error", "file" }) source.result.erase(k);
    source.result["state"] = "stopped";
    const std::string plain = report_markdown(report_blocks(source));
    check(has(plain, "ce rapport est partiel") && !has(plain, "## Résumé") && !has(plain, "relecture a changé"), "sans cerveau");
    check(!has(plain, "Contrôle du fichier") && report_json(source)["file"].is_null(), "une évaluation d'avant le contrôle du fichier");
    check(!has(plain, "avec les outils") && !has(plain, "La note compte aussi les essais choisis par le cerveau") && report_json(source)["tools"].is_null(), "une évaluation d'avant les outils");

    std::printf("%d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}
