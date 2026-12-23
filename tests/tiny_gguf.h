// Copyright (C) 2026 Cydral Technology (cydraltechnology@gmail.com)
// License: Boost Software License   See LICENSE.txt for the full license.
#ifndef GULLIVER_TESTS_TINY_GGUF_H_
#define GULLIVER_TESTS_TINY_GGUF_H_

/*
    Un fichier GGUF d'un tout petit modèle d'architecture qwen3, écrit en mémoire, pour les tests
    qui chargent des modèles : deux couches de largeur 64, un vocabulaire au niveau de l'octet
    avec les tokens de contrôle de ChatML, un template de chat qui les nomme (par défaut celui
    d'un modèle dont une requête commute le raisonnement, ou celui donné à build()), et des
    poids en simple précision tirés d'une suite fixe.  Le fichier ne calcule rien de sensé, et
    se charge et tourne comme le fait un modèle publié.

    Chaque champ de l'en-tête est enregistré avec son décalage, sa taille et une étiquette, pour
    qu'un test puisse abîmer un champ à la fois et vérifier que le chargeur refuse le fichier.
*/

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

namespace gulliver_test
{

    struct gguf_field
    {
        std::string label;   // "kv qwen3.block_count", "dims token_embd.weight", ...
        size_t offset = 0;
        size_t size = 0;
    };

    struct tiny_gguf
    {
        std::vector<unsigned char> bytes;
        std::vector<gguf_field> fields;
        size_t header_end = 0;   // premier octet des données des tenseurs

        const gguf_field* find(const std::string& label) const
        {
            for (const auto& f : fields)
                if (f.label == label) return &f;
            return nullptr;
        }

        // Une copie avec le champ de l'étiquette donnée mis à value (petit-boutiste, tronqué
        // à la taille du champ).
        std::vector<unsigned char> with(const std::string& label, uint64_t value) const
        {
            std::vector<unsigned char> b = bytes;
            const gguf_field* f = find(label);
            if (f)
                for (size_t i = 0; i < f->size; ++i) b[f->offset + i] = static_cast<unsigned char>(value >> (8 * i));
            return b;
        }

        bool save(const std::string& path, const std::vector<unsigned char>& b) const
        {
            std::FILE* f = std::fopen(path.c_str(), "wb");
            if (!f) return false;
            const bool ok = b.empty() || std::fwrite(b.data(), 1, b.size(), f) == b.size();
            return std::fclose(f) == 0 && ok;
        }
    };

    class tiny_gguf_writer
    {
    public:
        // La largeur des têtes, 16 par défaut ; 32 donne des lignes de groupes entiers de clés et
        // valeurs sur 8 bits.
        tiny_gguf_writer& head_dim(long hd)
        {
            head_dim_ = hd;
            return *this;
        }

        // Le template de chat d'un modèle dont une requête commute le raisonnement.
        static std::string switchable_template()
        {
            return "{%- if tools %}<tool_call>{%- endif %}{{- '<|im_start|>' + message.role + '\\n' }}"
                "{%- if enable_thinking is defined %}<think>{%- endif %}";
        }

        // Le template de chat d'un modèle qui raisonne avant chaque réponse, comme les variantes
        // thinking de Qwen3-VL.
        static std::string thinking_template()
        {
            return "{%- for message in messages %}{{- '<|im_start|>' + message.role + '\\n' + message.content + "
                "'<|im_end|>\\n' }}{%- endfor %}{%- if add_generation_prompt %}"
                "{{- '<|im_start|>assistant\\n<think>\\n' }}{%- endif %}";
        }

        tiny_gguf build(const std::string& chat_template = switchable_template())
        {
            out_ = tiny_gguf();
            const long d = 64, ff = 128, heads = 4, kv_heads = 2, layers = 2;
            const long hd = head_dim_;
            std::vector<std::string> tokens;
            std::vector<int32_t> types;
            vocabulary(tokens, types);
            const long vocab = static_cast<long>(tokens.size());

            std::vector<tensor> list;
            list.push_back({ "token_embd.weight", { uint64_t(d), uint64_t(vocab) } });
            for (long l = 0; l < layers; ++l)
            {
                const std::string p = "blk." + std::to_string(l) + ".";
                list.push_back({ p + "attn_norm.weight", { uint64_t(d) } });
                list.push_back({ p + "attn_q.weight", { uint64_t(d), uint64_t(heads * hd) } });
                list.push_back({ p + "attn_k.weight", { uint64_t(d), uint64_t(kv_heads * hd) } });
                list.push_back({ p + "attn_v.weight", { uint64_t(d), uint64_t(kv_heads * hd) } });
                list.push_back({ p + "attn_output.weight", { uint64_t(heads * hd), uint64_t(d) } });
                list.push_back({ p + "attn_q_norm.weight", { uint64_t(hd) } });
                list.push_back({ p + "attn_k_norm.weight", { uint64_t(hd) } });
                list.push_back({ p + "ffn_norm.weight", { uint64_t(d) } });
                list.push_back({ p + "ffn_gate.weight", { uint64_t(d), uint64_t(ff) } });
                list.push_back({ p + "ffn_up.weight", { uint64_t(d), uint64_t(ff) } });
                list.push_back({ p + "ffn_down.weight", { uint64_t(ff), uint64_t(d) } });
            }
            list.push_back({ "output_norm.weight", { uint64_t(d) } });

            u32(0x46554747u);
            u32(3);
            field("tensor_count", 8);
            u64(list.size());
            field("kv_count", 8);
            const size_t kv_count_at = out_.bytes.size();
            u64(0);
            uint64_t kv = 0;
            kv_str("general.architecture", "qwen3"); ++kv;
            kv_str("general.name", "tiny"); ++kv;
            kv_u64("qwen3.block_count", layers); ++kv;
            kv_u64("qwen3.context_length", 4096); ++kv;
            kv_u64("qwen3.embedding_length", d); ++kv;
            kv_u64("qwen3.feed_forward_length", ff); ++kv;
            kv_u64("qwen3.attention.head_count", heads); ++kv;
            kv_u64("qwen3.attention.head_count_kv", kv_heads); ++kv;
            kv_u64("qwen3.attention.key_length", hd); ++kv;
            kv_u64("qwen3.attention.value_length", hd); ++kv;
            kv_u64("qwen3.rope.dimension_count", hd); ++kv;
            kv_f32("qwen3.attention.layer_norm_rms_epsilon", 1e-6f); ++kv;
            kv_f32("qwen3.rope.freq_base", 1000000.0f); ++kv;
            kv_u64("general.alignment", 32); ++kv;
            kv_str("tokenizer.ggml.model", "gpt2"); ++kv;
            kv_str("tokenizer.ggml.pre", "qwen2"); ++kv;
            kv_strings("tokenizer.ggml.tokens", tokens); ++kv;
            kv_ints("tokenizer.ggml.token_type", types); ++kv;
            kv_strings("tokenizer.ggml.merges", { "\xc4\xa0 t", "h e" }); ++kv;
            kv_u64("tokenizer.ggml.eos_token_id", 258); ++kv;
            kv_u64("tokenizer.ggml.bos_token_id", 256); ++kv;
            kv_u64("tokenizer.ggml.add_bos_token", 0); ++kv;
            kv_str("tokenizer.chat_template", chat_template); ++kv;
            for (size_t i = 0; i < 8; ++i) out_.bytes[kv_count_at + i] = static_cast<unsigned char>(kv >> (8 * i));

            write_tensors(list);
            return out_;
        }

        // Un petit Qwen 4 (qwen4exp) : trois couches Gated DeltaNet puis une attention à index, deux copies du
        // flux, quatre experts dont deux lus et un partagé, et des plongements de n-grammes avant la couche 1.
        // wide : les largeurs et le format (Q8_0) que prennent les noyaux du GPU.
        tiny_gguf build_qwen4(bool wide = false)
        {
            out_ = tiny_gguf();
            const uint64_t d = wide ? 256 : 32, heads = 4, kv_heads = 2, hd = wide ? 64 : 16, layers = 4, ff = d;
            const uint64_t streams = 2, rank = wide ? 32 : 8, flow = streams * d;
            const uint64_t conv = 4, k_heads = 2, v_heads = 4, state = hd, inner = v_heads * state;
            const uint64_t mix = 2 * k_heads * state + inner;
            const uint64_t experts = 4, index_heads = 2, index_dim = wide ? 32 : 16;
            const uint64_t ngram = 3, per_ngram = 2, ple_heads = (ngram - 1) * per_ngram, ple_dim = 8, rows = 101;
            std::vector<std::string> tokens;
            std::vector<int32_t> types;
            vocabulary(tokens, types);
            const uint64_t vocab = tokens.size();

            std::vector<tensor> list;
            list.push_back({ "token_embd.weight", { d, vocab } });
            list.push_back({ "per_layer_token_embd.weight", { ple_dim, ple_heads * rows } });
            for (uint64_t l = 0; l < layers; ++l)
            {
                const std::string p = "blk." + std::to_string(l) + ".";
                for (const char* k : { "attn", "ffn" })
                {
                    const std::string h = p + "hc_" + k;
                    list.push_back({ h + "_norm.weight", { flow } });
                    list.push_back({ h + "_down_inject.weight", { flow, rank + streams } });
                    list.push_back({ h + "_up.weight", { rank, flow } });
                }
                if (l == 1)
                {
                    list.push_back({ p + "ple_key.weight", { ple_heads * ple_dim, flow } });
                    list.push_back({ p + "ple_value.weight", { ple_heads * ple_dim, d } });
                    list.push_back({ p + "ple_norm_key.weight", { flow } });
                    list.push_back({ p + "ple_norm_query.weight", { flow } });
                    list.push_back({ p + "ple_norm_conv.weight", { flow } });
                    list.push_back({ p + "ple_conv1d.weight", { conv, flow } });
                }
                if (l + 1 < layers)
                {
                    list.push_back({ p + "attn_qkv_gate.weight", { d, mix + inner } });
                    list.push_back({ p + "ssm_beta_alpha.weight", { d, 2 * v_heads } });
                    list.push_back({ p + "ssm_out.weight", { inner, d } });
                    list.push_back({ p + "ssm_conv1d.weight", { conv, mix } });
                    list.push_back({ p + "ssm_dt.bias", { v_heads } });
                    list.push_back({ p + "ssm_a", { v_heads } });
                    list.push_back({ p + "ssm_norm.weight", { state } });
                }
                else
                {
                    list.push_back({ p + "attn_q.weight", { d, 2 * heads * hd } });
                    list.push_back({ p + "attn_k.weight", { d, kv_heads * hd } });
                    list.push_back({ p + "attn_v.weight", { d, kv_heads * hd } });
                    list.push_back({ p + "attn_output.weight", { heads * hd, d } });
                    list.push_back({ p + "attn_q_norm.weight", { hd } });
                    list.push_back({ p + "attn_k_norm.weight", { hd } });
                    list.push_back({ p + "indexer.q_proj.weight", { d, index_heads * index_dim } });
                    list.push_back({ p + "indexer.k_proj.weight", { d, index_dim } });
                    list.push_back({ p + "indexer.q_norm.weight", { index_dim } });
                    list.push_back({ p + "indexer.k_norm.weight", { index_dim } });
                }
                list.push_back({ p + "ffn_gate_inp.weight", { d, experts } });
                list.push_back({ p + "ffn_gate_exps.weight", { d, ff, experts } });
                list.push_back({ p + "ffn_up_exps.weight", { d, ff, experts } });
                list.push_back({ p + "ffn_down_exps.weight", { ff, d, experts } });
                list.push_back({ p + "ffn_gate_shexp.weight", { d, ff } });
                list.push_back({ p + "ffn_up_shexp.weight", { d, ff } });
                list.push_back({ p + "ffn_down_shexp.weight", { ff, d } });
                list.push_back({ p + "ffn_gate_inp_shexp.weight", { d } });
            }
            list.push_back({ "output_hc_norm.weight", { flow } });
            list.push_back({ "output_hc_down.weight", { flow, rank } });
            list.push_back({ "output_hc_up.weight", { rank, flow } });

            u32(0x46554747u);
            u32(3);
            u64(list.size());
            const size_t kv_count_at = out_.bytes.size();
            u64(0);
            uint64_t kv = 0;
            const std::string a = "qwen4exp.";
            auto number = [&](const std::string& k, uint64_t v) { kv_u64(a + k, v); ++kv; };
            auto numbers = [&](const std::string& k, const std::vector<int32_t>& v) { kv_ints(a + k, v); ++kv; };
            kv_str("general.architecture", "qwen4exp"); ++kv;
            kv_str("general.name", "tiny-qwen4"); ++kv;
            kv_u64("general.alignment", 32); ++kv;
            number("block_count", layers);
            number("context_length", 4096);
            number("embedding_length", d);
            number("feed_forward_length", ff);
            number("attention.head_count", heads);
            number("attention.head_count_kv", kv_heads);
            number("attention.key_length", hd);
            number("attention.value_length", hd);
            number("rope.dimension_count", 8);
            kv_f32(a + "attention.layer_norm_rms_epsilon", 1e-6f); ++kv;
            kv_f32(a + "rope.freq_base", 1000000.0f); ++kv;
            number("expert_count", experts);
            number("expert_used_count", 2);
            number("expert_feed_forward_length", ff);
            number("expert_shared_feed_forward_length", ff);
            number("full_attention_interval", layers);
            number("ssm.conv_kernel", conv);
            number("ssm.group_count", k_heads);
            number("ssm.time_step_rank", v_heads);
            number("ssm.state_size", state);
            number("ssm.inner_size", inner);
            number("hyper_connection.count", streams);
            number("hyper_connection.low_rank", rank);
            numbers("attention.recurrent_layers", { 1, 1, 1, 0 });
            numbers("attention.compress_ratios", { 0, 0, 0, 4 });
            number("attention.indexer.head_count", index_heads);
            number("attention.indexer.key_length", index_dim);
            // Seize groupes de quatre positions : l'index choisit dès la 65e position.
            number("attention.indexer.top_k", 64);
            numbers("ple.layers", { 1 });
            number("ple.ngram_size", ngram);
            number("ple.heads_per_ngram", per_ngram);
            number("ple.conv_kernel", conv);
            number("ple.eos_token_id", 256);
            number("embedding_length_per_layer_input", ple_dim);
            numbers("ple.layer_multipliers", { 1000003, 7919, 104729 });
            numbers("ple.head_offsets", { 0, 101, 202, 303 });
            numbers("ple.head_vocab_sizes", { 101, 97, 89, 83 });
            kv_str("tokenizer.ggml.model", "gpt2"); ++kv;
            kv_str("tokenizer.ggml.pre", "qwen2"); ++kv;
            kv_strings("tokenizer.ggml.tokens", tokens); ++kv;
            kv_ints("tokenizer.ggml.token_type", types); ++kv;
            kv_strings("tokenizer.ggml.merges", { "\xc4\xa0 t", "h e" }); ++kv;
            kv_u64("tokenizer.ggml.eos_token_id", 258); ++kv;
            kv_str("tokenizer.chat_template", switchable_template()); ++kv;
            for (size_t i = 0; i < 8; ++i) out_.bytes[kv_count_at + i] = static_cast<unsigned char>(kv >> (8 * i));
            write_tensors(list, wide);
            return out_;
        }

        // Un petit Mistral 5 (nemochonk) : trois couches linéaires (bloc dense, sans bloc, experts) et une attention
        // à une tête de clés et valeurs, avec experts et index ; trois copies du courant.
        // wide : les largeurs et le format (Q8_0) que prennent les noyaux du GPU, et un index qui choisit plus loin.
        tiny_gguf build_mistral5(bool wide = false)
        {
            out_ = tiny_gguf();
            const uint64_t d = wide ? 256 : 32, heads = 4, hd = wide ? 64 : 32, ff = wide ? 256 : 48, streams = 3, conv = 4;
            const uint64_t groups = 2, state = 128, inner = groups * 64;
            const uint64_t experts = 6, latent = wide ? 64 : 16, expert_ff = wide ? 128 : 40, index_heads = 2;
            const uint64_t index_dim = wide ? 32 : 16;
            const int32_t dense_ff = static_cast<int32_t>(ff), routed_ff = static_cast<int32_t>(expert_ff);
            const std::vector<int32_t> dense = { dense_ff, 0, 0, 0 }, routed = { 0, routed_ff, 0, routed_ff }, kv_heads = { 0, 1, 0, 0 };
            std::vector<std::string> tokens;
            std::vector<int32_t> types;
            vocabulary(tokens, types);
            const uint64_t vocab = tokens.size();

            std::vector<tensor> list;
            list.push_back({ "token_embd.weight", { d, vocab } });
            for (size_t l = 0; l < dense.size(); ++l)
            {
                const std::string p = "blk." + std::to_string(l) + ".";
                auto add = [&](const char* name, const std::vector<uint64_t>& dims) { list.push_back({ p + name, dims }); };
                add("attn_norm.weight", { d });
                add("hc_attn_read.weight", { streams });
                add("hc_attn_write.weight", { streams });
                add("hc_attn_mix.weight", { streams, streams });
                if (kv_heads[l] == 0)
                {
                    add("attn_q.weight", { d, groups * state });
                    add("attn_k.weight", { d, 3 * groups * state });
                    add("attn_v.weight", { d, 3 * inner });
                    add("attn_gate.weight", { d, inner });
                    add("attn_output.weight", { inner, d });
                    add("ssm_conv1d.weight", { conv, groups * state + 3 * (groups * state + inner) });
                    add("ssm_alpha.weight", { d, groups });
                    add("ssm_beta.weight", { d, 3 * groups });
                    add("ssm_a.weight", { groups });
                    add("ssm_dt.bias", { groups });
                    add("ssm_norm.weight", { inner });
                }
                else
                {
                    add("attn_q.weight", { d, heads * hd });
                    add("attn_k.weight", { d, hd });
                    add("attn_v.weight", { d, hd });
                    add("attn_output.weight", { heads * hd, d });
                    add("indexer.attn_k.weight", { d, index_dim });
                    add("indexer.attn_q_b.weight", { d, index_heads * index_dim });
                    add("indexer.proj.weight", { d, index_heads });
                    add("indexer.k_norm.weight", { index_dim });
                    add("indexer.k_norm.bias", { index_dim });
                    add("indexer.q_norm.weight", { d });
                    add("indexer.q_norm.bias", { d });
                }
                if (dense[l] == 0 && routed[l] == 0) continue;
                add("ffn_norm.weight", { d });
                add("hc_ffn_read.weight", { streams });
                add("hc_ffn_write.weight", { streams });
                add("hc_ffn_mix.weight", { streams, streams });
                if (dense[l] > 0)
                {
                    add("ffn_up.weight", { d, ff });
                    add("ffn_down.weight", { ff, d });
                    continue;
                }
                add("hc_moe_read.weight", { streams });
                add("ffn_pre_exp_norm.weight", { d });
                add("ffn_gate_inp.weight", { d, experts });
                add("exp_probs_b.bias", { experts });
                add("ffn_latent_down.weight", { d, latent });
                add("ffn_latent_up.weight", { latent, d });
                add("ffn_routed_norm.weight", { latent });
                add("ffn_up_exps.weight", { latent, expert_ff, experts, 1 });
                add("ffn_down_exps.weight", { expert_ff, latent, experts, 1 });
                add("ffn_up_shexp.weight", { d, expert_ff });
                add("ffn_down_shexp.weight", { expert_ff, d });
            }
            list.push_back({ "hc_head_read.weight", { streams } });
            list.push_back({ "output_norm.weight", { d } });
            list.push_back({ "output.weight", { d, vocab } });

            u32(0x46554747u);
            u32(3);
            u64(list.size());
            const size_t kv_count_at = out_.bytes.size();
            u64(0);
            uint64_t kv = 0;
            const std::string a = "nemochonk.";
            auto number = [&](const std::string& k, uint64_t v) { kv_u32(a + k, static_cast<uint32_t>(v)); ++kv; };
            auto real = [&](const std::string& k, float v) { kv_f32(a + k, v); ++kv; };
            auto numbers = [&](const std::string& k, const std::vector<int32_t>& v) { kv_ints(a + k, v); ++kv; };
            kv_str("general.architecture", "nemochonk"); ++kv;
            kv_str("general.name", "tiny-mistral5"); ++kv;
            kv_u32("general.alignment", 32); ++kv;
            number("block_count", dense.size());
            number("context_length", 4096);
            number("embedding_length", d);
            numbers("feed_forward_length", dense);
            number("attention.head_count", heads);
            numbers("attention.head_count_kv", kv_heads);
            number("attention.key_length", hd);
            number("attention.value_length", hd);
            real("attention.layer_norm_rms_epsilon", 1e-5f);
            real("attention.layer_norm_epsilon", 1e-6f);
            real("rope.freq_base", 10000.0f);
            number("expert_count", experts);
            number("expert_used_count", 2);
            number("expert_shared_count", 1);
            numbers("expert_feed_forward_length", routed);
            real("expert_weights_scale", 3.16f);
            kv_bool(a + "expert_weights_norm", true); ++kv;
            number("expert_gating_func", 2);
            number("moe_latent_size", latent);
            number("attention.indexer.head_count", index_heads);
            number("attention.indexer.key_length", index_dim);
            // L'index choisit dès la 65e position ; dans le modèle élargi, après la 1024e, où le GPU rend la main.
            number("attention.indexer.top_k", wide ? 1024 : 64);
            number("ssm.conv_kernel", conv);
            number("ssm.group_count", groups);
            number("ssm.state_size", state);
            number("ssm.time_step_rank", groups);
            number("ssm.inner_size", inner);
            kv_str(a + "router_bias_space", "score"); ++kv;
            number("hyper_connection.count", streams);
            number("vocab_size", vocab);
            kv_str("tokenizer.ggml.model", "gpt2"); ++kv;
            kv_str("tokenizer.ggml.pre", "tekken-num3"); ++kv;
            kv_strings("tokenizer.ggml.tokens", tokens); ++kv;
            kv_ints("tokenizer.ggml.token_type", types); ++kv;
            kv_strings("tokenizer.ggml.merges", { "\xc4\xa0 t", "h e" }); ++kv;
            kv_u32("tokenizer.ggml.eos_token_id", 258); ++kv;
            kv_bool("tokenizer.ggml.add_bos_token", false); ++kv;
            for (size_t i = 0; i < 8; ++i) out_.bytes[kv_count_at + i] = static_cast<unsigned char>(kv >> (8 * i));
            write_tensors(list, wide, true);
            return out_;
        }

        // Un petit Olala : trois couches Mamba-3 (M) et deux attentions différentielles (V), des experts partout.
        // wrong : le réglage à écrire faux, pour vérifier que le chargeur le refuse.
        tiny_gguf build_olala(const std::string& wrong = "", bool wide = false)
        {
            out_ = tiny_gguf();
            // wide : des tailles que le GPU sait servir.
    const uint64_t d = wide ? 256 : 32, kv_heads = wide ? 4 : 2, signal = wide ? 12 : 6, heads = signal + kv_heads,
        hd = wide ? 64 : 32, tpa = 2;
            const uint64_t H = 4, P = wide ? 64 : 16, N = wide ? 32 : 16, R = 2, S = wide ? 8 : 4;
            const uint64_t experts = 6, latent = wide ? 64 : 16, expert_ff = wide ? 128 : 40, shared_ff = wide ? 256 : 48;
            const std::string layers = "MMVMV";
            std::vector<std::string> tokens;
            std::vector<int32_t> types;
            vocabulary(tokens, types);
            const uint64_t vocab = tokens.size();

            std::vector<tensor> list;
            list.push_back({ "token_embd.weight", { d, vocab } });
            for (size_t l = 0; l < layers.size(); ++l)
            {
                const std::string p = "blk." + std::to_string(l) + ".";
                auto add = [&](const char* name, const std::vector<uint64_t>& dims) { list.push_back({ p + name, dims }); };
                for (const char* turn : { "geo_mixer_scale", "geo_mixer_bias", "geo_mlp_scale", "geo_mlp_bias" }) add(turn, { 1 });
                if (layers[l] == 'M')
                {
                    add("ssm_in.weight", { d, H * (2 * P + 3) });
                    add("ssm_in_dyn.weight", { d, 2 * R * N + S });
                    add("attn_output.weight", { H * P, d });
                    add("ssm_b_norm.weight", { N });
                    add("ssm_c_norm.weight", { N });
                    add("ssm_b_bias", { H * R * N });
                    add("ssm_c_bias", { H * R * N });
                    add("ssm_dt_bias", { H });
                    add("ssm_d", { H });
                    for (const char* mimo : { "ssm_mimo_x", "ssm_mimo_z", "ssm_mimo_o" }) add(mimo, { H * R * P });
                }
                else
                {
                    add("attn_q.weight", { d, heads * hd });
                    for (const char* part : { "attn_wa_k.weight", "attn_wa_v.weight" }) add(part, { d, kv_heads * tpa });
                    for (const char* part : { "attn_wb_k.weight", "attn_wb_v.weight" }) add(part, { d, tpa * hd });
                    for (const char* part : { "attn_shift_k.weight", "attn_shift_v.weight", "attn_lambda.weight" })
                        add(part, { d, kv_heads });
                    add("attn_gate.weight", { d, signal * hd });
                    add("attn_output.weight", { signal * hd, d });
                    add("attn_q_norm.weight", { hd });
                    add("attn_k_norm.weight", { hd });
                    add("attn_softmax_scaler", { heads });
                }
                add("ffn_gate_inp.weight", { d, experts });
                add("exp_probs_b", { experts });
                add("ffn_latent_down.weight", { d, latent });
                add("ffn_latent_up.weight", { latent, d });
                add("ffn_up_exps.weight", { latent, expert_ff, experts });
                add("ffn_down_exps.weight", { expert_ff, latent, experts });
                add("ffn_up_shexp.weight", { d, shared_ff });
                add("ffn_down_shexp.weight", { shared_ff, d });
            }
            list.push_back({ "output.weight", { d, vocab } });

            u32(0x46554747u);
            u32(3);
            u64(list.size());
            const size_t kv_count_at = out_.bytes.size();
            u64(0);
            uint64_t kv = 0;
            const std::string a = "olala.";
            auto number = [&](const std::string& k, uint64_t v, uint64_t bad) {
                kv_u32(a + k, static_cast<uint32_t>(k == wrong ? bad : v)); ++kv;
            };
            auto real = [&](const std::string& k, float v) { kv_f32(a + k, k == wrong ? -v : v); ++kv; };
            auto flag = [&](const std::string& k, bool v) { kv_bool(a + k, (k == wrong) != v); ++kv; };
            kv_str("general.architecture", "olala"); ++kv;
            kv_str("general.name", "tiny-olala"); ++kv;
            kv_u32("general.alignment", 32); ++kv;
            number("block_count", layers.size(), 4000000000u);
            number("context_length", 4096, 4096);
            number("embedding_length", d, 0);
            real("attention.layer_norm_rms_epsilon", 1e-6f);
            flag("geodesic_update", true);
            flag("final_norm", false);
            flag("gate_attn", true);
            kv_str(a + "layer_types", wrong == "layer_types" ? "MMXMV" : layers); ++kv;
            number("attention.head_count", heads, heads + 1);
            number("attention.head_count_kv", kv_heads, 3);
            number("attention.key_length", hd, 15);
            number("attention.sliding_window", 2048, 2048);
            number("num_signal_heads", signal, signal + 2);
            number("num_noise_heads", kv_heads, 1);
            number("tpa_rank", tpa, 65);
            real("attn_logit_softcapping", 150.0f);
            real("gate_bias", 1.15f);
            number("mamba_headdim", P, 5);
            number("ssm.state_size", N, N + 1);
            number("mamba_mimo_dim", R, 9);
            number("num_rope_angles", S, N);
            number("ssm.inner_size", H * P, H * P + 1);
            number("ssm.group_count", 1, 2);
            number("expert_count", experts, 0);
            number("expert_used_count", 2, experts + 1);
            number("expert_shared_count", 1, 2);
            number("expert_feed_forward_length", expert_ff, 0);
            number("expert_shared_feed_forward_length", shared_ff, 0);
            number("moe_latent_size", latent, 0);
            real("expert_weights_scale", 2.45f);
            number("expert_gating_func", 2, 1);
            kv_str("tokenizer.ggml.model", "gpt2"); ++kv;
            kv_str("tokenizer.ggml.pre", "qwen2"); ++kv;
            kv_strings("tokenizer.ggml.tokens", tokens); ++kv;
            kv_ints("tokenizer.ggml.token_type", types); ++kv;
            kv_strings("tokenizer.ggml.merges", { "\xc4\xa0 t", "h e" }); ++kv;
            kv_u32("tokenizer.ggml.eos_token_id", 258); ++kv;
            kv_bool("tokenizer.ggml.add_bos_token", false); ++kv;
            for (size_t i = 0; i < 8; ++i) out_.bytes[kv_count_at + i] = static_cast<unsigned char>(kv >> (8 * i));
            write_tensors(list, wide, true);
            return out_;
        }

    private:
        struct tensor { std::string name; std::vector<uint64_t> dims; };
        long head_dim_ = 16;

        static void vocabulary(std::vector<std::string>& tokens, std::vector<int32_t>& types)
        {
            tokens = byte_tokens();
            types.assign(tokens.size(), 1);
            const char* control[] = { "<|endoftext|>", "<|im_start|>", "<|im_end|>" };
            const char* user_defined[] = { "<tool_call>", "</tool_call>", "<tool_response>", "</tool_response>",
                "<think>", "</think>" };
            for (const char* t : control) { tokens.push_back(t); types.push_back(3); }
            for (const char* t : user_defined) { tokens.push_back(t); types.push_back(4); }
            while (tokens.size() % 32 != 0)
            {
                tokens.push_back("[PAD" + std::to_string(tokens.size()) + "]");
                types.push_back(5);
            }
        }

        // Les matrices écrites en Q8_0 quand on le demande : pas les normes, les convolutions, le routeur, l'index
        // ni les n-grammes, que les fichiers publiés gardent en floats.
        static bool in_q8(const tensor& t)
        {
            if (t.dims.size() < 2) return false;
            for (const char* k : { "conv1d", "gate_inp", "indexer", "ple_", "per_layer", "_mix.weight" })
                if (t.name.find(k) != std::string::npos) return false;
            return true;
        }

        // Les descriptions des tenseurs, en F32 (ou en Q8_0 pour ceux d'in_q8() si q8), puis leurs valeurs tirées
        // d'une suite fixe.
        // varied : les normes, les biais et ssm_a changent d'une valeur à l'autre, autour de 1 ou de -1.
        void write_tensors(const std::vector<tensor>& list, bool q8 = false, bool varied = false)
        {
            uint64_t offset = 0;
            std::vector<uint64_t> offsets;
            for (const auto& t : list)
            {
                str(t.name, "name " + t.name);
                field("ndim " + t.name, 4);
                u32(static_cast<uint32_t>(t.dims.size()));
                for (size_t k = 0; k < t.dims.size(); ++k)
                {
                    field("dim" + std::to_string(k) + " " + t.name, 8);
                    u64(t.dims[k]);
                }
                field("type " + t.name, 4);
                u32(q8 && in_q8(t) ? 8 : 0);   // Q8_0 ou F32
                field("offset " + t.name, 8);
                u64(offset);
                offsets.push_back(offset);
                uint64_t n = 1;
                for (uint64_t x : t.dims) n *= x;
                offset += ((q8 && in_q8(t) ? n / 32 * 34 : n * 4) + 31) / 32 * 32;
            }
            while (out_.bytes.size() % 32 != 0) out_.bytes.push_back(0);
            out_.header_end = out_.bytes.size();
            uint32_t state = 12345;
            for (size_t i = 0; i < list.size(); ++i)
            {
                while (out_.bytes.size() < out_.header_end + offsets[i]) out_.bytes.push_back(0);
                uint64_t n = 1;
                for (uint64_t x : list[i].dims) n *= x;
                if (q8 && in_q8(list[i]))
                {
                    // Des blocs de 32 valeurs : l'échelle en demi-précision (2^-9), puis 32 entiers de -102 à 102.
                    for (uint64_t k = 0; k < n; ++k)
                    {
                        if (k % 32 == 0)
                        {
                            out_.bytes.push_back(0x00);
                            out_.bytes.push_back(0x18);
                        }
                        state = state * 1664525u + 1013904223u;
                        const int v = static_cast<int>((state >> 8) % 205) - 102;
                        out_.bytes.push_back(static_cast<unsigned char>(static_cast<int8_t>(v)));
                    }
                    continue;
                }
                const bool norm = list[i].dims.size() == 1;
                const bool decay = list[i].name.ends_with(".ssm_a") || list[i].name.ends_with(".ssm_a.weight");
                for (uint64_t k = 0; k < n; ++k)
                {
                    state = state * 1664525u + 1013904223u;
                    // ssm_a est négatif : l'état d'une couche Gated DeltaNet s'efface avec le temps.
                    const float r = (static_cast<float>(state >> 8) / 16777216.0f - 0.5f) * 0.4f;
                    const float one = varied ? 1.0f + r : 1.0f;
                    const float v = decay ? -one : norm ? one : r;
                    unsigned char b[4];
                    std::memcpy(b, &v, 4);
                    out_.bytes.insert(out_.bytes.end(), b, b + 4);
                }
            }
        }

        static std::vector<std::string> byte_tokens()
        {
            // Les octets imprimables se représentent eux-mêmes ; les autres prennent les points
            // de code à partir de 256, comme dans les vocabulaires au niveau de l'octet de GPT-2.
            std::vector<std::string> t(256);
            int extra = 0;
            for (int b = 0; b < 256; ++b)
            {
                const bool printable = (b >= 33 && b <= 126) || (b >= 161 && b <= 172) || (b >= 174 && b <= 255);
                const int cp = printable ? b : 256 + extra++;
                std::string s;
                if (cp < 0x80) s += static_cast<char>(cp);
                else
                {
                    s += static_cast<char>(0xC0 | (cp >> 6));
                    s += static_cast<char>(0x80 | (cp & 0x3F));
                }
                t[static_cast<size_t>(b)] = s;
            }
            return t;
        }

        void field(const std::string& label, size_t size)
        {
            gguf_field f;
            f.label = label;
            f.offset = out_.bytes.size();
            f.size = size;
            out_.fields.push_back(f);
        }
        void u32(uint32_t v)
        {
            for (int i = 0; i < 4; ++i) out_.bytes.push_back(static_cast<unsigned char>(v >> (8 * i)));
        }
        void u64(uint64_t v)
        {
            for (int i = 0; i < 8; ++i) out_.bytes.push_back(static_cast<unsigned char>(v >> (8 * i)));
        }
        void str(const std::string& s, const std::string& label)
        {
            field("length " + label, 8);
            u64(s.size());
            out_.bytes.insert(out_.bytes.end(), s.begin(), s.end());
        }
        void key(const std::string& k, uint32_t type)
        {
            str(k, "key " + k);
            field("vtype " + k, 4);
            u32(type);
        }
        void kv_u64(const std::string& k, uint64_t v)
        {
            key(k, 10);
            field("kv " + k, 8);
            u64(v);
        }
        void kv_u32(const std::string& k, uint32_t v)
        {
            key(k, 4);
            field("kv " + k, 4);
            u32(v);
        }

        void kv_bool(const std::string& k, bool v)
        {
            str(k, "key " + k);
            u32(7);
            field("kv " + k, 1);
            out_.bytes.push_back(v ? 1 : 0);
        }

        void kv_f32(const std::string& k, float v)
        {
            key(k, 6);
            field("kv " + k, 4);
            uint32_t bits;
            std::memcpy(&bits, &v, 4);
            u32(bits);
        }
        void kv_str(const std::string& k, const std::string& v)
        {
            key(k, 8);
            str(v, "value " + k);
        }
        void kv_strings(const std::string& k, const std::vector<std::string>& v)
        {
            key(k, 9);
            field("element type " + k, 4);
            u32(8);
            field("count " + k, 8);
            u64(v.size());
            for (size_t i = 0; i < v.size(); ++i) str(v[i], k + "[" + std::to_string(i) + "]");
        }
        void kv_ints(const std::string& k, const std::vector<int32_t>& v)
        {
            key(k, 9);
            field("element type " + k, 4);
            u32(5);
            field("count " + k, 8);
            u64(v.size());
            for (int32_t x : v) u32(static_cast<uint32_t>(x));
        }

        tiny_gguf out_;
    };

}

#endif // GULLIVER_TESTS_TINY_GGUF_H_
