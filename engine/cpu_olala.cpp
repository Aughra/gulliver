// Copyright (C) 2026  papy cyber
/*
    Olala 1.0 (architecture olala) sur le processeur.  Le modèle est décrit dans model_config.h ; le calcul suit celui
    de l'original (Cydral/Dlib-Transformer-extensions, 0e8edc1d) et le code PyTorch des auteurs du modèle.  Les blocs
    lisent le courant x_ sans le normaliser et écrivent leur sortie dans tmp_ ; turn_towards() incline ensuite x_ vers
    cette sortie, sans changer sa longueur.
*/
#include "cpu_runtime.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace gulliver
{

    namespace
    {
        constexpr double pi = 3.14159265358979323846;
        // Le plus grand angle dont un bloc incline le courant.
        constexpr double largest_turn = pi / 4.0;
        // L'oubli d'un canal n'est jamais nul.
        constexpr double least_decay = 1e-4;

        inline double sigmoid_d(double x) { return 1.0 / (1.0 + std::exp(-x)); }
        inline double softplus_d(double x) { return x > 20.0 ? x : std::log1p(std::exp(x)); }

        // Tourne les premières valeurs des deux moitiés de row, deux par deux ; les autres restent.
        void rotate_halves(float* row, const float* cosines, const float* sines, long n, long angles)
        {
            float* second = row + n / 2;
            for (long i = 0; i < angles; ++i)
            {
                const float a = row[i], b = second[i];
                row[i] = a * cosines[i] - b * sines[i];
                second[i] = a * sines[i] + b * cosines[i];
            }
        }

        // Les valeurs négatives s'éteignent, les autres sont mises au carré.
        void squared_relu(float* x, long n)
        {
            for (long i = 0; i < n; ++i) x[i] = x[i] > 0.0f ? x[i] * x[i] : 0.0f;
        }
    }

    // Chargement

    void cpu_runtime::load_olala_layer(const model_file& f, long li)
    {
        const std::string p = "blk." + std::to_string(li) + ".";
        layer& L = layers_[static_cast<size_t>(li)];
        const long d = cfg_.d_model;
        const char* const blocks[2] = { "mixer", "mlp" };
        for (int b = 0; b < 2; ++b)
        {
            const std::string name = p + "geo_" + blocks[b];
            L.turn_scale[b] = f.floats(name + "_scale", 1)[0];
            L.turn_bias[b] = f.floats(name + "_bias", 1)[0];
        }

        if (cfg_.linear_layer(li))
        {
            const long H = cfg_.ssm_v_heads, P = cfg_.ssm_head_dim, N = cfg_.ssm_state, R = cfg_.ssm_rank;
            const size_t pairs = static_cast<size_t>(H * R * N), channels = static_cast<size_t>(H * R * P);
            L.w_ssm_in = f.matrix(p + "ssm_in.weight", H * (2 * P + 3), d);
            L.w_ssm_dyn = f.matrix(p + "ssm_in_dyn.weight", 2 * R * N + cfg_.ssm_angles, d);
            L.w_ssm_out = f.matrix(p + "attn_output.weight", d, H * P);
            L.b_norm = f.floats(p + "ssm_b_norm.weight", static_cast<size_t>(N));
            L.c_norm = f.floats(p + "ssm_c_norm.weight", static_cast<size_t>(N));
            L.b_bias = f.floats(p + "ssm_b_bias", pairs);
            L.c_bias = f.floats(p + "ssm_c_bias", pairs);
            L.dt_bias = f.floats(p + "ssm_dt_bias", static_cast<size_t>(H));
            L.ssm_skip = f.floats(p + "ssm_d", static_cast<size_t>(H));
            L.mimo_x = f.floats(p + "ssm_mimo_x", channels);
            L.mimo_z = f.floats(p + "ssm_mimo_z", channels);
            L.mimo_o = f.floats(p + "ssm_mimo_o", channels);
        }
        else
        {
            const long hd = cfg_.head_dim, KV = cfg_.n_kv_heads, A = cfg_.tpa_rank;
            const long out = cfg_.signal_heads * hd;
            L.wq = f.matrix(p + "attn_q.weight", cfg_.q_dim(), d);
            L.wa_k = f.matrix(p + "attn_wa_k.weight", KV * A, d);
            L.wa_v = f.matrix(p + "attn_wa_v.weight", KV * A, d);
            L.wb_k = f.matrix(p + "attn_wb_k.weight", A * hd, d);
            L.wb_v = f.matrix(p + "attn_wb_v.weight", A * hd, d);
            L.shift_k = f.matrix(p + "attn_shift_k.weight", KV, d);
            L.shift_v = f.matrix(p + "attn_shift_v.weight", KV, d);
            L.w_noise = f.matrix(p + "attn_lambda.weight", KV, d);
            L.w_z = f.matrix(p + "attn_gate.weight", out, d);
            L.wo = f.matrix(p + "attn_output.weight", d, out);
            L.q_norm = f.floats(p + "attn_q_norm.weight", static_cast<size_t>(hd));
            L.k_norm = f.floats(p + "attn_k_norm.weight", static_cast<size_t>(hd));
            L.softmax_scaler = f.floats(p + "attn_softmax_scaler", static_cast<size_t>(cfg_.n_heads));
        }

        const long E = cfg_.n_experts, dl = cfg_.moe_latent, de = cfg_.d_ffn_expert, ds = cfg_.d_ffn_shared;
        L.router = f.matrix(p + "ffn_gate_inp.weight", E, d);
        L.expert_bias = f.floats(p + "exp_probs_b", static_cast<size_t>(E));
        L.latent_down = f.matrix(p + "ffn_latent_down.weight", dl, d);
        L.latent_up = f.matrix(p + "ffn_latent_up.weight", d, dl);
        for (long e = 0; e < E; ++e)
        {
            L.e_up.push_back(f.expert_matrix(p + "ffn_up_exps.weight", de, dl, e, E));
            L.e_down.push_back(f.expert_matrix(p + "ffn_down_exps.weight", dl, de, e, E));
        }
        L.sh_up = f.matrix(p + "ffn_up_shexp.weight", ds, d);
        L.sh_down = f.matrix(p + "ffn_down_shexp.weight", d, ds);
    }

    // Le courant résiduel

    void cpu_runtime::turn_towards(const float* g, float scale, float bias, long li, long T)
    {
        const long d = cfg_.d_model;
        auto turn = [&](long t, int) {
            float* x = x_.data() + t * d;
            const float* u = g + t * d;
            double xx = 0.0, xu = 0.0;
            for (long i = 0; i < d; ++i)
            {
                xx += static_cast<double>(x[i]) * x[i];
                xu += static_cast<double>(x[i]) * u[i];
            }
            // La part de u perpendiculaire à x donne la direction et l'angle ; l'autre est perdue.
            const double along = xu / std::max(xx, 1e-12);
            double tt = 0.0;
            for (long i = 0; i < d; ++i)
            {
                const double across = u[i] - along * x[i];
                tt += across * across;
            }
            const double norm = std::max(std::sqrt(tt), 1e-8), radius = std::max(std::sqrt(xx), 1e-6);
            double angle = std::min(norm / radius, largest_turn);
            angle = std::min((angle * scale + bias) / static_cast<double>(li + 1), largest_turn);
            const double keep = std::cos(angle), add = std::sin(angle) * radius / norm;
            for (long i = 0; i < d; ++i)
                x[i] = static_cast<float>(x[i] * keep + (u[i] - along * x[i]) * add);
        };
        if (T >= 16) pool_.parallel_for(T, turn);
        else
            for (long t = 0; t < T; ++t) turn(t, 0);
    }

    // Les couches Mamba-3

    void cpu_runtime::mamba3(const layer& L, long slot, const forward_batch& batch)
    {
        const long T = static_cast<long>(batch.tokens.size());
        const long d = cfg_.d_model;
        const long H = cfg_.ssm_v_heads, P = cfg_.ssm_head_dim, N = cfg_.ssm_state, R = cfg_.ssm_rank;
        const long S = cfg_.ssm_angles, inner = H * P;
        // Par tête : la porte z, l'entrée x, puis le pas de temps, l'oubli et la part du token d'avant.
        const long head_row = 2 * P + 3, in_width = H * head_row, dyn_width = 2 * R * N + S;
        const float eps = static_cast<float>(cfg_.rms_eps);

        mix_.resize(static_cast<size_t>(T * in_width));
        product(L.w_ssm_in, x_.data(), T, d, mix_.data(), in_width);
        z_.resize(static_cast<size_t>(T * dyn_width));
        product(L.w_ssm_dyn, x_.data(), T, d, z_.data(), dyn_width);
        pool_.parallel_for(T, [&](long t, int) {
            float* row = z_.data() + t * dyn_width;
            rms_norm_rows(row, L.b_norm.data(), row, R, N, eps);
            rms_norm_rows(row + R * N, L.c_norm.data(), row + R * N, R, N, eps);
            for (long i = 2 * R * N; i < dyn_width; ++i) row[i] = static_cast<float>(std::tanh(static_cast<double>(row[i])) * pi);
        });

        // Où commencent, dans l'état de la couche, les canaux, les écritures du token d'avant et ses entrées ; les
        // angles sont en tête.
        const size_t base = static_cast<size_t>(slot * cfg_.ssm_state_floats());
        const size_t channels_at = base + static_cast<size_t>(H * S);
        const size_t writes_at = channels_at + static_cast<size_t>(H * P * N);
        const size_t inputs_at = writes_at + static_cast<size_t>(H * R * N);

        ctx_.resize(static_cast<size_t>(T * inner));
        const long n_segments = static_cast<long>(batch.segments.size());
        pool_.parallel_for(n_segments * H, [&](long job, int) {
            const auto& s = batch.segments[static_cast<size_t>(job / H)];
            const long h = job % H;
            float* const state = state_of(s.sequence);
            const size_t angle_at = base + static_cast<size_t>(h * S);
            const size_t channel_at = channels_at + static_cast<size_t>(h * P * N);
            const size_t write_at = writes_at + static_cast<size_t>(h * R * N);
            const size_t input_at = inputs_at + static_cast<size_t>(h * P);
            float* const angle = state + angle_at;
            float* const channels = state + channel_at;
            float* const k_before = state + write_at;
            float* const x_before = state + input_at;
            const float* const mx = L.mimo_x.data() + h * R * P;
            const float* const mz = L.mimo_z.data() + h * R * P;
            const float* const mo = L.mimo_o.data() + h * R * P;
            const float* const write_bias = L.b_bias.data() + h * R * N;
            const float* const read_bias = L.c_bias.data() + h * R * N;
            const float skip = L.ssm_skip[static_cast<size_t>(h)];
            std::vector<float> scratch(static_cast<size_t>(2 * S + 2 * R * N + 2 * R * P + 2 * R));
            float* const cosines = scratch.data();
            float* const sines = cosines + S;
            float* const k = sines + S;
            float* const q = k + R * N;
            float* const o = q + R * N;
            float* const gate = o + R * P;
            float* const now = gate + R * P;
            float* const before = now + R;

            for (long j = 0; j < s.count; ++j)
            {
                const long t = s.start + j;
                const float* z = mix_.data() + t * in_width + h * head_row;
                const float* x = z + P;
                const float* dyn = z_.data() + t * dyn_width;
                const double step = softplus_d(static_cast<double>(x[P]) + L.dt_bias[static_cast<size_t>(h)]);
                const double decay = std::min(-softplus_d(x[P + 1]), -least_decay);
                const double trapezoid = sigmoid_d(x[P + 2]);
                const double kept = std::exp(decay * step);
                const float alpha = static_cast<float>(kept);
                const float beta = static_cast<float>((1.0 - trapezoid) * step * kept);
                const float gamma = static_cast<float>(trapezoid * step);

                for (long i = 0; i < S; ++i)
                {
                    double sum = static_cast<double>(angle[i]) + static_cast<double>(dyn[2 * R * N + i]) * step;
                    sum -= 2.0 * pi * std::floor((sum + pi) / (2.0 * pi));
                    angle[i] = static_cast<float>(sum);
                    cosines[i] = std::cos(angle[i]);
                    sines[i] = std::sin(angle[i]);
                }
                for (long i = 0; i < R * N; ++i)
                {
                    k[i] = dyn[i] + write_bias[i];
                    q[i] = dyn[R * N + i] + read_bias[i];
                }
                for (long r = 0; r < R; ++r)
                {
                    rotate_halves(k + r * N, cosines, sines, N, S);
                    rotate_halves(q + r * N, cosines, sines, N, S);
                }

                for (long p = 0; p < P; ++p)
                {
                    float* c = channels + p * N;
                    qk_scale(c, alpha, N);
                    for (long r = 0; r < R; ++r)
                    {
                        const float m = mx[r * P + p];
                        now[r] = gamma * x[p] * m;
                        before[r] = beta * x_before[p] * m;
                    }
                    for (long r = 0; r < R; ++r)
                    {
                        const float* old_k = k_before + r * N;
                        const float* new_k = k + r * N;
                        const float b = before[r], n = now[r];
                        for (long i = 0; i < N; ++i) c[i] += b * old_k[i] + n * new_k[i];
                    }
                    for (long r = 0; r < R; ++r)
                    {
                        const long at = r * P + p;
                        o[at] = qk_dot_f32(c, q + r * N, N) + skip * x[p] * mx[at];
                        gate[at] = z[p] * mz[at];
                    }
                }
                qk_silu_mul(gate, o, R * P);
                float* out = ctx_.data() + t * inner + h * P;
                for (long p = 0; p < P; ++p)
                {
                    float sum = 0.0f;
                    for (long r = 0; r < R; ++r) sum += gate[r * P + p] * mo[r * P + p];
                    out[p] = sum;
                }
                std::copy(k, k + R * N, k_before);
                std::copy(x, x + P, x_before);

                if (float* ck = token_checkpoint_[static_cast<size_t>(t)])
                {
                    std::copy(angle, angle + S, ck + angle_at);
                    std::copy(channels, channels + P * N, ck + channel_at);
                    std::copy(k_before, k_before + R * N, ck + write_at);
                    std::copy(x_before, x_before + P, ck + input_at);
                }
            }
        });
        tmp_.resize(static_cast<size_t>(T * d));
        product(L.w_ssm_out, ctx_.data(), T, inner, tmp_.data(), d);
    }

    // L'attention

    void cpu_runtime::differential_attention(long li, const forward_batch& batch)
    {
        const layer& L = layers_[static_cast<size_t>(li)];
        const long T = static_cast<long>(batch.tokens.size());
        const long d = cfg_.d_model;
        const long hd = cfg_.head_dim, NH = cfg_.n_heads, KV = cfg_.n_kv_heads, A = cfg_.tpa_rank;
        const long qd = cfg_.q_dim(), kvd = cfg_.kv_dim();
        const float eps = static_cast<float>(cfg_.rms_eps);
        const long slot = kv_slot_[static_cast<size_t>(li)];

        q_.resize(static_cast<size_t>(T * qd));
        product(L.wq, x_.data(), T, d, q_.data(), qd);

        // Clés et valeurs : chaque tête pèse les tpa_rank mêmes vecteurs à sa façon, puis prend une part de celles
        // du token d'avant.
        alpha_.resize(static_cast<size_t>(T * KV * A));
        beta_.resize(static_cast<size_t>(T * A * hd));
        z_.resize(static_cast<size_t>(T * KV));
        const size_t tail_at = index_tail_offset(slot);
        auto rows_of = [&](const weight_matrix& wa, const weight_matrix& wb, const weight_matrix& shift,
                           auto& rows, size_t kept_at) {
            product(wa, x_.data(), T, d, alpha_.data(), KV * A);
            product(wb, x_.data(), T, d, beta_.data(), A * hd);
            product(shift, x_.data(), T, d, z_.data(), KV);
            rows.assign(static_cast<size_t>(T * kvd), 0.0f);
            const float share = 1.0f / static_cast<float>(A);
            pool_.parallel_for(T, [&](long t, int) {
                for (long h = 0; h < KV; ++h)
                {
                    float* row = rows.data() + t * kvd + h * hd;
                    for (long r = 0; r < A; ++r)
                    {
                        const float a = alpha_[static_cast<size_t>((t * KV + h) * A + r)] * share;
                        const float* b = beta_.data() + (t * A + r) * hd;
                        for (long e = 0; e < hd; ++e) row[e] += a * b[e];
                    }
                }
            });
            for (const auto& s : batch.segments)
            {
                float* kept = state_of(s.sequence) + kept_at;
                const float* last = rows.data() + (s.start + s.count - 1) * kvd;
                const std::vector<float> next(last, last + kvd);
                // Du dernier token au premier : la ligne d'avant n'est pas encore décalée quand on la lit.
                for (long t = s.start + s.count - 1; t >= s.start; --t)
                {
                    float* row = rows.data() + t * kvd;
                    if (float* ck = token_checkpoint_[static_cast<size_t>(t)]) std::copy(row, row + kvd, ck + kept_at);
                    if (positions_[static_cast<size_t>(t)] == 0) continue;
                    const float* previous = t > s.start ? row - kvd : kept;
                    for (long h = 0; h < KV; ++h)
                    {
                        const float a = static_cast<float>(sigmoid_d(z_[static_cast<size_t>(t * KV + h)]));
                        for (long e = h * hd; e < (h + 1) * hd; ++e) row[e] = a * previous[e] + (1.0f - a) * row[e];
                    }
                }
                std::copy(next.begin(), next.end(), kept);
            }
        };
        rows_of(L.wa_k, L.wb_k, L.shift_k, k_, tail_at);
        rows_of(L.wa_v, L.wb_v, L.shift_v, v_, tail_at + static_cast<size_t>(kvd));

        // Les scores s'échauffent avec le nombre de positions lues.
        pool_.parallel_for(T, [&](long t, int) {
            float* q = q_.data() + t * qd;
            rms_norm_rows(q, L.q_norm.data(), q, NH, hd, eps);
            rms_norm_rows(k_.data() + t * kvd, L.k_norm.data(), k_.data() + t * kvd, KV, hd, eps);
            const long seen = std::min(positions_[static_cast<size_t>(t)] + 1, cfg_.attention_window);
            const float heat = static_cast<float>(std::log(static_cast<double>(seen)));
            for (long h = 0; h < NH; ++h) qk_scale(q + h * hd, L.softmax_scaler[static_cast<size_t>(h)] * heat, hd);
        });
        store_keys_values(slot, batch, li);
        ctx_.resize(static_cast<size_t>(T * qd));
        attention(slot, batch, positions_, li);

        // La dernière tête de chaque groupe porte le bruit, retranché des autres ; puis vient la porte de sortie.
        const long group = NH / KV, useful = group - 1, width = KV * useful * hd;
        const bool turned = kv_.format() == kv_format::q8;
        product(L.w_noise, x_.data(), T, d, z_.data(), KV);
        gate_.resize(static_cast<size_t>(T * width));
        product(L.w_z, x_.data(), T, d, gate_.data(), width);
        up_.resize(static_cast<size_t>(T * width));
        const float gate_bias = static_cast<float>(cfg_.gate_bias);
        pool_.parallel_for(T, [&](long t, int) {
            // Le cache 8 bits garde les valeurs tournées : la sortie de chaque tête l'est aussi.
            if (turned)
                for (long h = 0; h < NH; ++h) qk_unrotate_row(ctx_.data() + t * qd + h * hd, hd);
            float* up = up_.data() + t * width;
            for (long g = 0; g < KV; ++g)
            {
                const float* heads = ctx_.data() + t * qd + g * group * hd;
                const float* noise = heads + useful * hd;
                const float share = static_cast<float>(sigmoid_d(z_[static_cast<size_t>(t * KV + g)]));
                for (long i = 0; i < useful; ++i)
                    for (long e = 0; e < hd; ++e)
                        up[(g * useful + i) * hd + e] = heads[i * hd + e] - share * noise[e];
            }
            float* gate = gate_.data() + t * width;
            for (long e = 0; e < width; ++e) gate[e] += gate_bias;
            qk_silu_mul(gate, up, width);
        });
        tmp_.resize(static_cast<size_t>(T * d));
        product(L.wo, gate_.data(), T, width, tmp_.data(), d);
    }

    // Les experts

    void cpu_runtime::olala_experts(const layer& L, long T)
    {
        const long d = cfg_.d_model, E = cfg_.n_experts, top = cfg_.n_experts_used;
        const long dl = cfg_.moe_latent, de = cfg_.d_ffn_expert, ds = cfg_.d_ffn_shared;

        router_logits_.resize(static_cast<size_t>(T * E));
        product(L.router, x_.data(), T, d, router_logits_.data(), E);
        latent_.resize(static_cast<size_t>(T * dl));
        product(L.latent_down, x_.data(), T, d, latent_.data(), dl);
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
                router_probs_[i] = static_cast<float>(sigmoid_d(row[e]));
                router_choice_[i] = router_probs_[i] + L.expert_bias[i];
                router_order_[i] = e;
            }
            // À égalité, l'expert de plus petit rang passe devant.
            std::partial_sort(router_order_.begin(), router_order_.begin() + top, router_order_.end(), [&](long a, long b) {
                const float ca = router_choice_[static_cast<size_t>(a)], cb = router_choice_[static_cast<size_t>(b)];
                return ca != cb ? ca > cb : a < b;
            });
            float sum = 0.0f;
            for (long k = 0; k < top; ++k)
                sum += router_probs_[static_cast<size_t>(router_order_[static_cast<size_t>(k)])];
            const float share = top > 1 ? 1.0f / (sum + 1e-20f) : 1.0f;
            const float scale = static_cast<float>(cfg_.experts_scale) * share;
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
            {
                const float* row = latent_.data() + list[static_cast<size_t>(i)].first * dl;
                std::copy(row, row + dl, expert_x_.data() + i * dl);
            }
            expert_up_.resize(static_cast<size_t>(m * de));
            product(L.e_up[static_cast<size_t>(e)], expert_x_.data(), m, dl, expert_up_.data(), de, path);
            squared_relu(expert_up_.data(), m * de);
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
        expert_y_.resize(static_cast<size_t>(T * d));
        product(L.latent_up, mixed_.data(), T, dl, expert_y_.data(), d);

        // L'expert partagé, que lisent tous les tokens.
        up_.resize(static_cast<size_t>(T * ds));
        product(L.sh_up, x_.data(), T, d, up_.data(), ds);
        pool_.parallel_for(T, [&](long t, int) { squared_relu(up_.data() + t * ds, ds); });
        tmp_.resize(static_cast<size_t>(T * d));
        product(L.sh_down, up_.data(), T, ds, tmp_.data(), d);
        for (long i = 0; i < T * d; ++i) tmp_[static_cast<size_t>(i)] += expert_y_[static_cast<size_t>(i)];
    }

    // La passe

    void cpu_runtime::run_olala_layers(const forward_batch& batch)
    {
        const long T = static_cast<long>(batch.tokens.size());
        const long d = cfg_.d_model;
        // Le courant part de longueur 1, et la garde.
        for (long t = 0; t < T; ++t)
        {
            float* x = x_.data() + t * d;
            double squares = 0.0;
            for (long i = 0; i < d; ++i) squares += static_cast<double>(x[i]) * x[i];
            qk_scale(x, static_cast<float>(1.0 / std::max(std::sqrt(squares), 1e-12)), d);
        }

        for (long li = 0; li < cfg_.n_layers; ++li)
        {
            const layer& L = layers_[static_cast<size_t>(li)];
            if (cfg_.linear_layer(li)) mamba3(L, linear_slot_[static_cast<size_t>(li)], batch);
            else differential_attention(li, batch);
            turn_towards(tmp_.data(), L.turn_scale[0], L.turn_bias[0], li, T);
            olala_experts(L, T);
            turn_towards(tmp_.data(), L.turn_scale[1], L.turn_bias[1], li, T);
        }

        // Aucune norme avant la sortie : les états cachés sont les lignes demandées telles quelles.
        const long R = static_cast<long>(batch.logit_rows.size());
        hidden_out_.resize(static_cast<size_t>(R * d));
        for (long r = 0; r < R; ++r)
        {
            const float* x = x_.data() + batch.logit_rows[static_cast<size_t>(r)] * d;
            std::copy(x, x + d, hidden_out_.data() + r * d);
        }
    }

}
