// Copyright (C) 2026  papy cyber
/*
    Mistral 5 (architecture nemochonk) sur le processeur.  Le modèle est décrit dans model_config.h ; le calcul suit
    celui de llama.cpp (b13642).  Une passe garde pour chaque token hc_streams copies du courant résiduel (hx_) :
    chaque bloc lit leur somme pesée dans xn_, écrit sa sortie dans tmp_, puis les copies se mélangent.  L'index des
    couches d'attention est celui de Qwen 4 (cpu_qwen4.cpp), avec une clé par position.
*/
#include "cpu_runtime.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace gulliver
{

    namespace
    {
        // La hauteur où l'activation s'aplatit ; le fichier ne la donne pas.
        const float activation_clamp = 16.0f;
        // Ce qui évite la division par zéro dans la norme L2 des requêtes et des clés des couches linéaires.
        const float l2_eps = 1e-6f;

        inline float sigmoid_f(float x) { return 1.0f / (1.0f + std::exp(-x)); }

        // Les valeurs négatives s'éteignent, les autres sont écrêtées en douceur puis mises au carré.
        void clamped_square(float* x, long n)
        {
            for (long i = 0; i < n; ++i)
            {
                if (!(x[i] > 0.0f))
                {
                    x[i] = 0.0f;
                    continue;
                }
                const float y = activation_clamp * std::tanh(x[i] / activation_clamp);
                x[i] = y * y;
            }
        }

        // Centre et réduit chaque ligne, puis applique ses poids et son biais.
        void layer_norm_rows(const float* x, const float* w, const float* b, float* y, long rows, long width, float eps)
        {
            for (long t = 0; t < rows; ++t)
            {
                const float* in = x + t * width;
                float* out = y + t * width;
                double sum = 0.0;
                for (long i = 0; i < width; ++i) sum += in[i];
                const float mean = static_cast<float>(sum / static_cast<double>(width));
                double squares = 0.0;
                for (long i = 0; i < width; ++i)
                {
                    const float c = in[i] - mean;
                    squares += static_cast<double>(c * c);
                }
                const float s = 1.0f / std::sqrt(static_cast<float>(squares / static_cast<double>(width)) + eps);
                for (long i = 0; i < width; ++i) out[i] = (in[i] - mean) * s * w[i] + b[i];
            }
        }
    }

    // Chargement

    void cpu_runtime::load_mistral5_layer(const model_file& f, long li)
    {
        const std::string p = "blk." + std::to_string(li) + ".";
        layer& L = layers_[static_cast<size_t>(li)];
        const long d = cfg_.d_model;
        const size_t R = static_cast<size_t>(cfg_.hc_streams);
        L.attn_norm = f.floats(p + "attn_norm.weight", static_cast<size_t>(d));
        L.stream_read[0] = f.floats(p + "hc_attn_read.weight", R);
        L.stream_write[0] = f.floats(p + "hc_attn_write.weight", R);
        L.stream_mix[0] = f.floats(p + "hc_attn_mix.weight", R * R);
        if (cfg_.linear_layer(li))
        {
            const long H = cfg_.ssm_v_heads, S = cfg_.ssm_head_dim, N = cfg_.ssm_updates, VD = cfg_.ssm_value_dim();
            L.wq = f.matrix(p + "attn_q.weight", H * S, d);
            L.wk = f.matrix(p + "attn_k.weight", N * H * S, d);
            L.wv = f.matrix(p + "attn_v.weight", N * VD, d);
            L.w_z = f.matrix(p + "attn_gate.weight", VD, d);
            L.w_ssm_out = f.matrix(p + "attn_output.weight", d, VD);
            L.w_alpha = f.matrix(p + "ssm_alpha.weight", H, d);
            L.w_beta = f.matrix(p + "ssm_beta.weight", N * H, d);
            L.conv1d = f.floats(p + "ssm_conv1d.weight", static_cast<size_t>(cfg_.ssm_conv_dim() * cfg_.ssm_conv_kernel));
            L.dt_bias = f.floats(p + "ssm_dt.bias", static_cast<size_t>(H));
            L.ssm_a = f.floats(p + "ssm_a.weight", static_cast<size_t>(H));
            L.ssm_norm = f.floats(p + "ssm_norm.weight", static_cast<size_t>(VD));
        }
        else
        {
            L.wq = f.matrix(p + "attn_q.weight", cfg_.q_dim(), d);
            L.wk = f.matrix(p + "attn_k.weight", cfg_.kv_dim(), d);
            L.wv = f.matrix(p + "attn_v.weight", cfg_.v_dim(), d);
            L.wo = f.matrix(p + "attn_output.weight", d, cfg_.q_dim());
            L.index_q = f.matrix(p + "indexer.attn_q_b.weight", cfg_.index_heads * cfg_.index_dim, d);
            L.index_k = f.matrix(p + "indexer.attn_k.weight", cfg_.index_dim, d);
            L.index_proj = f.matrix(p + "indexer.proj.weight", cfg_.index_heads, d);
            L.index_q_norm = f.floats(p + "indexer.q_norm.weight", static_cast<size_t>(d));
            L.index_q_bias = f.floats(p + "indexer.q_norm.bias", static_cast<size_t>(d));
            L.index_k_norm = f.floats(p + "indexer.k_norm.weight", static_cast<size_t>(cfg_.index_dim));
            L.index_k_bias = f.floats(p + "indexer.k_norm.bias", static_cast<size_t>(cfg_.index_dim));
        }

        const bool moe = cfg_.moe_layer(li);
        const long df = cfg_.layer_ffn(li);
        if (!moe && df == 0) return;
        L.ffn_norm = f.floats(p + "ffn_norm.weight", static_cast<size_t>(d));
        L.stream_read[1] = f.floats(p + "hc_ffn_read.weight", R);
        L.stream_write[1] = f.floats(p + "hc_ffn_write.weight", R);
        L.stream_mix[1] = f.floats(p + "hc_ffn_mix.weight", R * R);
        if (!moe)
        {
            L.w_up = f.matrix(p + "ffn_up.weight", df, d);
            L.w_down = f.matrix(p + "ffn_down.weight", d, df);
            return;
        }
        const long E = cfg_.n_experts, dl = cfg_.moe_latent, de = cfg_.d_ffn_expert, ds = cfg_.d_ffn_shared;
        L.experts_read = f.floats(p + "hc_moe_read.weight", R);
        L.pre_experts_norm = f.floats(p + "ffn_pre_exp_norm.weight", static_cast<size_t>(d));
        L.router = f.matrix(p + "ffn_gate_inp.weight", E, d);
        L.expert_bias = f.floats(p + "exp_probs_b.bias", static_cast<size_t>(E));
        L.latent_down = f.matrix(p + "ffn_latent_down.weight", dl, d);
        L.latent_up = f.matrix(p + "ffn_latent_up.weight", d, dl);
        L.post_experts_norm = f.floats(p + "ffn_routed_norm.weight", static_cast<size_t>(dl));
        for (long e = 0; e < E; ++e)
        {
            L.e_up.push_back(f.expert_matrix(p + "ffn_up_exps.weight", de, dl, e, E));
            L.e_down.push_back(f.expert_matrix(p + "ffn_down_exps.weight", dl, de, e, E));
        }
        L.sh_up = f.matrix(p + "ffn_up_shexp.weight", ds, d);
        L.sh_down = f.matrix(p + "ffn_down_shexp.weight", d, ds);
    }

    // Les copies du courant résiduel

    void cpu_runtime::streams_read(const float* rows, long n, const std::vector<float>& weights,
        const std::vector<float>& norm, float* y)
    {
        const long d = cfg_.d_model, R = cfg_.hc_streams;
        for (long t = 0; t < n; ++t)
        {
            const float* x = rows + t * R * d;
            float* o = y + t * d;
            for (long i = 0; i < d; ++i) o[i] = weights[0] * x[i];
            for (long s = 1; s < R; ++s)
            {
                const float w = weights[static_cast<size_t>(s)];
                const float* c = x + s * d;
                for (long i = 0; i < d; ++i) o[i] += w * c[i];
            }
        }
        rms_norm_rows(y, norm.data(), y, n, d, static_cast<float>(cfg_.rms_eps));
    }

    void cpu_runtime::streams_write(const float* y, long T, const std::vector<float>& mix, const std::vector<float>& weights)
    {
        const long d = cfg_.d_model, R = cfg_.hc_streams;
        std::vector<float> before(static_cast<size_t>(R * d));
        for (long t = 0; t < T; ++t)
        {
            float* x = hx_.data() + t * R * d;
            const float* u = y + t * d;
            std::copy(x, x + R * d, before.data());
            for (long i = 0; i < R; ++i)
            {
                float* o = x + i * d;
                const float w = weights[static_cast<size_t>(i)];
                for (long e = 0; e < d; ++e) o[e] = w * u[e];
                for (long j = 0; j < R; ++j)
                {
                    const float m = mix[static_cast<size_t>(i * R + j)];
                    const float* c = before.data() + j * d;
                    for (long e = 0; e < d; ++e) o[e] += m * c[e];
                }
            }
        }
    }

    // Les couches linéaires (« Gated DeltaProduct »)

    void cpu_runtime::delta_product(const layer& L, long slot, const forward_batch& batch)
    {
        const long T = static_cast<long>(batch.tokens.size());
        const long d = cfg_.d_model;
        const long H = cfg_.ssm_v_heads, S = cfg_.ssm_head_dim, V = cfg_.ssm_value_head, N = cfg_.ssm_updates;
        const long C = cfg_.ssm_conv_dim(), VD = cfg_.ssm_value_dim();
        const long K = cfg_.ssm_conv_kernel, window = K - 1;
        const long QD = H * S, KD = N * H * S, UD = N * VD;
        const float eps = static_cast<float>(cfg_.rms_eps);
        const size_t offset = static_cast<size_t>(slot * cfg_.ssm_state_floats());
        const size_t memory = offset + static_cast<size_t>(cfg_.ssm_conv_state());

        // Requêtes, clés puis valeurs d'un token se suivent dans une ligne de mix_ : la convolution les lit ensemble.
        mix_.resize(static_cast<size_t>(T * C));
        z_.resize(static_cast<size_t>(T * std::max(KD, UD)));
        auto gather = [&](const weight_matrix& w, long width, long at) {
            product(w, xn_.data(), T, d, z_.data(), width);
            for (long t = 0; t < T; ++t)
                std::copy(z_.data() + t * width, z_.data() + (t + 1) * width, mix_.data() + t * C + at);
        };
        gather(L.wq, QD, 0);
        gather(L.wk, KD, QD);
        gather(L.wv, UD, QD + KD);
        product(L.w_z, xn_.data(), T, d, z_.data(), VD);
        alpha_.resize(static_cast<size_t>(T * H));
        beta_.resize(static_cast<size_t>(T * N * H));
        product(L.w_alpha, xn_.data(), T, d, alpha_.data(), H);
        product(L.w_beta, xn_.data(), T, d, beta_.data(), N * H);

        // Convolution causale de chaque canal, puis SiLU, comme dans linear_attention.
        pool_.parallel_for((C + 63) / 64, [&](long b, int) {
            for (long c = b * 64; c < std::min(C, b * 64 + 64); ++c)
            {
                const float* w = L.conv1d.data() + c * K;
                for (const auto& s : batch.segments)
                {
                    float* win = state_of(s.sequence) + offset + c * window;
                    for (long j = 0; j < s.count; ++j)
                    {
                        float* x = mix_.data() + (s.start + j) * C + c;
                        const float in = *x;
                        float sum = in * w[window];
                        for (long i = 0; i < window; ++i) sum += win[i] * w[i];
                        for (long i = 0; i + 1 < window; ++i) win[i] = win[i + 1];
                        win[window - 1] = in;
                        *x = sum * sigmoid_f(sum);
                        if (float* ck = token_checkpoint_[static_cast<size_t>(s.start + j)])
                            std::memcpy(ck + offset + c * window, win, sizeof(float) * static_cast<size_t>(window));
                    }
                }
            }
        });

        // Une tête a sa propre mémoire : V lignes de S clés.  Chaque token l'oublie un peu, puis la corrige N fois ;
        // chaque correction voit la précédente, et la requête lit la mémoire après la dernière.
        lin_out_.resize(static_cast<size_t>(T * VD));
        const float read_scale = 1.0f / std::sqrt(static_cast<float>(S));
        const float decay_min = static_cast<float>(cfg_.decay_min);
        const long n_segments = static_cast<long>(batch.segments.size());
        pool_.parallel_for(n_segments * H, [&](long job, int) {
            const auto& s = batch.segments[static_cast<size_t>(job / H)];
            const long h = job % H;
            const size_t at = memory + static_cast<size_t>(h * V * S);
            float* state = state_of(s.sequence) + at;
            auto unit = [&](float* x) {
                const float scale = 1.0f / std::sqrt(qk_dot_f32(x, x, S) + l2_eps);
                for (long i = 0; i < S; ++i) x[i] *= scale;
            };
            for (long j = 0; j < s.count; ++j)
            {
                const long t = s.start + j;
                float* row = mix_.data() + t * C;
                const float biased = alpha_[static_cast<size_t>(t * H + h)] + L.dt_bias[static_cast<size_t>(h)];
                float g = (biased > 20.0f ? biased : std::log1p(std::exp(biased))) * L.ssm_a[static_cast<size_t>(h)];
                if (decay_min < 0.0f) g = std::clamp(g, decay_min, 0.0f);
                const float decay = std::exp(g);
                for (long i = 0; i < V * S; ++i) state[i] *= decay;
                for (long n = 0; n < N; ++n)
                {
                    float* k = row + QD + (n * H + h) * S;
                    const float* v = row + QD + KD + (n * H + h) * V;
                    const float b = sigmoid_f(beta_[static_cast<size_t>((t * N + n) * H + h)]);
                    unit(k);
                    for (long r = 0; r < V; ++r)
                    {
                        float* line = state + r * S;
                        const float delta = (v[r] - qk_dot_f32(line, k, S)) * b;
                        for (long i = 0; i < S; ++i) line[i] += delta * k[i];
                    }
                }
                float* q = row + h * S;
                unit(q);
                // La lecture passe par sa porte, puis par la norme de la tête.
                float* o = lin_out_.data() + t * VD + h * V;
                const float* z = z_.data() + t * VD + h * V;
                for (long r = 0; r < V; ++r)
                    o[r] = qk_dot_f32(state + r * S, q, S) * read_scale * (z[r] * sigmoid_f(z[r]));
                rms_norm_rows(o, L.ssm_norm.data() + h * V, o, 1, V, eps);
                if (float* ck = token_checkpoint_[static_cast<size_t>(t)])
                    std::memcpy(ck + at, state, sizeof(float) * static_cast<size_t>(V * S));
            }
        });
        tmp_.resize(static_cast<size_t>(T * d));
        product(L.w_ssm_out, lin_out_.data(), T, VD, tmp_.data(), d);
    }

    // L'attention à une tête de clés et valeurs, et son index

    void cpu_runtime::single_key_attention(long li, const forward_batch& batch)
    {
        const layer& L = layers_[static_cast<size_t>(li)];
        const long T = static_cast<long>(batch.tokens.size());
        const long d = cfg_.d_model;
        const long hd = cfg_.head_dim, NH = cfg_.n_heads, qd = cfg_.q_dim(), kvd = cfg_.kv_dim();
        const long IH = cfg_.index_heads, ID = cfg_.index_dim;
        const float eps = static_cast<float>(cfg_.layer_norm_eps);
        const long a = kv_slot_[static_cast<size_t>(li)];

        q_.resize(static_cast<size_t>(T * qd));
        product(L.wq, xn_.data(), T, d, q_.data(), qd);
        k_.resize(static_cast<size_t>(T * kvd));
        product(L.wk, xn_.data(), T, d, k_.data(), kvd);
        v_.resize(static_cast<size_t>(T * kvd));
        product(L.wv, xn_.data(), T, d, v_.data(), kvd);
        store_keys_values(a, batch, li);

        // Chaque position laisse sa clé d'index, même quand personne ne la lit encore.
        index_k_.resize(static_cast<size_t>(T * ID));
        product(L.index_k, xn_.data(), T, d, index_k_.data(), ID);
        layer_norm_rows(index_k_.data(), L.index_k_norm.data(), L.index_k_bias.data(), index_k_.data(), T, ID, eps);
        for (const auto& s : batch.segments)
        {
            std::vector<float>& keys = index_groups_[static_cast<size_t>(s.sequence)][static_cast<size_t>(a)];
            if (static_cast<long>(keys.size()) != positions_[static_cast<size_t>(s.start)] * ID)
                throw std::logic_error("cpu_runtime: the keys of an indexer do not follow its sequence");
            keys.insert(keys.end(), index_k_.data() + s.start * ID, index_k_.data() + (s.start + s.count) * ID);
        }

        // Tant que tout tient dans index_budget, un token lit toutes les positions d'avant lui.
        ctx_.resize(static_cast<size_t>(T * qd));
        dense_batch_.tokens = batch.tokens;
        dense_batch_.segments.clear();
        sparse_tokens_.clear();
        for (const auto& s : batch.segments)
        {
            const long first = positions_[static_cast<size_t>(s.start)];
            const long n = std::clamp(cfg_.index_budget - first, 0L, s.count);
            for (long j = n; j < s.count; ++j) sparse_tokens_.push_back(s.start + j);
            if (n > 0) dense_batch_.segments.push_back({ s.sequence, s.start, n });
        }
        if (!dense_batch_.segments.empty()) attention(a, dense_batch_, positions_, li);
        if (!sparse_tokens_.empty())
        {
            // Les requêtes de l'index, et le poids que chaque token donne à chacune de ses têtes.
            index_x_.resize(static_cast<size_t>(T * d));
            layer_norm_rows(xn_.data(), L.index_q_norm.data(), L.index_q_bias.data(), index_x_.data(), T, d, eps);
            index_q_.resize(static_cast<size_t>(T * IH * ID));
            product(L.index_q, index_x_.data(), T, d, index_q_.data(), IH * ID);
            index_weights_.resize(static_cast<size_t>(T * IH));
            product(L.index_proj, xn_.data(), T, d, index_weights_.data(), IH);
            const float scale = 1.0f / std::sqrt(static_cast<float>(ID * IH));
            for (long i = 0; i < T * IH; ++i) index_weights_[static_cast<size_t>(i)] *= scale;
            sparse_attention(li, batch);
        }
        // Le cache 8 bits garde les valeurs tournées : la sortie de chaque tête l'est aussi.
        if (kv_.format() == kv_format::q8)
            pool_.parallel_for(T, [&](long t, int) {
                for (long h = 0; h < NH; ++h) qk_unrotate_row(ctx_.data() + t * qd + h * hd, hd);
            });
        tmp_.resize(static_cast<size_t>(T * d));
        product(L.wo, ctx_.data(), T, qd, tmp_.data(), d);
    }

    // Les blocs feed-forward

    void cpu_runtime::clamped_ffn(const weight_matrix& up, const weight_matrix& down, long T, long width)
    {
        const long d = cfg_.d_model;
        up_.resize(static_cast<size_t>(T * width));
        product(up, xn_.data(), T, d, up_.data(), width);
        pool_.parallel_for(T, [&](long t, int) { clamped_square(up_.data() + t * width, width); });
        tmp_.resize(static_cast<size_t>(T * d));
        product(down, up_.data(), T, width, tmp_.data(), d);
    }

    void cpu_runtime::latent_experts(const layer& L, long T)
    {
        const long d = cfg_.d_model, E = cfg_.n_experts, top = cfg_.n_experts_used;
        const long dl = cfg_.moe_latent, de = cfg_.d_ffn_expert;

        // Le choix des experts, et leurs entrées, viennent du courant tel qu'il était avant le mélange des tokens.
        router_logits_.resize(static_cast<size_t>(T * E));
        product(L.router, shortcut_.data(), T, d, router_logits_.data(), E);
        latent_.resize(static_cast<size_t>(T * dl));
        product(L.latent_down, shortcut_.data(), T, d, latent_.data(), dl);
        routed_.resize(static_cast<size_t>(E));
        for (auto& r : routed_) r.clear();
        router_probs_.resize(static_cast<size_t>(E));
        router_choice_.resize(static_cast<size_t>(E));
        router_order_.resize(static_cast<size_t>(E));
        for (long t = 0; t < T; ++t)
        {
            const float* row = router_logits_.data() + t * E;
            for (long e = 0; e < E; ++e)
            {
                const size_t i = static_cast<size_t>(e);
                router_probs_[i] = sigmoid_f(row[e]);
                router_choice_[i] = (cfg_.router_bias_on_logits ? row[e] : router_probs_[i]) + L.expert_bias[i];
                router_order_[i] = e;
            }
            std::partial_sort(router_order_.begin(), router_order_.begin() + top, router_order_.end(),
                [&](long a, long b) { return router_choice_[static_cast<size_t>(a)] > router_choice_[static_cast<size_t>(b)]; });
            float sum = 0.0f;
            for (long k = 0; k < top; ++k)
                sum += router_probs_[static_cast<size_t>(router_order_[static_cast<size_t>(k)])];
            // La somme est bornée comme dans llama.cpp (le plus petit float16 normal).
            const float scale = static_cast<float>(cfg_.experts_scale) / std::max(sum, 6.103515625e-5f);
            for (long k = 0; k < top; ++k)
            {
                const size_t e = static_cast<size_t>(router_order_[static_cast<size_t>(k)]);
                routed_[e].push_back(std::make_pair(t, router_probs_[e] * scale));
            }
        }

        mixed_.assign(static_cast<size_t>(T * dl), 0.0f);
        const qk_path path = T >= qk_float_product_tokens ? qk_path::floats : qk_path::integer;
        for (long e = 0; e < E; ++e)
        {
            const auto& list = routed_[static_cast<size_t>(e)];
            const long m = static_cast<long>(list.size());
            if (m == 0) continue;
            expert_x_.resize(static_cast<size_t>(m * dl));
            for (long i = 0; i < m; ++i)
                std::memcpy(expert_x_.data() + i * dl, latent_.data() + list[static_cast<size_t>(i)].first * dl,
                    sizeof(float) * static_cast<size_t>(dl));
            expert_up_.resize(static_cast<size_t>(m * de));
            product(L.e_up[static_cast<size_t>(e)], expert_x_.data(), m, dl, expert_up_.data(), de, path);
            clamped_square(expert_up_.data(), m * de);
            expert_y_.resize(static_cast<size_t>(m * dl));
            product(L.e_down[static_cast<size_t>(e)], expert_up_.data(), m, de, expert_y_.data(), dl, path);
            for (long i = 0; i < m; ++i)
            {
                const float w = list[static_cast<size_t>(i)].second;
                float* dst = mixed_.data() + list[static_cast<size_t>(i)].first * dl;
                const float* src = expert_y_.data() + i * dl;
                for (long j = 0; j < dl; ++j) dst[j] += w * src[j];
            }
        }
        rms_norm_rows(mixed_.data(), L.post_experts_norm.data(), mixed_.data(), T, dl, static_cast<float>(cfg_.rms_eps));
        expert_y_.resize(static_cast<size_t>(T * d));
        product(L.latent_up, mixed_.data(), T, dl, expert_y_.data(), d);

        // L'expert partagé lit, lui, le courant d'après le mélange des tokens.
        clamped_ffn(L.sh_up, L.sh_down, T, cfg_.d_ffn_shared);
        for (long i = 0; i < T * d; ++i) tmp_[static_cast<size_t>(i)] += expert_y_[static_cast<size_t>(i)];
    }

    // La passe

    void cpu_runtime::run_mistral5_layers(const forward_batch& batch)
    {
        const long T = static_cast<long>(batch.tokens.size());
        const long d = cfg_.d_model;
        const long S = cfg_.stream_width();
        for (const auto& s : batch.segments)
            cut_index_groups(s.sequence, sequences_[static_cast<size_t>(s.sequence)]->length);

        hx_.resize(static_cast<size_t>(T * S));
        for (long t = 0; t < T; ++t)
            for (long s = 0; s < cfg_.hc_streams; ++s)
                std::copy(x_.data() + t * d, x_.data() + (t + 1) * d, hx_.data() + t * S + s * d);

        xn_.resize(static_cast<size_t>(T * d));
        for (long li = 0; li < cfg_.n_layers; ++li)
        {
            const layer& L = layers_[static_cast<size_t>(li)];
            const bool moe = cfg_.moe_layer(li);
            // Les experts lisent le courant avant que le mélange des tokens n'y écrive.
            if (moe)
            {
                shortcut_.resize(static_cast<size_t>(T * d));
                streams_read(hx_.data(), T, L.experts_read, L.pre_experts_norm, shortcut_.data());
            }
            streams_read(hx_.data(), T, L.stream_read[0], L.attn_norm, xn_.data());
            if (cfg_.linear_layer(li)) delta_product(L, linear_slot_[static_cast<size_t>(li)], batch);
            else single_key_attention(li, batch);
            streams_write(tmp_.data(), T, L.stream_mix[0], L.stream_write[0]);

            const long df = cfg_.layer_ffn(li);
            if (!moe && df == 0) continue;
            streams_read(hx_.data(), T, L.stream_read[1], L.ffn_norm, xn_.data());
            if (moe) latent_experts(L, T);
            else clamped_ffn(L.w_up, L.w_down, T, df);
            streams_write(tmp_.data(), T, L.stream_mix[1], L.stream_write[1]);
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
        if (R > 0) streams_read(window_.data(), R, out_read_, output_norm_, hidden_out_.data());
    }

}
