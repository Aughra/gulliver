// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.
#ifndef PSD_PII_SPAN_NETWORK_H_
#define PSD_PII_SPAN_NETWORK_H_

/*
    Le réseau du modèle des passages (phase 2 de la fusion, étape 2.6), calculé sans dlib/dnn : le petit transformer
    que dlib/privacy/pii_span_model.h définit (pii_span_model<D, L, H>), lu tel que dlib l'a écrit, et calculé avec
    les mêmes opérations dans le même ordre que le code processeur de dlib, pour donner les mêmes logits au bit près :

        octets -> embeddings (260 x D)
        L fois : x -> x + attention(rms_norm(x))          attention bidirectionnelle, H têtes, RoPE
                 x -> x + swiglu(rms_norm(x))             largeur cachée D * 8 / 3
        rms_norm, puis linéaire vers les 15 classes

    Les opérations et l'ordre de dlib (dlib/cuda/cpu_dlib.cpp, dlib/matrix/matrix_default_mul.h,
    dlib/dnn/transformer.h, gqa_attention_::forward_full) :

      - un produit de matrices somme ses termes dans l'ordre de l'indice commun, en partant de zéro, chacun par une
        multiplication-addition fusionnée (std::fma : c'est ce que donne le produit de dlib, vérifié contre
        tt::gemm) ; un produit par un scalaire alpha différent de 1 est fait après la somme, case par case ;
      - rms_norm : somme des carrés en simple précision, chaque carré arrondi avant d'être ajouté (pas de fusion
        dans cpu::rms_normalize : vérifié contre la couche de dlib), 1 / sqrt(somme / n + eps), puis
        x * inverse * gamma ;
      - attention : Q, K, V par trois produits, rotation RoPE sur les paires voisines (x0 c - x1 s, x0 s + x1 c, le
        premier produit fusionné), scores Q K^T (attention_scores : leur ordre dépend de la taille) puis multipliés
        par 1 / sqrt(dimension d'une tête), softmax par ligne (maximum, exp(x - max), somme, division), produit par
        V, têtes réunies, produit par W_O ;
      - SiLU : x * (1 / (1 + exp(-x))) en simple précision ; les additions et multiplications case par case.

    Seule la forme que le moteur emploie est lue : attention sans normalisation de Q et K, sans biais, sans porte de
    sortie, sans fenêtre glissante ni température, RoPE sans YaRN, adaptateurs LoRA de rang nul.  Tout autre
    réglage est refusé (serialization_error), plutôt que calculé autrement que dlib.
*/

#include <cmath>
#include <cstdint>
#include <cstring>
#include <functional>
#include <istream>
#include <string>
#include <vector>

#include "../base/serialisation.h"

// Aucune multiplication-addition fusionnée implicite dans ce fichier, quel que soit le réglage du compilateur : les
// seules sont les std::fma du produit de matrices, là où dlib en fait ; une de plus ou de moins changerait des bits.
// Le réglage d'avant revient à la fin du fichier.
#pragma float_control(push)
#pragma clang fp contract(off)

namespace psd
{
    namespace span_network
    {

        struct linear_layer
        {
            long in = 0, out = 0;
            std::vector<float> w;   // in x out, ligne après ligne
            std::vector<float> b;   // out, vide sans biais
        };

        struct rms_norm_layer
        {
            std::vector<float> gamma;
            float eps = 0;
        };

        struct attention_layer
        {
            long heads = 0, head_dim = 0;
            std::vector<float> wq, wk, wv, wo;   // D x (heads * head_dim), sauf wo : (heads * head_dim) x D
            float theta_base = 10000, position_scale = 1;
            long rotary_dims = 0;
        };

        struct block
        {
            rms_norm_layer attention_norm;
            attention_layer attention;
            rms_norm_layer ffn_norm;
            linear_layer gate, up, down;
        };

        struct network
        {
            long vocabulary = 0, dim = 0;
            std::vector<float> embeddings;   // vocabulary x dim
            std::vector<block> blocks;
            rms_norm_layer final_norm;
            linear_layer output;
        };

        // ------------------------------------------------------------------------------------
        // La lecture du réseau écrit par dlib (dlib/dnn/core.h, layers.h, transformer.h, loss.h, input.h).

        namespace read
        {
            inline long integer(std::istream& in)
            {
                long long v = 0;
                serialisation::read_signed(in, v, "integer");
                return static_cast<long>(v);
            }

            inline float real(std::istream& in)
            {
                double v = 0;
                serialisation::read_floating_point(in, v);
                return static_cast<float>(v);
            }

            inline double real_double(std::istream& in)
            {
                double v = 0;
                serialisation::read_floating_point(in, v);
                return v;
            }

            inline bool flag(std::istream& in)
            {
                bool v = false;
                serialisation::deserialize(v, in);
                return v;
            }

            inline void expect(std::istream& in, const char* name)
            {
                std::string s;
                serialisation::deserialize(s, in);
                if (s != name)
                    throw serialization_error(std::string("pii_span_network: expected '") + name + "', found '" + s + "'.");
            }

            inline std::string word(std::istream& in)
            {
                std::string s;
                serialisation::deserialize(s, in);
                return s;
            }

            // Un resizable_tensor : version 2, quatre dimensions, puis des flottants de 4 octets, petit-boutistes.
            inline std::vector<float> tensor(std::istream& in, long long dims[4] = nullptr)
            {
                if (integer(in) != 2)
                    throw serialization_error("Unexpected version found while deserializing dlib::resizable_tensor.");
                long long d[4];
                for (long long& x : d) serialisation::read_signed(in, x, "long long");
                if (dims) for (int i = 0; i < 4; ++i) dims[i] = d[i];
                const long long count = d[0] * d[1] * d[2] * d[3];
                if (d[0] < 0 || d[1] < 0 || d[2] < 0 || d[3] < 0 || count > (1LL << 31))
                    throw serialization_error("pii_span_network: invalid tensor size.");
                std::vector<float> v(static_cast<std::size_t>(count));
                if (count > 0 &&
                    in.rdbuf()->sgetn(reinterpret_cast<char*>(v.data()), count * 4) != static_cast<std::streamsize>(count * 4))
                {
                    in.setstate(std::ios::badbit);
                    throw serialization_error("Error reading data while deserializing dlib::resizable_tensor.");
                }
                return v;   // les Mac sont petit-boutistes, comme le format
            }

            // Un alias_tensor : version 1, quatre dimensions.
            inline void alias(std::istream& in, long long dims[4])
            {
                if (integer(in) != 1)
                    throw serialization_error("Unexpected version found while deserializing dlib::alias_tensor.");
                for (int i = 0; i < 4; ++i) serialisation::read_signed(in, dims[i], "long long");
            }

            // L'adaptateur LoRA d'une projection : seul le rang nul (pas d'adaptateur) est accepté.
            inline void no_adapter(std::istream& in)
            {
                expect(in, "low_rank_adapter_");
                integer(in);                // dimension d'entrée
                integer(in);                // dimension de sortie
                const long rank = integer(in);
                integer(in);                // méthode
                real_double(in);            // alpha
                if (rank != 0) throw serialization_error("pii_span_network: LoRA adapters are not supported.");
            }

            // add_layer : version, sous-réseau, couche, trois drapeaux, x_grad, cached_output, params_grad.
            inline void add_layer(std::istream& in, const std::function<void()>& sub, const std::function<void()>& details)
            {
                const long version = integer(in);
                if (version < 1 || version > 2)
                    throw serialization_error("Unexpected version found while deserializing dlib::add_layer.");
                sub();
                details();
                flag(in);
                flag(in);
                flag(in);
                tensor(in);
                tensor(in);
                if (version == 2) tensor(in);
            }

            // add_layer posée sur la couche d'entrée : version, entrée, couche, trois drapeaux, x_grad,
            // cached_output, grad_final, facteur d'expansion.
            inline void input_layer(std::istream& in, const std::function<void()>& details)
            {
                const long version = integer(in);
                if (version < 2 || version > 3)
                    throw serialization_error("Unexpected version found while deserializing dlib::add_layer.");
                expect(in, "input<matrix>");
                details();
                flag(in);
                flag(in);
                flag(in);
                tensor(in);
                tensor(in);
                tensor(in);
                if (version >= 3) integer(in);
            }

            // add_tag_layer et add_skip_layer posées sur une couche : version 1, sous-réseau.
            inline void wrapper(std::istream& in, const std::function<void()>& sub, const char* what)
            {
                if (integer(in) != 1)
                    throw serialization_error(std::string("Unexpected version found while deserializing dlib::") + what + ".");
                sub();
            }

            inline linear_layer linear(std::istream& in, long expected_out)
            {
                expect(in, "linear_");
                linear_layer l;
                l.out = integer(in);
                l.in = integer(in);
                const std::vector<float> params = tensor(in);
                long long wd[4], bd[4];
                alias(in, wd);
                alias(in, bd);
                const long bias_mode = integer(in);
                real_double(in);            // learning_rate_multiplier
                no_adapter(in);
                const std::size_t nw = static_cast<std::size_t>(l.in) * static_cast<std::size_t>(l.out);
                const bool has_bias = bias_mode == 0;
                if (l.out != expected_out || params.size() != nw + (has_bias ? static_cast<std::size_t>(l.out) : 0))
                    throw serialization_error("pii_span_network: unexpected linear layer.");
                l.w.assign(params.begin(), params.begin() + static_cast<long>(nw));
                if (has_bias) l.b.assign(params.begin() + static_cast<long>(nw), params.end());
                return l;
            }

            inline rms_norm_layer rms_norm(std::istream& in, long dim)
            {
                expect(in, "rms_norm_");
                rms_norm_layer r;
                r.gamma = tensor(in);
                long long gd[4];
                alias(in, gd);
                for (int i = 0; i < 4; ++i) real_double(in);   // multiplicateurs d'apprentissage
                r.eps = static_cast<float>(real_double(in));
                const bool axis_is_nc = flag(in);
                if (!axis_is_nc || static_cast<long>(r.gamma.size()) != dim)
                    throw serialization_error("pii_span_network: unexpected rms_norm layer.");
                return r;
            }

            inline attention_layer attention(std::istream& in, long dim, long heads)
            {
                const std::string version = word(in);
                if (version != "gqa_attention_" && version != "gqa_attention_2")
                    throw serialization_error("pii_span_network: expected an attention layer, found '" + version + "'.");
                attention_layer a;
                const long d = integer(in), h = integer(in), kvh = integer(in), hd = integer(in);
                if (d != dim || h != heads || kvh != heads || hd != dim / heads)
                    throw serialization_error("pii_span_network: unexpected attention dimensions.");
                a.heads = h;
                a.head_dim = hd;
                const bool qk_norm = flag(in), causal = flag(in);
                const std::vector<float> params = tensor(in);
                real_double(in);            // learning_rate_multiplier
                real_double(in);            // weight_decay_multiplier
                const bool qkv_bias = flag(in);
                no_adapter(in);
                no_adapter(in);
                for (int k = 0; k < 2; ++k)
                {
                    expect(in, "layer_helper_v1");
                    const std::string rope = word(in);
                    if (rope != "rotary_positional_embedding_" && rope != "rotary_positional_embedding_2" &&
                        rope != "rotary_positional_embedding_3" && rope != "rotary_positional_embedding_4")
                        throw serialization_error("pii_span_network: unexpected rotary embedding '" + rope + "'.");
                    const float theta = real(in);
                    float scale = 1;
                    long rotary = 0;
                    if (rope != "rotary_positional_embedding_") scale = real(in);
                    if (rope == "rotary_positional_embedding_3" || rope == "rotary_positional_embedding_4")
                        rotary = integer(in);
                    if (rope == "rotary_positional_embedding_4")
                        throw serialization_error("pii_span_network: YaRN is not supported.");
                    tensor(in);             // table des cosinus, recalculée au premier passage
                    tensor(in);             // table des sinus
                    real(in);               // yarn.alpha
                    real(in);               // yarn.beta
                    integer(in);            // yarn.original_len
                    if (flag(in)) throw serialization_error("pii_span_network: YaRN is not supported.");
                    if (k == 0)
                    {
                        a.theta_base = theta;
                        a.position_scale = scale;
                        a.rotary_dims = rotary;
                    }
                    else if (theta != a.theta_base || scale != a.position_scale || rotary != a.rotary_dims)
                        throw serialization_error("pii_span_network: Q and K rotate differently.");
                }
                expect(in, "layer_helper_v1");
                expect(in, "tril_");
                integer(in);                // diag
                real(in);                   // diag_value
                real_double(in);            // qk_norm_eps
                long sliding = 0, temperature_length = 0;
                bool gate = false;
                float temperature = 0;
                if (version == "gqa_attention_2")
                {
                    sliding = integer(in);
                    gate = flag(in);
                    temperature = real(in);
                    temperature_length = integer(in);
                }
                (void)temperature_length;
                if (qk_norm || causal || qkv_bias || gate || sliding != 0 || temperature != 0)
                    throw serialization_error("pii_span_network: unsupported attention settings.");
                const std::size_t p = static_cast<std::size_t>(dim) * static_cast<std::size_t>(h * hd);
                if (params.size() != 4 * p) throw serialization_error("pii_span_network: unexpected attention parameters.");
                a.wq.assign(params.begin(), params.begin() + static_cast<long>(p));
                a.wk.assign(params.begin() + static_cast<long>(p), params.begin() + static_cast<long>(2 * p));
                a.wv.assign(params.begin() + static_cast<long>(2 * p), params.begin() + static_cast<long>(3 * p));
                a.wo.assign(params.begin() + static_cast<long>(3 * p), params.end());
                return a;
            }
        }

        /*
            Le réseau net_type de pii_span_model<D, L, H>, de la perte jusqu'à l'entrée :
                loss_cross_entropy_per_token<linear<15, rms_norm<
                    transformer_stack<L, D, H, H, embeddings<260, D, input<matrix<int,0,1>>>, false, 8, 3, linear,
                                      D / H, false, false>>>>
            avec, pour chaque bloc posé sur SUB :
                add_prev5<swiglu<D, 8, 3, rms_norm<tag5<add_prev1<gqa_attention<rms_norm<tag1<SUB>>>>>>>>
                swiglu<S> = linear<D, mult_fprev1<linear<D*8/3, fskip0<ftag1<silu<linear<D*8/3, ftag0<S>>>>>>>>
            Chaque couche s'écrit avant son propre réglage, après celui de ce qu'elle contient : les réglages se lisent
            donc de l'entrée vers la sortie.
        */
        inline network parse(std::istream& in, long dim, long layers, long heads, long classes, long vocabulary)
        {
            network net;
            net.dim = dim;
            const long hidden = dim * 8 / 3;
            if (read::integer(in) != 1)
                throw serialization_error("Unexpected version found while deserializing dlib::add_loss_layer.");
            read::expect(in, "loss_cross_entropy_per_token_");
            read::integer(in);              // ignore_index
            read::real_double(in);          // label_smoothing
            const long ignored = read::integer(in);
            if (ignored < 0 || ignored > 1000000) throw serialization_error("pii_span_network: invalid loss.");
            for (long i = 0; i < ignored; ++i) read::integer(in);
            read::integer(in);              // pad_index
            read::real_double(in);          // z_loss_weight

            std::function<void(long)> stack = [&](long remaining) {
                if (remaining == 0)
                {
                    // tag10<embeddings<input>>
                    read::wrapper(in, [&] {
                        read::input_layer(in, [&] {
                            read::expect(in, "embeddings_");
                            long long d[4];
                            net.embeddings = read::tensor(in, d);
                            const long n = read::integer(in), e = read::integer(in);
                            read::real_double(in);
                            read::flag(in);
                            if (n != vocabulary || e != dim || d[0] != vocabulary || d[1] != dim)
                                throw serialization_error("pii_span_network: unexpected embeddings.");
                            net.vocabulary = n;
                        });
                    }, "add_tag_layer");
                    return;
                }
                // Le bloc le plus proche de l'entrée (remaining == 1) est lu le premier : il porte l'indice 0.
                const std::size_t index = static_cast<std::size_t>(remaining - 1);
                // add_prev5
                read::add_layer(in, [&] {
                    // swiglu : linear (descente)
                    read::add_layer(in, [&] {
                        // mult_fprev1
                        read::add_layer(in, [&] {
                            // linear (montée)
                            read::add_layer(in, [&] {
                                // fskip0 < ftag1 < silu < linear (porte) < ftag0 < rms_norm < tag5 < add_prev1 ...
                                read::wrapper(in, [&] {
                                    read::wrapper(in, [&] {
                                        read::add_layer(in, [&] {
                                            read::add_layer(in, [&] {
                                                read::wrapper(in, [&] {
                                                    read::add_layer(in, [&] {
                                                        read::wrapper(in, [&] {
                                                            // add_prev1
                                                            read::add_layer(in, [&] {
                                                                // gqa_attention
                                                                read::add_layer(in, [&] {
                                                                    // rms_norm < tag1 < SUB >
                                                                    read::add_layer(in, [&] {
                                                                        read::wrapper(in, [&] { stack(remaining - 1); }, "add_tag_layer");
                                                                    }, [&] {
                                                                        if (net.blocks.size() != index) throw serialization_error("pii_span_network: blocks out of order.");
                                                                        net.blocks.emplace_back();
                                                                        net.blocks.back().attention_norm = read::rms_norm(in, dim);
                                                                    });
                                                                }, [&] { net.blocks[index].attention = read::attention(in, dim, heads); });
                                                            }, [&] { read::expect(in, "add_prev_"); });
                                                        }, "add_tag_layer");
                                                    }, [&] { net.blocks[index].ffn_norm = read::rms_norm(in, dim); });
                                                }, "add_tag_layer");
                                            }, [&] { net.blocks[index].gate = read::linear(in, hidden); });
                                        }, [&] { read::expect(in, "silu_"); });
                                    }, "add_tag_layer");
                                }, "add_skip_layer");
                            }, [&] { net.blocks[index].up = read::linear(in, hidden); });
                        }, [&] { read::expect(in, "mult_prev_"); });
                    }, [&] { net.blocks[index].down = read::linear(in, dim); });
                }, [&] { read::expect(in, "add_prev_"); });
            };

            // linear<classes, rms_norm<stack>>
            read::add_layer(in, [&] {
                read::add_layer(in, [&] { stack(layers); }, [&] { net.final_norm = read::rms_norm(in, dim); });
            }, [&] { net.output = read::linear(in, classes); });

            for (const block& b : net.blocks)
                if (b.gate.in != dim || b.up.in != dim || b.down.in != hidden)
                    throw serialization_error("pii_span_network: unexpected feed-forward layers.");
            if (static_cast<long>(net.blocks.size()) != layers || net.output.in != dim)
                throw serialization_error("pii_span_network: unexpected network.");
            return net;
        }

        // ------------------------------------------------------------------------------------
        // Le calcul, opération par opération comme dlib.

        // y (rows x out) = x (rows x in) * w (in x out) : pour chaque case, les termes dans l'ordre de l'indice commun,
        // chacun ajouté par une multiplication-addition fusionnée, en partant de zéro (default_matrix_multiply).
        inline void matmul(const float* x, long rows, long in, const float* w, long out, float* y)
        {
            for (long r = 0; r < rows; ++r)
            {
                float* yr = y + r * out;
                for (long c = 0; c < out; ++c) yr[c] = 0.0f;
                const float* xr = x + r * in;
                for (long k = 0; k < in; ++k)
                {
                    const float a = xr[k];
                    const float* wk = w + k * out;
                    for (long c = 0; c < out; ++c) yr[c] = std::fma(wk[c], a, yr[c]);
                }
            }
        }

        // La couche linéaire de dlib : le produit, puis le biais (tt::add, 1 * y + 1 * b).
        inline void apply_linear(const linear_layer& l, const float* x, long rows, std::vector<float>& y)
        {
            y.resize(static_cast<std::size_t>(rows * l.out));
            matmul(x, rows, l.in, l.w.data(), l.out, y.data());
            if (!l.b.empty())
                for (long r = 0; r < rows; ++r)
                    for (long c = 0; c < l.out; ++c)
                    {
                        float& d = y[static_cast<std::size_t>(r * l.out + c)];
                        d = 1.0f * d + 1.0f * l.b[static_cast<std::size_t>(c)];
                    }
        }

        // cpu::rms_normalize, sur la dernière dimension.
        inline void apply_rms_norm(const rms_norm_layer& n, const float* x, long rows, long dim, std::vector<float>& y)
        {
            y.resize(static_cast<std::size_t>(rows * dim));
            for (long r = 0; r < rows; ++r)
            {
                const float* xr = x + r * dim;
                float sum_sq = 0.0f;
                for (long j = 0; j < dim; ++j) sum_sq += xr[j] * xr[j];
                const float inv_rms = 1.0f / std::sqrt(sum_sq / static_cast<float>(dim) + n.eps);
                float* yr = y.data() + r * dim;
                for (long j = 0; j < dim; ++j) yr[j] = xr[j] * inv_rms * n.gamma[static_cast<std::size_t>(j)];
            }
        }

        /*
            Les tables de RoPE (rotary_positional_embedding_::compute_and_cache_trig_values) : pour la position pos
            et la paire i, angle = (pos * échelle) * theta^(-2i / dimensions tournées), puis son cosinus et son
            sinus, calculés ensemble comme dans dlib (clang en fait un seul appel, __sincosf_stret).
        */
        inline void rope_tables(const attention_layer& a, long n, std::vector<float>& cosv, std::vector<float>& sinv)
        {
            const long hd = a.head_dim, half = hd / 2;
            const long rotated = (a.rotary_dims > 0 && a.rotary_dims < hd) ? a.rotary_dims : hd;
            std::vector<float> inv_freq(static_cast<std::size_t>(half));
            for (long i = 0; i < half; ++i)
                inv_freq[static_cast<std::size_t>(i)] =
                    2 * i < rotated ? std::pow(a.theta_base, -2.0f * i / static_cast<float>(rotated)) : 0.0f;
            cosv.resize(static_cast<std::size_t>(n * half));
            sinv.resize(cosv.size());
            float* cos_ptr = cosv.data();
            float* sin_ptr = sinv.data();
            for (long pos = 0; pos < n; ++pos)
                for (long i = 0; i < half; ++i)
                {
                    const float pos_scaled = static_cast<float>(pos) * a.position_scale;
                    const float angle = pos_scaled * inv_freq[static_cast<std::size_t>(i)];
                    const long idx = pos * half + i;
                    cos_ptr[idx] = std::cos(angle);
                    sin_ptr[idx] = std::sin(angle);
                }
        }

        /*
            Les scores Q K^T d'une tête (n x n), comme les calcule le produit de dlib, dont l'ordre dépend ici de la
            taille (dlib/matrix/matrix_default_mul.h) :

              - au-delà de 900 cases par opérande (et plus de 2 lignes), le chemin par blocs : la chaîne de
                multiplications-additions fusionnées de matmul() ;
              - sinon, chaque case est un produit scalaire de deux lignes contiguës (Q et K, K étant lue transposée),
                que clang vectorise : le premier produit arrondi, puis (hd - 1) & ~3 termes dont chaque produit est
                arrondi avant d'être ajouté dans l'ordre (boucles de 16 puis de 4 termes), puis le reste par
                multiplications-additions fusionnées.  Vérifié contre tt::gemm (PLANE_WISE, K transposée) pour n de
                1 à 40 et des têtes de 8, 16 et 32 dimensions : 0 différence.

            kt est K transposée (hd x n).
        */
        inline void attention_scores(const float* q, const float* kt, long n, long hd, float* scores)
        {
            if (!(n <= 2 || n * hd <= 900))
            {
                matmul(q, n, hd, kt, n, scores);
                return;
            }
            const long vectorized = (hd - 1) & ~3L;
            std::vector<float> krow(static_cast<std::size_t>(hd));
            for (long c = 0; c < n; ++c)
            {
                for (long i = 0; i < hd; ++i) krow[static_cast<std::size_t>(i)] = kt[i * n + c];
                for (long r = 0; r < n; ++r)
                {
                    const float* a = q + r * hd;
                    float s = a[0] * krow[0];
                    long i = 1;
                    for (; i <= vectorized; ++i) s = s + a[i] * krow[static_cast<std::size_t>(i)];
                    for (; i < hd; ++i) s = std::fma(a[i], krow[static_cast<std::size_t>(i)], s);
                    scores[r * n + c] = s;
                }
            }
        }

        // gqa_attention_::forward_full, pour une fenêtre (une seule suite), sans masque.
        inline void apply_attention(const attention_layer& a, const float* x, long n, long dim, std::vector<float>& out)
        {
            const long hd = a.head_dim, heads = a.heads, proj = heads * hd;
            std::vector<float> q(static_cast<std::size_t>(n * proj)), k(q.size()), v(q.size());
            matmul(x, n, dim, a.wq.data(), proj, q.data());
            matmul(x, n, dim, a.wk.data(), proj, k.data());
            matmul(x, n, dim, a.wv.data(), proj, v.data());

            const long half = hd / 2;
            std::vector<float> cosv, sinv;
            rope_tables(a, n, cosv, sinv);
            const bool odd = hd % 2 != 0;
            const long rot_dim = odd ? hd - 1 : hd;
            const auto rope = [&](std::vector<float>& t) {
                for (long h = 0; h < heads; ++h)
                    for (long pos = 0; pos < n; ++pos)
                        for (long p = 0; p < half; ++p)
                        {
                            const long dim_i = p * 2;
                            if (dim_i >= rot_dim) continue;
                            float* d = t.data() + pos * proj + h * hd + dim_i;
                            const float c = cosv[static_cast<std::size_t>(pos * half + p)];
                            const float s = sinv[static_cast<std::size_t>(pos * half + p)];
                            const float x0 = d[0], x1 = d[1];
                            // Comme clang compile `x0 * c - x1 * s` et `x0 * s + x1 * c` dans cpu_dlib.cpp : le
                            // premier produit fusionné avec le second, arrondi à part.
                            d[0] = std::fma(x0, c, -(x1 * s));
                            d[1] = std::fma(x0, s, x1 * c);
                        }
            };
            rope(q);
            rope(k);

            const float qk_scale = 1.0f / std::sqrt(static_cast<float>(hd));
            std::vector<float> ctx(static_cast<std::size_t>(n * proj));
            std::vector<float> scores(static_cast<std::size_t>(n * n));
            std::vector<float> qh(static_cast<std::size_t>(n * hd)), kt(qh.size()), vh(qh.size());
            std::vector<float> ch(static_cast<std::size_t>(n * hd));
            for (long h = 0; h < heads; ++h)
            {
                // Les matrices d'une tête : Q (n x hd), K transposée (hd x n), V (n x hd).
                for (long pos = 0; pos < n; ++pos)
                    for (long j = 0; j < hd; ++j)
                    {
                        qh[static_cast<std::size_t>(pos * hd + j)] = q[static_cast<std::size_t>(pos * proj + h * hd + j)];
                        kt[static_cast<std::size_t>(j * n + pos)] = k[static_cast<std::size_t>(pos * proj + h * hd + j)];
                        vh[static_cast<std::size_t>(pos * hd + j)] = v[static_cast<std::size_t>(pos * proj + h * hd + j)];
                    }
                attention_scores(qh.data(), kt.data(), n, hd, scores.data());
                for (float& s : scores) s = qk_scale * s;
                for (long r = 0; r < n; ++r)
                {
                    float* row = scores.data() + r * n;
                    float max_val = -std::numeric_limits<float>::infinity();
                    for (long c = 0; c < n; ++c) max_val = std::max(max_val, row[c]);
                    if (max_val == -std::numeric_limits<float>::infinity())
                    {
                        for (long c = 0; c < n; ++c) row[c] = 0.0f;
                        continue;
                    }
                    float sum = 0.0f;
                    for (long c = 0; c < n; ++c)
                    {
                        row[c] = std::exp(row[c] - max_val);
                        sum += row[c];
                    }
                    for (long c = 0; c < n; ++c) row[c] /= sum;
                }
                matmul(scores.data(), n, n, vh.data(), hd, ch.data());
                for (long pos = 0; pos < n; ++pos)
                    for (long j = 0; j < hd; ++j)
                        ctx[static_cast<std::size_t>(pos * proj + h * hd + j)] = ch[static_cast<std::size_t>(pos * hd + j)];
            }
            out.resize(static_cast<std::size_t>(n * dim));
            matmul(ctx.data(), n, proj, a.wo.data(), dim, out.data());
        }

        // Les logits (n x classes) d'une fenêtre de n octets.
        inline void forward(const network& net, const unsigned char* bytes, long n, std::vector<float>& logits)
        {
            const long dim = net.dim;
            std::vector<float> h(static_cast<std::size_t>(n * dim));
            for (long pos = 0; pos < n; ++pos)
            {
                const unsigned long token = bytes[pos];
                float* row = h.data() + pos * dim;
                if (static_cast<long>(token) < net.vocabulary)
                    std::memcpy(row, net.embeddings.data() + token * static_cast<unsigned long>(dim), sizeof(float) * dim);
                else
                    for (long c = 0; c < dim; ++c) row[c] = 0;
            }
            std::vector<float> a, att, h1, b, g, u, m, dn;
            for (const block& blk : net.blocks)
            {
                apply_rms_norm(blk.attention_norm, h.data(), n, dim, a);
                apply_attention(blk.attention, a.data(), n, dim, att);
                h1.resize(h.size());
                for (std::size_t i = 0; i < h.size(); ++i) h1[i] = att[i] + h[i];
                apply_rms_norm(blk.ffn_norm, h1.data(), n, dim, b);
                apply_linear(blk.gate, b.data(), n, g);
                for (float& x : g) x = x * static_cast<float>(1 / (1 + std::exp(-x)));
                apply_linear(blk.up, b.data(), n, u);
                m.resize(u.size());
                for (std::size_t i = 0; i < u.size(); ++i) m[i] = u[i] * g[i];
                apply_linear(blk.down, m.data(), n, dn);
                for (std::size_t i = 0; i < h.size(); ++i) h[i] = dn[i] + h1[i];
            }
            apply_rms_norm(net.final_norm, h.data(), n, dim, a);
            apply_linear(net.output, a.data(), n, logits);
        }
    }
}

#pragma float_control(pop)

#endif // PSD_PII_SPAN_NETWORK_H_
