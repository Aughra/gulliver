// Copyright (C) 2026 Cydral Technology (cydraltechnology@gmail.com)
// License: Boost Software License   See LICENSE.txt for the full license.

#include "model_config.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <sstream>
#include <stdexcept>
#include <string>

#include "../common/architectures.h"
#include "../common/gguf_reader.h"

namespace gulliver
{

    namespace
    {
        /*
            Un entier des métadonnées compris dans [lo, hi], vérifié avant toute réduction en
            long, qui fait 32 bits sous Windows.  Les bornes laissent une large marge au-delà
            des modèles publiés ; une valeur qui les dépasse vient d'un fichier endommagé, dont
            les tailles feraient déborder les produits qui dimensionnent la mémoire du runtime.
        */
        long bounded_int(const gulliver::gguf_reader& g, const std::string& key, int64_t def, int64_t lo, int64_t hi)
        {
            const int64_t v = g.get_int(key, def);
            if (v < lo || v > hi)
                throw std::runtime_error("the model metadata holds an invalid " + key + " (" + std::to_string(v)
                    + ", expected " + std::to_string(lo) + " to " + std::to_string(hi) + ")");
            return static_cast<long>(v);
        }

        // Un nombre réel des métadonnées, qui doit être fini.
        double finite_double(const gulliver::gguf_reader& g, const std::string& key, double def)
        {
            const double v = g.get_double(key, def);
            if (!std::isfinite(v)) throw std::runtime_error("the model metadata holds an invalid " + key);
            return v;
        }

        const int64_t max_layers = 1024;
        const int64_t max_heads = 1024;
        const int64_t max_width = 1 << 17;
        const int64_t max_ffn = 1 << 20;
        const int64_t max_head_dim = 4096;
        const int64_t max_context = int64_t(1) << 26;
        const int64_t max_vocab = int64_t(1) << 24;
        const int64_t max_experts = 4096;

        /*
            Les réglages de Qwen 4 (qwen4exp), d'après ceux que lit l'original (Albireo 1.1.9) et llama.cpp.  Ce que
            le moteur ne calcule pas est refusé ici, avec sa raison.
        */
        void read_qwen4_config(const model_file& f, model_config& c)
        {
            const gulliver::gguf_reader& g = f.reader();
            const std::string a = c.arch;
            auto refuse = [&](const std::string& what) {
                throw std::runtime_error("this " + a + " model " + what + ", which this engine does not compute");
            };
            // Une liste d'entiers d'au moins count valeurs (les couches MTP, non exécutées, y ont aussi la leur).
            auto integers = [&](const std::string& key, size_t count) -> const std::vector<int64_t>& {
                const std::string k = a + "." + key;
                if (!g.has(k) || !g.at(k).is_array() || g.at(k).arr_int.size() < count)
                    throw std::runtime_error("the model metadata lacks or holds an invalid " + k);
                return g.at(k).arr_int;
            };

            c.hc_streams = bounded_int(g, a + ".hyper_connection.count", 0, 1, 64);
            c.hc_rank = bounded_int(g, a + ".hyper_connection.low_rank", 0, 1, max_width);
            if (static_cast<int64_t>(c.hc_streams) * c.d_model > max_width)
                throw std::runtime_error("the residual stream of this model is too wide");

            // La suite des couches, qui doit être celle de full_attention_interval.
            const size_t layers = static_cast<size_t>(c.n_layers);
            const std::vector<int64_t>& recurrent = integers("attention.recurrent_layers", layers);
            const std::vector<int64_t>& ratios = integers("attention.compress_ratios", layers);
            for (long li = 0; li < c.n_layers; ++li)
            {
                const bool linear = recurrent[static_cast<size_t>(li)] != 0;
                const int64_t ratio = ratios[static_cast<size_t>(li)];
                if (linear != c.linear_layer(li)) refuse("orders its layers irregularly");
                if (linear ? ratio != 0 : ratio < 1 || ratio > 1024 || (c.index_group != 0 && ratio != c.index_group))
                    refuse("compresses the keys of its indexers in groups of several sizes");
                if (!linear) c.index_group = static_cast<long>(ratio);
            }
            if (c.index_group == 0) refuse("holds no attention layer");

            c.index_heads = bounded_int(g, a + ".attention.indexer.head_count", 0, 1, max_heads);
            c.index_dim = bounded_int(g, a + ".attention.indexer.key_length", 0, 2, max_head_dim);
            c.index_budget = bounded_int(g, a + ".attention.indexer.top_k", 0, 1, max_context);
            if (c.index_budget % c.index_group != 0)
                throw std::runtime_error("the budget of the indexers is not a multiple of their groups");
            if (!c.qk_norm) refuse("does not normalize its queries and keys");
            if (c.rope_dims > c.index_dim) throw std::runtime_error("unsupported rotary dimension count");
            if (g.has(a + ".rope.scaling.type") || g.has(a + ".rope.scaling.factor") || !c.rope_freq_factors.empty()
                || !c.rope_factors_long.empty())
                refuse("scales its rotary positions");

            // La table des n-grammes.
            const std::string ple = a + ".ple.layers";
            if (g.has(ple) && g.at(ple).is_array() && !g.at(ple).arr_int.empty())
            {
                const std::vector<int64_t>& l = g.at(ple).arr_int;
                if (l.size() != 1) refuse("adds per-layer embeddings to several layers");
                if (l[0] < 0 || l[0] >= c.n_layers)
                    throw std::runtime_error("the model metadata holds an invalid " + ple);
                c.ple_ngram = bounded_int(g, a + ".ple.ngram_size", 0, 2, 8);
                c.ple_heads_per_ngram = bounded_int(g, a + ".ple.heads_per_ngram", 0, 1, max_heads);
                c.ple_conv = bounded_int(g, a + ".ple.conv_kernel", 0, 1, 64);
                c.ple_dim = bounded_int(g, a + ".embedding_length_per_layer_input", 0, 1, max_head_dim);
                c.ple_eos = bounded_int(g, a + ".ple.eos_token_id", 0, 0, c.vocab - 1);
                c.ple_image_token = bounded_int(g, a + ".ple.image_token_id", -1, -1, c.vocab - 1);
                c.ple_layer = static_cast<long>(l[0]);
                const size_t heads = static_cast<size_t>(c.ple_heads());
                const std::vector<int64_t>& multipliers = integers("ple.layer_multipliers",
                    static_cast<size_t>(c.ple_ngram));
                const std::vector<int64_t>& offsets = integers("ple.head_offsets", heads);
                const std::vector<int64_t>& sizes = integers("ple.head_vocab_sizes", heads);
                // Un multiplicateur fois un token reste sous 2^63 : le hachage ne déborde jamais.
                for (long k = 0; k < c.ple_ngram; ++k)
                {
                    const int64_t m = multipliers[static_cast<size_t>(k)];
                    if (m <= 0 || static_cast<uint64_t>(m) > (uint64_t(1) << 63) / static_cast<uint64_t>(c.vocab))
                        throw std::runtime_error("the model metadata holds an invalid ple.layer_multipliers");
                    c.ple_multipliers.push_back(static_cast<uint64_t>(m));
                }
                for (size_t h = 0; h < heads; ++h)
                {
                    if (sizes[h] <= 0 || sizes[h] > (int64_t(1) << 40) || offsets[h] < 0
                        || offsets[h] > (int64_t(1) << 40))
                        throw std::runtime_error("the model metadata holds invalid sizes of its n-gram heads");
                    c.ple_head_offsets.push_back(static_cast<uint64_t>(offsets[h]));
                    c.ple_head_sizes.push_back(static_cast<uint64_t>(sizes[h]));
                }
            }

            // Ce qu'une séquence garde, compté sur 64 bits : au plus 256 Mo par couche et 2 Go en tout.
            const int64_t layer_state = static_cast<int64_t>(c.ssm_conv_kernel - 1) * (2 * static_cast<int64_t>(
                c.ssm_k_heads) + c.ssm_v_heads) * c.ssm_head_dim
                + static_cast<int64_t>(c.ssm_v_heads) * c.ssm_head_dim * c.ssm_head_dim;
            const int64_t ple_state = c.ple_layer < 0 ? 0
                : static_cast<int64_t>(c.ple_conv) * c.ple_ngram * c.hc_streams * c.d_model;
            const int64_t tail = static_cast<int64_t>(c.index_group) * c.index_dim;
            if (layer_state > (int64_t(1) << 26) || ple_state > (int64_t(1) << 26)
                || (layer_state + tail) * c.n_layers + ple_state > (int64_t(1) << 29))
                throw std::runtime_error("the states of the layers of this model are too large");
        }

        /*
            Les réglages de Mistral 5 (nemochonk), d'après ceux que lit llama.cpp (b13642).  Comme pour Qwen 4, ce
            que le moteur ne calcule pas est refusé ici.  Trois nombres n'ont pas de clé dans le fichier : les trois
            corrections par token, et la hauteur de l'écrêtage de l'activation (cpu_mistral5.cpp).
        */
        void read_mistral5_config(const model_file& f, model_config& c)
        {
            const gulliver::gguf_reader& g = f.reader();
            const std::string a = c.arch;
            auto refuse = [&](const std::string& what) {
                throw std::runtime_error("this " + a + " model " + what + ", which this engine does not compute");
            };
            // Une valeur par couche ; un nombre seul vaut pour toutes.
            auto per_layer = [&](const std::string& key, int64_t hi) {
                const std::string k = a + "." + key;
                std::vector<long> out(static_cast<size_t>(c.n_layers), 0);
                if (!g.has(k)) throw std::runtime_error("the model metadata lacks " + k);
                if (!g.at(k).is_array())
                {
                    std::fill(out.begin(), out.end(), bounded_int(g, k, 0, 0, hi));
                    return out;
                }
                const std::vector<int64_t>& v = g.at(k).arr_int;
                if (v.size() < out.size()) throw std::runtime_error("the model metadata holds an invalid " + k);
                for (size_t i = 0; i < out.size(); ++i)
                {
                    if (v[i] < 0 || v[i] > hi) throw std::runtime_error("the model metadata holds an invalid " + k);
                    out[i] = static_cast<long>(v[i]);
                }
                return out;
            };

            c.mistral5 = true;
            c.n_layers = bounded_int(g, a + ".block_count", 0, 1, max_layers);
            if (static_cast<size_t>(c.n_layers) > f.reader().tensors().size())
                throw std::runtime_error("the model metadata announces more layers than the file holds");
            if (bounded_int(g, a + ".nextn_predict_layers", 0, 0, max_layers) > 0)
                refuse("holds its draft layers in the same file");
            c.d_model = bounded_int(g, a + ".embedding_length", 0, 1, max_width);
            c.ctx_train = bounded_int(g, a + ".context_length", 4096, 0, max_context);
            c.rms_eps = finite_double(g, a + ".attention.layer_norm_rms_epsilon", 1e-5);
            c.layer_norm_eps = finite_double(g, a + ".attention.layer_norm_epsilon", 1e-6);
            if (c.rms_eps < 0 || c.layer_norm_eps < 0)
                throw std::runtime_error("the model metadata holds a negative normalization epsilon");

            c.hc_streams = bounded_int(g, a + ".hyper_connection.count", 0, 1, 64);
            if (static_cast<int64_t>(c.hc_streams) * c.d_model > max_width)
                throw std::runtime_error("the residual stream of this model is too wide");

            // L'attention : une tête de clés et valeurs sur ses couches, aucune sur les autres.
            c.n_heads = bounded_int(g, a + ".attention.head_count", 0, 1, max_heads);
            c.n_kv_heads = 1;
            c.head_dim = bounded_int(g, a + ".attention.key_length", 0, 2, max_head_dim);
            c.head_dim_v = bounded_int(g, a + ".attention.value_length", c.head_dim, 2, max_head_dim);
            if (c.head_dim % 2 != 0 || c.head_dim_v != c.head_dim) throw std::runtime_error("unsupported head geometry");
            // Les tables de rotation sont dimensionnées d'après rope_dims, même si rien n'est tourné ici.
            c.rope_dims = c.head_dim;
            for (long n : per_layer("attention.head_count_kv", max_heads))
            {
                if (n > 1) refuse("has several key/value heads");
                c.conv_layers.push_back(n == 0 ? 1 : 0);
            }
            c.index_heads = bounded_int(g, a + ".attention.indexer.head_count", 0, 1, max_heads);
            c.index_dim = bounded_int(g, a + ".attention.indexer.key_length", 0, 1, max_head_dim);
            c.index_budget = bounded_int(g, a + ".attention.indexer.top_k", 0, 1, max_context);
            c.index_group = 1;

            // Les couches linéaires.
            c.ssm_conv_kernel = bounded_int(g, a + ".ssm.conv_kernel", 0, 2, 64);
            c.ssm_v_heads = c.ssm_k_heads = bounded_int(g, a + ".ssm.group_count", 0, 1, 256);
            c.ssm_head_dim = bounded_int(g, a + ".ssm.state_size", 0, 1, max_head_dim);
            c.ssm_updates = 3;
            const long inner = bounded_int(g, a + ".ssm.inner_size", 0, 1, max_width);
            if (inner % c.ssm_v_heads != 0 || inner / c.ssm_v_heads > c.ssm_head_dim)
                throw std::runtime_error("unsupported geometry of the linear layers");
            c.ssm_value_head = inner / c.ssm_v_heads;
            if (bounded_int(g, a + ".ssm.time_step_rank", c.ssm_v_heads, 1, 256) != c.ssm_v_heads)
                refuse("shares the decay of its linear layers between heads");
            c.decay_min = finite_double(g, a + ".ssm.decay_min", 0.0);
            const int64_t state = static_cast<int64_t>(c.ssm_v_heads) * c.ssm_head_dim * c.ssm_value_head;
            const int64_t window = static_cast<int64_t>(c.ssm_v_heads)
                * (c.ssm_head_dim + c.ssm_updates * static_cast<int64_t>(c.ssm_head_dim + c.ssm_value_head))
                * (c.ssm_conv_kernel - 1);
            if (state + window > (int64_t(1) << 26)
                || (state + window) * (c.n_layers - c.n_attention_layers()) > (int64_t(1) << 29))
                throw std::runtime_error("the state of the linear layers of this model is too large");

            // Le bloc feed-forward : des experts, un bloc dense, ou rien.
            c.ffn_widths = per_layer("feed_forward_length", max_ffn);
            c.d_ffn = *std::max_element(c.ffn_widths.begin(), c.ffn_widths.end());
            c.n_experts = bounded_int(g, a + ".expert_count", 0, 0, max_experts);
            if (c.is_moe())
            {
                for (long w : per_layer("expert_feed_forward_length", max_ffn))
                {
                    if (w > 0 && c.d_ffn_expert > 0 && w != c.d_ffn_expert) refuse("has experts of several widths");
                    if (w > 0) c.d_ffn_expert = w;
                    c.moe_layers.push_back(w > 0 ? 1 : 0);
                }
                for (long li = 0; li < c.n_layers; ++li)
                    if (c.moe_layer(li) && c.layer_ffn(li) > 0) refuse("has a layer with both experts and a dense block");
                if (c.d_ffn_expert == 0) throw std::runtime_error("the model metadata announces experts no layer holds");
                c.n_experts_used = bounded_int(g, a + ".expert_used_count", 0, 1, c.n_experts);
                if (bounded_int(g, a + ".expert_shared_count", 1, 0, max_experts) != 1)
                    refuse("does not have exactly one shared expert");
                c.d_ffn_shared = c.d_ffn_expert;
                if (g.get_int(a + ".expert_gating_func", 2) != 2) refuse("does not weigh its experts with a sigmoid");
                c.expert_sigmoid = true;
                c.moe_latent = bounded_int(g, a + ".moe_latent_size", 0, 1, max_width);
                c.experts_scale = finite_double(g, a + ".expert_weights_scale", 1.0);
                const std::string space = g.get_str(a + ".router_bias_space", "score");
                if (space != "score" && space != "logit") refuse("adds the bias of its router in the space '" + space + "'");
                c.router_bias_on_logits = space == "logit";
            }

            if (g.has("tokenizer.ggml.tokens"))
            {
                const size_t n = g.at("tokenizer.ggml.tokens").arr_str.size();
                if (n > static_cast<size_t>(max_vocab)) throw std::runtime_error("the vocabulary of the model is too large");
                c.vocab = static_cast<long>(n);
            }
            else
                c.vocab = bounded_int(g, a + ".vocab_size", 0, 0, max_vocab);
            if (c.vocab <= 0) throw std::runtime_error("the model metadata is incomplete (missing dimensions)");
            c.tied_embeddings = !f.has("output.weight");
            c.chat_template = g.get_str("tokenizer.chat_template", "");
            c.tokenizer_pre = g.get_str("tokenizer.ggml.pre", "");
        }

        /*
            Les réglages d'Olala 1.0 (olala), d'après ceux que lit l'original (Albireo, model_config.cpp) et le code
            PyTorch de ses auteurs.  Ce que le moteur ne calcule pas est refusé ici.
        */
        void read_olala_config(const model_file& f, model_config& c)
        {
            const gulliver::gguf_reader& g = f.reader();
            const std::string a = c.arch;
            auto refuse = [&](const std::string& what) {
                throw std::runtime_error("this " + a + " model " + what + ", which this engine does not compute");
            };
            auto flag = [&](const char* key) { return g.get_int(a + "." + key, 0) != 0; };

            c.olala = true;
            c.n_layers = bounded_int(g, a + ".block_count", 0, 1, max_layers);
            if (static_cast<size_t>(c.n_layers) > f.reader().tensors().size())
                throw std::runtime_error("the model metadata announces more layers than the file holds");
            c.d_model = bounded_int(g, a + ".embedding_length", 0, 1, max_width);
            c.rms_eps = finite_double(g, a + ".attention.layer_norm_rms_epsilon", 1e-6);
            if (c.rms_eps < 0) throw std::runtime_error("the model metadata holds a negative normalization epsilon");
            if (!flag("geodesic_update")) refuse("updates its residual stream without geodesics");
            if (flag("final_norm")) refuse("normalizes its last hidden state");
            if (!flag("gate_attn")) refuse("leaves the output of its attention without a gate");
            if (g.has(a + ".rope.dimension_count")) refuse("declares rotary positions");
            const std::string types = g.get_str(a + ".layer_types", "");
            if (static_cast<long>(types.size()) != c.n_layers)
                throw std::runtime_error("the model metadata names the types of other layers than its own");
            for (char t : types)
            {
                if (t != 'M' && t != 'V') refuse(std::string("holds layers of type '") + t + "'");
                c.conv_layers.push_back(t == 'M' ? 1 : 0);
            }
            if (c.n_attention_layers() == 0) refuse("holds no attention layer");

            // L'attention.  Une requête ne voit que sa fenêtre : le moteur ne lit pas de texte plus long qu'elle.
            c.n_heads = bounded_int(g, a + ".attention.head_count", 0, 1, max_heads);
            c.n_kv_heads = bounded_int(g, a + ".attention.head_count_kv", 0, 1, max_heads);
            c.head_dim = bounded_int(g, a + ".attention.key_length", 0, 2, max_head_dim);
            c.head_dim_v = bounded_int(g, a + ".attention.value_length", c.head_dim, 2, max_head_dim);
            if (c.head_dim % 2 != 0 || c.head_dim_v != c.head_dim) throw std::runtime_error("unsupported head geometry");
            c.rope_dims = c.head_dim;
            c.signal_heads = bounded_int(g, a + ".num_signal_heads", 0, 1, max_heads);
            const long noise = bounded_int(g, a + ".num_noise_heads", 0, 1, max_heads);
            if (noise != c.n_kv_heads || c.signal_heads + noise != c.n_heads || c.n_heads % c.n_kv_heads != 0
                || c.n_heads / c.n_kv_heads < 2)
                throw std::runtime_error("the model metadata holds an invalid geometry of its attention heads");
            if (static_cast<int64_t>(c.n_heads) * c.head_dim > max_width)
                throw std::runtime_error("the attention of this model is too wide");
            c.tpa_rank = bounded_int(g, a + ".tpa_rank", 0, 1, 64);
            c.score_softcap = finite_double(g, a + ".attn_logit_softcapping", 0.0);
            if (c.score_softcap < 0) throw std::runtime_error("the model metadata holds a negative cap of the scores");
            c.gate_bias = finite_double(g, a + ".gate_bias", 0.0);
            c.attention_scale = 1.0 / static_cast<double>(c.head_dim);
            c.qk_norm = true;
            c.ctx_train = bounded_int(g, a + ".context_length", 4096, 0, max_context);
            const long window = bounded_int(g, a + ".attention.sliding_window", 0, 0, max_context);
            if (window > 0) c.ctx_train = c.ctx_train > 0 ? std::min(c.ctx_train, window) : window;
            c.attention_window = window;

            // Les couches Mamba-3.
            c.ssm_head_dim = bounded_int(g, a + ".mamba_headdim", 0, 1, max_head_dim);
            c.ssm_state = bounded_int(g, a + ".ssm.state_size", 0, 2, max_head_dim);
            c.ssm_rank = bounded_int(g, a + ".mamba_mimo_dim", 0, 1, 8);
            c.ssm_angles = bounded_int(g, a + ".num_rope_angles", 0, 0, max_head_dim);
            const long inner = bounded_int(g, a + ".ssm.inner_size", 0, 1, max_width);
            if (inner % c.ssm_head_dim != 0 || c.ssm_state % 2 != 0 || c.ssm_angles > c.ssm_state / 2)
                throw std::runtime_error("unsupported geometry of the linear layers");
            c.ssm_v_heads = c.ssm_k_heads = inner / c.ssm_head_dim;
            if (bounded_int(g, a + ".ssm.group_count", 1, 1, max_heads) != 1) refuse("groups the heads of its states");
            const int64_t state = static_cast<int64_t>(c.ssm_v_heads)
                * (c.ssm_angles + static_cast<int64_t>(c.ssm_head_dim + c.ssm_rank) * c.ssm_state + c.ssm_head_dim);
            const int64_t shifted = 2 * static_cast<int64_t>(c.n_kv_heads) * c.head_dim;
            if (state > (int64_t(1) << 26) || shifted > (int64_t(1) << 26)
                || std::max(state, shifted) * c.n_layers > (int64_t(1) << 29))
                throw std::runtime_error("the state of the linear layers of this model is too large");

            // Les experts.
            c.n_experts = bounded_int(g, a + ".expert_count", 0, 1, max_experts);
            c.n_experts_used = bounded_int(g, a + ".expert_used_count", 0, 1, c.n_experts);
            c.d_ffn_expert = bounded_int(g, a + ".expert_feed_forward_length", 0, 1, max_ffn);
            c.d_ffn_shared = bounded_int(g, a + ".expert_shared_feed_forward_length", 0, 1, max_ffn);
            c.moe_latent = bounded_int(g, a + ".moe_latent_size", 0, 1, max_width);
            c.experts_scale = finite_double(g, a + ".expert_weights_scale", 1.0);
            c.expert_sigmoid = true;
            if (g.get_int(a + ".expert_gating_func", 0) != 2) refuse("does not weigh its experts with a sigmoid");
            if (bounded_int(g, a + ".expert_shared_count", 0, 0, max_experts) != 1)
                refuse("does not have exactly one shared expert");

            if (g.has("tokenizer.ggml.tokens"))
            {
                const size_t n = g.at("tokenizer.ggml.tokens").arr_str.size();
                if (n > static_cast<size_t>(max_vocab)) throw std::runtime_error("the vocabulary of the model is too large");
                c.vocab = static_cast<long>(n);
            }
            else
                c.vocab = bounded_int(g, a + ".vocab_size", 0, 0, max_vocab);
            if (c.vocab <= 0) throw std::runtime_error("the model metadata is incomplete (missing dimensions)");
            c.tied_embeddings = !f.has("output.weight");
            c.chat_template = g.get_str("tokenizer.chat_template", "");
            c.tokenizer_pre = g.get_str("tokenizer.ggml.pre", "");
        }
    }

    model_config read_model_config(const model_file& f)
    {
        const gulliver::gguf_reader& g = f.reader();
        model_config c;
        c.arch = g.get_str("general.architecture", "");
        c.name = gulliver::clean_model_name(g.get_str("general.name", c.arch));
        const std::string a = c.arch;

        const bool llama_like = a == "llama" || a == "mistral" || a == "mistral3" || a == "granite";
        const bool qwen_like = a == "qwen2" || a == "qwen3" || a == "qwen3vl";
        const bool moe_arch = a == "mixtral" || a == "granitemoe" || a == "qwen3moe" || a == "qwen3vlmoe"
            || a == "qwen35moe";
        const bool phi = a == "phi3";
        // Qwen 3.5 (fork pour macOS) : couches linéaires Gated DeltaNet et attention à porte de sortie.
        const bool qwen4 = a == "qwen4exp";
        const bool qwen35 = a == "qwen35" || a == "qwen35moe" || qwen4;
        // Gemma 4 (fork pour macOS) : fenêtre glissante, clés et valeurs partagées, plongements par couche.
        const bool gemma4 = a == "gemma4";
        // Gemma 3 (fork pour macOS) : le chemin de Gemma 4, avec ses propres réglages.
        const bool gemma3 = a == "gemma3";
        // LFM2 et LFM2-MoE (fork pour macOS) : convolutions courtes et attention, experts routés par sigmoïde.
        const bool lfm2 = a == "lfm2" || a == "lfm2moe";
        // Mistral 5 : ses réglages n'ont presque rien de commun avec les autres, il a sa propre lecture.
        const bool mistral5 = a == "nemochonk";
        // Olala 1.0 : de même.
        const bool olala = a == "olala";
        // La liste commune au service (common/architectures.h) doit dire la même chose que ces familles.
        if (!architecture_supported(a) || (!llama_like && !qwen_like && !moe_arch && !phi && !qwen35 && !gemma4
                && !gemma3 && !lfm2 && !mistral5 && !olala))
            throw std::runtime_error("the architecture '" + a + "' is not supported by this engine");
        if (mistral5)
        {
            read_mistral5_config(f, c);
            return c;
        }
        if (olala)
        {
            read_olala_config(f, c);
            return c;
        }

        if (!g.has(a + ".block_count") || !g.has(a + ".attention.head_count") || !g.has(a + ".embedding_length"))
            throw std::runtime_error("the model metadata is incomplete (missing dimensions)");
        c.n_layers = bounded_int(g, a + ".block_count", 0, 1, max_layers);
        // Les couches MTP, après les autres, ne servent qu'à proposer des brouillons : le moteur ne les exécute pas.
        c.n_nextn = bounded_int(g, a + ".nextn_predict_layers", 0, 0, c.n_layers - 1);
        c.n_layers -= c.n_nextn;
        // Chaque couche contient ses propres tenseurs.
        if (static_cast<size_t>(c.n_layers) > g.tensors().size())
            throw std::runtime_error("the model declares more layers than it holds tensors");
        c.n_heads = bounded_int(g, a + ".attention.head_count", 0, 1, max_heads);
        if (lfm2)
        {
            // Une valeur par couche : 0 pour une couche à convolution, le même nombre de têtes pour les autres.
            const std::string key = a + ".attention.head_count_kv";
            if (!g.has(key) || !g.at(key).is_array() || g.at(key).arr_int.size() < static_cast<size_t>(c.n_layers))
                throw std::runtime_error("the model metadata lacks the key/value heads of each layer");
            for (long li = 0; li < c.n_layers; ++li)
            {
                const int64_t v = g.at(key).arr_int[static_cast<size_t>(li)];
                if (v < 0 || v > c.n_heads || (v > 0 && c.n_kv_heads > 0 && v != c.n_kv_heads))
                    throw std::runtime_error("the model metadata holds an invalid " + key);
                if (v > 0) c.n_kv_heads = static_cast<long>(v);
                c.conv_layers.push_back(v == 0 ? 1 : 0);
            }
            if (c.n_kv_heads <= 0) throw std::runtime_error("this model has no attention layer");
        }
        else if (gemma4 && g.has(a + ".attention.head_count_kv") && g.at(a + ".attention.head_count_kv").is_array())
        {
            /*
                Gemma 4 26B-A4B (fork pour macOS) : une valeur par couche, 8 têtes de clés dans les couches à
                fenêtre glissante, 2 dans les couches globales.  n_kv_heads est la plus grande : les blocs de clés
                et valeurs en gardent la place, dont une couche à moins de têtes n'occupe que le début.
            */
            const std::string key = a + ".attention.head_count_kv";
            if (g.at(key).arr_int.size() < static_cast<size_t>(c.n_layers))
                throw std::runtime_error("the model metadata lacks the key/value heads of each layer");
            for (long li = 0; li < c.n_layers; ++li)
            {
                const int64_t v = g.at(key).arr_int[static_cast<size_t>(li)];
                if (v < 1 || v > c.n_heads || c.n_heads % v != 0)
                    throw std::runtime_error("the model metadata holds an invalid " + key);
                c.kv_head_counts.push_back(static_cast<long>(v));
                c.n_kv_heads = std::max(c.n_kv_heads, static_cast<long>(v));
            }
        }
        else if (g.has(a + ".attention.head_count_kv") && g.at(a + ".attention.head_count_kv").is_array())
        {
            /*
                Granite 4.0 350M et 1B (fork pour macOS) : une valeur par couche, toutes égales, comme llama.cpp
                l'accepte.  Seule une liste uniforme est admise : ces familles n'ont qu'un nombre de têtes de clés.
            */
            const std::string key = a + ".attention.head_count_kv";
            const std::vector<int64_t>& v = g.at(key).arr_int;
            if (v.size() < static_cast<size_t>(c.n_layers))
                throw std::runtime_error("the model metadata lacks the key/value heads of each layer");
            for (long li = 0; li < c.n_layers; ++li)
                if (v[static_cast<size_t>(li)] != v[0] || v[0] < 1 || v[0] > c.n_heads)
                    throw std::runtime_error("the model metadata holds an invalid " + key);
            c.n_kv_heads = static_cast<long>(v[0]);
        }
        else
            c.n_kv_heads = bounded_int(g, a + ".attention.head_count_kv", c.n_heads, 1, c.n_heads);
        c.d_model = bounded_int(g, a + ".embedding_length", 0, 1, max_width);
        if (gemma4 && g.has(a + ".feed_forward_length") && g.at(a + ".feed_forward_length").is_array())
        {
            // Une largeur par couche ; d_ffn est la plus grande.
            const std::vector<int64_t>& w = g.at(a + ".feed_forward_length").arr_int;
            if (w.size() < static_cast<size_t>(c.n_layers))
                throw std::runtime_error("the model metadata gives fewer feed-forward widths than layers");
            for (long li = 0; li < c.n_layers; ++li)
            {
                const int64_t v = w[static_cast<size_t>(li)];
                if (v < 1 || v > max_ffn) throw std::runtime_error("the model metadata holds an invalid feed-forward width");
                c.ffn_widths.push_back(static_cast<long>(v));
                c.d_ffn = std::max(c.d_ffn, static_cast<long>(v));
            }
        }
        else
            c.d_ffn = bounded_int(g, a + ".feed_forward_length", 0, 0, max_ffn);
        const long split = c.d_model / c.n_heads;
        c.head_dim = bounded_int(g, a + ".attention.key_length", split, 0, max_head_dim);
        c.head_dim_v = bounded_int(g, a + ".attention.value_length", c.head_dim, 0, max_head_dim);
        c.ctx_train = bounded_int(g, a + ".context_length", 4096, 0, max_context);
        c.rms_eps = finite_double(g, a + ".attention.layer_norm_rms_epsilon", 1e-5);
        if (g.has("tokenizer.ggml.tokens"))
        {
            const size_t n = g.at("tokenizer.ggml.tokens").arr_str.size();
            if (n > static_cast<size_t>(max_vocab))
                throw std::runtime_error("the vocabulary of the model is too large");
            c.vocab = static_cast<long>(n);
        }
        else
        {
            c.vocab = bounded_int(g, a + ".vocab_size", 0, 0, max_vocab);
        }

        if (c.vocab <= 0) throw std::runtime_error("the model metadata is incomplete (missing dimensions)");
        if (c.n_heads % c.n_kv_heads != 0)
            throw std::runtime_error("the number of heads is not a multiple of the number of key/value heads");
        if (c.head_dim <= 0 || c.head_dim % 2 != 0 || c.head_dim_v != c.head_dim)
            throw std::runtime_error("unsupported head geometry");
        if (c.rms_eps < 0) throw std::runtime_error("the model metadata holds a negative normalization epsilon");

        // Embedding rotatif.
        // Qwen 3.5 déclare des sections de positions multimodales ; pour du texte, ses trois composantes sont
        // égales, et la rotation est celle de neox sur rope_dims dimensions.
        c.rope = qwen_like || a == "qwen3moe" || a == "qwen3vlmoe" || phi || qwen35 || gemma4 || gemma3 || lfm2 ? rope_style::neox
            : rope_style::norm;
        c.rope_dims = bounded_int(g, a + ".rope.dimension_count", c.head_dim, 0, max_head_dim);
        if (c.rope_dims <= 0 || c.rope_dims > c.head_dim || c.rope_dims % 2 != 0)
            throw std::runtime_error("unsupported rotary dimension count");
        c.rope_base = finite_double(g, a + ".rope.freq_base", 10000.0);
        if (c.rope_base <= 0) throw std::runtime_error("the model metadata holds an invalid rotary base");
        const std::string scaling = g.get_str(a + ".rope.scaling.type", "");
        double factor = finite_double(g, a + ".rope.scaling.factor", 0.0);
        if (scaling.empty() && g.has(a + ".rope.scale_linear"))
            factor = finite_double(g, a + ".rope.scale_linear", 0.0);
        if ((scaling == "linear" || (scaling.empty() && factor > 0.0)) && factor > 0.0)
            c.rope_freq_scale = 1.0 / factor;
        if (scaling == "yarn" && factor > 0.0)
        {
            c.yarn = true;
            c.rope_freq_scale = 1.0 / factor;
            c.yarn_orig_ctx = static_cast<double>(bounded_int(g, a + ".rope.scaling.original_context_length",
                c.ctx_train, 0, max_context));
            c.yarn_beta_fast = finite_double(g, a + ".rope.scaling.yarn_beta_fast", 32.0);
            c.yarn_beta_slow = finite_double(g, a + ".rope.scaling.yarn_beta_slow", 1.0);
            c.yarn_ext_factor = 1.0;
            const double base_mscale = 1.0 + 0.1 * std::log(factor);
            if (g.has(a + ".rope.scaling.yarn_log_multiplier"))
            {
                // La correction d'amplitude de l'implémentation de référence quand mscale et
                // mscale_all_dim sont tous deux déclarés : leur rapport.
                const double mul = finite_double(g, a + ".rope.scaling.yarn_log_multiplier", 1.0);
                c.yarn_attn_factor = base_mscale / (1.0 + 0.1 * mul * std::log(factor));
            }
            else
            {
                c.yarn_attn_factor = base_mscale;
            }
        }
        f.optional_floats("rope_freqs.weight", static_cast<size_t>(c.rope_dims / 2), c.rope_freq_factors);

        /*
            LongRoPE : les diviseurs du contexte d'origine et ceux d'un contexte plus long, que
            rope_freqs.weight remplace quand un fichier contient les deux, comme dans llama.cpp ;
            et l'amplitude de cos et sin, que llama.cpp applique à toutes les architectures.
        */
        const size_t pairs = static_cast<size_t>(c.rope_dims / 2);
        const bool short_factors = f.optional_floats("rope_factors_short.weight", pairs, c.rope_factors_short);
        const bool long_factors = f.optional_floats("rope_factors_long.weight", pairs, c.rope_factors_long);
        if (short_factors != long_factors)
            throw std::runtime_error("the model holds one of rope_factors_short and rope_factors_long without the "
                "other");
        if (!c.rope_freq_factors.empty())
        {
            c.rope_factors_short.clear();
            c.rope_factors_long.clear();
        }
        for (const std::vector<float>* set : { &c.rope_factors_short, &c.rope_factors_long })
            for (float v : *set)
                if (!(v > 0.0f) || !std::isfinite(v))
                    throw std::runtime_error("the model holds an invalid LongRoPE divisor");
        if (!c.rope_factors_long.empty())
        {
            c.rope_orig_ctx = bounded_int(g, a + ".rope.scaling.original_context_length", c.ctx_train, 1, max_context);
            select_rope_factors(c, c.ctx_train);
        }
        c.rope_attn_factor = finite_double(g, a + ".rope.scaling.attn_factor", 1.0);
        if (!(c.rope_attn_factor > 0.0))
            throw std::runtime_error("the model metadata holds an invalid rotary attention factor");

        /*
            Qwen 3.5 et 3.6 (fork pour macOS) lisent aussi des images, avec les mêmes positions rotatives
            entrelacées que Qwen3-VL (LLAMA_ROPE_TYPE_IMROPE dans llama.cpp) et sans entrées DeepStack ; un
            fichier qui ne déclare pas de sections reste un modèle de texte.
        */
        const bool qwen35_sections = qwen35 && g.has(a + ".rope.dimension_sections");
        if (a == "qwen3vl" || a == "qwen3vlmoe" || qwen35_sections)
        {
            // Sections temps, ligne et colonne des paires rotatives, plus une quatrième inutilisée,
            // qui couvrent les paires d'une tête comme l'attend la disposition entrelacée de la
            // référence.
            const std::string key = a + ".rope.dimension_sections";
            if (!g.has(key) || !g.at(key).is_array() || g.at(key).arr_int.size() < 3 || g.at(key).arr_int.size() > 4)
                throw std::runtime_error("the model metadata lacks the sections of its multimodal rotary positions");
            const std::vector<int64_t>& s = g.at(key).arr_int;
            int64_t sum = 0;
            for (size_t k = 0; k < 3; ++k)
            {
                if (s[k] < 0 || s[k] > c.rope_dims / 2)
                    throw std::runtime_error("the model metadata holds an invalid " + key);
                sum += s[k];
                c.rope_sections.push_back(static_cast<int>(s[k]));
            }
            if (sum != c.rope_dims / 2 || (s.size() == 4 && s[3] != 0))
                throw std::runtime_error("the sections of the multimodal rotary positions do not cover the rotary "
                    "pairs of a head");
            c.n_deepstack = bounded_int(g, a + ".n_deepstack_layers", 0, 0, c.n_layers);
        }

        c.attn_temp_scale = finite_double(g, a + ".attention.temperature_scale", 0.0);
        if (c.attn_temp_scale != 0.0)
        {
            c.attn_temp_length = static_cast<double>(bounded_int(g, a + ".attention.temperature_length",
                c.yarn ? static_cast<int64_t>(c.yarn_orig_ctx) : 8192, 0, max_context));
            if (c.attn_temp_length <= 0) c.attn_temp_length = 8192;
        }

        c.qkv_bias = f.has("blk.0.attn_q.bias");
        c.qk_norm = f.has("blk.0.attn_q_norm.weight");
        c.tied_embeddings = !f.has("output.weight");
        c.fused_qkv = f.has("blk.0.attn_qkv.weight");
        c.fused_gate_up = phi;
        if (qwen35)
        {
            // blk.0 est une couche linéaire : son attn_qkv n'est pas celui de phi3, et les options des couches
            // d'attention se lisent sur la première d'entre elles.
            c.full_attention_interval = bounded_int(g, a + ".full_attention_interval", 4, 1, c.n_layers);
            c.ssm_conv_kernel = bounded_int(g, a + ".ssm.conv_kernel", 0, 2, 64);
            c.ssm_k_heads = bounded_int(g, a + ".ssm.group_count", 0, 1, max_heads);
            c.ssm_v_heads = bounded_int(g, a + ".ssm.time_step_rank", 0, 1, max_heads);
            c.ssm_head_dim = bounded_int(g, a + ".ssm.state_size", 0, 1, max_head_dim);
            const long inner = bounded_int(g, a + ".ssm.inner_size", 0, 1, max_width);
            if (inner != c.ssm_v_heads * c.ssm_head_dim || c.ssm_v_heads % c.ssm_k_heads != 0)
                throw std::runtime_error("unsupported geometry of the linear attention layers");
            const std::string first = "blk." + std::to_string(c.full_attention_interval - 1) + ".";
            c.qkv_bias = false;
            c.fused_qkv = false;
            c.qk_norm = f.has(first + "attn_q_norm.weight");
            c.attn_output_gate = true;
        }
        if (qwen4)
        {
            read_qwen4_config(f, c);
            // Pour du texte, les trois composantes d'une position sont égales ; les images viendront ensuite.
            c.rope_sections.clear();
            c.n_deepstack = 0;
        }

        if (gemma3)
        {
            c.gemma4 = true;
            c.gemma3 = true;
            if (f.has("dense_2.weight"))
                throw std::runtime_error("the embedding models of Gemma 3 are not supported by this engine");
            // Les couches à fenêtre glissante : une liste du fichier, ou une couche globale toutes les n (6), comme
            // load_swa_pattern() de llama.cpp ; sans fenêtre déclarée, toutes les couches sont globales.
            c.sliding_window = bounded_int(g, a + ".attention.sliding_window", 0, 0, max_context);
            const std::string pattern = a + ".attention.sliding_window_pattern";
            for (long li = 0; li < c.n_layers; ++li)
            {
                bool swa = false;
                if (c.sliding_window > 0)
                {
                    if (g.has(pattern) && g.at(pattern).is_array())
                    {
                        if (g.at(pattern).arr_int.size() < static_cast<size_t>(c.n_layers))
                            throw std::runtime_error("the model metadata lacks the sliding window pattern of its layers");
                        swa = g.at(pattern).arr_int[static_cast<size_t>(li)] != 0;
                    }
                    else
                    {
                        const long n = bounded_int(g, pattern, 6, 0, c.n_layers);
                        swa = n == 0 || li % n < n - 1;
                    }
                }
                c.swa_layers.push_back(swa ? 1 : 0);
            }
            c.head_dim_swa = c.head_dim;
            c.rope_dims_swa = c.rope_dims;
            c.rope_base_swa = finite_double(g, a + ".rope.freq_base_swa", 10000.0);
            if (c.rope_base_swa <= 0) throw std::runtime_error("the model metadata holds an invalid rotary base");
            c.final_softcap = finite_double(g, a + ".final_logit_softcapping", 0.0);
            if (c.final_softcap < 0) throw std::runtime_error("the model metadata holds an invalid logit softcapping");
            c.embedding_scale = std::sqrt(static_cast<double>(c.d_model));
            // Comme gemma_pytorch (config.py) et llama.cpp : la largeur d'une tête, sauf pour le 27B.
            if (c.n_layers == 62) c.attention_scale = 1.0 / std::sqrt(static_cast<double>(c.d_model / c.n_heads));
            c.fused_qkv = false;
            c.qkv_bias = false;
            if (!c.qk_norm) throw std::runtime_error("this Gemma 3 model has no query and key norms");
        }

        if (gemma4)
        {
            c.gemma4 = true;
            c.value_norm = true;
            const std::string pattern = a + ".attention.sliding_window_pattern";
            if (!g.has(pattern) || !g.at(pattern).is_array() || g.at(pattern).arr_int.size() < static_cast<size_t>(c.n_layers))
                throw std::runtime_error("the model metadata lacks the sliding window pattern of its layers");
            for (long li = 0; li < c.n_layers; ++li)
                c.swa_layers.push_back(g.at(pattern).arr_int[static_cast<size_t>(li)] != 0 ? 1 : 0);
            c.sliding_window = bounded_int(g, a + ".attention.sliding_window", 0, 1, max_context);
            c.head_dim_swa = bounded_int(g, a + ".attention.key_length_swa", 0, 2, max_head_dim);
            if (bounded_int(g, a + ".attention.value_length_swa", c.head_dim_swa, 0, max_head_dim) != c.head_dim_swa
                || c.head_dim_swa % 2 != 0 || c.head_dim_swa > c.head_dim)
                throw std::runtime_error("unsupported head geometry of the sliding window layers");
            c.rope_dims_swa = bounded_int(g, a + ".rope.dimension_count_swa", c.head_dim_swa, 2, c.head_dim_swa);
            if (c.rope_dims_swa % 2 != 0) throw std::runtime_error("unsupported rotary dimension count");
            c.rope_base_swa = finite_double(g, a + ".rope.freq_base_swa", 10000.0);
            if (c.rope_base_swa <= 0) throw std::runtime_error("the model metadata holds an invalid rotary base");
            // Comme llama.cpp, au moins une couche de chaque type garde ses clés et valeurs.
            c.n_kv_shared = bounded_int(g, a + ".attention.shared_kv_layers", 0, 0, c.n_layers - 2);
            for (long li = c.n_layers - c.n_kv_shared; li < c.n_layers; ++li)
            {
                const long src = c.kv_source(li);
                if (src < 0 || c.swa_layer(src) != c.swa_layer(li))
                    throw std::runtime_error("the layers that share keys and values have no source of their type");
            }
            c.d_per_layer = bounded_int(g, a + ".embedding_length_per_layer_input", 0, 0, max_width);
            c.final_softcap = finite_double(g, a + ".final_logit_softcapping", 0.0);
            if (c.final_softcap < 0) throw std::runtime_error("the model metadata holds an invalid logit softcapping");
            // Les plongements multipliés par sqrt(d_model), une échelle d'attention de 1.
            c.embedding_scale = std::sqrt(static_cast<double>(c.d_model));
            c.attention_scale = 1.0;
            c.fused_qkv = false;
            c.qkv_bias = false;
            if (!c.qk_norm) throw std::runtime_error("this Gemma 4 model has no query and key norms");
        }

        if (lfm2)
        {
            c.lfm2 = true;
            c.conv_kernel = bounded_int(g, a + ".shortconv.l_cache", 0, 2, 64);
            // Les modèles à tête de décision, à fenêtre glissante ou à couche de sortie dense (ColBERT) ne sont pas
            // des modèles de conversation que le moteur sait servir.
            if (g.get_int(a + ".decision_block_count", 0) > 0)
                throw std::runtime_error("the decision models of LFM2 are not supported by this engine");
            if (g.get_int(a + ".attention.sliding_window", 0) > 0)
                throw std::runtime_error("the sliding window of this LFM2 model is not supported by this engine yet");
            if (f.has("dense_2.weight"))
                throw std::runtime_error("the dense output layer of this LFM2 model is not supported by this engine");
            // blk.0 est une convolution : les options des couches d'attention se lisent sur la première d'entre elles.
            long first = 0;
            while (c.conv_layers[static_cast<size_t>(first)]) ++first;
            const std::string p = "blk." + std::to_string(first) + ".";
            c.qkv_bias = f.has(p + "attn_q.bias");
            c.qk_norm = f.has(p + "attn_q_norm.weight");
            c.fused_qkv = f.has(p + "attn_qkv.weight");
            if (c.qkv_bias || c.fused_qkv) throw std::runtime_error("unsupported attention layers of LFM2");
        }

        if (a == "granite" || a == "granitemoe")
        {
            c.embedding_scale = finite_double(g, a + ".embedding_scale", 1.0);
            c.residual_scale = finite_double(g, a + ".residual_scale", 1.0);
            c.attention_scale = finite_double(g, a + ".attention.scale", 0.0);
            c.logit_scale = finite_double(g, a + ".logit_scale", 1.0);
            if (c.logit_scale == 0.0) c.logit_scale = 1.0;
        }

        c.n_experts = bounded_int(g, a + ".expert_count", 0, 0, max_experts);
        c.n_experts_used = bounded_int(g, a + ".expert_used_count", 0, 0, max_experts);
        c.d_ffn_expert = bounded_int(g, a + ".expert_feed_forward_length", c.d_ffn, 0, max_ffn);
        if (c.n_experts > 0)
        {
            if (c.n_experts_used <= 0 || c.n_experts_used > c.n_experts)
                throw std::runtime_error("invalid number of experts used per token");
            if (qwen4 && g.get_int(a + ".expert_gating_func", 1) != 1)
                throw std::runtime_error("this Qwen 4 model routes its experts otherwise than by a softmax");
            if (a == "qwen35moe" || qwen4)
            {
                // L'expert partagé de Qwen 3.5 / 3.6 MoE et de Qwen 4, avec sa porte sigmoïde.
                c.d_ffn_shared = bounded_int(g, a + ".expert_shared_feed_forward_length", 0, 0, max_ffn);
                if (c.d_ffn_shared > 0 && !f.has("blk.0.ffn_gate_inp_shexp.weight"))
                    throw std::runtime_error("the shared expert of this model has no gate");
            }
            else if (f.has("blk.0.ffn_gate_shexp.weight") || f.has("blk.0.ffn_up_shexp.weight"))
                throw std::runtime_error("shared experts are not supported by this engine");
            if (lfm2)
            {
                // Les premières couches denses, et le routage par sigmoïde (expert_gating_func 2 dans llama.cpp).
                c.n_dense_lead = bounded_int(g, a + ".leading_dense_block_count", 0, 0, c.n_layers - 1);
                if (g.get_int(a + ".expert_gating_func", 2) != 2)
                    throw std::runtime_error("this LFM2 model routes its experts otherwise than by a sigmoid");
                c.expert_sigmoid = true;
            }
            if (gemma4)
            {
                /*
                    Gemma 4 26B-A4B (fork pour macOS) : dans chaque couche, le bloc feed-forward dense et les experts
                    travaillent côte à côte (llama.cpp : src/models/gemma4.cpp), les experts routés par softmax sur
                    une entrée normalisée sans poids, et leurs portes et projections up rangées dans un seul tenseur.
                */
                c.dense_beside_experts = true;
                if (!f.has("blk.0.ffn_gate_inp.scale") || !f.has("blk.0.pre_ffw_norm_2.weight")
                    || !f.has("blk.0.post_ffw_norm_1.weight") || !f.has("blk.0.post_ffw_norm_2.weight"))
                    throw std::runtime_error("the mixture of experts of this Gemma 4 model lacks its norms");
            }
            const std::string first_moe = "blk." + std::to_string(c.n_dense_lead) + ".";
            if (!f.has(first_moe + "ffn_gate_exps.weight") && !(gemma4 && f.has(first_moe + "ffn_gate_up_exps.weight")))
                throw std::runtime_error("this mixture of experts stores its experts in a legacy layout; "
                    "convert it again with a recent tool");
        }
        else if ((moe_arch && a != "granitemoe") || a == "lfm2moe" || qwen4)
        {
            throw std::runtime_error("the model declares a mixture of experts without experts");
        }

        c.chat_template = g.get_str("tokenizer.chat_template", "");
        c.tokenizer_pre = g.get_str("tokenizer.ggml.pre", "");
        const int64_t pooling = g.get_int(a + ".pooling_type", 0);
        if (pooling < 0 || pooling > 4) throw std::runtime_error("unknown pooling type");
        c.pooling = static_cast<int>(pooling);
        return c;
    }

    void select_rope_factors(model_config& c, long context)
    {
        if (c.rope_factors_long.empty()) return;
        c.rope_freq_factors = context > c.rope_orig_ctx ? c.rope_factors_long : c.rope_factors_short;
    }

    std::string describe(const model_config& c)
    {
        std::ostringstream o;
        o << c.name << " (" << c.arch << ", " << c.n_layers << " layers, width " << c.d_model
          << ", heads " << c.n_heads << "/" << c.n_kv_heads << " of " << c.head_dim;
        if (!c.kv_head_counts.empty())
            o << " (" << *std::min_element(c.kv_head_counts.begin(), c.kv_head_counts.end()) << " key/value heads in some "
              << "layers)";
        o << ", ffn " << c.d_ffn;
        if (c.is_moe()) o << ", " << c.n_experts << " experts top-" << c.n_experts_used;
        if (c.dense_beside_experts) o << " beside the dense block";
        if (c.is_moe() && c.n_dense_lead > 0) o << " after " << c.n_dense_lead << " dense layers";
        if (c.expert_sigmoid) o << ", sigmoid routing";
        if (c.mistral5)
            o << ", " << c.hc_streams << " residual streams, " << c.n_layers - c.n_attention_layers()
              << " gated deltaproduct layers (" << c.ssm_v_heads << " heads of " << c.ssm_head_dim << "x"
              << c.ssm_value_head << ", conv " << c.ssm_conv_kernel << ") and " << c.n_attention_layers()
              << " attention layers indexed beyond " << c.index_budget << " positions";
        else if (c.olala)
            o << ", " << c.n_layers - c.n_attention_layers() << " mamba-3 layers (" << c.ssm_v_heads << " heads of "
              << c.ssm_head_dim << "x" << c.ssm_state << ", rank " << c.ssm_rank << ") and " << c.n_attention_layers()
              << " differential attention layers within " << c.attention_window << " positions";
        else if (c.lfm2)
            o << ", " << c.n_layers - c.n_attention_layers() << " short convolution layers of " << c.conv_kernel
              << " positions and " << c.n_attention_layers() << " attention layers";
        else if (c.recurrent())
            o << ", " << c.n_layers - c.n_attention_layers() << " gated deltanet layers (heads " << c.ssm_k_heads
              << "/" << c.ssm_v_heads << " of " << c.ssm_head_dim << ", conv " << c.ssm_conv_kernel
              << ") and " << c.n_attention_layers() << " gated attention layers";
        if (c.qwen4())
        {
            o << ", " << c.hc_streams << " residual streams of rank " << c.hc_rank << ", indexed attention beyond "
              << c.index_budget << " positions";
            if (c.ple_layer >= 0) o << ", n-gram table before layer " << c.ple_layer;
        }
        o << ", vocabulary " << c.vocab << ", trained context " << c.ctx_train
          << ", rope " << (c.rope == rope_style::neox ? "neox" : "norm") << " base " << c.rope_base;
        if (c.yarn) o << " yarn x" << 1.0 / c.rope_freq_scale;
        else if (c.rope_freq_scale != 1.0) o << " linear x" << 1.0 / c.rope_freq_scale;
        if (c.rope_dims != c.head_dim) o << " on " << c.rope_dims << " dimensions";
        if (!c.rope_factors_long.empty())
            o << " longrope " << (c.rope_freq_factors == c.rope_factors_long ? "long" : "short") << " factors";
        else if (!c.rope_freq_factors.empty()) o << " with frequency factors";
        if (c.multimodal_rope())
            o << ", multimodal rope sections " << c.rope_sections[0] << "/" << c.rope_sections[1] << "/"
              << c.rope_sections[2] << " interleaved";
        if (c.n_deepstack > 0) o << ", deepstack inputs at " << c.n_deepstack << " layers";
        if (c.gemma4)
        {
            long swa = 0;
            for (long li = 0; li < c.n_layers; ++li) swa += c.swa_layer(li) ? 1 : 0;
            o << ", " << swa << " sliding window layers of " << c.sliding_window << " positions (heads of "
              << c.head_dim_swa << ", rope base " << c.rope_base_swa << "), " << c.n_kv_shared
              << " layers sharing keys and values";
            if (c.d_per_layer > 0) o << ", per-layer inputs of " << c.d_per_layer;
            if (c.final_softcap > 0) o << ", logit softcap " << c.final_softcap;
        }
        if (c.qkv_bias) o << ", qkv bias";
        if (c.qk_norm) o << ", qk norm";
        if (c.tied_embeddings) o << ", tied embeddings";
        if (c.is_embedding())
        {
            static const char* const pooling[] = { "none", "mean", "first token", "last token", "rank" };
            o << ", embedding model, pooling " << pooling[c.pooling];
        }
        o << ")";
        return o.str();
    }

}
