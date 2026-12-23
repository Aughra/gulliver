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
            for (const char* k : { "conv1d", "gate_inp", "indexer", "ple_", "per_layer" })
                if (t.name.find(k) != std::string::npos) return false;
            return true;
        }

        // Les descriptions des tenseurs, en F32 (ou en Q8_0 pour ceux d'in_q8() si q8), puis leurs valeurs tirées
        // d'une suite fixe.
        void write_tensors(const std::vector<tensor>& list, bool q8 = false)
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
                const bool decay = list[i].name.ends_with(".ssm_a");
                for (uint64_t k = 0; k < n; ++k)
                {
                    state = state * 1664525u + 1013904223u;
                    // ssm_a est négatif : l'état d'une couche Gated DeltaNet s'efface avec le temps.
                    const float v = decay ? -1.0f : norm ? 1.0f : (static_cast<float>(state >> 8) / 16777216.0f - 0.5f) * 0.4f;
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
