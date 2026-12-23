// Copyright (C) 2026 Cydral Technology (cydraltechnology@gmail.com)
// License: Boost Software License   See LICENSE.txt for the full license.
#ifndef GULLIVER_ENGINE_MODEL_CONFIG_H_
#define GULLIVER_ENGINE_MODEL_CONFIG_H_

#include <string>
#include <vector>

#include "model_file.h"

namespace gulliver
{

    enum class rope_style
    {
        norm,   // paires consécutives (x[2i], x[2i+1]), la convention llama des fichiers GGUF
        neox    // moitiés (x[i], x[i + d/2]), la convention de qwen, gemma et phi
    };

    struct model_config
    {
        /*!
            WHAT THIS OBJECT REPRESENTS
                La géométrie et les conventions numériques d'un modèle à décodeur seul,
                lues dans les métadonnées de son fichier GGUF.  Tout ce dont dépend la
                passe avant est résolu ici une fois, de sorte que les runtimes se
                branchent sur des champs plutôt que sur des noms d'architecture.

            ARCHITECTURES PRISES EN CHARGE
                llama, mistral et mistral3 (dense, GQA, SwiGLU, embeddings liés ou
                séparés, facteurs de fréquence de llama 3, YaRN et la mise à l'échelle
                des requêtes en contexte long de Ministral 3), qwen2 (avec biais QKV),
                qwen3 (avec normalisation QK), qwen3moe, mixtral et granitemoe (mélanges
                d'experts), granite (avec ses échelles d'embedding, de résidu,
                d'attention et de logits), qwen3vl et qwen3vlmoe (les décodeurs de
                Qwen3-VL : qwen3 et qwen3moe avec positions rotatives multimodales et
                entrées DeepStack, voir rope_sections et n_deepstack), phi3 (Phi-3 et
                Phi-4-mini : une matrice pour les requêtes, les clés et les valeurs, une
                pour les projections gate et up, positions rotatives sur les premières
                dimensions des têtes, LongRoPE ; la fenêtre glissante que déclarent les
                fichiers n'est pas appliquée, comme dans llama.cpp).  Le fork pour macOS
                ajoute qwen35 et qwen35moe (couches linéaires, voir full_attention_interval),
                gemma4, dense et à experts (voir gemma4 et dense_beside_experts), gemma3 (voir gemma3), lfm2 et
                lfm2moe (convolutions courtes, voir lfm2).

            MODÈLES D'EMBEDDING
                Un décodeur qui déclare <arch>.pooling_type calcule des vecteurs au lieu
                de texte : sa dernière étape renvoie l'état caché normalisé plutôt que les
                logits.  Les décodeurs causaux prennent l'état de leur dernier token,
                celui qui a lu tout le texte (type de pooling 3).
        !*/

        std::string arch;               // general.architecture
        std::string name;               // general.name, cleaned
        long n_layers = 0;
        long n_heads = 0;
        long n_kv_heads = 0;
        long d_model = 0;
        long d_ffn = 0;
        long head_dim = 0;              // clés et requêtes
        long head_dim_v = 0;            // valeurs
        long vocab = 0;
        long ctx_train = 0;             // longueur de contexte avec laquelle le modèle a été entraîné
        double rms_eps = 1e-5;

        // Embedding rotatif.
        rope_style rope = rope_style::norm;
        long rope_dims = 0;             // premières dimensions de chaque tête qui tournent
        double rope_base = 10000.0;
        double rope_freq_scale = 1.0;   // 1 / facteur de mise à l'échelle linéaire
        std::vector<float> rope_freq_factors;   // diviseurs par fréquence de llama 3
        bool yarn = false;
        double yarn_orig_ctx = 0;
        double yarn_beta_fast = 32.0;
        double yarn_beta_slow = 1.0;
        double yarn_ext_factor = 1.0;
        double yarn_attn_factor = 1.0;  // correction d'amplitude appliquée à cos et sin

        /*
            LongRoPE (phi3) : diviseurs par fréquence pour un contexte d'au plus
            rope_orig_ctx positions et pour un contexte plus long.  rope_freq_factors
            reçoit le jeu que select_rope_factors() choisit pour le contexte d'une séquence.
        */
        std::vector<float> rope_factors_short, rope_factors_long;
        long rope_orig_ctx = 0;
        double rope_attn_factor = 1.0;  // <arch>.rope.scaling.attn_factor, appliqué à cos et sin

        // Projections fusionnées (phi3) : attn_qkv contient les lignes des requêtes, puis celles
        // des clés et des valeurs ; ffn_up contient les lignes de gate, puis celles de la
        // projection up.
        bool fused_qkv = false;
        bool fused_gate_up = false;

        // Mise à l'échelle des requêtes en contexte long :
        // q *= 1 + attn_temp_scale * log(1 + floor(pos / attn_temp_length)).
        double attn_temp_scale = 0.0;
        double attn_temp_length = 8192.0;

        // Parties facultatives.
        bool qkv_bias = false;
        bool qk_norm = false;
        bool tied_embeddings = false;

        // Facteurs d'échelle globaux (granite) ; valeurs neutres sinon.
        double embedding_scale = 1.0;
        double residual_scale = 1.0;
        double attention_scale = 0.0;   // 0 : 1/sqrt(head_dim)
        double logit_scale = 1.0;       // les logits sont divisés par lui

        // Mélange d'experts.
        long n_experts = 0;
        long n_experts_used = 0;
        long d_ffn_expert = 0;
        bool expert_weights_norm = true;   // renormaliser les poids de routage sélectionnés
        // L'expert partagé de qwen35moe (fork pour macOS) : un bloc feed-forward de d_ffn_shared valeurs que
        // chaque token traverse, sa sortie multipliée par sigmoid(x . ffn_gate_inp_shexp) puis ajoutée à celle
        // des experts routés ; 0 sans lui.
        long d_ffn_shared = 0;
        /*
            Gemma 4 26B-A4B (fork pour macOS) : chaque couche a son bloc feed-forward dense et ses experts côte à
            côte, leurs sorties normalisées puis additionnées ; le routeur lit l'état normalisé sans poids, divisé
            par sqrt(d_model) et multiplié par ffn_gate_inp.scale, et la sortie de chaque expert est multipliée par
            son échelle (ffn_down_exps.scale).
        */
        bool dense_beside_experts = false;
        // Les têtes de clés et valeurs de chaque couche, quand elles diffèrent d'une couche à l'autre (Gemma 4
        // 26B-A4B) ; n_kv_heads est alors la plus grande.  Vide sinon.
        std::vector<long> kv_head_counts;

        // Tokenizer et format de chat, tels que déclarés.
        std::string chat_template;
        std::string tokenizer_pre;

        // Pooling d'un modèle d'embedding : 0 aucun (un modèle de langage), 1 moyenne,
        // 2 premier token, 3 dernier token, 4 rang.
        int pooling = 0;

        /*
            Positions rotatives multimodales (qwen3vl) : un token a trois composantes de
            position, temps, ligne et colonne, et la paire rotative j d'une tête prend son
            angle de la ligne quand j % 3 == 1 et j < 3 * rope_sections[1], de la colonne
            quand j % 3 == 2 et j < 3 * rope_sections[2], et du temps sinon.  Un token de
            texte a la même valeur dans ses trois composantes, ce qui donne la rotation d'un
            modèle à une position par token.  Vide pour les autres modèles.
        */
        std::vector<int> rope_sections;

        // DeepStack (qwen3vl) : un token d'image porte d_model * (1 + n_deepstack) flottants
        // d'entrée ; les d_model premiers remplacent son embedding, et la tranche k est
        // ajoutée à son état caché après la couche k.
        long n_deepstack = 0;

        /*
            Couches linéaires (qwen35, fork pour macOS).  Avec full_attention_interval > 0, la couche
            li est une couche d'attention quand (li + 1) % full_attention_interval == 0, et une couche
            « Gated DeltaNet » sinon : une attention linéaire qui garde, par séquence, un état de taille
            fixe (la fenêtre de sa convolution causale et une matrice ssm_head_dim x ssm_head_dim par
            tête de valeurs) au lieu de clés et valeurs.  Ses dimensions : une convolution de
            ssm_conv_kernel positions, ssm_k_heads têtes de requêtes et de clés et ssm_v_heads têtes
            de valeurs, toutes de ssm_head_dim.  La tête de valeurs h lit la tête de clés
            h % ssm_k_heads.  Un état ne revient pas en arrière : une séquence ne se reprend qu'à sa
            longueur, ou depuis le début (runtime::resumable()).
            Les couches d'attention de ces modèles ont une porte de sortie (attn_output_gate) :
            attn_q donne, tête par tête, la requête puis sa porte, et la sortie de l'attention est
            multipliée par sigmoid(porte) avant attn_output.  La norme d'avant le bloc feed-forward
            s'y appelle post_attention_norm.
        */
        long full_attention_interval = 0;
        long ssm_conv_kernel = 0;
        long ssm_k_heads = 0;
        long ssm_v_heads = 0;
        long ssm_head_dim = 0;
        bool attn_output_gate = false;
        // Les couches de prédiction de plusieurs tokens (MTP) rangées après les autres, non exécutées.
        long n_nextn = 0;

        /*
            Gemma 4 (fork pour macOS).  Les couches de swa_layers voient une fenêtre glissante :
            le token en position p lit les positions p - sliding_window + 1 à p, avec des têtes de
            head_dim_swa valeurs tournées sur rope_dims_swa dimensions de base rope_base_swa, sans
            diviseurs ; les autres sont globales, avec head_dim, rope_dims, rope_base et
            rope_freq_factors.  Les n_kv_shared dernières couches n'ont pas de clés et valeurs à
            elles : elles lisent celles de la dernière couche du même type qui en a (kv_source()).
            Chaque couche a sa largeur de bloc feed-forward (ffn_widths, d_ffn étant la plus grande),
            un GELU (approximation tanh) au lieu de SiLU, des normes RMS après l'attention et après le
            bloc feed-forward, une norme RMS sans poids des valeurs, une échelle d'attention de 1, et
            une échelle de sa sortie (layer_output_scale).  Avec d_per_layer > 0, chaque couche reçoit
            en plus une entrée de d_per_layer valeurs par token (les plongements par couche).  Les
            logits passent par softcap * tanh(logits / softcap).
        */
        bool gemma4 = false;
        /*
            Gemma 3 (fork pour macOS) prend le chemin de Gemma 4 (gemma4 vaut true) avec gemma3 : une couche
            globale toutes les sliding_window_pattern couches (6), les autres à fenêtre glissante, les mêmes têtes
            partout, une base de rotation par type de couche et la mise à l'échelle linéaire sur les seules couches
            globales ; ni norme des valeurs (value_norm), ni clés partagées, ni entrées par couche ; une échelle
            d'attention de 1/sqrt(head_dim), ou 1/sqrt(d_model / n_heads) pour le 27B.
        */
        bool gemma3 = false;
        bool value_norm = false;

        /*
            LFM2 et LFM2-MoE de Liquid AI (fork pour macOS).  Les couches de conv_layers (celles dont
            head_count_kv vaut 0) remplacent l'attention par une convolution courte : in_proj donne b, c et x
            (d_model valeurs chacun), y = c * conv(b * x), une convolution causale par canal sur conv_kernel
            positions, puis out_proj.  L'état d'une séquence pour une telle couche est la fenêtre de
            conv_kernel - 1 positions de b * x, et ces couches passent par la machinerie des couches linéaires
            (linear_layer(), recurrent(), ssm_state_floats()).  Les autres couches sont des attentions GQA avec
            normes des requêtes et des clés.  LFM2-MoE : les n_dense_lead premières couches ont un bloc
            feed-forward dense, les autres des experts routés par sigmoïde, choisis sur sigmoid(logit) plus le
            biais exp_probs_b, et pesés par sigmoid(logit) renormalisé (expert_sigmoid).
        */
        bool lfm2 = false;
        std::vector<char> conv_layers;
        long conv_kernel = 0;
        long n_dense_lead = 0;
        bool expert_sigmoid = false;

        /*
            Qwen 4 (qwen4exp, fork pour macOS).  Les couches linéaires sont celles de Qwen 3.5, et le reste change :

            - Hyper-connexions : le courant résiduel d'un token est fait de hc_streams copies de d_model valeurs.
              L'entrée de chaque bloc est un mélange pesé de ses copies normées, et sa sortie revient dans chaque
              copie avec un poids à elle ; ces poids sortent d'une projection de rang hc_rank.
            - Index : au-delà de index_budget positions, une couche d'attention ne lit que index_budget des
              positions passées.  Elles se choisissent par groupes de index_group, chaque groupe résumé par une clé
              de index_dim valeurs que index_heads requêtes notent.
            - Table des n-grammes : avant la couche ple_layer (-1 : aucune), chaque token reçoit ple_heads()
              vecteurs de ple_dim valeurs, lus dans une table aux lignes que donne un hachage du token et de ses
              ple_ngram - 1 prédécesseurs, puis une convolution causale de ple_conv positions écartées de
              ple_ngram.  Le token ple_eos coupe la suite : rien de ce qui le précède n'entre dans le hachage.
        */
        long hc_streams = 0;
        long hc_rank = 0;
        long index_heads = 0;
        long index_dim = 0;
        long index_budget = 0;
        long index_group = 0;
        long ple_layer = -1;
        long ple_ngram = 0;
        long ple_heads_per_ngram = 0;
        long ple_dim = 0;
        long ple_conv = 0;
        long ple_eos = -1;
        long ple_image_token = -1;
        std::vector<uint64_t> ple_multipliers;
        std::vector<uint64_t> ple_head_offsets;
        std::vector<uint64_t> ple_head_sizes;

        /*
            Mistral 5 (nemochonk), calculé par cpu_mistral5.cpp.  Le courant résiduel d'un token est fait de
            hc_streams copies, relues par une somme pesée et réécrites par une petite matrice de mélange.  Chaque
            couche mélange les tokens de l'une de ces deux façons :
            - « Gated DeltaProduct » (conv_layers à 1) : une mémoire par tête de ssm_head_dim clés sur
              ssm_value_head valeurs, corrigée ssm_updates fois par token, donc sans cache de clés et valeurs ;
            - attention à une seule tête de clés et valeurs, sans rotation des positions, dont l'index note chaque
              position passée (index_group à 1) au-delà de index_budget.
            Suivent, selon la couche, des experts (moe_layers), un bloc dense (ffn_widths) ou rien.  Les experts
            travaillent dans moe_latent valeurs, leur mélange est multiplié par experts_scale, et
            router_bias_on_logits dit si le biais du choix s'ajoute avant la sigmoïde ou après.  decay_min, s'il est
            négatif, borne le logarithme de l'oubli.
        */
        bool mistral5 = false;
        long ssm_updates = 0;
        long ssm_value_head = 0;
        double decay_min = 0.0;
        double layer_norm_eps = 1e-6;
        long moe_latent = 0;
        double experts_scale = 1.0;
        bool router_bias_on_logits = false;
        std::vector<char> moe_layers;

        /*
            Olala 1.0 (olala), calculé par cpu_olala.cpp.  Le courant résiduel est unique, mais il tourne : la
            sortie d'un bloc l'incline d'un petit angle sans changer sa longueur (mise à jour « géodésique »), et
            aucun bloc ne le normalise avant de le lire.  Chaque couche mélange les tokens de l'une de ces façons :
            - Mamba-3 (conv_layers à 1) : ssm_v_heads têtes de ssm_head_dim canaux, dont l'état de ssm_state valeurs
              tourne (ssm_angles angles) et s'oublie, lu et écrit par ssm_rank paires de vecteurs ;
            - attention sans rotation des positions, dont les clés et valeurs sont des sommes de tpa_rank produits,
              décalées d'un token, et dont une tête de bruit est retranchée des signal_heads têtes utiles.
            Suivent toujours des experts, comme ceux de Mistral 5 (moe_latent, experts_scale).  Les scores de
            l'attention sont écrêtés à score_softcap, et sa porte de sortie est décalée de gate_bias.
        */
        bool olala = false;
        long ssm_state = 0;
        long ssm_angles = 0;
        long ssm_rank = 0;
        long tpa_rank = 0;
        long signal_heads = 0;
        long attention_window = 0;
        double score_softcap = 0.0;
        double gate_bias = 0.0;

        std::vector<char> swa_layers;
        long sliding_window = 0;
        long head_dim_swa = 0;
        long rope_dims_swa = 0;
        double rope_base_swa = 10000.0;
        long n_kv_shared = 0;
        std::vector<long> ffn_widths;
        long d_per_layer = 0;
        double final_softcap = 0.0;

        bool qwen4() const { return hc_streams > 0 && !mistral5; }
        // Les modèles dont la passe entière a son propre code, sans les blocs communs de cpu_runtime.cpp.
        bool own_pass() const { return hc_streams > 0 || olala; }
        // Les valeurs du courant résiduel d'un token, toutes copies comprises.
        long stream_width() const { return hc_streams > 0 ? hc_streams * d_model : d_model; }
        long ple_heads() const { return (ple_ngram - 1) * ple_heads_per_ngram; }
        bool is_moe() const { return n_experts > 0; }
        bool swa_layer(long li) const { return !swa_layers.empty() && swa_layers[static_cast<size_t>(li)] != 0; }
        long layer_head_dim(long li) const { return swa_layer(li) ? head_dim_swa : head_dim; }
        long layer_q_dim(long li) const { return n_heads * layer_head_dim(li); }
        long layer_kv_heads(long li) const
        {
            return kv_head_counts.empty() ? n_kv_heads : kv_head_counts[static_cast<size_t>(li)];
        }
        long layer_kv_dim(long li) const { return layer_kv_heads(li) * layer_head_dim(li); }
        long layer_ffn(long li) const { return ffn_widths.empty() ? d_ffn : ffn_widths[static_cast<size_t>(li)]; }
        // Les couches qui ont leurs clés et valeurs, et celle dont une couche lit les clés et valeurs.
        bool owns_kv(long li) const { return li < n_layers - n_kv_shared; }
        long kv_source(long li) const
        {
            if (owns_kv(li)) return li;
            const long first_shared = n_layers - n_kv_shared;
            return first_shared - (swa_layer(li) ? 2 : 1);
        }
        long n_kv_layers() const { return n_attention_layers() - n_kv_shared; }
        bool multimodal_rope() const { return !rope_sections.empty(); }
        long input_width() const { return d_model * (1 + n_deepstack); }
        bool is_embedding() const { return pooling != 0; }
        long kv_dim() const { return n_kv_heads * head_dim; }
        long q_dim() const { return n_heads * head_dim; }
        long v_dim() const { return n_kv_heads * head_dim_v; }
        bool recurrent() const { return full_attention_interval > 0 || !conv_layers.empty(); }
        bool linear_layer(long li) const
        {
            if (!conv_layers.empty()) return conv_layers[static_cast<size_t>(li)] != 0;
            return full_attention_interval > 0 && (li + 1) % full_attention_interval != 0;
        }
        // Les couches à experts (les premières de LFM2-MoE restent denses).
        bool moe_layer(long li) const
        {
            if (!moe_layers.empty()) return moe_layers[static_cast<size_t>(li)] != 0;
            return is_moe() && li >= n_dense_lead;
        }
        long n_attention_layers() const
        {
            long n = 0;
            for (long li = 0; li < n_layers; ++li) n += linear_layer(li) ? 0 : 1;
            return n;
        }
        // Les canaux de la convolution d'une couche linéaire : requêtes, clés, puis valeurs.
        long ssm_conv_dim() const
        {
            if (mistral5) return ssm_v_heads * (ssm_head_dim + ssm_updates * (ssm_head_dim + ssm_value_head));
            return (2 * ssm_k_heads + ssm_v_heads) * ssm_head_dim;
        }
        long ssm_value_dim() const { return ssm_v_heads * (mistral5 ? ssm_value_head : ssm_head_dim); }
        // Les floats de l'état d'une séquence pour une couche linéaire : la fenêtre de la convolution, puis
        // une matrice par tête de valeurs (aucune pour la convolution courte de LFM2).
        long ssm_conv_state() const
        {
            return lfm2 ? d_model * (conv_kernel - 1) : ssm_conv_dim() * (ssm_conv_kernel - 1);
        }
        long ssm_state_floats() const
        {
            if (olala) return ssm_v_heads * (ssm_angles + (ssm_head_dim + ssm_rank) * ssm_state + ssm_head_dim);
            return lfm2 ? ssm_conv_state() : ssm_conv_state() + ssm_value_dim() * ssm_head_dim;
        }
        // Ce qu'une couche d'attention garde d'une séquence, hors du cache.  Qwen 4 : le début d'un groupe de
        // l'index, pas encore résumé.  Olala : la clé puis la valeur du dernier token, avant leur décalage.
        long index_tail_floats() const
        {
            if (olala) return 2 * kv_dim();
            return qwen4() ? index_group * index_dim : 0;
        }
        // Qwen 4 : la fenêtre de la convolution des n-grammes, puis les ple_ngram - 1 derniers tokens.
        long ple_state_floats() const
        {
            return ple_layer < 0 ? 0 : (ple_conv - 1) * ple_ngram * stream_width() + ple_ngram - 1;
        }
        /*
            L'état entier d'une séquence, dans l'ordre : les couches linéaires, les débuts de groupes des couches
            d'attention, puis la table des n-grammes.
        */
        long sequence_state_floats() const
        {
            const long attention = n_attention_layers();
            return (n_layers - attention) * ssm_state_floats() + attention * index_tail_floats() + ple_state_floats();
        }
    };

    // Lit la configuration d'un modèle, ou lève une exception donnant la raison pour
    // laquelle il ne peut pas être servi.
    model_config read_model_config(const model_file& f);

    /*!
        ensures
            - Quand c contient des diviseurs LongRoPE, fait de c.rope_freq_factors les
              diviseurs longs si une séquence peut contenir plus de c.rope_orig_ctx
              positions, et les courts sinon, comme llama.cpp les choisit d'après le
              contexte d'une séquence.  read_model_config() les choisit pour le contexte
              avec lequel le modèle a été entraîné.
    !*/
    void select_rope_factors(model_config& c, long context);

    // Une ligne décrivant une configuration, pour les logs.
    std::string describe(const model_config& c);

}

#endif // GULLIVER_ENGINE_MODEL_CONFIG_H_
