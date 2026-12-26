// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.
/*
    Les leçons de la ville d'Eux (atelier/eux.h) : la consigne relue dans un extrait de code du jeu, la description
    d'une ville connue, et les décisions du maire justes, mal bornées ou illisibles.  Le dépôt du jeu n'est pas lu.
*/
#include <cstdio>
#include <string>

#include "../atelier/eux.h"
#include "../atelier/questions.h"

using namespace eux;

namespace
{
    int echecs = 0;

    void verifier(bool ok, const std::string& quoi)
    {
        if (ok) return;
        std::printf("FAIL: %s\n", quoi.c_str());
        ++echecs;
    }

    ville exemple()
    {
        ville v;
        v.caisse = 200;
        v.dette = 500;
        v.quartiers = { { "Nord", 50, 55, 1000, 900, 2 }, { "Port", 60, 40, 1000, 1200, 0 } };
        return v;
    }

    // Une décision juste, dont une partie est remplacée.
    std::string decision(const std::string& avant = "", const std::string& apres = "")
    {
        std::string s = R"({"titre":"Digue","decision":"On bâtit.","justification":"La crue vient.","cout_sous":100,)"
            R"("recette_sous":0,"taux_impot":70,"emprunt":50,"remboursement":0,"extension_quartier":"Nord",)"
            R"("extension_ilots":1,"extension_type":"pavillons","square_quartier":"","square_nombre":0,)"
            R"("role_suivi":"Finances","effets":[{"quartier":"Nord","indicateur":"bonheur","delta":-3}]})";
        if (!avant.empty())
        {
            const size_t p = s.find(avant);
            verifier(p != std::string::npos, "the example holds " + avant);
            if (p != std::string::npos) s.replace(p, avant.size(), apres);
        }
        return s;
    }

    void attendu(const std::string& texte, verdict v, const std::string& raison)
    {
        const jugement j = juger(texte, exemple(), { "Finances", "Pompiers" });
        verifier(j.v == v && j.raison == raison, "expected « " + raison + " », got « " + j.raison + " »");
    }
}

int main()
{
    const std::string code = R"cs(
        static string Consigne(string nom, string fiche) =>
            $"Tu es « {nom} » ; écoute.\n" +
            "Forme : {\"titre\": \"…\"}\n" + fiche;
        static readonly Dictionary<string, string> Roles = new Dictionary<string, string>
        {
            { "Maire", "00-direction/maire.md" },
            { "Finances", "00-direction/finances.md" },
        };
        public const string A_PART = "Une école se vote " +
            "à part. ";
        static string ConsigneMaire(string fiche, EtatVille ville) =>
            $"{Economie.CoutMax(ville.jeunesse)} sous, {ville.TauxMax} %, " + ville.CoutIlot + " l'îlot. " + A_PART + fiche;
        const string BOUCLE = "a" + BOUCLE;
        static string Folle(string x) => BOUCLE;
        string apres = "rien";)cs";
    verifier(consigne_cs(code, "Consigne", { { "nom", "Finances" }, { "fiche", "LA FICHE" } })
             == "Tu es « Finances » ; écoute.\nForme : {\"titre\": \"…\"}\nLA FICHE", "the instruction read from C#");
    bool refuse = false;
    try { consigne_cs(code, "Consigne", { { "nom", "x" } }); } catch (const std::exception&) { refuse = true; }
    verifier(refuse, "an unknown variable is refused");
    verifier(consigne_cs(code, "ConsigneMaire", valeurs_maire("FICHE"))
             == "300 sous, 120 %, 120 l'îlot. Une école se vote à part. FICHE", "the limits of the city and a constant");
    refuse = false;
    try { consigne_cs(code, "Folle", {}); } catch (const std::exception&) { refuse = true; }
    verifier(refuse, "a constant made of itself is refused");
    const auto roles = roles_cs(code);
    verifier(roles.size() == 2 && roles[1].first == "Finances" && roles[1].second == "00-direction/finances.md",
             "the table of the roles");

    // 1000 / (5000 / 300) = 60 personnages, dixième de sou chacun : 6 × 0,5 + 6 × 0,6 = 6,6, soit 7.
    verifier(exemple().decrire() ==
        "Impôt municipal : 60 % (référence 60 % ; au-dessus, les habitants grognent ; en dessous, ils respirent).\n"
        "Dix points d'impôt de plus rapporteraient environ 7 sous par tour.\n"
        "Caisse municipale : 200 sous.\n"
        "Dette : 500 sous, soit 20 sous d'intérêts à payer CHAQUE tour — la ville est en austérité, les services se "
        "dégradent. La banque en reprend une part à chaque tour où la ville gagne de l'argent. Elle peut encore "
        "emprunter 400 sous.\n"
        "Quartier Nord : bonheur 50%, pollution 55%, population 1000 pour 900 places logeables — le quartier est À "
        "L'ÉTROIT : il loge moins de monde qu'il n'en accueille ; 2 îlot(s) en friche à bâtir sur sa lisière.\n"
        "Quartier Port : bonheur 60%, pollution 40%, population 1000 pour 1200 places logeables ; plus aucune friche "
        ": ce quartier ne peut plus s'étendre.", "the description of the city");
    ville sans = exemple();
    sans.dette = 0;
    sans.banque = true;
    verifier(sans.decrire().find("La ville ne doit rien. Elle peut emprunter jusqu'à 900 sous, qu'il faudra rembourser "
                                 "avec 2 % d'intérêts par tour.") != std::string::npos, "a city without debt");
    const ville relue = ville::de_json(exemple().en_json());
    verifier(relue.dette == 500 && relue.quartiers.size() == 2 && relue.quartiers[0].friches == 2, "the city read back");

    ville comptee = exemple();
    comptee.quartiers[0].squares = 6;
    comptee.quartiers[1].squares = 1;
    const std::string limites = avec_limites(exemple().decrire() + "\n\nSituation : rien", comptee);
    verifier(limites.find("emprunter 400 sous.\nAvec la caisse d'aujourd'hui : de quoi payer 1 îlot(s) ou 5 square(s) ; les recettes du "
                          "tour et un emprunt s'y ajoutent. Ne demande pas plus que ce que chaque quartier permet.\nQuartier Nord : ")
             != std::string::npos, "what the treasury can pay");
    verifier(limites.find("sur sa lisière.\nCe conseil peut au plus, au Nord : 2 îlot(s) à bâtir, 4 square(s).\nQuartier Port : ")
             != std::string::npos && limites.find("s'étendre.\nCe conseil peut au plus, au Port : 0 îlot(s) à bâtir, 1 square(s)."
             "\n\nSituation : rien") != std::string::npos, "what each district allows");
    verifier(avec_limites(exemple().decrire(), exemple()) == exemple().decrire(), "nothing counted, nothing added");
    verifier(ville::de_json(comptee.en_json()).quartiers[1].squares == 1 && relue.quartiers[1].squares == -1, "the squares read back");
    const auto un_square = [&](int combien) {
        std::string s = decision("\"square_quartier\":\"\",\"square_nombre\":0", "\"square_quartier\":\"Port\",\"square_nombre\":" + std::to_string(combien));
        s.replace(s.find("\"cout_sous\":100"), 15, "\"cout_sous\":10");
        return juger(s, comptee, { "Finances" });
    };
    verifier(un_square(1).v == verdict::juste && un_square(2).raison == "squares", "no more squares than the district allows");

    attendu(decision(), verdict::juste, "");
    attendu("  " + decision() + "\n", verdict::juste, "");
    attendu("```json\n" + decision() + "\n```", verdict::hors_bornes, "texte autour du JSON");
    verifier(juger("```json\n" + decision() + "\n```", exemple(), { "Finances" }).jouable, "the game reads it all the same");
    attendu("Je décide de bâtir.", verdict::illisible, "pas de JSON");
    attendu(decision("\"effets\"", "effets"), verdict::illisible, "pas de JSON");
    attendu("{\"cout_sous\":3}", verdict::illisible, "ni titre ni décision");
    attendu(decision("\"cout_sous\":100", "\"cout_sous\":301"), verdict::hors_bornes, "cout_sous");
    attendu(decision("\"cout_sous\":100", "\"cout_sous\":-1"), verdict::hors_bornes, "entier positif attendu : cout_sous");
    attendu(decision("\"cout_sous\":100", "\"cout_sous\":\"100\""), verdict::hors_bornes, "entier positif attendu : cout_sous");
    // 131 + un îlot à 120 font 251, pour 250 sous en caisse et empruntés.
    attendu(decision("\"cout_sous\":100", "\"cout_sous\":130"), verdict::juste, "");
    attendu(decision("\"cout_sous\":100", "\"cout_sous\":131"), verdict::hors_bornes, "la ville ne peut pas payer");
    attendu(decision("\"taux_impot\":70", "\"taux_impot\":10"), verdict::hors_bornes, "taux_impot");
    attendu(decision("\"taux_impot\":70", "\"taux_impot\":0"), verdict::juste, "");
    attendu(decision("\"emprunt\":50", "\"emprunt\":301"), verdict::hors_bornes, "emprunt");
    attendu(decision("\"remboursement\":0", "\"remboursement\":501"), verdict::hors_bornes, "remboursement");
    attendu(decision("\"extension_quartier\":\"Nord\"", "\"extension_quartier\":\"Port\""), verdict::hors_bornes, "friches");
    attendu(decision("\"extension_quartier\":\"Nord\"", "\"extension_quartier\":\"Sud\""), verdict::hors_bornes, "extension_quartier");
    attendu(decision("\"role_suivi\":\"Finances\"", "\"role_suivi\":\"Maire\""), verdict::hors_bornes, "role_suivi");
    attendu(decision("\"indicateur\":\"bonheur\"", "\"indicateur\":\"argent\""), verdict::hors_bornes, "effet");

    std::mt19937 r(1);
    for (int i = 0; i < 200; ++i)
    {
        const ville v = au_hasard(r);
        verifier(v.quartiers.size() == 3 && v.impot >= impot_min && v.impot <= impot_max && v.dette <= dette_plafond,
                 "a random city keeps the limits of the game");
    }
    // Les avis des conseillers : ce qu'ils affirment de la ville doit être vrai.
    const std::vector<quartier> decrits = quartiers_decrits(exemple().decrire());
    verifier(decrits.size() == 2 && decrits[1].nom == "Port" && decrits[1].population == 1000 && decrits[1].places == 1200,
             "the districts are read back from the description");
    verifier(avis_faux("Le quartier Nord est à l'étroit : ses 1 000 habitants attendent. Prévoyons 40 sous.", decrits).empty(),
             "a true opinion is kept");
    verifier(avis_faux("La ville est à l’étroit, avec ses 2000 âmes.", decrits).empty(), "the whole city counts");
    verifier(!avis_faux("Le quartier Port est à l'étroit.", decrits).empty(), "a false shortage is dropped");
    verifier(!avis_faux("La pollution menace la santé de 500 âmes.", decrits).empty(), "a debt taken for inhabitants is dropped");

    // Le tri des questions : elles doivent se comprendre seules.
    using atelier::question_utile;
    verifier(question_utile("Comment configurer un pare-feu avec nftables ?"), "a plain question is kept");
    verifier(question_utile("Corrige les fautes de ce texte : « Il as reçu un mail. »"), "a quoted text is kept");
    verifier(question_utile("Que dit la ligne [2026-01-02 10:00] Failed password ?"), "a log date is no placeholder");
    verifier(!question_utile("Corrige ce code Python : [code fourni]."), "a placeholder is dropped");
    verifier(!question_utile("Corrigez ce code HTML qui présente plusieurs failles."), "a missing code is dropped");
    verifier(!question_utile("int* arr = new int[size];"), "a line of code is dropped");
    verifier(!question_utile("PubkeyAuthentication yes"), "a line of settings is dropped");
    verifier(!question_utile("Explique chaque étape de ce code et propose mieux."), "a code left behind is dropped");
    verifier(!question_utile("Assistant : « La capitale du Japon est Kyoto. »"), "a line of dialogue is dropped");
    verifier(!question_utile(""), "an empty line is dropped");

    std::printf(echecs ? "%d checks failed\n" : "all checks passed\n", echecs);
    return echecs ? 1 : 0;
}
