// Copyright (C) 2026 Cydral Technology (contact@cydral-technology.eu)
// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.

/*
    La passe avant de Qwen4 (model_config::qwen4()) sur le processeur : les hyper-connexions autour de chaque
    bloc, l'attention avec son index et les plongements de n-grammes.  Repris de cpu_qwen4.cpp de l'original
    (Albireo 1.1.9, commit 0e8edc1d) et raccordé au moteur de Gulliver : les couches Gated DeltaNet, les
    experts, l'expert partagé, les états récurrents et leurs points de reprise sont ceux de cpu_runtime.cpp.

    Une hyper-connexion remplace la somme résiduelle : le flux garde hc_streams copies de la ligne d'un token,
    et chaque bloc lit un mélange de ces copies puis écrit dans chacune avec un poids à elle.  L'index d'une
    couche d'attention résume chaque groupe de index_group positions par une clé : au-delà de index_budget
    positions, un token ne lit plus que les groupes que son index choisit.  Les plongements de n-grammes
    lisent dans une grande table, qui reste sur le disque, les lignes que désignent les derniers tokens.
*/

#include "cpu_runtime.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <stdexcept>
#include <string>
#include <utility>

namespace gulliver
{

    namespace
    {
        inline float sigmoid_f(float x) { return 1.0f / (1.0f + std::exp(-x)); }
        inline float silu_f(float x) { return x / (1.0f + std::exp(-x)); }

        // y = x / rms(x) * w sur chaque groupe de width valeurs d'une ligne de n valeurs.
        void grouped_norm(const float* x, const float* w, float* y, long n, long width, float eps)
        {
            for (long g = 0; g < n; g += width)
            {
                const float ss = qk_dot_f32(x + g, x + g, width);
                const float s = 1.0f / std::sqrt(ss / static_cast<float>(width) + eps);
                for (long i = 0; i < width; ++i) y[g + i] = x[g + i] * s * w[g + i];
            }
        }
    }

    // Chargement

    void cpu_runtime::load_qwen4_layer(const model_file& f, long li)
    {
        const std::string p = "blk." + std::to_string(li) + ".";
        layer& L = layers_[static_cast<size_t>(li)];
        const long d = cfg_.d_model;
        const long S = cfg_.stream_width();
        const char* names[2] = { "attn", "ffn" };
        for (int k = 0; k < 2; ++k)
        {
            const std::string h = p + "hc_" + names[k];
            L.hc_norm[k] = f.floats(h + "_norm.weight", static_cast<size_t>(S));
            L.hc_down[k] = f.matrix(h + "_down_inject.weight", cfg_.hc_rank + cfg_.hc_streams, S);
            L.hc_up[k] = f.matrix(h + "_up.weight", S, cfg_.hc_rank);
        }
        if (!cfg_.linear_layer(li))
        {
            L.index_q = f.matrix(p + "indexer.q_proj.weight", cfg_.index_heads * cfg_.index_dim, d);
            L.index_k = f.matrix(p + "indexer.k_proj.weight", cfg_.index_dim, d);
            L.index_q_norm = f.floats(p + "indexer.q_norm.weight", static_cast<size_t>(cfg_.index_dim));
            L.index_k_norm = f.floats(p + "indexer.k_norm.weight", static_cast<size_t>(cfg_.index_dim));
        }
        if (li == cfg_.ple_layer)
        {
            const long E = cfg_.ple_heads() * cfg_.ple_dim;
            L.ngram_key = f.matrix(p + "ple_key.weight", S, E);
            L.ngram_value = f.matrix(p + "ple_value.weight", d, E);
            L.ngram_norm_key = f.floats(p + "ple_norm_key.weight", static_cast<size_t>(S));
            L.ngram_norm_query = f.floats(p + "ple_norm_query.weight", static_cast<size_t>(S));
            L.ngram_norm_conv = f.floats(p + "ple_norm_conv.weight", static_cast<size_t>(S));
            L.ngram_conv = f.floats(p + "ple_conv1d.weight", static_cast<size_t>(S * cfg_.ple_conv));
        }
    }

    void cpu_runtime::load_qwen4_output(const model_file& f)
    {
        const long S = cfg_.stream_width();
        // Un point de reprise tombe toujours sur un groupe complet : les clés du groupe inachevé n'y sont pas copiées.
        if (checkpoint_interval % cfg_.index_group != 0)
            throw std::runtime_error("the groups of the indexer of the model do not divide "
                + std::to_string(checkpoint_interval) + " positions");
        out_hc_norm_ = f.floats("output_hc_norm.weight", static_cast<size_t>(S));
        out_hc_down_ = f.matrix("output_hc_down.weight", cfg_.hc_rank, S);
        out_hc_up_ = f.matrix("output_hc_up.weight", S, cfg_.hc_rank);
        if (cfg_.ple_layer < 0) return;
        const tensor_view* t = f.find("per_layer_token_embd.weight");
        if (!t || t->dims.size() != 2 || static_cast<long>(t->dims[0]) != cfg_.ple_dim)
            throw std::runtime_error("the model lacks the table of its per-layer embeddings");
        const uint64_t rows = t->dims[1];
        if (rows > static_cast<uint64_t>(0x7fffffff))
            throw std::runtime_error("the table of the per-layer embeddings holds too many rows");
        for (long h = 0; h < cfg_.ple_heads(); ++h)
        {
            const uint64_t offset = cfg_.ple_head_offsets[static_cast<size_t>(h)];
            const uint64_t size = cfg_.ple_head_sizes[static_cast<size_t>(h)];
            if (size == 0 || offset > rows || size > rows - offset)
                throw std::runtime_error("the n-gram heads of the model reach beyond the table of its "
                    "per-layer embeddings");
        }
        ngram_table_ = f.matrix("per_layer_token_embd.weight", static_cast<long>(rows), cfg_.ple_dim);
    }

    // L'état d'une séquence

    size_t cpu_runtime::index_tail_offset(long slot) const
    {
        return static_cast<size_t>((cfg_.n_layers - cfg_.n_attention_layers()) * cfg_.ssm_state_floats()
            + slot * cfg_.index_tail_floats());
    }

    size_t cpu_runtime::ngram_state_offset() const
    {
        return index_tail_offset(cfg_.n_attention_layers());
    }

    void cpu_runtime::cut_index_groups(int seq, long length)
    {
        if (index_groups_.size() <= static_cast<size_t>(seq)) index_groups_.resize(static_cast<size_t>(seq) + 1);
        auto& slots = index_groups_[static_cast<size_t>(seq)];
        slots.resize(static_cast<size_t>(cfg_.n_attention_layers()));
        // Sans limite, seule la place des couches est préparée.
        if (length == std::numeric_limits<long>::max()) return;
        const size_t floats = static_cast<size_t>(length / cfg_.index_group * cfg_.index_dim);
        for (auto& groups : slots)
            if (groups.size() > floats) groups.resize(floats);
        forget_gpu_groups(seq, length / cfg_.index_group);
    }

    void cpu_runtime::copy_index_groups(int from, int to, long length)
    {
        cut_index_groups(from, std::numeric_limits<long>::max());
        cut_index_groups(to, 0);
        const size_t floats = static_cast<size_t>(length / cfg_.index_group * cfg_.index_dim);
        for (size_t a = 0; a < index_groups_[static_cast<size_t>(to)].size(); ++a)
        {
            const std::vector<float>& g = index_groups_[static_cast<size_t>(from)][a];
            index_groups_[static_cast<size_t>(to)][a].assign(g.begin(),
                g.begin() + static_cast<std::ptrdiff_t>(std::min(floats, g.size())));
        }
    }

    // Briques

    void cpu_runtime::rotate_heads(float* rows, long n_rows, long n_heads, long head_dim)
    {
        const long half = cfg_.rope_dims / 2;
        auto one = [&](long t) {
            const float* c = rope_cos_.data() + positions_[static_cast<size_t>(t)] * half;
            const float* s = rope_sin_.data() + positions_[static_cast<size_t>(t)] * half;
            for (long h = 0; h < n_heads; ++h)
            {
                // Les deux moitiés des valeurs tournées de la tête, comme les tourne la référence.
                float* x = rows + (t * n_heads + h) * head_dim;
                for (long i = 0; i < half; ++i)
                {
                    const float x0 = x[i], x1 = x[i + half];
                    x[i] = x0 * c[i] - x1 * s[i];
                    x[i + half] = x0 * s[i] + x1 * c[i];
                }
            }
        };
        if (n_rows >= 16)
            pool_.parallel_for(n_rows, [&](long t, int) { one(t); });
        else
            for (long t = 0; t < n_rows; ++t) one(t);
    }

    void cpu_runtime::hyper_read(const float* rows, long n, const std::vector<float>& norm, const weight_matrix& down,
        const weight_matrix& up, bool inject, float* mixed)
    {
        const long d = cfg_.d_model;
        const long S = cfg_.stream_width();
        const long H = cfg_.hc_streams;
        const long rank = cfg_.hc_rank;
        const long width = down.rows;
        const float eps = static_cast<float>(cfg_.rms_eps);
        const float inv = 1.0f / static_cast<float>(H);
        hn_.resize(static_cast<size_t>(n * S));
        hlo_.resize(static_cast<size_t>(n * width));
        hmix_.resize(static_cast<size_t>(n * S));
        if (inject) inject_.resize(static_cast<size_t>(n * H));

        // Chaque copie du flux est normalisée à part.
        pool_.parallel_for(n, [&](long t, int) {
            grouped_norm(rows + t * S, norm.data(), hn_.data() + t * S, S, d, eps);
        });
        product(down, hn_.data(), n, S, hlo_.data(), width);
        for (long t = 0; t < n; ++t)
        {
            float* lo = hlo_.data() + t * width;
            for (long k = 0; k < rank; ++k) lo[k] = silu_f(lo[k] * inv);
            if (inject)
                for (long s = 0; s < H; ++s)
                    inject_[static_cast<size_t>(t * H + s)] = 2.0f * sigmoid_f(lo[rank + s] * inv);
        }
        product(up, hlo_.data(), n, width, hmix_.data(), S);
        // La moyenne des copies, chacune pesée par les sigmoïdes de son mélange.
        pool_.parallel_for(n, [&](long t, int) {
            const float* m = hmix_.data() + t * S;
            const float* x = hn_.data() + t * S;
            float* out = mixed + t * d;
            for (long i = 0; i < d; ++i) out[i] = 0.0f;
            for (long s = 0; s < H; ++s)
                for (long i = 0; i < d; ++i) out[i] += sigmoid_f(m[s * d + i]) * x[s * d + i];
            for (long i = 0; i < d; ++i) out[i] *= inv;
        });
    }

    void cpu_runtime::hyper_write(const float* y, long T)
    {
        const long d = cfg_.d_model;
        const long S = cfg_.stream_width();
        const long H = cfg_.hc_streams;
        pool_.parallel_for(T, [&](long t, int) {
            float* x = hx_.data() + t * S;
            const float* yt = y + t * d;
            for (long s = 0; s < H; ++s)
            {
                const float w = inject_[static_cast<size_t>(t * H + s)];
                for (long i = 0; i < d; ++i) x[s * d + i] += w * yt[i];
            }
        });
    }

    // Plongements de n-grammes

    void cpu_runtime::ngram_rows(const forward_batch& batch)
    {
        const long T = static_cast<long>(batch.tokens.size());
        const long n = cfg_.ple_ngram;
        const long per = cfg_.ple_heads_per_ngram;
        const long pd = cfg_.ple_dim;
        const long E = cfg_.ple_heads() * pd;
        const size_t tokens_offset
            = ngram_state_offset() + static_cast<size_t>((cfg_.ple_conv - 1) * n * cfg_.stream_width());

        // Les lignes de la table que lit chaque token : ses n-grammes hachés dans chaque tête.
        std::vector<int64_t> ids(static_cast<size_t>(T * n));
        for (const auto& s : batch.segments)
        {
            float* state = state_of(s.sequence) + tokens_offset;
            // Les tokens d'avant le segment, le dernier d'abord.
            std::vector<int64_t> before(static_cast<size_t>(n - 1));
            for (long k = 0; k < n - 1; ++k)
            {
                // Un token est gardé plus un : 0, l'état de départ, se lit comme une fin de texte.
                const int64_t kept_token = static_cast<int64_t>(state[n - 2 - k]);
                before[static_cast<size_t>(k)] = kept_token == 0 ? cfg_.ple_eos : kept_token - 1;
            }
            auto keep = [&](float* to) {
                for (long k = 0; k < n - 1; ++k) to[n - 2 - k] = static_cast<float>(before[static_cast<size_t>(k)] + 1);
            };
            for (long j = 0; j < s.count; ++j)
            {
                const long t = s.start + j;
                int64_t* id = ids.data() + t * n;
                id[0] = batch.tokens[static_cast<size_t>(t)];
                // Les tokens d'avant une fin de texte se lisent comme des fins de texte.
                bool ended = false;
                for (long k = 1; k < n; ++k)
                {
                    const int64_t prev = before[static_cast<size_t>(k - 1)];
                    ended = ended || prev == cfg_.ple_eos;
                    id[k] = ended ? cfg_.ple_eos : prev;
                }
                for (long k = n - 2; k > 0; --k) before[static_cast<size_t>(k)] = before[static_cast<size_t>(k - 1)];
                before[0] = id[0];
                if (float* ck = token_checkpoint_[static_cast<size_t>(t)]) keep(ck + tokens_offset);
            }
            // Les tokens que la passe suivante lira avant les siens, le plus ancien d'abord.
            if (s.count > 0) keep(state);
        }
        window_.resize(static_cast<size_t>(T * E));
        pool_.parallel_for(T, [&](long t, int) {
            const int64_t* id = ids.data() + t * n;
            for (long g = 2; g <= n; ++g)
            {
                uint64_t mixed = static_cast<uint64_t>(id[0]) * cfg_.ple_multipliers[0];
                for (long k = 1; k < g; ++k)
                    mixed ^= static_cast<uint64_t>(id[k]) * cfg_.ple_multipliers[static_cast<size_t>(k)];
                for (long h = (g - 2) * per; h < (g - 1) * per; ++h)
                {
                    const uint64_t row = mixed % cfg_.ple_head_sizes[static_cast<size_t>(h)]
                        + cfg_.ple_head_offsets[static_cast<size_t>(h)];
                    const uint8_t* src = ngram_table_.data + static_cast<size_t>(row) * ngram_table_.row_bytes;
                    qk_dequantize_row(ngram_table_.type, src, window_.data() + t * E + h * pd, pd);
                }
            }
        });
    }

    void cpu_runtime::ngram_embedding(const forward_batch& batch)
    {
        const layer& L = layers_[static_cast<size_t>(cfg_.ple_layer)];
        const long T = static_cast<long>(batch.tokens.size());
        const long d = cfg_.d_model;
        const long S = cfg_.stream_width();
        const long H = cfg_.hc_streams;
        const long n = cfg_.ple_ngram;
        const long E = cfg_.ple_heads() * cfg_.ple_dim;
        const long K = cfg_.ple_conv;
        const long dilation = n;
        const long kept = (K - 1) * dilation;
        const float eps = static_cast<float>(cfg_.rms_eps);
        const size_t history_offset = ngram_state_offset();

        ngram_rows(batch);

        // Les clés des copies du flux, la valeur qu'elles partagent, et leurs portes.
        aligned_floats& keys = hmix_;
        aligned_floats& queries = hn_;
        keys.resize(static_cast<size_t>(T * S));
        queries.resize(static_cast<size_t>(T * S));
        shared_y_.resize(static_cast<size_t>(T * d));
        product(L.ngram_key, window_.data(), T, E, keys.data(), S);
        product(L.ngram_value, window_.data(), T, E, shared_y_.data(), d);
        gated_.resize(static_cast<size_t>(T * S));
        const float root = std::sqrt(static_cast<float>(d));
        pool_.parallel_for(T, [&](long t, int) {
            float* k = keys.data() + t * S;
            float* q = queries.data() + t * S;
            grouped_norm(k, L.ngram_norm_key.data(), k, S, d, eps);
            grouped_norm(hx_.data() + t * S, L.ngram_norm_query.data(), q, S, d, eps);
            float* g = gated_.data() + t * S;
            const float* v = shared_y_.data() + t * d;
            for (long s = 0; s < H; ++s)
            {
                float gate = qk_dot_f32(k + s * d, q + s * d, d) / root;
                const float mag = std::sqrt(std::max(std::fabs(gate), 1e-6f));
                gate = gate > 0.0f ? mag : gate < 0.0f ? -mag : 0.0f;
                const float w = sigmoid_f(gate);
                for (long i = 0; i < d; ++i) g[s * d + i] = w * v[i];
            }
        });

        // Les valeurs passées par leur porte, normalisées, puis la convolution dilatée de chaque séquence.
        aligned_floats& normed = hlo_;
        normed.resize(static_cast<size_t>(T * S));
        pool_.parallel_for(T, [&](long t, int) {
            grouped_norm(gated_.data() + t * S, L.ngram_norm_conv.data(), normed.data() + t * S, S, d, eps);
        });
        for (const auto& s : batch.segments)
        {
            if (s.count == 0) continue;
            float* history = state_of(s.sequence) + history_offset;
            const long rows = kept + s.count;
            window_.resize(static_cast<size_t>(rows * S));
            std::copy(history, history + kept * S, window_.data());
            std::copy(normed.data() + s.start * S, normed.data() + (s.start + s.count) * S, window_.data() + kept * S);
            const long blocks = (S + 255) / 256;
            pool_.parallel_for(blocks, [&](long b, int) {
                const long c0 = b * 256;
                const long c1 = std::min(S, c0 + 256);
                for (long j = 0; j < s.count; ++j)
                {
                    float* x = hx_.data() + (s.start + j) * S;
                    const float* g = gated_.data() + (s.start + j) * S;
                    for (long c = c0; c < c1; ++c)
                    {
                        float acc = 0.0f;
                        for (long k = 0; k < K; ++k)
                            acc += L.ngram_conv[static_cast<size_t>(c * K + k)]
                                * window_[static_cast<size_t>((j + k * dilation) * S + c)];
                        x[c] += g[c] + silu_f(acc);
                    }
                }
            });
            for (long j = 0; j < s.count; ++j)
                if (float* ck = token_checkpoint_[static_cast<size_t>(s.start + j)])
                    std::copy(window_.data() + (j + 1) * S, window_.data() + (j + 1 + kept) * S, ck + history_offset);
            std::copy(window_.data() + s.count * S, window_.data() + rows * S, history);
        }
    }

    // Attention avec un index

    void cpu_runtime::indexed_attention(long li, const forward_batch& batch)
    {
        const layer& L = layers_[static_cast<size_t>(li)];
        const long T = static_cast<long>(batch.tokens.size());
        const long d = cfg_.d_model;
        const long hd = cfg_.head_dim;
        const long NH = cfg_.n_heads;
        const long KVH = cfg_.n_kv_heads;
        const long qd = cfg_.q_dim();
        const long kvd = cfg_.kv_dim();
        const long IH = cfg_.index_heads;
        const long ID = cfg_.index_dim;
        const long G = cfg_.index_group;
        const float eps = static_cast<float>(cfg_.rms_eps);
        const long a = kv_slot_[static_cast<size_t>(li)];

        qg_.resize(static_cast<size_t>(T * 2 * qd));
        product(L.wq, xn_.data(), T, d, qg_.data(), 2 * qd);
        k_.resize(static_cast<size_t>(T * kvd));
        product(L.wk, xn_.data(), T, d, k_.data(), kvd);
        v_.resize(static_cast<size_t>(T * kvd));
        product(L.wv, xn_.data(), T, d, v_.data(), kvd);
        index_q_.resize(static_cast<size_t>(T * IH * ID));
        product(L.index_q, xn_.data(), T, d, index_q_.data(), IH * ID);
        index_k_.resize(static_cast<size_t>(T * ID));
        product(L.index_k, xn_.data(), T, d, index_k_.data(), ID);

        // La requête de chaque tête puis sa porte de sortie, qui se suivent dans la projection.
        q_.resize(static_cast<size_t>(T * qd));
        attn_gate_.resize(static_cast<size_t>(T * qd));
        for (long t = 0; t < T; ++t)
            for (long h = 0; h < NH; ++h)
            {
                const float* src = qg_.data() + t * 2 * qd + h * 2 * hd;
                std::copy(src, src + hd, q_.data() + t * qd + h * hd);
                std::copy(src + hd, src + 2 * hd, attn_gate_.data() + t * qd + h * hd);
            }
        rms_norm_rows(q_.data(), L.q_norm.data(), q_.data(), T * NH, hd, eps);
        rms_norm_rows(k_.data(), L.k_norm.data(), k_.data(), T * KVH, hd, eps);
        rotate_heads(q_.data(), T, NH, hd);
        rotate_heads(k_.data(), T, KVH, hd);
        store_keys_values(a, batch, li);

        // Les requêtes de l'index, et les groupes de clés que les tokens de la passe achèvent.
        rms_norm_rows(index_q_.data(), L.index_q_norm.data(), index_q_.data(), T * IH, ID, eps);
        rotate_heads(index_q_.data(), T, IH, ID);
        const size_t offset = index_tail_offset(a);
        const long half = cfg_.rope_dims / 2;
        for (const auto& s : batch.segments)
        {
            float* tail = state_of(s.sequence) + offset;
            std::vector<float>& groups = index_groups_[static_cast<size_t>(s.sequence)][static_cast<size_t>(a)];
            for (long j = 0; j < s.count; ++j)
            {
                const long t = s.start + j;
                const long p = positions_[static_cast<size_t>(t)];
                std::copy(index_k_.data() + t * ID, index_k_.data() + (t + 1) * ID, tail + (p % G) * ID);
                if (p % G != G - 1) continue;
                // La moyenne des clés du groupe, normalisée, tournée à la première position du groupe.
                if (static_cast<long>(groups.size()) != p / G * ID)
                    throw std::logic_error("cpu_runtime: the groups of an indexer do not follow its sequence");
                groups.resize(groups.size() + static_cast<size_t>(ID));
                float* key = groups.data() + groups.size() - static_cast<size_t>(ID);
                for (long e = 0; e < ID; ++e)
                {
                    float sum = 0.0f;
                    for (long m = 0; m < G; ++m) sum += tail[m * ID + e];
                    key[e] = sum / static_cast<float>(G);
                }
                rms_norm_rows(key, L.index_k_norm.data(), key, 1, ID, eps);
                const long first = p - G + 1;
                const float* c = rope_cos_.data() + first * half;
                const float* sn = rope_sin_.data() + first * half;
                for (long i = 0; i < half; ++i)
                {
                    const float x0 = key[i], x1 = key[i + half];
                    key[i] = x0 * c[i] - x1 * sn[i];
                    key[i + half] = x0 * sn[i] + x1 * c[i];
                }
            }
        }

        // Les tokens qui lisent toutes les positions d'avant eux, et ceux qui lisent les groupes choisis par leur index.
        ctx_.resize(static_cast<size_t>(T * qd));
        const long last_dense = cfg_.index_budget + G - 2;
        dense_batch_.tokens = batch.tokens;
        dense_batch_.segments.clear();
        sparse_tokens_.clear();
        for (const auto& s : batch.segments)
        {
            const long first = positions_[static_cast<size_t>(s.start)];
            const long n = std::clamp(last_dense + 1 - first, 0L, s.count);
            for (long j = n; j < s.count; ++j) sparse_tokens_.push_back(s.start + j);
            if (n > 0) dense_batch_.segments.push_back({ s.sequence, s.start, n });
        }
        if (!dense_batch_.segments.empty()) attention(a, dense_batch_, positions_, li);
        if (!sparse_tokens_.empty()) sparse_attention(li, batch);

        // La sortie de chaque tête passe par sa porte, puis par la projection.
        const bool rotated = kv_.format() == kv_format::q8;
        pool_.parallel_for(T, [&](long t, int) {
            // Les valeurs 8 bits sont gardées tournées, la sortie de chaque tête l'est donc aussi.
            if (rotated)
                for (long h = 0; h < NH; ++h) qk_unrotate_row(ctx_.data() + t * qd + h * hd, hd);
            float* o = ctx_.data() + t * qd;
            const float* g = attn_gate_.data() + t * qd;
            for (long e = 0; e < qd; ++e) o[e] *= sigmoid_f(g[e]);
        });
        tmp_.resize(static_cast<size_t>(T * d));
        product(L.wo, ctx_.data(), T, qd, tmp_.data(), d);
    }

    void cpu_runtime::sparse_attention(long li, const forward_batch& batch)
    {
        const long hd = cfg_.head_dim;
        const long KVH = cfg_.n_kv_heads;
        const long qd = cfg_.q_dim();
        const long rep = cfg_.n_heads / KVH;
        const long IH = cfg_.index_heads;
        const long ID = cfg_.index_dim;
        const long G = cfg_.index_group;
        const long chosen = cfg_.index_budget / G;
        const long B = kv_.block_positions();
        const long scales_per_row = hd / kv_q8_group;
        const long a = kv_slot_[static_cast<size_t>(li)];
        const float scale = cfg_.attention_scale > 0.0
            ? static_cast<float>(cfg_.attention_scale)
            : 1.0f / std::sqrt(static_cast<float>(hd));
        // Mistral 5 pèse chaque tête de l'index, token par token, l'échelle comprise (single_key_attention).
        const float score_scale = cfg_.mistral5 ? 1.0f : 1.0f / std::sqrt(static_cast<float>(ID));
        const long n = static_cast<long>(sparse_tokens_.size());
        token_sequences_.resize(batch.tokens.size());
        for (const auto& s : batch.segments)
            for (long j = 0; j < s.count; ++j) token_sequences_[static_cast<size_t>(s.start + j)] = s.sequence;
        for (long t : sparse_tokens_)
        {
            const auto& slots = index_groups_[static_cast<size_t>(token_sequences_[static_cast<size_t>(t)])];
            const long complete = (positions_[static_cast<size_t>(t)] + 1) / G;
            if (static_cast<long>(slots[static_cast<size_t>(a)].size()) < complete * ID)
                throw std::logic_error("cpu_runtime: an indexer lacks the groups of its sequence");
        }

        /*
            Les groupes que choisit chaque token : parmi les groupes complets d'avant lui, ceux de meilleure note,
            la somme sur les têtes de l'index des parties positives des produits de ses requêtes et des clés des
            groupes, le plus ancien l'emportant à égalité ; puis dans l'ordre des positions.
        */
        if (static_cast<long>(selected_groups_.size()) < n) selected_groups_.resize(static_cast<size_t>(n));
        pool_.parallel_for(n, [&](long i, int) {
            const long t = sparse_tokens_[static_cast<size_t>(i)];
            const long p = positions_[static_cast<size_t>(t)];
            const std::vector<float>& groups = index_groups_[static_cast<size_t>(
                token_sequences_[static_cast<size_t>(t)])][static_cast<size_t>(a)];
            const long nb = (p + 1) / G;
            std::vector<float> scores(static_cast<size_t>(nb));
            const float* q = index_q_.data() + t * IH * ID;
            for (long b = 0; b < nb; ++b)
            {
                float sum = 0.0f;
                for (long h = 0; h < IH; ++h)
                {
                    const float dot = std::max(0.0f, qk_dot_f32(q + h * ID, groups.data() + b * ID, ID));
                    sum += cfg_.mistral5 ? dot * index_weights_[static_cast<size_t>(t * IH + h)] : dot;
                }
                scores[static_cast<size_t>(b)] = sum * score_scale;
            }
            std::vector<long>& picked = selected_groups_[static_cast<size_t>(i)];
            picked.resize(static_cast<size_t>(nb));
            for (long b = 0; b < nb; ++b) picked[static_cast<size_t>(b)] = b;
            const long k = std::min(chosen, nb);
            auto better = [&](long x, long y) {
                const float sx = scores[static_cast<size_t>(x)], sy = scores[static_cast<size_t>(y)];
                return sx > sy || (sx == sy && x < y);
            };
            if (k < nb) std::nth_element(picked.begin(), picked.begin() + k, picked.end(), better);
            picked.resize(static_cast<size_t>(k));
            std::sort(picked.begin(), picked.end());
        });

        // L'attention de chaque token et de chaque tête de clés sur ses plages de positions.
        pool_.parallel_for(n * KVH, [&](long item, int thread) {
            const long i = item / KVH;
            const long kvh = item % KVH;
            const long t = sparse_tokens_[static_cast<size_t>(i)];
            const long p = positions_[static_cast<size_t>(t)];
            const int sequence = token_sequences_[static_cast<size_t>(t)];
            const kv_sequence& seq = *sequences_[static_cast<size_t>(sequence)];
            const bool q8 = kv_.format() == kv_format::q8;
            attention_work& w = attention_work_[static_cast<size_t>(thread)];
            const long h0 = kvh * rep;
            for (long r = 0; r < rep; ++r)
            {
                const float* src = q_.data() + t * qd + (h0 + r) * hd;
                float* dst = w.q.data() + r * hd;
                for (long e = 0; e < hd; ++e) dst[e] = src[e] * scale;
                if (q8) qk_rotate_row(dst, hd);
            }
            std::fill(w.o.begin(), w.o.begin() + rep * hd, 0.0f);
            std::fill(w.max.begin(), w.max.begin() + rep, -INFINITY);
            std::fill(w.sum.begin(), w.sum.begin() + rep, 0.0f);

            // Les m positions d'un bloc à partir de first_position.
            auto read = [&](long first_position, long m) {
                const int block = seq.blocks[static_cast<size_t>(first_position / B)];
                const long first = first_position % B;
                if (q8)
                    qk_attention_scores_q8(w.q.data(), rep,
                        reinterpret_cast<const int8_t*>(kv_.keys(block, a, kvh)) + first * hd,
                        kv_.key_scales(block, a, kvh) + first * scales_per_row, m, hd, w.s.data(), B, w.scratch.data());
                else
                    qk_attention_scores(w.q.data(), rep,
                        reinterpret_cast<const uint16_t*>(kv_.keys(block, a, kvh)) + first * hd, m, hd,
                        w.s.data(), B, w.scratch.data());
                for (long r = 0; r < rep; ++r)
                {
                    float* sr = w.s.data() + r * B;
                    const float old = w.max[static_cast<size_t>(r)];
                    const float mx = std::max(old, qk_max(sr, m));
                    const float added = qk_exp_shift_sum(sr, mx, m);
                    if (mx != old && w.sum[static_cast<size_t>(r)] > 0.0f)
                    {
                        const float shrink = std::exp(old - mx);
                        w.sum[static_cast<size_t>(r)] *= shrink;
                        qk_scale(w.o.data() + r * hd, shrink, hd);
                    }
                    w.max[static_cast<size_t>(r)] = mx;
                    w.sum[static_cast<size_t>(r)] += added;
                }
                if (q8)
                    qk_attention_values_q8(w.s.data(), B, rep,
                        reinterpret_cast<const int8_t*>(kv_.values(block, a, kvh)) + first * hd,
                        kv_.value_scales(block, a, kvh) + first * scales_per_row, m, hd, w.o.data(), w.scratch.data());
                else
                    qk_attention_values(w.s.data(), B, rep,
                        reinterpret_cast<const uint16_t*>(kv_.values(block, a, kvh)) + first * hd, m, hd,
                        w.o.data(), w.scratch.data());
            };
            // Une plage de positions consécutives, bloc après bloc.
            auto run = [&](long begin, long end) {
                while (begin < end)
                {
                    const long m = std::min(end - begin, B - begin % B);
                    read(begin, m);
                    begin += m;
                }
            };
            const std::vector<long>& picked = selected_groups_[static_cast<size_t>(i)];
            long begin = -1, end = -1;
            for (long b : picked)
            {
                if (b * G == end)
                {
                    end += G;
                    continue;
                }
                if (begin >= 0) run(begin, end);
                begin = b * G;
                end = begin + G;
            }
            if (begin >= 0) run(begin, end);
            // Le groupe que la séquence n'a pas achevé, jusqu'au token.
            const long tail = (p + 1) / G * G;
            if (tail <= p) run(tail, p + 1);

            for (long r = 0; r < rep; ++r)
            {
                const float inv = 1.0f / w.sum[static_cast<size_t>(r)];
                const float* src = w.o.data() + r * hd;
                float* dst = ctx_.data() + t * qd + (h0 + r) * hd;
                for (long e = 0; e < hd; ++e) dst[e] = src[e] * inv;
            }
        });
    }

    // La passe

    void cpu_runtime::run_qwen4_layers(const forward_batch& batch)
    {
        const long T = static_cast<long>(batch.tokens.size());
        const long d = cfg_.d_model;
        const long S = cfg_.stream_width();
        // Les groupes d'une séquence raccourcie, ou d'une passe qui a échoué, s'arrêtent à sa longueur.
        for (const auto& s : batch.segments)
            cut_index_groups(s.sequence, sequences_[static_cast<size_t>(s.sequence)]->length);

        // Chaque copie du flux part de l'embedding du token.
        hx_.resize(static_cast<size_t>(T * S));
        for (long t = 0; t < T; ++t)
            for (long s = 0; s < cfg_.hc_streams; ++s)
                std::copy(x_.data() + t * d, x_.data() + (t + 1) * d, hx_.data() + t * S + s * d);

        for (long li = 0; li < cfg_.n_layers; ++li)
        {
            const layer& L = layers_[static_cast<size_t>(li)];
            if (li == cfg_.ple_layer) ngram_embedding(batch);
            hyper_read(hx_.data(), T, L.hc_norm[0], L.hc_down[0], L.hc_up[0], true, xn_.data());
            if (cfg_.linear_layer(li)) linear_attention(L, linear_slot_[static_cast<size_t>(li)], batch);
            else indexed_attention(li, batch);
            hyper_write(tmp_.data(), T);
            hyper_read(hx_.data(), T, L.hc_norm[1], L.hc_down[1], L.hc_up[1], true, xn_.data());
            moe_ffn(L, T);
            hyper_write(tmp_.data(), T);
        }

        // La dernière lecture donne les états cachés des lignes demandées.
        const long R = static_cast<long>(batch.logit_rows.size());
        window_.resize(static_cast<size_t>(R * S));
        for (long r = 0; r < R; ++r)
        {
            const float* x = hx_.data() + batch.logit_rows[static_cast<size_t>(r)] * S;
            std::copy(x, x + S, window_.data() + r * S);
        }
        hidden_out_.resize(static_cast<size_t>(R * d));
        if (R > 0) hyper_read(window_.data(), R, out_hc_norm_, out_hc_down_, out_hc_up_, false, hidden_out_.data());
    }

}
