// Copyright (C) 2026 Cydral Technology (cydraltechnology@gmail.com)
// License: Boost Software License   See LICENSE.txt for the full license.
/*
    Vérifie le runtime du processeur sur un vrai modèle.

        test_runtime model.gguf reference.bin [exact] [logprobs] id id id ...

    reference.bin contient les logits de chaque position de la suite de tokens calculés par
    tests/reference_forward.py.  Avec "logprobs", il contient des log-probabilités (celles
    qu'écrit slm_gguf_import_ex --dump-logits, le réseau dlib finissant par un softmax) : les
    logits du runtime sont alors ramenés en log-probabilités avant la comparaison.  Le programme les compare aux logits du runtime, puis vérifie
    que le runtime donne les mêmes résultats quelle que soit la découpe du travail : toute la
    suite en une passe, un prompt suivi d'un token à la fois, deux séquences partageant un lot,
    et une séquence tronquée puis prolongée à nouveau ; les clés et valeurs sur 8 bits
    concordent ensuite avec celles en demi-précision.

    Avec "exact", les produits tournent en flottants (qk_set_exact_products) et la comparaison
    avec la référence est serrée ; sinon, les activations sont quantifiées comme en
    fonctionnement normal et la comparaison porte sur les distributions.

        test_runtime synthetic [folder]

    vérifie l'attention sur le tout petit modèle de tiny_gguf.h, écrit dans folder : la
    répartition des positions entre les threads d'une seule étape comparée à l'attention d'une
    tâche par tête de clés et valeurs, avec les clés et valeurs en demi-précision et sur 8 bits.
*/

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

#include "../engine/cpu_runtime.h"
#include "../engine/metal_device.h"
#include "tiny_gguf.h"

using namespace gulliver;

namespace
{
    int failures = 0;

    struct stats
    {
        double max_abs = 0;     // plus grand écart de logit
        double scale = 0;       // plus grande valeur absolue de logit de référence
        double mean_kl = 0;     // KL(reference || runtime) moyenne sur les positions
        double top1 = 0;        // part des positions qui ont le même argmax
    };

    stats compare(const float* ref, const float* got, long rows, long vocab)
    {
        stats s;
        long same = 0;
        for (long r = 0; r < rows; ++r)
        {
            const float* a = ref + r * vocab;
            const float* b = got + r * vocab;
            double ma = -1e30, mb = -1e30;
            long ia = 0, ib = 0;
            for (long v = 0; v < vocab; ++v)
            {
                s.max_abs = std::max(s.max_abs, static_cast<double>(std::fabs(a[v] - b[v])));
                s.scale = std::max(s.scale, static_cast<double>(std::fabs(a[v])));
                if (a[v] > ma) { ma = a[v]; ia = v; }
                if (b[v] > mb) { mb = b[v]; ib = v; }
            }
            if (ia == ib) ++same;
            double za = 0, zb = 0;
            for (long v = 0; v < vocab; ++v)
            {
                za += std::exp(a[v] - ma);
                zb += std::exp(b[v] - mb);
            }
            double kl = 0;
            for (long v = 0; v < vocab; ++v)
            {
                const double pa = std::exp(a[v] - ma) / za;
                const double lpa = a[v] - ma - std::log(za);
                const double lpb = b[v] - mb - std::log(zb);
                kl += pa * (lpa - lpb);
            }
            s.mean_kl += kl;
        }
        s.mean_kl /= rows;
        s.top1 = static_cast<double>(same) / rows;
        return s;
    }

    void report(const char* what, const stats& s)
    {
        std::printf("  %-34s max |diff| %.3g (logits up to %.3g), mean KL %.3g, top-1 %.1f%%\n",
            what, s.max_abs, s.scale, s.mean_kl, 100.0 * s.top1);
    }

    void expect(bool ok, const std::string& what)
    {
        if (!ok)
        {
            ++failures;
            std::printf("FAILED: %s\n", what.c_str());
        }
    }

    std::vector<float> run_whole(cpu_runtime& rt, const std::vector<int>& tokens)
    {
        const int seq = rt.create_sequence();
        expect(rt.reserve_sequence(seq, static_cast<long>(tokens.size())), "reserve");
        forward_batch b;
        b.tokens = tokens;
        b.segments.push_back({ seq, 0, static_cast<long>(tokens.size()) });
        for (long i = 0; i < static_cast<long>(tokens.size()); ++i) b.logit_rows.push_back(i);
        std::vector<float> logits;
        rt.forward(b, logits);
        expect(rt.sequence_length(seq) == static_cast<long>(tokens.size()), "sequence length after a pass");
        rt.release_sequence(seq);
        return logits;
    }
}

namespace
{
    // Les logits des étapes d'un token qui suivent un prompt formé des premiers tokens du prompt, lus
    // en une passe.
    std::vector<float> run_steps(cpu_runtime& rt, const std::vector<int>& tokens, long prompt)
    {
        const long T = static_cast<long>(tokens.size());
        const long V = rt.config().vocab;
        const int seq = rt.create_sequence();
        std::vector<float> got, logits;
        forward_batch b;
        expect(rt.reserve_sequence(seq, prompt), "reserve the prompt");
        b.tokens.assign(tokens.begin(), tokens.begin() + prompt);
        b.segments.push_back({ seq, 0, prompt });
        b.logit_rows.push_back(prompt - 1);
        rt.forward(b, logits);
        for (long i = prompt; i < T; ++i)
        {
            expect(rt.reserve_sequence(seq, i + 1), "reserve a step");
            b.clear();
            b.tokens.push_back(tokens[static_cast<size_t>(i)]);
            b.segments.push_back({ seq, 0, 1 });
            b.logit_rows.push_back(0);
            rt.forward(b, logits);
            got.insert(got.end(), logits.begin(), logits.begin() + V);
        }
        rt.release_sequence(seq);
        return got;
    }

    // Des logits et la position de chacun dans la suite de tokens.
    struct reading
    {
        std::vector<float> logits;
        std::vector<long> at;
    };

    // Au plus most positions parmi count, réparties de la première à la dernière.
    std::vector<long> spread(long count, long most)
    {
        std::vector<long> rows;
        const long n = std::min(count, most);
        for (long i = 0; i < n; ++i) rows.push_back(n == 1 ? count - 1 : i * (count - 1) / (n - 1));
        return rows;
    }

    // Lit count tokens à partir de la position from et ajoute à out les logits d'au plus most d'entre eux (le GPU
    // ne prend que les passes qui en rendent peu).
    void read_on(cpu_runtime& rt, int seq, const std::vector<int>& tokens, long from, long count, long most, reading& out)
    {
        expect(rt.reserve_sequence(seq, from + count), "reserve");
        forward_batch b;
        b.tokens.assign(tokens.begin() + from, tokens.begin() + from + count);
        b.segments.push_back({ seq, 0, count });
        b.logit_rows = spread(count, most);
        std::vector<float> logits;
        rt.forward(b, logits);
        out.logits.insert(out.logits.end(), logits.begin(),
            logits.begin() + static_cast<long>(b.logit_rows.size()) * rt.config().vocab);
        for (long row : b.logit_rows) out.at.push_back(from + row);
    }

    /*
        Les découpes d'une séquence de Qwen 4 : lue par morceaux inégaux ou token par token, copiée à sa longueur
        ou à un point de reprise, ramenée en arrière, elle donne les logits whole d'une lecture d'un coup.
        L'index des couches d'attention (au-delà de 64 positions), les états récurrents et l'historique des
        n-grammes suivent donc la séquence.
    */
    void check_qwen4(cpu_runtime& rt, const std::vector<int>& tokens, const std::vector<float>& whole,
        double tolerance, long most, const std::string& name, double allowed = 0)
    {
        const long T = static_cast<long>(tokens.size()), V = rt.config().vocab;
        auto same = [&](const reading& got, const std::string& what) {
            std::vector<float> expected;
            for (long at : got.at) expected.insert(expected.end(), whole.begin() + at * V, whole.begin() + (at + 1) * V);
            const stats d = compare(expected.data(), got.logits.data(), static_cast<long>(got.at.size()), V);
            report(what.c_str(), d);
            expect(!got.at.empty() && d.scale > 0 && d.max_abs <= std::max(allowed, tolerance * std::max(1.0, d.scale)), what);
        };

        const int a = rt.create_sequence();
        reading pieces;
        const long cuts[] = { 1, 2, 7, 60, 131, 300, 640, 880 };
        long at = 0;
        for (long c : cuts)
        {
            read_on(rt, a, tokens, at, c - at, most, pieces);
            at = c;
        }
        while (at < T) read_on(rt, a, tokens, at++, 1, most, pieces);
        same(pieces, name + ", uneven pieces");

        // Une copie à la longueur de la source, lue en même temps qu'elle dans un seul lot.
        const int s = rt.create_sequence(), c = rt.create_sequence();
        reading out;
        read_on(rt, s, tokens, 0, 803, most, out);
        expect(rt.copy_sequence(s, c, 803), name + ", copy at the length of the source");
        expect(rt.reserve_sequence(s, T) && rt.reserve_sequence(c, T), "reserve the two sequences");
        forward_batch b;
        for (int seq : { s, c })
        {
            b.segments.push_back({ seq, static_cast<long>(b.tokens.size()), T - 803 });
            b.tokens.insert(b.tokens.end(), tokens.begin() + 803, tokens.end());
        }
        const std::vector<long> rows = spread(T - 803, std::max(1L, most / 2));
        for (long from : { 0L, T - 803 })
            for (long row : rows) b.logit_rows.push_back(from + row);
        std::vector<float> both;
        rt.forward(b, both);
        reading halves[2];
        const long half = static_cast<long>(rows.size()) * V;
        for (int k = 0; k < 2; ++k)
        {
            halves[k].logits.assign(both.begin() + k * half, both.begin() + (k + 1) * half);
            for (long row : rows) halves[k].at.push_back(803 + row);
        }
        same(halves[0], name + ", source of a copy");
        same(halves[1], name + ", copy");

        // Les points de reprise tombent tous les 256 tokens.
        expect(!rt.copy_sequence(s, c, 500), name + ", no copy between two checkpoints");
        expect(rt.copy_sequence(s, c, 512), name + ", copy at a checkpoint");
        out = reading();
        read_on(rt, c, tokens, 512, 200, most, out);
        same(out, name + ", copy at a checkpoint");
        rt.truncate_sequence(s, 768);
        out = reading();
        read_on(rt, s, tokens, 768, 100, most, out);
        same(out, name + ", back to a checkpoint");
        rt.truncate_sequence(s, 0);
        out = reading();
        read_on(rt, s, tokens, 0, 90, most, out);
        same(out, name + ", back to the start");
        for (int seq : { a, s, c }) rt.release_sequence(seq);
        expect(rt.kv_bytes_used() == 0, name + ", every block returned");
    }

    void on_the_gpu(const std::shared_ptr<model_file>& file, const model_config& cfg, thread_pool& pool,
        const std::vector<int>& tokens, const std::string& model)
    {
        const long T = static_cast<long>(tokens.size());
        // Le modèle élargi, sur le GPU : contre la lecture d'un coup du processeur, dans les deux formats
        // des clés et valeurs.
        std::string why;
        std::unique_ptr<metal_device> gpu = metal_device::open(why);
        if (!gpu)
        {
            std::printf("%s on the GPU: skipped, %s\n", model.c_str(), why.c_str());
            return;
        }
        // En floats, la limite serrée prouve la reprise, l'index et l'historique ; en demi-précision, un
        // expert qui change sur un arrondi écarte les logits de quelques centièmes (mesuré : 0,21 au plus,
        // contre 0,04 en floats).
        struct gpu_case { kv_format kv; bool half; double tolerance; const char* name; };
        const gpu_case cases[] = {
            { kv_format::f16, false, 1e-2, "on the GPU, floats" },
            { kv_format::q8, false, 1e-2, "on the GPU, floats, 8 bits" },
            { kv_format::f16, true, 1e-1, "on the GPU, half" },
            { kv_format::q8, true, 1e-1, "on the GPU, half, 8 bits" } };
        // Mistral 5 est plus sensible à un arrondi : sa limite est l'écart que le seul format du cache fait
        // déjà sur le processeur. Les floats gardent leur limite serrée.
        stats rounding;
        if (cfg.mistral5)
        {
            cpu_runtime floats(file, cfg, pool, size_t(256) << 20, 16, kv_format::f16);
            cpu_runtime bytes(file, cfg, pool, size_t(256) << 20, 16, kv_format::q8);
            const std::vector<float> a = run_whole(floats, tokens), b = run_whole(bytes, tokens);
            rounding = compare(a.data(), b.data(), T, cfg.vocab);
            report((model + ", 8 bits against floats on the processor").c_str(), rounding);
        }
        for (const auto& [f, half, tolerance, title] : cases)
        {
            const bool exact = f == kv_format::f16 && !half;
            // En logits, pas en part : une lecture courte a des logits plus petits, pas des arrondis plus petits.
            const double allowed = exact ? 0 : rounding.max_abs;
            const std::string name = model + " " + title;
            cpu_runtime cpu(file, cfg, pool, size_t(256) << 20, 16, f);
            const std::vector<float> whole = run_whole(cpu, tokens);
            cpu_runtime rt(file, cfg, pool, size_t(256) << 20, 16, f);
            rt.set_gpu_prompts(9, 4096, half);
            rt.set_gpu(*gpu, [](int, const std::string& m) { std::printf("%s\n", m.c_str()); });
            rt.check_gpu();
            expect(rt.gpu_use().state == "on", name + ", accepted");
            // Un écart nul dirait que le processeur a calculé les deux.
            reading once;
            const int seq = rt.create_sequence();
            read_on(rt, seq, tokens, 0, T, metal_device::max_tokens, once);
            rt.release_sequence(seq);
            expect(!std::equal(once.logits.end() - cfg.vocab, once.logits.end(), whole.end() - cfg.vocab),
                name + ", computed by the GPU");
            if (cfg.mistral5 && !exact)
            {
                std::vector<float> expected;
                for (long row : once.at)
                    expected.insert(expected.end(), whole.begin() + row * cfg.vocab, whole.begin() + (row + 1) * cfg.vocab);
                const stats d = compare(expected.data(), once.logits.data(), static_cast<long>(once.at.size()), cfg.vocab);
                expect(d.mean_kl <= rounding.mean_kl, name + ", no further than the cache format");
            }
            check_qwen4(rt, tokens, whole, tolerance, metal_device::max_tokens, name, allowed);
            if (cfg.mistral5)
            {
                // Au-delà du budget de l'index, chaque token choisit les positions qu'il lit : des prompts, une passe qui
                // franchit la limite, puis des étapes de 8 tokens au plus.
                std::vector<int> longer = tokens;
                while (static_cast<long>(longer.size()) < cfg.index_budget + 200) longer.push_back(longer[longer.size() - 700]);
                const long end = static_cast<long>(longer.size());
                const std::vector<float> all = run_whole(cpu, longer);
                reading across;
                const int far = rt.create_sequence();
                long at = 0;
                for (const long to : { 900L, cfg.index_budget - 20, cfg.index_budget + 30, end - 16, end - 8, end - 3, end - 2, end })
                {
                    read_on(rt, far, longer, at, to - at, metal_device::max_tokens, across);
                    at = to;
                }
                rt.release_sequence(far);
                std::vector<float> expected;
                for (long row : across.at)
                    expected.insert(expected.end(), all.begin() + row * cfg.vocab, all.begin() + (row + 1) * cfg.vocab);
                const stats d2 = compare(expected.data(), across.logits.data(), static_cast<long>(across.at.size()), cfg.vocab);
                report((name + ", beyond the index").c_str(), d2);
                expect(d2.max_abs <= std::max(allowed, tolerance * std::max(1.0, d2.scale)), name + ", beyond the index");
                // D'une seule passe sur une suite neuve : des logits identiques diraient que le processeur l'a prise.
                reading single;
                const int fresh = rt.create_sequence();
                read_on(rt, fresh, longer, 0, end, metal_device::max_tokens, single);
                rt.release_sequence(fresh);
                const stats d3 = compare(all.data() + (end - 1) * cfg.vocab, single.logits.data() + single.logits.size() - cfg.vocab, 1, cfg.vocab);
                report((name + ", beyond the index in one pass").c_str(), d3);
                expect(d3.max_abs > 0, name + ", beyond the index, computed by the GPU");
                expect(d3.max_abs <= std::max(allowed, tolerance * std::max(1.0, d3.scale)), name + ", beyond the index in one pass");
            }
            // Une passe qui échoue rend le modèle au processeur.
            expect(rt.gpu_use().state == "on", name + ", no pass failed");
        }
    }

    // Olala : le calcul du processeur, puis les réglages que le chargeur refuse un par un.
    // wide : le modèle élargi que le GPU sait servir, comparé aussi sur le GPU.
    void synthetic_olala(const std::string& folder, bool wide)
    {
        const std::string path = folder + "test_runtime_olala.gguf";
        gulliver_test::tiny_gguf model = gulliver_test::tiny_gguf_writer().build_olala("", wide);
        if (!model.save(path, model.bytes))
        {
            expect(false, "write the small Olala model");
            return;
        }
        {
            auto file = std::make_shared<model_file>(path);
            const model_config cfg = read_model_config(*file);
            std::printf("%s\n", describe(cfg).c_str());
            const long T = 900;
            std::vector<int> tokens(static_cast<size_t>(T));
            uint32_t state = 13;
            for (auto& t : tokens)
            {
                state = state * 1664525u + 1013904223u;
                t = static_cast<int>((state >> 8) % 257);
            }
            thread_pool pool(4);
            // Le modèle élargi est en Q8_0 : le processeur y lit les petits morceaux en entiers, les grands en floats
            // (qk_float_product_tokens), et ses morceaux inégaux s'écartent de 0,012 par ce seul arrondi. Le petit
            // modèle, en floats, garde la limite serrée.
            if (wide) on_the_gpu(file, cfg, pool, tokens, "olala");
            else for (const kv_format kv : { kv_format::f16, kv_format::q8 })
            {
                cpu_runtime rt(file, cfg, pool, size_t(64) << 20, 16, kv);
                check_qwen4(rt, tokens, run_whole(rt, tokens), 1e-3, T, kv == kv_format::q8 ? "olala, 8 bits" : "olala");
            }
        }
        if (wide)
        {
            std::remove(path.c_str());
            return;
        }
        for (const char* key : { "block_count", "embedding_length", "attention.layer_norm_rms_epsilon", "geodesic_update",
                 "final_norm", "gate_attn", "layer_types", "attention.head_count", "attention.head_count_kv",
                 "attention.key_length", "num_signal_heads", "num_noise_heads", "tpa_rank", "attn_logit_softcapping",
                 "mamba_headdim", "ssm.state_size", "mamba_mimo_dim", "num_rope_angles", "ssm.inner_size", "ssm.group_count",
                 "expert_count", "expert_used_count", "expert_shared_count", "expert_feed_forward_length",
                 "expert_shared_feed_forward_length", "moe_latent_size", "expert_gating_func" })
        {
            model = gulliver_test::tiny_gguf_writer().build_olala(key);
            bool refused = false;
            if (model.save(path, model.bytes))
            {
                try { read_model_config(model_file(path)); }
                catch (const std::exception&) { refused = true; }
            }
            expect(refused, std::string("olala, a wrong ") + key + " is refused");
        }
        std::remove(path.c_str());
    }

    void synthetic_mistral5(const std::string& folder, bool wide)
    {
        const std::string path = folder + "test_runtime_mistral5.gguf";
        const gulliver_test::tiny_gguf model = gulliver_test::tiny_gguf_writer().build_mistral5(wide);
        if (!model.save(path, model.bytes))
        {
            expect(false, "write the small Mistral 5 model");
            return;
        }
        {
            auto file = std::make_shared<model_file>(path);
            const model_config cfg = read_model_config(*file);
            std::printf("%s\n", describe(cfg).c_str());
            const long T = 900;
            std::vector<int> tokens(static_cast<size_t>(T));
            uint32_t state = 11;
            for (auto& t : tokens)
            {
                state = state * 1664525u + 1013904223u;
                t = static_cast<int>((state >> 8) % 257);
            }
            thread_pool pool(4);
            if (wide) on_the_gpu(file, cfg, pool, tokens, "mistral5");
            else for (const kv_format kv : { kv_format::f16, kv_format::q8 })
            {
                cpu_runtime rt(file, cfg, pool, size_t(64) << 20, 16, kv);
                check_qwen4(rt, tokens, run_whole(rt, tokens), 1e-3, T, kv == kv_format::q8 ? "mistral5, 8 bits" : "mistral5");
            }
        }
        std::remove(path.c_str());
    }

    void synthetic_qwen4(const std::string& folder, bool wide)
    {
        const std::string path = folder + "test_runtime_qwen4.gguf";
        const gulliver_test::tiny_gguf model = gulliver_test::tiny_gguf_writer().build_qwen4(wide);
        if (!model.save(path, model.bytes))
        {
            expect(false, "write the small Qwen 4 model");
            return;
        }
        {
            auto file = std::make_shared<model_file>(path);
            const model_config cfg = read_model_config(*file);
            std::printf("%s\n", describe(cfg).c_str());
            const long T = 900;
            std::vector<int> tokens(static_cast<size_t>(T));
            uint32_t state = 11;
            for (auto& t : tokens)
            {
                state = state * 1664525u + 1013904223u;
                t = static_cast<int>((state >> 8) % 257);   // 256 : la fin de texte, qui coupe les n-grammes
            }
            thread_pool pool(4);
            if (!wide)
            {
                cpu_runtime rt(file, cfg, pool, size_t(64) << 20, 16, kv_format::f16);
                check_qwen4(rt, tokens, run_whole(rt, tokens), 1e-3, T, "qwen4");
            }
            else
            {
                on_the_gpu(file, cfg, pool, tokens, "qwen4");
            }
        }
        std::remove(path.c_str());
    }

    int synthetic(const std::string& folder)
    {
        const std::string path = folder + "test_runtime_synthetic.gguf";
        const gulliver_test::tiny_gguf model = gulliver_test::tiny_gguf_writer().head_dim(32).build();
        if (!model.save(path, model.bytes))
        {
            std::printf("cannot write %s\n", path.c_str());
            return 2;
        }
        {
            auto file = std::make_shared<model_file>(path);
            const model_config cfg = read_model_config(*file);
            std::printf("%s\n", describe(cfg).c_str());
            std::vector<int> tokens(1100);
            uint32_t state = 7;
            for (auto& t : tokens)
            {
                state = state * 1664525u + 1013904223u;
                t = static_cast<int>((state >> 8) % 256);
            }
            const long prompt = 1024;
            const long steps = static_cast<long>(tokens.size()) - prompt;
            const long V = cfg.vocab;

            /*
                Deux threads prennent une tâche par tête de clés et valeurs d'une étape ; douze se
                partagent les positions de l'étape (cpu_runtime::attention).  Des blocs de 16
                positions, pour que les plages commencent à l'intérieur des blocs.
            */
            thread_pool narrow(2), wide(12);
            std::vector<float> results[4];
            const kv_format formats[2] = { kv_format::f16, kv_format::q8 };
            for (int f = 0; f < 2; ++f)
            {
                cpu_runtime one(file, cfg, narrow, size_t(64) << 20, 16, formats[f]);
                cpu_runtime split(file, cfg, wide, size_t(64) << 20, 16, formats[f]);
                const size_t row = formats[f] == kv_format::q8 ? 32 + 2 : 64;
                expect(one.kv_bytes_per_token() == 2 * 2 * 2 * row, "bytes of the keys and values of a token");
                results[2 * f] = run_steps(one, tokens, prompt);
                results[2 * f + 1] = run_steps(split, tokens, prompt);
                expect(one.kv_bytes_used() == 0 && split.kv_bytes_used() == 0, "every block returned");
                const stats d = compare(results[2 * f].data(), results[2 * f + 1].data(), steps, V);
                report(f ? "split attention, 8 bits" : "split attention, half precision", d);
                expect(d.max_abs <= 1e-4 * std::max(1.0, d.scale), "split attention against one task per head");
            }
            const stats q = compare(results[0].data(), results[2].data(), steps, V);
            report("8 bits against half precision", q);
            expect(q.mean_kl < 1e-3, "8-bit keys and values against half precision");
        }
        std::remove(path.c_str());
        synthetic_qwen4(folder, false);
        synthetic_qwen4(folder, true);
        synthetic_mistral5(folder, false);
        synthetic_mistral5(folder, true);
        synthetic_olala(folder, false);
        synthetic_olala(folder, true);
        if (failures)
        {
            std::printf("%d checks FAILED\n", failures);
            return 1;
        }
        std::printf("all checks passed\n");
        return 0;
    }
}

int main(int argc, char** argv)
{
    if (argc >= 2 && std::string(argv[1]) == "synthetic")
        return synthetic(argc > 2 ? std::string(argv[2]) + "/" : std::string());
    if (argc < 4)
    {
        std::printf("usage: test_runtime model.gguf reference.bin [exact] [logprobs] id...\n");
        return 2;
    }
    int arg = 3;
    bool exact = false;
    if (std::string(argv[arg]) == "exact")
    {
        exact = true;
        ++arg;
    }
    bool logprobs = false;
    if (arg < argc && std::string(argv[arg]) == "logprobs")
    {
        logprobs = true;
        ++arg;
    }
    std::vector<int> tokens;
    for (; arg < argc; ++arg) tokens.push_back(std::atoi(argv[arg]));
    const long T = static_cast<long>(tokens.size());
    // Les découpes ci-dessous (un tiers, une moitié) demandent quelques tokens.
    if (T < 4)
    {
        std::printf("test_runtime needs at least 4 token ids, got %ld\n", T);
        return 2;
    }

    auto file = std::make_shared<model_file>(argv[1]);
    const model_config cfg = read_model_config(*file);
    std::printf("%s\n", describe(cfg).c_str());
    const long V = cfg.vocab;

    std::vector<float> ref(static_cast<size_t>(T * V));
    {
        std::ifstream in(argv[2], std::ios::binary);
        in.read(reinterpret_cast<char*>(ref.data()), static_cast<std::streamsize>(ref.size() * sizeof(float)));
        if (!in)
        {
            std::printf("cannot read %ld x %ld logits from %s\n", T, V, argv[2]);
            return 2;
        }
    }

    thread_pool pool(2);
    // De petits blocs, pour que chaque séquence en couvre plusieurs.
    cpu_runtime rt(file, cfg, pool, size_t(512) << 20, 16);
    std::printf("%s\n", rt.description().c_str());
    qk_set_exact_products(exact);

    // 1. Toute la suite en une passe, comparée à la référence.
    auto t0 = std::chrono::steady_clock::now();
    const std::vector<float> whole = run_whole(rt, tokens);
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    std::vector<float> compared = whole;
    if (logprobs)
        for (long t = 0; t < T; ++t)
        {
            // log softmax de la ligne, calculé en double.
            float* r = compared.data() + t * V;
            const double m = *std::max_element(r, r + V);
            double sum = 0;
            for (long i = 0; i < V; ++i) sum += std::exp(r[i] - m);
            const double lse = m + std::log(sum);
            // Le même plancher que slm_gguf_import_ex --dump-logits (log de 1e-30) : sous ce
            // seuil, le softmax en float32 de dlib rend 0, et l'écart ne mesurerait rien.
            const double floor_value = std::log(1e-30);
            for (long i = 0; i < V; ++i) r[i] = static_cast<float>(std::max(r[i] - lse, floor_value));
        }
    const stats s = compare(ref.data(), compared.data(), T, V);
    report(exact ? "reference (exact products)" : "reference (quantized activations)", s);
    std::printf("  one pass of %ld tokens: %.1f ms\n", T, ms);
    if (exact)
    {
        // Les clés et valeurs sont stockées en demi-précision, le seul arrondi qui reste.
        expect(s.mean_kl < 1e-4, "exact distribution");
        expect(s.max_abs <= 0.1 * std::max(1.0, s.scale / 10), "exact logits");
        expect(s.top1 >= 0.99, "exact argmax");
    }
    else
    {
        // Activations sur 8 bits, comme les utilise chaque noyau entier de l'écosystème GGUF.
        expect(s.mean_kl < 0.05, "distribution against the reference");
        expect(s.top1 >= 0.85, "argmax against the reference");
    }

    // 2. Un prompt, puis un token à la fois.
    {
        const long k = std::max<long>(1, T / 3);
        const int seq = rt.create_sequence();
        std::vector<float> got(static_cast<size_t>(T * V));
        std::vector<float> logits;
        forward_batch b;
        expect(rt.reserve_sequence(seq, k), "reserve prompt");
        b.tokens.assign(tokens.begin(), tokens.begin() + k);
        b.segments.push_back({ seq, 0, k });
        for (long i = 0; i < k; ++i) b.logit_rows.push_back(i);
        rt.forward(b, logits);
        std::copy(logits.begin(), logits.end(), got.begin());
        for (long i = k; i < T; ++i)
        {
            expect(rt.reserve_sequence(seq, i + 1), "reserve step");
            b.clear();
            b.tokens.push_back(tokens[static_cast<size_t>(i)]);
            b.segments.push_back({ seq, 0, 1 });
            b.logit_rows.push_back(0);
            rt.forward(b, logits);
            std::copy(logits.begin(), logits.end(), got.begin() + i * V);
        }
        // Le prompt passe par les produits en flottants et les étapes simples par les noyaux
        // entiers, si bien que les deux passes concordent en distribution, pas bit pour bit.
        const stats d = compare(whole.data(), got.data(), T, V);
        report("prompt then single steps", d);
        if (exact)
            expect(d.max_abs <= 1e-3 * std::max(1.0, d.scale), "single steps against one pass");
        else
            expect(d.mean_kl < 0.05 && d.top1 >= 0.85, "single steps against one pass");

        // 4. Troncature : retirer le dernier tiers et le recalculer.  Un modèle à état récurrent
        //    (qwen35, lfm2) ne revient qu'à 0 ou à un point de reprise (tous les 256 tokens) : il
        //    repart alors de 0 et recalcule toute la suite.
        const long m = cfg.recurrent() ? 0 : std::max<long>(1, 2 * T / 3);
        rt.truncate_sequence(seq, m);
        expect(rt.sequence_length(seq) == m, "length after truncation");
        // Les blocs au-delà des positions gardées sont retournés au pool.
        expect(rt.reserve_sequence(seq, T), "reserve after truncation");
        b.clear();
        b.tokens.assign(tokens.begin() + m, tokens.end());
        b.segments.push_back({ seq, 0, T - m });
        for (long i = 0; i < T - m; ++i) b.logit_rows.push_back(i);
        rt.forward(b, logits);
        const stats r = compare(whole.data() + m * V, logits.data(), T - m, V);
        report("truncated and extended", r);
        if (exact)
            expect(r.max_abs <= 1e-3 * std::max(1.0, r.scale), "truncated sequence");
        else
            expect(r.mean_kl < 0.05 && r.top1 >= 0.85, "truncated sequence");
        rt.release_sequence(seq);
    }

    // 3. Deux séquences dans un lot : toute la suite, et sa seconde moitié comme une
    //    séquence à part qui commence à la position 0.
    {
        const long h = T / 2;
        std::vector<int> second(tokens.begin() + h, tokens.end());
        const std::vector<float> alone = run_whole(rt, second);

        const int a = rt.create_sequence();
        const int c = rt.create_sequence();
        expect(rt.reserve_sequence(a, T) && rt.reserve_sequence(c, T - h), "reserve batch");
        forward_batch b;
        b.tokens = second;
        b.tokens.insert(b.tokens.end(), tokens.begin(), tokens.end());
        b.segments.push_back({ c, 0, T - h });
        b.segments.push_back({ a, T - h, T });
        for (long i = 0; i < static_cast<long>(b.tokens.size()); ++i) b.logit_rows.push_back(i);
        std::vector<float> logits;
        rt.forward(b, logits);
        const stats d1 = compare(alone.data(), logits.data(), T - h, V);
        const stats d2 = compare(whole.data(), logits.data() + (T - h) * V, T, V);
        report("batched, short sequence", d1);
        report("batched, long sequence", d2);
        // Hors du mode exact, la séquence seule et la même séquence dans le lot ne passent pas
        // forcément par les mêmes noyaux : sous accelerate_min_tokens tokens, les produits sont
        // entiers (activations sur 8 bits) ; au-dessus, Accelerate les fait en flottants.  On
        // compare alors les distributions, comme pour les autres découpes.
        if (exact)
        {
            expect(d1.max_abs <= 1e-3 * std::max(1.0, d1.scale), "batched short sequence");
            expect(d2.max_abs <= 1e-3 * std::max(1.0, d2.scale), "batched long sequence");
        }
        else
        {
            expect(d1.mean_kl < 0.05 && d1.top1 >= 0.85, "batched short sequence");
            expect(d2.mean_kl < 0.05 && d2.top1 >= 0.85, "batched long sequence");
        }
        rt.release_sequence(a);
        rt.release_sequence(c);
        expect(rt.kv_bytes_used() == 0, "every block returned");
    }

    // 5. Une séquence qui commence par les positions d'une autre : les blocs pleins sont partagés,
    //    le dernier copié, et une séquence qui écrit dans un bloc partagé le copie d'abord.  L'essai
    //    coupe une séquence au milieu d'un bloc, ce qu'un état récurrent ne permet pas : sauté.
    if (cfg.recurrent())
        std::printf("  shared prefix: skipped (a recurrent state cannot go back to the middle of a block)\n");
    else
    {
        const long B = 16;
        const long h = std::min(T - 1, B + 1 + T / 4);
        // Les passes de moins de tokens passent par les noyaux entiers : elles concordent avec la
        // passe entière en distribution.
        auto agree = [&](const stats& d, long batch_tokens) {
            if (exact || batch_tokens >= qk_float_product_tokens) return d.max_abs <= 1e-3 * std::max(1.0, d.scale);
            return d.mean_kl < 0.05 && d.top1 >= 0.85;
        };
        std::vector<float> logits;
        const int a = rt.create_sequence();
        expect(rt.reserve_sequence(a, h), "reserve before sharing");
        forward_batch b;
        b.tokens.assign(tokens.begin(), tokens.begin() + h);
        b.segments.push_back({ a, 0, h });
        rt.forward(b, logits);
        const size_t before = rt.kv_bytes_used();
        const int c = rt.create_sequence();
        expect(rt.copy_sequence(a, c, h), "share a prefix");
        expect(rt.sequence_length(c) == h, "length of the shared prefix");
        const size_t copied = static_cast<size_t>(h % B != 0 ? B : 0) * rt.kv_bytes_per_token();
        expect(rt.kv_bytes_used() - before == copied, "full blocks held once");

        // Les deux séquences continuent à partir du préfixe partagé, en un lot.
        expect(rt.reserve_sequence(a, T) && rt.reserve_sequence(c, T), "reserve after sharing");
        b.clear();
        b.tokens.assign(tokens.begin() + h, tokens.end());
        b.tokens.insert(b.tokens.end(), tokens.begin() + h, tokens.end());
        b.segments.push_back({ a, 0, T - h });
        b.segments.push_back({ c, T - h, T - h });
        for (long i = 0; i < 2 * (T - h); ++i) b.logit_rows.push_back(i);
        rt.forward(b, logits);
        const stats d1 = compare(whole.data() + h * V, logits.data(), T - h, V);
        const stats d2 = compare(whole.data() + h * V, logits.data() + (T - h) * V, T - h, V);
        report("shared prefix, first sequence", d1);
        report("shared prefix, second sequence", d2);
        expect(agree(d1, 2 * (T - h)), "first sequence after sharing");
        expect(agree(d2, 2 * (T - h)), "second sequence after sharing");

        // La première séquence réécrit un bloc partagé avec d'autres tokens ; la seconde garde
        // ses positions.
        const long cut = B / 2;
        rt.truncate_sequence(a, cut);
        expect(rt.reserve_sequence(a, T), "reserve a shared block for writing");
        b.clear();
        b.tokens.assign(static_cast<size_t>(T - cut), tokens[0]);
        b.segments.push_back({ a, 0, T - cut });
        rt.forward(b, logits);
        rt.truncate_sequence(c, T - 1);
        expect(rt.reserve_sequence(c, T), "reserve the last position again");
        b.clear();
        b.tokens.push_back(tokens[static_cast<size_t>(T - 1)]);
        b.segments.push_back({ c, 0, 1 });
        b.logit_rows.push_back(0);
        rt.forward(b, logits);
        const stats d3 = compare(whole.data() + (T - 1) * V, logits.data(), 1, V);
        report("shared prefix after a write of the other sequence", d3);
        expect(agree(d3, 1), "positions of a shared block kept");
        rt.release_sequence(a);
        rt.release_sequence(c);
        expect(rt.kv_bytes_used() == 0, "every shared block returned");
    }

    /*
        6. Les clés et valeurs sur 8 bits comparées à celles en demi-précision, sur toute la
           suite : leurs écarts restent sous ceux des produits entiers des étapes simples (2),
           quelques millièmes de KL sur les modèles du catalogue.
    */
    if (cfg.head_dim % kv_q8_group == 0)
    {
        cpu_runtime rt8(file, cfg, pool, size_t(512) << 20, 16, kv_format::q8);
        const std::vector<float> q8 = run_whole(rt8, tokens);
        const stats d = compare(whole.data(), q8.data(), T, V);
        report("8-bit keys and values", d);
        expect(d.mean_kl < 0.005, "8-bit keys and values as a distribution");
        expect(d.top1 >= 0.9, "8-bit keys and values, argmax");
        expect(rt8.kv_bytes_used() == 0, "every 8-bit block returned");
    }

    if (failures)
    {
        std::printf("%d checks FAILED\n", failures);
        return 1;
    }
    std::printf("all checks passed\n");
    return 0;
}
