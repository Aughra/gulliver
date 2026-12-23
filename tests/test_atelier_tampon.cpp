// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.
/*
    Les tampons de l'atelier (chantier X9, étape 2) : un tableau de flottants dont la mémoire vient du GPU et que le
    processeur lit et écrit sans copie.  Le test éprouve les deux chemins — celui du GPU et le repli en mémoire
    ordinaire — selon ATELIER_GPU, que le script de test met à 0 pour une seconde exécution : la variable n'est lue
    qu'une fois par programme.

    Le contrôle qui compte est le dernier : un produit de matrices calculé par le GPU dans la mémoire du tampon,
    comparé au même produit calculé par le processeur.  Les autres prouveraient seulement que le tampon est un
    tableau ; celui-là prouve qu'il est un opérande des noyaux Metal, ce qui est toute sa raison d'être.
*/
#define ACCELERATE_NEW_LAPACK
#include <Accelerate/Accelerate.h>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <utility>
#include <vector>

#include "../atelier/meilleur.h"
#include "../atelier/tampon.h"

using namespace gulliver;

namespace
{
    int echecs = 0;

    void verifier(bool ok, const char* quoi)
    {
        if (ok) return;
        std::printf("FAIL: %s\n", quoi);
        ++echecs;
    }

    void test_vide()
    {
        atelier::tampon<float> t;
        verifier(t.size() == 0, "an empty buffer has size zero");
        verifier(t.empty(), "an empty buffer is empty");
        verifier(t.data() == nullptr, "an empty buffer holds no pointer");
        verifier(t.begin() == t.end(), "an empty buffer's range is empty");
        verifier(!t.sur_gpu(), "an empty buffer is not on the gpu");
        verifier(t.vue().buffer == nullptr, "an empty buffer gives no view");
        t.assign(0, 1.0f);
        verifier(t.size() == 0 && t.data() == nullptr, "assigning zero elements leaves the buffer empty");
    }

    // Le meilleur élève et la moyenne des poids (étape 11) : ni l'un ni l'autre ne demande un entraînement.
    void test_meilleur()
    {
        atelier::meilleur m;
        verifier(m.candidat == -1, "no candidate is kept before the first one");
        verifier(!m.proposer(std::nan(""), 50, 0) && m.candidat == -1, "a loss that is not a number is never kept");
        verifier(m.proposer(1.5, 50, 0), "the first loss is kept");
        verifier(m.proposer(1.4, 50, 1) && m.candidat == 1 && m.pas == 50, "a lower loss takes the lead");
        verifier(!m.proposer(1.4, 100, 0) && m.pas == 50, "an equal loss leaves the first one in place");
        verifier(!m.proposer(1.6, 150, 0) && m.perte == 1.4, "a student that gets worse does not replace the best");
        verifier(!m.proposer(std::nan(""), 200, 0) && m.perte == 1.4, "a diverged student does not replace the best");

        verifier(std::fabs(atelier::part_gardee(0.99, 1) - 2.0f / 11.0f) < 1e-6f, "the average starts close to the student");
        verifier(atelier::part_gardee(0.97, 100000) == 0.97f, "the average ends at its setting");
        float moy = 5.0f;
        for (long pas = 1; pas <= 400; ++pas)
        {
            const float g = atelier::part_gardee(0.97, pas);
            moy = g * moy + (1 - g) * 2.0f;
        }
        verifier(std::fabs(moy - 2.0f) < 1e-4f, "the average of a constant is that constant");

        verifier(atelier::lire_moyennes("").empty() && atelier::lire_moyennes("0").empty(), "no average by default");
        const std::vector<double> deux = atelier::lire_moyennes("0.97,0.99");
        verifier(deux.size() == 2 && deux[0] == 0.97 && deux[1] == 0.99, "two averages are read");
        for (const char* faux : { "1", "-0.5", "0.9,", "0.9x", "nan", "beaucoup" })
        {
            bool refuse = false;
            try { atelier::lire_moyennes(faux); } catch (const std::exception&) { refuse = true; }
            verifier(refuse, faux);
        }
    }

    void test_valeurs()
    {
        atelier::tampon<float> t;
        const size_t n = 10007;   // non ronde exprès : une taille arrondie cacherait une erreur de bord
        t.assign(n, 0.0f);
        verifier(t.size() == n, "assign sets the size");
        verifier(t.data() != nullptr, "assign gives a pointer");
        bool zeros = true;
        for (size_t i = 0; i < n; ++i) zeros = zeros && t[i] == 0.0f;
        verifier(zeros, "assign(n, 0) gives n zeros");

        t.assign(n, 3.5f);
        bool pleins = true;
        for (float v : t) pleins = pleins && v == 3.5f;
        verifier(pleins, "assign(n, v) gives n copies of v");
        verifier(static_cast<size_t>(t.end() - t.begin()) == n, "the range covers the whole buffer");

        for (size_t i = 0; i < n; ++i) t[i] = static_cast<float>(i);
        bool relus = true;
        for (size_t i = 0; i < n; ++i) relus = relus && t.data()[i] == static_cast<float>(i);
        verifier(relus, "what operator[] writes, data() reads back");
    }

    // Le déplacement vole la mémoire sans la réallouer : les valeurs et la vue du GPU survivent, et la source est
    // vide.  C'est ce qui permet à charger() de renvoyer ses poids par valeur.
    void test_deplacement()
    {
        atelier::tampon<float> a;
        a.assign(1024, 0.0f);
        for (size_t i = 0; i < 1024; ++i) a[i] = static_cast<float>(i) * 0.25f;
        const float* avant = a.data();
        const bool gpu = a.sur_gpu();
        const metal_buffer* b_avant = a.vue().buffer;

        atelier::tampon<float> b(std::move(a));
        verifier(a.size() == 0 && a.data() == nullptr, "a moved-from buffer is empty");
        verifier(b.size() == 1024, "the moved buffer keeps its size");
        verifier(b.data() == avant, "the moved buffer keeps its memory");
        verifier(b[7] == 1.75f, "the moved buffer keeps its values");
        verifier(b.sur_gpu() == gpu, "the moved buffer keeps its origin");
        verifier(b.vue().buffer == b_avant, "the moved buffer keeps its view's address");

        atelier::tampon<float> c;
        c.assign(4, 1.0f);
        c = std::move(b);
        verifier(b.size() == 0, "a move-assigned-from buffer is empty");
        verifier(c.size() == 1024 && c[7] == 1.75f, "move assignment keeps size and values");
    }

    /*
        dimensionner() réemploie la mémoire tant qu'elle suffit, et c'est ce qui permet à l'atelier de garder ses
        tableaux d'une leçon à l'autre sans demander une allocation par leçon.  Le contrôle qui compte est que la
        mémoire ne bouge pas quand la taille redescend : si elle bougeait, les vues du GPU fabriquées avant
        pendraient.
    */
    void test_dimensionner()
    {
        atelier::tampon<float> t;
        t.dimensionner(1000);
        verifier(t.size() == 1000 && t.capacite() >= 1000, "dimensionner sets the size");
        for (size_t i = 0; i < 1000; ++i) t[i] = 1.0f;
        const float* adresse = t.data();
        const size_t cap = t.capacite();

        t.dimensionner(400);
        verifier(t.size() == 400, "a smaller size is taken");
        verifier(t.data() == adresse && t.capacite() == cap, "shrinking keeps the memory and the capacity");
        t.dimensionner(1000);
        verifier(t.data() == adresse, "growing back within the capacity keeps the memory");
        verifier(t[999] == 1.0f, "within the capacity, the values are left alone");

        t.dimensionner(4000);
        verifier(t.size() == 4000 && t.capacite() >= 4000, "growing past the capacity takes more memory");
        // assign remplit, même sur une mémoire déjà obtenue.
        t.assign(4000, 2.0f);
        bool pleins = true;
        for (float v : t) pleins = pleins && v == 2.0f;
        verifier(pleins, "assign fills memory it did not just take");
    }

    /*
        La forme du gradient des embeddings : un résultat à beaucoup de lignes (le vocabulaire), obtenu avec
        l'opérande de gauche transposé.  MPS reçoit ici une dimension bien plus grande que tout ce que le moteur
        lui donne, et un refus doit se découvrir en une seconde de test plutôt qu'au bout d'un entraînement.  On
        l'éprouve sur la vraie largeur de vocabulaire (100 352) mais sur peu de colonnes, pour que le test reste
        léger : 25 Mo au lieu de 411.
    */
    void test_grande_dimension()
    {
        metal_device* gpu = atelier::gpu_atelier();
        if (!gpu) return;
        const unsigned V = 100352, D = 64, K = 8;
        atelier::tampon<float> Z, S, G;
        Z.assign(static_cast<size_t>(K) * V, 0.0f);   // K x V, transposé par le produit
        S.assign(static_cast<size_t>(K) * D, 0.0f);
        G.assign(static_cast<size_t>(V) * D, 0.0f);
        if (!Z.sur_gpu() || !G.sur_gpu()) { std::printf("  (the gpu refused a %u x %u buffer)\n", V, D); return; }
        std::mt19937 rng(23);
        std::uniform_real_distribution<float> u(-0.5f, 0.5f);
        for (size_t i = 0; i < Z.size(); ++i) Z[i] = u(rng);
        for (size_t i = 0; i < S.size(); ++i) S[i] = u(rng);

        auto cmd = gpu->begin();
        // G (V x D) = Z (K x V) transposé . S (K x D), les deux opérandes dans leur disposition mémoire.
        cmd->gemm(Z.vue(), V, K, V, S.vue(), D, D, G.vue(), D, 1.0f, 0.0f, true, false);
        cmd->finish();

        // Trois lignes tirées au hasard suffisent : une erreur de pas ou de transposition les fausserait toutes.
        double pire = 0, echelle = 0;
        for (unsigned n : { 0u, V / 2, V - 1 })
            for (unsigned j = 0; j < D; ++j)
            {
                double s = 0;
                for (unsigned k = 0; k < K; ++k) s += static_cast<double>(Z[k * V + n]) * S[k * D + j];
                pire = std::max(pire, std::fabs(static_cast<double>(G[n * D + j]) - s));
                echelle = std::max(echelle, std::fabs(s));
            }
        const double ecart = echelle > 0 ? pire / echelle : 1.0;
        std::printf("  gpu gemm with a %u-row result: relative error %.2e (scale %.3f)\n", V, ecart, echelle);
        verifier(echelle > 0.01, "the embedding-gradient reference is not zero");
        verifier(ecart <= 1e-5, "the gpu accepts a result with as many rows as the vocabulary");
    }

    /*
        Le produit de matrices du GPU, lu et écrit dans la mémoire de trois tampons, comparé au BLAS du processeur.
        Dimensions non rondes, pas décalés mais alignés sur 16 octets (comme test_metal), et un décalage d'un bloc
        de lignes dans le tampon du résultat : vue(i) doit donner le bon endroit, et MPS n'accepte pas n'importe
        quel décalage.
    */
    void test_vue_gemm()
    {
        metal_device* gpu = atelier::gpu_atelier();
        if (!gpu)
        {
            std::printf("  (no gpu: the view test is skipped, the fallback path is what we are checking)\n");
            return;
        }
        const unsigned M = 37, N = 53, K = 91;
        const unsigned ka = (K + 4u) & ~3u, kb = (K + 4u) & ~3u, nc = (N + 4u) & ~3u;
        const unsigned saut = 4 * nc;   // le résultat commence quatre lignes plus loin dans son tampon
        atelier::tampon<float> A, B, C;
        A.assign(static_cast<size_t>(M) * ka, 0.0f);
        B.assign(static_cast<size_t>(N) * kb, 0.0f);
        C.assign(static_cast<size_t>(M + 4) * nc, 0.0f);
        verifier(A.sur_gpu() && B.sur_gpu() && C.sur_gpu(), "the gpu gives its memory to the buffers");
        if (!A.sur_gpu()) return;

        std::mt19937 rng(11);
        std::uniform_real_distribution<float> u(-0.5f, 0.5f);
        for (unsigned r = 0; r < M; ++r) for (unsigned k = 0; k < K; ++k) A[r * ka + k] = u(rng);
        for (unsigned n = 0; n < N; ++n) for (unsigned k = 0; k < K; ++k) B[n * kb + k] = u(rng);

        auto cmd = gpu->begin();
        cmd->gemm(A.vue(), M, K, ka, B.vue(), N, kb, C.vue(saut), nc, 1.0f, 0.0f);
        cmd->finish();

        std::vector<float> ref(static_cast<size_t>(M) * nc, 0.0f);
        cblas_sgemm(CblasRowMajor, CblasNoTrans, CblasTrans, static_cast<int>(M), static_cast<int>(N),
                    static_cast<int>(K), 1.0f, A.data(), static_cast<int>(ka), B.data(), static_cast<int>(kb), 0.0f,
                    ref.data(), static_cast<int>(nc));
        double pire = 0, echelle = 0;
        for (unsigned r = 0; r < M; ++r)
            for (unsigned n = 0; n < N; ++n)
            {
                const double g = C[saut + r * nc + n], c = ref[r * nc + n];
                pire = std::max(pire, std::fabs(g - c));
                echelle = std::max(echelle, std::fabs(c));
            }
        const double ecart = echelle > 0 ? pire / echelle : 1.0;
        std::printf("  gpu gemm in buffer memory: relative error %.2e (scale %.3f)\n", ecart, echelle);
        verifier(echelle > 0.01, "the reference product is not zero");
        verifier(ecart <= 1e-5, "the gpu product read from buffer memory matches the cpu");
        // Les quatre lignes sautées ne doivent pas avoir été touchées.
        bool intactes = true;
        for (unsigned i = 0; i < saut; ++i) intactes = intactes && C[i] == 0.0f;
        verifier(intactes, "the product writes nothing before the view's offset");
    }

    /*
        Les deux descripteurs de lot dont le portage de l'attention dépend (chantier X9, pas 1, étape 2), et que le
        banc du pas 0 n'a **pas** mesurés : il rangeait les têtes côte à côte, alors que le vrai code les entrelace.

          - l'opérande gauche **se chevauche** : la tête h commence hd flottants après la précédente, mais chaque
            matrice fait T lignes de Dq, donc matrixBytes (hd) est bien plus petit que rows · rowBytes ;
          - l'opérande droit est **le même pour toutes les matrices du lot** : les grp têtes de requêtes d'un
            groupe partagent une tête de clés, donc matrixBytes = 0 ;
          - le résultat du second produit se chevauche aussi, la tête h écrivant les colonnes [h·hd, (h+1)·hd) ;
          - et T est la longueur d'une leçon, donc le pas de P (T flottants) n'est presque jamais un multiple de
            quatre : 37 est pris exprès.

        Rien ne garantit que MPS accepte tout cela, et un refus doit se découvrir ici, en une seconde, plutôt
        qu'au milieu d'un portage.  C'est la méthode de l'étape 3b, qui avait éprouvé le résultat à 100 352 lignes
        avant qu'on s'engage.
    */
    void test_lot_attention()
    {
        metal_device* gpu = atelier::gpu_atelier();
        if (!gpu) return;
        const unsigned T = 37, hd = 16, H = 8, KVH = 2, grp = H / KVH, Dq = H * hd, Dkv = KVH * hd;
        const float as = 0.125f;   // l'échelle du produit des scores, pour éprouver alpha dans un lot
        atelier::tampon<float> q, k, v, P, O;
        q.assign(static_cast<size_t>(T) * Dq, 0.0f);
        k.assign(static_cast<size_t>(T) * Dkv, 0.0f);
        v.assign(static_cast<size_t>(T) * Dkv, 0.0f);
        P.assign(static_cast<size_t>(H) * T * T, 0.0f);
        O.assign(static_cast<size_t>(T) * Dq, 0.0f);
        if (!q.sur_gpu() || !P.sur_gpu()) { std::printf("  (the gpu refused the attention buffers)\n"); return; }
        std::mt19937 rng(37);
        std::uniform_real_distribution<float> u(-0.5f, 0.5f);
        for (size_t i = 0; i < q.size(); ++i) q[i] = u(rng);
        for (size_t i = 0; i < k.size(); ++i) k[i] = u(rng);
        for (size_t i = 0; i < v.size(); ++i) v[i] = u(rng);

        // Un lot par groupe de têtes de clés : grp matrices de requêtes entrelacées contre une seule de clés.
        auto cmd = gpu->begin();
        for (unsigned kg = 0; kg < KVH; ++kg)
        {
            const size_t qo = static_cast<size_t>(kg) * grp * hd, ko = static_cast<size_t>(kg) * hd;
            const size_t po = static_cast<size_t>(kg) * grp * T * T;
            cmd->gemm_batch(q.vue(qo), T, hd, Dq, hd, k.vue(ko), T, Dkv, 0, P.vue(po), T, T * T,
                            as, 0.0f, false, true, grp);
        }
        cmd->finish();

        // La référence, tête par tête, par le BLAS du processeur : c'est le calcul que l'entraîneur fait aujourd'hui.
        std::vector<float> ref(static_cast<size_t>(H) * T * T, 0.0f);
        for (unsigned h = 0; h < H; ++h)
            cblas_sgemm(CblasRowMajor, CblasNoTrans, CblasTrans, static_cast<int>(T), static_cast<int>(T),
                        static_cast<int>(hd), as, q.data() + static_cast<size_t>(h) * hd, static_cast<int>(Dq),
                        k.data() + static_cast<size_t>(h / grp) * hd, static_cast<int>(Dkv), 0.0f,
                        ref.data() + static_cast<size_t>(h) * T * T, static_cast<int>(T));
        double pire = 0, echelle = 0;
        for (size_t i = 0; i < ref.size(); ++i)
        {
            pire = std::max(pire, std::fabs(static_cast<double>(P[i]) - ref[i]));
            echelle = std::max(echelle, std::fabs(static_cast<double>(ref[i])));
        }
        double ecart = echelle > 0 ? pire / echelle : 1.0;
        std::printf("  gpu batched gemm, interleaved left and shared right: relative error %.2e (scale %.3f)\n",
                    ecart, echelle);
        verifier(echelle > 0.01, "the attention scores reference is not zero");
        verifier(ecart <= 1e-5, "the gpu accepts overlapping left matrices and a repeated right matrix");

        // Le second produit : P (contigu) par V (partagé), résultat entrelacé dans O.
        auto cmd2 = gpu->begin();
        for (unsigned kg = 0; kg < KVH; ++kg)
        {
            const size_t po = static_cast<size_t>(kg) * grp * T * T, vo = static_cast<size_t>(kg) * hd;
            const size_t oo = static_cast<size_t>(kg) * grp * hd;
            cmd2->gemm_batch(P.vue(po), T, T, T, T * T, v.vue(vo), hd, Dkv, 0, O.vue(oo), Dq, hd,
                             1.0f, 0.0f, false, false, grp);
        }
        cmd2->finish();

        std::vector<float> refo(static_cast<size_t>(T) * Dq, 0.0f);
        for (unsigned h = 0; h < H; ++h)
            cblas_sgemm(CblasRowMajor, CblasNoTrans, CblasNoTrans, static_cast<int>(T), static_cast<int>(hd),
                        static_cast<int>(T), 1.0f, ref.data() + static_cast<size_t>(h) * T * T,
                        static_cast<int>(T), v.data() + static_cast<size_t>(h / grp) * hd, static_cast<int>(Dkv),
                        0.0f, refo.data() + static_cast<size_t>(h) * hd, static_cast<int>(Dq));
        pire = 0;
        echelle = 0;
        for (size_t i = 0; i < refo.size(); ++i)
        {
            pire = std::max(pire, std::fabs(static_cast<double>(O[i]) - refo[i]));
            echelle = std::max(echelle, std::fabs(static_cast<double>(refo[i])));
        }
        ecart = echelle > 0 ? pire / echelle : 1.0;
        std::printf("  gpu batched gemm, interleaved result: relative error %.2e (scale %.3f)\n", ecart, echelle);
        verifier(echelle > 0.01, "the attention output reference is not zero");
        verifier(ecart <= 1e-5, "the gpu accepts overlapping result matrices");
    }
}

int main()
{
    const char* e = std::getenv("ATELIER_GPU");
    std::printf("atelier buffers: ATELIER_GPU=%s\n", e ? e : "(unset)");
    test_meilleur();
    test_vide();
    test_valeurs();
    test_deplacement();
    test_dimensionner();
    test_vue_gemm();
    test_grande_dimension();
    test_lot_attention();
    {
        atelier::tampon<float> t;
        t.assign(16, 0.0f);
        std::printf("a float buffer is %s\n", t.sur_gpu() ? "on the gpu" : "in plain memory");
        atelier::tampon<double> d;
        d.assign(16, 0.0);
        verifier(!d.sur_gpu(), "a double buffer never asks the gpu (metal has no double)");
    }
    if (echecs == 0) std::printf("all checks passed\n");
    else std::printf("%d check(s) failed\n", echecs);
    return echecs == 0 ? 0 : 1;
}
