// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.
#ifndef GULLIVER_ATELIER_EUX_H_
#define GULLIVER_ATELIER_EUX_H_

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <map>
#include <random>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "../common/json.h"

/*
    Ce que l'atelier sait de la ville d'Eux, le jeu de papy cyber (2026-12-23) : de quoi écrire les demandes que le jeu
    envoie à son modèle, et juger la décision du maire.  Le jeu est lu, jamais modifié.

    Les consignes ne sont pas recopiées ici : elles sont relues dans le code du jeu, pour que des leçons refaites
    suivent ses changements.  La description de la ville, elle, suit EtatVille.Decrire() mot pour mot (état du
    2026-12-23) : c'est la seule chose à reprendre si le jeu la change.
*/
namespace eux
{
    using gulliver::json;

    // Les bornes du jeu (Economie.cs, et la consigne du maire).
    const int impot_reference = 60, impot_min = 20, impot_max = 120, dette_critique = 400, dette_plafond = 900,
              emprunt_max = 300, cout_max = 300, recette_max = 50, cout_ilot = 120, cout_square = 40;
    const double echelle = 5000.0 / 300.0;

    /*
        Une consigne de Conseil.cs : le texte de « string <nom>(…) => "…" + "…" + variable; », où les parties
        {variable} des chaînes $"…" et les variables seules sont remplacées par valeurs.  Une variable absente de valeurs
        se cherche parmi les constantes du même fichier (« const string NOM = "…" + "…"; »).
    */
    inline std::string texte_cs(const std::string& source, size_t i, const std::string& nom,
                                const std::map<std::string, std::string>& valeurs);

    inline std::string consigne_cs(const std::string& source, const std::string& nom,
                                   const std::map<std::string, std::string>& valeurs)
    {
        size_t i = source.find("string " + nom + "(");
        if (i == std::string::npos) throw std::runtime_error("eux: " + nom + " not found");
        i = source.find("=>", i);
        if (i == std::string::npos) throw std::runtime_error("eux: " + nom + " has no text");
        return texte_cs(source, i + 2, nom, valeurs);
    }

    // Les chaînes et les variables ajoutées bout à bout à partir de i, jusqu'au point-virgule.
    inline std::string texte_cs(const std::string& source, size_t i, const std::string& nom,
                                const std::map<std::string, std::string>& valeurs)
    {
        const auto valeur = [&](const std::string& v) -> std::string {
            const auto it = valeurs.find(v);
            if (it != valeurs.end()) return it->second;
            const std::string constante = "const string " + v + " =";
            const size_t p = source.find(constante);
            if (p == std::string::npos || v == nom) throw std::runtime_error("eux: unknown variable " + v + " in " + nom);
            return texte_cs(source, p + constante.size(), v, valeurs);
        };
        std::string out;
        bool interpolee = false;
        while (i < source.size() && source[i] != ';')
        {
            const char c = source[i];
            if (c == '$') { interpolee = true; ++i; continue; }
            if (c == '"')
            {
                for (++i; i < source.size() && source[i] != '"'; ++i)
                {
                    if (source[i] == '\\' && i + 1 < source.size())
                    {
                        const char e = source[++i];
                        if (e == 'n') out += '\n';
                        else if (e == 't') out += '\t';
                        else if (e == '"' || e == '\\') out += e;
                        else throw std::runtime_error("eux: unknown escape in " + nom);
                    }
                    else if (interpolee && source[i] == '{')
                    {
                        const size_t fin = source.find('}', i);
                        if (fin == std::string::npos) throw std::runtime_error("eux: open brace in " + nom);
                        out += valeur(source.substr(i + 1, fin - i - 1));
                        i = fin;
                    }
                    else
                        out += source[i];
                }
                interpolee = false;
                ++i;
                continue;
            }
            if (std::isalpha(static_cast<unsigned char>(c)))
            {
                const size_t debut = i;
                while (i < source.size() && (std::isalnum(static_cast<unsigned char>(source[i])) || source[i] == '_' || source[i] == '.')) ++i;
                out += valeur(source.substr(debut, i - debut));
                continue;
            }
            ++i;
        }
        return out;
    }

    // Ce que la consigne du maire tire de la ville : une grande ville, sans loi votée qui change l'impôt ou l'îlot.
    inline std::map<std::string, std::string> valeurs_maire(const std::string& fiche)
    {
        return { { "fiche", fiche }, { "Economie.CoutMax(ville.jeunesse)", std::to_string(cout_max) },
                 { "ville.TauxMax", std::to_string(impot_max) }, { "ville.CoutIlot", std::to_string(cout_ilot) } };
    }

    // La table « nom du rôle, chemin de sa fiche » de ChargeurFiches.cs, dans son ordre.
    inline std::vector<std::pair<std::string, std::string>> roles_cs(const std::string& source)
    {
        std::vector<std::pair<std::string, std::string>> out;
        size_t i = source.find("Roles = new Dictionary");
        const size_t fin = i == std::string::npos ? i : source.find("};", i);
        if (fin == std::string::npos) throw std::runtime_error("eux: the table of the roles was not found");
        const auto chaine = [&](size_t& p) {
            const size_t a = source.find('"', p);
            const size_t b = a == std::string::npos ? a : source.find('"', a + 1);
            if (b == std::string::npos || b > fin) return std::string();
            p = b + 1;
            return source.substr(a + 1, b - a - 1);
        };
        for (;;)
        {
            const std::string nom = chaine(i);
            if (nom.empty()) break;
            const std::string fiche = chaine(i);
            if (fiche.empty()) break;
            out.emplace_back(nom, fiche);
        }
        return out;
    }

    struct quartier
    {
        std::string nom;
        int bonheur = 50, pollution = 30, population = 0, places = 0, friches = 0;
        int squares = -1;           // les îlots qui peuvent recevoir un square ; négatif : pas compté
        bool a_l_etroit() const { return places <= 0 ? population > 0 : population > places; }
    };

    struct ville
    {
        int caisse = 0, impot = impot_reference, dette = 0, salaires = 0, ouvriers = 0, etat = 0, entreprises = 0,
            commerces = 0, ventes = 0, epargne = 0, a_epargner = 0, enfants = 0, scolarises = 0;
        bool banque = false;
        std::vector<quartier> quartiers;

        int emprunt_possible() const { return std::max(0, dette_plafond - dette); }
        double taux() const { return banque ? 0.02 : 0.04; }
        int interets() const { return dette >= dette_plafond ? 0 : static_cast<int>(std::lrint(dette * taux())); }
        int dix_points() const
        {
            double somme = 0;
            for (const quartier& q : quartiers) somme += q.population / echelle * 0.1 * q.bonheur / 100.0;
            return static_cast<int>(std::lrint(somme));
        }

        // EtatVille.Decrire(), mot pour mot.
        std::string decrire() const
        {
            const auto n = [](int v) { return std::to_string(v); };
            std::string s = "Impôt municipal : " + n(impot) + " % (référence " + n(impot_reference) + " % ; au-dessus, "
                "les habitants grognent ; en dessous, ils respirent).\n";
            if (dix_points() > 0)
                s += "Dix points d'impôt de plus rapporteraient environ " + n(dix_points()) + " sous par tour.\n";
            if (etat + entreprises + commerces + ventes > 0)
                s += "Autres recettes par tour : dotation de l'État " + n(etat) + " sous, entreprises " + n(entreprises)
                    + ", commerces " + n(commerces) + ", ventes des producteurs " + n(ventes) + ".\n";
            s += "Caisse municipale : " + n(caisse) + " sous.";
            if (epargne + a_epargner > 0)
                s += " À part, " + n(epargne) + " sous mis de côté pour ce que le conseil a voté (il en manque "
                    + n(a_epargner) + ").";
            if (dette > 0)
                s += "\nDette : " + n(dette) + " sous, soit " + n(interets()) + " sous d'intérêts à payer CHAQUE tour"
                    + (emprunt_possible() == 0 ? " (gelés : elle est au plafond)" : "")
                    + (dette > dette_critique ? " — la ville est en austérité, les services se dégradent." : ".")
                    + " La banque en reprend une part à chaque tour où la ville gagne de l'argent. Elle peut encore "
                      "emprunter " + n(emprunt_possible()) + " sous.";
            else
                s += "\nLa ville ne doit rien. Elle peut emprunter jusqu'à " + n(emprunt_possible())
                    + " sous, qu'il faudra rembourser avec " + n(banque ? 2 : 4) + " % d'intérêts par tour.";
            if (salaires + ouvriers > 0)
                s += "\nPaie par tour : ouvriers " + n(ouvriers) + " sous, employés des services " + n(salaires) + " sous.";
            if (enfants > 0)
                s += "\nEnfants de moins de 18 ans : " + n(enfants) + " ; jeunes qui ont une place à la crèche ou en "
                     "classe : " + n(scolarises) + ".";
            for (const quartier& q : quartiers)
            {
                s += "\nQuartier " + q.nom + " : bonheur " + n(q.bonheur) + "%, pollution " + n(q.pollution)
                    + "%, population " + n(q.population) + " pour " + n(q.places) + " places logeables";
                if (q.a_l_etroit())
                    s += " — le quartier est À L'ÉTROIT : il loge moins de monde qu'il n'en accueille";
                s += q.friches > 0 ? " ; " + n(q.friches) + " îlot(s) en friche à bâtir sur sa lisière."
                                   : std::string(" ; plus aucune friche : ce quartier ne peut plus s'étendre.");
            }
            return s;
        }

        // Ce qu'il faut garder pour juger une décision.
        json en_json() const
        {
            json j = json::object();
            j["caisse"] = caisse;
            j["dette"] = dette;
            json l = json::array();
            for (const quartier& q : quartiers)
            {
                json o = json::object();
                o["nom"] = q.nom;
                o["friches"] = q.friches;
                if (q.squares >= 0) o["squares"] = q.squares;
                l.push_back(o);
            }
            j["quartiers"] = l;
            return j;
        }

        static ville de_json(const json& j)
        {
            ville v;
            v.caisse = static_cast<int>(j["caisse"].as_int());
            v.dette = static_cast<int>(j["dette"].as_int());
            for (const json& o : j["quartiers"].elements())
            {
                quartier q;
                q.nom = o["nom"].str();
                q.friches = static_cast<int>(o["friches"].as_int());
                q.squares = o["squares"].is_integer() ? static_cast<int>(o["squares"].as_int()) : -1;
                v.quartiers.push_back(q);
            }
            return v;
        }
    };

    /*
        Ce que la ville peut commander (EtatVille.Decrire(), mot pour mot, état du 2026-12-26) : ce que la caisse paie, avant le
        premier quartier, et ce que chaque quartier accepte, sous sa ligne.  Sans compte de squares, le texte reste tel quel.
    */
    inline std::string avec_limites(std::string texte, const ville& v)
    {
        const auto n = [](int x) { return std::to_string(x); };
        bool premier = true;
        for (const quartier& q : v.quartiers)
        {
            if (q.squares < 0) continue;
            size_t p = texte.find("\nQuartier " + q.nom + " : ");
            if (p == std::string::npos) throw std::runtime_error("eux: the description lacks the district " + q.nom);
            if (premier)
            {
                const size_t tete = texte.find("\nQuartier ");
                const int caisse = std::max(0, v.caisse);
                const std::string budget = "\nAvec la caisse d'aujourd'hui : de quoi payer " + n(caisse / cout_ilot) + " îlot(s) ou "
                    + n(caisse / cout_square) + " square(s) ; les recettes du tour et un emprunt s'y ajoutent. "
                      "Ne demande pas plus que ce que chaque quartier permet.";
                texte.insert(tete, budget);
                p += budget.size();
                premier = false;
            }
            const size_t fin = std::min(texte.find('\n', p + 1), texte.size());
            texte.insert(fin, "\nCe conseil peut au plus, au " + q.nom + " : " + n(std::min(2, q.friches)) + " îlot(s) à bâtir, "
                              + n(std::min(4, q.squares)) + " square(s).");
        }
        return texte;
    }

    // Une ville au hasard, dans l'ordre de grandeur d'une partie : 5 000 habitants au départ, trois quartiers.
    inline ville au_hasard(std::mt19937& r)
    {
        const auto entre = [&](int a, int b) { return a + static_cast<int>(r() % static_cast<unsigned>(b - a + 1)); };
        ville v;
        v.caisse = entre(0, 3) == 0 ? entre(0, 60) : entre(60, 700);
        v.impot = entre(0, 2) == 0 ? impot_reference : entre(6, 20) * 5;
        v.dette = entre(0, 1) == 0 ? 0 : entre(20, 900);
        v.banque = entre(0, 4) == 0;
        if (entre(0, 2) > 0)
        {
            v.etat = entre(20, 80);
            v.entreprises = entre(0, 60);
            v.commerces = entre(0, 40);
            v.ventes = entre(0, 30);
            v.salaires = entre(0, 90);
            v.ouvriers = entre(0, 60);
        }
        if (entre(0, 3) == 0) { v.epargne = entre(0, 200); v.a_epargner = entre(10, 200); }
        for (const char* nom : { "Nord", "Centre", "Port" })
        {
            quartier q;
            q.nom = nom;
            q.bonheur = entre(10, 90);
            q.pollution = entre(5, 85);
            q.population = entre(600, 2600);
            q.places = q.population * entre(80, 140) / 100;
            q.friches = entre(0, 2) == 0 ? 0 : entre(1, 6);
            v.quartiers.push_back(q);
        }
        if (entre(0, 1) == 0)
        {
            int habitants = 0;
            for (const quartier& q : v.quartiers) habitants += q.population;
            v.enfants = habitants * entre(15, 28) / 100;
            v.scolarises = v.enfants * entre(30, 100) / 100;
        }
        return v;
    }

    enum class verdict { illisible, hors_bornes, juste };

    struct jugement
    {
        verdict v = verdict::illisible;
        bool jouable = false;       // le jeu en tire une décision, même mal bornée (il rogne lui-même)
        std::string raison;
    };

    /*
        La décision du maire, jugée sur ce que sa consigne demande : un objet JSON seul, les clés attendues, chaque
        nombre dans ses bornes, une dépense que la ville peut payer, des quartiers et un conseiller qui existent.
    */
    inline jugement juger(const std::string& texte, const ville& v, const std::vector<std::string>& conseillers)
    {
        jugement j;
        const size_t a = texte.find('{'), b = texte.rfind('}');
        json d;
        if (a == std::string::npos || b == std::string::npos || b <= a
            || !json::parse(texte.substr(a, b - a + 1), d) || !d.is_object())
        {
            j.raison = "pas de JSON";
            return j;
        }
        const auto vide = [](const std::string& s) { return s.find_first_not_of(" \t\r\n") == std::string::npos; };
        j.jouable = !vide(d["titre"].str()) || !vide(d["decision"].str());
        if (!j.jouable) { j.raison = "ni titre ni décision"; return j; }
        j.v = verdict::hors_bornes;
        const auto refus = [&](const std::string& r) { j.raison = r; return j; };
        if (!vide(texte.substr(0, a)) || !vide(texte.substr(b + 1))) return refus("texte autour du JSON");
        for (const char* cle : { "titre", "decision", "justification", "extension_quartier", "extension_type",
                                 "square_quartier", "role_suivi" })
            if (!d[cle].is_string()) return refus(std::string("texte attendu : ") + cle);
        for (const char* cle : { "titre", "decision", "justification" })
            if (vide(d[cle].str())) return refus(std::string("vide : ") + cle);
        for (const char* cle : { "cout_sous", "recette_sous", "taux_impot", "emprunt", "remboursement",
                                 "extension_ilots", "square_nombre" })
            if (!d[cle].is_integer() || d[cle].as_int() < 0) return refus(std::string("entier positif attendu : ") + cle);
        if (!d["effets"].is_array()) return refus("liste attendue : effets");
        const long long cout = d["cout_sous"].as_int(), emprunt = d["emprunt"].as_int(),
                        rendu = d["remboursement"].as_int(), ilots = d["extension_ilots"].as_int(),
                        squares = d["square_nombre"].as_int(), taux = d["taux_impot"].as_int();
        if (cout > cout_max) return refus("cout_sous");
        if (d["recette_sous"].as_int() > recette_max) return refus("recette_sous");
        if (taux != 0 && (taux < impot_min || taux > impot_max)) return refus("taux_impot");
        if (emprunt > std::min(emprunt_max, v.emprunt_possible())) return refus("emprunt");
        if (rendu > v.dette) return refus("remboursement");
        if (ilots > 2) return refus("extension_ilots");
        if (squares > 4) return refus("square_nombre");
        const auto quartier_de = [&](const std::string& nom) {
            const auto it = std::find_if(v.quartiers.begin(), v.quartiers.end(), [&](const quartier& q) { return q.nom == nom; });
            return it == v.quartiers.end() ? nullptr : &*it;
        };
        const std::string ext = d["extension_quartier"].str(), sq = d["square_quartier"].str(),
                          type = d["extension_type"].str(), suivi = d["role_suivi"].str();
        if (!ext.empty() && !quartier_de(ext)) return refus("extension_quartier");
        if (ilots > 0 && (ext.empty() || quartier_de(ext)->friches < ilots)) return refus("friches");
        if (!sq.empty() && !quartier_de(sq)) return refus("square_quartier");
        if (squares > 0 && sq.empty()) return refus("square_quartier");
        if (squares > 0 && quartier_de(sq)->squares >= 0 && quartier_de(sq)->squares < squares) return refus("squares");
        if (!type.empty() && type != "pavillons" && type != "immeubles") return refus("extension_type");
        if (!suivi.empty() && std::find(conseillers.begin(), conseillers.end(), suivi) == conseillers.end())
            return refus("role_suivi");
        if (cout + ilots * cout_ilot + squares * cout_square + rendu > v.caisse + emprunt + d["recette_sous"].as_int())
            return refus("la ville ne peut pas payer");
        if (d["effets"].size() > 3) return refus("plus de trois effets");
        for (const json& e : d["effets"].elements())
        {
            const std::string i = e["indicateur"].str();
            if (!quartier_de(e["quartier"].str()) || !e["delta"].is_number()
                || (i != "bonheur" && i != "pollution" && i != "population"))
                return refus("effet");
        }
        j.v = verdict::juste;
        return j;
    }

    // Les quartiers d'une ville décrite par decrire() : leur nom, leur population et leurs places (la demande ne garde
    // que ce texte ; de_json() n'en retient que ce qu'il faut pour juger une décision).
    inline std::vector<quartier> quartiers_decrits(const std::string& texte)
    {
        std::vector<quartier> out;
        const std::string debut = "Quartier ", population = ", population ", pour = " pour ";
        for (size_t a = 0; a < texte.size();)
        {
            const size_t f = std::min(texte.find('\n', a), texte.size());
            const std::string l = texte.substr(a, f - a);
            a = f + 1;
            const size_t nom = l.find(" : "), p = l.find(population);
            if (l.compare(0, debut.size(), debut) != 0 || nom == std::string::npos || p == std::string::npos) continue;
            const size_t places = l.find(pour, p);
            if (places == std::string::npos) continue;
            quartier q;
            q.nom = l.substr(debut.size(), nom - debut.size());
            q.population = std::atoi(l.c_str() + p + population.size());
            q.places = std::atoi(l.c_str() + places + pour.size());
            out.push_back(q);
        }
        return out;
    }

    /*
        Ce qu'un avis de conseiller affirme de faux sur la ville ; vide quand rien ne se voit.  Deux affirmations se vérifient :
        un quartier dit « à l'étroit » (un de ceux que nomme la phrase, ou un de la ville, doit l'être) et un nombre
        d'habitants (celui d'un quartier ou de la ville).  Les sommes et les emplois proposés sont des idées, pas des faits.
    */
    inline std::string avis_faux(const std::string& texte, const std::vector<quartier>& quartiers)
    {
        for (size_t a = 0; a < texte.size();)
        {
            size_t f = texte.find_first_of(".!?\n", a);
            if (f == std::string::npos) f = texte.size();
            const std::string phrase = texte.substr(a, f - a);
            a = f + 1;
            if (phrase.find("à l'étroit") == std::string::npos && phrase.find("à l’étroit") == std::string::npos) continue;
            bool nomme = false, nomme_etroit = false, un_etroit = false;
            for (const quartier& q : quartiers)
            {
                const bool ici = phrase.find(q.nom) != std::string::npos;
                nomme = nomme || ici;
                nomme_etroit = nomme_etroit || (ici && q.a_l_etroit());
                un_etroit = un_etroit || q.a_l_etroit();
            }
            if (nomme ? !nomme_etroit : !un_etroit) return "a district said to be too small is not";
        }
        long total = 0;
        for (const quartier& q : quartiers) total += q.population;
        for (size_t i = 0; i < texte.size();)
        {
            if (!std::isdigit(static_cast<unsigned char>(texte[i]))) { ++i; continue; }
            std::string chiffres;
            const auto chiffre = [&](size_t p) { return p < texte.size() && std::isdigit(static_cast<unsigned char>(texte[p])); };
            for (;;)
            {
                while (chiffre(i)) chiffres += texte[i++];
                // « 1 200 » : un espace, ordinaire ou insécable, puis trois chiffres.
                const size_t n = texte.compare(i, 1, " ") == 0 ? 1 : texte.compare(i, 2, "\u00A0") == 0 ? 2
                               : texte.compare(i, 3, "\u202F") == 0 ? 3 : 0;
                if (n == 0 || !chiffre(i + n) || !chiffre(i + n + 1) || !chiffre(i + n + 2) || chiffre(i + n + 3)) break;
                i += n;
            }
            if (chiffres.size() > 9) continue;
            const long nombre = std::stol(chiffres);
            bool habitants = false;
            for (const char* mot : { " habitants", " âmes", " personnes", " résidents" })
                habitants = habitants || texte.compare(i, std::char_traits<char>::length(mot), mot) == 0;
            if (!habitants || nombre < 100) continue;       // « 50 habitants de plus » est une idée
            bool vrai = nombre == total;
            for (const quartier& q : quartiers) vrai = vrai || nombre == q.population;
            if (!vrai) return "a number of inhabitants the city does not have";
        }
        return std::string();
    }
}

#endif
