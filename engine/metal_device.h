// Copyright (C) 2026 Cydral Technology (cydraltechnology@gmail.com)
// License: Boost Software License   See LICENSE.txt for the full license.
#ifndef GULLIVER_ENGINE_METAL_DEVICE_H_
#define GULLIVER_ENGINE_METAL_DEVICE_H_

#include <cstdint>
#include <memory>
#include <string>

#include "../common/gguf_reader.h"

#include "../common/json.h"

namespace gulliver
{

    /*!
        Un tampon du GPU dans la mémoire qu'il partage avec le processeur : tous deux lisent et
        écrivent ses octets (contents()).  Il possède sa mémoire, ou enveloppe une mémoire qu'un
        autre objet possède (le mappage d'un fichier de modèle, la région d'un kv_pool), qui doit
        lui survivre.  Les copies partagent le même tampon.
    !*/
    class metal_buffer
    {
    public:
        metal_buffer() {}
        bool valid() const { return impl_ != nullptr; }
        void* contents() const { return contents_; }
        size_t bytes() const { return bytes_; }
        struct impl;
        std::shared_ptr<impl> impl_;
        void* contents_ = nullptr;
        size_t bytes_ = 0;
    };

    // L'endroit d'un tampon où commence un opérande d'un noyau.
    struct metal_view
    {
        const metal_buffer* buffer = nullptr;
        size_t offset = 0;
        metal_view() {}
        metal_view(const metal_buffer& b, size_t at = 0) : buffer(&b), offset(at) {}
    };

    class metal_device
    {
        /*!
            WHAT THIS OBJECT REPRESENTS
                Le GPU du Mac, via Metal (portage macOS) : sa file de commandes et les noyaux
                de metal_kernels.metal, que macOS compile à l'ouverture du périphérique.
                Le GPU partage la mémoire du processeur : il lit les poids dans le mappage du
                fichier de modèle et les clés et valeurs dans la région de leur pool, là où
                ils se trouvent, sans copie.  L'interface est en C++ simple : metal_device.cpp
                choisit les noyaux, et seul metal_device.swift parle à Metal (7.45.0).
        !*/
    public:
        /*!
            ensures
                - Ouvre le GPU et compile ses noyaux, ou renvoie null avec why renseigné : pas de
                  GPU, ou des noyaux qui ne compilent pas.
        !*/
        static std::unique_ptr<metal_device> open(std::string& why);

        ~metal_device();
        metal_device(const metal_device&) = delete;
        metal_device& operator=(const metal_device&) = delete;

        // Le nom du GPU, "Apple M2" par exemple.
        const std::string& name() const;
        // Le plus long tampon que le GPU accepte, et la mémoire que Metal lui conseille d'utiliser au plus.
        uint64_t max_buffer_bytes() const;
        uint64_t working_set_bytes() const;
        // Les noyaux compilés, par nom.
        int kernel_count() const;

        // Un tampon d'octets en mémoire partagée, mis à zéro ; invalide quand le GPU le refuse.
        metal_buffer allocate(size_t bytes);

        /*!
            ensures
                - Renvoie un tampon sur les pages entières qui contiennent [data, data + bytes),
                  sans copie, et met dans offset l'endroit où data s'y trouve ; invalide quand le
                  GPU le refuse (plus long que max_buffer_bytes(), par exemple).  La mémoire doit
                  rester mappée tant que le tampon existe.
        !*/
        metal_buffer wrap(const void* data, size_t bytes, size_t& offset);

        // Le nombre maximal de tokens d'une passe (MAX_TOKENS de metal_kernels.metal).
        static const unsigned max_tokens = 8;

        // Les positions d'une partie de l'attention (attention()).
        static const unsigned attention_part = 256;

        /*!
            WHAT THIS OBJECT REPRESENTS
                Les commandes d'une passe : les noyaux encodés dans l'ordre, chacun voyant ce
                que les précédents ont écrit, puis exécutés par finish(), qui attend le GPU.
                Un seul thread utilise un objet à la fois.
        !*/
        class commands
        {
        public:
            ~commands();
            commands(const commands&) = delete;
            commands& operator=(const commands&) = delete;

            /*!
                y[t * y_stride + r] = alpha * sum_i W[r][i] x[t * x_stride + i] + beta * y[...],
                r < rows, t < tokens (au plus max_tokens), W dans la disposition GGUF de type, des
                lignes de cols valeurs.  Renvoie false, sans rien encoder, pour un type sans noyau
                (Q4_K, Q5_K, Q6_K, Q8_0, Q5_0 et IQ4_XS en ont un).
            !*/
            bool matvec(gulliver::ggml_type type, metal_view W, long rows, long cols, metal_view x, unsigned tokens,
                unsigned x_stride, metal_view y, unsigned y_stride, float alpha = 1.0f, float beta = 0.0f);

            // Deux produits de matrices de même type et de mêmes colonnes sur les mêmes activations, W dans y
            // et W2 dans y2, en un seul dispatch (alpha 1, beta 0) ; rows un multiple de 16.
            bool matvec2(gulliver::ggml_type type, metal_view W, long rows, metal_view W2, long rows2, long cols,
                metal_view x, unsigned tokens, unsigned x_stride, metal_view y, unsigned y_stride, metal_view y2,
                unsigned y2_stride);

            // La ligne r de W (rows lignes de cols valeurs, type GGUF Q4_K ou Q6_K) développée en floats
            // dans out + r * out_stride, comme le fait qk_dequantize_row() ; false pour un autre type.
            bool dequantize(gulliver::ggml_type type, metal_view W, long rows, long cols, metal_view out,
                unsigned out_stride);

            /*!
                Y[t * y_stride + n] = alpha * sum_k X[t * x_stride + k] Wf[n * w_stride + k] + beta * Y[...],
                t < rows, n < cols, k < inner, en floats simple précision, via Metal Performance
                Shaders : les produits des prompts, Wf étant les poids que dequantize() a développés.
            !*/
            // La même chose en demi-précision (X et Wh en half, Y en floats), et ses deux préparations : les poids
            // développés en half, des lignes de floats copiées en half (Gulliver 6.7.0).
            void gemm_half(metal_view X, unsigned rows, unsigned inner, unsigned x_stride, metal_view Wh, unsigned cols,
                unsigned w_stride, metal_view Y, unsigned y_stride, float alpha = 1.0f, float beta = 0.0f,
                bool ta = false, bool tb = true);
            void to_half(metal_view x, unsigned rows, unsigned cols, unsigned x_stride, metal_view y, unsigned y_stride);
            bool dequantize_half(gulliver::ggml_type type, metal_view W, long rows, long cols, metal_view out, unsigned out_stride);
            // Y (rows x cols) = alpha op(X) . op(Wf) + beta Y, op transposant selon ta et tb (Gulliver 8.6.1, pour
            // l'entraîneur sur le GPU) : les défauts donnent X . Wf^T, la forme que le moteur emploie.  Les pas sont
            // ceux de la mémoire, avant transposition.
            void gemm(metal_view X, unsigned rows, unsigned inner, unsigned x_stride, metal_view Wf, unsigned cols,
                unsigned w_stride, metal_view Y, unsigned y_stride, float alpha = 1.0f, float beta = 0.0f,
                bool ta = false, bool tb = true);

            /*!
                ensures
                    - Le même produit répété sur un lot de batch matrices régulièrement espacées dans les mêmes
                      tampons ; les pas x_matrix, w_matrix et y_matrix sont en éléments.
                    - MPS n'encode qu'un noyau pour tout le lot, au lieu d'un par matrice.
            !*/
            void gemm_batch(metal_view X, unsigned rows, unsigned inner, unsigned x_stride, unsigned x_matrix,
                metal_view Wf, unsigned cols, unsigned w_stride, unsigned w_matrix, metal_view Y,
                unsigned y_stride, unsigned y_matrix, float alpha, float beta, bool ta, bool tb, unsigned batch);


            // y[r] = x[r] * gamma / sqrt(moyenne de x[r]^2 + eps), des lignes de width valeurs (x peut être y).
            void rms_norm(metal_view x, metal_view gamma, metal_view y, unsigned rows, unsigned width,
                unsigned x_stride, unsigned y_stride, float eps);

            // x[t * stride + i] += b[i], i < n, t < rows.
            void add_bias(metal_view x, metal_view b, unsigned n, unsigned stride, unsigned rows);

            // gate[i] = silu(gate[i]) * up[i], i < n.
            void silu_mul(metal_view gate, metal_view up, unsigned n);
            // y[i] = silu(gate[i]) * up[i] en demi-précision (y en half), i < n, sans écrire gate.
            void silu_mul_half(metal_view gate, metal_view up, unsigned n, metal_view y);
            // gate[i] = gelu(gate[i]) * up[i] (approximation tanh), i < n (Gemma 3, fork pour macOS).
            void gelu_mul(metal_view gate, metal_view up, unsigned n);
            // x[i] += s * y[i], i < n (Gemma 3, fork pour macOS).
            void add_rows(metal_view x, metal_view y, unsigned n, float s);
            // y[i] = x[i], i < n (les valeurs prises des clés, Gemma 4 12B, fork pour macOS).
            void copy_rows(metal_view y, metal_view x, unsigned n);

            /*!
                Les positions rotatives de tokens lignes de heads têtes de hd valeurs (stride floats
                par token) : les 2 * half premières valeurs de chaque tête tournent de
                cs[t * cs_stride + i] (cosinus) et cs[t * cs_stride + half + i] (sinus), par paires
                (i, i + half) quand neox, (2i, 2i + 1) sinon.
            !*/
            void rope(metal_view x, metal_view cs, unsigned tokens, unsigned heads, unsigned hd, unsigned half,
                bool neox, unsigned stride, unsigned cs_stride);

            /*!
                La norme par tête (comme rms_norm, de poids wq pour les q_heads têtes de q, wk pour les k_heads
                têtes de k) puis les positions rotatives (comme rope) des requêtes et des clés de tokens tokens,
                en place, en un seul lancement ; k_heads = 0 : les requêtes seules.  hd multiple de 32, au plus 512.
            !*/
            void qk_norm_rope(metal_view q, metal_view k, metal_view wq, metal_view wk, metal_view cs, unsigned tokens,
                unsigned q_heads, unsigned k_heads, unsigned hd, unsigned half, bool neox, unsigned q_stride,
                unsigned k_stride, unsigned cs_stride, float eps);

            /*!
                La disposition des clés et valeurs d'une couche dans la région d'un kv_pool :
                le bloc b à b * block_stride, les clés de la tête h à k_slab + h * head_stride, les
                valeurs à v_slab + h * head_stride, en entiers 8 bits avec leurs échelles (q8) ou
                en demi-flottants.
            !*/
            struct kv_layout
            {
                unsigned hd = 0;
                unsigned heads = 0;
                unsigned positions = 0;
                bool q8 = false;
                // La fenêtre glissante d'une couche (Gemma 3) : le token de longueur L voit ses window dernières
                // positions ; 0 sans fenêtre.
                unsigned window = 0;
                uint64_t block_stride = 0;
                uint64_t k_slab = 0;
                uint64_t v_slab = 0;
                uint64_t head_stride = 0;
                /*
                    Les octets entre le début des clés (ou des valeurs) d'une tête et leurs échelles (q8) : 0 pour
                    positions * hd, la place d'un pool dont toutes les couches ont des têtes de hd valeurs ; Gemma 4
                    range ses couches de 256 valeurs dans un pool de têtes de 512, leurs échelles après 512 valeurs.
                */
                uint64_t scales = 0;
                // Le plafond doux des scores (Olala) : cap * tanh(score / cap) ; 0 sans plafond.
                float cap = 0;
            };

            // Les clés et valeurs de tokens tokens (kv_stride floats par token) dans la ligne rows[t] du
            // bloc blocks[t] (int32), les clés et valeurs tournées en q8 (qk_rotate_row).
            void kv_store(metal_view k, metal_view v, unsigned kv_stride, metal_view region, metal_view blocks,
                metal_view rows, unsigned tokens, const kv_layout& layout);

            // Les requêtes de tokens tokens, heads têtes de hd valeurs, mises à l'échelle, et tournées en q8 ; avec
            // factors, chaque token t d'abord multiplié par factors[t] (float32 : la température de l'attention).
            void prepare_queries(metal_view q, unsigned tokens, unsigned heads, unsigned hd, unsigned q_stride,
                float scale, bool q8, const metal_view* factors = nullptr);

            // Les requêtes préparées (prepare_queries) et converties en demi-précision en un seul passage, pour
            // attention_flat : q reste intact, y reçoit le résultat.  Supprime l'aller-retour en float que
            // prepare_queries faisait avant to_half sur le chemin des prompts (Gulliver 9.1.8).
            void queries_half(metal_view q, metal_view y, unsigned tokens, unsigned heads, unsigned hd,
                unsigned q_stride, float scale, bool q8, const metal_view* factors = nullptr);

            // Les sorties de l'attention sur des valeurs q8, stockées tournées : chaque tête remise en place
            // (qk_unrotate_row ; fork pour macOS).
            void restore_outputs(metal_view o, unsigned tokens, unsigned heads, unsigned hd, unsigned stride);

            /*!
                L'attention de tokens tokens : le token t, dont les requêtes (préparées) se trouvent à
                q + t * q_stride, voit les lengths[t] premières positions de sa séquence, dont les
                blocs sont blocks[t * table_stride + j] ; rep têtes de requête partagent chaque tête
                de clés et valeurs.  Écrit les sorties à ctx + t * q_stride.  partial contient
                tokens * heads * parts * rep * (hd + 2) floats, parts couvrant la plus grande
                longueur par tranches de part_len positions ; avec une seule partie, rien ne va
                dans partial.
            !*/
            void attention(metal_view q, metal_view region, metal_view blocks, metal_view lengths,
                unsigned table_stride, unsigned tokens, unsigned rep, unsigned parts, unsigned q_stride,
                metal_view partial, metal_view ctx, const kv_layout& layout, unsigned part_len = attention_part);

            /*!
                Les couches Gated DeltaNet de qwen35 (fork pour macOS), comme
                cpu_runtime::linear_attention() les calcule (metal_kernels.metal) : mix contient,
                par token, les C canaux de la convolution (requêtes, clés, valeurs) ; states,
                l'état de chaque séquence à seq * slot_floats floats, celui de la couche à
                layer_offset (la fenêtre de la convolution, conv_floats floats, puis une matrice
                S x S par tête de valeurs, rangée par clés) ; segments, des triplets int32
                (séquence, premier token, nombre de tokens).
            !*/
            struct gdn_layout
            {
                unsigned C = 0, K = 0, Hk = 0, Hv = 0, S = 0;
                unsigned slot_floats = 0, layer_offset = 0, conv_floats = 0;
                float eps = 0.0f;
                // La porte de sortie : sigmoid(z) pour Qwen 4, SiLU(z) sinon.
                bool sigmoid = false;
            };
            // Convolution causale et SiLU de chaque canal, la fenêtre de chaque séquence mise à jour.
            void gdn_conv(metal_view mix, metal_view weights, metal_view states, metal_view segments,
                unsigned n_segments, const gdn_layout& l);
            // La convolution courte de LFM2 (fork pour macOS) : mix contient b, c et x (l.C valeurs chacun) par token ;
            // out reçoit c * conv(b * x), la fenêtre de chaque séquence mise à jour (l.K poids par canal).
            void short_conv(metal_view mix, metal_view weights, metal_view states, metal_view segments,
                unsigned n_segments, metal_view out, const gdn_layout& l);
            // Normes L2 des têtes de requêtes et de clés de tokens tokens.
            void gdn_l2norm(metal_view mix, unsigned tokens, const gdn_layout& l);
            // alpha devient l'oubli softplus(alpha + dt_bias) * ssm_a, beta la force sigmoid(beta).
            void gdn_gates(metal_view alpha, metal_view beta, metal_view dt_bias, metal_view ssm_a, unsigned tokens,
                const gdn_layout& l);
            // La règle delta de chaque tête de valeurs de chaque segment, ses sorties dans out (Hv * S par token).
            void gdn_delta(metal_view mix, metal_view alpha, metal_view beta, metal_view states, metal_view segments,
                unsigned n_segments, metal_view out, const gdn_layout& l);
            // out = norme RMS de chaque tête * weight * SiLU(z), ou sigmoid(z) (l.sigmoid).
            void gdn_norm(metal_view out, metal_view z, metal_view weight, unsigned tokens, const gdn_layout& l);
            // La requête et la porte de l'attention de qwen35, rangées tête par tête dans qg (2 * heads * hd par token).
            void split_gate(metal_view qg, metal_view q, metal_view gate, unsigned tokens, unsigned heads, unsigned hd);
            // x[i] *= sigmoid(gate[i]), i < n.
            void sigmoid_mul(metal_view x, metal_view gate, unsigned n);

            // Les copies du flux de Qwen 4, et la fenêtre de ses suites de mots, disposées comme hyper_args et ngram_args.
            struct hyper_layout
            {
                uint32_t width = 0;
                uint32_t streams = 0;
                uint32_t rank = 0;
                uint32_t lo_width = 0;
                float eps = 0;
            };
            struct ngram_layout
            {
                uint32_t width = 0;
                uint32_t taps = 0;
                uint32_t dilation = 0;
                uint32_t first = 0;
            };

            /*!
                Le flux élargi de Qwen 4 (9.19.1), comme cpu_runtime::hyper_read() et hyper_write() : streams copies de
                width valeurs par token.  hyper_norm normalise chaque copie à part ; hyper_act passe l'étage étroit
                (lo_width valeurs par token : rank, puis une par copie quand le bloc écrira) et range les forces
                d'écriture dans inject ; hyper_mix fait la moyenne pesée des copies ; hyper_write ajoute y à chacune.
            !*/
            void hyper_norm(metal_view x, metal_view gamma, metal_view y, unsigned tokens, const hyper_layout& l);
            void hyper_act(metal_view lo, metal_view inject, unsigned tokens, const hyper_layout& l);
            void hyper_mix(metal_view x, metal_view mix, metal_view y, unsigned tokens, const hyper_layout& l);
            void hyper_write(metal_view x, metal_view inject, metal_view y, unsigned tokens, const hyper_layout& l);
            // Les copies du courant de Mistral 5, et ses couches linéaires, disposées comme streams_args et delta_args.
            struct streams_layout
            {
                uint32_t width = 0;
                uint32_t streams = 0;
                float eps = 0;
                float read[4] = {};
                float write[4] = {};
                float mix[16] = {};
            };
            struct delta_layout
            {
                uint32_t C = 0, H = 0, N = 0, S = 0, V = 0;
                uint32_t slot_floats = 0, layer_offset = 0, conv_floats = 0;
                float eps = 0;
                float decay_min = 0;
            };

            /*!
                Mistral 5 (9.24.0), comme cpu_mistral5.cpp : streams_read donne à un bloc la somme pesée et normalisée
                des copies, streams_write les mélange et leur ajoute sa sortie y.  clamped_square est l'activation de
                ses blocs, layer_norm la norme centrée des clés de son index (out peut être x).  delta_product tient la mémoire de chaque
                tête d'une couche linéaire, après gdn_conv : N corrections par token, puis la lecture, sa porte z et sa
                norme (H * V valeurs par token dans out).
            !*/
            void streams_read(metal_view x, metal_view norm, metal_view y, unsigned tokens, const streams_layout& l);
            void streams_write(metal_view x, metal_view y, unsigned tokens, const streams_layout& l);
            void clamped_square(metal_view x, unsigned n);
            void layer_norm(metal_view x, metal_view weights, metal_view bias, metal_view out, unsigned width,
                unsigned rows, float eps);
            void delta_product(metal_view mix, metal_view alpha, metal_view beta, metal_view z, metal_view states,
                metal_view segments, unsigned n_segments, metal_view dt_bias, metal_view ssm_a, metal_view norm,
                metal_view out, const delta_layout& l);

            // Les couches d'Olala, disposées comme mamba_args et signal_args.
            struct mamba_layout
            {
                uint32_t H = 0, P = 0, N = 0, R = 0, S = 0;
                uint32_t slot_floats = 0, layer_offset = 0;
                float eps = 0;
            };
            struct mamba_weights
            {
                metal_view dt_bias, b_norm, c_norm, b_bias, c_bias, skip, mimo_x, mimo_z, mimo_o;
            };
            struct signal_layout
            {
                uint32_t H = 0, KV = 0, width = 0, rank = 0;
                uint32_t slot_floats = 0, tail_offset = 0;
                float gate_bias = 0;
            };

            /*!
                Olala, comme cpu_olala.cpp : relu_square est l'activation de ses experts, turn_towards fait tourner
                chaque ligne de x vers celle de u, mamba3 tient la mémoire de chaque tête d'une couche Mamba-3 (H * P
                valeurs par token dans out).  Pour l'attention : factor_rows forme les clés et les valeurs, shift_rows
                les mêle à celles du token d'avant (y n'est pas raw), heat_queries met les requêtes à l'échelle de
                leur tête et du token, signal_gate retire le bruit et passe la porte (y : une tête de moins par groupe).
            !*/
            // Chaque ligne de width valeurs est rendue divisée par son maximum, qui multiplie weights[ligne] (ou s'y
            // écrit, avec assign) : les carrés dépasseraient la demi-précision des produits.
            void relu_square(metal_view x, metal_view weights, unsigned width, unsigned rows, bool assign);
            // Ramener chaque ligne à une grandeur de 1 au plus (retenue dans peaks), puis la lui rendre.
            void level_rows(metal_view x, metal_view peaks, unsigned width, unsigned rows);
            void raise_rows(metal_view x, metal_view peaks, unsigned width, unsigned rows);
            void turn_towards(metal_view x, metal_view u, unsigned width, unsigned rows, float scale, float bias,
                unsigned layer);
            void mamba3(metal_view mix, metal_view dyn, metal_view states, metal_view segments, unsigned n_segments,
                const mamba_weights& w, metal_view out, const mamba_layout& l);
            void factor_rows(metal_view a, metal_view b, metal_view y, unsigned tokens, const signal_layout& l);
            void shift_rows(metal_view raw, metal_view share, metal_view y, metal_view states, metal_view segments,
                unsigned n_segments, metal_view lengths, const signal_layout& l);
            void heat_queries(metal_view q, metal_view heads, metal_view per_token, unsigned tokens,
                const signal_layout& l);
            void signal_gate(metal_view ctx, metal_view noise, metal_view gate, metal_view y, unsigned tokens,
                const signal_layout& l);
            /*!
                Les suites de mots de Qwen 4, comme cpu_runtime::ngram_embedding() : la porte de chaque copie, puis la
                convolution dilatée des tokens d'une séquence, dont history garde les (taps - 1) * dilation lignes
                d'avant.  ngram_keep écrit dans out, qui n'est pas history, celles que lira la suite après first tokens.
            !*/
            void ngram_gate(metal_view keys, metal_view queries, metal_view values, metal_view y, unsigned tokens,
                const hyper_layout& l);
            void ngram_conv(metal_view x, metal_view gated, metal_view history, metal_view rows, metal_view weights,
                unsigned tokens, const ngram_layout& l);
            void ngram_keep(metal_view history, metal_view rows, metal_view out, unsigned first, const ngram_layout& l);

            // L'index de l'attention de Qwen 4, disposé comme index_args (metal_kernels.metal).
            struct index_layout
            {
                uint32_t width = 0;    // les valeurs d'une clé
                uint32_t heads = 0;    // les têtes de requête de l'index
                uint32_t group = 0;    // les positions d'un groupe
                uint32_t budget = 0;   // les groupes qu'un token lit au plus
                uint32_t first = 0;    // la position du premier token de la passe
                uint32_t count = 0;    // ses tokens
                uint32_t stride = 0;   // les notes d'un token : autant que de groupes complets, au moins
                uint32_t weighted = 0; // tenu par index_select : 1 quand les têtes ont des poids
            };
            /*!
                L'attention à index de Qwen 4 (9.19.1), comme cpu_runtime::indexed_attention() et sparse_attention(),
                une séquence à la fois.  tail garde les group dernières clés de l'index, celle de la position p à la
                ligne p % group.  index_groups écrit la moyenne des clés de chaque groupe que la passe achève (à
                normaliser et tourner par qk_norm_rope) ; index_keep avance tail (out peut être tail) ; index_select
                note les groupes complets d'avant chaque token (scores, stride par token) et range les budget
                meilleurs, dans l'ordre des positions, dans picked (weights : un poids signé par token et par
                tête, pour Mistral 5, dont les groupes font une position) ; attention_groups fait l'attention de chaque
                token sur ces groupes et sur les positions du groupe inachevé.  parts couvre budget * group +
                group - 1 positions au plus par tranches de part_len.
            !*/
            void index_groups(metal_view tail, metal_view keys, metal_view out, const index_layout& l);
            void index_keep(metal_view tail, metal_view keys, metal_view out, const index_layout& l);
            void index_select(metal_view q, metal_view groups, metal_view lengths, metal_view scores,
                metal_view picked, unsigned tokens, const index_layout& l, const metal_view* weights = nullptr);
            void attention_groups(metal_view q, metal_view region, metal_view blocks, metal_view lengths,
                metal_view picked, unsigned table_stride, unsigned tokens, unsigned rep, unsigned parts,
                unsigned q_stride, metal_view partial, metal_view ctx, const kv_layout& layout,
                const index_layout& index, unsigned part_len = attention_part);

            /*!
                Le mélange d'experts (fork pour macOS), comme cpu_runtime::moe_ffn() :
                matvec_id calcule, pour chaque case s < slots, la ligne s de y avec l'expert
                ids[s] (int32) d'un tenseur d'experts dont W est le premier et expert_bytes le pas,
                sur la ligne s / x_div de x ; false pour un type sans noyau.  Les experts ont, en plus des
                types de matvec, Q2_K, Q3_K, IQ3_XXS, IQ3_S, IQ2_S et MXFP4 (Mistral 5).
            !*/
            bool matvec_id(gulliver::ggml_type type, metal_view W, long rows, long cols, uint64_t expert_bytes,
                metal_view x, unsigned x_stride, unsigned x_div, metal_view ids, unsigned slots, metal_view y,
                unsigned y_stride);
            /*!
                Les experts des prompts, par produits groupés (fork pour macOS).  moe_group range les cases
                (token * top_k + rang) de chaque expert dans list (capacity entiers par expert, capacity >= tokens),
                leurs nombres dans counts (experts entiers), les tuiles de travail dans work (moe_tiles_most()
                paires d'entiers au plus) et deux jeux d'arguments de lancement dans dispatch (6 entiers) : pour des
                produits de rows_a lignes (which 0) et de rows_b lignes (which 1), multiples de 32.  matmul_id
                calcule ensuite, pour chaque case s de chaque expert e, y[s] = W_e . x[s / x_div], comme
                matvec_id ; les colonnes sont un multiple de 64.  false pour un type sans noyau.
            !*/
            void moe_group(metal_view ids, unsigned slots, unsigned experts, unsigned capacity, metal_view list,
                metal_view counts, metal_view work, metal_view dispatch, unsigned rows_a, unsigned rows_b);
            static unsigned moe_tiles_most(unsigned slots, unsigned experts);
            bool matmul_id(gulliver::ggml_type type, metal_view W, long rows, long cols, uint64_t expert_bytes,
                uint64_t row_bytes, metal_view x, unsigned x_stride, unsigned x_div, metal_view list, metal_view counts,
                metal_view work, unsigned capacity, metal_view dispatch, unsigned which, metal_view y, unsigned y_stride);
            // y[t * y_stride + r] = sum_i W[r][i] x[t * x_stride + i], W en floats (le routeur).
            void matvec_f32(metal_view W, unsigned rows, unsigned cols, metal_view x, unsigned tokens,
                unsigned x_stride, metal_view y, unsigned y_stride);
            // Softmax des logits (experts par token), les top_k plus probables dans ids et weights ; avec sigmoid
            // (LFM2-MoE), le choix sur sigmoid(logit) + bias et les poids sigmoid(logit) renormalisés ; avec scale
            // (Gemma 4 26B-A4B), le poids de chaque expert choisi multiplié ensuite par scale[expert]. sigmoid = 2
            // (Mistral 5) : le bias s'ajoute au logit, avant la sigmoïde.
            void moe_route(metal_view logits, unsigned experts, unsigned top_k, bool norm, metal_view ids,
                metal_view weights, unsigned tokens, unsigned sigmoid, metal_view bias, const metal_view* scale = nullptr);
            // g[t] = sigmoid(x[t] . w), x de d valeurs par token.
            void shared_gate(metal_view x, metal_view w, metal_view g, unsigned d, unsigned tokens);
            // x[t] += scale * (sum_k weights[t][k] y[t * top_k + k] + g[t] shared[t]), shared seulement s'il est donné ;
            // avec assign, x[t] reçoit la somme au lieu de l'ajouter.
            void moe_combine(metal_view x, metal_view y, metal_view weights, const metal_view* shared, metal_view g,
                unsigned d, unsigned top_k, unsigned tokens, float scale, bool assign = false);

            /*!
                L'attention des prompts en tuiles, par instructions matricielles (fork pour macOS) :
                tiles contient n_tiles paires int32 (premier token, nombre de tokens), des tokens
                consécutifs d'une même séquence, tile_tokens(rep, hd) au plus par tuile ; le reste
                comme attention(), sans parties.
            !*/
            /*!
                L'attention des q_tokens tokens d'un prompt d'une seule séquence (chantier Vitesse, 2026-11-22) : ses
                clés et valeurs, kv_len positions dont table (int32) donne les blocs, rangées en demi-précision dans
                k et v (flat_bytes() octets chacun), puis l'attention causale de MLX (le prompt occupe les dernières
                positions).  Des têtes de 64, 128 ou 256 valeurs, avec ou sans fenêtre glissante (l.window) ; les requêtes préparées (prepare_queries).
                Renvoie false, sans rien écrire, quand le GPU n'a pas les accélérateurs ou que la couche ne s'y prête
                pas : l'appelant prend attention_tiles().
            !*/
            bool attention_flat(metal_view q, metal_view region, metal_view table, unsigned q_tokens, unsigned kv_len,
                unsigned q_heads, unsigned q_stride, const kv_layout& layout, metal_view k, metal_view v, metal_view ctx);
            static bool flat_available(const metal_device& device);
            static size_t flat_bytes(unsigned kv_len, unsigned kv_heads, unsigned hd)
            {
                return static_cast<size_t>((kv_len + 31) / 32 * 32) * kv_heads * hd * 2;
            }

            void attention_tiles(metal_view q, metal_view region, metal_view blocks, metal_view lengths,
                unsigned table_stride, metal_view tiles, unsigned n_tiles, unsigned rep, unsigned q_stride,
                metal_view ctx, const kv_layout& layout);

            /*!
                ensures
                    - Exécute les commandes et les attend ; lève std::runtime_error quand le
                      GPU les fait échouer.
            !*/
            void finish();

            /*!
                ensures
                    - Envoie au GPU les commandes déjà écrites, sans les attendre ; les suivantes vont
                      dans un nouveau tampon, que le GPU exécute après elles.  finish() les attend toutes.
            !*/
            void flush();

            // Le temps que le GPU a mis pour les commandes, en millisecondes, une fois finish() revenu.
            // Majorant : l'intervalle du début du premier tampon au bout du dernier, trous compris.
            double gpu_milliseconds() const;

            // La somme des durées de chaque tampon : minorant de l'occupation du GPU, sans les trous où il
            // attendait que le processeur encode la suite.  Les deux encadrent le temps réellement calculé.
            double gpu_busy_milliseconds() const;

            /*!
                ensures
                    - Écrit dans out, dans l'ordre d'envoi, le temps où le GPU avait fini un tampon et attendait
                      le suivant de la même passe, en millisecondes ; n-1 valeurs pour n tampons envoyés.
                    - Rend le nombre écrit, borné par max ; n'écrit rien au-delà.
            !*/
            long gpu_gaps(double* out, long max) const;

        private:
            friend class metal_device;
            commands(metal_device& device);
            struct impl;
            std::unique_ptr<impl> impl_;
        };

        // Une nouvelle passe de commandes.
        std::unique_ptr<commands> begin();

        // Les tokens d'une tuile d'attention_tiles() pour rep têtes de requête par tête de clés et des têtes de hd valeurs.
        unsigned tile_tokens(unsigned rep, unsigned hd) const;

        // Vrai quand les noyaux des accélérateurs neuronaux du M5 sont prêts (attention_nax pour les prompts) ;
        // accelerator_note() le dit en une ligne pour les journaux.
        bool neural_accelerators() const;
        const std::string& accelerator_note() const;

    private:
        metal_device();
        struct impl;
        std::unique_ptr<impl> impl_;
    };

    // Le GPU tel que describe() le liste, {"type": "gpu", "name", "memory", "max_buffer"}, sans
    // compiler les noyaux ; null quand le Mac n'a pas de GPU que Metal atteint.
    json metal_describe();

}

#endif // GULLIVER_ENGINE_METAL_DEVICE_H_
