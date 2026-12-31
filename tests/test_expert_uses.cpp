// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.

/*
    La carte des experts du tableau de bord (model_runtime::watch_experts()) sur le GPU, avec un modèle à experts :

        test_expert_uses model.gguf [étapes=64] [tours=6]

    Les mêmes étapes d'écriture sont refaites sans, puis avec le suivi, en alternance : les logits doivent être les mêmes
    bit à bit, et chaque couche doit compter jetons x experts par jeton.  Affiche aussi le temps médian d'une étape.
*/
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <numeric>
#include <string>
#include <thread>
#include <vector>

#include "../engine/cpu_runtime.h"
#include "../engine/metal_device.h"
#include "../engine/model_config.h"
#include "../engine/model_file.h"
#include "../engine/thread_pool.h"

using namespace gulliver;

static int failures = 0;
static void check(bool ok, const std::string& what)
{
    std::printf("%s   %s\n", ok ? "ok  " : "FAIL", what.c_str());
    if (!ok) ++failures;
}

int main(int argc, char** argv)
{
    if (argc < 2) { std::printf("usage: test_expert_uses model.gguf [steps=64] [rounds=6]\n"); return 2; }
    const long steps = argc > 2 ? std::atol(argv[2]) : 64, rounds = argc > 3 ? std::atol(argv[3]) : 6, prompt = 32;
    auto file = std::make_shared<model_file>(argv[1]);
    const model_config cfg = read_model_config(*file);
    if (!cfg.is_moe()) { std::printf("this model has no experts\n"); return 2; }
    thread_pool pool(static_cast<int>(std::thread::hardware_concurrency()));
    cpu_runtime rt(file, cfg, pool, size_t(1) << 30, 256, kv_format::q8);
    std::string why;
    auto gpu = metal_device::open(why);
    if (!gpu) { std::printf("no GPU: %s\n", why.c_str()); return 1; }
    rt.set_gpu_prompts(24, 4096);
    rt.set_gpu(*gpu, [](int, const std::string& m) { std::printf("%s\n", m.c_str()); });
    rt.check_gpu();
    if (rt.gpu_use().state != "on") { std::printf("the GPU does not run this model: %s\n", rt.gpu_use().reason.c_str()); return 2; }
    file->warm_up(false);

    const size_t E = static_cast<size_t>(cfg.n_experts);
    std::vector<float> reference[2];
    std::vector<double> times[2];
    // Une passe d'un jeton, puis une de quatre (la vérification d'un brouillon) : deux tailles d'étape.
    for (const long group : { 1L, 4L })
    {
        reference[0].clear();
        std::vector<uint32_t> before = rt.expert_uses();
        long watched = 0;
        bool same = true;
        for (long r = 0; r < 2 * rounds; ++r)
        {
            const bool on = r % 2 == 1;
            rt.watch_experts(on);
            const int seq = rt.create_sequence();
            rt.reserve_sequence(seq, prompt + steps + group);
            forward_batch b;
            std::vector<float> logits, all;
            for (long i = 0; i < prompt; ++i) b.tokens.push_back(static_cast<int>(1000 + 37 * i));
            b.segments.push_back({ seq, 0, prompt });
            b.logit_rows.push_back(prompt - 1);
            rt.forward(b, logits);
            for (long s = 0; s < steps; s += group)
            {
                b.clear();
                for (long k = 0; k < group; ++k) b.tokens.push_back(static_cast<int>(2000 + 53 * (s + k)));
                b.segments.push_back({ seq, 0, group });
                b.logit_rows.push_back(group - 1);
                const auto t0 = std::chrono::steady_clock::now();
                rt.forward(b, logits);
                if (group == 1)
                    times[on].push_back(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
                all.insert(all.end(), logits.begin(), logits.end());
                if (on) watched += group;
            }
            rt.release_sequence(seq);
            if (r == 0) reference[0] = all;
            else same = same && all.size() == reference[0].size()
                && std::memcmp(all.data(), reference[0].data(), all.size() * sizeof(float)) == 0;
        }
        const std::string size = " (steps of " + std::to_string(group) + ")";
        check(same, "the logits are the same bit for bit with and without the counts" + size);
        const std::vector<uint32_t>& uses = rt.expert_uses();
        bool right = uses.size() == static_cast<size_t>(cfg.n_layers) * E;
        before.resize(uses.size(), 0);
        for (long li = 0; right && li < cfg.n_layers; ++li)
        {
            long long sum = 0;
            for (size_t e = 0; e < E; ++e) sum += uses[static_cast<size_t>(li) * E + e] - before[static_cast<size_t>(li) * E + e];
            right = sum == (cfg.moe_layer(li) ? watched * cfg.n_experts_used : 0);
        }
        check(right, "each layer counts tokens x experts per token, and nothing unwatched" + size);
    }
    for (auto& t : times) std::sort(t.begin(), t.end());
    const double off = times[0][times[0].size() / 2], on = times[1][times[1].size() / 2];
    std::printf("median step: %.3f ms without, %.3f ms with (%+.2f %%)\n", off, on, 100 * (on / off - 1));
    std::printf(failures ? "%d failed\n" : "all checks passed\n", failures);
    return failures ? 1 : 0;
}
