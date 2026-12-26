// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.
/*
    Les leçons tirées de sources (2026-12-24, sources.h) :

        atelier_sources demandes questions.txt dossier graine demandes.jsonl controle.jsonl [budget=4000]
        atelier_sources trier    lecons.bin reponses.jsonl gardees.bin maitre.gguf

    « demandes » lit les documents du dossier (les formats de Gulliver : .txt, .md, .html, .pdf…), cherche pour chaque
    question ses extraits, et écrit la demande au maître.  Une question sur vingt va au contrôle, que l'élève ne voit
    jamais ; une sur dix reçoit les extraits d'une autre, prise loin d'elle dans le fichier, pour apprendre à dire que
    les extraits ne contiennent pas la réponse.  Entre deux, atelier_maitre écrit les réponses.  « trier » écarte les
    réponses coupées, décorées, ou qui avancent un nombre ou un sujet absent des extraits, et retire la phrase finale sur ce qui « manque » ; le modèle du maître ne sert
    qu'à son vocabulaire.
*/
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>

#include "../engine/hf_tokenizer.h"
#include "../host/doc_extract.h"
#include "lecons.h"
#include "sources.h"

using gulliver::json;

namespace
{
    std::string lire(const std::string& chemin)
    {
        std::ifstream in(chemin, std::ios::binary);
        if (!in) throw std::runtime_error("cannot read " + chemin);
        std::ostringstream s;
        s << in.rdbuf();
        return s.str();
    }

    std::ofstream ecrire(const std::string& chemin)
    {
        std::ofstream out(chemin, std::ios::binary | std::ios::trunc);
        if (!out) throw std::runtime_error("cannot write " + chemin);
        return out;
    }

    std::vector<std::string> lignes(const std::string& chemin)
    {
        std::istringstream in(lire(chemin));
        std::vector<std::string> out;
        for (std::string l; std::getline(in, l);)
            if (!l.empty()) out.push_back(l);
        return out;
    }

    int demandes(int n, char** a)
    {
        const std::vector<std::string> questions = lignes(a[2]);
        if (questions.size() < 20) throw std::runtime_error("sources: at least 20 questions are needed");
        std::vector<std::filesystem::path> fichiers;
        for (const auto& f : std::filesystem::directory_iterator(a[3]))
            if (f.is_regular_file() && f.path().filename().string()[0] != '.') fichiers.push_back(f.path());
        std::sort(fichiers.begin(), fichiers.end());     // le même dossier donne les mêmes demandes
        atelier::bibliotheque b;
        for (const auto& f : fichiers)
        {
            const std::string nom = f.filename().string();
            b.ajouter({ nom, gulliver::extract_text(nom, lire(f.string())) });
        }
        if (b.passages.empty()) throw std::runtime_error(std::string("sources: no document in ") + a[3]);
        std::mt19937 r(static_cast<unsigned>(std::atol(a[4])));
        const long long budget = n > 7 ? std::atoll(a[7]) : 4000;
        std::ofstream apprises = ecrire(a[5]), controle = ecrire(a[6]);
        long faites = 0, gardees = 0, absentes = 0, vides = 0;
        for (size_t i = 0; i < questions.size(); ++i)
        {
            const bool au_controle = r() % 20 == 0;
            const bool absente = r() % 10 == 0;
            // « Loin » : entre un tiers et deux tiers du fichier plus bas ; les questions d'un thème se suivent.
            const size_t autre = (i + questions.size() / 3 + r() % (questions.size() / 3)) % questions.size();
            const json j = atelier::demande_sourcee(b, questions[i], questions[absente ? autre : i], r, budget);
            if (!j.is_object()) { ++vides; continue; }
            (au_controle ? controle : apprises) << j.dump() << '\n';
            ++faites;
            gardees += au_controle;
            absentes += absente;
        }
        std::printf("%zu documents, %zu passages; %ld requests, %ld of them for control, %ld without the answer; "
                    "%ld questions found nothing\n", b.noms.size(), b.passages.size(), faites, gardees, absentes, vides);
        return 0;
    }

    int trier(char** a)
    {
        std::ifstream in(a[2], std::ios::binary);
        if (!in) throw std::runtime_error(std::string("cannot read ") + a[2]);
        const std::vector<std::string> reponses = lignes(a[3]);
        gulliver::hf_tokenizer vocabulaire;
        {
            gulliver::gguf_reader g(a[5]);
            vocabulaire.load_from_gguf(g);
        }
        std::ofstream out = ecrire(a[4]);
        std::map<std::string, long> raisons;
        atelier::lecon l;
        size_t i = 0;
        long gardees = 0, raccourcies = 0;
        while (atelier::lire_lecon(in, l))
        {
            json j;
            if (i >= reponses.size() || !json::parse(reponses[i++], j))
                throw std::runtime_error("sources: the answers do not match the lessons");
            const bool absente = j["genre"].str() == "absente", finie = j["finie"].as_bool();
            // La phrase sur ce qui « manque » reste quand elle est vraie : un terme de la question n'est pas dans les extraits.
            const bool telle = absente || !finie || !atelier::termes_absents(j["user"].str()).empty();
            const std::string ecrite = j["reponse"].str(), reponse = telle ? ecrite : atelier::sans_manque(ecrite);
            const std::string raison = atelier::defaut(reponse, j["user"].str(), finie, absente);
            if (!raison.empty()) { ++raisons[raison]; continue; }
            if (reponse != ecrite)
            {
                const int fin = l.tokens.back();      // la réponse est finie : son dernier token est celui de la fin
                l.tokens.resize(static_cast<size_t>(l.prompt));
                for (const int t : vocabulaire.encode(reponse, false, false, false)) l.tokens.push_back(t);
                l.tokens.push_back(fin);
                l.k = 0;
                l.dist_tok.clear();
                l.dist_p.clear();
                ++raccourcies;
            }
            atelier::ecrire_lecon(out, l);
            ++gardees;
        }
        if (i != reponses.size()) throw std::runtime_error("sources: fewer lessons than answers");
        std::printf("%ld lessons kept of %zu, %ld of them without their last sentence\n", gardees, i, raccourcies);
        for (const auto& [raison, combien] : raisons) std::printf("  %4ld  %s\n", combien, raison.c_str());
        return 0;
    }
}

int main(int argc, char** argv)
{
    try
    {
        const std::string c = argc > 1 ? argv[1] : "";
        if (c == "demandes" && (argc == 7 || argc == 8)) return demandes(argc, argv);
        if (c == "trier" && argc == 6) return trier(argv);
        std::printf("usage: atelier_sources demandes questions.txt folder seed requests.jsonl control.jsonl [budget]\n"
                    "       atelier_sources trier lessons.bin answers.jsonl kept.bin master.gguf\n");
        return 2;
    }
    catch (const std::exception& e)
    {
        std::printf("atelier_sources: %s\n", e.what());
        return 1;
    }
}
