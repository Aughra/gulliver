// Copyright (C) 2026 Cydral Technology (cydraltechnology@gmail.com)
// License: Boost Software License   See LICENSE.txt for the full license.
// Le GPU du Mac via Metal (portage macOS) : le choix des noyaux, leurs arguments et leurs grilles.  Les appels à Metal
// sont en Swift depuis Gulliver 7.45.0 (metal_device.swift ; avant : metal_device.mm), par leurs fonctions C, un geste
// à la fois (choisir un noyau, poser un tampon ou des octets, lancer une grille).

#include "metal_device.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <stdexcept>
#include <string>
#include <map>
#include <vector>
#include <unistd.h>

extern "C"
{
    void* gulliver_mtl_open(const char* source, const char* nax_source, const char* const* names, long count,
        const char* const* nax_names, long nax_count, char** why, long* why_size);
    void gulliver_mtl_release(void* gpu);
    char* gulliver_mtl_text(void* gpu, long which, long* size);
    uint64_t gulliver_mtl_number(void* gpu, long which);
    void* gulliver_mtl_allocate(void* gpu, long bytes, void** contents);
    void* gulliver_mtl_wrap(void* gpu, void* data, long bytes);
    void gulliver_mtl_buffer_release(void* buffer);
    void* gulliver_mtl_begin(void* gpu);
    void gulliver_mtl_commands_release(void* commands);
    void gulliver_mtl_use(void* commands, long k, bool nax, const char* name);
    void gulliver_mtl_bind(void* commands, void* buffer, long offset, long index);
    void gulliver_mtl_args(void* commands, const void* bytes, long length, long index);
    void gulliver_mtl_groups(void* commands, long x, long y, long z, long threads);
    void gulliver_mtl_groups_indirect(void* commands, void* buffer, long offset, long threads);
    void gulliver_mtl_grid(void* commands, long x, long y, long z);
    void gulliver_mtl_close(void* commands);
    void gulliver_mtl_gemm(void* commands, void* x, long x_offset, long rows, long inner, long x_stride, void* w,
        long w_offset, long cols, long w_stride, void* y, long y_offset, long y_stride, float alpha, float beta,
        bool ta, bool tb, bool half);
    void gulliver_mtl_gemm_batch(void* commands, void* x, long x_offset, long rows, long inner, long x_stride,
        long x_matrix, void* w, long w_offset, long cols, long w_stride, long w_matrix, void* y, long y_offset,
        long y_stride, long y_matrix, float alpha, float beta, bool ta, bool tb, long batch);
    void gulliver_mtl_flush(void* commands);
    char* gulliver_mtl_finish(void* commands, long* size);
    double gulliver_mtl_gpu_milliseconds(void* commands);
    double gulliver_mtl_gpu_busy_milliseconds(void* commands);
    long gulliver_mtl_gpu_gaps(void* commands, double* out, long max);
    bool gulliver_mtl_describe(char** name, long* name_size, uint64_t* memory, uint64_t* max_buffer, bool* unified);
}

namespace gulliver
{
    namespace
    {
        /*
            Les lectures larges du cache des clés et valeurs par les noyaux de l'attention (chantier Vitesse,
            2026-12-09) : seize éléments à la fois au lieu de quatre pour les clés, quatre au lieu d'un pour les
            valeurs.  GULLIVER_ATT_WIDE=0 garde l'ancien chemin, dans le même binaire, pour les mesures alternées.
        */
        const uint32_t att_wide = [] { const char* v = std::getenv("GULLIVER_ATT_WIDE"); return v && v[0] == '0' ? 0u : 1u; }();

        // Un texte rendu par Swift (malloc), copié puis libéré.
        std::string take(char* p, long n)
        {
            std::string s;
            if (p)
            {
                s.assign(p, static_cast<size_t>(n));
                std::free(p);
            }
            return s;
        }
    }


    namespace
    {
        // Le source des noyaux, embarqué par CMakeLists.txt (metal_kernels.inc.in).
        const char* const metal_source =
#include "metal_kernels.inc"
            ;

        // Les noyaux des accélérateurs neuronaux du M5, compilés à part en Metal 4 (metal_kernels_nax.metal).
        const char* const metal_nax_source =
#include "metal_kernels_nax.inc"
            ;
        // attention_nax, dans l'ordre (rep 1, 2, 4, 8) x (têtes de 64, 128 valeurs).
        const char* const nax_attention_names[] = { "attention_nax_1_64", "attention_nax_1_128", "attention_nax_2_64",
            "attention_nax_2_128", "attention_nax_4_64", "attention_nax_4_128", "attention_nax_8_64",
            "attention_nax_8_128", "attention_nax_1_256", "attention_nax_2_256", "attention_nax_4_256",
            "attention_nax_8_256", "mm_id_nax64_q4_K", "mm_id_nax64_q5_K", "mm_id_nax64_q6_K", "mm_id_nax64_q8_0",
            "mm_id_nax64_q5_0", "mm_id_nax64_q5_1", "mm_id_nax64_iq4_xs",
            "mm_id_nax64_q2_K", "mm_id_nax64_q3_K", "mm_id_nax64_iq3_xxs", "mm_id_nax64_iq3_s", "mm_id_nax64_iq2_s", "mm_id_nax64_mxfp4",
            "mv_nax_q4_K", "mv_nax_q6_K", "mv_nax_q5_K", "mv_nax_q8_0", "mv_nax_q5_0", "mv_nax_iq4_xs",
            "kv_gather", "attention_flat_64", "attention_flat_128", "attention_flat_split",
            "attention_flat_split_512", "mv_nax4_q4_K", "mv_nax4_q6_K", "mv_nax4_q5_K", "mv_nax4_q8_0", "mv_nax4_q5_0",
            "mv_nax4_iq4_xs" };
        // mm_id_nax, après les douze attention_nax : tuiles de 64 cases ; puis mv_nax, dans l'ordre des
        // formats des noyaux mv_*_n.
        const int nax_mm_id = 12, nax_mv = 25, nax_kv_gather = 31, nax_flat = 32, nax_mv4 = 36;
        // Les simdgroups d'une tuile d'attention_nax, 16 lignes de requête chacun (GULLIVER_NAX_SG pour les essais).
        unsigned nax_simdgroups()
        {
            static const unsigned n = [] {
                const char* v = std::getenv("GULLIVER_NAX_SG");
                const int k = v ? std::atoi(v) : 8;
                return static_cast<unsigned>(k == 2 || k == 4 ? k : 8);
            }();
            return n;
        }
        int nax_attention_index(unsigned rep, unsigned hd)
        {
            const int r = rep == 1 ? 0 : rep == 2 ? 1 : rep == 4 ? 2 : rep == 8 ? 3 : -1;
            if (r >= 0 && hd == 256 && !std::getenv("GULLIVER_NO_NAX256")) return 8 + r;
            const int h = hd == 64 ? 0 : hd == 128 ? 1 : -1;
            return r < 0 || h < 0 ? -1 : 2 * r + h;
        }

        // Les noyaux, dans l'ordre de l'énumération ci-dessous ; chacun doit se compiler en pipeline.
        // L'attention existe en une variante pour chaque regroupement des têtes de requête (1, 2, 4, 8) et
        // chaque largeur de tête (64, 128, 256 valeurs : 2, 4, 8 par voie ; 512 valeurs, 16 par voie, pour les
        // étapes de Gemma 4), dont le compilateur déroule les boucles.
        const char* const kernel_names[] = { "mv_q4_K_1", "mv_q6_K_1", "mv_q4_K_n", "mv_q6_K_n", "rms_norm", "add_bias", "silu_mul", "rope",
            "kv_store", "prepare_queries", "merge_attention", "dequant_q4_K", "dequant_q6_K",
            "mv_q5_K_1", "mv_q5_K_n", "mv_q8_0_1", "mv_q8_0_n", "gdn_conv", "gdn_l2norm", "gdn_gates", "gdn_delta",
            "gdn_norm", "split_gate", "sigmoid_mul",
            "mv_q4_K_id", "mv_q5_K_id", "mv_q6_K_id", "mv_q8_0_id", "mv_f32", "moe_route", "shared_gate", "moe_combine",
            "mv_q5_0_1", "mv_q5_0_n", "mv_q5_0_id",
            "dequant_q5_K", "dequant_q8_0", "dequant_q5_0",
            "moe_group", "moe_tiles", "mm_id_q4_K", "mm_id_q5_K", "mm_id_q6_K", "mm_id_q8_0", "mm_id_q5_0", "mm_id_q5_1", "mm_id_iq4_xs",
            "mm_id_q2_K", "mm_id_q3_K", "mm_id_iq3_xxs", "mm_id_iq3_s", "mm_id_iq2_s", "mm_id_mxfp4",
            "attention_part_1_2", "attention_part_1_4", "attention_part_1_8",
            "attention_part_2_2", "attention_part_2_4", "attention_part_2_8",
            "attention_part_4_2", "attention_part_4_4", "attention_part_4_8",
            "attention_part_8_2", "attention_part_8_4", "attention_part_8_8",
            "attention_mtile_1_64", "attention_mtile_1_128", "attention_mtile_1_256",
            "attention_mtile_2_64", "attention_mtile_2_128", "attention_mtile_2_256",
            "attention_mtile_4_64", "attention_mtile_4_128", "attention_mtile_4_256",
            "attention_mtile_8_64", "attention_mtile_8_128", "attention_mtile_8_256", "restore_outputs", "short_conv",
            "gelu_mul", "add_rows",
            "attention_part_1_16", "attention_part_2_16", "attention_part_4_16", "attention_part_8_16",
            "attention_mtile_1_512", "attention_mtile_2_512", "attention_mtile_4_512", "attention_mtile_8_512",
            "dequant_h_q4_K", "dequant_h_q5_K", "dequant_h_q6_K", "dequant_h_q8_0", "dequant_h_q5_0", "to_half",
            "attention_dec_1_64", "attention_dec_1_128", "attention_dec_2_64", "attention_dec_2_128",
            "attention_dec_4_64", "attention_dec_4_128", "attention_dec_8_64", "attention_dec_8_128",
            "attention_dec_1_256", "attention_dec_2_256", "attention_dec_4_256", "qk_norm_rope", "mv_q4_K_1l", "mv_q6_K_1l", "mv_q4_K_idl", "mv_q6_K_idl",
            "silu_mul_half", "mv_q4_K_idn2", "mv_q6_K_idn2", "mv_f32_v4", "copy_rows", "mv_q5_1_id",
            "mv_q4_K_e2", "mv_q6_K_e2", "queries_half",
            "mv_iq4_xs_1", "mv_iq4_xs_n", "mv_iq4_xs_id", "dequant_iq4_xs", "dequant_h_iq4_xs",
            "hyper_norm", "hyper_act", "hyper_mix", "hyper_write", "ngram_gate", "ngram_conv", "ngram_keep",
            "index_groups", "index_keep", "index_scores", "index_select",
            "attention_groups_1_64", "attention_groups_2_64", "attention_groups_4_64", "attention_groups_1_128", "attention_groups_2_128", "attention_groups_4_128",
            "attention_groups_1_256", "attention_groups_2_256", "attention_groups_4_256",
            "mv_q2_K_id", "mv_q3_K_id", "mv_iq3_xxs_id", "mv_iq3_s_id", "mv_iq2_s_id", "mv_mxfp4_id",
            "streams_read", "streams_write", "clamped_square", "layer_norm", "delta_product",
            "index_scores_weighted",
            "relu_square", "turn_towards", "mamba3", "factor_rows", "shift_rows", "heat_queries", "signal_gate",
            "level_rows", "raise_rows" };
        enum kernel_index
        {
            k_mv_q4_K, k_mv_q6_K, k_mv_q4_K_n, k_mv_q6_K_n, k_rms_norm, k_add_bias, k_silu_mul, k_rope, k_kv_store, k_prepare_queries,
            k_merge_attention, k_dequant_q4_K, k_dequant_q6_K,
            k_mv_q5_K, k_mv_q5_K_n, k_mv_q8_0, k_mv_q8_0_n, k_gdn_conv, k_gdn_l2norm, k_gdn_gates, k_gdn_delta,
            k_gdn_norm, k_split_gate, k_sigmoid_mul,
            k_mv_q4_K_id, k_mv_q5_K_id, k_mv_q6_K_id, k_mv_q8_0_id, k_mv_f32, k_moe_route, k_shared_gate, k_moe_combine,
            k_mv_q5_0, k_mv_q5_0_n, k_mv_q5_0_id,
            k_dequant_q5_K, k_dequant_q8_0, k_dequant_q5_0,
            k_moe_group, k_moe_tiles, k_mm_id_q4_K, k_mm_id_q5_K, k_mm_id_q6_K, k_mm_id_q8_0, k_mm_id_q5_0, k_mm_id_q5_1, k_mm_id_iq4_xs,
            k_mm_id_q2_K, k_mm_id_q3_K, k_mm_id_iq3_xxs, k_mm_id_iq3_s, k_mm_id_iq2_s, k_mm_id_mxfp4,
            k_attention_part, k_attention_mtile = k_attention_part + 12, k_restore_outputs = k_attention_mtile + 12,
            k_short_conv, k_gelu_mul, k_add_rows, k_attention_part_512, k_attention_mtile_512 = k_attention_part_512 + 4,
            k_dequant_h_q4_K = k_attention_mtile_512 + 4, k_dequant_h_q5_K, k_dequant_h_q6_K, k_dequant_h_q8_0,
            k_dequant_h_q5_0, k_to_half, k_attention_dec,
            k_qk_norm_rope = k_attention_dec + 11, k_mv_q4_K_1l, k_mv_q6_K_1l, k_mv_q4_K_idl, k_mv_q6_K_idl,
            k_silu_mul_half, k_mv_q4_K_idn2, k_mv_q6_K_idn2, k_mv_f32_v4, k_copy_rows, k_mv_q5_1_id,
            k_mv_q4_K_e2, k_mv_q6_K_e2, k_queries_half,
            k_mv_iq4_xs, k_mv_iq4_xs_n, k_mv_iq4_xs_id, k_dequant_iq4_xs, k_dequant_h_iq4_xs,
            k_hyper_norm, k_hyper_act, k_hyper_mix, k_hyper_write, k_ngram_gate, k_ngram_conv, k_ngram_keep,
            k_index_groups, k_index_keep, k_index_scores, k_index_select, k_attention_groups,
            k_mv_q2_K_id = k_attention_groups + 9, k_mv_q3_K_id, k_mv_iq3_xxs_id, k_mv_iq3_s_id, k_mv_iq2_s_id, k_mv_mxfp4_id,
            k_streams_read, k_streams_write, k_clamped_square, k_layer_norm, k_delta_product,
            k_index_scores_weighted,
            k_relu_square, k_turn_towards, k_mamba3, k_factor_rows, k_shift_rows, k_heat_queries, k_signal_gate,
            k_level_rows, k_raise_rows, k_count
        };

        // La variante de l'attention pour rep têtes de requête par tête de clés et valeurs et des têtes de hd
        // valeurs.
        int attention_kernel(unsigned rep, unsigned hd)
        {
            const int r = rep == 1 ? 0 : rep == 2 ? 1 : rep == 4 ? 2 : rep == 8 ? 3 : -1;
            if (r >= 0 && hd == 512) return k_attention_part_512 + r;
            const int p = hd == 64 ? 0 : hd == 128 ? 1 : hd == 256 ? 2 : -1;
            return r < 0 || p < 0 ? -1 : k_attention_part + 3 * r + p;
        }

        // Les arguments des noyaux, disposés comme leurs structures dans metal_kernels.metal.
        struct mv_args
        {
            int64_t rows;
            int64_t cols;
            uint32_t tokens;
            uint32_t x_stride;
            uint32_t y_stride;
            float alpha;
            float beta;
            uint32_t y2_stride;
            int64_t rows2;
        };
        struct norm_args
        {
            uint32_t width;
            uint32_t x_stride;
            uint32_t y_stride;
            float eps;
        };
        struct dequant_args
        {
            int64_t cols;
            uint32_t out_stride;
        };
        struct bias_args
        {
            uint32_t n;
            uint32_t stride;
        };
        struct rope_args
        {
            uint32_t heads;
            uint32_t hd;
            uint32_t half_dims;
            uint32_t neox;
            uint32_t stride;
            uint32_t cs_stride;
        };
        struct qk_rope_args
        {
            uint32_t q_heads;
            uint32_t k_heads;
            uint32_t hd;
            uint32_t half_dims;
            uint32_t neox;
            uint32_t q_stride;
            uint32_t k_stride;
            uint32_t cs_stride;
            float eps;
        };
        struct kv_args
        {
            uint32_t hd;
            uint32_t q8;
            uint32_t positions;
            uint32_t kv_stride;
            uint64_t block_stride;
            uint64_t k_slab;
            uint64_t v_slab;
            uint64_t head_stride;
            uint64_t scales;
        };
        struct query_args
        {
            uint32_t hd;
            uint32_t q8;
            uint32_t q_stride;
            float scale;
            uint32_t per_token;
        };
        struct attention_args
        {
            uint32_t hd;
            uint32_t rep;
            uint32_t kv_heads;
            uint32_t q8;
            uint32_t positions;
            uint32_t part_len;
            uint32_t parts;
            uint32_t q_stride;
            uint32_t table_stride;
            uint32_t window;       // fenêtre glissante (0 : aucune), qui aligne aussi les champs 64 bits qui suivent
            uint64_t block_stride;
            uint64_t k_slab;
            uint64_t v_slab;
            uint64_t head_stride;
            uint64_t scales;
            uint32_t kv_div;
            // Les lectures larges du cache (chantier Vitesse, 2026-12-09) ; 0 garde l'ancien chemin.
            uint32_t wide;
            // Le plafond doux des scores (Olala) ; 0 sans plafond.
            float cap;
            uint32_t pad;
        };
        /*
            Un regroupement des têtes que les noyaux de l'attention ne prennent pas (fork pour macOS, 2026-11-22 : Qwen2.5,
            7 têtes de requête par tête de clés ; ils prennent 1, 2, 4 et 8) : une tête de requête par « tête » de la grille
            (REP = 1), rep fois plus de têtes, chacune lisant les clés de la tête kvh / kv_div.  Chaque tête de clés est
            alors lue par chacune de ses têtes de requête au lieu d'une fois pour toutes.
        */
        struct grouping
        {
            unsigned rep;
            unsigned kv_div;
            metal_device::commands::kv_layout l;
        };
        bool grouped_by_kernels(unsigned rep) { return rep == 1 || rep == 2 || rep == 4 || rep == 8; }
        grouping regroup(unsigned rep, const metal_device::commands::kv_layout& l)
        {
            if (grouped_by_kernels(rep)) return { rep, 1, l };
            grouping g{ 1, rep, l };
            g.l.heads = l.heads * rep;
            return g;
        }
        // Les octets entre les clés d'une tête et leurs échelles (kv_layout::scales).
        uint64_t scales_at(const metal_device::commands::kv_layout& l)
        {
            return l.scales ? l.scales : static_cast<uint64_t>(l.positions) * l.hd;
        }

        // Les lignes que calcule un threadgroup des produits : ROWS * SG_PER_TG de metal_kernels.metal.
        // ROWS x SG_PER_TG de metal_kernels.metal : une ligne par simdgroup pour un token, quatre pour plusieurs.
        long mv_rows_per_group(unsigned tokens) { return tokens > 1 ? 16 : 4; }
        const unsigned mv_threads = 128;
        // Les colonnes à partir desquelles mv_nax prend 4 simdgroups (mv_nax_index).
        const long mv_nax4_cols = 4096;
        // MVL_NR x MVL_NSG lignes et MVL_NSG simdgroups par threadgroup des produits repris de llama.cpp (metal_kernels.metal) :
        // une ligne et quatre simdgroups, mesurés le meilleur (2026-11-22, 4B : 89,1-89,4 tokens/s contre 88,1-88,2 pour les
        // deux lignes et deux simdgroups de llama.cpp, 84,4-84,6 pour quatre lignes).
        const unsigned mvl_rows = 1 * 4, mvl_threads = 32 * 4;
        // Les passes de deux tokens (mv_*_e2) : une ligne par simdgroup (MVE_NR, metal_kernels.metal), quatre simdgroups.
        const unsigned mve_rows = 1 * 4;
        const unsigned attention_threads = 128;   // ATT_SG simdgroups
    }

    struct metal_buffer::impl
    {
        void* buffer = nullptr;   // le MTLBuffer, retenu par Swift
        ~impl()
        {
            if (buffer) gulliver_mtl_buffer_release(buffer);
        }
    };

    // Le nombre des noyaux des accélérateurs ; empty() comme la liste qu'il remplace.
    struct nax_count
    {
        size_t n = 0;
        bool empty() const { return n == 0; }
    };

    struct metal_device::impl
    {
        void* gpu = nullptr;      // le périphérique, sa file et ses noyaux, tenus par Swift
        std::string name;
        uint64_t max_buffer = 0, working_set = 0;
        int kernels = 0;
        /* Les noyaux des accélérateurs neuronaux (attention_nax), aucun quand le GPU n'en a pas : M5 (génération 17 de
           l'architecture, 18 pour les puces « p », la règle de MLX) et macOS 26.2 ou plus ; GULLIVER_NO_NAX les coupe
           pour les mesures. */
        nax_count nax;
        std::string nax_note;
        ~impl()
        {
            if (gpu) gulliver_mtl_release(gpu);
        }
    };

    struct metal_device::commands::impl
    {
        metal_device::impl* device = nullptr;
        void* cmds = nullptr;     // le tampon de commandes, l'encodeur et le relevé par noyau, tenus par Swift
        // Les produits groupés des experts sur les accélérateurs (moe_group() le décide pour matmul_id()).
        bool mm_nax = false;

        // Les noyaux vont à un encodeur de calcul, que ferme un produit de Metal Performance Shaders.
        void use(int k)
        {
            gulliver_mtl_use(cmds, k, false, kernel_names[k]);
        }
        /* Le noyau mv_nax des petits lots (metal_kernels_nax.metal) pour un produit de plusieurs tokens, ou -1 : sur
           les accélérateurs, quand les lignes de chaque matrice sont un multiple de 32 et les colonnes de 64.
           GULLIVER_NO_NAX_MV garde les noyaux mv_*_n pour les mesures.  Les matrices de 4 096 colonnes ou plus prennent la
           variante à 4 simdgroups quand elles ont aussi 4 096 lignes (mv_nax4_*, wide(), 8.2.0 ; GULLIVER_NAX_MV_SG8 garde celle à 8
           pour les mesures). */
        int mv_nax_index(gulliver::ggml_type type, unsigned tokens, long rows, long rows2, long cols) const
        {
            static const bool off = std::getenv("GULLIVER_NO_NAX_MV") != nullptr;
            static const bool sg8 = std::getenv("GULLIVER_NAX_MV_SG8") != nullptr;
            if (off || tokens < 2 || device->nax.empty() || rows % 32 != 0 || rows2 % 32 != 0 || cols % 64 != 0) return -1;
            const int base = !sg8 && wide(rows + rows2, cols) ? nax_mv4 : nax_mv;
            switch (type)
            {
            case gulliver::ggml_type::Q4_K: return base;
            case gulliver::ggml_type::Q6_K: return base + 1;
            case gulliver::ggml_type::Q5_K: return base + 2;
            case gulliver::ggml_type::Q8_0: return base + 3;
            case gulliver::ggml_type::Q5_0: return base + 4;
            case gulliver::ggml_type::IQ4_XS: return base + 5;
            default: return -1;
            }
        }
        // Une matrice assez grande pour mv_nax4_* : 4 096 lignes et 4 096 colonnes au moins (une matrice de 2 048 lignes
        // n'a que 64 threadgroups, trop peu : Qwen3.6-35B-A3B, 2 tokens, 21,5 ms contre 20,6).
        bool wide(long rows, long cols) const
        {
            return rows >= mv_nax4_cols && cols >= mv_nax4_cols;
        }
        // Les fils d'un threadgroup de mv_nax : 32 par simdgroup.
        unsigned mv_nax_threads_of(int nax) const
        {
            return nax >= nax_mv4 ? 4 * 32 : 8 * 32;
        }
        void use_nax(int k)
        {
            gulliver_mtl_use(cmds, k, true, nax_attention_names[k]);
        }
        void close()
        {
            gulliver_mtl_close(cmds);
        }
        void bind(metal_view v, unsigned index)
        {
            gulliver_mtl_bind(cmds, v.buffer->impl_->buffer, static_cast<long>(v.offset), index);
        }
        template <typename T>
        void args(const T& a, unsigned index) { gulliver_mtl_args(cmds, &a, sizeof(T), index); }
        void groups(unsigned x, unsigned y, unsigned z, unsigned threads)
        {
            gulliver_mtl_groups(cmds, x, y, z, threads);
        }
        // Un lancement dont les nombres de threadgroups sont dans indirect, à l'octet offset, écrits par un noyau
        // précédent de la même commande.
        void groups_indirect(metal_view indirect, size_t offset, unsigned threads)
        {
            gulliver_mtl_groups_indirect(cmds, indirect.buffer->impl_->buffer, static_cast<long>(indirect.offset + offset),
                threads);
        }
        void grid(unsigned x, unsigned y, unsigned z)
        {
            gulliver_mtl_grid(cmds, x, y, z);
        }
    };

    metal_device::metal_device() : impl_(new impl) {}

    metal_device::~metal_device() = default;

    std::unique_ptr<metal_device> metal_device::open(std::string& why)
    {
        static_assert(sizeof(kernel_names) / sizeof(kernel_names[0]) == k_count, "a kernel without its name");
        std::unique_ptr<metal_device> d(new metal_device);
        impl& m = *d->impl_;
        char* reason = nullptr;
        long size = 0;
        m.gpu = gulliver_mtl_open(metal_source, metal_nax_source, kernel_names, k_count, nax_attention_names,
            static_cast<long>(sizeof(nax_attention_names) / sizeof(nax_attention_names[0])), &reason, &size);
        if (!m.gpu)
        {
            why = take(reason, size);
            return nullptr;
        }
        m.name = take(gulliver_mtl_text(m.gpu, 0, &size), size);
        m.nax_note = take(gulliver_mtl_text(m.gpu, 1, &size), size);
        m.max_buffer = gulliver_mtl_number(m.gpu, 0);
        m.working_set = gulliver_mtl_number(m.gpu, 1);
        m.kernels = static_cast<int>(gulliver_mtl_number(m.gpu, 2));
        m.nax.n = static_cast<size_t>(gulliver_mtl_number(m.gpu, 3));
        return d;
    }

    const std::string& metal_device::name() const { return impl_->name; }

    uint64_t metal_device::max_buffer_bytes() const { return impl_->max_buffer; }

    uint64_t metal_device::working_set_bytes() const { return impl_->working_set; }

    int metal_device::kernel_count() const { return impl_->kernels; }

    metal_buffer metal_device::allocate(size_t bytes)
    {
        metal_buffer b;
        const size_t length = std::max<size_t>(bytes, 16);
        void* contents = nullptr;
        void* buffer = gulliver_mtl_allocate(impl_->gpu, static_cast<long>(length), &contents);
        if (!buffer) return b;
        std::memset(contents, 0, length);
        b.impl_ = std::make_shared<metal_buffer::impl>();
        b.impl_->buffer = buffer;
        b.contents_ = contents;
        b.bytes_ = bytes;
        return b;
    }

    metal_buffer metal_device::wrap(const void* data, size_t bytes, size_t& offset)
    {
        metal_buffer b;
        const uintptr_t page = static_cast<uintptr_t>(getpagesize());
        const uintptr_t p = reinterpret_cast<uintptr_t>(data);
        const uintptr_t first = p / page * page;
        const uintptr_t end = (p + bytes + page - 1) / page * page;
        if (end - first > impl_->max_buffer) return b;
        void* buffer = gulliver_mtl_wrap(impl_->gpu, reinterpret_cast<void*>(first), static_cast<long>(end - first));
        if (!buffer) return b;
        offset = p - first;
        b.impl_ = std::make_shared<metal_buffer::impl>();
        b.impl_->buffer = buffer;
        b.contents_ = reinterpret_cast<void*>(first);
        b.bytes_ = end - first;
        return b;
    }

    std::unique_ptr<metal_device::commands> metal_device::begin()
    {
        return std::unique_ptr<commands>(new commands(*this));
    }

    metal_device::commands::commands(metal_device& device) : impl_(new impl)
    {
        impl_->device = device.impl_.get();
        impl_->cmds = gulliver_mtl_begin(impl_->device->gpu);
    }

    metal_device::commands::~commands()
    {
        // Les commandes jamais terminées sont abandonnées : leur encodeur se termine avant de disparaître (Swift).
        gulliver_mtl_commands_release(impl_->cmds);
    }

    bool metal_device::commands::dequantize(gulliver::ggml_type type, metal_view W, long rows, long cols, metal_view out,
        unsigned out_stride)
    {
        int k;
        if (type == gulliver::ggml_type::Q4_K) k = k_dequant_q4_K;
        else if (type == gulliver::ggml_type::Q6_K) k = k_dequant_q6_K;
        else if (type == gulliver::ggml_type::Q5_K) k = k_dequant_q5_K;
        else if (type == gulliver::ggml_type::Q8_0) k = k_dequant_q8_0;
        else if (type == gulliver::ggml_type::Q5_0) k = k_dequant_q5_0;
        else if (type == gulliver::ggml_type::IQ4_XS) k = k_dequant_iq4_xs;
        else return false;
        if (rows == 0) return true;
        const bool small_blocks = type == gulliver::ggml_type::Q8_0 || type == gulliver::ggml_type::Q5_0;
        if (cols % (small_blocks ? 32 : 256) != 0)
            throw std::invalid_argument("metal_device: a matrix of other columns than its kernel takes");
        impl_->use(k);
        impl_->bind(W, 0);
        impl_->bind(out, 1);
        const dequant_args a = { cols, out_stride };
        impl_->args(a, 2);
        // Huit valeurs par thread.
        impl_->grid(static_cast<unsigned>(cols / 8), static_cast<unsigned>(rows), 1);
        return true;
    }

    void metal_device::commands::gemm(metal_view X, unsigned rows, unsigned inner, unsigned x_stride, metal_view Wf,
        unsigned cols, unsigned w_stride, metal_view Y, unsigned y_stride, float alpha, float beta, bool ta, bool tb)
    {
        if (rows == 0 || cols == 0) return;
        gulliver_mtl_gemm(impl_->cmds, X.buffer->impl_->buffer, static_cast<long>(X.offset), rows, inner, x_stride,
            Wf.buffer->impl_->buffer, static_cast<long>(Wf.offset), cols, w_stride, Y.buffer->impl_->buffer,
            static_cast<long>(Y.offset), y_stride, alpha, beta, ta, tb, false);
    }

    void metal_device::commands::gemm_batch(metal_view X, unsigned rows, unsigned inner, unsigned x_stride,
        unsigned x_matrix, metal_view Wf, unsigned cols, unsigned w_stride, unsigned w_matrix, metal_view Y,
        unsigned y_stride, unsigned y_matrix, float alpha, float beta, bool ta, bool tb, unsigned batch)
    {
        if (rows == 0 || cols == 0 || batch == 0) return;
        gulliver_mtl_gemm_batch(impl_->cmds, X.buffer->impl_->buffer, static_cast<long>(X.offset), rows, inner,
            x_stride, x_matrix, Wf.buffer->impl_->buffer, static_cast<long>(Wf.offset), cols, w_stride, w_matrix,
            Y.buffer->impl_->buffer, static_cast<long>(Y.offset), y_stride, y_matrix, alpha, beta, ta, tb, batch);
    }

    void metal_device::commands::gemm_half(metal_view X, unsigned rows, unsigned inner, unsigned x_stride, metal_view Wh,
        unsigned cols, unsigned w_stride, metal_view Y, unsigned y_stride, float alpha, float beta, bool ta, bool tb)
    {
        if (rows == 0 || cols == 0) return;
        gulliver_mtl_gemm(impl_->cmds, X.buffer->impl_->buffer, static_cast<long>(X.offset), rows, inner, x_stride,
            Wh.buffer->impl_->buffer, static_cast<long>(Wh.offset), cols, w_stride, Y.buffer->impl_->buffer,
            static_cast<long>(Y.offset), y_stride, alpha, beta, ta, tb, true);
    }

    void metal_device::commands::to_half(metal_view x, unsigned rows, unsigned cols, unsigned x_stride, metal_view y,
        unsigned y_stride)
    {
        if (rows == 0 || cols == 0) return;
        impl_->use(k_to_half);
        impl_->bind(x, 0);
        impl_->bind(y, 1);
        struct { unsigned cols, x_stride, y_stride; } a = { cols, x_stride, y_stride };
        impl_->args(a, 2);
        impl_->grid(cols / 4, rows, 1);
    }

    bool metal_device::commands::dequantize_half(gulliver::ggml_type type, metal_view W, long rows, long cols, metal_view out,
        unsigned out_stride)
    {
        kernel_index k;
        if (type == gulliver::ggml_type::Q4_K) k = k_dequant_h_q4_K;
        else if (type == gulliver::ggml_type::Q5_K) k = k_dequant_h_q5_K;
        else if (type == gulliver::ggml_type::Q6_K) k = k_dequant_h_q6_K;
        else if (type == gulliver::ggml_type::Q8_0) k = k_dequant_h_q8_0;
        else if (type == gulliver::ggml_type::Q5_0) k = k_dequant_h_q5_0;
        else if (type == gulliver::ggml_type::IQ4_XS) k = k_dequant_h_iq4_xs;
        else return false;
        if (rows == 0) return true;
        impl_->use(k);
        impl_->bind(W, 0);
        impl_->bind(out, 1);
        const dequant_args a = { cols, out_stride };
        impl_->args(a, 2);
        impl_->grid(static_cast<unsigned>(cols / 8), static_cast<unsigned>(rows), 1);
        return true;
    }

    bool metal_device::commands::matvec(gulliver::ggml_type type, metal_view W, long rows, long cols, metal_view x,
        unsigned tokens, unsigned x_stride, metal_view y, unsigned y_stride, float alpha, float beta)
    {
        kernel_index k;
        if (type == gulliver::ggml_type::Q4_K) k = tokens > 1 ? k_mv_q4_K_n : k_mv_q4_K;
        else if (type == gulliver::ggml_type::Q6_K) k = tokens > 1 ? k_mv_q6_K_n : k_mv_q6_K;
        else if (type == gulliver::ggml_type::Q5_K) k = tokens > 1 ? k_mv_q5_K_n : k_mv_q5_K;
        else if (type == gulliver::ggml_type::Q8_0) k = tokens > 1 ? k_mv_q8_0_n : k_mv_q8_0;
        else if (type == gulliver::ggml_type::Q5_0) k = tokens > 1 ? k_mv_q5_0_n : k_mv_q5_0;
        else if (type == gulliver::ggml_type::IQ4_XS) k = tokens > 1 ? k_mv_iq4_xs_n : k_mv_iq4_xs;
        else return false;
        if (tokens == 0) return true;
        if (tokens > max_tokens || cols % (type == gulliver::ggml_type::Q8_0 || type == gulliver::ggml_type::Q5_0 ? 32 : 256) != 0)
            throw std::invalid_argument("metal_device: a product of more tokens or other columns than its kernel takes");
        // Deux tokens en Q4_K ou Q6_K : chaque bloc de poids décodé une fois pour les deux (mv_*_e2, 8.1.0), plus rapide
        // que les accélérateurs (Granite 4.2 8B, une étape de deux séquences : 25,3 ms contre 28,4) ; dès trois tokens,
        // les accélérateurs gardent l'avantage (33,2 contre 28,6).  GULLIVER_NO_EXT_MV l'écarte pour les mesures.
        // Sur les matrices de 4 096 lignes et colonnes ou plus (wide()), mv_nax4_* fait mieux dès deux tokens (Granite 4.2 8B : 26,9 ms contre
        // 27,4, 8.2.0) ; GULLIVER_NAX_MV_SG8 rend le choix de la 8.1.0 (e2 partout).
        static const bool no_ext = std::getenv("GULLIVER_NO_EXT_MV") != nullptr;
        static const bool sg8 = std::getenv("GULLIVER_NAX_MV_SG8") != nullptr;
        const bool ext = !no_ext && tokens == 2 && (sg8 || !impl_->wide(rows, cols))
            && (type == gulliver::ggml_type::Q4_K || type == gulliver::ggml_type::Q6_K);
        if (ext) k = type == gulliver::ggml_type::Q4_K ? k_mv_q4_K_e2 : k_mv_q6_K_e2;
        const int nax = ext ? -1 : impl_->mv_nax_index(type, tokens, rows, 0, cols);
        // Un token en Q4_K ou Q6_K : les produits repris de llama.cpp (mv_q4_K_1l, mv_q6_K_1l) ; GULLIVER_OLD_MV garde
        // mv_q4_K_1 et mv_q6_K_1 pour les mesures.
        static const bool old_mv = std::getenv("GULLIVER_OLD_MV") != nullptr;
        const bool ql = nax < 0 && tokens == 1 && !old_mv
            && (type == gulliver::ggml_type::Q4_K || type == gulliver::ggml_type::Q6_K);
        if (ql) k = type == gulliver::ggml_type::Q4_K ? k_mv_q4_K_1l : k_mv_q6_K_1l;
        if (nax >= 0) impl_->use_nax(nax);
        else impl_->use(k);
        impl_->bind(W, 0);
        impl_->bind(x, 1);
        impl_->bind(y, 2);
        impl_->bind(W, 4);
        impl_->bind(y, 5);
        const mv_args a = { rows, cols, tokens, x_stride, y_stride, alpha, beta, y_stride, 0 };
        impl_->args(a, 3);
        if (nax >= 0) impl_->groups(static_cast<unsigned>(rows / 32), 1, 1, impl_->mv_nax_threads_of(nax));
        else if (ext) impl_->groups(static_cast<unsigned>((rows + mve_rows - 1) / mve_rows), 1, 1, mvl_threads);
        else if (ql) impl_->groups(static_cast<unsigned>((rows + mvl_rows - 1) / mvl_rows), 1, 1, mvl_threads);
        else impl_->groups(static_cast<unsigned>((rows + mv_rows_per_group(tokens) - 1) / mv_rows_per_group(tokens)), 1, 1, mv_threads);
        return true;
    }

    bool metal_device::commands::matvec2(gulliver::ggml_type type, metal_view W, long rows, metal_view W2, long rows2,
        long cols, metal_view x, unsigned tokens, unsigned x_stride, metal_view y, unsigned y_stride, metal_view y2,
        unsigned y2_stride)
    {
        kernel_index k;
        if (type == gulliver::ggml_type::Q4_K) k = tokens > 1 ? k_mv_q4_K_n : k_mv_q4_K;
        else if (type == gulliver::ggml_type::Q6_K) k = tokens > 1 ? k_mv_q6_K_n : k_mv_q6_K;
        else if (type == gulliver::ggml_type::Q5_K) k = tokens > 1 ? k_mv_q5_K_n : k_mv_q5_K;
        else if (type == gulliver::ggml_type::Q8_0) k = tokens > 1 ? k_mv_q8_0_n : k_mv_q8_0;
        else if (type == gulliver::ggml_type::Q5_0) k = tokens > 1 ? k_mv_q5_0_n : k_mv_q5_0;
        else if (type == gulliver::ggml_type::IQ4_XS) k = tokens > 1 ? k_mv_iq4_xs_n : k_mv_iq4_xs;
        else return false;
        if (tokens == 0) return true;
        // Les lignes d'un simdgroup (ROWS) ne chevauchent jamais les deux matrices.
        if (tokens > max_tokens || cols % 256 != 0 || rows % 16 != 0)
            throw std::invalid_argument("metal_device: a double product of more tokens or other shapes than its kernel takes");
        // Deux tokens en Q4_K ou Q6_K : chaque bloc de poids décodé une fois pour les deux (mv_*_e2, 8.1.0), plus rapide
        // que les accélérateurs (Granite 4.2 8B, une étape de deux séquences : 25,3 ms contre 28,4) ; dès trois tokens,
        // les accélérateurs gardent l'avantage (33,2 contre 28,6).  GULLIVER_NO_EXT_MV l'écarte pour les mesures.
        // Sur les matrices de 4 096 lignes et colonnes ou plus (wide()), mv_nax4_* fait mieux dès deux tokens (Granite 4.2 8B : 26,9 ms contre
        // 27,4, 8.2.0) ; GULLIVER_NAX_MV_SG8 rend le choix de la 8.1.0 (e2 partout).
        static const bool no_ext = std::getenv("GULLIVER_NO_EXT_MV") != nullptr;
        static const bool sg8 = std::getenv("GULLIVER_NAX_MV_SG8") != nullptr;
        const bool ext = !no_ext && tokens == 2 && (sg8 || !impl_->wide(rows + rows2, cols))
            && (type == gulliver::ggml_type::Q4_K || type == gulliver::ggml_type::Q6_K);
        if (ext) k = type == gulliver::ggml_type::Q4_K ? k_mv_q4_K_e2 : k_mv_q6_K_e2;
        const int nax = ext ? -1 : impl_->mv_nax_index(type, tokens, rows, rows2, cols);
        // Un token en Q4_K ou Q6_K : les produits repris de llama.cpp (mv_q4_K_1l, mv_q6_K_1l) ; GULLIVER_OLD_MV garde
        // mv_q4_K_1 et mv_q6_K_1 pour les mesures.
        static const bool old_mv = std::getenv("GULLIVER_OLD_MV") != nullptr;
        const bool ql = nax < 0 && tokens == 1 && !old_mv
            && (type == gulliver::ggml_type::Q4_K || type == gulliver::ggml_type::Q6_K);
        if (ql) k = type == gulliver::ggml_type::Q4_K ? k_mv_q4_K_1l : k_mv_q6_K_1l;
        if (nax >= 0) impl_->use_nax(nax);
        else impl_->use(k);
        impl_->bind(W, 0);
        impl_->bind(x, 1);
        impl_->bind(y, 2);
        impl_->bind(W2, 4);
        impl_->bind(y2, 5);
        const mv_args a = { rows, cols, tokens, x_stride, y_stride, 1.0f, 0.0f, y2_stride, rows2 };
        impl_->args(a, 3);
        if (nax >= 0) impl_->groups(static_cast<unsigned>((rows + rows2) / 32), 1, 1, impl_->mv_nax_threads_of(nax));
        else if (ext) impl_->groups(static_cast<unsigned>((rows + rows2 + mve_rows - 1) / mve_rows), 1, 1, mvl_threads);
        else if (ql) impl_->groups(static_cast<unsigned>((rows + rows2 + mvl_rows - 1) / mvl_rows), 1, 1, mvl_threads);
        else impl_->groups(static_cast<unsigned>((rows + rows2 + mv_rows_per_group(tokens) - 1) / mv_rows_per_group(tokens)), 1, 1,
            mv_threads);
        return true;
    }

    void metal_device::commands::rms_norm(metal_view x, metal_view gamma, metal_view y, unsigned rows, unsigned width,
        unsigned x_stride, unsigned y_stride, float eps)
    {
        if (rows == 0) return;
        impl_->use(k_rms_norm);
        impl_->bind(x, 0);
        impl_->bind(gamma, 1);
        impl_->bind(y, 2);
        const norm_args a = { width, x_stride, y_stride, eps };
        impl_->args(a, 3);
        const unsigned threads = std::min(256u, (width + 31) / 32 * 32);
        impl_->groups(rows, 1, 1, threads);
    }

    void metal_device::commands::add_bias(metal_view x, metal_view b, unsigned n, unsigned stride, unsigned rows)
    {
        if (rows == 0 || n == 0) return;
        impl_->use(k_add_bias);
        impl_->bind(x, 0);
        impl_->bind(b, 1);
        const bias_args a = { n, stride };
        impl_->args(a, 2);
        impl_->grid(n, rows, 1);
    }

    namespace
    {
        // Le miroir de gdn_args (metal_kernels.metal).
        struct gdn_args
        {
            unsigned C, K, Hk, Hv, S, VD, slot_floats, layer_offset, conv_floats, segments;
            float eps, qscale;
            unsigned sigmoid;
        };
        gdn_args gdn(const metal_device::commands::gdn_layout& l, unsigned segments)
        {
            return { l.C, l.K, l.Hk, l.Hv, l.S, l.Hv * l.S, l.slot_floats, l.layer_offset, l.conv_floats, segments,
                l.eps, 1.0f / std::sqrt(static_cast<float>(l.S)), l.sigmoid ? 1u : 0u };
        }
        struct split_args
        {
            unsigned hd, qd;
        };
    }

    void metal_device::commands::gdn_conv(metal_view mix, metal_view weights, metal_view states, metal_view segments,
        unsigned n_segments, const gdn_layout& l)
    {
        if (n_segments == 0) return;
        impl_->use(k_gdn_conv);
        impl_->bind(mix, 0);
        impl_->bind(weights, 1);
        impl_->bind(states, 2);
        impl_->bind(segments, 3);
        impl_->args(gdn(l, n_segments), 4);
        impl_->grid(l.C, n_segments, 1);
    }

    void metal_device::commands::short_conv(metal_view mix, metal_view weights, metal_view states, metal_view segments,
        unsigned n_segments, metal_view out, const gdn_layout& l)
    {
        if (n_segments == 0) return;
        impl_->use(k_short_conv);
        impl_->bind(mix, 0);
        impl_->bind(weights, 1);
        impl_->bind(states, 2);
        impl_->bind(segments, 3);
        impl_->bind(out, 4);
        impl_->args(gdn(l, n_segments), 5);
        impl_->grid(l.C, n_segments, 1);
    }

    void metal_device::commands::gdn_l2norm(metal_view mix, unsigned tokens, const gdn_layout& l)
    {
        if (tokens == 0) return;
        impl_->use(k_gdn_l2norm);
        impl_->bind(mix, 0);
        impl_->args(gdn(l, 0), 1);
        impl_->grid(2 * l.Hk, tokens, 1);
    }

    void metal_device::commands::gdn_gates(metal_view alpha, metal_view beta, metal_view dt_bias, metal_view ssm_a,
        unsigned tokens, const gdn_layout& l)
    {
        if (tokens == 0) return;
        impl_->use(k_gdn_gates);
        impl_->bind(alpha, 0);
        impl_->bind(beta, 1);
        impl_->bind(dt_bias, 2);
        impl_->bind(ssm_a, 3);
        impl_->args(gdn(l, 0), 4);
        impl_->grid(l.Hv, tokens, 1);
    }

    void metal_device::commands::gdn_delta(metal_view mix, metal_view alpha, metal_view beta, metal_view states,
        metal_view segments, unsigned n_segments, metal_view out, const gdn_layout& l)
    {
        if (n_segments == 0) return;
        if (l.S > 256) throw std::invalid_argument("metal_device: linear attention heads wider than 256 values");
        impl_->use(k_gdn_delta);
        impl_->bind(mix, 0);
        impl_->bind(alpha, 1);
        impl_->bind(beta, 2);
        impl_->bind(states, 3);
        impl_->bind(segments, 4);
        impl_->bind(out, 5);
        impl_->args(gdn(l, n_segments), 6);
        impl_->groups(l.Hv, n_segments, 1, (l.S + 31) / 32 * 32);
    }

    void metal_device::commands::gdn_norm(metal_view out, metal_view z, metal_view weight, unsigned tokens,
        const gdn_layout& l)
    {
        if (tokens == 0) return;
        impl_->use(k_gdn_norm);
        impl_->bind(out, 0);
        impl_->bind(z, 1);
        impl_->bind(weight, 2);
        impl_->args(gdn(l, 0), 3);
        impl_->grid(l.Hv, tokens, 1);
    }

    void metal_device::commands::split_gate(metal_view qg, metal_view q, metal_view gate, unsigned tokens,
        unsigned heads, unsigned hd)
    {
        if (tokens == 0) return;
        impl_->use(k_split_gate);
        impl_->bind(qg, 0);
        impl_->bind(q, 1);
        impl_->bind(gate, 2);
        const split_args a = { hd, heads * hd };
        impl_->args(a, 3);
        impl_->grid(hd, heads, tokens);
    }

    void metal_device::commands::sigmoid_mul(metal_view x, metal_view gate, unsigned n)
    {
        if (n == 0) return;
        impl_->use(k_sigmoid_mul);
        impl_->bind(x, 0);
        impl_->bind(gate, 1);
        impl_->args(n, 2);
        impl_->grid(n, 1, 1);
    }

    // Les copies du flux et les suites de mots de Qwen 4 (9.19.1)

    namespace
    {
        // Les threads d'une réduction sur width valeurs, comme rms_norm.
        unsigned reduction_threads(unsigned width) { return std::min(256u, (width + 31) / 32 * 32); }
    }

    void metal_device::commands::hyper_norm(metal_view x, metal_view gamma, metal_view y, unsigned tokens,
        const hyper_layout& l)
    {
        if (tokens == 0) return;
        impl_->use(k_hyper_norm);
        impl_->bind(x, 0);
        impl_->bind(gamma, 1);
        impl_->bind(y, 2);
        impl_->args(l, 3);
        impl_->groups(l.streams, tokens, 1, reduction_threads(l.width));
    }

    void metal_device::commands::hyper_act(metal_view lo, metal_view inject, unsigned tokens, const hyper_layout& l)
    {
        if (tokens == 0) return;
        impl_->use(k_hyper_act);
        impl_->bind(lo, 0);
        impl_->bind(inject, 1);
        impl_->args(l, 2);
        impl_->grid(l.lo_width, tokens, 1);
    }

    void metal_device::commands::hyper_mix(metal_view x, metal_view mix, metal_view y, unsigned tokens,
        const hyper_layout& l)
    {
        if (tokens == 0) return;
        impl_->use(k_hyper_mix);
        impl_->bind(x, 0);
        impl_->bind(mix, 1);
        impl_->bind(y, 2);
        impl_->args(l, 3);
        impl_->grid(l.width, tokens, 1);
    }

    void metal_device::commands::hyper_write(metal_view x, metal_view inject, metal_view y, unsigned tokens,
        const hyper_layout& l)
    {
        if (tokens == 0) return;
        impl_->use(k_hyper_write);
        impl_->bind(x, 0);
        impl_->bind(inject, 1);
        impl_->bind(y, 2);
        impl_->args(l, 3);
        impl_->grid(l.width, l.streams, tokens);
    }

    void metal_device::commands::streams_read(metal_view x, metal_view norm, metal_view y, unsigned tokens,
        const streams_layout& l)
    {
        if (tokens == 0) return;
        if (l.streams > 4) throw std::invalid_argument("metal_device: more than 4 streams");
        impl_->use(k_streams_read);
        impl_->bind(x, 0);
        impl_->bind(norm, 1);
        impl_->bind(y, 2);
        impl_->args(l, 3);
        impl_->groups(tokens, 1, 1, reduction_threads(l.width));
    }

    void metal_device::commands::streams_write(metal_view x, metal_view y, unsigned tokens, const streams_layout& l)
    {
        if (tokens == 0) return;
        if (l.streams > 4) throw std::invalid_argument("metal_device: more than 4 streams");
        impl_->use(k_streams_write);
        impl_->bind(x, 0);
        impl_->bind(y, 1);
        impl_->args(l, 2);
        impl_->grid(l.width, tokens, 1);
    }

    void metal_device::commands::clamped_square(metal_view x, unsigned n)
    {
        if (n == 0) return;
        impl_->use(k_clamped_square);
        impl_->bind(x, 0);
        impl_->grid(n, 1, 1);
    }

    void metal_device::commands::layer_norm(metal_view x, metal_view weights, metal_view bias, metal_view out,
        unsigned width, unsigned rows, float eps)
    {
        if (rows == 0) return;
        struct { uint32_t width; float eps; } const a = { width, eps };
        impl_->use(k_layer_norm);
        impl_->bind(x, 0);
        impl_->bind(weights, 1);
        impl_->bind(bias, 2);
        impl_->args(a, 3);
        impl_->bind(out, 4);
        impl_->groups(rows, 1, 1, 32);
    }

    void metal_device::commands::delta_product(metal_view mix, metal_view alpha, metal_view beta, metal_view z,
        metal_view states, metal_view segments, unsigned n_segments, metal_view dt_bias, metal_view ssm_a,
        metal_view norm, metal_view out, const delta_layout& l)
    {
        if (n_segments == 0) return;
        if (l.N == 0 || l.N > 3 || l.S > 512 || l.V > 256)
            throw std::invalid_argument("metal_device: a delta product outside of what its kernel holds");
        impl_->use(k_delta_product);
        impl_->bind(mix, 0);
        impl_->bind(alpha, 1);
        impl_->bind(beta, 2);
        impl_->bind(z, 3);
        impl_->bind(states, 4);
        impl_->bind(segments, 5);
        impl_->bind(dt_bias, 6);
        impl_->bind(ssm_a, 7);
        impl_->bind(norm, 8);
        impl_->bind(out, 9);
        impl_->args(l, 10);
        impl_->groups(l.H, n_segments, 1, (l.V + 31) / 32 * 32);
    }

    void metal_device::commands::relu_square(metal_view x, metal_view weights, unsigned width, unsigned rows, bool assign)
    {
        if (rows == 0) return;
        struct { uint32_t width, assign; } const a = { width, assign ? 1u : 0u };
        impl_->use(k_relu_square);
        impl_->bind(x, 0);
        impl_->bind(weights, 1);
        impl_->args(a, 2);
        impl_->groups(rows, 1, 1, reduction_threads(width));
    }

    void metal_device::commands::level_rows(metal_view x, metal_view peaks, unsigned width, unsigned rows)
    {
        if (rows == 0) return;
        impl_->use(k_level_rows);
        impl_->bind(x, 0);
        impl_->bind(peaks, 1);
        impl_->args(static_cast<uint32_t>(width), 2);
        impl_->groups(rows, 1, 1, reduction_threads(width));
    }

    void metal_device::commands::raise_rows(metal_view x, metal_view peaks, unsigned width, unsigned rows)
    {
        if (rows == 0) return;
        impl_->use(k_raise_rows);
        impl_->bind(x, 0);
        impl_->bind(peaks, 1);
        impl_->args(static_cast<uint32_t>(width), 2);
        impl_->grid(width, rows, 1);
    }

    void metal_device::commands::turn_towards(metal_view x, metal_view u, unsigned width, unsigned rows, float scale,
        float bias, unsigned layer)
    {
        if (rows == 0) return;
        struct { uint32_t width; float scale, bias, depth; } const a = { width, scale, bias, static_cast<float>(layer + 1) };
        impl_->use(k_turn_towards);
        impl_->bind(x, 0);
        impl_->bind(u, 1);
        impl_->args(a, 2);
        impl_->groups(rows, 1, 1, reduction_threads(width));
    }

    void metal_device::commands::mamba3(metal_view mix, metal_view dyn, metal_view states, metal_view segments,
        unsigned n_segments, const mamba_weights& w, metal_view out, const mamba_layout& l)
    {
        if (n_segments == 0) return;
        if (l.R == 0 || l.R > 4 || l.N > 256 || l.N % 2 != 0 || 2 * l.S > l.N || l.P > 256)
            throw std::invalid_argument("metal_device: a Mamba-3 layer outside of what its kernel holds");
        impl_->use(k_mamba3);
        impl_->bind(mix, 0);
        impl_->bind(dyn, 1);
        impl_->bind(states, 2);
        impl_->bind(segments, 3);
        impl_->bind(w.dt_bias, 4);
        impl_->bind(w.b_norm, 5);
        impl_->bind(w.c_norm, 6);
        impl_->bind(w.b_bias, 7);
        impl_->bind(w.c_bias, 8);
        impl_->bind(w.skip, 9);
        impl_->bind(w.mimo_x, 10);
        impl_->bind(w.mimo_z, 11);
        impl_->bind(w.mimo_o, 12);
        impl_->bind(out, 13);
        impl_->args(l, 14);
        impl_->groups(l.H, n_segments, 1, (l.P + 31) / 32 * 32);
    }

    void metal_device::commands::factor_rows(metal_view a, metal_view b, metal_view y, unsigned tokens,
        const signal_layout& l)
    {
        if (tokens == 0) return;
        impl_->use(k_factor_rows);
        impl_->bind(a, 0);
        impl_->bind(b, 1);
        impl_->bind(y, 2);
        impl_->args(l, 3);
        impl_->grid(l.width, l.KV, tokens);
    }

    void metal_device::commands::shift_rows(metal_view raw, metal_view share, metal_view y, metal_view states,
        metal_view segments, unsigned n_segments, metal_view lengths, const signal_layout& l)
    {
        if (n_segments == 0) return;
        impl_->use(k_shift_rows);
        impl_->bind(raw, 0);
        impl_->bind(share, 1);
        impl_->bind(y, 2);
        impl_->bind(states, 3);
        impl_->bind(segments, 4);
        impl_->bind(lengths, 5);
        impl_->args(l, 6);
        impl_->grid(l.KV * l.width, n_segments, 1);
    }

    void metal_device::commands::heat_queries(metal_view q, metal_view heads, metal_view per_token, unsigned tokens,
        const signal_layout& l)
    {
        if (tokens == 0) return;
        impl_->use(k_heat_queries);
        impl_->bind(q, 0);
        impl_->bind(heads, 1);
        impl_->bind(per_token, 2);
        impl_->args(l, 3);
        impl_->grid(l.H * l.width, tokens, 1);
    }

    void metal_device::commands::signal_gate(metal_view ctx, metal_view noise, metal_view gate, metal_view y,
        unsigned tokens, const signal_layout& l)
    {
        if (tokens == 0) return;
        if (l.KV == 0 || l.H % l.KV != 0 || l.H / l.KV < 2)
            throw std::invalid_argument("metal_device: a differential attention without a head for its noise");
        impl_->use(k_signal_gate);
        impl_->bind(ctx, 0);
        impl_->bind(noise, 1);
        impl_->bind(gate, 2);
        impl_->bind(y, 3);
        impl_->args(l, 4);
        impl_->grid(l.width, l.KV * (l.H / l.KV - 1), tokens);
    }

    void metal_device::commands::ngram_gate(metal_view keys, metal_view queries, metal_view values, metal_view y,
        unsigned tokens, const hyper_layout& l)
    {
        if (tokens == 0) return;
        impl_->use(k_ngram_gate);
        impl_->bind(keys, 0);
        impl_->bind(queries, 1);
        impl_->bind(values, 2);
        impl_->bind(y, 3);
        impl_->args(l, 4);
        impl_->groups(l.streams, tokens, 1, reduction_threads(l.width));
    }

    void metal_device::commands::ngram_conv(metal_view x, metal_view gated, metal_view history, metal_view rows,
        metal_view weights, unsigned tokens, const ngram_layout& l)
    {
        if (tokens == 0) return;
        impl_->use(k_ngram_conv);
        impl_->bind(x, 0);
        impl_->bind(gated, 1);
        impl_->bind(history, 2);
        impl_->bind(rows, 3);
        impl_->bind(weights, 4);
        impl_->args(l, 5);
        impl_->grid(l.width, tokens, 1);
    }

    void metal_device::commands::ngram_keep(metal_view history, metal_view rows, metal_view out, unsigned first,
        const ngram_layout& l)
    {
        impl_->use(k_ngram_keep);
        impl_->bind(history, 0);
        impl_->bind(rows, 1);
        impl_->bind(out, 2);
        ngram_layout a = l;
        a.first = first;
        impl_->args(a, 3);
        impl_->grid(l.width, (l.taps - 1) * l.dilation, 1);
    }

    void metal_device::commands::index_groups(metal_view tail, metal_view keys, metal_view out, const index_layout& l)
    {
        const unsigned done = (l.first + l.count) / l.group - l.first / l.group;
        if (done == 0) return;
        impl_->use(k_index_groups);
        impl_->bind(tail, 0);
        impl_->bind(keys, 1);
        impl_->bind(out, 2);
        impl_->args(l, 3);
        impl_->grid(l.width, done, 1);
    }

    void metal_device::commands::index_keep(metal_view tail, metal_view keys, metal_view out, const index_layout& l)
    {
        if (l.count == 0) return;
        impl_->use(k_index_keep);
        impl_->bind(tail, 0);
        impl_->bind(keys, 1);
        impl_->bind(out, 2);
        impl_->args(l, 3);
        impl_->grid(l.width, l.group, 1);
    }

    void metal_device::commands::index_select(metal_view q, metal_view groups, metal_view lengths, metal_view scores,
        metal_view picked, unsigned tokens, const index_layout& l, const metal_view* weights)
    {
        if (tokens == 0) return;
        index_layout a = l;
        a.weighted = weights ? 1 : 0;
        impl_->use(weights ? k_index_scores_weighted : k_index_scores);
        impl_->bind(q, 0);
        impl_->bind(groups, 1);
        impl_->bind(lengths, 2);
        impl_->bind(scores, 3);
        impl_->args(a, 4);
        if (weights) impl_->bind(*weights, 5);
        impl_->grid(l.stride, tokens, 1);
        impl_->use(k_index_select);
        impl_->bind(scores, 0);
        impl_->bind(lengths, 1);
        impl_->bind(picked, 2);
        impl_->args(a, 3);
        impl_->groups(tokens, 1, 1, 256);
    }

    namespace
    {
        struct moe_args
        {
            uint64_t expert_bytes;
            unsigned x_div;
        };
        struct f32_args
        {
            unsigned rows, cols, x_stride, y_stride;
        };
        struct route_args
        {
            unsigned experts, top_k, norm, sigmoid, scaled;
        };
        struct combine_args
        {
            unsigned d, top_k, has_shared;
            float scale;
            unsigned assign;
        };
        struct group_args
        {
            unsigned slots, capacity;
        };
        struct tiles_args
        {
            unsigned experts, tiles_a, tiles_b, per_tile;
        };
        struct mm_args
        {
            uint64_t expert_bytes;
            unsigned row_bytes, cols, x_stride, x_div, y_stride, capacity;
        };
        // Les dimensions des tuiles de mm_id (MM_TT, MM_NR, MM_KC dans metal_kernels.metal).
        const unsigned mm_tile_slots = 16, mm_tile_rows = 32, mm_tile_cols = 64;
        // mm_id_nax (accélérateurs du M5) : 64 cases et 64 lignes par tuile, 32 colonnes à la fois.
        const unsigned mm_nax_rows = 64, mm_nax_cols = 64, mm_nax_slots = 64;
    }

    bool metal_device::commands::matvec_id(gulliver::ggml_type type, metal_view W, long rows, long cols,
        uint64_t expert_bytes, metal_view x, unsigned x_stride, unsigned x_div, metal_view ids, unsigned slots,
        metal_view y, unsigned y_stride)
    {
        kernel_index k;
        if (type == gulliver::ggml_type::Q4_K) k = k_mv_q4_K_id;
        else if (type == gulliver::ggml_type::Q5_K) k = k_mv_q5_K_id;
        else if (type == gulliver::ggml_type::Q6_K) k = k_mv_q6_K_id;
        else if (type == gulliver::ggml_type::Q8_0) k = k_mv_q8_0_id;
        else if (type == gulliver::ggml_type::Q5_0) k = k_mv_q5_0_id;
        else if (type == gulliver::ggml_type::Q5_1) k = k_mv_q5_1_id;
        else if (type == gulliver::ggml_type::IQ4_XS) k = k_mv_iq4_xs_id;
        else if (type == gulliver::ggml_type::Q2_K) k = k_mv_q2_K_id;
        else if (type == gulliver::ggml_type::Q3_K) k = k_mv_q3_K_id;
        else if (type == gulliver::ggml_type::IQ3_XXS) k = k_mv_iq3_xxs_id;
        else if (type == gulliver::ggml_type::IQ3_S) k = k_mv_iq3_s_id;
        else if (type == gulliver::ggml_type::IQ2_S) k = k_mv_iq2_s_id;
        else if (type == gulliver::ggml_type::MXFP4) k = k_mv_mxfp4_id;
        else return false;
        if (slots == 0) return true;
        const bool small_blocks = type == gulliver::ggml_type::Q8_0 || type == gulliver::ggml_type::Q5_0
            || type == gulliver::ggml_type::Q5_1;
        if (cols % (small_blocks ? 32 : 256) != 0 || x_div == 0)
            throw std::invalid_argument("metal_device: an expert product of other columns than its kernel takes");
        // Q4_K et Q6_K : le corps repris de llama.cpp (mv_*_idl), sauf avec GULLIVER_OLD_MV.
        static const bool old_mv = std::getenv("GULLIVER_OLD_MV") != nullptr;
        const bool idl = !old_mv && (type == gulliver::ggml_type::Q4_K || type == gulliver::ggml_type::Q6_K);
        if (idl) k = type == gulliver::ggml_type::Q4_K ? k_mv_q4_K_idl : k_mv_q6_K_idl;
        // Deux lignes par simdgroup pour les rangées de 1 024 colonnes au plus (mv_*_idn2, 6.43.0) ; GULLIVER_IDL_NR=1 garde
        // une ligne, GULLIVER_IDL_NR=2 en met deux partout, pour les mesures.
        static const int idl_nr = [] { const char* v = std::getenv("GULLIVER_IDL_NR"); return v ? std::atoi(v) : 0; }();
        unsigned nr = 1;
        if (idl && rows % 2 == 0 && (idl_nr == 2 || (idl_nr == 0 && cols <= 1024)))
        {
            nr = 2;
            k = type == gulliver::ggml_type::Q4_K ? k_mv_q4_K_idn2 : k_mv_q6_K_idn2;
        }
        impl_->use(k);
        impl_->bind(W, 0);
        impl_->bind(x, 1);
        impl_->bind(y, 2);
        const mv_args a = { rows, cols, 1, x_stride, y_stride, 1.0f, 0.0f, y_stride, 0 };
        impl_->args(a, 3);
        impl_->bind(ids, 4);
        const moe_args m = { expert_bytes, x_div };
        impl_->args(m, 5);
        if (idl) impl_->groups(static_cast<unsigned>((rows + mvl_rows * nr - 1) / (mvl_rows * nr)), slots, 1, mvl_threads);
        else impl_->groups(static_cast<unsigned>((rows + mv_rows_per_group(1) - 1) / mv_rows_per_group(1)), slots, 1, mv_threads);
        return true;
    }

    void metal_device::commands::moe_group(metal_view ids, unsigned slots, unsigned experts, unsigned capacity,
        metal_view list, metal_view counts, metal_view work, metal_view dispatch, unsigned rows_a, unsigned rows_b)
    {
        if (slots == 0) return;
        if (rows_a % mm_tile_rows != 0 || rows_b % mm_tile_rows != 0)
            throw std::invalid_argument("metal_device: grouped expert products of rows that are not multiples of 32");
        /* Les tuiles des accélérateurs quand le GPU en a et que les lignes s'y prêtent ; matmul_id() suit ce choix, gardé
           jusqu'au prochain moe_group().  GULLIVER_NO_NAX_MM garde mm_id pour les mesures. */
        static const bool no_nax_mm = std::getenv("GULLIVER_NO_NAX_MM") != nullptr;
        impl_->mm_nax = !no_nax_mm && !impl_->device->nax.empty() && rows_a % mm_nax_rows == 0 && rows_b % mm_nax_rows == 0;
        const unsigned tile_rows = impl_->mm_nax ? mm_nax_rows : mm_tile_rows;
        impl_->use(k_moe_group);
        impl_->bind(ids, 0);
        impl_->bind(list, 1);
        impl_->bind(counts, 2);
        const group_args a = { slots, capacity };
        impl_->args(a, 3);
        impl_->groups(experts, 1, 1, 256);
        impl_->use(k_moe_tiles);
        impl_->bind(counts, 0);
        impl_->bind(work, 1);
        impl_->bind(dispatch, 2);
        const tiles_args b = { experts, rows_a / tile_rows, rows_b / tile_rows, impl_->mm_nax ? mm_nax_slots : mm_tile_slots };
        impl_->args(b, 3);
        impl_->groups(1, 1, 1, 256);
    }

    unsigned metal_device::commands::moe_tiles_most(unsigned slots, unsigned experts)
    {
        return (slots + mm_tile_slots - 1) / mm_tile_slots + experts;
    }

    bool metal_device::commands::matmul_id(gulliver::ggml_type type, metal_view W, long rows, long cols, uint64_t expert_bytes,
        uint64_t row_bytes, metal_view x, unsigned x_stride, unsigned x_div, metal_view list, metal_view counts,
        metal_view work, unsigned capacity, metal_view dispatch, unsigned which, metal_view y, unsigned y_stride)
    {
        kernel_index k;
        if (type == gulliver::ggml_type::Q4_K) k = k_mm_id_q4_K;
        else if (type == gulliver::ggml_type::Q5_K) k = k_mm_id_q5_K;
        else if (type == gulliver::ggml_type::Q6_K) k = k_mm_id_q6_K;
        else if (type == gulliver::ggml_type::Q8_0) k = k_mm_id_q8_0;
        else if (type == gulliver::ggml_type::Q5_0) k = k_mm_id_q5_0;
        else if (type == gulliver::ggml_type::Q5_1) k = k_mm_id_q5_1;
        else if (type == gulliver::ggml_type::IQ4_XS) k = k_mm_id_iq4_xs;
        else if (type == gulliver::ggml_type::Q2_K) k = k_mm_id_q2_K;
        else if (type == gulliver::ggml_type::Q3_K) k = k_mm_id_q3_K;
        else if (type == gulliver::ggml_type::IQ3_XXS) k = k_mm_id_iq3_xxs;
        else if (type == gulliver::ggml_type::IQ3_S) k = k_mm_id_iq3_s;
        else if (type == gulliver::ggml_type::IQ2_S) k = k_mm_id_iq2_s;
        else if (type == gulliver::ggml_type::MXFP4) k = k_mm_id_mxfp4;
        else return false;
        if (rows % mm_tile_rows != 0 || cols % mm_tile_cols != 0 || x_div == 0)
            throw std::invalid_argument("metal_device: a grouped expert product of other sizes than its kernel takes");
        if (impl_->mm_nax && (rows % mm_nax_rows != 0 || cols % mm_nax_cols != 0))
            throw std::invalid_argument("metal_device: a grouped expert product that its tiles do not fit");
        if (impl_->mm_nax) impl_->use_nax(nax_mm_id + (k - k_mm_id_q4_K));
        else impl_->use(k);
        impl_->bind(W, 0);
        impl_->bind(x, 1);
        impl_->bind(y, 2);
        impl_->bind(list, 3);
        impl_->bind(counts, 4);
        impl_->bind(work, 5);
        const mm_args a = { expert_bytes, static_cast<unsigned>(row_bytes), static_cast<unsigned>(cols), x_stride, x_div,
            y_stride, capacity };
        impl_->args(a, 6);
        impl_->groups_indirect(dispatch, which == 0 ? 0 : 3 * sizeof(uint32_t), impl_->mm_nax ? 2 * mm_nax_slots : 128);
        return true;
    }

    void metal_device::commands::matvec_f32(metal_view W, unsigned rows, unsigned cols, metal_view x, unsigned tokens,
        unsigned x_stride, metal_view y, unsigned y_stride)
    {
        if (tokens == 0 || rows == 0) return;
        // Quatre colonnes à la fois quand elles s'y prêtent (mv_f32_v4) ; GULLIVER_OLD_F32 garde mv_f32, pour les mesures.
        static const bool old_f32 = std::getenv("GULLIVER_OLD_F32") != nullptr;
        impl_->use(!old_f32 && cols % 128 == 0 && x_stride % 4 == 0 ? k_mv_f32_v4 : k_mv_f32);
        impl_->bind(W, 0);
        impl_->bind(x, 1);
        impl_->bind(y, 2);
        const f32_args a = { rows, cols, x_stride, y_stride };
        impl_->args(a, 3);
        impl_->groups((rows + 3) / 4, tokens, 1, 128);
    }

    void metal_device::commands::moe_route(metal_view logits, unsigned experts, unsigned top_k, bool norm,
        metal_view ids, metal_view weights, unsigned tokens, unsigned sigmoid, metal_view bias, const metal_view* scale)
    {
        if (tokens == 0) return;
        if (top_k == 0 || top_k > 32 || top_k > experts)
            throw std::invalid_argument("metal_device: a routing of more than 32 experts per token");
        impl_->use(k_moe_route);
        impl_->bind(logits, 0);
        impl_->bind(ids, 1);
        impl_->bind(weights, 2);
        if (experts > 1024) throw std::invalid_argument("metal_device: a routing among more than 1024 experts");
        const route_args a = { experts, top_k, norm ? 1u : 0u, sigmoid, scale ? 1u : 0u };
        impl_->args(a, 3);
        impl_->bind(bias, 4);
        // Sans échelle, le noyau ne lit pas scale : bias le remplace.
        impl_->bind(scale ? *scale : bias, 5);
        impl_->groups(tokens, 1, 1, 32);
    }

    void metal_device::commands::shared_gate(metal_view x, metal_view w, metal_view g, unsigned d, unsigned tokens)
    {
        if (tokens == 0) return;
        impl_->use(k_shared_gate);
        impl_->bind(x, 0);
        impl_->bind(w, 1);
        impl_->bind(g, 2);
        impl_->args(d, 3);
        impl_->groups(tokens, 1, 1, 32);
    }

    void metal_device::commands::moe_combine(metal_view x, metal_view y, metal_view weights, const metal_view* shared,
        metal_view g, unsigned d, unsigned top_k, unsigned tokens, float scale, bool assign)
    {
        if (tokens == 0) return;
        impl_->use(k_moe_combine);
        impl_->bind(x, 0);
        impl_->bind(y, 1);
        impl_->bind(weights, 2);
        // Sans expert partagé, le noyau ne lit ni shared ni g : y les remplace.
        impl_->bind(shared ? *shared : y, 3);
        impl_->bind(shared ? g : y, 4);
        const combine_args a = { d, top_k, shared ? 1u : 0u, scale, assign ? 1u : 0u };
        impl_->args(a, 5);
        impl_->grid(d, tokens, 1);
    }

    void metal_device::commands::gelu_mul(metal_view gate, metal_view up, unsigned n)
    {
        if (n == 0) return;
        impl_->use(k_gelu_mul);
        impl_->bind(gate, 0);
        impl_->bind(up, 1);
        impl_->args(n, 2);
        impl_->grid(n, 1, 1);
    }

    void metal_device::commands::add_rows(metal_view x, metal_view y, unsigned n, float s)
    {
        if (n == 0) return;
        struct add_args { uint32_t n; float s; };
        impl_->use(k_add_rows);
        impl_->bind(x, 0);
        impl_->bind(y, 1);
        const add_args a = { n, s };
        impl_->args(a, 2);
        impl_->grid(n, 1, 1);
    }

    void metal_device::commands::copy_rows(metal_view y, metal_view x, unsigned n)
    {
        if (n == 0) return;
        impl_->use(k_copy_rows);
        impl_->bind(y, 0);
        impl_->bind(x, 1);
        impl_->args(n, 2);
        impl_->grid(n, 1, 1);
    }

    void metal_device::commands::silu_mul(metal_view gate, metal_view up, unsigned n)
    {
        if (n == 0) return;
        impl_->use(k_silu_mul);
        impl_->bind(gate, 0);
        impl_->bind(up, 1);
        impl_->args(n, 2);
        impl_->grid(n, 1, 1);
    }

    void metal_device::commands::silu_mul_half(metal_view gate, metal_view up, unsigned n, metal_view y)
    {
        if (n == 0) return;
        impl_->use(k_silu_mul_half);
        impl_->bind(gate, 0);
        impl_->bind(up, 1);
        impl_->bind(y, 2);
        impl_->args(n, 3);
        impl_->grid(n, 1, 1);
    }

    void metal_device::commands::rope(metal_view x, metal_view cs, unsigned tokens, unsigned heads, unsigned hd,
        unsigned half, bool neox, unsigned stride, unsigned cs_stride)
    {
        if (tokens == 0 || half == 0) return;
        impl_->use(k_rope);
        impl_->bind(x, 0);
        impl_->bind(cs, 1);
        const rope_args a = { heads, hd, half, neox ? 1u : 0u, stride, cs_stride };
        impl_->args(a, 2);
        impl_->grid(half, heads, tokens);
    }

    void metal_device::commands::qk_norm_rope(metal_view q, metal_view k, metal_view wq, metal_view wk, metal_view cs,
        unsigned tokens, unsigned q_heads, unsigned k_heads, unsigned hd, unsigned half, bool neox, unsigned q_stride,
        unsigned k_stride, unsigned cs_stride, float eps)
    {
        if (tokens == 0) return;
        if (hd > 512 || hd % 32 != 0 || 2 * half > hd)
            throw std::invalid_argument("metal_device: heads of other widths than qk_norm_rope takes");
        impl_->use(k_qk_norm_rope);
        impl_->bind(q, 0);
        impl_->bind(k_heads > 0 ? k : q, 1);
        impl_->bind(wq, 2);
        impl_->bind(k_heads > 0 ? wk : wq, 3);
        impl_->bind(cs, 4);
        const qk_rope_args a = { q_heads, k_heads, hd, half, neox ? 1u : 0u, q_stride, k_stride, cs_stride, eps };
        impl_->args(a, 5);
        impl_->groups(q_heads + k_heads, tokens, 1, std::min(256u, hd));
    }

    void metal_device::commands::kv_store(metal_view k, metal_view v, unsigned kv_stride, metal_view region,
        metal_view blocks, metal_view rows, unsigned tokens, const kv_layout& l)
    {
        if (tokens == 0) return;
        if (l.hd > 512 || l.hd % 32 != 0) throw std::invalid_argument("metal_device: heads of other widths than its kernels take");
        impl_->use(k_kv_store);
        impl_->bind(k, 0);
        impl_->bind(v, 1);
        impl_->bind(region, 2);
        impl_->bind(blocks, 3);
        impl_->bind(rows, 4);
        const kv_args a = { l.hd, l.q8 ? 1u : 0u, l.positions, kv_stride, l.block_stride, l.k_slab, l.v_slab, l.head_stride,
            scales_at(l) };
        impl_->args(a, 5);
        impl_->groups(l.heads, tokens, 1, l.hd);
    }

    void metal_device::commands::prepare_queries(metal_view q, unsigned tokens, unsigned heads, unsigned hd,
        unsigned q_stride, float scale, bool q8, const metal_view* factors)
    {
        if (tokens == 0) return;
        impl_->use(k_prepare_queries);
        impl_->bind(q, 0);
        const query_args a = { hd, q8 ? 1u : 0u, q_stride, scale, factors ? 1u : 0u };
        impl_->args(a, 1);
        impl_->bind(factors ? *factors : q, 2);
        impl_->groups(heads, tokens, 1, hd);
    }

    void metal_device::commands::queries_half(metal_view q, metal_view y, unsigned tokens, unsigned heads,
        unsigned hd, unsigned q_stride, float scale, bool q8, const metal_view* factors)
    {
        if (tokens == 0) return;
        impl_->use(k_queries_half);
        impl_->bind(q, 0);
        impl_->bind(y, 1);
        const query_args a = { hd, q8 ? 1u : 0u, q_stride, scale, factors ? 1u : 0u };
        impl_->args(a, 2);
        impl_->bind(factors ? *factors : q, 3);
        impl_->groups(heads, tokens, 1, hd);
    }

    void metal_device::commands::restore_outputs(metal_view o, unsigned tokens, unsigned heads, unsigned hd,
        unsigned stride)
    {
        if (tokens == 0) return;
        impl_->use(k_restore_outputs);
        impl_->bind(o, 0);
        const query_args a = { hd, 1u, stride, 1.0f };
        impl_->args(a, 1);
        impl_->groups(heads, tokens, 1, hd);
    }

    void metal_device::commands::attention(metal_view q, metal_view region, metal_view blocks, metal_view lengths,
        unsigned table_stride, unsigned tokens, unsigned rep0, unsigned parts, unsigned q_stride, metal_view partial,
        metal_view ctx, const kv_layout& l0, unsigned part_len)
    {
        if (tokens == 0) return;
        grouping gr = regroup(rep0, l0);
        /*
            Une étape d'une conversation courte ne donne au GPU que parts x têtes de clés threadgroups (Qwen3-30B-A3B à 512
            positions : 4 x 4), chacun calculant ses REP têtes de requête l'une après l'autre.  Tant qu'il y en a moins de 64,
            les têtes de requête d'une tête de clés se partagent entre plusieurs threadgroups (deux têtes au moins chacun),
            qui relisent les mêmes clés et valeurs : à 512 positions, 30B-A3B +3,6 %, mais à 4 096, où les parties suffisent
            à occuper le GPU, la relecture coûterait 12 % (chantier Vitesse, 2026-11-23).  Mêmes calculs par tête de requête.
            Deux seuils, non un (fork pour macOS, 2026-12-09, chantier Vitesse, mesure 93) : la descente de
            huit têtes à quatre et celle de quatre à deux n'ont pas le même point d'équilibre, parce que
            l'accumulateur d'une voie (o[REP][PER], sc, pk, m, l) croît avec REP et borne le nombre de voies
            que la puce tient en vol.  Mesuré sur Qwen3-30B-A3B (4 têtes de clés, 8 têtes de requête chacune,
            cache 8 bits, 64 pas, trois tours alternés), en tokens/s selon le nombre de têtes par threadgroup :

                positions   threadgroups à 8 têtes    8 têtes   4 têtes   2 têtes
                      512                       16       88,9      89,3    *93,4
                    2 048                       36          —     *85,5      84,6
                    4 096                       68       76,6     *78,2      73,1
                    8 192                      132       63,5     *64,6         —
                   12 288                      196      *56,3      55,8         —
                   16 384                      256      *49,8      49,2         —

            Deux têtes ne valent que si le travail manque vraiment (512 positions : +4,6 % sur quatre têtes ;
            4 096 : -6,5 %), d'où le seuil de 64 qu'elles gardent.  Quatre têtes, elles, valent jusqu'à bien
            plus de threadgroups : +2,1 % à 4 096 et +1,7 % à 8 192, où l'ancien seuil unique de 64 laissait
            huit têtes ; la bascule est entre 132 et 196 threadgroups, d'où 160.  Relire les clés une seconde
            fois ne coûte presque rien, ce noyau n'étant pas borné par la mémoire (mesures 83, 86, 87 et 93).

            GULLIVER_DEC_SPLIT=0 garde un threadgroup par tête de clés (aucun partage, les deux descentes
            coupées) ; un nombre remplace le seuil de la descente de quatre têtes à deux, GULLIVER_DEC_SPLIT8
            celui de huit à quatre (64 reproduit l'ancien seuil unique).
        */
        static const unsigned dec_split = [] {
            const char* v = std::getenv("GULLIVER_DEC_SPLIT");
            if (!v) return 64u;
            const int n = std::atoi(v);
            return n <= 0 ? 0u : static_cast<unsigned>(n);
        }();
        static const unsigned dec_split8 = [] {
            const char* v = std::getenv("GULLIVER_DEC_SPLIT8");
            if (!v) return 160u;
            const int n = std::atoi(v);
            return n <= 0 ? 0u : static_cast<unsigned>(n);
        }();
        if (dec_split && (l0.hd == 64 || l0.hd == 128))
            while (gr.rep >= 4 && gr.rep % 2 == 0
                && parts * gr.l.heads * tokens < (gr.rep == 8 ? dec_split8 : dec_split))
            {
                gr.kv_div *= 2;
                gr.l.heads *= 2;
                gr.rep /= 2;
            }
        // Huit têtes de 256 valeurs (Qwen3.5 et 3.6 à experts) : attention_dec n'a pas cette forme (sa mémoire de
        // threadgroup dépasserait 32 Ko), et attention_part est bien plus lent.  Partagées en deux fois quatre, toujours.
        if (dec_split && l0.hd == 256 && gr.rep == 8)
        {
            gr.kv_div *= 2;
            gr.l.heads *= 2;
            gr.rep = 4;
        }
        const unsigned rep = gr.rep;
        const kv_layout& l = gr.l;
        int kernel = attention_kernel(rep, l.hd);
        if (kernel < 0) throw std::invalid_argument("metal_device: an attention of other heads than its kernels take");
        // attention_dec (« flash-decoding ») pour les têtes de 64 et 128 valeurs, et de 256 avec 4 têtes de requête au plus ;
        // GULLIVER_OLD_DECODE garde attention_part pour les mesures.
        static const bool old_decode = std::getenv("GULLIVER_OLD_DECODE") != nullptr;
        const int r = rep == 1 ? 0 : rep == 2 ? 1 : rep == 4 ? 2 : rep == 8 ? 3 : -1;
        if (!old_decode && r >= 0 && (l.hd == 64 || l.hd == 128)) kernel = k_attention_dec + 2 * r + (l.hd == 128 ? 1 : 0);
        else if (!old_decode && r >= 0 && r <= 2 && l.hd == 256) kernel = k_attention_dec + 8 + r;
        const attention_args a = { l.hd, rep, l.heads, l.q8 ? 1u : 0u, l.positions, part_len, parts, q_stride,
            table_stride, l.window, l.block_stride, l.k_slab, l.v_slab, l.head_stride, scales_at(l), gr.kv_div, att_wide, l.cap, 0 };
        impl_->use(kernel);
        impl_->bind(q, 0);
        impl_->bind(region, 1);
        impl_->bind(blocks, 2);
        impl_->bind(lengths, 3);
        impl_->bind(partial, 4);
        impl_->args(a, 5);
        impl_->bind(ctx, 6);
        impl_->groups(parts, l.heads, tokens, attention_threads);
        // Une seule partie a écrit elle-même les sorties.
        if (parts == 1) return;
        impl_->use(k_merge_attention);
        impl_->bind(partial, 0);
        impl_->bind(lengths, 1);
        impl_->bind(ctx, 2);
        impl_->args(a, 3);
        impl_->groups(l.heads * rep, tokens, 1, l.hd);
    }

    void metal_device::commands::attention_groups(metal_view q, metal_view region, metal_view blocks,
        metal_view lengths, metal_view picked, unsigned table_stride, unsigned tokens, unsigned rep0, unsigned parts,
        unsigned q_stride, metal_view partial, metal_view ctx, const kv_layout& l0, const index_layout& x,
        unsigned part_len)
    {
        if (tokens == 0) return;
        grouping gr = regroup(rep0, l0);
        // Quatre têtes de requête par threadgroup au plus : huit têtes de 256 valeurs dépasseraient sa mémoire.
        if (gr.rep == 8)
        {
            gr.kv_div *= 2;
            gr.l.heads *= 2;
            gr.rep = 4;
        }
        const kv_layout& l = gr.l;
        const int h = l.hd == 64 ? 0 : l.hd == 128 ? 1 : l.hd == 256 ? 2 : -1;
        if (h < 0 || l.window != 0)
            throw std::invalid_argument("metal_device: an attention over groups of other heads than its kernels take");
        const attention_args a = { l.hd, gr.rep, l.heads, l.q8 ? 1u : 0u, l.positions, part_len, parts, q_stride,
            table_stride, 0, l.block_stride, l.k_slab, l.v_slab, l.head_stride, scales_at(l), gr.kv_div, att_wide, l.cap, 0 };
        impl_->use(k_attention_groups + 3 * h + (gr.rep == 1 ? 0 : gr.rep == 2 ? 1 : 2));
        impl_->bind(q, 0);
        impl_->bind(region, 1);
        impl_->bind(blocks, 2);
        impl_->bind(lengths, 3);
        impl_->bind(partial, 4);
        impl_->args(a, 5);
        impl_->bind(ctx, 6);
        impl_->bind(picked, 7);
        impl_->args(x, 8);
        impl_->groups(parts, l.heads, tokens, attention_threads);
        if (parts == 1) return;
        impl_->use(k_merge_attention);
        impl_->bind(partial, 0);
        impl_->bind(lengths, 1);
        impl_->bind(ctx, 2);
        impl_->args(a, 3);
        impl_->groups(l.heads * gr.rep, tokens, 1, l.hd);
    }

    bool metal_device::neural_accelerators() const { return !impl_->nax.empty(); }

    const std::string& metal_device::accelerator_note() const { return impl_->nax_note; }

    unsigned metal_device::tile_tokens(unsigned rep, unsigned hd) const
    {
        if (!grouped_by_kernels(rep)) rep = 1;   // regroup()
        // attention_nax : 16 lignes de requête par simdgroup, 8 simdgroups (128 lignes) par défaut.
        if (!impl_->nax.empty() && nax_attention_index(rep, hd) >= 0) return 16 * nax_simdgroups() / rep;
        // Comme les instances d'attention_mtile (metal_kernels.metal) : 32 lignes de requête (16 pour des têtes de 256
        // valeurs, 8 pour 512), rep par token.
        if ((rep != 1 && rep != 2 && rep != 4 && rep != 8) || (hd != 64 && hd != 128 && hd != 256 && hd != 512)) return 0;
        return (hd == 512 ? 8 : hd == 256 ? 16 : 32) / rep;
    }

    bool metal_device::commands::flat_available(const metal_device& device)
    {
        return !device.impl_->nax.empty();
    }

    bool metal_device::commands::attention_flat(metal_view q, metal_view region, metal_view table, unsigned q_tokens,
        unsigned kv_len, unsigned q_heads, unsigned q_stride, const kv_layout& l, metal_view k, metal_view v, metal_view ctx)
    {
        static const bool no_split = std::getenv("GULLIVER_NO_FLAT_256") != nullptr;
        if (impl_->device->nax.empty() || (l.hd != 64 && l.hd != 128 && ((l.hd != 256 && l.hd != 512) || no_split))
            || q_heads % l.heads != 0
            || kv_len < q_tokens
            || l.cap > 0.0f)   // attention_flat ne connaît pas le plafond doux
            return false;
        if (q_tokens == 0) return true;
        const unsigned pad = (kv_len + 31) / 32 * 32;
        // Les arguments ont la disposition de gather_args et flat_args (metal_kernels_nax.metal).
        struct
        {
            uint32_t hd, q8, positions, kv_len, kv_pad;
            uint64_t block_stride, k_slab, v_slab, head_stride, scales;
        } g = { l.hd, l.q8 ? 1u : 0u, l.positions, kv_len, pad, l.block_stride, l.k_slab, l.v_slab, l.head_stride, scales_at(l) };
        impl_->use_nax(nax_kv_gather);
        impl_->bind(region, 0);
        impl_->bind(table, 1);
        impl_->args(g, 2);
        impl_->bind(k, 3);
        impl_->bind(v, 4);
        impl_->groups(pad, l.heads, 1, l.hd);
        static const bool no_window = std::getenv("GULLIVER_NO_FLAT_WINDOW") != nullptr;
        if (l.window != 0 && no_window) return false;
        struct { uint32_t q_len, kv_len, kv_pad, q_off, gqa, q_stride, window; } a =
            { q_tokens, kv_len, pad, kv_len - q_tokens, q_heads / l.heads, q_stride, l.window };
        /* Les têtes de 256 valeurs : deux simdgroups par 16 tokens (attention_flat_split), 256 fils ; de 512 (Gemma 4,
           Gulliver 7.13.0) : quatre simdgroups par 16 tokens et 32 tokens par threadgroup, 256 fils aussi. */
        impl_->use_nax(nax_flat + (l.hd == 512 ? 3 : l.hd == 256 ? 2 : l.hd == 128 ? 1 : 0));
        impl_->bind(q, 0);
        impl_->bind(k, 1);
        impl_->bind(v, 2);
        impl_->args(a, 3);
        impl_->bind(ctx, 4);
        const unsigned per_group = l.hd == 512 ? 32 : 64;
        impl_->groups((q_tokens + per_group - 1) / per_group, q_heads, 1, l.hd >= 256 ? 256 : 128);
        return true;
    }

    void metal_device::commands::attention_tiles(metal_view q, metal_view region, metal_view blocks, metal_view lengths,
        unsigned table_stride, metal_view tiles, unsigned n_tiles, unsigned rep0, unsigned q_stride, metal_view ctx,
        const kv_layout& l0)
    {
        if (n_tiles == 0) return;
        const grouping gr = regroup(rep0, l0);
        const unsigned rep = gr.rep;
        const kv_layout& l = gr.l;
        const int nax = impl_->device->nax.empty() ? -1 : nax_attention_index(rep, l.hd);
        if (nax >= 0)
        {
            const attention_args a = { l.hd, rep, l.heads, l.q8 ? 1u : 0u, l.positions, 0, 1, q_stride,
                table_stride, l.window, l.block_stride, l.k_slab, l.v_slab, l.head_stride, scales_at(l), gr.kv_div, att_wide, l.cap, 0 };
            impl_->use_nax(nax);
            impl_->bind(q, 0);
            impl_->bind(region, 1);
            impl_->bind(blocks, 2);
            impl_->bind(lengths, 3);
            impl_->bind(tiles, 4);
            impl_->args(a, 5);
            impl_->bind(ctx, 6);
            // nax_simdgroups() simdgroups de 16 lignes.
            impl_->groups(n_tiles, l.heads, 1, 32 * nax_simdgroups());
            return;
        }
        const int base = attention_kernel(rep, l.hd);
        if (base < 0) throw std::invalid_argument("metal_device: an attention of other heads than its kernels take");
        // Les têtes de 512 valeurs ont leurs instances à part, en deux tranches de 256 (troisième dimension de la grille).
        const bool wide = l.hd == 512;
        const int kernel = wide ? base - k_attention_part_512 + k_attention_mtile_512 : base - k_attention_part + k_attention_mtile;
        const attention_args a = { l.hd, rep, l.heads, l.q8 ? 1u : 0u, l.positions, 0, 1, q_stride,
            table_stride, l.window, l.block_stride, l.k_slab, l.v_slab, l.head_stride, scales_at(l), gr.kv_div, att_wide, l.cap, 0 };
        impl_->use(kernel);
        impl_->bind(q, 0);
        impl_->bind(region, 1);
        impl_->bind(blocks, 2);
        impl_->bind(lengths, 3);
        impl_->bind(tiles, 4);
        impl_->args(a, 5);
        impl_->bind(ctx, 6);
        // 4 simdgroups, 2 pour des têtes de 256 valeurs, 1 par tranche pour 512.
        impl_->groups(n_tiles, l.heads, wide ? 2 : 1, wide ? 32 : l.hd == 256 ? 64 : 128);
    }

    void metal_device::commands::flush()
    {
        // Le relevé par noyau (GULLIVER_GPU_PROFILE) lit ses horodatages dans un seul tampon : Swift n'envoie rien.
        gulliver_mtl_flush(impl_->cmds);
    }

    void metal_device::commands::finish()
    {
        long size = 0;
        char* error = gulliver_mtl_finish(impl_->cmds, &size);
        if (error) throw std::runtime_error(take(error, size));
    }

    double metal_device::commands::gpu_milliseconds() const
    {
        return gulliver_mtl_gpu_milliseconds(impl_->cmds);
    }

    double metal_device::commands::gpu_busy_milliseconds() const
    {
        return gulliver_mtl_gpu_busy_milliseconds(impl_->cmds);
    }

    long metal_device::commands::gpu_gaps(double* out, long max) const
    {
        return gulliver_mtl_gpu_gaps(impl_->cmds, out, max);
    }

    json metal_describe()
    {
        char* name = nullptr;
        long size = 0;
        uint64_t memory = 0, max_buffer = 0;
        bool unified = false;
        if (!gulliver_mtl_describe(&name, &size, &memory, &max_buffer, &unified)) return json();
        json d = json::object();
        d["type"] = "gpu";
        d["name"] = take(name, size);
        d["api"] = "Metal";
        d["memory"] = static_cast<unsigned long long>(memory);
        d["max_buffer"] = static_cast<unsigned long long>(max_buffer);
        d["unified_memory"] = unified;
        return d;
    }

}
