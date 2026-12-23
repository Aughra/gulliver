// Copyright (C) 2026  papy cyber
#pragma once

/*
    LoRA par projection (étape 12a, logs/plan-lora.md) : la base reste gelée, et chaque matrice W (n lignes, m
    colonnes) reçoit une correction s·B·A, avec B (n × r) et A (r × m) très étroites.  Le calcul de l'atelier n'en
    sait rien : on lui donne les poids effectifs W0 + s·B·A, et on projette le gradient complet G qu'il rend,

        dB = s·G·Aᵀ        dA = s·Bᵀ·G

    ce qui est exactement le gradient de LoRA.  La mémoire reste celle d'un gradient complet : cette version juge
    la version directe (12b), elle ne la remplace pas.
*/

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <random>
#include <stdexcept>
#include <vector>

namespace atelier
{
    // Une matrice corrigée : sa place dans le tableau des poids, sa forme, et la place de B puis de A.
    struct matrice_lora
    {
        size_t off = 0;
        long n = 0, m = 0;
        size_t b = 0, a = 0;
    };

    template <typename R>
    struct lora
    {
        long r = 0;
        R s = 0;
        std::vector<matrice_lora> mats;
        std::vector<R> p;   // les nombres entraînés, B et A de chaque matrice à la suite
        std::vector<R> g;   // leur gradient, rangé pareil

        void ajouter(size_t off, long n, long m) { mats.push_back({ off, n, m, 0, 0 }); }

        // B à zéro : au départ, le modèle corrigé est exactement la base.
        void preparer(long rang, double alpha, unsigned graine)
        {
            if (rang < 1) throw std::runtime_error("atelier_eleve: the LoRA rank must be at least 1");
            r = rang;
            s = static_cast<R>(alpha / static_cast<double>(rang));
            size_t at = 0;
            for (matrice_lora& x : mats)
            {
                if (rang > std::min(x.n, x.m))
                    throw std::runtime_error("atelier_eleve: the LoRA rank is larger than a matrix it corrects");
                x.b = at; at += static_cast<size_t>(x.n * r);
                x.a = at; at += static_cast<size_t>(r * x.m);
            }
            p.assign(at, R(0));
            g.assign(at, R(0));
            std::mt19937 rng(graine);
            for (const matrice_lora& x : mats)
            {
                const double borne = 1.0 / std::sqrt(static_cast<double>(x.m));
                std::uniform_real_distribution<double> u(-borne, borne);
                for (size_t i = 0; i < static_cast<size_t>(r * x.m); ++i) p[x.a + i] = static_cast<R>(u(rng));
            }
        }

        // W = base + s·B·A pour une matrice ; sans base, W la contient déjà.  mm : le produit de matrices de l'atelier.
        template <typename Mm>
        void appliquer_une(const matrice_lora& x, const R* base, R* W, Mm&& mm) const
        {
            if (base) std::copy(base, base + static_cast<size_t>(x.n * x.m), W);
            if (r > 0) mm(false, false, x.n, x.m, r, s, p.data() + x.b, r, p.data() + x.a, x.m, R(1), W, x.m);
        }

        // Le gradient complet G d'une matrice, ramené sur B et A ; beta à 1 l'ajoute à ce qui s'y trouve.
        template <typename Mm>
        void projeter_une(const matrice_lora& x, const R* G, R beta, Mm&& mm)
        {
            mm(false, true, x.n, r, x.m, s, G, x.m, p.data() + x.a, x.m, beta, g.data() + x.b, r);
            mm(true, false, r, x.m, x.n, s, p.data() + x.b, r, G, x.m, beta, g.data() + x.a, x.m);
        }

        template <typename Mm>
        void appliquer(const R* base, R* w, Mm&& mm) const
        {
            for (const matrice_lora& x : mats) appliquer_une(x, base + x.off, w + x.off, mm);
        }

        template <typename Mm>
        void projeter(const R* d, Mm&& mm)
        {
            for (const matrice_lora& x : mats) projeter_une(x, d + x.off, R(0), mm);
        }
    };
}
