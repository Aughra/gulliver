// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.
/*
    Des leçons tirées de sources (2026-12-24) : le maître ne répond plus de mémoire, où il invente, mais d'après des
    extraits de documents réels.  L'élève apprend ainsi ce que Gulliver lui demande dans un projet : lire les extraits
    joints à la question, y répondre fidèlement, et dire quand ils ne suffisent pas.  La demande a la forme exacte de
    celles de Gulliver (host/prompt.cpp) ; la recherche se fait par les mots, sans modèle.
*/

#ifndef GULLIVER_ATELIER_SOURCES_H_
#define GULLIVER_ATELIER_SOURCES_H_

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <memory>
#include <random>
#include <set>
#include <string>
#include <vector>

#include "../common/json.h"
#include "../host/prompt.h"
#include "../host/rag_engine.h"
#include "../host/spotlight.h"

namespace atelier
{
    // Ce que le maître lit en plus, et que la leçon ne garde pas.  La fin dépend de la demande : avec une seule consigne
    // pour les deux cas, il commençait par dire que la réponse manquait, puis la donnait.
    inline const char* const consigne_sources =
        "Consignes de rédaction. Réponds en français, d'après les extraits seulement : n'ajoute aucun fait, aucun chiffre, aucun "
        "nom qui n'y figure pas. Va droit au but, en 120 mots environ et jamais plus de 200, en phrases simples, sans emoji, "
        "sans titre et sans formule d'accueil ni de conclusion. ";
    inline const char* const consigne_sourcee =
        "Commence tout de suite par la réponse, sans parler des extraits. Un exemple demandé peut être imaginé, s'il illustre ce "
        "que disent les extraits. S'il manque une partie importante, dis laquelle dans une seule phrase, à la fin. Seulement si "
        "rien dans les extraits ne touche à la question, dis-le en une phrase et arrête-toi là.";
    inline const char* const consigne_absente =
        "Les extraits ne contiennent pas la réponse : dis-le en une phrase, puis dis en une phrase courte de quoi ils parlent, et "
        "arrête-toi là, sans énumération et sans répondre de mémoire.";

    struct source
    {
        std::string nom, texte;
    };

    struct bibliotheque
    {
        std::vector<std::string> noms;
        std::vector<gulliver::rag_passage> passages;
        std::unique_ptr<gulliver::rag_engine> moteur = gulliver::engine_for("lexical");

        void ajouter(const source& s)
        {
            const std::string doc = std::to_string(noms.size());
            long long n = 0;
            for (const gulliver::rag_piece& p : gulliver::rag_chunk(s.texte))
            {
                gulliver::rag_passage x;
                x.id = doc + ":" + std::to_string(n);
                x.doc = doc;
                x.name = s.nom;
                x.where = p.where;
                x.ordinal = n++;
                x.text = p.text;
                passages.push_back(std::move(x));
            }
            noms.push_back(s.nom);
        }

        std::vector<gulliver::rag_excerpt> chercher(const std::string& question, long long budget) const
        {
            gulliver::rag_search_options o;
            o.limit = 6;
            o.budget = budget;
            return moteur->search(passages, question, o);
        }
    };

    /*
        Le message système d'un projet de Gulliver dont les documents sont trop longs pour être lus en entier, bâti par
        Gulliver lui-même : une leçon ne peut pas s'écarter de ce que le service envoie.
    */
    inline std::string systeme_projet(const std::vector<std::string>& documents, const std::string& jour)
    {
        gulliver::json fichiers = gulliver::json::array();
        for (const std::string& d : documents)
        {
            const size_t point = d.rfind('.');
            gulliver::json f = gulliver::json::object();
            f["name"] = d;
            f["format"] = point == std::string::npos ? std::string("txt") : d.substr(point + 1);
            f["text"] = "";
            fichiers.push_back(f);
        }
        gulliver::json projet = gulliver::json::object(), discussion = gulliver::json::object();
        projet["name"] = "Documentation";
        projet["files"] = fichiers;
        discussion["knowledgeSearch"] = true;
        discussion["day"] = jour;
        return gulliver::system_prompt(discussion, projet, gulliver::json::object(), {}, nullptr, nullptr, jour);
    }

    /*
        Pourquoi une réponse ne peut pas devenir une leçon ; vide quand elle le peut.  Un nombre d'au moins deux chiffres qui
        n'est ni dans les extraits ni dans la question a été inventé (ou calculé, ce qu'on ne sait pas distinguer).
    */
    inline std::set<std::string> nombres(const std::string& s)
    {
        std::set<std::string> out;
        for (size_t i = 0; i < s.size();)
        {
            size_t f = i;
            while (f < s.size() && std::isdigit(static_cast<unsigned char>(s[f]))) ++f;
            if (f - i >= 2) out.insert(s.substr(i, f - i));
            i = std::max(f, i + 1);
        }
        return out;
    }

    inline bool avec_emoji(const std::string& s)
    {
        for (size_t i = 0; i + 2 < s.size(); ++i)
        {
            const unsigned char a = static_cast<unsigned char>(s[i]), b = static_cast<unsigned char>(s[i + 1]);
            if ((a == 0xF0 && b == 0x9F) || (a == 0xE2 && b >= 0x98 && b <= 0x9E)) return true;    // U+1F000…, U+2600…U+27BF
        }
        return false;
    }

    /*
        La réponse sans ses dernières phrases sur ce qui « manque » : le maître en ajoute une à près d'une réponse sur deux,
        le plus souvent sans raison, et l'élève en ferait un tic.  La première phrase n'est jamais retirée.
    */
    inline std::string sans_manque(std::string s)
    {
        const auto rogner = [&s] { while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back()))) s.pop_back(); };
        const std::string avant = s;
        for (bool coupee = true, une = false;; une = true)
        {
            rogner();
            size_t debut = 0;
            for (size_t i = 0; i + 1 < s.size(); ++i)
                if (s[i + 1] == '\n' || (s[i + 1] == ' ' && (s[i] == '.' || s[i] == '!' || s[i] == '?'))) debut = i + 2;
            const std::string derniere = s.substr(debut);
            coupee = debut > 0 && (derniere.rfind("Il manque ", 0) == 0
                                   || (derniere.rfind("Une partie ", 0) == 0 && derniere.find("manqu") != std::string::npos)
                                   || derniere.find("ne mentionne") != std::string::npos
                                   || derniere.find("les extraits") != std::string::npos);
            if (!coupee) return une ? s : avant;
            s.resize(debut);
        }
    }

    /*
        Les termes précis de la question que les extraits n'ont pas : sigle (« KV »), nom propre (« Sigma »), mot avec un
        chiffre (« Argon2 »).  Une réponse qui en parle sans le dire vient de la mémoire du maître : souvent, il brode.
        Les mots sont comparés entiers (« RAG » est dans « fragment »), sans la casse, pluriel admis.
    */
    inline std::vector<std::string> mots(const std::string& s, std::vector<bool>* debuts = nullptr)
    {
        std::vector<std::string> out;
        bool debut = true;
        for (size_t i = 0; i < s.size();)
        {
            const auto lettre = [&s](size_t k) {
                const unsigned char c = static_cast<unsigned char>(s[k]);
                return std::isalnum(c) || (c >= 0xC3 && c <= 0xC5) || (c >= 0x80 && c < 0xC0 && k > 0
                       && static_cast<unsigned char>(s[k - 1]) >= 0xC3 && static_cast<unsigned char>(s[k - 1]) <= 0xC5);
            };
            size_t f = i;
            while (f < s.size() && lettre(f)) ++f;
            if (f == i)
            {
                debut = debut || s[i] == '.' || s[i] == '!' || s[i] == '?' || s[i] == '\n' || s[i] == ':';
                ++i;
                continue;
            }
            out.push_back(s.substr(i, f - i));
            if (debuts) debuts->push_back(debut);
            debut = false;
            i = f;
        }
        return out;
    }

    inline std::string sans_casse(std::string s)
    {
        for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        if (s.size() > 2 && s.back() == 's') s.pop_back();
        return s;
    }

    inline std::vector<std::string> termes_absents(const std::string& demande)
    {
        const std::string borne = "</excerpts>";
        const size_t fin = demande.rfind(borne);
        if (fin == std::string::npos) return {};
        std::set<std::string> connus;
        for (const std::string& m : mots(demande.substr(0, fin))) connus.insert(sans_casse(m));
        std::vector<bool> debuts;
        const std::vector<std::string> question = mots(demande.substr(fin + borne.size()), &debuts);
        std::vector<std::string> out;
        for (size_t i = 0; i < question.size(); ++i)
        {
            const std::string& m = question[i];
            long hautes = 0, basses = 0, chiffres = 0;
            for (const char c : m)
            {
                hautes += c >= 'A' && c <= 'Z';
                basses += c >= 'a' && c <= 'z';
                chiffres += c >= '0' && c <= '9';
            }
            const bool nom = m.size() > 1 && m[0] >= 'A' && m[0] <= 'Z' && !debuts[i];
            if ((hautes >= 2 || (chiffres > 0 && hautes + basses > 0) || nom) && connus.count(sans_casse(m)) == 0) out.push_back(m);
        }
        return out;
    }

    // La réponse reconnaît-elle que ces termes manquent ?  Dans sa première phrase, ou dans une phrase qui en nomme un.
    inline bool avoue(const std::string& reponse, const std::vector<std::string>& termes)
    {
        bool premiere = true;
        for (size_t debut = 0; debut < reponse.size(); premiere = false)
        {
            size_t fin = debut;
            while (fin < reponse.size() && reponse[fin] != '\n'
                   && !((reponse[fin] == '.' || reponse[fin] == '!' || reponse[fin] == '?') && (fin + 1 == reponse.size() || std::isspace(static_cast<unsigned char>(reponse[fin + 1])))))
                ++fin;
            const std::string phrase = reponse.substr(debut, fin - debut);
            debut = fin + 1;
            bool dit = phrase.find("Il manque ") != std::string::npos;
            for (const char* mot : { "ne contien", "ne mention", "ne précis", "ne parl", "ne trait", "n'abord", "n’abord", "ne fourni",
                                     "ne répond", "ne donn", "n'expli", "n’expli", "ne décri", "ne permet", "ne compar", "ne propos",
                                     "ne figur", "n'y figur", "n’y figur", "pas mentionn", "pas précis", "pas abord", "pas décri" })
                dit = dit || phrase.find(mot) != std::string::npos;
            if (!dit) continue;
            if (premiere) return true;
            for (const std::string& m : mots(phrase))
                for (const std::string& t : termes)
                    if (sans_casse(m) == sans_casse(t)) return true;
        }
        return false;
    }

    inline std::string defaut(const std::string& reponse, const std::string& demande, bool finie, bool absente)
    {
        if (!finie) return "cut at the length limit";
        if (reponse.size() < 40) return "too short";
        if (avec_emoji(reponse)) return "emoji";
        if (reponse[0] == '#' || reponse.find("\n#") != std::string::npos) return "headings";
        const std::set<std::string> connus = nombres(demande);
        for (const std::string& n : nombres(reponse))
            if (connus.count(n) == 0) return "a number the excerpts do not hold";
        // Un refus tient en deux phrases : plus long, il se contredit ou il énumère.
        const size_t refus = std::min(reponse.find("extraits ne "), reponse.find("extraits n'"));
        if (refus < 40 && reponse.size() > 500) return "says that the answer is missing, then goes on";
        if (absente)
        {
            bool dit = false;
            for (const char* mot : { "ne contien", "ne mention", "ne précis", "ne parl", "ne trait", "n'abord", "n’abord", "ne fourni",
                                     "ne répond", "ne donn", "n'expli", "n’expli", "ne décri", "ne permet", "ne compar", "ne propos" })
                dit = dit || reponse.find(mot) != std::string::npos;
            if (!dit) return "does not say that the answer is missing";
        }
        else if (const std::vector<std::string> termes = termes_absents(demande); !termes.empty() && !avoue(reponse, termes))
            return "speaks of a term the excerpts do not hold";
        return std::string();
    }

    /*
        La demande au maître pour une question.  absente : les extraits viennent d'une autre question, et la réponse
        attendue est de le dire.  Le projet compte les documents des extraits et quelques autres, tirés au sort, dans un ordre
        quelconque.  Rend un objet nul quand rien n'a été trouvé.
    */
    inline gulliver::json demande_sourcee(const bibliotheque& b, const std::string& question, const std::string& cherchee,
                                          std::mt19937& r, long long budget)
    {
        const bool absente = cherchee != question;
        const std::vector<gulliver::rag_excerpt> trouves = b.chercher(cherchee, budget);
        if (trouves.empty()) return gulliver::json();
        std::vector<gulliver::block_excerpt> extraits;
        std::vector<std::string> documents;
        const auto joindre = [&documents](const std::string& nom) {
            if (std::find(documents.begin(), documents.end(), nom) == documents.end()) documents.push_back(nom);
        };
        for (const gulliver::rag_excerpt& e : trouves)
        {
            gulliver::block_excerpt x;
            x.name = e.name;
            x.where = e.where;
            x.text = e.text;
            extraits.push_back(x);
            joindre(e.name);
        }
        for (unsigned n = r() % 4; n > 0; --n) joindre(b.noms[r() % b.noms.size()]);
        for (size_t i = documents.size() - 1; i > 0; --i) std::swap(documents[i], documents[r() % (i + 1)]);
        char jour[16];
        std::snprintf(jour, sizeof jour, "2027-%02u-%02u", static_cast<unsigned>(1 + r() % 12), static_cast<unsigned>(1 + r() % 28));
        const std::string systeme = systeme_projet(documents, jour);
        gulliver::json j = gulliver::json::object();
        j["genre"] = absente ? "absente" : "sourcee";
        j["question"] = question;
        j["system"] = systeme + "\n\n" + consigne_sources + (absente ? consigne_absente : consigne_sourcee);
        j["system_lecon"] = systeme;
        j["user"] = gulliver::excerpts_block(extraits) + "\n\n" + question;
        return j;
    }
}

#endif // GULLIVER_ATELIER_SOURCES_H_
