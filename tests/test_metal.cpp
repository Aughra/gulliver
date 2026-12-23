// Copyright (C) 2026 Cydral Technology (cydraltechnology@gmail.com)
// License: Boost Software License   See LICENSE.txt for the full license.
/*
    test_metal : les noyaux Metal du portage macOS comparés au processeur, sur des données aléatoires.

        test_metal

    Chaque noyau calcule en flottants, dans un autre ordre que le processeur : ses résultats sont
    comparés à une somme en double précision, relativement à la somme des valeurs absolues des
    termes, à 1e-5 près (produits, normes, positions rotatives) ou à 1e-4 près (attention).  Les
    clés et valeurs qu'écrit le GPU sont comparées octet par octet à celles qu'écrit
    qk_float_to_q8_row(), une valeur entière pouvant différer de un là où son arrondi tombe sur une
    égalité.  Code de sortie : le nombre de vérifications échouées ; 0 avec "skipped" quand le Mac
    n'a pas de GPU que Metal atteint ; 1 quand les noyaux, ou ceux des accélérateurs du M5, ne
    compilent pas (fork pour macOS, 2026-11-22 : un échec de compilation passait pour un « skipped »).
*/

#include <bit>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>
#include <string>
#include <vector>

#include "../engine/kv_cache.h"
#include "../engine/metal_device.h"
#include "../engine/qkernels.h"

using namespace gulliver;

namespace
{
    int failures = 0;

    void check(bool ok, const std::string& what)
    {
        std::printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str());
        if (!ok) ++failures;
    }

    std::mt19937 rng(20261111);

    float uniform(float a, float b) { return std::uniform_real_distribution<float>(a, b)(rng); }

    std::string sci(double v)
    {
        char buf[32];
        std::snprintf(buf, sizeof(buf), "%.2e", v);
        return buf;
    }

    // Une matrice de rows x cols en Q4_K ou Q6_K, ses octets aléatoires et ses échelles dans une plage
    // raisonnable.
    std::vector<uint8_t> random_matrix(gulliver::ggml_type type, long rows, long cols)
    {
        const size_t rb = qk_row_bytes(type, cols);
        std::vector<uint8_t> w(rb * rows);
        for (auto& b : w) b = static_cast<uint8_t>(rng());
        // L'échelle de chaque bloc remise dans une plage raisonnable, à sa place dans le bloc de chaque format (Q5_K,
        // Q8_0 et Q5_0 depuis Gulliver 6.8.0 : sans cela, des octets au hasard donnaient des échelles infinies).
        const bool small = type == gulliver::ggml_type::Q8_0 || type == gulliver::ggml_type::Q5_0;
        const long nb = cols / (small ? 32 : 256);
        const size_t block = type == gulliver::ggml_type::Q4_K ? 144 : type == gulliver::ggml_type::Q5_K ? 176
            : type == gulliver::ggml_type::Q6_K ? 210 : type == gulliver::ggml_type::Q8_0 ? 34 : type == gulliver::ggml_type::IQ4_XS ? 136 : 22;
        for (long r = 0; r < rows; ++r)
            for (long b = 0; b < nb; ++b)
            {
                uint8_t* blk = w.data() + r * rb + b * block;
                if (type == gulliver::ggml_type::Q4_K || type == gulliver::ggml_type::Q5_K)
                {
                    const uint16_t d = qk_float_to_half(uniform(0.001f, 0.02f));
                    const uint16_t m = qk_float_to_half(uniform(0.0f, 0.02f));
                    std::memcpy(blk, &d, 2);
                    std::memcpy(blk + 2, &m, 2);
                }
                else if (type == gulliver::ggml_type::Q6_K)
                {
                    const uint16_t d = qk_float_to_half(uniform(0.0005f, 0.01f));
                    std::memcpy(blk + 208, &d, 2);
                }
                else
                {
                    const uint16_t d = qk_float_to_half(uniform(0.001f, 0.02f));
                    std::memcpy(blk, &d, 2);
                }
            }
        return w;
    }

    /*
        rows = 1000 : les noyaux mv_* ; rows = 1024, plusieurs tokens et les accélérateurs du M5 : mv_nax, en
        demi-précision, d'où la tolérance des produits groupés des experts.
    */
    void test_matvec(metal_device& gpu, gulliver::ggml_type type, const char* name, long rows = 1000, long cols = 2560)
    {
        const std::vector<uint8_t> w = random_matrix(type, rows, cols);
        const size_t rb = qk_row_bytes(type, cols);
        for (unsigned tokens : { 1u, 2u, 3u, 8u })
        {
            const unsigned x_stride = cols + 64, y_stride = rows + 8;
            metal_buffer W = gpu.allocate(w.size());
            std::memcpy(W.contents(), w.data(), w.size());
            metal_buffer X = gpu.allocate(sizeof(float) * x_stride * tokens);
            metal_buffer Y = gpu.allocate(sizeof(float) * y_stride * tokens);
            float* x = static_cast<float*>(X.contents());
            float* y = static_cast<float*>(Y.contents());
            for (size_t i = 0; i < x_stride * tokens; ++i) x[i] = uniform(-1.0f, 1.0f);
            for (size_t i = 0; i < y_stride * tokens; ++i) y[i] = uniform(-1.0f, 1.0f);
            const std::vector<float> before(y, y + y_stride * tokens);
            const float alpha = 0.75f, beta = tokens == 1 ? 0.0f : 1.0f;
            auto c = gpu.begin();
            const bool encoded = c->matvec(type, W, rows, cols, X, tokens, x_stride, Y, y_stride, alpha, beta);
            c->finish();
            double worst = 0;
            std::vector<float> row(cols);
            for (long r = 0; r < rows; ++r)
            {
                qk_dequantize_row(type, w.data() + r * rb, row.data(), cols);
                for (unsigned t = 0; t < tokens; ++t)
                {
                    double ref = 0, mag = 0;
                    for (long i = 0; i < cols; ++i)
                    {
                        ref += static_cast<double>(row[i]) * x[t * x_stride + i];
                        mag += std::fabs(static_cast<double>(row[i]) * x[t * x_stride + i]);
                    }
                    const double expected = alpha * ref + beta * before[t * y_stride + r];
                    worst = std::max(worst, std::fabs(y[t * y_stride + r] - expected) / (alpha * mag + 1e-30));
                }
            }
            bool untouched = true;
            for (unsigned t = 0; t < tokens; ++t)
                for (unsigned r = rows; r < y_stride; ++r)
                    untouched = untouched && y[t * y_stride + r] == before[t * y_stride + r];
            // Deux tokens en Q4_K ou Q6_K, hors des matrices de 4 096 lignes et colonnes : mv_*_e2 (8.1.0), en simple
            // précision ; ailleurs, plusieurs tokens vont aux accélérateurs (mv_nax4_* sur ces grandes matrices, 8.2.0).
            const bool e2 = tokens == 2 && !(rows >= 4096 && cols >= 4096)
                && (type == gulliver::ggml_type::Q4_K || type == gulliver::ggml_type::Q6_K);
            const bool half = !e2 && rows % 32 == 0 && tokens > 1 && gpu.neural_accelerators();
            check(encoded && worst < (half ? 1e-3 : 1e-5) && untouched, std::string(name) + (half ? " (mv_nax), " : e2 ? " (mv_e2), " : ", ")
                + std::to_string(rows) + " rows, " + std::to_string(cols) + " columns, " + std::to_string(tokens) + " tokens: largest error " + sci(worst) + ", the rows beyond the matrix untouched");
        }
    }

    /*
        Le produit double (matvec2 : deux matrices de mêmes colonnes en un lancement, la porte et la montée des couches
        denses) de 1, 2 et 3 tokens, chaque sortie dans son tampon et à son pas (8.1.0 : il n'était contrôlé nulle part,
        et les passes de deux tokens y passent par mv_*_e2).
    */
    void test_matvec2(metal_device& gpu, gulliver::ggml_type type, const char* name)
    {
        const long cols = 2560, rows = 1024, rows2 = 512;
        const std::vector<uint8_t> w = random_matrix(type, rows, cols), w2 = random_matrix(type, rows2, cols);
        const size_t rb = qk_row_bytes(type, cols);
        for (unsigned tokens : { 1u, 2u, 3u })
        {
            const unsigned x_stride = cols + 64, y_stride = rows + 8, y2_stride = rows2 + 16;
            metal_buffer W = gpu.allocate(w.size()), W2 = gpu.allocate(w2.size());
            std::memcpy(W.contents(), w.data(), w.size());
            std::memcpy(W2.contents(), w2.data(), w2.size());
            metal_buffer X = gpu.allocate(sizeof(float) * x_stride * tokens);
            metal_buffer Y = gpu.allocate(sizeof(float) * y_stride * tokens), Y2 = gpu.allocate(sizeof(float) * y2_stride * tokens);
            float* x = static_cast<float*>(X.contents());
            for (size_t i = 0; i < x_stride * tokens; ++i) x[i] = uniform(-1.0f, 1.0f);
            auto c = gpu.begin();
            const bool encoded = c->matvec2(type, W, rows, W2, rows2, cols, X, tokens, x_stride, Y, y_stride, Y2, y2_stride);
            c->finish();
            double worst = 0;
            std::vector<float> row(cols);
            auto compare = [&](const std::vector<uint8_t>& m, long n, const float* out, unsigned stride) {
                for (long r = 0; r < n; ++r)
                {
                    qk_dequantize_row(type, m.data() + r * rb, row.data(), cols);
                    for (unsigned t = 0; t < tokens; ++t)
                    {
                        double ref = 0, mag = 0;
                        for (long i = 0; i < cols; ++i)
                        {
                            ref += static_cast<double>(row[i]) * x[t * x_stride + i];
                            mag += std::fabs(static_cast<double>(row[i]) * x[t * x_stride + i]);
                        }
                        worst = std::max(worst, std::fabs(out[t * stride + r] - ref) / (mag + 1e-30));
                    }
                }
            };
            compare(w, rows, static_cast<const float*>(Y.contents()), y_stride);
            compare(w2, rows2, static_cast<const float*>(Y2.contents()), y2_stride);
            // Deux tokens restent en pleine précision en Q4_K et Q6_K seulement (mv_*_e2) ; les autres formats y prennent
            // déjà les accélérateurs, en demi-précision.
            const bool e2 = type == gulliver::ggml_type::Q4_K || type == gulliver::ggml_type::Q6_K;
            const bool half = tokens > (e2 ? 2u : 1u) && gpu.neural_accelerators();
            check(encoded && worst < (half ? 1e-3 : 1e-5), std::string(name) + " double, " + std::to_string(tokens)
                + " tokens: largest error " + sci(worst));
        }
    }

    /*
        Les produits groupés des experts d'un prompt (fork pour macOS) : moe_group range les cases par expert,
        matmul_id les multiplie ; chaque case comparée à son expert développé par qk_dequantize_row().  Des
        octets aléatoires, l'échelle de chaque bloc remise dans une plage raisonnable.
    */
    // step : les produits par expert d'une étape d'écriture (matvec_id, une case par lancement de lignes) au lieu des
    // produits groupés d'un prompt (fork pour macOS, 2026-11-22 : ils n'étaient contrôlés nulle part).
    void test_matmul_id(metal_device& gpu, gulliver::ggml_type type, const char* name, bool step = false, long cols = 512)
    {
        const long E = 6, rows = 64;
        const unsigned tokens = step ? 3 : 37, top_k = 2, slots = tokens * top_k, x_stride = cols + 64, y_stride = rows + 8;
        // Q5_1 (experts de Gemma 4 26B-A4B, Gulliver 7.12.0) : blocs de 24 octets, d puis m.
        const bool small = type == gulliver::ggml_type::Q8_0 || type == gulliver::ggml_type::Q5_0
            || type == gulliver::ggml_type::Q5_1 || type == gulliver::ggml_type::MXFP4;
        const long values = small ? 32 : 256;
        const size_t block = type == gulliver::ggml_type::Q4_K ? 144 : type == gulliver::ggml_type::Q5_K ? 176
            : type == gulliver::ggml_type::Q6_K ? 210 : type == gulliver::ggml_type::Q8_0 ? 34
            : type == gulliver::ggml_type::Q5_1 ? 24 : type == gulliver::ggml_type::IQ4_XS ? 136 : type == gulliver::ggml_type::Q5_0 ? 22
            : qk_row_bytes(type, values);
        // La place de l'échelle dans le bloc ; Q2_K a aussi son minimum, juste après.
        const size_t at = type == gulliver::ggml_type::Q6_K ? 208 : type == gulliver::ggml_type::Q2_K ? 80
            : type == gulliver::ggml_type::Q3_K ? 108 : 0;
        const size_t rb = qk_row_bytes(type, cols), expert_bytes = rb * rows;
        std::vector<uint8_t> w(expert_bytes * E);
        for (auto& b : w) b = static_cast<uint8_t>(rng());
        for (long r = 0; r < E * rows; ++r)
            for (long b = 0; b < cols / values; ++b)
            {
                uint8_t* blk = w.data() + r * rb + b * block;
                const uint16_t d = qk_float_to_half(uniform(0.001f, 0.02f)), m = qk_float_to_half(uniform(0.0f, 0.02f));
                // MXFP4 : un exposant sur un octet ; de temps en temps 0 ou 1, que le GPU rend nuls.
                if (type == gulliver::ggml_type::MXFP4) blk[0] = static_cast<uint8_t>(rng() % 16 == 0 ? rng() % 2 : 118 + rng() % 5);
                else std::memcpy(blk + at, &d, 2);
                if (type == gulliver::ggml_type::Q2_K) std::memcpy(blk + 82, &m, 2);
                if (type == gulliver::ggml_type::Q4_K || type == gulliver::ggml_type::Q5_K || type == gulliver::ggml_type::Q5_1)
                    std::memcpy(blk + 2, &m, 2);
            }
        // Les experts de chaque token, distincts ; l'expert 5 n'est jamais choisi.
        std::vector<int> ids(slots);
        for (unsigned t = 0; t < tokens; ++t)
        {
            ids[t * top_k] = static_cast<int>(rng() % 5);
            ids[t * top_k + 1] = (ids[t * top_k] + 1 + static_cast<int>(rng() % 4)) % 5;
        }
        metal_buffer W = gpu.allocate(w.size()), X = gpu.allocate(sizeof(float) * x_stride * tokens),
            Y = gpu.allocate(sizeof(float) * y_stride * slots), I = gpu.allocate(sizeof(int) * slots),
            list = gpu.allocate(sizeof(int) * E * tokens), counts = gpu.allocate(sizeof(int) * E),
            work = gpu.allocate(sizeof(int) * 2 * metal_device::commands::moe_tiles_most(slots, E)),
            dispatch = gpu.allocate(6 * sizeof(uint32_t));
        std::memcpy(W.contents(), w.data(), w.size());
        std::memcpy(I.contents(), ids.data(), sizeof(int) * slots);
        float* x = static_cast<float*>(X.contents());
        float* y = static_cast<float*>(Y.contents());
        for (size_t i = 0; i < x_stride * tokens; ++i) x[i] = uniform(-1.0f, 1.0f);
        for (size_t i = 0; i < y_stride * slots; ++i) y[i] = 7.0f;
        auto c = gpu.begin();
        if (!step) c->moe_group(I, slots, E, tokens, list, counts, work, dispatch, rows, rows);
        else std::memset(counts.contents(), 0, sizeof(int) * E);
        const bool encoded = step ? c->matvec_id(type, W, rows, cols, expert_bytes, X, x_stride, top_k, I, slots, Y, y_stride)
            : c->matmul_id(type, W, rows, cols, expert_bytes, rb, X, x_stride, top_k, list, counts, work, tokens, dispatch, 0, Y,
                y_stride);
        c->finish();
        double worst = 0;
        bool untouched = true;
        std::vector<float> row(cols);
        for (unsigned s = 0; s < slots; ++s)
        {
            const float* xt = x + (s / top_k) * x_stride;
            for (long r = 0; r < rows; ++r)
            {
                qk_dequantize_row(type, w.data() + ids[s] * expert_bytes + r * rb, row.data(), cols);
                double ref = 0, mag = 0;
                for (long i = 0; i < cols; ++i)
                {
                    ref += static_cast<double>(row[i]) * xt[i];
                    mag += std::fabs(static_cast<double>(row[i]) * xt[i]);
                }
                worst = std::max(worst, std::fabs(y[s * y_stride + r] - ref) / (mag + 1e-30));
            }
            for (unsigned r = rows; r < y_stride; ++r) untouched = untouched && y[s * y_stride + r] == 7.0f;
        }
        const int* n = static_cast<const int*>(counts.contents());
        // Les poids de mm_id en demi-précision (Gulliver 6.8.0) : chacun arrondi à 2^-11 près au plus, d'où une erreur
        // d'au plus environ 4,9e-4 rapportée à la somme des |w x| (mesuré : 5e-5 à 8e-5) ; un défaut donne de l'ordre de 1.
        // Les produits d'une étape restent en floats : la tolérance des produits mv_*.
        check(encoded && worst < (step ? 1e-5 : 1e-3) && untouched && n[5] == 0, std::string(step ? "mv_id_" : "mm_id_") + name + ", " + std::to_string(cols) + " columns, " + std::to_string(slots)
            + " cases over 5 of 6 experts: largest error " + sci(worst) + ", the rows beyond the matrix untouched");
    }

    // Le produit d'un token par une matrice en floats (le routeur des experts) : mv_f32_v4 quand les colonnes sont des
    // multiples de 128, mv_f32 sinon.
    void test_matvec_f32(metal_device& gpu, unsigned cols)
    {
        const unsigned rows = 130, tokens = 3, x_stride = cols + 4, y_stride = rows + 2;
        metal_buffer W = gpu.allocate(sizeof(float) * rows * cols), X = gpu.allocate(sizeof(float) * x_stride * tokens),
            Y = gpu.allocate(sizeof(float) * y_stride * tokens);
        float* w = static_cast<float*>(W.contents());
        float* x = static_cast<float*>(X.contents());
        float* y = static_cast<float*>(Y.contents());
        for (size_t i = 0; i < size_t(rows) * cols; ++i) w[i] = uniform(-1.0f, 1.0f);
        for (size_t i = 0; i < size_t(x_stride) * tokens; ++i) x[i] = uniform(-1.0f, 1.0f);
        for (size_t i = 0; i < size_t(y_stride) * tokens; ++i) y[i] = 7.0f;
        auto c = gpu.begin();
        c->matvec_f32(W, rows, cols, X, tokens, x_stride, Y, y_stride);
        c->finish();
        double worst = 0;
        bool untouched = true;
        for (unsigned t = 0; t < tokens; ++t)
        {
            for (unsigned r = 0; r < rows; ++r)
            {
                double ref = 0, mag = 0;
                for (unsigned i = 0; i < cols; ++i)
                {
                    ref += double(w[size_t(r) * cols + i]) * x[t * x_stride + i];
                    mag += std::fabs(double(w[size_t(r) * cols + i]) * x[t * x_stride + i]);
                }
                worst = std::max(worst, std::fabs(y[t * y_stride + r] - ref) / mag);
            }
            for (unsigned r = rows; r < y_stride; ++r) untouched = untouched && y[t * y_stride + r] == 7.0f;
        }
        check(worst < 1e-5 && untouched, "mv_f32, " + std::to_string(rows) + " rows of " + std::to_string(cols)
            + " columns, " + std::to_string(tokens) + " tokens: largest error " + sci(worst));
    }

    // Les quatre formes du produit de MPS (Gulliver 8.6.1, étape 1 du chantier X9) : op(X) . op(W), op transposant
    // selon ta et tb.  Dimensions non rondes exprès, pas décalés (mais multiples de 4 flottants, ce que MPS aime),
    // référence calculée en double sur le processeur.  La quatrième forme, ta=false tb=true, est celle que le
    // moteur emploie à chaque réponse : la mesurer ici prouve que la généralisation ne l'a pas abîmée.
    // Avec aligner = false, les pas ne sont plus multiples de 4 flottants : les « rowBytes » que MPS reçoit ne
    // sont plus multiples de 16 octets (sujet 1.3, éprouvé le 2026-12-07 avant l'attention tête par tête, dont les
    // sous-vues auraient de tels pas).  Un refus de MPS serait une assertion fatale, d'où l'essai à part.
    void test_gemm_transposes(metal_device& gpu, bool ta, bool tb, bool aligner = true)
    {
        const unsigned M = 37, N = 53, K = 91;
        const unsigned a_rows = ta ? K : M, a_cols = ta ? M : K;   // la gauche telle qu'elle est en mémoire
        const unsigned b_rows = tb ? N : K, b_cols = tb ? K : N;   // la droite telle qu'elle est en mémoire
        // Décalé, et multiple de 4 flottants (ce que MPS aime) ; sans alignement, décalé de 1 seulement.
        auto aligne = [aligner](unsigned n) { return aligner ? ((n + 4u) & ~3u) : n + 1u; };
        const unsigned a_stride = aligne(a_cols), b_stride = aligne(b_cols), y_stride = aligne(N);
        metal_buffer A = gpu.allocate(sizeof(float) * a_stride * a_rows),
            B = gpu.allocate(sizeof(float) * b_stride * b_rows), Y = gpu.allocate(sizeof(float) * y_stride * M);
        float* a = static_cast<float*>(A.contents());
        float* b = static_cast<float*>(B.contents());
        float* y = static_cast<float*>(Y.contents());
        for (size_t i = 0; i < size_t(a_stride) * a_rows; ++i) a[i] = uniform(-1.0f, 1.0f);
        for (size_t i = 0; i < size_t(b_stride) * b_rows; ++i) b[i] = uniform(-1.0f, 1.0f);
        for (size_t i = 0; i < size_t(y_stride) * M; ++i) y[i] = 7.0f;
        const float alpha = 0.5f, beta = 2.0f;
        auto c = gpu.begin();
        c->gemm(A, M, K, a_stride, B, N, b_stride, Y, y_stride, alpha, beta, ta, tb);
        c->finish();
        double worst = 0;
        bool untouched = true;
        for (unsigned i = 0; i < M; ++i)
        {
            for (unsigned j = 0; j < N; ++j)
            {
                double ref = 0, mag = 0;
                for (unsigned k = 0; k < K; ++k)
                {
                    const double av = ta ? a[size_t(k) * a_stride + i] : a[size_t(i) * a_stride + k];
                    const double bv = tb ? b[size_t(j) * b_stride + k] : b[size_t(k) * b_stride + j];
                    ref += av * bv;
                    mag += std::fabs(av * bv);
                }
                ref = alpha * ref + beta * 7.0;
                mag = alpha * mag + 2.0 * 7.0;
                worst = std::max(worst, std::fabs(y[size_t(i) * y_stride + j] - ref) / mag);
            }
            for (unsigned j = N; j < y_stride; ++j) untouched = untouched && y[size_t(i) * y_stride + j] == 7.0f;
        }
        check(worst < 1e-5 && untouched, std::string("gemm ") + (ta ? "X^T" : "X") + " . " + (tb ? "W^T" : "W")
            + ", " + std::to_string(M) + "x" + std::to_string(N) + "x" + std::to_string(K)
            + (aligner ? "" : " (pas non alignés sur 16 octets)") + ": largest error "
            + sci(worst) + (untouched ? "" : ", COLONNES AU-DELÀ DE N ÉCRASÉES"));
    }

    // Les poids développés en flottants, puis un produit d'un prompt par Metal Performance Shaders.
    void test_dequantize_gemm(metal_device& gpu, gulliver::ggml_type type, const char* name)
    {
        const long rows = 300, cols = 1024;
        const unsigned tokens = 37, stride = cols + 32, y_stride = rows + 4;
        const std::vector<uint8_t> w = random_matrix(type, rows, cols);
        const size_t rb = qk_row_bytes(type, cols);
        metal_buffer W = gpu.allocate(w.size()), F = gpu.allocate(sizeof(float) * rows * stride);
        std::memcpy(W.contents(), w.data(), w.size());
        metal_buffer X = gpu.allocate(sizeof(float) * tokens * stride), Y = gpu.allocate(sizeof(float) * tokens * y_stride);
        float* x = static_cast<float*>(X.contents());
        float* y = static_cast<float*>(Y.contents());
        for (size_t i = 0; i < tokens * stride; ++i) x[i] = uniform(-1.0f, 1.0f);
        for (size_t i = 0; i < tokens * y_stride; ++i) y[i] = uniform(-1.0f, 1.0f);
        const std::vector<float> before(y, y + tokens * y_stride);
        auto c = gpu.begin();
        const bool encoded = c->dequantize(type, W, rows, cols, F, stride);
        c->gemm(X, tokens, cols, stride, F, rows, stride, Y, y_stride, 0.5f, 1.0f);
        c->finish();
        const float* f = static_cast<const float*>(F.contents());
        long apart = 0;
        double worst = 0;
        std::vector<float> row(cols);
        for (long r = 0; r < rows; ++r)
        {
            qk_dequantize_row(type, w.data() + r * rb, row.data(), cols);
            for (long i = 0; i < cols; ++i) apart += std::fabs(f[r * stride + i] - row[i]) > 1e-6f * (std::fabs(row[i]) + 1e-3f);
            for (unsigned t = 0; t < tokens; ++t)
            {
                double ref = 0, mag = 0;
                for (long i = 0; i < cols; ++i)
                {
                    ref += static_cast<double>(row[i]) * x[t * stride + i];
                    mag += std::fabs(static_cast<double>(row[i]) * x[t * stride + i]);
                }
                const double e = 0.5 * ref + before[t * y_stride + r];
                worst = std::max(worst, std::fabs(y[t * y_stride + r] - e) / (0.5 * mag + 1e-30));
            }
        }
        check(encoded && apart == 0, std::string("dequant_") + name + ": " + std::to_string(apart) + " of "
            + std::to_string(rows * cols) + " values apart from qk_dequantize_row");
        check(worst < 1e-5, std::string("gemm after dequant_") + name + ", " + std::to_string(tokens)
            + " tokens: largest error " + sci(worst));
    }

    // Le produit d'un prompt en demi-précision (Gulliver 6.7.0) : poids développés en half, entrées copiées en half,
    // MPS en half avec un résultat en floats.  Poids et entrées arrondis chacun à 2^-11 près : une erreur d'au plus
    // environ 1e-3 rapportée à la somme des |w x|.
    void test_half_gemm(metal_device& gpu, gulliver::ggml_type type, const char* name)
    {
        const long rows = 320, cols = 1024;
        const unsigned tokens = 37, rows32 = 64, x_stride = cols + 32, y_stride = rows + 4;
        const std::vector<uint8_t> w = random_matrix(type, rows, cols);
        const size_t rb = qk_row_bytes(type, cols);
        metal_buffer W = gpu.allocate(w.size()), H = gpu.allocate(2 * rows * cols);
        std::memcpy(W.contents(), w.data(), w.size());
        metal_buffer X = gpu.allocate(sizeof(float) * rows32 * x_stride), XH = gpu.allocate(2 * rows32 * cols);
        metal_buffer Y = gpu.allocate(sizeof(float) * rows32 * y_stride);
        float* x = static_cast<float*>(X.contents());
        float* y = static_cast<float*>(Y.contents());
        for (size_t i = 0; i < rows32 * x_stride; ++i) x[i] = uniform(-1.0f, 1.0f);
        for (size_t i = 0; i < rows32 * y_stride; ++i) y[i] = uniform(-1.0f, 1.0f);
        const std::vector<float> before(y, y + rows32 * y_stride);
        auto c = gpu.begin();
        const bool encoded = c->dequantize_half(type, W, rows, cols, H, static_cast<unsigned>(cols));
        c->to_half(X, rows32, static_cast<unsigned>(cols), x_stride, XH, static_cast<unsigned>(cols));
        c->gemm_half(XH, rows32, cols, cols, H, rows, cols, Y, y_stride, 0.5f, 1.0f);
        c->finish();
        double worst = 0;
        std::vector<float> row(cols);
        for (long r = 0; r < rows; ++r)
        {
            qk_dequantize_row(type, w.data() + r * rb, row.data(), cols);
            for (unsigned t = 0; t < tokens; ++t)
            {
                double ref = 0, mag = 0;
                for (long i = 0; i < cols; ++i)
                {
                    ref += static_cast<double>(row[i]) * x[t * x_stride + i];
                    mag += std::fabs(static_cast<double>(row[i]) * x[t * x_stride + i]);
                }
                const double e = 0.5 * ref + before[t * y_stride + r];
                // Écrit de sorte qu'une erreur qui n'est pas un nombre reste dans worst et fasse échouer le test.
                const double err = std::fabs(y[t * y_stride + r] - e) / (0.5 * mag + 1e-30);
                if (!(err <= worst)) worst = err;
            }
        }
        check(encoded && worst < 1e-3, std::string("half gemm after dequant_h_") + name + ", " + std::to_string(tokens)
            + " tokens: largest error " + sci(worst));
    }

    // Les noyaux d'Olala (9.29.0) contre les formules de cpu_olala.cpp en double précision.
    void test_olala(metal_device& gpu, unsigned d, unsigned H, unsigned P, unsigned N, unsigned R, unsigned S,
        unsigned KV, unsigned group, unsigned hd, unsigned A)
    {
        const unsigned T = 11, NH = KV * group, useful = group - 1, wide = KV * hd, head = 2 * P + 3, dyn = 2 * R * N + S;
        const unsigned offset = 5, tail = offset + H * (S + P * N + R * N + P), slot = tail + wide + 3;
        const double pi = std::acos(-1.0), eps = 1e-5;
        auto fill = [&](size_t count, float a) {
            metal_buffer b = gpu.allocate(sizeof(float) * count);
            float* p = static_cast<float*>(b.contents());
            for (size_t i = 0; i < count; ++i) p[i] = uniform(-a, a);
            return b;
        };
        auto at = [](metal_buffer& b) { return static_cast<float*>(b.contents()); };
        auto copy = [&](metal_buffer& b, size_t n) { return std::vector<double>(at(b), at(b) + n); };
        auto worse = [](double& worst, double got, double want, double scale) {
            const double e = std::fabs(got - want) / scale;
            if (!(e <= worst)) worst = e;
        };
        auto sig = [](double a) { return 1.0 / (1.0 + std::exp(-a)); };
        auto softplus = [](double a) { return std::log1p(std::exp(a)); };

        metal_buffer X = fill(T * d, 2), U = fill(T * d, 3), Q2 = fill(T * d, 4), MIX = fill(T * H * head, 3),
            DYN = fill(T * dyn, 2), ST = fill(2 * slot, 0.5f), DT = fill(H, 3), BN = fill(N, 1.5f), CN = fill(N, 1.5f),
            BB = fill(H * R * N, 1), CB = fill(H * R * N, 1), SK = fill(H, 1), MX = fill(H * R * P, 1),
            MZ = fill(H * R * P, 1), MO = fill(H * R * P, 1), OUT = fill(T * H * P, 1), WA = fill(T * KV * A, 2),
            WB = fill(T * A * hd, 2), RAW = fill(T * wide, 1), SH = fill(T * KV, 3), K = fill(T * wide, 1),
            Q = fill(T * NH * hd, 2), HS = fill(NH, 2), TS = fill(T, 8), CTX = fill(T * NH * hd, 2),
            NO = fill(T * KV, 3), GA = fill(T * KV * useful * hd, 3), Y = fill(T * KV * useful * hd, 1),
            SEG = gpu.allocate(6 * sizeof(int)), LEN = gpu.allocate(T * sizeof(int));
        // Des pas de temps courts, comme ceux du modèle : au-delà, les termes d'une mémoire approchent 100 et se compensent.
        for (unsigned h = 0; h < H; ++h) at(DT)[h] -= 4;
        // Une ligne presque parallèle à sa cible, et une cible nulle.
        for (unsigned i = 0; i < d; ++i) at(U)[i] = at(X)[i] * 1.5f + at(U)[i] * 1e-3f, at(U)[d + i] = 0;
        // Deux séquences, la seconde avant la première ; la première commence son texte, la seconde le continue.
        const int segments[6] = { 1, 0, 4, 0, 4, 7 };
        std::copy(segments, segments + 6, static_cast<int*>(SEG.contents()));
        int* len = static_cast<int*>(LEN.contents());
        for (unsigned t = 0; t < T; ++t) len[t] = static_cast<int>(t < 4 ? 31 + t : t - 3);
        metal_buffer PEAK = gpu.allocate(T * sizeof(float));
        std::fill_n(static_cast<float*>(PEAK.contents()), T, 2.0f);
        const std::vector<double> x0 = copy(X, T * d), sq0 = copy(Q2, T * d), q0 = copy(Q, T * NH * hd);
        std::vector<double> state = copy(ST, 2 * slot);

        const metal_device::commands::mamba_layout ml{ H, P, N, R, S, slot, offset, static_cast<float>(eps) };
        const metal_device::commands::signal_layout sl{ NH, KV, hd, A, slot, tail, 0.7f };
        const float scale = 0.8f, bias = 0.05f;
        {
            auto c = gpu.begin();
            c->relu_square(Q2, PEAK, d, T, false);
            c->turn_towards(X, U, d, T, scale, bias, 1);
            c->mamba3(MIX, DYN, ST, SEG, 2, { DT, BN, CN, BB, CB, SK, MX, MZ, MO }, OUT, ml);
            c->factor_rows(WA, WB, RAW, T, sl);
            c->shift_rows(RAW, SH, K, ST, SEG, 2, LEN, sl);
            c->heat_queries(Q, HS, TS, T, sl);
            c->signal_gate(CTX, NO, GA, Y, T, sl);
            c->finish();
        }

        // Des lignes bien au-delà de 65504 : ramenées à 1 au plus, elles retrouvent ensuite leurs valeurs.
        double e_level = 0;
        {
            metal_buffer L = fill(T * d, 5e6f), G = fill(T, 1.0f);
            const std::vector<double> l0 = copy(L, T * d);
            {
                auto c = gpu.begin();
                c->level_rows(L, G, d, T);
                c->finish();
            }
            for (size_t i = 0; i < T * d; ++i) worse(e_level, std::fabs(at(L)[i]) <= 1.000001f ? 0.0 : 1e30, 0.0, 1);
            {
                auto c = gpu.begin();
                c->raise_rows(L, G, d, T);
                c->finish();
            }
            for (size_t i = 0; i < T * d; ++i) worse(e_level, at(L)[i] / 5e6, l0[i] / 5e6, 1);
        }

        double e_square = 0, e_turn = 0, e_state = 0, e_out = 0, e_rows = 0, e_shift = 0, e_heat = 0, e_gate = 0;
        for (size_t i = 0; i < T * d; ++i)
        {
            // La ligne rendue vaut 1 au plus ; avec son poids, parti de 2, elle redonne le carré.
            const double wanted = sq0[i] > 0 ? sq0[i] * sq0[i] : 0, weight = at(PEAK)[i / d] / 2.0;
            worse(e_square, at(Q2)[i] <= 1.000001f ? at(Q2)[i] * weight / std::max(weight, 1e-30) : 1e30,
                wanted / std::max(weight, 1e-30), 1);
        }
        for (unsigned t = 0; t < T; ++t)
        {
            const double* x = x0.data() + t * d;
            const float* u = at(U) + t * d;
            double xx = 0, xu = 0, aa = 0;
            for (unsigned i = 0; i < d; ++i) xx += x[i] * x[i], xu += x[i] * u[i];
            for (unsigned i = 0; i < d; ++i) aa += std::pow(u[i] - xu / xx * x[i], 2);
            const double norm = std::max(std::sqrt(aa), 1e-8), radius = std::sqrt(xx);
            double angle = std::min(norm / radius, pi / 4);
            angle = std::min((angle * scale + bias) / 2, pi / 4);
            for (unsigned i = 0; i < d; ++i)
                worse(e_turn, at(X)[t * d + i],
                    x[i] * std::cos(angle) + (u[i] - xu / xx * x[i]) * std::sin(angle) * radius / norm, 1);
        }
        for (unsigned g = 0; g < 2; ++g)
            for (unsigned h = 0; h < H; ++h)
            {
                double* base = state.data() + segments[3 * g] * slot + offset;
                double* angles = base + h * S;
                double* lines = base + H * S + h * P * N;
                double* writes = base + H * (S + P * N) + h * R * N;
                double* inputs = base + H * (S + P * N + R * N) + h * P;
                for (int j = 0; j < segments[3 * g + 2]; ++j)
                {
                    const unsigned t = static_cast<unsigned>(segments[3 * g + 1] + j);
                    const float* z = at(MIX) + t * H * head + h * head;
                    const float* x = z + P;
                    const float* dr = at(DYN) + t * dyn;
                    const double step = softplus(static_cast<double>(x[P]) + at(DT)[h]);
                    const double decay = std::min(-softplus(x[P + 1]), -1e-4), trap = sig(x[P + 2]);
                    const double kept = std::exp(decay * step);
                    for (unsigned i = 0; i < S; ++i)
                    {
                        double a = angles[i] + std::tanh(static_cast<double>(dr[2 * R * N + i])) * pi * step;
                        angles[i] = a - 2 * pi * std::floor((a + pi) / (2 * pi));
                    }
                    auto turned = [&](const float* rows, metal_buffer& norm, metal_buffer& shift) {
                        std::vector<double> v(R * N);
                        for (unsigned r = 0; r < R; ++r)
                        {
                            double ss = 0;
                            for (unsigned i = 0; i < N; ++i) ss += static_cast<double>(rows[r * N + i]) * rows[r * N + i];
                            for (unsigned i = 0; i < N; ++i)
                                v[r * N + i] = rows[r * N + i] / std::sqrt(ss / N + eps) * at(norm)[i]
                                    + at(shift)[(h * R + r) * N + i];
                            for (unsigned i = 0; i < S; ++i)
                            {
                                double &a = v[r * N + i], &b = v[r * N + N / 2 + i];
                                const double c = a * std::cos(angles[i]) - b * std::sin(angles[i]);
                                b = a * std::sin(angles[i]) + b * std::cos(angles[i]);
                                a = c;
                            }
                        }
                        return v;
                    };
                    const auto k = turned(dr, BN, BB), q = turned(dr + R * N, CN, CB);
                    for (unsigned p = 0; p < P; ++p)
                    {
                        double sum = 0;
                        auto of = [&](metal_buffer& b, unsigned r) { return static_cast<double>(at(b)[(h * R + r) * P + p]); };
                        for (unsigned i = 0; i < N; ++i)
                        {
                            double& c = lines[p * N + i];
                            c *= kept;
                            for (unsigned r = 0; r < R; ++r)
                                c += (1 - trap) * step * kept * inputs[p] * of(MX, r) * writes[r * N + i]
                                    + trap * step * x[p] * of(MX, r) * k[r * N + i];
                        }
                        for (unsigned r = 0; r < R; ++r)
                        {
                            double o = static_cast<double>(at(SK)[h]) * x[p] * of(MX, r);
                            for (unsigned i = 0; i < N; ++i) o += lines[p * N + i] * q[r * N + i];
                            const double open = z[p] * of(MZ, r);
                            sum += open * sig(open) * o * of(MO, r);
                        }
                        worse(e_out, at(OUT)[(t * H + h) * P + p], sum, std::max(1.0, std::fabs(sum)));
                    }
                    std::copy(k.begin(), k.end(), writes);
                    for (unsigned p = 0; p < P; ++p) inputs[p] = x[p];
                }
            }
        std::vector<double> raw(T * wide);
        for (unsigned t = 0; t < T; ++t)
            for (unsigned h = 0; h < KV; ++h)
                for (unsigned i = 0; i < hd; ++i)
                {
                    double& v = raw[(t * KV + h) * hd + i];
                    for (unsigned r = 0; r < A; ++r)
                        v += static_cast<double>(at(WA)[(t * KV + h) * A + r]) * at(WB)[(t * A + r) * hd + i] / A;
                    worse(e_rows, at(RAW)[(t * KV + h) * hd + i], v, 1);
                }
        for (unsigned g = 0; g < 2; ++g)
            for (int j = 0; j < segments[3 * g + 2]; ++j)
                for (unsigned c = 0; c < wide; ++c)
                {
                    const unsigned t = static_cast<unsigned>(segments[3 * g + 1] + j);
                    double& before = state[segments[3 * g] * slot + tail + c];
                    const double a = len[t] <= 1 ? 0 : sig(at(SH)[t * KV + c / hd]);
                    worse(e_shift, at(K)[t * wide + c], a * before + (1 - a) * raw[t * wide + c], 1);
                    before = raw[t * wide + c];
                }
        for (unsigned t = 0; t < T; ++t)
        {
            for (unsigned c = 0; c < NH * hd; ++c)
                worse(e_heat, at(Q)[t * NH * hd + c], q0[t * NH * hd + c] * at(HS)[c / hd] * at(TS)[t], 1);
            for (unsigned g = 0; g < KV; ++g)
                for (unsigned u = 0; u < useful; ++u)
                    for (unsigned i = 0; i < hd; ++i)
                    {
                        const float* rows = at(CTX) + (t * KV + g) * group * hd + i;
                        const size_t o = ((t * KV + g) * useful + u) * hd + i;
                        const double open = static_cast<double>(at(GA)[o]) + 0.7f;
                        const double clean = rows[u * hd] - sig(at(NO)[t * KV + g]) * rows[useful * hd];
                        worse(e_gate, at(Y)[o], open * sig(open) * clean, 1);
                    }
        }
        // Hors des deux mémoires, rien ne doit bouger : state y garde la valeur de départ.  Un angle vaut son tour près.
        for (size_t i = 0; i < state.size(); ++i)
        {
            const size_t in = i % slot;
            double off = std::fabs(at(ST)[i] - state[i]);
            if (in >= offset && in < offset + H * S) off = std::min(off, std::fabs(off - 2 * pi));
            worse(e_state, off, 0, std::max(1.0, std::fabs(state[i])));
        }
        const std::string of = " (" + std::to_string(d) + ", " + std::to_string(H) + " heads of " + std::to_string(P) + "x"
            + std::to_string(N) + ", rank " + std::to_string(R) + "): largest error ";
        check(e_square < 1e-5, "relu_square" + of + sci(e_square));
        check(e_level < 1e-5, "level_rows and raise_rows" + of + sci(e_level));
        check(e_turn < 1e-5, "turn_towards" + of + sci(e_turn));
        check(e_state < 1e-4, "mamba3 and shift_rows memories" + of + sci(e_state));
        check(e_out < 1e-4, "mamba3 outputs" + of + sci(e_out));
        check(e_rows < 1e-5, "factor_rows" + of + sci(e_rows));
        check(e_shift < 1e-5, "shift_rows" + of + sci(e_shift));
        check(e_heat < 1e-5, "heat_queries" + of + sci(e_heat));
        check(e_gate < 1e-5, "signal_gate" + of + sci(e_gate));
    }

    // Les calculs propres à Mistral 5, contre les formules de cpu_mistral5.cpp en double précision.
    void test_mistral(metal_device& gpu, unsigned d, unsigned H, unsigned S, unsigned V, unsigned N, float decay_min)
    {
        const unsigned T = 11, R = 3, K = 4, C = H * S + N * H * (S + V), VD = H * V, ID = 128;
        const unsigned conv = C * (K - 1), slot = conv + H * V * S + 5;
        const double eps = 1e-5;
        auto fill = [&](size_t count, float a) {
            metal_buffer b = gpu.allocate(sizeof(float) * count);
            float* p = static_cast<float*>(b.contents());
            for (size_t i = 0; i < count; ++i) p[i] = uniform(-a, a);
            return b;
        };
        auto at = [](metal_buffer& b) { return static_cast<float*>(b.contents()); };
        auto copy = [&](metal_buffer& b, size_t n) { return std::vector<double>(at(b), at(b) + n); };
        auto worse = [](double& worst, double got, double want, double scale) {
            const double e = std::fabs(got - want) / scale;
            if (!(e <= worst)) worst = e;
        };
        auto sig = [](double a) { return 1.0 / (1.0 + std::exp(-a)); };

        metal_device::commands::streams_layout l;
        l.width = d, l.streams = R, l.eps = static_cast<float>(eps);
        for (float& v : l.read) v = uniform(-1, 1);
        for (float& v : l.write) v = uniform(-1, 1);
        for (float& v : l.mix) v = uniform(-1, 1);
        const metal_device::commands::delta_layout dl{ C, H, N, S, V, slot, 5, conv, static_cast<float>(eps), decay_min };
        metal_buffer X = fill(T * R * d, 3), W = fill(d, 1.5f), Y = fill(T * d, 1), U = fill(T * d, 2), Q = fill(T * d, 60),
            LN = fill(T * ID, 4), LW = fill(ID, 1), LB = fill(ID, 1), MIX = fill(T * C, 1), Z = fill(T * VD, 3),
            AL = fill(T * H, 4), BE = fill(T * N * H, 3), ST = fill(2 * slot, 0.2f), DT = fill(H, 1), A = fill(H, 0.2f),
            NO = fill(VD, 1.5f), OUT = fill(T * VD, 1), SEG = gpu.allocate(6 * sizeof(int));
        // Deux séquences, la seconde avant la première ; un oubli au-delà de 20, où softplus est l'identité.
        const int segments[6] = { 1, 0, 4, 0, 4, 7 };
        std::memcpy(SEG.contents(), segments, sizeof(segments));
        for (unsigned h = 0; h < H; ++h) at(A)[h] = -std::fabs(at(A)[h]) - 0.01f;
        at(AL)[0] = 25;
        const auto x = copy(X, T * R * d), q = copy(Q, T * d), ln = copy(LN, T * ID), st = copy(ST, 2 * slot);
        auto c = gpu.begin();
        c->streams_read(X, W, Y, T, l);
        c->streams_write(X, U, T, l);
        c->clamped_square(Q, T * d);
        c->layer_norm(LN, LW, LB, LN, ID, T, 1e-6f);
        c->delta_product(MIX, AL, BE, Z, ST, SEG, 2, DT, A, NO, OUT, dl);
        c->finish();

        double e_read = 0, e_write = 0, e_square = 0, e_norm = 0, e_state = 0, e_out = 0;
        for (unsigned t = 0; t < T; ++t)
        {
            std::vector<double> y(d);
            double ss = 0;
            for (unsigned i = 0; i < d; ++i)
            {
                for (unsigned s = 0; s < R; ++s) y[i] += l.read[s] * x[(t * R + s) * d + i];
                ss += y[i] * y[i];
                for (unsigned a = 0; a < R; ++a)
                {
                    double o = l.write[a] * static_cast<double>(at(U)[t * d + i]);
                    for (unsigned b = 0; b < R; ++b) o += l.mix[a * R + b] * x[(t * R + b) * d + i];
                    worse(e_write, at(X)[(t * R + a) * d + i], o, 1);
                }
                const double v = q[t * d + i], r = v > 0 ? 16 * std::tanh(v / 16) : 0;
                worse(e_square, at(Q)[t * d + i], r * r, r * r + 1e-2);
            }
            for (unsigned i = 0; i < d; ++i) worse(e_read, at(Y)[t * d + i], y[i] / std::sqrt(ss / d + eps) * at(W)[i], 1);
            double mean = 0, var = 0;
            for (unsigned i = 0; i < ID; ++i) mean += ln[t * ID + i] / ID;
            for (unsigned i = 0; i < ID; ++i) var += (ln[t * ID + i] - mean) * (ln[t * ID + i] - mean) / ID;
            for (unsigned i = 0; i < ID; ++i)
                worse(e_norm, at(LN)[t * ID + i], (ln[t * ID + i] - mean) / std::sqrt(var + 1e-6) * at(LW)[i] + at(LB)[i], 1);
        }
        std::vector<double> state = st;
        for (unsigned g = 0; g < 2; ++g)
            for (int j = 0; j < segments[3 * g + 2]; ++j)
                for (unsigned h = 0; h < H; ++h)
                {
                    const size_t t = segments[3 * g + 1] + j;
                    const float* row = at(MIX) + t * C;
                    double* mem = state.data() + segments[3 * g] * slot + 5 + conv + h * V * S;
                    const double biased = static_cast<double>(at(AL)[t * H + h]) + at(DT)[h];
                    double f = std::log1p(std::exp(biased)) * at(A)[h];
                    if (decay_min < 0) f = std::clamp(f, static_cast<double>(decay_min), 0.0);
                    for (unsigned i = 0; i < V * S; ++i) mem[i] *= std::exp(f);
                    auto unit = [&](const float* v) {
                        std::vector<double> u(v, v + S);
                        double s = 0;
                        for (double e : u) s += e * e;
                        for (double& e : u) e /= std::sqrt(s + 1e-6);
                        return u;
                    };
                    for (unsigned n = 0; n < N; ++n)
                    {
                        const auto k = unit(row + H * S + (n * H + h) * S);
                        for (unsigned r = 0; r < V; ++r)
                        {
                            double dot = 0;
                            for (unsigned i = 0; i < S; ++i) dot += mem[r * S + i] * k[i];
                            const double delta = (row[H * S * (1 + N) + (n * H + h) * V + r] - dot)
                                * sig(at(BE)[(t * N + n) * H + h]);
                            for (unsigned i = 0; i < S; ++i) mem[r * S + i] += delta * k[i];
                        }
                    }
                    const auto u = unit(row + h * S);
                    std::vector<double> o(V);
                    double ss = 0;
                    for (unsigned r = 0; r < V; ++r)
                    {
                        for (unsigned i = 0; i < S; ++i) o[r] += mem[r * S + i] * u[i];
                        const double z = at(Z)[t * VD + h * V + r];
                        o[r] *= z * sig(z) / std::sqrt(static_cast<double>(S));
                        ss += o[r] * o[r];
                    }
                    for (unsigned r = 0; r < V; ++r)
                        worse(e_out, at(OUT)[t * VD + h * V + r], o[r] / std::sqrt(ss / V + eps) * at(NO)[h * V + r], 1);
                }
        // Hors des deux mémoires, rien ne doit bouger : state y garde la valeur de départ.
        for (size_t i = 0; i < state.size(); ++i) worse(e_state, at(ST)[i], state[i], 1);
        const std::string of = " (" + std::to_string(d) + ", " + std::to_string(H) + " heads of " + std::to_string(V) + "x"
            + std::to_string(S) + ", " + std::to_string(N) + " updates): largest error ";
        check(e_read < 1e-4, "streams_read" + of + sci(e_read));
        check(e_write < 1e-5, "streams_write" + of + sci(e_write));
        check(e_square < 1e-4, "clamped_square" + of + sci(e_square));
        check(e_norm < 1e-5, "layer_norm" + of + sci(e_norm));
        check(e_state < 1e-5, "delta_product memories" + of + sci(e_state));
        check(e_out < 1e-4, "delta_product outputs" + of + sci(e_out));
    }

    // Le flux élargi et les suites de mots de Qwen 4, contre les formules de cpu_qwen4.cpp en double précision.
    void test_hyper(metal_device& gpu, unsigned d)
    {
        const unsigned T = 11, H = 4, rank = 24, lw = rank + H, S = H * d, taps = 4, dil = 3, kept = (taps - 1) * dil;
        const double eps = 1e-6;
        metal_device::commands::hyper_layout l{ d, H, rank, lw, static_cast<float>(eps) };
        const metal_device::commands::ngram_layout n{ S, taps, dil, 0 };
        auto fill = [&](size_t count, float a) {
            metal_buffer b = gpu.allocate(sizeof(float) * count);
            float* p = static_cast<float*>(b.contents());
            for (size_t i = 0; i < count; ++i) p[i] = uniform(-a, a);
            return b;
        };
        auto at = [](metal_buffer& b) { return static_cast<float*>(b.contents()); };
        metal_buffer X = fill(T * S, 3), W = fill(S, 1.5f), HN = fill(T * S, 1), LO = fill(T * lw, 20),
            INJ = fill(T * H, 1), MIX = fill(T * S, 4), Y = fill(T * d, 1), KEY = fill(T * S, 1), V = fill(T * d, 2),
            G = fill(T * S, 1), HIST = fill(kept * S, 1), CONV = fill(S * taps, 1), K1 = fill(kept * S, 1),
            K2 = fill(kept * S, 1);
        // Une copie nulle, dont la porte n'a pas de signe, et une autre très petite.
        for (unsigned i = 0; i < d; ++i) at(KEY)[i] = 0, at(X)[d + i] *= 1e-4f;
        const std::vector<float> x(at(X), at(X) + T * S), lo(at(LO), at(LO) + T * lw);
        const float *w = at(W), *mix = at(MIX), *key = at(KEY), *v = at(V), *hist = at(HIST), *conv = at(CONV);
        auto c = gpu.begin();
        c->hyper_norm(X, W, HN, T, l);
        c->hyper_act(LO, INJ, T, l);
        c->hyper_mix(HN, MIX, Y, T, l);
        c->ngram_gate(KEY, HN, V, G, T, l);
        c->hyper_write(X, INJ, Y, T, l);
        c->ngram_conv(X, G, HIST, HN, CONV, T, n);
        c->ngram_keep(HIST, HN, K1, 2, n);
        c->ngram_keep(HIST, HN, K2, T, n);
        c->finish();

        double e_norm = 0, e_act = 0, e_mix = 0, e_gate = 0, e_x = 0;
        bool keeps = true;
        // Écrit de sorte qu'une erreur qui n'est pas un nombre reste et fasse échouer le test.
        auto worse = [](double& worst, double got, double want, double scale) {
            const double e = std::fabs(got - want) / scale;
            if (!(e <= worst)) worst = e;
        };
        auto sig = [](double a) { return 1.0 / (1.0 + std::exp(-a)); };
        std::vector<double> hn(T * S), inj(T * H), y(T * d), g(T * S);
        for (unsigned t = 0; t < T; ++t)
        {
            for (unsigned s = 0; s < H; ++s)
            {
                const size_t o = t * S + s * d;
                double ss = 0;
                for (unsigned i = 0; i < d; ++i) ss += static_cast<double>(x[o + i]) * x[o + i];
                const double scale = 1.0 / std::sqrt(ss / d + eps);
                for (unsigned i = 0; i < d; ++i)
                {
                    hn[o + i] = x[o + i] * scale * w[s * d + i];
                    worse(e_norm, at(HN)[o + i], hn[o + i], std::fabs(hn[o + i]) + 1e-3);
                }
            }
            for (unsigned k = 0; k < rank; ++k)
            {
                const double a = lo[t * lw + k] / static_cast<double>(H);
                worse(e_act, at(LO)[t * lw + k], a * sig(a), std::fabs(a * sig(a)) + 1e-3);
            }
            for (unsigned s = 0; s < H; ++s)
            {
                inj[t * H + s] = 2 * sig(lo[t * lw + rank + s] / static_cast<double>(H));
                worse(e_act, at(INJ)[t * H + s], inj[t * H + s], 1);
            }
            for (unsigned i = 0; i < d; ++i)
            {
                double a = 0;
                for (unsigned s = 0; s < H; ++s) a += sig(mix[t * S + s * d + i]) * hn[t * S + s * d + i];
                y[t * d + i] = a / H;
                worse(e_mix, at(Y)[t * d + i], y[t * d + i], 1);
            }
            for (unsigned s = 0; s < H; ++s)
            {
                const size_t o = t * S + s * d;
                double dot = 0;
                for (unsigned i = 0; i < d; ++i) dot += key[o + i] * hn[o + i];
                dot /= std::sqrt(static_cast<double>(d));
                const double mag = std::sqrt(std::max(std::fabs(dot), 1e-6));
                const double p = sig(dot > 0 ? mag : dot < 0 ? -mag : 0.0);
                for (unsigned i = 0; i < d; ++i)
                {
                    g[o + i] = p * v[t * d + i];
                    worse(e_gate, at(G)[o + i], g[o + i], 1);
                }
            }
        }
        auto window = [&](unsigned r, unsigned i) -> double { return r < kept ? hist[r * S + i] : hn[(r - kept) * S + i]; };
        for (unsigned t = 0; t < T; ++t)
            for (unsigned i = 0; i < S; ++i)
            {
                double a = 0;
                for (unsigned k = 0; k < taps; ++k) a += conv[i * taps + k] * window(t + k * dil, i);
                const double want = x[t * S + i] + inj[t * H + i / d] * y[t * d + i % d] + g[t * S + i] + a * sig(a);
                worse(e_x, at(X)[t * S + i], want, 1);
            }
        for (unsigned r = 0; r < kept; ++r)
            for (unsigned i = 0; i < S; ++i)
                keeps = keeps && std::fabs(at(K1)[r * S + i] - window(r + 2, i)) < 1e-4
                    && std::fabs(at(K2)[r * S + i] - window(r + T, i)) < 1e-4;
        const std::string of = " of 4 copies of " + std::to_string(d) + ": largest error ";
        check(e_norm < 1e-5, "hyper_norm" + of + sci(e_norm));
        check(e_act < 1e-5, "hyper_act" + of + sci(e_act));
        check(e_mix < 1e-5, "hyper_mix" + of + sci(e_mix));
        check(e_gate < 1e-4, "ngram_gate" + of + sci(e_gate));
        check(e_x < 1e-4, "hyper_write and ngram_conv" + of + sci(e_x));
        check(keeps, "ngram_keep of rows of " + std::to_string(S) + ", after 2 and " + std::to_string(T) + " tokens");
    }

    /*
        L'attention à index de Qwen 4 (9.19.1) : une séquence de L positions dont une passe calcule les T dernières, à
        partir d'une position qui n'est pas forcément le début d'un groupe.  signed_heads : Mistral 5, des groupes d'une
        position et un poids signé par tête, dont la note est rangée en entier.  La référence suit cpu_qwen4.cpp, en double
        précision pour l'attention.
    */
    void test_index_attention(metal_device& gpu, kv_format format, long hd, unsigned rep, long L, unsigned T,
        unsigned budget, bool ties, bool signed_heads = false)
    {
        const bool q8 = format == kv_format::q8;
        const long heads = 2, B = 16, ID = 128, IH = 4, G = signed_heads ? 1 : 4, layer = 1, P0 = L - T;
        const unsigned H = static_cast<unsigned>(heads) * rep;
        const std::string of = std::string(q8 ? " q8" : " f16") + ", heads of " + std::to_string(hd) + ", rep "
            + std::to_string(rep) + ", " + std::to_string(T) + " tokens up to " + std::to_string(L) + ", "
            + std::to_string(budget) + " groups" + (ties ? ", ties" : "") + (signed_heads ? ", signed heads" : "");

        // Les clés de l'index : la moyenne des groupes achevés et les dernières lignes gardées.
        std::vector<float> index_keys(static_cast<size_t>(L * ID));
        for (auto& v : index_keys) v = uniform(-1.0f, 1.0f);
        metal_buffer TAIL = gpu.allocate(sizeof(float) * G * ID), IK = gpu.allocate(sizeof(float) * T * ID);
        const long done = L / G - P0 / G;
        metal_buffer MEAN = gpu.allocate(sizeof(float) * std::max(1L, done) * ID);
        for (long p = std::max(0L, P0 - G); p < P0; ++p)
            std::copy_n(index_keys.data() + p * ID, ID, static_cast<float*>(TAIL.contents()) + p % G * ID);
        std::copy_n(index_keys.data() + P0 * ID, T * ID, static_cast<float*>(IK.contents()));

        // Les clés des groupes, déjà normalisées, et les requêtes ; ties : beaucoup de groupes de même clé.
        const long nb = L / G;
        metal_buffer GK = gpu.allocate(sizeof(float) * nb * ID), IQ = gpu.allocate(sizeof(float) * T * IH * ID);
        float* gk = static_cast<float*>(GK.contents());
        float* iq = static_cast<float*>(IQ.contents());
        for (long i = 0; i < nb * ID; ++i) gk[i] = uniform(-1.0f, 1.0f);
        if (ties)
            for (long b = 7; b < nb; ++b) std::copy_n(gk + b % 7 * ID, ID, gk + b * ID);
        for (long i = 0; i < T * IH * ID; ++i) iq[i] = uniform(-1.0f, 1.0f);
        // Un token sur trois n'a que des poids négatifs ; un sur trois, que des zéros négatifs : tout est à égalité.
        metal_buffer IW = gpu.allocate(sizeof(float) * T * IH);
        float* iw = static_cast<float*>(IW.contents());
        for (long i = 0; i < T * IH; ++i)
            iw[i] = i / IH % 3 == 1 ? uniform(-1.0f, -0.1f) : i / IH % 3 == 2 ? -0.0f : uniform(-1.0f, 1.0f);
        const metal_view weights = IW;

        metal_device::commands::index_layout x;
        x.width = ID;
        x.heads = IH;
        x.group = G;
        x.budget = budget;
        x.first = static_cast<uint32_t>(P0);
        x.count = T;
        x.stride = static_cast<uint32_t>(nb);

        // Le cache des clés et valeurs, écrit par le processeur.
        kv_pool pool(2, heads, hd, B, 64 * 1024 * 1024, format);
        std::vector<int> blocks;
        for (long p = 0; p < L; p += B) blocks.push_back(pool.allocate());
        size_t region_offset = 0;
        metal_buffer region = gpu.wrap(pool.region(), pool.region_bytes(), region_offset);
        check(region.valid() && region_offset == 0, "the region of the pool of the indexed attention");
        if (!region.valid()) return;
        std::vector<float> row(static_cast<size_t>(hd)), kd(static_cast<size_t>(L * heads * hd)), vd(kd.size());
        for (long p = 0; p < L; ++p)
            for (long h = 0; h < heads; ++h)
                for (const bool value : { false, true })
                {
                    const int b = blocks[static_cast<size_t>(p / B)];
                    const long r = p % B;
                    auto* slab = value ? pool.values(b, layer, h) : pool.keys(b, layer, h);
                    float* back = (value ? vd : kd).data() + (p * heads + h) * hd;
                    for (auto& v : row) v = uniform(-2.0f, 2.0f);
                    if (q8)
                    {
                        uint16_t* s = (value ? pool.value_scales(b, layer, h) : pool.key_scales(b, layer, h)) + r * (hd / 32);
                        int8_t* to = reinterpret_cast<int8_t*>(slab) + r * hd;
                        qk_float_to_q8_row(row.data(), to, s, hd);
                        qk_q8_to_float_row(to, s, back, hd);
                    }
                    else
                    {
                        uint16_t* to = reinterpret_cast<uint16_t*>(slab) + r * hd;
                        qk_float_to_half_row(row.data(), to, hd);
                        qk_half_to_float_row(to, back, hd);
                    }
                }
        metal_device::commands::kv_layout layout;
        layout.hd = hd;
        layout.heads = heads;
        layout.positions = B;
        layout.q8 = q8;
        layout.block_stride = pool.block_offset(1);
        layout.k_slab = pool.slab_offset(false, layer, 0);
        layout.v_slab = pool.slab_offset(true, layer, 0);
        layout.head_stride = pool.slab_offset(false, layer, 1) - pool.slab_offset(false, layer, 0);
        layout.scales = pool.scales_offset(false, layer, 0) - pool.slab_offset(false, layer, 0);

        const unsigned q_stride = H * static_cast<unsigned>(hd) + 32, table_stride = static_cast<unsigned>(blocks.size());
        metal_buffer Q = gpu.allocate(sizeof(float) * q_stride * T), LEN = gpu.allocate(sizeof(int) * T);
        metal_buffer TABLE = gpu.allocate(sizeof(int) * table_stride * T);
        metal_buffer SCORES = gpu.allocate(sizeof(float) * nb * T), PICKED = gpu.allocate(sizeof(int) * budget * T);
        metal_buffer C1 = gpu.allocate(sizeof(float) * q_stride * T), CN = gpu.allocate(sizeof(float) * q_stride * T);
        float* q = static_cast<float*>(Q.contents());
        for (size_t i = 0; i < static_cast<size_t>(q_stride) * T; ++i) q[i] = uniform(-0.1f, 0.1f);
        for (unsigned t = 0; t < T; ++t)
        {
            static_cast<int*>(LEN.contents())[t] = static_cast<int>(P0 + t + 1);
            std::copy(blocks.begin(), blocks.end(), static_cast<int*>(TABLE.contents()) + t * table_stride);
        }
        const unsigned most = budget * G + G - 1;
        const unsigned parts = (most + metal_device::attention_part - 1) / metal_device::attention_part;
        metal_buffer PART = gpu.allocate(sizeof(float) * T * H * parts * (hd + 2));
        {
            auto c = gpu.begin();
            c->index_groups(TAIL, IK, MEAN, x);
            c->index_keep(TAIL, IK, TAIL, x);
            c->index_select(IQ, GK, LEN, SCORES, PICKED, T, x, signed_heads ? &weights : nullptr);
            c->attention_groups(Q, region, TABLE, LEN, PICKED, table_stride, T, rep, 1, q_stride, PART, C1, layout, x, most);
            c->attention_groups(Q, region, TABLE, LEN, PICKED, table_stride, T, rep, parts, q_stride, PART, CN, layout, x);
            c->finish();
        }

        double e_mean = 0;
        for (long g = 0; g < done; ++g)
            for (long e = 0; e < ID; ++e)
            {
                float sum = 0;
                for (long m = 0; m < G; ++m) sum += index_keys[static_cast<size_t>(((P0 / G + g) * G + m) * ID + e)];
                e_mean = std::max(e_mean, std::fabs(static_cast<double>(static_cast<float*>(MEAN.contents())[g * ID + e]) - sum / G));
            }
        check(e_mean < 1e-6, "index_groups" + of + ": " + std::to_string(done) + " groups, largest error " + sci(e_mean));
        bool kept = true;
        for (long p = std::max(0L, L - G); p < L; ++p)
            kept = kept && std::equal(index_keys.begin() + p * ID, index_keys.begin() + (p + 1) * ID,
                static_cast<float*>(TAIL.contents()) + p % G * ID);
        check(kept, "index_keep" + of);

        // Le choix, d'après les notes du GPU : les deux calculs arrondissent autrement, et l'ordre seul se juge ici.
        double e_score = 0, e_one = 0, e_parts = 0;
        long wrong = 0;
        for (unsigned t = 0; t < T; ++t)
        {
            const long length = P0 + t + 1, complete = length / G, k = std::min<long>(budget, complete);
            std::vector<float> s(static_cast<size_t>(nb));
            std::memcpy(s.data(), static_cast<const float*>(SCORES.contents()) + t * nb, sizeof(float) * s.size());
            if (signed_heads)
                for (float& v : s)
                {
                    const uint32_t bits = std::bit_cast<uint32_t>(v);
                    v = std::bit_cast<float>(bits >> 31 ? bits & 0x7fffffffu : ~bits);
                }
            for (long b = 0; b < complete; ++b)
            {
                double sum = 0, mag = 0;
                for (long h = 0; h < IH; ++h)
                {
                    double d = 0;
                    for (long e = 0; e < ID; ++e)
                    {
                        const double m = static_cast<double>(iq[(t * IH + h) * ID + e]) * gk[b * ID + e];
                        d += m;
                        mag += std::fabs(m);
                    }
                    sum += std::max(0.0, d) * (signed_heads ? static_cast<double>(iw[t * IH + h]) : 1.0);
                }
                e_score = std::max(e_score, std::fabs(s[static_cast<size_t>(b)] - sum) / mag);
            }
            std::vector<long> order(static_cast<size_t>(complete));
            for (long b = 0; b < complete; ++b) order[static_cast<size_t>(b)] = b;
            std::stable_sort(order.begin(), order.end(), [&](long a, long b) { return s[static_cast<size_t>(a)] > s[static_cast<size_t>(b)]; });
            order.resize(static_cast<size_t>(k));
            std::sort(order.begin(), order.end());
            const int* picked = static_cast<const int*>(PICKED.contents()) + t * budget;
            for (long i = 0; i < k; ++i) wrong += picked[i] != order[static_cast<size_t>(i)];

            std::vector<long> seen;
            for (long b : order)
                for (long m = 0; m < G; ++m) seen.push_back(b * G + m);
            for (long p = complete * G; p < length; ++p) seen.push_back(p);
            std::vector<double> w(seen.size());
            for (unsigned hq = 0; hq < H; ++hq)
            {
                const long h = hq / rep;
                const float* qr = q + t * q_stride + hq * hd;
                double mx = -1e300, sum = 0;
                for (size_t i = 0; i < seen.size(); ++i)
                {
                    double d = 0;
                    for (long e = 0; e < hd; ++e)
                        d += static_cast<double>(qr[e]) * kd[static_cast<size_t>((seen[i] * heads + h) * hd + e)];
                    mx = std::max(mx, w[i] = d);
                }
                for (auto& v : w) sum += v = std::exp(v - mx);
                std::vector<double> o(static_cast<size_t>(hd)), mag(static_cast<size_t>(hd));
                for (size_t i = 0; i < seen.size(); ++i)
                    for (long e = 0; e < hd; ++e)
                    {
                        const double v = w[i] / sum * vd[static_cast<size_t>((seen[i] * heads + h) * hd + e)];
                        o[static_cast<size_t>(e)] += v;
                        mag[static_cast<size_t>(e)] += std::fabs(v);
                    }
                for (long e = 0; e < hd; ++e)
                {
                    const size_t at = static_cast<size_t>(t) * q_stride + hq * hd + e, i = static_cast<size_t>(e);
                    e_one = std::max(e_one, std::fabs(static_cast<const float*>(C1.contents())[at] - o[i]) / (mag[i] + 1e-6));
                    e_parts = std::max(e_parts, std::fabs(static_cast<const float*>(CN.contents())[at] - o[i]) / (mag[i] + 1e-6));
                }
            }
        }
        check(e_score < 1e-6, "index_scores" + of + ": largest error " + sci(e_score));
        check(wrong == 0, "index_select" + of + ": " + std::to_string(wrong) + " groups apart");
        check(e_one < 1e-4, "attention_groups" + of + ", in one part: largest error " + sci(e_one));
        check(e_parts < 1e-4, "attention_groups" + of + ", in " + std::to_string(parts) + " parts: largest error " + sci(e_parts));
    }

    void test_norm_rope_gate(metal_device& gpu)
    {
        // Des lignes de 2560 valeurs, puis des têtes de 128 normalisées sur place.
        for (unsigned width : { 2560u, 128u })
        {
            const unsigned rows = 5, stride = width + 16;
            metal_buffer X = gpu.allocate(sizeof(float) * stride * rows), G = gpu.allocate(sizeof(float) * width);
            float* x = static_cast<float*>(X.contents());
            float* g = static_cast<float*>(G.contents());
            for (size_t i = 0; i < stride * rows; ++i) x[i] = uniform(-3.0f, 3.0f);
            for (unsigned i = 0; i < width; ++i) g[i] = uniform(0.5f, 1.5f);
            const std::vector<float> in(x, x + stride * rows);
            auto c = gpu.begin();
            c->rms_norm(X, G, X, rows, width, stride, stride, 1e-6f);
            c->finish();
            double worst = 0;
            for (unsigned r = 0; r < rows; ++r)
            {
                double ss = 0;
                for (unsigned i = 0; i < width; ++i) ss += static_cast<double>(in[r * stride + i]) * in[r * stride + i];
                const double scale = 1.0 / std::sqrt(ss / width + 1e-6);
                for (unsigned i = 0; i < width; ++i)
                {
                    const double e = in[r * stride + i] * scale * g[i];
                    worst = std::max(worst, std::fabs(x[r * stride + i] - e) / (std::fabs(e) + 1e-3));
                }
            }
            check(worst < 1e-5, "rms_norm of rows of " + std::to_string(width) + ", in place: largest error "
                + sci(worst));
        }
        // Les positions rotatives, neox et par paires, sur 3 tokens de 4 têtes de 128 valeurs, 48 paires
        // tournées.
        for (bool neox : { true, false })
        {
            const unsigned tokens = 3, heads = 4, hd = 128, half = 48, stride = heads * hd, cs_stride = 2 * half + 4;
            metal_buffer X = gpu.allocate(sizeof(float) * stride * tokens), CS = gpu.allocate(sizeof(float) * cs_stride * tokens);
            float* x = static_cast<float*>(X.contents());
            float* cs = static_cast<float*>(CS.contents());
            for (size_t i = 0; i < stride * tokens; ++i) x[i] = uniform(-1.0f, 1.0f);
            for (unsigned t = 0; t < tokens; ++t)
                for (unsigned i = 0; i < half; ++i)
                {
                    const float a = uniform(0.0f, 6.28f);
                    cs[t * cs_stride + i] = std::cos(a);
                    cs[t * cs_stride + half + i] = std::sin(a);
                }
            std::vector<float> e(x, x + stride * tokens);
            for (unsigned t = 0; t < tokens; ++t)
                for (unsigned h = 0; h < heads; ++h)
                    for (unsigned i = 0; i < half; ++i)
                    {
                        float* r = e.data() + t * stride + h * hd;
                        const unsigned i0 = neox ? i : 2 * i, i1 = neox ? i + half : 2 * i + 1;
                        const float c0 = cs[t * cs_stride + i], s0 = cs[t * cs_stride + half + i];
                        const float x0 = r[i0], x1 = r[i1];
                        r[i0] = x0 * c0 - x1 * s0;
                        r[i1] = x0 * s0 + x1 * c0;
                    }
            auto c = gpu.begin();
            c->rope(X, CS, tokens, heads, hd, half, neox, stride, cs_stride);
            c->finish();
            double worst = 0;
            for (size_t i = 0; i < e.size(); ++i) worst = std::max(worst, static_cast<double>(std::fabs(x[i] - e[i])));
            check(worst < 1e-6, std::string("rope ") + (neox ? "neox" : "in pairs") + ": largest error "
                + sci(worst));
        }
        // La porte du bloc feed-forward, et un biais.
        {
            const unsigned n = 9728;
            metal_buffer A = gpu.allocate(sizeof(float) * n), B = gpu.allocate(sizeof(float) * n);
            float* a = static_cast<float*>(A.contents());
            float* b = static_cast<float*>(B.contents());
            for (unsigned i = 0; i < n; ++i)
            {
                a[i] = uniform(-8.0f, 8.0f);
                b[i] = uniform(-2.0f, 2.0f);
            }
            std::vector<float> e(a, a + n);
            const std::vector<float> b_before(b, b + n);
            qk_silu_mul(e.data(), b, n);
            auto c = gpu.begin();
            c->silu_mul(A, B, n);
            // Puis les portes ajoutées aux 1000 premières valeurs de up, comme un biais de 1000 valeurs
            // sur 1 ligne.
            c->add_bias(B, A, 1000, 1000, 1);
            c->finish();
            double worst = 0;
            for (unsigned i = 0; i < n; ++i) worst = std::max(worst, std::fabs(a[i] - e[i]) / (std::fabs(e[i]) + 1e-3));
            bool bias = true;
            for (unsigned i = 0; i < n; ++i) bias = bias && b[i] == (i < 1000 ? b_before[i] + a[i] : b_before[i]);
            check(worst < 1e-5, "silu_mul: largest error " + sci(worst));
            check(bias, "add_bias: the bias added to its values, the others untouched");
        }
    }

    /*
        Les clés et valeurs d'une séquence de L positions dans un pool de blocs de 16 positions : le
        processeur écrit les L - T premières, le GPU les T dernières ; puis l'attention des T tokens,
        chacun sur les positions jusqu'à la sienne, comparée à une somme en double précision sur les
        clés et valeurs telles que le pool les contient.  Des têtes de 128 valeurs, 4 têtes de requête par tête
        de clés, et de 512 valeurs, 8 têtes de requête par tête de clés (Gemma 4) ; et des têtes de 256 valeurs
        dans un pool de têtes de 512 (pool_hd), comme les couches à fenêtre de Gemma 4, leurs échelles après 512
        valeurs.
    */
    /*
        rep : les têtes de requête par tête de clés ; 3, 6 ou 7 passent par regroup() de metal_device.mm (une tête de
        requête par groupe, kv_div), 1, 2, 4 et 8 par leurs noyaux.  temperature : les requêtes multipliées d'abord par un
        facteur par token dans prepare_queries (la température de l'attention de Mistral 3).  Fork pour macOS, 2026-11-22.
    */
    void test_attention(metal_device& gpu, kv_format format, long hd = 128, unsigned rep = 4, long pool_hd = 0,
        bool temperature = false, unsigned window = 0, float cap = 0)
    {
        if (pool_hd == 0) pool_hd = hd;
        const bool q8 = format == kv_format::q8;
        const long layers = 2, heads = 2, B = 16, L = 300, layer = 1;
        const unsigned T = 3, H = heads * static_cast<unsigned>(rep);
        kv_pool pool(layers, heads, pool_hd, B, 64 * 1024 * 1024, format);
        std::vector<int> blocks;
        for (long p = 0; p < L; p += B) blocks.push_back(pool.allocate());
        size_t region_offset = 0;
        metal_buffer region = gpu.wrap(pool.region(), pool.region_bytes(), region_offset);
        check(region.valid() && region_offset == 0, "the region of the pool taken by the GPU without copy");
        if (!region.valid()) return;

        metal_device::commands::kv_layout layout;
        layout.hd = hd;
        layout.heads = heads;
        layout.positions = B;
        layout.q8 = q8;
        layout.block_stride = pool.block_offset(1);
        layout.k_slab = pool.slab_offset(false, layer, 0);
        layout.v_slab = pool.slab_offset(true, layer, 0);
        layout.head_stride = pool.slab_offset(false, layer, 1) - pool.slab_offset(false, layer, 0);
        layout.scales = pool.scales_offset(false, layer, 0) - pool.slab_offset(false, layer, 0);
        // La fenêtre glissante (Gemma 3) : le token de longueur seen voit ses window dernières positions.
        layout.window = window;
        // Le plafond doux des scores (Olala) : chaque chemin de l'attention doit l'appliquer, ou refuser.
        layout.cap = cap;

        std::vector<float> keys(L * heads * hd), values(L * heads * hd);
        for (auto& v : keys) v = uniform(-2.0f, 2.0f);
        for (auto& v : values) v = uniform(-1.0f, 1.0f);
        // Le processeur écrit les premières positions comme le fait cpu_runtime::store_keys_values().
        auto cpu_store = [&](long p, long h, int8_t* kq, uint16_t* ks, int8_t* vq, uint16_t* vs, uint16_t* kh,
                             uint16_t* vh) {
            const float* k = keys.data() + (p * heads + h) * hd;
            const float* v = values.data() + (p * heads + h) * hd;
            if (q8)
            {
                std::vector<float> rotated(k, k + hd), rotated_v(v, v + hd);
                qk_rotate_row(rotated.data(), hd);
                qk_rotate_row(rotated_v.data(), hd);
                qk_float_to_q8_row(rotated.data(), kq, ks, hd);
                qk_float_to_q8_row(rotated_v.data(), vq, vs, hd);
            }
            else
            {
                qk_float_to_half_row(k, kh, hd);
                qk_float_to_half_row(v, vh, hd);
            }
        };
        for (long p = 0; p < L - T; ++p)
            for (long h = 0; h < heads; ++h)
            {
                const int b = blocks[p / B];
                const long r = p % B;
                cpu_store(p, h, reinterpret_cast<int8_t*>(pool.keys(b, layer, h)) + r * hd,
                    pool.key_scales(b, layer, h) + r * (hd / 32),
                    reinterpret_cast<int8_t*>(pool.values(b, layer, h)) + r * hd,
                    pool.value_scales(b, layer, h) + r * (hd / 32),
                    reinterpret_cast<uint16_t*>(pool.keys(b, layer, h)) + r * hd,
                    reinterpret_cast<uint16_t*>(pool.values(b, layer, h)) + r * hd);
            }
        // Le GPU écrit les T dernières, et le processeur ce qu'il aurait écrit, pour la comparaison.
        metal_buffer K = gpu.allocate(sizeof(float) * T * heads * hd), V = gpu.allocate(sizeof(float) * T * heads * hd);
        metal_buffer BL = gpu.allocate(sizeof(int) * T), RW = gpu.allocate(sizeof(int) * T);
        for (unsigned t = 0; t < T; ++t)
        {
            const long p = L - T + t;
            std::memcpy(static_cast<float*>(K.contents()) + t * heads * hd, keys.data() + p * heads * hd, sizeof(float) * heads * hd);
            std::memcpy(static_cast<float*>(V.contents()) + t * heads * hd, values.data() + p * heads * hd, sizeof(float) * heads * hd);
            static_cast<int*>(BL.contents())[t] = blocks[p / B];
            static_cast<int*>(RW.contents())[t] = static_cast<int>(p % B);
        }
        {
            auto c = gpu.begin();
            c->kv_store(K, V, heads * hd, region, BL, RW, T, layout);
            c->finish();
        }
        long differ = 0, scales_differ = 0, compared = 0;
        for (unsigned t = 0; t < T; ++t)
            for (long h = 0; h < heads; ++h)
            {
                const long p = L - T + t;
                const int b = blocks[p / B];
                const long r = p % B;
                std::vector<int8_t> kq(hd), vq(hd);
                std::vector<uint16_t> ks(hd / 32), vs(hd / 32), kh(hd), vh(hd);
                cpu_store(p, h, kq.data(), ks.data(), vq.data(), vs.data(), kh.data(), vh.data());
                if (q8)
                {
                    const int8_t* gk = reinterpret_cast<const int8_t*>(pool.keys(b, layer, h)) + r * hd;
                    const int8_t* gv = reinterpret_cast<const int8_t*>(pool.values(b, layer, h)) + r * hd;
                    for (long i = 0; i < hd; ++i)
                    {
                        differ += std::abs(gk[i] - kq[i]) > 1 || std::abs(gv[i] - vq[i]) > 1;
                        compared += 2;
                    }
                    for (long g = 0; g < hd / 32; ++g)
                        scales_differ += pool.key_scales(b, layer, h)[r * (hd / 32) + g] != ks[g]
                            || pool.value_scales(b, layer, h)[r * (hd / 32) + g] != vs[g];
                }
                else
                {
                    const uint16_t* gk = reinterpret_cast<const uint16_t*>(pool.keys(b, layer, h)) + r * hd;
                    const uint16_t* gv = reinterpret_cast<const uint16_t*>(pool.values(b, layer, h)) + r * hd;
                    for (long i = 0; i < hd; ++i)
                    {
                        differ += gk[i] != kh[i] || gv[i] != vh[i];
                        compared += 2;
                    }
                }
            }
        check(differ == 0 && scales_differ == 0, std::string("kv_store ") + (q8 ? "q8" : "f16") + ", heads of "
            + std::to_string(hd) + (pool_hd != hd ? " in a pool of " + std::to_string(pool_hd) : std::string()) + ": "
            + std::to_string(differ) + " of " + std::to_string(compared) + " values and " + std::to_string(scales_differ)
            + " scales apart from the processor");

        // L'attention des T tokens, les requêtes préparées par le GPU.
        const unsigned q_stride = H * hd + 32;
        const float scale = 1.0f / std::sqrt(static_cast<float>(hd));
        metal_buffer Q = gpu.allocate(sizeof(float) * q_stride * T), C = gpu.allocate(sizeof(float) * q_stride * T);
        metal_buffer LEN = gpu.allocate(sizeof(int) * T), TABLE = gpu.allocate(sizeof(int) * blocks.size() * T);
        float* q = static_cast<float*>(Q.contents());
        for (size_t i = 0; i < q_stride * T; ++i) q[i] = uniform(-1.0f, 1.0f);
        const std::vector<float> queries(q, q + q_stride * T);
        const unsigned table_stride = static_cast<unsigned>(blocks.size());
        for (unsigned t = 0; t < T; ++t)
        {
            static_cast<int*>(LEN.contents())[t] = static_cast<int>(L - T + t + 1);
            for (size_t j = 0; j < blocks.size(); ++j) static_cast<int*>(TABLE.contents())[t * table_stride + j] = blocks[j];
        }
        const unsigned parts = static_cast<unsigned>((L + metal_device::attention_part - 1) / metal_device::attention_part);
        metal_buffer PART = gpu.allocate(sizeof(float) * T * heads * parts * rep * (hd + 2));
        // La même attention par les tuiles des prompts (attention_tiles), tile_tokens tokens au plus par tuile.
        metal_buffer CT = gpu.allocate(sizeof(float) * q_stride * T), TILES = gpu.allocate(sizeof(int) * 2 * T);
        const unsigned per_tile = gpu.tile_tokens(rep, static_cast<unsigned>(hd));
        unsigned n_tiles = 0;
        for (unsigned t = 0; per_tile > 0 && t < T; t += per_tile, ++n_tiles)
        {
            static_cast<int*>(TILES.contents())[2 * n_tiles] = static_cast<int>(t);
            static_cast<int*>(TILES.contents())[2 * n_tiles + 1] = static_cast<int>(std::min(per_tile, T - t));
        }
        // Les facteurs de la température, différents pour chaque token.
        metal_buffer FAC = gpu.allocate(sizeof(float) * T);
        for (unsigned t = 0; t < T; ++t) static_cast<float*>(FAC.contents())[t] = temperature ? 1.0f + 0.25f * t : 1.0f;
        const metal_view fac(FAC);
        {
            auto c = gpu.begin();
            c->prepare_queries(Q, T, H, hd, q_stride, scale, q8, temperature ? &fac : nullptr);
            c->attention(Q, region, TABLE, LEN, table_stride, T, rep, parts, q_stride, PART, C, layout);
            c->attention_tiles(Q, region, TABLE, LEN, table_stride, TILES, n_tiles, rep, q_stride, CT, layout);
            c->finish();
        }
        // La même attention par attention_flat (les clés et valeurs rangées en demi-précision, l'attention de MLX), quand
        // le GPU a les accélérateurs et que les têtes s'y prêtent (64 ou 128 valeurs, sans fenêtre).
        metal_buffer QH = gpu.allocate(2 * q_stride * T), CF = gpu.allocate(sizeof(float) * q_stride * T);
        const size_t flat = metal_device::commands::flat_bytes(static_cast<unsigned>(L), static_cast<unsigned>(heads),
            static_cast<unsigned>(hd));
        metal_buffer KF = gpu.allocate(flat), VF = gpu.allocate(flat);
        bool flat_taken = false;
        // Aussi dans un pool de têtes plus larges (Gemma 4 : couches de 256 valeurs dans un pool de 512, Gulliver 7.13.0).
        {
            auto c = gpu.begin();
            c->to_half(Q, T, q_stride, q_stride, QH, q_stride);
            flat_taken = c->attention_flat(QH, region, TABLE, T, static_cast<unsigned>(L), H, q_stride, layout, KF, VF, CF);
            c->finish();
        }
        check(per_tile > 0, "tiles of the prompts for heads of " + std::to_string(hd) + ", rep " + std::to_string(rep));
        // La référence : les clés et valeurs telles que le pool les contient, développées, en double
        // précision ; worst pour attention(), worst_tiles pour attention_tiles().
        double worst = 0, worst_tiles = 0, worst_flat = 0;
        const float* ctx_flat = static_cast<const float*>(CF.contents());
        const float* ctx = static_cast<const float*>(C.contents());
        const float* ctx_tiles = static_cast<const float*>(CT.contents());
        for (unsigned t = 0; t < T; ++t)
            for (unsigned hq = 0; hq < H; ++hq)
            {
                const long h = hq / rep;
                std::vector<float> qr(queries.begin() + t * q_stride + hq * hd, queries.begin() + t * q_stride + hq * hd + hd);
                const float f = temperature ? 1.0f + 0.25f * t : 1.0f;
                for (auto& v : qr) v = v * f * scale;
                if (q8) qk_rotate_row(qr.data(), hd);
                const long seen = L - T + t + 1;
                std::vector<double> s(seen);
                double mx = -1e300;
                std::vector<float> kf(hd), vf(hd);
                std::vector<std::vector<float>> vals(seen, std::vector<float>(hd));
                const long from = window ? std::max(0L, seen - static_cast<long>(window)) : 0;
                for (long p = 0; p < from; ++p) s[p] = -1e300;
                for (long p = from; p < seen; ++p)
                {
                    const int b = blocks[p / B];
                    const long r = p % B;
                    if (q8)
                    {
                        qk_q8_to_float_row(reinterpret_cast<const int8_t*>(pool.keys(b, layer, h)) + r * hd,
                            pool.key_scales(b, layer, h) + r * (hd / 32), kf.data(), hd);
                        qk_q8_to_float_row(reinterpret_cast<const int8_t*>(pool.values(b, layer, h)) + r * hd,
                            pool.value_scales(b, layer, h) + r * (hd / 32), vals[p].data(), hd);
                    }
                    else
                    {
                        qk_half_to_float_row(reinterpret_cast<const uint16_t*>(pool.keys(b, layer, h)) + r * hd, kf.data(), hd);
                        qk_half_to_float_row(reinterpret_cast<const uint16_t*>(pool.values(b, layer, h)) + r * hd,
                            vals[p].data(), hd);
                    }
                    double d = 0;
                    for (long i = 0; i < hd; ++i) d += static_cast<double>(qr[i]) * kf[i];
                    if (cap > 0) d = cap * std::tanh(d / cap);
                    s[p] = d;
                    mx = std::max(mx, d);
                }
                double sum = 0;
                for (long p = from; p < seen; ++p) sum += std::exp(s[p] - mx);
                for (long i = 0; i < hd; ++i)
                {
                    double o = 0, mag = 0;
                    for (long p = from; p < seen; ++p)
                    {
                        const double w = std::exp(s[p] - mx) / sum;
                        o += w * vals[p][i];
                        mag += std::fabs(w * vals[p][i]);
                    }
                    worst = std::max(worst, std::fabs(ctx[t * q_stride + hq * hd + i] - o) / (mag + 1e-6));
                    worst_tiles = std::max(worst_tiles, std::fabs(ctx_tiles[t * q_stride + hq * hd + i] - o) / (mag + 1e-6));
                    if (flat_taken)
                        worst_flat = std::max(worst_flat, std::fabs(ctx_flat[t * q_stride + hq * hd + i] - o) / (mag + 1e-6));
                }
            }
        check(worst < 1e-4, std::string("attention ") + (q8 ? "q8" : "f16") + ", heads of " + std::to_string(hd)
            + (pool_hd != hd ? " in a pool of " + std::to_string(pool_hd) : std::string())
            + ", rep " + std::to_string(rep) + (temperature ? ", temperature" : "")
            + (window ? ", window " + std::to_string(window) : std::string())
            + (cap > 0 ? ", capped" : "") + ", over " + std::to_string(L)
            + " positions in blocks of " + std::to_string(B) + ", " + std::to_string(T) + " tokens: largest error "
            + sci(worst));
        // Les tuiles calculent en demi-précision (requêtes, clés, valeurs et poids du softmax), d'où la marge.
        check(worst_tiles < 1e-3, std::string("attention in tiles ") + (q8 ? "q8" : "f16") + ", heads of " + std::to_string(hd)
            + (pool_hd != hd ? " in a pool of " + std::to_string(pool_hd) : std::string())
            + ", rep " + std::to_string(rep) + (temperature ? ", temperature" : "") + (cap > 0 ? ", capped" : "")
            + ", " + std::to_string(n_tiles) + " tiles: largest error " + sci(worst_tiles));
        if (flat_taken)
            check(worst_flat < 1e-3, std::string("attention_flat ") + (q8 ? "q8" : "f16") + ", heads of " + std::to_string(hd)
                + (pool_hd != hd ? " in a pool of " + std::to_string(pool_hd) : std::string())
                + ", rep " + std::to_string(rep) + (temperature ? ", temperature" : "")
                + (window ? ", window " + std::to_string(window) : std::string()) + ": largest error " + sci(worst_flat));
        if (q8)
        {
            // Les sorties sur des valeurs tournées, remises en place par le GPU comme par qk_unrotate_row().
            std::vector<float> expected(ctx, ctx + T * q_stride);
            for (unsigned t = 0; t < T; ++t)
                for (unsigned hq = 0; hq < H; ++hq) qk_unrotate_row(expected.data() + t * q_stride + hq * hd, hd);
            {
                auto c = gpu.begin();
                c->restore_outputs(C, T, H, hd, q_stride);
                c->finish();
            }
            double apart = 0;
            for (unsigned i = 0; i < T * q_stride; ++i)
                apart = std::max(apart, static_cast<double>(std::fabs(ctx[i] - expected[i])));
            check(apart < 1e-5, "restore_outputs, heads of " + std::to_string(hd) + ": largest difference " + sci(apart) + " from the processor");
        }
    }
}

int main()
{
    std::string why;
    std::unique_ptr<metal_device> gpu = metal_device::open(why);
    if (!gpu)
    {
        const bool absent = why.rfind("no GPU", 0) == 0;
        std::printf("test_metal: %s, %s\n", absent ? "skipped" : "FAIL", why.c_str());
        return absent ? 0 : 1;
    }
    if (gpu->accelerator_note().find("do not compile") != std::string::npos)
    {
        std::printf("test_metal: FAIL, %s\n", gpu->accelerator_note().c_str());
        return 1;
    }
    std::printf("test_metal: %s, %d kernels\n", gpu->name().c_str(), gpu->kernel_count());
    test_matvec(*gpu, gulliver::ggml_type::Q4_K, "mv_q4_K");
    test_matvec(*gpu, gulliver::ggml_type::Q6_K, "mv_q6_K");
    test_matvec(*gpu, gulliver::ggml_type::Q4_K, "mv_q4_K", 1024);
    test_matvec(*gpu, gulliver::ggml_type::Q6_K, "mv_q6_K", 1024);
    test_matvec(*gpu, gulliver::ggml_type::Q5_K, "mv_q5_K", 1024);
    test_matvec(*gpu, gulliver::ggml_type::Q8_0, "mv_q8_0", 1024);
    test_matvec(*gpu, gulliver::ggml_type::Q5_0, "mv_q5_0", 1024);
    test_matvec(*gpu, gulliver::ggml_type::IQ4_XS, "mv_iq4_xs", 1024);
    // 4 096 lignes et 4 096 colonnes : mv_nax4_* (8.2.0).
    test_matvec(*gpu, gulliver::ggml_type::Q4_K, "mv_q4_K", 4096, 4096);
    test_matvec(*gpu, gulliver::ggml_type::Q6_K, "mv_q6_K", 4096, 4096);
    test_matvec(*gpu, gulliver::ggml_type::Q8_0, "mv_q8_0", 4096, 4096);
    test_matvec(*gpu, gulliver::ggml_type::IQ4_XS, "mv_iq4_xs", 4096, 4096);
    test_matvec2(*gpu, gulliver::ggml_type::Q4_K, "mv_q4_K");
    test_matvec2(*gpu, gulliver::ggml_type::Q6_K, "mv_q6_K");
    test_matvec2(*gpu, gulliver::ggml_type::IQ4_XS, "mv_iq4_xs");
    test_dequantize_gemm(*gpu, gulliver::ggml_type::Q4_K, "q4_K");
    test_dequantize_gemm(*gpu, gulliver::ggml_type::Q6_K, "q6_K");
    test_dequantize_gemm(*gpu, gulliver::ggml_type::IQ4_XS, "iq4_xs");
    test_half_gemm(*gpu, gulliver::ggml_type::Q4_K, "q4_K");
    test_half_gemm(*gpu, gulliver::ggml_type::Q5_K, "q5_K");
    test_half_gemm(*gpu, gulliver::ggml_type::Q6_K, "q6_K");
    test_half_gemm(*gpu, gulliver::ggml_type::Q8_0, "q8_0");
    test_half_gemm(*gpu, gulliver::ggml_type::Q5_0, "q5_0");
    test_half_gemm(*gpu, gulliver::ggml_type::IQ4_XS, "iq4_xs");
    test_matmul_id(*gpu, gulliver::ggml_type::Q4_K, "q4_K");
    test_matmul_id(*gpu, gulliver::ggml_type::Q5_K, "q5_K");
    test_matmul_id(*gpu, gulliver::ggml_type::Q6_K, "q6_K");
    test_matmul_id(*gpu, gulliver::ggml_type::Q8_0, "q8_0");
    test_matmul_id(*gpu, gulliver::ggml_type::Q5_0, "q5_0");
    test_matmul_id(*gpu, gulliver::ggml_type::IQ4_XS, "iq4_xs");
    // Q5_1, les experts « down » de Gemma 4 26B-A4B : produits groupés (et ceux des accélérateurs) et par case, sur
    // 704 colonnes comme les siens.
    test_matmul_id(*gpu, gulliver::ggml_type::Q5_1, "q5_1", false, 704);
    test_matmul_id(*gpu, gulliver::ggml_type::Q5_1, "q5_1", true, 704);
    for (auto f : { std::make_pair(gulliver::ggml_type::Q4_K, "q4_K"), std::make_pair(gulliver::ggml_type::Q5_K, "q5_K"),
             std::make_pair(gulliver::ggml_type::Q6_K, "q6_K"), std::make_pair(gulliver::ggml_type::Q8_0, "q8_0"),
             std::make_pair(gulliver::ggml_type::Q5_0, "q5_0"), std::make_pair(gulliver::ggml_type::IQ4_XS, "iq4_xs") })
        test_matmul_id(*gpu, f.first, f.second, true);
    // Les rangées longues gardent une ligne par simdgroup ; jusqu'à 1 024 colonnes, deux (mv_*_idn2).
    test_matmul_id(*gpu, gulliver::ggml_type::Q4_K, "q4_K", true, 1280);
    test_matmul_id(*gpu, gulliver::ggml_type::Q6_K, "q6_K", true, 1280);
    // Les experts de Mistral 5 (Gulliver 9.23.0) : « up » sur 768 colonnes, « down » sur 4 096.
    for (auto f : { std::make_pair(gulliver::ggml_type::Q2_K, "q2_K"), std::make_pair(gulliver::ggml_type::Q3_K, "q3_K"),
             std::make_pair(gulliver::ggml_type::IQ3_XXS, "iq3_xxs"), std::make_pair(gulliver::ggml_type::IQ3_S, "iq3_s"),
             std::make_pair(gulliver::ggml_type::IQ2_S, "iq2_s"), std::make_pair(gulliver::ggml_type::MXFP4, "mxfp4") })
        for (long cols : { 768, 4096 })
            for (bool step : { false, true }) test_matmul_id(*gpu, f.first, f.second, step, cols);
    test_matvec_f32(*gpu, 2048);
    test_matvec_f32(*gpu, 200);
    for (bool ta : { false, true })
        for (bool tb : { false, true }) test_gemm_transposes(*gpu, ta, tb);
    test_norm_rope_gate(*gpu);
    test_hyper(*gpu, 2048);
    test_hyper(*gpu, 100);
    test_mistral(*gpu, 3072, 24, 128, 64, 3, 0.0f);
    test_mistral(*gpu, 100, 3, 32, 20, 2, -0.5f);
    test_olala(*gpu, 1536, 48, 64, 128, 4, 64, 4, 4, 64, 8);
    test_olala(*gpu, 100, 3, 20, 36, 3, 13, 2, 2, 32, 3);
    // Un début de passe au milieu d'un groupe, moins de groupes que le budget, des notes égales, le vrai budget de 512.
    test_index_attention(*gpu, kv_format::q8, 256, 8, 303, 6, 20, false);
    test_index_attention(*gpu, kv_format::f16, 256, 8, 303, 6, 20, true);
    test_index_attention(*gpu, kv_format::q8, 128, 4, 30, 30, 5, false);
    test_index_attention(*gpu, kv_format::f16, 64, 2, 41, 1, 20, false);
    test_index_attention(*gpu, kv_format::q8, 256, 8, 3001, 5, 512, true);
    test_index_attention(*gpu, kv_format::q8, 256, 8, 301, 6, 80, false, true);
    test_index_attention(*gpu, kv_format::f16, 256, 8, 303, 9, 80, true, true);
    test_index_attention(*gpu, kv_format::q8, 64, 4, 30, 30, 20, false, true);
    test_index_attention(*gpu, kv_format::q8, 256, 8, 3001, 4, 2048, true, true);
    test_attention(*gpu, kv_format::q8);
    test_attention(*gpu, kv_format::f16);
    test_attention(*gpu, kv_format::q8, 512, 8);
    test_attention(*gpu, kv_format::f16, 512, 8);
    test_attention(*gpu, kv_format::q8, 256, 8, 512);
    test_attention(*gpu, kv_format::f16, 256, 8, 512);
    // Les couches à fenêtre de Gemma 4 : têtes de 256 dans un pool de 512, avec leur fenêtre (Gulliver 7.13.0).
    test_attention(*gpu, kv_format::q8, 256, 2, 512, false, 100);
    test_attention(*gpu, kv_format::f16, 256, 2, 512, false, 100);
    // Les regroupements sans noyau (Qwen2.5 : 6, 7 ; 3 pour la forme), et la température de l'attention (Mistral 3).
    test_attention(*gpu, kv_format::q8, 128, 7);
    test_attention(*gpu, kv_format::f16, 128, 6);
    test_attention(*gpu, kv_format::q8, 64, 3);
    test_attention(*gpu, kv_format::q8, 128, 4, 0, true);
    test_attention(*gpu, kv_format::f16, 128, 4, 0, true);
    // Des têtes de 256 valeurs dans une mémoire de têtes de 256 (Qwen 3.5, Gemma 3) : attention_flat_split.
    test_attention(*gpu, kv_format::q8, 256, 4);
    test_attention(*gpu, kv_format::f16, 256, 2);
    // Une fenêtre glissante qui coupe les positions vues (Gemma 3 : 1 024 ; ici 100 sur 300).
    test_attention(*gpu, kv_format::q8, 256, 4, 0, false, 100);
    test_attention(*gpu, kv_format::f16, 128, 4, 0, false, 100);
    // Le plafond doux des scores (Olala), assez bas pour mordre sur presque tous.
    test_attention(*gpu, kv_format::q8, 128, 4, 0, false, 0, 0.5f);
    test_attention(*gpu, kv_format::f16, 128, 4, 0, false, 0, 0.5f);
    /*
        Les pas non multiples de 16 octets (sujet 1.3, éprouvé le 2026-12-07) : MPS les accepte dans les quatre
        formes, avec la même justesse qu'alignés (8e-08), ce qui lève l'obstacle supposé de l'attention tête par
        tête.  **En dernier** : MPS n'est pas tenu de les accepter, et un refus d'une version future serait une
        assertion fatale — mieux vaut alors perdre ce cas seul que les cent qui précèdent.
    */
    for (bool ta : { false, true })
        for (bool tb : { false, true }) test_gemm_transposes(*gpu, ta, tb, false);
    std::printf(failures ? "test_metal: %d checks failed\n" : "test_metal: all checks passed\n", failures);
    return failures;
}
