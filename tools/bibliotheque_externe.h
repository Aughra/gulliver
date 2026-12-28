// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.
#ifndef GULLIVER_TOOLS_BIBLIOTHEQUE_EXTERNE_H_
#define GULLIVER_TOOLS_BIBLIOTHEQUE_EXTERNE_H_

/*
    Ce que le programme bibliotheque_externe fait sans réseau ni base, pour que son test le vérifie : lire les réglages de
    Robby, nommer un mail, lire une ligne de sa base, et choisir ce qui se retire.
*/

#include <algorithm>
#include <cctype>
#include <map>
#include <string>
#include <vector>

#include "../common/json.h"
#include "../host/content_guard.h"
#include "../host/external_library.h"

namespace gulliver::externe
{
    // Les réglages d'un fichier « NOM=valeur » (robby.env) dont le nom commence par prefix ; guillemets retirés.
    inline std::map<std::string, std::string> read_env(const std::string& text, const std::string& prefix)
    {
        std::map<std::string, std::string> out;
        for (size_t a = 0; a < text.size();)
        {
            const size_t b = std::min(text.find('\n', a), text.size());
            std::string line = text.substr(a, b - a);
            a = b + 1;
            while (!line.empty() && std::isspace(static_cast<unsigned char>(line.back()))) line.pop_back();
            const size_t eq = line.find('=');
            if (eq == std::string::npos || line.compare(0, prefix.size(), prefix) != 0) continue;
            std::string v = line.substr(eq + 1);
            if (v.size() >= 2 && (v[0] == '"' || v[0] == '\'') && v.back() == v[0]) v = v.substr(1, v.size() - 2);
            out[line.substr(0, eq)] = v;
        }
        return out;
    }

    // « Wed, 09 Sep 2026 10:12:00 +0200 » : « 9 septembre 2026 » ; vide si la date ne se lit pas.
    inline std::string french_date(const std::string& mail_date)
    {
        static const char* const en[] = { "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" };
        static const char* const fr[] = { "janvier", "février", "mars", "avril", "mai", "juin", "juillet", "août", "septembre",
                                          "octobre", "novembre", "décembre" };
        std::vector<std::string> words;
        for (size_t i = 0; i < mail_date.size();)
        {
            size_t f = i;
            while (f < mail_date.size() && std::isalnum(static_cast<unsigned char>(mail_date[f]))) ++f;
            if (f > i) words.push_back(mail_date.substr(i, f - i));
            i = f + 1;
        }
        for (size_t w = 1; w + 1 < words.size(); ++w)
            for (int m = 0; m < 12; ++m)
                if (words[w] == en[m] && words[w - 1].size() <= 2 && std::isdigit(static_cast<unsigned char>(words[w - 1][0]))
                    && words[w + 1].size() == 4)
                    return std::to_string(std::stoi(words[w - 1])) + " " + fr[m] + " " + words[w + 1];
        return std::string();
    }

    // Le nom de l'expéditeur, sans son adresse quand il en a un.
    inline std::string sender(std::string from)
    {
        const size_t lt = from.find('<');
        if (lt != std::string::npos && from.find_first_not_of(" \"") < lt) from.resize(lt);
        const auto edge = [](char c) { return c == ' ' || c == '"' || c == '<' || c == '>'; };
        while (!from.empty() && edge(from.back())) from.pop_back();
        while (!from.empty() && edge(from.front())) from.erase(from.begin());
        return from;
    }

    // Une ligne de la base de Robby : un passage d'un mail ou d'un article.
    inline external_passage robby_passage(const json& j)
    {
        external_passage p;
        const bool mail = j["type"].str() == "imap";
        p.source = mail ? "mails" : "articles";
        p.key = j["cle"].str();
        p.doc = j["document"].str();
        p.ordinal = j["ordre"].as_int();
        const std::string title = j["titre"].str(), from = mail ? sender(j["de"].str()) : j["flux"].str(),
                          date = french_date(j["date"].str());
        p.name = (mail ? "Mail « " : "Article « ") + (title.empty() ? std::string("sans titre") : title) + " »"
            + (from.empty() ? "" : (mail ? " de " : ", ") + from) + (date.empty() ? "" : ", " + date);
        p.hash = j["empreinte"].str() + ":" + p.name;
        p.text = j["texte"].str();
        return p;
    }

    /*
        Le contrôle d'entrée (content_guard.h).  Un mail ou un article est écrit par n'importe qui : avec un signe de
        consignes cachées, il est gardé sans être cherché.  Un référentiel choisi par l'humain peut citer une attaque.
    */
    inline void check(external_passage& p)
    {
        guard_report r;
        guard_report name;
        p.text = guard_document(p.text, r);
        p.name = guard_document(p.name, name);
        p.flagged = p.source != "tortuetech" && (!r.signs.empty() || !name.signs.empty());
    }

    inline bool blank(const std::string& s) { return s.find_first_not_of(" \t\r\n") == std::string::npos; }

    // Ce qui était là et n'y est plus.  Une lecture qui aurait perdu plus de la moitié d'une source est crue ratée.
    inline bool gone(const std::map<std::string, std::string>& before, const std::map<std::string, std::string>& now,
        std::vector<std::string>& keys)
    {
        keys.clear();
        for (const auto& [k, h] : before)
            if (!now.count(k)) keys.push_back(k);
        if (keys.size() * 2 <= before.size()) return true;
        keys.clear();
        return false;
    }
}

#endif // GULLIVER_TOOLS_BIBLIOTHEQUE_EXTERNE_H_
