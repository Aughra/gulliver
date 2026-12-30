// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.

/*
    L'avis sur un modèle calculé par le service (host/model_assess.h, Gulliver 9.5.0).

        test_model_assess              quelques contrôles
        test_model_assess cas.json     [{m, ram}...] -> les avis en JSON sur la sortie, pour les comparer à
                                       l'ancienne fonction de la page (assess de web/js/models.js)
*/

#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>

#include "../host/model_assess.h"

using namespace gulliver;

static int failures = 0;

static void check(bool ok, const char* what)
{
    std::printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) ++failures;
}

static json model(const char* id, const char* arch, const char* quantization, double size, double total = 0)
{
    json m = json::object();
    m["id"] = id;
    m["arch"] = arch;
    m["quantization"] = quantization;
    m["size"] = size;
    if (total > 0) m["total_size"] = total;
    return m;
}

int main(int argc, char** argv)
{
    if (argc > 1)
    {
        std::ifstream in(argv[1], std::ios::binary);
        const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        json cases;
        if (!json::parse(text, cases) || !cases.is_array())
        {
            std::fprintf(stderr, "test_model_assess: unreadable %s\n", argv[1]);
            return 2;
        }
        json out = json::array();
        for (const auto& c : cases.elements())
            out.push_back(assess_model(c["m"], static_cast<uint64_t>(c["ram"].as_double(0))));
        std::printf("%s\n", out.dump().c_str());
        return 0;
    }

    const uint64_t ram = 64ull << 30;
    check(model_is_moe("qwen3-30b-a3b-instruct", "qwen3") && model_is_moe("x", "granitemoe")
        && !model_is_moe("qwen3-30b-a3bx", "qwen3") && !model_is_moe("gemma-3-12b", "gemma3"),
        "a mixture of experts is told by -a<n>b as a whole word, or moe in its architecture");
    check(model_on_gpu("qwen3", "Q4_K_M", false) && !model_on_gpu("qwen3", "Q8_0", false)
        && model_on_gpu("qwen35", "Q8_0", false) && !model_on_gpu("gemma4", "Q4_K_M", true)
        && model_on_gpu("qwen4exp", "Q4_K_M", true) && model_on_gpu("qwen4exp", "IQ4_XS", true)
        && model_on_gpu("nemochonk", "IQ3_XXS", true) && !model_on_gpu("nemochonk", "IQ1_S", true)
        && !model_on_gpu("qwen3moe", "IQ3_XXS", true) && model_is_moe("mistral 5", "nemochonk")
        && model_on_gpu("olala", "Q6_K", true) && model_is_moe("olala 1.0 mini", "olala"),
        "the Metal kernels take Q4_K and Q6_K, more for Qwen 3.5, Qwen 4, LFM2, Mistral 5, Olala and the experts, not Gemma 4 experts");
    check(gib_text(64.0 * 1073741824) == "64 Go" && gib_text(23.5 * 1073741824) == "23,5 Go",
        "sizes are written the French way");

    const json small = assess_model(model("qwen3-4b", "qwen3", "Q4_K_M", 2.5e9), ram);
    check(small["level"].as_string() == "conseille" && small["gpu"].as_bool(false) && small["speed"].is_number(),
        "a small model on the GPU is advised, with an estimated speed");
    const json big = assess_model(model("llama-70b", "llama", "Q4_K_M", 40e9), ram);
    check(big["level"].as_string() == "deconseille"
        && big["reason"].as_string() == "occupe plus de la moitié de la mémoire du Mac (64 Go)",
        "a model over half the memory is advised against");
    const json moe = assess_model(model("gemma-4-26b-a4b", "gemma4", "Q4_K_M", 16e9), ram);
    check(moe["level"].as_string() == "possible" && moe["speed"].is_null() && !moe["gpu"].as_bool(true),
        "a mixture of experts off the GPU is possible, with no speed estimate");
    const json slow = assess_model(model("mistral-8b", "llama", "Q8_0", 9e9), ram);
    check(slow["level"].as_string() == "possible"
        && slow["reason"].as_string() == "plus lent : environ 5 tokens/s attendus",
        "a slow model on the processor is possible, with its speed");
    const json unknown = assess_model(model("qwen3-4b", "qwen3", "Q4_K_M", 2.5e9), 0);
    check(unknown["level"].as_string() == "inconnu", "without the memory of the Mac the advice is unknown");

    const uint64_t gb = 1000000000;
    check(!model_fits(41 * gb, 25 * gb, ram) && !model_fits(25 * gb, 25 * gb, ram) && model_fits(42 * gb, 6 * gb, ram)
        && model_fits(41 * gb, 25 * gb, 0), "a model is refused only when it overflows the memory with the others");
    check(model_fits(48 * gb, 0, ram) && !model_fits(49 * gb, 0, ram),
        "a model alone is refused over 70% of the memory");

    std::printf(failures ? "%d check(s) failed\n" : "all checks passed\n", failures);
    return failures ? 1 : 0;
}
