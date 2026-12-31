// Copyright (C) 2026 Cydral Technology (cydraltechnology@gmail.com)
// License: Boost Software License   See LICENSE.txt for the full license.
#ifndef GULLIVER_ENGINE_CPU_RUNTIME_H_
#define GULLIVER_ENGINE_CPU_RUNTIME_H_

#include <algorithm>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

#include "kv_cache.h"
#include "model_file.h"
#include "offload.h"

namespace gulliver
{
    class metal_device;
}
#include "qkernels.h"
#include "runtime.h"
#include "thread_pool.h"

namespace gulliver
{

    class cpu_runtime : public model_runtime
    {
        /*!
            WHAT THIS OBJECT REPRESENTS
                La passe avant d'un modèle décodeur seul sur le processeur.

                Les poids restent dans le mappage mémoire du fichier GGUF, sous leur forme
                quantifiée, et chaque produit passe par les noyaux de qkernels.h.  Les
                activations sont des floats simple précision ; les clés et valeurs sont
                stockées dans un kv_pool, en demi-précision ou en entiers 8 bits par groupes de
                kv_q8_group valeurs (kv_format), une séquence paginée par emplacement de requête.

                Le chemin numérique suit les implémentations de référence des familles prises
                en charge : blocs résiduels à pré-normalisation avec des normes RMS, attention
                à requêtes groupées avec positions rotatives (paires consécutives ou moitiés,
                avec des ajustements de fréquence linéaires, YaRN, llama 3 ou LongRoPE), biais
                QKV optionnels et normalisation QK par tête, blocs feed-forward SwiGLU ou
                mélanges d'experts SwiGLU, et les facteurs d'échelle globaux des familles qui
                les déclarent.  Les matrices fusionnées de phi3 (attn_qkv, et ffn_up avec la
                porte) sont utilisées comme plages de lignes, un produit par plage.

                L'attention s'exécute directement sur les clés paginées de chaque séquence, par
                tuiles : une tâche prend les têtes qui partagent une tête de clés et valeurs
                pour jusqu'à tile_rows lignes de tokens consécutifs d'une séquence, et lit le
                cache bloc après bloc avec un maximum et une somme courants (le softmax de
                FlashAttention), si bien que chaque clé et valeur lue en mémoire sert toutes
                les lignes de la tuile.  Quand les tuiles sont moins nombreuses que les
                threads, comme dans la génération d'une seule réponse, les positions de chaque
                tuile sont découpées en plages que des tâches lisent pour toutes les têtes du
                groupe, et les sommes partielles des plages sont fusionnées (le découpage de
                FlashDecoding).

                Avec un matmul_offload, les produits avec les matrices de poids passent par
                lui, et il décide, produit par produit, si un périphérique les calcule.  Quand
                l'offload calcule des couches entières (layer_pass), le runtime d'un modèle
                dense lui confie les couches de ses passes, une fois que les logits de passes
                du périphérique sur probe_tokens tokens, et sur les tokens à partir desquels il
                développe les poids par tuiles, ont concordé avec ceux du processeur seul : les
                états cachés restent alors sur le périphérique, et le processeur garde
                l'attention.  Les lots avec des tranches DeepStack gardent les produits, de
                même que chaque passe après un échec du périphérique.

                Un lot qui donne les positions rotatives de ses tokens (forward_batch::
                positions) fait tourner chaque paire d'une tête selon la composante de position
                que nomme sa section (model_config::rope_sections), et les lignes qu'il donne
                comme embeddings les prennent à la place de la table d'embeddings, leurs
                tranches DeepStack étant ajoutées à leurs états cachés après les premières
                couches.  Un lot sans elles exécute le chemin des modèles de texte sans
                changement.
        !*/
    public:
        cpu_runtime(std::shared_ptr<model_file> file, const model_config& config, thread_pool& pool,
            size_t kv_budget_bytes, long kv_block_positions = 256, kv_format kv_type = kv_format::f16);
        ~cpu_runtime() override;

        const model_config& config() const override { return cfg_; }

        int create_sequence() override;
        void release_sequence(int seq) override;
        long sequence_length(int seq) const override;
        void truncate_sequence(int seq, long length) override;
        bool reserve_sequence(int seq, long length) override;
        bool copy_sequence(int src, int dst, long length) override;
        long resume_point(int seq, long length) const override;

        void forward(const forward_batch& batch, std::vector<float>& logits) override;

        size_t kv_bytes_used() const override { return kv_.used_blocks() * kv_.block_bytes(); }
        size_t kv_bytes_budget() const override { return kv_.max_blocks() * kv_.block_bytes(); }
        size_t kv_bytes_per_token() const override
        {
            return 2 * static_cast<size_t>(cfg_.n_kv_layers()) * cfg_.n_kv_heads
                * kv_row_bytes(kv_.format(), cfg_.head_dim);
        }
        kv_format kv_type() const { return kv_.format(); }
        // Le contrôle de la mémoire du système avant chaque nouveau bloc de clés et valeurs (kv_pool::set_guard).
        void set_kv_guard(std::function<bool(size_t, size_t)> guard) { kv_.set_guard(std::move(guard)); }
        void trim_memory() override { kv_.trim(); }
        void set_busy(bool busy) override
        {
            if (offload_) offload_->set_busy(busy);
        }
        size_t weight_bytes() const override { return static_cast<size_t>(file_->size()); }

        std::string description() const override;

        // Confie les produits, ou les couches, des passes suivantes à un périphérique.
        void set_offload(std::unique_ptr<matmul_offload> offload);

        /*!
            requires
                - device survit à cet objet.
            ensures
                - Confie au GPU du Mac, entières, les passes d'au plus metal_device::max_tokens
                  tokens d'un modèle dense (les étapes de génération) : une commande par passe
                  (cpu_runtime_metal.cpp).  La première de ces passes vérifie le GPU par rapport
                  au processeur sur des étapes de sonde ; log reçoit le résultat, et un GPU qui
                  n'est pas d'accord, ou qui échoue plus tard, laisse les passes au processeur.
                  Sans effet pour un modèle que les noyaux du GPU ne couvrent pas.
        !*/
        void set_gpu(metal_device& device, std::function<void(int, const std::string&)> log);

        /*
            Les prompts que lit le GPU : les passes de min_tokens tokens ou plus (9 au moins, les étapes
            d'au plus metal_device::max_tokens tokens lui allant de toute façon) dont le contexte finit en
            deçà de max_positions positions ; max_positions à 0 laisse chaque prompt au processeur.
            half_products à false calcule leurs produits en floats, plus lents et plus justes, sans essayer la
            demi-précision (les tests).  Avant set_gpu().
        */
        void set_gpu_prompts(long min_tokens, long max_positions, bool half_products = true)
        {
            gpu_prompt_min_ = std::max<long>(9, min_tokens);
            gpu_prompt_context_ = std::max<long>(0, max_positions);
            gpu_half_products_ = half_products;
        }

        void watch_experts(bool on) override { watch_experts_ = on; }
        const std::vector<uint32_t>& expert_uses() const override { return expert_uses_; }

        // Fait le contrôle du GPU maintenant, au chargement du modèle, plutôt qu'à sa première passe.
        void check_gpu() { if (gpu_) gpu_ready(); }

        // Ce que font les passes du modèle avec le GPU, pour l'état du service.
        struct gpu_usage
        {
            std::string state = "off";  // "on", "checking" (avant son contrôle) ou "off"
            std::string reason;         // pourquoi "off", quand un modèle ou un contrôle l'a refusé
            size_t bytes = 0;           // ses tampons ; les poids et les clés et valeurs sont partagés, non comptés
        };
        // Sûr pendant que les passes s'exécutent sur un autre thread.
        gpu_usage gpu_use() const;

        /*!
            requires
                - aucune passe avant n'a été exécutée, ou les diviseurs rotatifs restent les mêmes.
            ensures
                - Choisit les diviseurs rotatifs d'un modèle avec LongRoPE pour des séquences
                  d'au plus positions tokens (select_rope_factors()).
        !*/
        void set_context(long positions);

        const std::vector<float>& hidden() const override { return hidden_out_; }

    private:
        struct layer
        {
            std::vector<float> attn_norm, ffn_norm, q_norm, k_norm, bq, bk, bv;
            weight_matrix wq, wk, wv, wo;
            weight_matrix w_gate, w_up, w_down;
            weight_matrix router;
            std::vector<weight_matrix> e_gate, e_up, e_down;
            // Le biais du choix des experts (LFM2-MoE, model_config::expert_sigmoid).
            std::vector<float> expert_bias;
            // Une couche Gated DeltaNet (model_config::linear_layer()) : ses projections des requêtes, clés et
            // valeurs (w_mix), de la porte de sortie (w_z), de l'oubli (w_alpha) et de la force d'écriture
            // (w_beta), sa convolution (ssm_conv_kernel poids par canal), dt_bias, ssm_a (-exp(A_log)), la
            // norme de ses têtes et sa projection de sortie.
            weight_matrix w_mix, w_z, w_alpha, w_beta, w_ssm_out;
            std::vector<float> conv1d, dt_bias, ssm_a, ssm_norm;
            // L'expert partagé de qwen35moe et sa porte (model_config::d_ffn_shared).
            weight_matrix sh_gate, sh_up, sh_down;
            std::vector<float> sh_gate_inp;
            /*
                Gemma 4 : les normes après l'attention et après le bloc feed-forward, l'échelle de la sortie de
                la couche, et le bloc de son entrée par couche (porte, projection et norme).  Une couche dont le
                fichier n'a pas d'attn_v prend ses clés comme valeurs (v_from_k).
            */
            std::vector<float> post_attn_norm, post_ffn_norm, ple_norm;
            /*
                Gemma 4 26B-A4B (model_config::dense_beside_experts) : la norme après le bloc dense, celles avant
                et après les experts, l'échelle de l'entrée du routeur et celle de la sortie de chaque expert.
            */
            std::vector<float> post_dense_norm, pre_experts_norm, post_experts_norm, router_scale, expert_scale;
            weight_matrix ple_gate, ple_proj;
            /*
                Qwen4 (cpu_qwen4.cpp) : la lecture et l'écriture des hyper-connexions autour du mélange des tokens
                (0) et des experts (1) ; l'index d'une couche d'attention ; et, sur la couche ple_layer, les
                projections, les normes et la convolution des plongements de n-grammes.
            */
            std::vector<float> hc_norm[2];
            weight_matrix hc_down[2], hc_up[2];
            weight_matrix index_q, index_k;
            std::vector<float> index_q_norm, index_k_norm;
            weight_matrix ngram_key, ngram_value;
            std::vector<float> ngram_norm_key, ngram_norm_query, ngram_norm_conv, ngram_conv;
            /*
                Mistral 5 (cpu_mistral5.cpp) : la lecture, l'écriture et le mélange des copies du courant résiduel
                autour du mélange des tokens (0) et du bloc feed-forward (1), la lecture des experts ; le poids des
                têtes de l'index et les biais de ses normes ; l'entrée et la sortie de l'espace des experts.
            */
            std::vector<float> stream_read[2], stream_write[2], stream_mix[2], experts_read;
            weight_matrix index_proj, latent_down, latent_up;
            std::vector<float> index_q_bias, index_k_bias;
            /*
                Olala (cpu_olala.cpp) : l'échelle et le biais de l'angle dont le mélange des tokens (0) et les
                experts (1) inclinent le courant ; les projections d'une couche Mamba-3, les normes et les biais de
                ses vecteurs d'écriture (b) et de lecture (c), son passage direct et les poids de ses paires ; les
                deux facteurs des clés et des valeurs d'une couche d'attention, leur décalage, la part de sa tête
                de bruit et l'échelle de ses scores.
            */
            float turn_scale[2] = { 0.0f, 0.0f }, turn_bias[2] = { 0.0f, 0.0f };
            weight_matrix w_ssm_in, w_ssm_dyn;
            std::vector<float> b_norm, c_norm, b_bias, c_bias, ssm_skip, mimo_x, mimo_z, mimo_o;
            weight_matrix wa_k, wb_k, wa_v, wb_v, shift_k, shift_v, w_noise;
            std::vector<float> softmax_scaler;
            float out_scale = 1.0f;
            bool v_from_k = false;
        };

        // Le nombre maximal de lignes de requêtes d'une tuile d'attention : les scores d'une tuile sur un
        // bloc du cache restent dans quelques dizaines de kilo-octets.
        static const long tile_rows = 64;

        // Le nombre minimal de positions d'une plage du découpage de l'attention (attention()).
        static const long part_positions = 256;

        // Le nombre de tâches visé par le découpage de l'attention, fixe pour que les réponses ne dépendent
        // pas du nombre de threads.  16 : aussi rapide que l'ancien découpage par threads sur le Mac mini
        // (18 threads) et sur le M2 (8), en mesures alternées ; 8 perdait 15 % sur le Mac mini.
        static const long part_workers = 16;

        // Les tokens des passes qui comparent les couches du périphérique au processeur.
        static const long probe_tokens = 8;

        // Les échecs consécutifs par manque de mémoire du périphérique après lesquels les couches restent sur
        // le processeur.
        static const int max_layer_pass_memory_failures = 4;

        // Les passes qui suivent un contrôle de la layer pass reporté par manque de place, avant le suivant.
        static const int layer_pass_check_interval = 64;

        // Tokens consécutifs d'un segment du lot, qui font leur attention ensemble.
        struct attention_tile
        {
            int sequence;
            long start;     // premier token dans le lot
            long count;
        };

        // Les tampons d'un thread de l'attention.
        struct attention_work
        {
            aligned_floats q, s, o, max, sum, scratch;
        };

        void rms_norm_rows(const float* x, const float* gamma, float* y, long rows, long width, float eps);
        void ensure_rope(long positions);
        // La rotation des têtes d'une couche (layer), avec la table de son type (fenêtre glissante de gemma4 ou non).
        void apply_rope(float* rows, long n_rows, long n_heads, const std::vector<long>& positions, long layer = -1);
        // La rotation des tokens d'un lot qui donne leurs positions : les cosinus et sinus de
        // chaque paire de chaque token, rassemblés une fois par passe (prepare_given_positions),
        // puis appliqués aux requêtes et aux clés de chaque couche.
        void prepare_given_positions(const forward_batch& batch, long T);
        void apply_given_rope(float* rows, long n_rows, long n_heads);
        // Les lignes du lot qui viennent d'un encodeur : leurs embeddings, et la tranche d'une
        // couche DeepStack ajoutée après celle-ci.
        void check_given_embeddings(const forward_batch& batch, long T) const;
        void add_given_embeddings(const forward_batch& batch, long slice);
        // Les clés et valeurs des tokens d'un lot, écrites dans les blocs de leurs séquences.
        // slot : la place des clés et valeurs dans les blocs ; layer : la couche, qui donne la largeur de ses têtes
        // et sa fenêtre (gemma4).
        void store_keys_values(long slot, const forward_batch& batch, long layer = -1);
        void attention(long slot, const forward_batch& batch, const std::vector<long>& positions, long layer = -1);
        // Les entrées par couche de gemma4 (model_config::d_per_layer), dans ple_ : n_layers x d_per_layer valeurs
        // par token, calculées une fois par passe à partir des tokens et de leurs embeddings.
        void per_layer_inputs(const std::vector<int>& tokens);
        // Les experts de la couche sur xn_, routés d'après router_in (xn_ quand il est nul) ; leur somme dans tmp_.
        void moe_ffn(const layer& L, long n_tokens, const float* router_in = nullptr);
        // Le bloc feed-forward dense de la couche sur xn_, dans tmp_ (SwiGLU, ou GELU(porte) * up pour gemma4).
        void dense_ffn(const layer& L, long n_tokens, long width);
        // Le bloc dense et les experts côte à côte de Gemma 4 26B-A4B (model_config::dense_beside_experts).
        void dense_and_experts(const layer& L, long n_tokens);
        // Une couche Gated DeltaNet sur les lignes normalisées xn_, dans tmp_ ; linear est son rang parmi les
        // couches linéaires, qui situe son état dans celui de chaque séquence.
        void linear_attention(const layer& L, long linear, const forward_batch& batch);
        // Une convolution courte de LFM2 sur les lignes normalisées xn_, dans tmp_, avec le même rang linear.
        void short_convolution(const layer& L, long linear, const forward_batch& batch);
        void embed(const std::vector<int>& tokens);
        // Qwen4 (cpu_qwen4.cpp).
        void load_qwen4_layer(const model_file& f, long li);
        void load_qwen4_output(const model_file& f);
        // Les couches de Qwen4 sur les embeddings x_ ; leurs lignes demandées, lues par la dernière
        // hyper-connexion, vont dans hidden_out_.
        void run_qwen4_layers(const forward_batch& batch);
        // La rotation de têtes de n'importe quelle largeur, celles de l'index compris.
        void rotate_heads(float* rows, long n_rows, long n_heads, long head_dim);
        // Mélange les copies du flux en une entrée de d_model valeurs ; inject remplit aussi inject_.
        void hyper_read(const float* rows, long n, const std::vector<float>& norm, const weight_matrix& down,
            const weight_matrix& up, bool inject, float* mixed);
        // Ajoute la sortie y d'un bloc à chaque copie du flux, avec les poids de inject_.
        void hyper_write(const float* y, long T);
        // Les lignes de la table des n-grammes de chaque token, dans window_, et les derniers tokens gardés dans
        // l'état de chaque séquence.
        void ngram_rows(const forward_batch& batch);
        void ngram_embedding(const forward_batch& batch);
        void indexed_attention(long li, const forward_batch& batch);
        void sparse_attention(long li, const forward_batch& batch);
        // Mistral 5 (cpu_mistral5.cpp).
        void load_mistral5_layer(const model_file& f, long li);
        // Les couches sur les embeddings x_ ; les lignes demandées vont dans hidden_out_.
        void run_mistral5_layers(const forward_batch& batch);
        // La somme pesée des copies du courant de n tokens, normalisée ; et l'écriture de la sortie y d'un bloc.
        void streams_read(const float* rows, long n, const std::vector<float>& weights, const std::vector<float>& norm,
            float* y);
        void streams_write(const float* y, long T, const std::vector<float>& mix, const std::vector<float>& weights);
        // Les blocs lisent xn_ et écrivent dans tmp_ ; latent_experts lit aussi shortcut_.
        void delta_product(const layer& L, long slot, const forward_batch& batch);
        void single_key_attention(long li, const forward_batch& batch);
        void clamped_ffn(const weight_matrix& up, const weight_matrix& down, long T, long width);
        void latent_experts(const layer& L, long T);
        // Olala (cpu_olala.cpp).
        void load_olala_layer(const model_file& f, long li);
        // Les couches sur les embeddings x_ ; les lignes demandées vont dans hidden_out_.
        void run_olala_layers(const forward_batch& batch);
        // Les blocs lisent x_ et écrivent dans tmp_.
        void mamba3(const layer& L, long slot, const forward_batch& batch);
        void differential_attention(long li, const forward_batch& batch);
        void olala_experts(const layer& L, long T);
        // Incline chaque ligne de x_ vers celle de g, sans changer sa longueur.
        void turn_towards(const float* g, float scale, float bias, long li, long T);
        // Où commencent, dans l'état d'une séquence, les clés du groupe inachevé d'une couche d'attention, puis
        // l'état des n-grammes.
        size_t index_tail_offset(long slot) const;
        size_t ngram_state_offset() const;
        // Coupe les groupes de l'index d'une séquence à length positions, ou les copie d'une autre.
        void cut_index_groups(int seq, long length);
        void copy_index_groups(int from, int to, long length);
        /*
            La passe avant, avec les couches sur le périphérique via layer_pass_ quand on_device vaut
            true ; false quand le périphérique n'a pas pris la passe, qui n'a alors rien fait.
        */
        bool run(const forward_batch& batch, std::vector<float>& logits, bool on_device);
        // Les lignes que gardent les couches à clés partagées (Gemma 4) : celles des logits (fork pour macOS).
        bool narrow_rows(const forward_batch& batch, forward_batch& narrowed, long& T);
        bool takes_layer_pass(const forward_batch& batch) const;
        int probe_layer_pass(long n, std::string& detail);
        void check_layer_pass();
        void drop_layer_pass(const std::string& why);
        // Y = X W^T via l'offload quand il y en a un, avec les noyaux de qkernels.h
        // sinon.
        void product(const weight_matrix& W, const float* X, long n, long x_stride, float* Y, long y_stride,
            qk_path path = qk_path::automatic);

        // Les passes sur le GPU du Mac (cpu_runtime_metal.cpp).
        struct gpu_state;
        // Partagé, pas unique : le constructeur et le destructeur se trouvent là où gpu_state est incomplet.
        std::shared_ptr<gpu_state> gpu_;
        bool takes_gpu(const forward_batch& batch) const;
        void grow_gpu(size_t tokens);
        // Qwen 4 : les clés de l'index que garde le GPU pour une séquence ne valent plus après les premiers groupes.
        void forget_gpu_groups(int seq, long groups);
        bool gpu_ready();
        void run_gpu(const forward_batch& batch, std::vector<float>& logits);
        // Un prompt d'un modèle à état récurrent sur le GPU, coupé aux points de reprise, dont l'état est copié
        // entre deux morceaux.
        void run_gpu_checkpointed(const forward_batch& batch, std::vector<float>& logits);
        void drop_gpu(const std::string& why);
        // gpu_use() lit gpu_report_, que le thread des passes met à jour après chaque changement de gpu_
        // (note_gpu()).
        void note_gpu(const std::string& reason = std::string());
        mutable std::mutex gpu_report_m_;
        gpu_usage gpu_report_;
        // Les choix des étapes sur le GPU (watch_experts()).
        bool watch_experts_ = false;
        std::vector<uint32_t> expert_uses_;
        // Les produits en floats simple précision, les activations telles que données (qk_path::floats) : la
        // référence du contrôle du GPU, par rapport à laquelle les activations 8 bits différeraient.
        bool float_products_ = false;
        // Les prompts sur le GPU (set_gpu_prompts()) : mesuré sur le M2, le GPU lit un prompt plus vite que le
        // processeur à partir de 24 tokens, à toutes les longueurs mesurées (attention matricielle, jusqu’à 16 384).
        long gpu_prompt_min_ = qk_float_product_tokens;
        long gpu_prompt_context_ = 262144;
        bool gpu_half_products_ = true;  // les produits des prompts du GPU peuvent se faire en demi-précision

        std::shared_ptr<model_file> file_;
        model_config cfg_;
        thread_pool& pool_;
        std::unique_ptr<matmul_offload> offload_;
        // Détruit avant offload_, qu'il utilise.
        std::unique_ptr<layer_pass> layer_pass_;
        bool layer_pass_checked_ = false;
        int layer_pass_memory_failures_ = 0;
        int layer_pass_wait_ = 0;
        // Les produits des passes de sonde du processeur ne vont pas à l'offload.
        bool host_only_ = false;
        kv_pool kv_;
        std::vector<std::unique_ptr<kv_sequence>> sequences_;
        std::vector<int> free_sequences_;
        /*
            Les modèles à couches linéaires (qwen35) : l'état récurrent de chaque séquence (ssm_state_floats()
            floats par couche linéaire), et, pour chaque couche, sa place parmi les couches d'attention, qui
            seules ont des clés et valeurs (kv_slot_), ou parmi les couches linéaires (linear_slot_) ; -1
            ailleurs.
        */
        std::vector<long> kv_slot_, linear_slot_;
        /*
            Les états sont rangés dans une zone réservée d'un bloc (mmap), max_state_slots emplacements de
            state_slot_bytes_ octets, l'emplacement s pour la séquence s : le GPU la prend sans copie.  Seules
            les pages écrites occupent de la mémoire.  Dans l'état d'une couche, la fenêtre de la convolution
            (ssm_conv_kernel - 1 valeurs par canal), puis, pour chaque tête de valeurs, la matrice S rangée par
            clés : S[i][r] à i * ssm_head_dim + r, de sorte que les threads du GPU, une valeur r chacun, lisent
            des floats voisins.
        */
        struct state_region
        {
            float* data = nullptr;
            size_t bytes = 0;
            state_region() {}
            state_region(const state_region&) = delete;
            state_region& operator=(const state_region&) = delete;
            ~state_region();
        };
        static const int max_state_slots = 64;
        /*
            Les points de reprise de l'état récurrent : pendant une passe sur le processeur, l'état de
            chaque séquence est copié au token qui la mène à un multiple de checkpoint_interval positions.
            Une séquence en garde les checkpoints_per_sequence plus récents, et toutes ensemble au plus
            checkpoint_budget octets, les plus anciens partant d'abord.  Une séquence reprend alors à son
            point de reprise le plus proche (resume_point()) au lieu de tout relire.
        */
        struct checkpoint
        {
            long position = 0;
            uint64_t stamp = 0;
            std::vector<float> state;
        };
        static const long checkpoint_interval = 256;
        static const size_t checkpoints_per_sequence = 4;
        static const size_t checkpoint_budget = size_t(1) << 30;
        std::vector<std::vector<checkpoint>> checkpoints_;
        size_t checkpoint_bytes_ = 0;
        uint64_t checkpoint_stamp_ = 0;
        /*
            Le carnet de chaque séquence d'un modèle à état récurrent (fork pour macOS, 5.5.1) : les tokens
            lus depuis son dernier point de reprise, à partir de la position start (0 : l'état de départ), avec
            leurs positions données quand le lot en donne (trois par token).  start vaut -1 quand le carnet ne
            permet pas de relire (une image lue depuis ce point de reprise).  Une passe qui échoue sur le GPU
            après avoir écrit l'état repart du point de reprise et relit le carnet (replay_logs()).
        */
        struct token_log
        {
            long start = 0;
            std::vector<int> tokens;
            std::vector<long> positions;
        };
        std::vector<token_log> logs_;
        static const size_t max_log_tokens = 8192;
        // Ajoute les tokens d'une passe réussie aux carnets, puis les fait partir du dernier point de reprise.
        void log_pass(const forward_batch& batch);
        // Le point de reprise de seq à position, nullptr s'il n'y en a pas.
        const checkpoint* checkpoint_at(int seq, long position) const;
        /*
            Après l'échec d'une passe sur le GPU qui a pu écrire l'état des séquences de batch : remet chacune
            à son point de reprise et relit son carnet sur le processeur.  Renvoie le nombre de séquences relues,
            ou -1 sans rien toucher quand un carnet ne le permet pas.
        */
        long replay_logs(const forward_batch& batch);
        // Pendant une passe : l'état à remplir après le token t (nullptr sinon), et les points en cours.
        std::vector<float*> token_checkpoint_;
        std::vector<std::pair<int, checkpoint>> pending_checkpoints_;
        void drop_checkpoints(int seq, long after);
        void keep_checkpoints();
        state_region states_;
        size_t state_slot_bytes_ = 0;
        float* state_of(int seq) const
        {
            return states_.data + static_cast<size_t>(seq) * (state_slot_bytes_ / sizeof(float));
        }

        std::vector<layer> layers_;
        weight_matrix token_embd_, output_;
        std::vector<float> output_norm_;
        // Gemma 4 : la table des plongements par couche, la projection de l'embedding vers eux et sa norme, et des
        // poids à 1 pour la norme sans poids des valeurs.
        weight_matrix ple_embd_, ple_model_proj_;
        std::vector<float> ple_proj_norm_, ones_;
        aligned_floats ple_, ple_g_;
        // Qwen4 : la table des n-grammes, la dernière lecture des hyper-connexions, et, par séquence puis par
        // couche d'attention, la clé d'index de chaque groupe complet de index_group positions.
        weight_matrix ngram_table_, out_hc_down_, out_hc_up_;
        std::vector<float> out_hc_norm_;
        // Mistral 5 : les poids de la dernière lecture des copies du courant.
        std::vector<float> out_read_;
        std::vector<std::vector<std::vector<float>>> index_groups_;

        // Tables rotatives : cos et sin pour chaque position calculée jusqu'ici.
        std::vector<float> rope_cos_, rope_sin_;
        long rope_positions_ = 0;
        // Celles des couches à fenêtre glissante de gemma4 (rope_base_swa sur rope_dims_swa dimensions).
        std::vector<float> rope_swa_cos_, rope_swa_sin_;
        // La composante de position de chaque paire rotative (0 temps, 1 ligne, 2 colonne), et les
        // cosinus et sinus des tokens d'un lot qui donne leurs positions.
        std::vector<int> pair_component_;
        std::vector<float> given_cos_, given_sin_;

        // Tampons de travail, réutilisés d'une passe à l'autre.
        aligned_floats x_, xn_, q_, k_, v_, ctx_, tmp_, gate_, up_;
        // Mistral 5 : l'entrée des experts, la même et leur somme dans leur espace, et l'index (entrée, poids des têtes).
        aligned_floats shortcut_, latent_, mixed_, index_x_, index_weights_;
        aligned_floats router_logits_, expert_x_, expert_gate_, expert_up_, expert_y_;
        // Gemma 4 26B-A4B : la sortie normalisée du bloc dense, et l'entrée du routeur.
        aligned_floats dense_out_, router_in_;
        // Les tampons des couches linéaires et de la porte de l'attention de qwen35.
        aligned_floats mix_, z_, alpha_, beta_, lin_out_, qg_, attn_gate_;
        // Ceux de Qwen4.
        aligned_floats hx_, hn_, hlo_, hmix_, inject_, window_, gated_, shared_y_, index_q_, index_k_;
        forward_batch dense_batch_;
        std::vector<long> sparse_tokens_;
        std::vector<std::vector<long>> selected_groups_;
        std::vector<float> hidden_out_, router_probs_, router_choice_;
        std::vector<long> router_order_;
        std::vector<std::vector<std::pair<long, float>>> routed_;
        std::vector<qk_scratch> scratch_;
        std::vector<attention_work> attention_work_;
        std::vector<attention_tile> tiles_;
        // Les sommes partielles des plages d'une attention découpée, et la séquence de chaque token d'un lot.
        aligned_floats partial_;
        std::vector<int> token_sequences_;
        std::vector<long> positions_;
        // La dernière position que voit chaque token, quand le lot a des plages bidirectionnelles (vide sinon).
        std::vector<long> reach_;
    };

}

#endif // GULLIVER_ENGINE_CPU_RUNTIME_H_
