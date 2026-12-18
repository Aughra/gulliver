// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.
#ifndef GULLIVER_ATELIER_LECONS_H_
#define GULLIVER_ATELIER_LECONS_H_

#include <cstdint>
#include <istream>
#include <ostream>
#include <vector>

/*
    Le format des leçons de l'atelier, partagé par le maître (qui les écrit) et par l'élève (qui les apprend).

    Une leçon par question, ajoutée à la suite dans le fichier (une génération interrompue reprend où elle s'est
    arrêtée).  Deux sortes de leçons cohabitent dans un même fichier, reconnues leçon par leçon au bit de poids
    fort de la longueur du prompt :

        uint32 np        longueur du prompt ; le bit 0x80000000 à 1 annonce une leçon avec les distributions
        uint32 nr        longueur de la réponse
        uint32 k         (leçons avec distributions seulement) nombre de tokens gardés à chaque position
        int32  [np + nr] les tokens du prompt puis ceux de la réponse
        int32  [k * nr]  (distributions) les k meilleurs tokens du maître à chaque position de la réponse
        float  [k * nr]  (distributions) leurs probabilités, sur tout le vocabulaire, non renormalisées

    La distribution d'indice j est celle qui a choisi le token j de la réponse : l'élève la compare à la sienne à
    la position np + j - 1, celle qui prédit ce token.  Les probabilités ne sont pas renormalisées, pour que
    l'élève sache quelle masse les k tokens gardés représentent (le reste du vocabulaire est ignoré).
*/
namespace atelier
{
    const uint32_t lecon_distributions = 0x80000000u;

    struct lecon
    {
        std::vector<int> tokens;      // le prompt puis la réponse
        long prompt = 0;              // longueur du prompt : la réponse commence là
        long k = 0;                   // 0 quand la leçon ne porte pas de distributions
        std::vector<int> dist_tok;    // k par token de la réponse
        std::vector<float> dist_p;
    };

    // Lit la leçon suivante ; faux à la fin du fichier ou sur une leçon tronquée.
    inline bool lire_lecon(std::istream& in, lecon& l)
    {
        uint32_t np = 0, nr = 0;
        if (!in.read(reinterpret_cast<char*>(&np), 4) || !in.read(reinterpret_cast<char*>(&nr), 4)) return false;
        const bool avec = (np & lecon_distributions) != 0;
        np &= ~lecon_distributions;
        uint32_t k = 0;
        if (avec && !in.read(reinterpret_cast<char*>(&k), 4)) return false;
        l.tokens.resize(static_cast<size_t>(np) + nr);
        l.prompt = static_cast<long>(np);
        l.k = static_cast<long>(k);
        l.dist_tok.clear();
        l.dist_p.clear();
        if (np + nr > 0 && !in.read(reinterpret_cast<char*>(l.tokens.data()),
                                    static_cast<std::streamsize>(4 * (static_cast<size_t>(np) + nr))))
            return false;
        if (avec && k > 0 && nr > 0)
        {
            const size_t n = static_cast<size_t>(k) * nr;
            l.dist_tok.resize(n);
            l.dist_p.resize(n);
            if (!in.read(reinterpret_cast<char*>(l.dist_tok.data()), static_cast<std::streamsize>(4 * n))) return false;
            if (!in.read(reinterpret_cast<char*>(l.dist_p.data()), static_cast<std::streamsize>(4 * n))) return false;
        }
        return true;
    }

    inline void ecrire_lecon(std::ostream& out, const lecon& l)
    {
        const uint32_t np0 = static_cast<uint32_t>(l.prompt);
        const uint32_t nr = static_cast<uint32_t>(static_cast<long>(l.tokens.size()) - l.prompt);
        const bool avec = l.k > 0 && !l.dist_tok.empty();
        const uint32_t np = avec ? (np0 | lecon_distributions) : np0;
        out.write(reinterpret_cast<const char*>(&np), 4);
        out.write(reinterpret_cast<const char*>(&nr), 4);
        if (avec)
        {
            const uint32_t k = static_cast<uint32_t>(l.k);
            out.write(reinterpret_cast<const char*>(&k), 4);
        }
        out.write(reinterpret_cast<const char*>(l.tokens.data()),
                  static_cast<std::streamsize>(4 * l.tokens.size()));
        if (avec)
        {
            out.write(reinterpret_cast<const char*>(l.dist_tok.data()),
                      static_cast<std::streamsize>(4 * l.dist_tok.size()));
            out.write(reinterpret_cast<const char*>(l.dist_p.data()),
                      static_cast<std::streamsize>(4 * l.dist_p.size()));
        }
    }
}

#endif
