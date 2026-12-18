// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.
/*
    L'apprenti : un petit modèle qui écrit d'avance les tokens d'un grand modèle de même vocabulaire, que le grand
    vérifie d'une seule passe (décodage spéculatif).  Ce programme mesure, sans toucher au moteur, ce que l'apprenti
    ferait gagner (fork pour macOS, 2026-12-03, étape 1 du sujet « un apprenti pour Gulliver ») :

        apprenti_runtime grand.gguf apprenti.gguf questions.txt [k=4] [tokens=200] [questions=0]

    Chaque ligne de questions.txt est une question, rendue avec le format de discussion du grand modèle.  Pour chacune,
    la réponse est écrite deux fois, en tirage glouton (le token le plus probable) : par le grand modèle seul, un token
    par passe ; puis avec l'apprenti, qui propose k tokens que le grand vérifie en une passe de k + 1 tokens.  Les deux
    réponses doivent être identiques (le grand garde le dernier mot) ; le programme compte les tokens proposés et
    gardés, et compare les vitesses.  Les deux modèles tournent sur le GPU.  Le code de sortie est le nombre de
    réponses qui diffèrent.
*/

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <functional>
#include <memory>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#include "../common/gguf_reader.h"
#include "../engine/chat_format.h"
#include "../engine/cpu_runtime.h"
#include "../engine/hf_tokenizer.h"
#include "../engine/metal_device.h"
#include "../engine/model_config.h"
#include "../engine/model_file.h"
#include "../engine/thread_pool.h"

using namespace gulliver;

namespace
{
    using clock_type = std::chrono::steady_clock;

    double seconds_since(clock_type::time_point t)
    {
        return std::chrono::duration<double>(clock_type::now() - t).count();
    }

    // Un modèle chargé sur le GPU, avec son tokenizer et ses tokens de fin.
    struct modele
    {
        std::shared_ptr<model_file> file;
        model_config cfg;
        hf_tokenizer tok;
        std::unique_ptr<chat_format> format;
        std::unique_ptr<cpu_runtime> rt;
        std::vector<int> stops;

        modele(const char* path, thread_pool& pool, metal_device& gpu, long context)
        {
            {
                gguf_reader g(path);
                tok.load_from_gguf(g);
            }
            file = std::make_shared<model_file>(path);
            cfg = read_model_config(*file);
            const size_t per_token = 2 * static_cast<size_t>(cfg.n_layers) * static_cast<size_t>(cfg.n_kv_heads)
                * kv_row_bytes(kv_format::f16, cfg.head_dim);
            rt = std::make_unique<cpu_runtime>(file, cfg, pool,
                std::max<size_t>(size_t(1) << 30, per_token * static_cast<size_t>(context + 1024)), 256, kv_format::f16);
            rt->set_gpu_prompts(24, context + 64);
            rt->set_gpu(gpu, [](int, const std::string& m) { std::printf("%s\n", m.c_str()); });
            rt->check_gpu();
            file->warm_up(false);
            format = chat_format::detect(tok, cfg.chat_template);
            stops = format->stop_tokens();
            if (tok.eos_id() >= 0) stops.push_back(tok.eos_id());
        }

        bool stop(int t) const { return std::find(stops.begin(), stops.end(), t) != stops.end(); }

        // Donne tokens à la séquence seq et rend le token le plus probable après chacune des rows dernières positions.
        std::vector<int> pass(int seq, const std::vector<int>& tokens, long rows)
        {
            forward_batch b;
            b.tokens = tokens;
            const long n = static_cast<long>(tokens.size());
            // Un retour en arrière (truncate_sequence) rend les blocs en trop : chaque passe réserve sa place, comme
            // le moteur avant chaque étape.
            if (!rt->reserve_sequence(seq, rt->sequence_length(seq) + n))
                throw std::runtime_error("apprenti_runtime: no room for the keys and values");
            b.segments.push_back({ seq, 0, n });
            for (long i = n - rows; i < n; ++i) b.logit_rows.push_back(i);
            rt->forward(b, logits);
            const long V = cfg.vocab;
            std::vector<int> best(static_cast<size_t>(rows));
            for (long r = 0; r < rows; ++r)
            {
                const float* row = logits.data() + r * V;
                best[static_cast<size_t>(r)] = static_cast<int>(std::max_element(row, row + V) - row);
            }
            return best;
        }

        std::vector<float> logits;
    };

    // Les tokens d'un prompt lu d'un coup, en passes d'au plus 512 tokens ; rend le token suivant.
    int prefill(modele& m, int seq, const std::vector<int>& prompt)
    {
        int next = -1;
        for (size_t i = 0; i < prompt.size(); i += 512)
        {
            const size_t end = std::min(prompt.size(), i + 512);
            next = m.pass(seq, std::vector<int>(prompt.begin() + static_cast<long>(i), prompt.begin() + static_cast<long>(end)), 1)[0];
        }
        return next;
    }
}

int main(int argc, char** argv)
{
    if (argc < 4)
    {
        std::printf("usage: apprenti_runtime grand.gguf apprenti.gguf questions.txt [k=4] [tokens=200] [questions=0]\n");
        return 2;
    }
    const long k = argc > 4 ? std::atol(argv[4]) : 4;
    const long max_new = argc > 5 ? std::atol(argv[5]) : 200;
    long max_questions = argc > 6 ? std::atol(argv[6]) : 0;
    if (k < 1 || k + 1 > static_cast<long>(metal_device::max_tokens))
    {
        std::printf("k must be between 1 and %u\n", metal_device::max_tokens - 1);
        return 2;
    }
    std::vector<std::string> questions;
    {
        std::ifstream in(argv[3]);
        if (!in) { std::printf("cannot read %s\n", argv[3]); return 2; }
        for (std::string line; std::getline(in, line);)
            if (!line.empty()) questions.push_back(line);
    }
    if (max_questions <= 0 || max_questions > static_cast<long>(questions.size()))
        max_questions = static_cast<long>(questions.size());

    std::string why;
    std::unique_ptr<metal_device> gpu = metal_device::open(why);
    if (!gpu) { std::printf("no GPU: %s\n", why.c_str()); return 1; }
    thread_pool pool(static_cast<int>(std::thread::hardware_concurrency()));
    const long context = 4096;
    modele grand(argv[1], pool, *gpu, context);
    modele apprenti(argv[2], pool, *gpu, context);
    std::printf("grand: %s\napprenti: %s\n", grand.rt->description().c_str(), apprenti.rt->description().c_str());
    if (grand.cfg.vocab != apprenti.cfg.vocab)
        std::printf("note: vocabularies of %ld and %ld tokens; only the shared ids can match\n",
                    grand.cfg.vocab, apprenti.cfg.vocab);

    double t_seul = 0, t_duo = 0;
    long n_seul = 0, n_duo = 0, proposed = 0, kept = 0, passes = 0, differ = 0;
    // Combien de tours ont vu 0, 1, ... k propositions acceptées : ce que vaudrait un brouillon
    // préparé d'avance, qui parie sur l'acceptation de toutes (piste I8, mesure 95).
    std::vector<long> hist(static_cast<size_t>(k) + 1, 0);
    for (long q = 0; q < max_questions; ++q)
    {
        std::vector<chat_message> messages(1);
        messages[0].role = "user";
        messages[0].content = questions[static_cast<size_t>(q)];
        render_options opt;
        current_dates(opt);
        std::vector<prompt_piece> pieces;
        grand.format->render(messages, opt, pieces);
        const std::vector<int> prompt = chat_format::tokenize(grand.tok, pieces);

        // 1. Le grand modèle seul, un token par passe.
        std::vector<int> seul;
        {
            const int seq = grand.rt->create_sequence();
            grand.rt->reserve_sequence(seq, static_cast<long>(prompt.size()) + max_new + k + 2);
            int next = prefill(grand, seq, prompt);
            const auto t0 = clock_type::now();
            while (static_cast<long>(seul.size()) < max_new && !grand.stop(next))
            {
                seul.push_back(next);
                next = grand.pass(seq, { next }, 1)[0];
            }
            t_seul += seconds_since(t0);
            n_seul += static_cast<long>(seul.size());
            grand.rt->release_sequence(seq);
        }

        // 2. Le duo : l'apprenti propose k tokens, le grand les vérifie en une passe.
        std::vector<int> duo;
        {
            const int gs = grand.rt->create_sequence();
            const int as = apprenti.rt->create_sequence();
            const long room = static_cast<long>(prompt.size()) + max_new + k + 2;
            grand.rt->reserve_sequence(gs, room);
            apprenti.rt->reserve_sequence(as, room);
            // ctx : le prompt et la réponse ; le grand a lu tout ctx sauf son dernier token, l'apprenti alen tokens.
            std::vector<int> ctx(prompt.begin(), prompt.end() - 1);
            prefill(apprenti, as, ctx);
            long alen = static_cast<long>(ctx.size());
            int next = prefill(grand, gs, prompt);
            ctx.push_back(prompt.back());
            const auto t0 = clock_type::now();
            bool done = grand.stop(next);
            while (!done && static_cast<long>(duo.size()) < max_new)
            {
                duo.push_back(next);
                ctx.push_back(next);
                // L'apprenti lit ce qui lui manque de ctx, puis écrit k tokens d'avance.
                std::vector<int> draft;
                int guess = apprenti.pass(as, std::vector<int>(ctx.begin() + alen, ctx.end()), 1)[0];
                const long before = static_cast<long>(ctx.size());
                for (long i = 0; i < k; ++i)
                {
                    draft.push_back(guess);
                    if (i + 1 < k) guess = apprenti.pass(as, { guess }, 1)[0];
                }
                // Le grand lit le dernier token et le brouillon, et rend son token après chacun.
                std::vector<int> fed(1, next);
                fed.insert(fed.end(), draft.begin(), draft.end());
                const long base = grand.rt->sequence_length(gs);
                const std::vector<int> best = grand.pass(gs, fed, k + 1);
                ++passes;
                long ok = 0;
                while (ok < k && best[static_cast<size_t>(ok)] == draft[static_cast<size_t>(ok)]) ++ok;
                proposed += k;
                kept += ok;
                ++hist[static_cast<size_t>(ok)];
                grand.rt->truncate_sequence(gs, base + 1 + ok);
                for (long i = 0; i < ok && !done; ++i)
                {
                    const int t = draft[static_cast<size_t>(i)];
                    if (grand.stop(t) || static_cast<long>(duo.size()) >= max_new) { done = true; break; }
                    duo.push_back(t);
                    ctx.push_back(t);
                }
                next = best[static_cast<size_t>(ok)];
                // ctx garde le token suivant à part : le grand a lu tout ctx, l'apprenti ses tokens justes.
                if (done) break;
                if (grand.stop(next)) done = true;
                // L'apprenti a lu ctx jusqu'à before puis k - 1 tokens du brouillon, dont ok au plus sont justes.
                alen = std::min(before + k - 1, before + ok);
                apprenti.rt->truncate_sequence(as, alen);
            }
            t_duo += seconds_since(t0);
            n_duo += static_cast<long>(duo.size());
            grand.rt->release_sequence(gs);
            apprenti.rt->release_sequence(as);
        }
        const bool same = seul == duo;
        if (!same) ++differ;
        std::printf("[%ld] %zu tokens, %s ; kept so far %.1f %% of the proposals\n", q + 1, duo.size(),
                    same ? "same answer" : "ANSWERS DIFFER", proposed ? 100.0 * kept / proposed : 0.0);
        if (!same)
        {
            /*
                Le premier token qui diffère, et l'écart entre les deux logits les plus hauts du grand modèle à cette
                place, relu d'un coup : un écart minuscule dit une quasi-égalité que les arrondis d'une passe de
                plusieurs tokens font basculer, pas une erreur de l'apprenti.
            */
            size_t p = 0;
            while (p < seul.size() && p < duo.size() && seul[p] == duo[p]) ++p;
            std::vector<int> head(prompt);
            head.insert(head.end(), seul.begin(), seul.begin() + static_cast<long>(p));
            const int seq = grand.rt->create_sequence();
            prefill(grand, seq, head);
            const float* row = grand.logits.data();
            std::vector<float> top(row, row + grand.cfg.vocab);
            std::partial_sort(top.begin(), top.begin() + 2, top.end(), std::greater<float>());
            grand.rt->release_sequence(seq);
            auto text = [&](const std::vector<int>& v) {
                return p < v.size() ? "'" + grand.tok.token_bytes(v[p]) + "'" : std::string("(end)");
            };
            std::printf("    first difference at token %zu: alone %s, with the apprentice %s; gap between the two "
                        "best logits there: %.4f\n", p, text(seul).c_str(), text(duo).c_str(),
                        static_cast<double>(top[0] - top[1]));
        }
        std::fflush(stdout);
    }
    std::printf("questions: %ld, k: %ld\n", max_questions, k);
    std::printf("large model alone: %ld tokens in %.2f s, %.1f tokens/s\n", n_seul, t_seul, n_seul / t_seul);
    std::printf("with the apprentice: %ld tokens in %.2f s, %.1f tokens/s (x%.2f)\n", n_duo, t_duo, n_duo / t_duo,
                (n_duo / t_duo) / (n_seul / t_seul));
    std::printf("proposals kept: %ld of %ld (%.1f %%), %.2f tokens per pass of the large model\n", kept, proposed,
                100.0 * kept / std::max<long>(1, proposed), static_cast<double>(n_duo) / std::max<long>(1, passes));
    std::printf("accepted per pass:");
    for (size_t i = 0; i < hist.size(); ++i)
        std::printf(" %zu:%ld (%.1f %%)", i, hist[i], 100.0 * hist[i] / std::max<long>(1, passes));
    std::printf("\n  all %ld accepted: %.1f %% of the passes\n", k,
                100.0 * hist.back() / std::max<long>(1, passes));
    std::printf("answers that differ: %ld\n", differ);
    return static_cast<int>(differ);
}
