// Copyright (C) 2026 Cydral Technology (cydraltechnology@gmail.com)
// License: Boost Software License   See LICENSE.txt for the full license.
/*
    Mesure le runtime du processeur sur un modèle :

        bench_runtime model.gguf [threads] [prompt_tokens] [steps] [parallel] [f16|q8] [metal] [draft]

    Indique le débit du prompt, le temps d'une étape de génération pour une seule séquence,
    et le débit des étapes qui font avancer plusieurs séquences ensemble, avec les clés et
    valeurs en demi-précision (par défaut) ou sur 8 bits.  Avec draft > 1, mesure aussi une
    passe de draft tokens d'une *même* séquence après le prompt, comme la vérification d'un
    brouillon du décodage spéculatif : c'est la seule mesure qui dise ce qu'une passe de
    plusieurs tokens coûte par rapport à autant de passes d'un token (chantier Vitesse,
    2026-12-09).  Avec "metal", les étapes de
    génération tournent sur le GPU du Mac (cpu_runtime::set_gpu()), sa vérification étant
    faite avant les mesures (cpu_runtime::check_gpu()).
*/

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <thread>
#include <vector>

#include "../engine/cpu_runtime.h"
#include "../engine/metal_device.h"

using namespace gulliver;
using clock_type = std::chrono::steady_clock;

static double since(clock_type::time_point t)
{
    return std::chrono::duration<double, std::milli>(clock_type::now() - t).count();
}

int main(int argc, char** argv)
{
    if (argc < 2)
    {
        std::printf("usage: bench_runtime model.gguf [threads] [prompt_tokens] [steps] [parallel] [f16|q8] [metal] [draft]\n");
        return 2;
    }
    const int threads = argc > 2 ? std::atoi(argv[2]) : static_cast<int>(std::thread::hardware_concurrency());
    const long prompt = argc > 3 ? std::atol(argv[3]) : 128;
    const long steps = argc > 4 ? std::atol(argv[4]) : 32;
    const long parallel = argc > 5 ? std::atol(argv[5]) : 4;
    const kv_format format = argc > 6 && std::string(argv[6]) == "q8" ? kv_format::q8 : kv_format::f16;
    const bool metal = argc > 7 && std::string(argv[7]) == "metal";
    const long draft = argc > 8 ? std::atol(argv[8]) : 0;
    if (prompt < 1 || steps < 1 || parallel < 0 || draft < 0)
    {
        std::printf("bench_runtime: prompt_tokens and steps must be at least 1, parallel and draft at least 0\n");
        return 2;
    }

    auto file = std::make_shared<model_file>(argv[1]);
    const model_config cfg = read_model_config(*file);
    thread_pool pool(threads);
    // Les clés et valeurs du prompt et des étapes, et des séquences parallèles.
    const size_t per_token = 2 * static_cast<size_t>(cfg.n_layers) * static_cast<size_t>(cfg.n_kv_heads)
        * kv_row_bytes(format, cfg.head_dim);
    const size_t budget = std::max<size_t>(size_t(1) << 30, per_token * static_cast<size_t>(prompt + 2 * steps + 64
        + parallel * (64 + steps) + draft * steps + 2 * prompt + 2 * draft + 1024));
    cpu_runtime rt(file, cfg, pool, budget, 256, format);
    std::printf("%s\n", rt.description().c_str());
    std::unique_ptr<metal_device> gpu;
    if (metal)
    {
        std::string why;
        gpu = metal_device::open(why);
        if (!gpu)
        {
            std::printf("no GPU: %s\n", why.c_str());
            return 1;
        }
        // BENCH_GPU_CONTEXT : la longueur de contexte jusqu'à laquelle le GPU lit les prompts (2 048 par défaut, comme
        // le réglage gpu_prompt_context du service), pour mesurer au-delà.
        if (const char* c = std::getenv("BENCH_GPU_CONTEXT")) rt.set_gpu_prompts(24, std::atol(c));
        rt.set_gpu(*gpu, [](int, const std::string& m) { std::printf("%s\n", m.c_str()); });
        // La vérification du GPU avant les mesures, telle que le moteur la fait au chargement d'un
        // modèle.
        rt.check_gpu();
    }
    file->warm_up(false);

    // Prompt.
    std::vector<int> tokens(static_cast<size_t>(prompt));
    for (long i = 0; i < prompt; ++i) tokens[static_cast<size_t>(i)] = static_cast<int>((i * 7919 + 13) % cfg.vocab);
    std::vector<float> logits;
    forward_batch b;
    // Une première lecture à part (9.25.0), sur une séquence rendue aussitôt : elle amène en mémoire les poids que la
    // question touche, plusieurs secondes pour un modèle de 40 Go.  Le débit annoncé est celui de la lecture suivante, un
    // modèle déjà en service ; llama-bench fait de même.
    {
        const int cold = rt.create_sequence();
        rt.reserve_sequence(cold, prompt);
        b.tokens = tokens;
        b.segments.push_back({ cold, 0, prompt });
        b.logit_rows.push_back(prompt - 1);
        const auto t0 = clock_type::now();
        rt.forward(b, logits);
        const double cms = since(t0);
        std::printf("first read: %ld tokens in %.1f ms, %.1f tokens/s\n", prompt, cms, 1000.0 * prompt / cms);
        rt.release_sequence(cold);
        b.clear();
    }
    const int seq = rt.create_sequence();
    rt.reserve_sequence(seq, prompt + steps);
    b.tokens = tokens;
    b.segments.push_back({ seq, 0, prompt });
    b.logit_rows.push_back(prompt - 1);
    auto t = clock_type::now();
    rt.forward(b, logits);
    const double pms = since(t);
    std::printf("prompt: %ld tokens in %.1f ms, %.1f tokens/s\n", prompt, pms, 1000.0 * prompt / pms);

    // Étapes d'une seule séquence.
    t = clock_type::now();
    for (long s = 0; s < steps; ++s)
    {
        b.clear();
        b.tokens.push_back(static_cast<int>((s * 31 + 7) % cfg.vocab));
        b.segments.push_back({ seq, 0, 1 });
        b.logit_rows.push_back(0);
        rt.forward(b, logits);
    }
    const double sms = since(t) / steps;
    std::printf("generation: %.2f ms per token, %.1f tokens/s\n", sms, 1000.0 / sms);
    rt.release_sequence(seq);

    /*
        Une passe de draft tokens d'une *même* séquence, après le même prompt : c'est la forme qu'a la
        vérification d'un brouillon (décodage spéculatif), où un petit modèle propose draft tokens que le
        grand vérifie d'un coup.  Le chiffre qui compte est le rapport au temps d'une passe d'un token
        ci-dessus : s'il est bien inférieur à draft, la passe groupée partage son travail ; s'il en est
        proche, elle ne partage rien et le décodage spéculatif ne peut presque rien gagner.
    */
    if (draft > 1)
    {
        /*
            Le contrôle avant la mesure : les logits d'une passe de draft tokens doivent valoir ceux de
            draft passes d'un token sur le même contexte.  Rien ne le vérifiait, et il le faut : la passe
            groupée et les passes d'un token ne prennent pas les mêmes chemins dans le moteur, et un tampon
            trop petit donnerait un résultat faux **sans que rien n'échoue** — donc une mesure sans
            signification.  Les deux chemins ne somment pas dans le même ordre : on compare comme le
            contrôle du GPU le fait, par l'écart relatif et le token le plus probable.
        */
        std::vector<int> probe(static_cast<size_t>(draft));
        for (long k = 0; k < draft; ++k) probe[static_cast<size_t>(k)] = static_cast<int>((k * 7 + 7) % cfg.vocab);
        std::vector<float> grouped;
        for (int pass = 0; pass < 2; ++pass)
        {
            const int c = rt.create_sequence();
            rt.reserve_sequence(c, prompt + draft + 1);
            b.clear();
            b.tokens = tokens;
            b.segments.push_back({ c, 0, prompt });
            b.logit_rows.push_back(prompt - 1);
            rt.forward(b, logits);
            if (pass == 0)
            {
                // La passe groupée : les draft tokens d'un coup, un logit par position.
                b.clear();
                for (long k = 0; k < draft; ++k)
                {
                    b.tokens.push_back(probe[static_cast<size_t>(k)]);
                    b.logit_rows.push_back(k);
                }
                b.segments.push_back({ c, 0, draft });
                rt.forward(b, logits);
                grouped = logits;
            }
            else
            {
                // Les mêmes tokens un par un, et la comparaison position par position.
                double worst = 0;
                long same = 0;
                for (long k = 0; k < draft; ++k)
                {
                    b.clear();
                    b.tokens.push_back(probe[static_cast<size_t>(k)]);
                    b.segments.push_back({ c, 0, 1 });
                    b.logit_rows.push_back(0);
                    rt.forward(b, logits);
                    const float* g = grouped.data() + static_cast<size_t>(k) * static_cast<size_t>(cfg.vocab);
                    double span = 0, diff = 0;
                    long ag = 0, ao = 0;
                    for (long v = 0; v < cfg.vocab; ++v)
                    {
                        span = std::max(span, static_cast<double>(std::abs(g[v])));
                        diff = std::max(diff, static_cast<double>(std::abs(g[v] - logits[static_cast<size_t>(v)])));
                        if (g[v] > g[ag]) ag = v;
                        if (logits[static_cast<size_t>(v)] > logits[static_cast<size_t>(ao)]) ao = v;
                    }
                    if (ag == ao) ++same;
                    if (span > 0) worst = std::max(worst, diff / span);
                }
                std::printf("draft check: %ld of %ld positions agree on the most likely token, logits within"
                    " %.4f%%\n", same, draft, worst * 100.0);
                if (same != draft || worst > 0.05)
                {
                    std::printf("bench_runtime: the grouped pass disagrees with single-token passes;"
                        " the timings below would be meaningless\n");
                    return 1;
                }
            }
            rt.release_sequence(c);
        }

        const int d = rt.create_sequence();
        rt.reserve_sequence(d, prompt + draft * steps + 1);
        b.clear();
        b.tokens = tokens;
        b.segments.push_back({ d, 0, prompt });
        b.logit_rows.push_back(prompt - 1);
        rt.forward(b, logits);
        t = clock_type::now();
        for (long s = 0; s < steps; ++s)
        {
            b.clear();
            for (long k = 0; k < draft; ++k)
            {
                b.tokens.push_back(static_cast<int>((s * 31 + k * 7 + 7) % cfg.vocab));
                b.logit_rows.push_back(k);
            }
            b.segments.push_back({ d, 0, draft });
            rt.forward(b, logits);
        }
        const double dms = since(t) / steps;
        std::printf("draft pass, %ld tokens: %.2f ms per pass, %.2f ms per token, %.2f times a single-token"
            " step\n", draft, dms, dms / draft, dms / sms);
        rt.release_sequence(d);
    }

    // Plusieurs séquences qui avancent ensemble, chacune après les premiers tokens du prompt (64 au plus) : un
    // prompt plus court ne doit pas être lu au-delà de sa fin.
    const long head = std::min<long>(64, prompt);
    std::vector<int> seqs;
    for (long p = 0; p < parallel; ++p)
    {
        const int s = rt.create_sequence();
        rt.reserve_sequence(s, head + steps);
        b.clear();
        b.tokens.assign(tokens.begin(), tokens.begin() + head);
        b.segments.push_back({ s, 0, head });
        b.logit_rows.push_back(head - 1);
        rt.forward(b, logits);
        seqs.push_back(s);
    }
    t = clock_type::now();
    for (long s = 0; s < steps; ++s)
    {
        b.clear();
        for (long p = 0; p < parallel; ++p)
        {
            b.tokens.push_back(static_cast<int>((s * 31 + p) % cfg.vocab));
            b.segments.push_back({ seqs[static_cast<size_t>(p)], p, 1 });
            b.logit_rows.push_back(p);
        }
        rt.forward(b, logits);
    }
    const double bms = since(t) / steps;
    std::printf("batched generation, %ld sequences: %.2f ms per step, %.1f tokens/s in total\n",
        parallel, bms, 1000.0 * parallel / bms);
    return 0;
}
