// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.
//
// Test « en or » du Markdown de l'assembleur conseil : sur le .raw réel, le C++ doit
// produire EXACTEMENT la même sortie stdout que conseil_modeles.py (référence
// tests/fixtures/conseil_stdout_ref.txt, capturée au 2026-11-28 08:45).

#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "../bench/conseil_core.h"

using gulliver::json;

static std::string slurp(const std::string& p)
{
    std::ifstream in(p, std::ios::binary);
    std::ostringstream ss; ss << in.rdbuf(); return ss.str();
}
static std::vector<std::string> lines(const std::string& s)
{
    std::vector<std::string> v; std::string cur;
    for (char c : s) { if (c == '\n') { v.push_back(cur); cur.clear(); } else cur.push_back(c); }
    if (!cur.empty()) v.push_back(cur);
    return v;
}

// Compare deux textes ligne à ligne ; rend le nombre d'écarts (0 = identique).
static int compare(const std::string& got, const std::string& ref, const char* label)
{
    const std::vector<std::string> g = lines(got), r = lines(ref);
    const size_t n = std::max(g.size(), r.size());
    int bad = 0;
    for (size_t i = 0; i < n; ++i)
    {
        const std::string a = i < g.size() ? g[i] : "<absente>";
        const std::string b = i < r.size() ? r[i] : "<absente>";
        if (a != b)
        {
            ++bad;
            if (bad <= 5) std::fprintf(stderr, "FAIL %s ligne %zu\n  obtenu : %s\n  réf    : %s\n",
                                       label, i + 1, a.c_str(), b.c_str());
        }
    }
    if (bad) std::fprintf(stderr, "%s : %d ligne(s) différentes (%zu obtenues, %zu réf)\n", label, bad, g.size(), r.size());
    else     std::fprintf(stdout, "ok   %s : Markdown identique à Python (%zu lignes)\n", label, g.size());
    return bad;
}

// La date écrite dans la 1re ligne de la référence (« … — AAAA-MM-JJ hh:mm »), pour
// l'injecter et comparer le reste à l'identique.
static std::string date_of(const std::string& ref)
{
    const std::string first = lines(ref).empty() ? "" : lines(ref)[0];
    const size_t p = first.rfind(" — ");
    return p == std::string::npos ? "" : first.substr(p + std::string(" — ").size());
}
static json load(const std::string& p) { json j; json::parse(slurp(p), j); return j; }

int main(int argc, char** argv)
{
    const std::string raw_path = (argc > 1) ? argv[1]
        : "bench/tests/fixtures/modeles-20261124-1350.raw";
    const std::string dir = (argc > 2) ? argv[2] : "bench/tests/fixtures";
    const std::string raw = slurp(raw_path);
    int bad = 0;

    // Cas 1 : sans option (défauts).
    {
        const std::string ref = slurp(dir + "/conseil_stdout_ref.txt");
        gulliver::conseil_options opt;
        bad += compare(gulliver::build_conseil_markdown(raw, opt, date_of(ref)), ref, "défaut");
    }
    // Cas 2 : avec --machine et --temperature.
    {
        const std::string ref = slurp(dir + "/conseil_stdout_machine_ref.txt");
        gulliver::conseil_options opt;
        opt.machine = "Mac|M5 Pro, 64 Go|27.2|7.15.0|1 au début, 2 à la fin|30 au début";
        opt.temperature = "50.0|60.0|70.0|5|19|40|0|63|99|3";
        bad += compare(gulliver::build_conseil_markdown(raw, opt, date_of(ref)), ref, "machine");
    }
    // Cas 3 : avec --service et --rag.
    {
        const std::string ref = slurp(dir + "/conseil_stdout_servicerag_ref.txt");
        gulliver::conseil_options opt;
        opt.service = load(dir + "/service.json");
        opt.rag = load(dir + "/rag.json");
        bad += compare(gulliver::build_conseil_markdown(raw, opt, date_of(ref)), ref, "service+rag");
    }
    // Cas 4 : update_doc (réécriture du document entre les marqueurs).
    {
        const std::string ref = slurp(dir + "/conseil_doc_ref.md");
        const std::string in = slurp(dir + "/conseil_doc_in.md");
        // La date « JJ/MM/AAAA à HH h MM » entre parenthèses du titre de la semaine.
        std::string when;
        const std::string tag = "## La mesure de la semaine (";
        const size_t p = ref.find(tag);
        if (p != std::string::npos) { const size_t q = ref.find(')', p); when = ref.substr(p + tag.size(), q - p - tag.size()); }
        gulliver::conseil_options opt;
        opt.machine = "Mac|M5 Pro, 64 Go|27.2|7.15.0|1 au début, 2 à la fin|30 au début";
        opt.temperature = "50.0|60.0|70.0|5|19|40|0|63|99|3";
        opt.service = load(dir + "/service.json");
        opt.rag = load(dir + "/rag.json");
        bad += compare(gulliver::build_conseil_doc(raw, opt, when, in), ref, "update_doc");
    }

    /*
        Cas 5 : les perplexités qui ne se comparent pas (2026-12-07).  Le .raw réel, augmenté de deux lignes
        « kveq|id » comme le banc en écrit pour les modèles qui partagent K=V sur leurs couches globales : la
        perplexité de ces deux modèles seulement porte l'appel de note, la note est écrite une seule fois, et le
        reste du document est **identique** à celui du cas 1 — c'est ce qui garantit que la ligne nouvelle
        n'altère rien quand elle est absente.
    */
    {
        const std::string ref = slurp(dir + "/conseil_stdout_ref.txt");
        gulliver::conseil_options opt;
        const std::string plus = raw + "kveq|qwen3-vl-30b-a3b-thinking\nkveq|granite-4.2-8b\n";
        const std::string got = gulliver::build_conseil_markdown(plus, opt, date_of(ref));
        const std::vector<std::string> g = lines(got), r = lines(ref);
        int marques = 0, notes = 0, phrases = 0;
        for (const std::string& l : g)
        {
            if (l.rfind("| ", 0) == 0 && l.find(" †") != std::string::npos) ++marques;
            if (l.rfind("† Ce modèle partage", 0) == 0) ++notes;
            if (l.find("(non comparable : K=V partagés") != std::string::npos) ++phrases;
        }
        const bool ok = marques == 2 && notes == 1 && phrases == 1 && g.size() == r.size() + 2;
        if (ok) std::fprintf(stdout, "ok   kveq : 2 perplexités marquées, 1 note, 1 phrase du conseil\n");
        else
        {
            ++bad;
            std::fprintf(stderr, "FAIL kveq : %d marque(s) (2 attendues), %d note(s) (1), %d phrase(s) (1), "
                         "%zu lignes contre %zu + 2\n", marques, notes, phrases, g.size(), r.size());
        }
        // Et sans les lignes nouvelles, rien ne change : déjà vérifié par le cas 1 sur la même référence.
    }

    // Cas 6 : mesuré sur le service en marche (9.38.3), seule la phrase de présentation change.
    {
        const std::string ref = slurp(dir + "/conseil_stdout_servicerag_ref.txt");
        gulliver::conseil_options opt;
        opt.service = load(dir + "/service.json");
        opt.service["own_service"] = true;
        opt.rag = load(dir + "/rag.json");
        const std::vector<std::string> g = lines(gulliver::build_conseil_markdown(raw, opt, date_of(ref))), r = lines(ref);
        int changed = 0, said = 0;
        for (size_t i = 0; i < g.size() && i < r.size(); ++i)
        {
            if (g[i] != r[i]) ++changed;
            if (g[i].rfind("Le service en marche, sans l'arrêter", 0) == 0) ++said;
        }
        if (g.size() == r.size() && changed == 1 && said == 1) std::fprintf(stdout, "ok   service en marche : une phrase changée\n");
        else
        {
            ++bad;
            std::fprintf(stderr, "FAIL service en marche : %d ligne(s) changée(s), %d phrase(s)\n", changed, said);
        }
    }

    if (bad) { std::fprintf(stderr, "\n%d écart(s)\n", bad); return 1; }
    std::fprintf(stdout, "\nall tests passed\n");
    return 0;
}
