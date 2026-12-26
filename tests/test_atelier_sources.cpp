// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.
/*
    Les leçons tirées de sources (atelier/sources.h) : la demande porte les extraits du bon document et le message système
    de Gulliver, la même graine donne la même demande, et le tri écarte les réponses qu'un élève ne doit pas apprendre.
*/
#include <cstdio>
#include <string>

#include "../atelier/sources.h"

using namespace atelier;

namespace
{
    int echecs = 0;

    void verifier(bool ok, const std::string& quoi)
    {
        if (ok) return;
        std::printf("FAIL: %s\n", quoi.c_str());
        ++echecs;
    }

    bool contient(const std::string& s, const std::string& x) { return s.find(x) != std::string::npos; }
}

int main()
{
    bibliotheque b;
    b.ajouter({ "argon2.txt", "Argon2 est une fonction de dérivation de clé. Elle a gagné un concours de hachage des mots de passe en 2015." });
    b.ajouter({ "digue.md", "La digue protège le quartier du port contre les crues. Son entretien revient à la commune." });
    b.ajouter({ "budget.pdf", "La section de fonctionnement du budget municipal paie les salaires des agents." });
    const std::string q1 = "Quel concours Argon2 a-t-il gagné ?", q2 = "Qui entretient la digue du port ?";

    std::mt19937 r(7), meme(7);
    const gulliver::json j = demande_sourcee(b, q1, q1, r, 4000);
    verifier(j.is_object() && j["genre"].str() == "sourcee", "a question about a document gets a request");
    const std::string user = j["user"].str(), lecon = j["system_lecon"].str(), maitre = j["system"].str();
    verifier(contient(user, "<excerpt document=\"argon2.txt\"") && contient(user, "en 2015"), "the excerpt comes from the right document");
    verifier(user.size() > q1.size() && user.compare(user.size() - q1.size(), q1.size(), q1) == 0, "the question ends the message");
    verifier(contient(lecon, "argon2.txt (txt)") && contient(lecon, gulliver::data_rule) && contient(lecon, "Current date: 2027-"),
             "the system message is Gulliver's");
    verifier(!contient(lecon, "Consignes de rédaction"), "the lesson does not hold the master's instructions");
    verifier(maitre == lecon + "\n\n" + consigne_sources + consigne_sourcee, "the master gets its instructions");
    verifier(demande_sourcee(b, q1, q1, meme, 4000).dump() == j.dump(), "the same seed gives the same request");

    const gulliver::json k = demande_sourcee(b, q1, q2, r, 4000);
    verifier(k["genre"].str() == "absente" && contient(k["user"].str(), "digue.md") && !contient(k["user"].str(), "en 2015"),
             "a question can get the excerpts of another");
    verifier(contient(k["system"].str(), consigne_absente) && !contient(k["system"].str(), consigne_sourcee),
             "the master is told that the answer is missing");
    verifier(!demande_sourcee(b, "zzz", "zzz", r, 4000).is_object(), "nothing found, no request");

    const std::string bonne = "Argon2 a gagné en 2015 un concours de hachage des mots de passe.";
    verifier(defaut(bonne, user, true, false).empty(), "a faithful answer is kept");
    verifier(!defaut(bonne, user, false, false).empty(), "a cut answer is dropped");
    verifier(!defaut("Argon2 a gagné en 2013 un concours de hachage des mots de passe.", user, true, false).empty(), "an invented number is dropped");
    verifier(!defaut(bonne + " \xF0\x9F\x94\x90", user, true, false).empty(), "an emoji is dropped");
    verifier(!defaut("## Argon2\n" + bonne, user, true, false).empty(), "a heading is dropped");
    verifier(!defaut(bonne, user, true, true).empty(), "an answer that hides that the excerpts lack it is dropped");
    verifier(defaut("Les extraits ne mentionnent pas ce concours ; ils parlent de la digue.", user, true, true).empty(),
             "an answer that says so is kept");
    std::string longue = "Les extraits ne contiennent pas la réponse.";
    while (longue.size() <= 500) longue += " " + bonne;
    verifier(!defaut(longue, user, true, false).empty(), "an answer that denies then answers is dropped");
    verifier(defaut(longue.substr(longue.find("Argon2")) + " Les extraits ne donnent pas son auteur.", user, true, false).empty(),
             "a gap told at the end is kept");
    verifier(sans_manque(bonne + "  \n\nIl manque une partie importante : son auteur.") == bonne, "a gap told at the end is cut");
    verifier(sans_manque(bonne + " Une partie manquante est son auteur. Il manque aussi sa date.") == bonne, "two gaps are cut");
    verifier(sans_manque(bonne + " Il sert encore.") == bonne + " Il sert encore.", "an ordinary last sentence stays");
    verifier(sans_manque("Il manque son auteur.") == "Il manque son auteur.", "the only sentence stays");
    const std::string rag = "<excerpts>Un fragment du modèle LLM.</excerpts>\n\nComment le RAG aide-t-il les LLMs ?";
    verifier(termes_absents(rag) == std::vector<std::string>{ "RAG" }, "whole words are compared, plurals allowed");
    verifier(termes_absents("<excerpts>rien</excerpts>\n\nComment faire ? Quand agir ?").empty(), "a capital that opens a sentence is no name");
    verifier(!defaut("Le RAG cherche des passages dans les documents avant de répondre.", rag, true, false).empty(), "an answer from memory is dropped");
    verifier(!defaut("Le modèle cherche des passages avant de répondre. Il manque des exemples.", rag, true, false).empty(), "a vague gap is not enough");
    verifier(defaut("Le modèle LLM est cité par un fragment. Il manque une définition du RAG.", rag, true, false).empty(), "a gap that names the term is kept");
    verifier(defaut("Les extraits ne parlent pas de cette technique, mais d'un modèle.", rag, true, false).empty(), "a gap told first is kept");
    if (echecs == 0) std::printf("all checks passed\n");
    return echecs == 0 ? 0 : 1;
}
