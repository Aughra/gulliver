// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.
#ifndef GULLIVER_ATELIER_MEILLEUR_H_
#define GULLIVER_ATELIER_MEILLEUR_H_

#include <algorithm>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

/*
    Quel élève garder à la fin d'un entraînement (étape 11 du plan de décembre 2026, logs/plan-atelier.md).  Le
    dernier état n'est pas forcément le meilleur : on retient celui dont la perte de validation est la plus basse,
    parmi l'élève lui-même et les moyennes glissantes de ses poids.
*/
namespace atelier
{
    // Le meilleur candidat vu jusqu'ici.  candidat : 0 pour l'élève, 1 et plus pour ses moyennes ; -1 pour aucun.
    struct meilleur
    {
        double perte = std::numeric_limits<double>::infinity();
        long pas = 0;
        int candidat = -1;

        // Vrai si ce candidat passe devant.  Une perte qui n'est pas un nombre ne passe jamais : la comparaison
        // est écrite dans ce sens pour cela.
        bool proposer(double p, long au_pas, int qui)
        {
            if (!(p < perte)) return false;
            perte = p;
            pas = au_pas;
            candidat = qui;
            return true;
        }
    };

    // La part de l'ancienne moyenne au pas donné (à partir de 1) : elle monte vers le réglage, pour que l'élève
    // d'avant l'entraînement ne pèse pas longtemps dans la moyenne.
    inline float part_gardee(double reglage, long pas)
    {
        return static_cast<float>(std::min(reglage, (1.0 + static_cast<double>(pas)) / (10.0 + static_cast<double>(pas))));
    }

    // « 0.97,0.99 » : une moyenne par nombre, strictement entre 0 et 1.  Vide ou « 0 » : aucune.
    inline std::vector<double> lire_moyennes(const std::string& texte)
    {
        std::vector<double> r;
        if (texte.empty() || texte == "0") return r;
        size_t a = 0;
        while (a <= texte.size())
        {
            const size_t z = std::min(texte.find(',', a), texte.size());
            const std::string mot = texte.substr(a, z - a);
            size_t lu = 0;
            double v = 0;
            try { v = std::stod(mot, &lu); } catch (const std::exception&) { lu = 0; }
            if (lu == 0 || lu != mot.size() || !(v > 0 && v < 1))
                throw std::runtime_error("ATELIER_MOYENNE: \"" + mot + "\" is not a number between 0 and 1");
            r.push_back(v);
            a = z + 1;
        }
        return r;
    }
}

#endif
