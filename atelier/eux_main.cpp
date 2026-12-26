// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.
/*
    Les leçons de la ville d'Eux (2026-12-23) : écrit les demandes que le jeu envoie à son modèle, et trie les réponses.

        atelier_eux conseillers <dépôt eux> situations.txt conseils graine dossier
        atelier_eux maire       <dépôt eux> reponses.jsonl demandes.jsonl
        atelier_eux juger       reponses.jsonl
        atelier_eux trier       lecons.bin reponses.jsonl gardees.bin

    « conseillers » tire des villes, une situation et trois conseillers par conseil, et écrit conseillers.jsonl et
    conseillers-controle.jsonl.  Le contrôle prend les situations marquées « ! » et deux rôles jamais appris.
    « maire » réunit les trois avis d'un conseil et écrit la demande au maire.  « juger » compte les décisions justes.
    « trier » ne garde, d'un fichier de leçons et de ses réponses en texte, que les décisions justes et les avis qui
    ne disent rien de faux sur la ville.  Entre deux, atelier_maitre écrit les réponses.  Le dépôt du jeu n'est que lu.
*/
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "eux.h"
#include "lecons.h"

using gulliver::json;

namespace
{
    // Les rôles gardés pour le contrôle : l'élève ne voit leur fiche dans aucune leçon.
    const std::vector<std::string> roles_controle = { "Eau potable", "Transports publics" };

    std::string lire(const std::string& chemin)
    {
        std::ifstream in(chemin, std::ios::binary);
        if (!in) throw std::runtime_error("cannot read " + chemin);
        std::ostringstream s;
        s << in.rdbuf();
        return s.str();
    }

    std::vector<json> lire_jsonl(const std::string& chemin)
    {
        std::istringstream in(lire(chemin));
        std::vector<json> out;
        for (std::string l; std::getline(in, l);)
        {
            if (l.empty()) continue;
            json j;
            if (!json::parse(l, j)) throw std::runtime_error(chemin + ": a line is not JSON");
            out.push_back(j);
        }
        return out;
    }

    struct jeu
    {
        std::string conseil, fiches;
        std::vector<std::pair<std::string, std::string>> roles;

        explicit jeu(const std::string& depot)
        {
            const std::string d = depot + "/v2/unity/Assets/";
            conseil = lire(d + "Scripts/Cerveau/Doctrine/Conseil.cs");
            roles = eux::roles_cs(lire(d + "Scripts/Cerveau/Doctrine/ChargeurFiches.cs"));
            fiches = d + "StreamingAssets/Doctrines/";
        }

        std::string fiche(const std::string& role) const
        {
            for (const auto& [nom, chemin] : roles)
                if (nom == role) return lire(fiches + chemin);
            throw std::runtime_error("eux: unknown role " + role);
        }
    };

    std::vector<std::string> textes(const json& liste)
    {
        std::vector<std::string> out;
        for (const json& e : liste.elements()) out.push_back(e.str());
        return out;
    }

    eux::jugement juger(const json& j)
    {
        return eux::juger(j["reponse"].str(), eux::ville::de_json(j["ville"]), textes(j["conseillers"]));
    }

    int conseillers(char** a)
    {
        const jeu g(a[2]);
        const long combien = std::atol(a[4]);
        std::mt19937 r(static_cast<unsigned>(std::atol(a[5])));
        std::vector<std::string> apprises, gardees;
        {
            std::istringstream in(lire(a[3]));
            for (std::string l; std::getline(in, l);)
                if (!l.empty() && l[0] != '#') (l[0] == '!' ? gardees : apprises).push_back(l[0] == '!' ? l.substr(1) : l);
        }
        std::vector<std::string> appris;
        for (const auto& [nom, chemin] : g.roles)
            if (nom != "Maire" && std::find(roles_controle.begin(), roles_controle.end(), nom) == roles_controle.end())
                appris.push_back(nom);
        if (combien < 1 || apprises.empty() || gardees.empty() || appris.size() < 3)
            throw std::runtime_error("eux: nothing to write");
        const std::string dossier = a[6];
        // Un conseil de contrôle pour dix d'apprentissage.
        for (const bool controle : { false, true })
        {
            const std::string chemin = dossier + (controle ? "/conseillers-controle.jsonl" : "/conseillers.jsonl");
            std::ofstream out(chemin, std::ios::trunc);
            if (!out) throw std::runtime_error("cannot write " + chemin);
            const std::vector<std::string>& s = controle ? gardees : apprises;
            const long n = controle ? std::max(1L, combien / 10) : combien;
            for (long c = 0; c < n; ++c)
            {
                const eux::ville v = eux::au_hasard(r);
                std::string situation = s[static_cast<size_t>(c) % s.size()];
                for (size_t p; (p = situation.find("{Q}")) != std::string::npos;)
                    situation.replace(p, 3, v.quartiers[r() % v.quartiers.size()].nom);
                std::vector<std::string> siege = appris;
                for (size_t i = siege.size() - 1; i > 0; --i) std::swap(siege[i], siege[r() % (i + 1)]);
                siege.resize(3);
                if (controle) { siege[0] = roles_controle[0]; siege[1] = roles_controle[1]; }
                const std::string contexte = "État de la ville :\n" + v.decrire() + "\n\nSituation : " + situation + "\n\n";
                json noms = json::array();
                for (const std::string& nom : siege) noms.push_back(nom);
                for (const std::string& nom : siege)
                {
                    json j = json::object();
                    j["genre"] = "conseiller";
                    j["conseil"] = c;
                    j["role"] = nom;
                    j["conseillers"] = noms;
                    j["ville"] = v.en_json();
                    j["contexte"] = contexte;
                    j["system"] = eux::consigne_cs(g.conseil, "ConsigneConseiller", { { "nom", nom }, { "fiche", g.fiche(nom) } });
                    j["user"] = contexte + "Donne ton avis en 2 phrases maximum, de ton point de vue.";
                    out << j.dump() << '\n';
                }
            }
            std::printf("%s: %ld councils\n", chemin.c_str(), n);
        }
        return 0;
    }

    int maire(char** a)
    {
        const jeu g(a[2]);
        const std::string consigne = eux::consigne_cs(g.conseil, "ConsigneMaire", eux::valeurs_maire(g.fiche("Maire")));
        std::map<long long, std::vector<json>> conseils;
        for (const json& j : lire_jsonl(a[3]))
            if (j["genre"].str() == "conseiller") conseils[j["conseil"].as_int()].push_back(j);
        std::ofstream out(a[4], std::ios::trunc);
        if (!out) throw std::runtime_error(std::string("cannot write ") + a[4]);
        long faits = 0;
        for (const auto& [numero, avis] : conseils)
        {
            // Les avis dans l'ordre où le conseil a siégé, et non dans celui où le maître les a finis.
            std::string resumes;
            size_t trouves = 0;
            for (const std::string& nom : textes(avis[0]["conseillers"]))
                for (const json& x : avis)
                    if (x["role"].str() == nom)
                    {
                        resumes += (trouves++ ? "\n- " : "- ") + nom + " : " + x["reponse"].str();
                        break;
                    }
            if (trouves != avis[0]["conseillers"].size()) continue;     // conseil incomplet : écriture interrompue
            json j = json::object();
            j["genre"] = "maire";
            j["conseil"] = numero;
            j["conseillers"] = avis[0]["conseillers"];
            // Les avis déjà écrits ne comptaient pas les squares : tirés au sort, toujours les mêmes pour un même conseil.
            eux::ville v = eux::ville::de_json(avis[0]["ville"]);
            std::mt19937 r(static_cast<unsigned>(numero));
            for (eux::quartier& q : v.quartiers)
                if (q.squares < 0) q.squares = static_cast<int>(r() % 7);
            j["ville"] = v.en_json();
            j["system"] = consigne;
            j["user"] = eux::avec_limites(avis[0]["contexte"].str(), v) + "Avis de tes conseillers :\n" + resumes
                + "\n\nTranche maintenant, au format JSON demandé.";
            out << j.dump() << '\n';
            ++faits;
        }
        std::printf("%ld requests to the mayor\n", faits);
        return 0;
    }

    int compter(char** a)
    {
        long justes = 0, jouables = 0, total = 0;
        std::map<std::string, long> raisons;
        for (const json& j : lire_jsonl(a[2]))
        {
            if (j["genre"].str() != "maire") continue;
            const eux::jugement x = juger(j);
            ++total;
            justes += x.v == eux::verdict::juste;
            jouables += x.jouable;
            if (x.v != eux::verdict::juste) ++raisons[x.raison];
        }
        std::printf("%ld decisions: %ld playable, %ld right\n", total, jouables, justes);
        for (const auto& [raison, n] : raisons) std::printf("  %4ld  %s\n", n, raison.c_str());
        return 0;
    }

    int trier(char** a)
    {
        std::ifstream in(a[2], std::ios::binary);
        if (!in) throw std::runtime_error(std::string("cannot read ") + a[2]);
        const std::vector<json> reponses = lire_jsonl(a[3]);
        std::ofstream out(a[4], std::ios::binary | std::ios::trunc);
        if (!out) throw std::runtime_error(std::string("cannot write ") + a[4]);
        atelier::lecon l;
        size_t i = 0;
        long gardees = 0;
        while (atelier::lire_lecon(in, l))
        {
            if (i >= reponses.size()) throw std::runtime_error("eux: more lessons than answers");
            const json& j = reponses[i++];
            if (j["genre"].str() == "maire" ? juger(j).v != eux::verdict::juste
                                            : !eux::avis_faux(j["reponse"].str(), eux::quartiers_decrits(j["contexte"].str())).empty())
                continue;
            atelier::ecrire_lecon(out, l);
            ++gardees;
        }
        if (i != reponses.size()) throw std::runtime_error("eux: fewer lessons than answers");
        std::printf("%ld lessons kept of %zu\n", gardees, i);
        return 0;
    }
}

int main(int argc, char** argv)
{
    try
    {
        const std::string c = argc > 1 ? argv[1] : "";
        if (c == "conseillers" && argc == 7) return conseillers(argv);
        if (c == "maire" && argc == 5) return maire(argv);
        if (c == "juger" && argc == 3) return compter(argv);
        if (c == "trier" && argc == 5) return trier(argv);
        std::printf("usage: atelier_eux conseillers <eux folder> situations.txt councils seed folder\n"
                    "       atelier_eux maire <eux folder> answers.jsonl requests.jsonl\n"
                    "       atelier_eux juger answers.jsonl\n"
                    "       atelier_eux trier lessons.bin answers.jsonl kept.bin\n");
        return 2;
    }
    catch (const std::exception& e)
    {
        std::printf("atelier_eux: %s\n", e.what());
        return 1;
    }
}
