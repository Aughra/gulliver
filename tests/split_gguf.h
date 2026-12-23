// Copyright (C) 2026  papy cyber
//
// Coupe un petit modèle d'essai en tomes, comme les modèles publiés en plusieurs fichiers.
#ifndef GULLIVER_TESTS_SPLIT_GGUF_H_
#define GULLIVER_TESTS_SPLIT_GGUF_H_

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "../common/gguf_reader.h"
#include "tiny_gguf.h"

namespace gulliver_test
{
    // Une partie d'un modèle coupé en plusieurs fichiers : les tenseurs [first, last) du modèle entier.
    struct split_values { uint64_t no = 0, count = 0, tensors = 0; };

    inline std::vector<unsigned char> make_part(const tiny_gguf& model, size_t first, size_t last, const split_values& v)
    {
        const gulliver::gguf_reader g(model.bytes.data(), model.bytes.size());
        std::vector<unsigned char> b;
        auto number = [&](uint64_t x, size_t bytes) {
            for (size_t i = 0; i < bytes; ++i) b.push_back(static_cast<unsigned char>(x >> (8 * i)));
        };
        auto text = [&](const std::string& s) {
            number(s.size(), 8);
            b.insert(b.end(), s.begin(), s.end());
        };
        number(0x46554747u, 4);
        number(3, 4);
        number(last - first, 8);
        uint64_t kv = 0;
        for (size_t i = 0; i < 8; ++i) kv |= static_cast<uint64_t>(model.bytes[16 + i]) << (8 * i);
        // Seule la première partie porte les métadonnées du modèle.
        number(v.no == 0 ? kv + 3 : 3, 8);
        if (v.no == 0)
            b.insert(b.end(), model.bytes.begin() + 24, model.bytes.begin()
                + static_cast<std::ptrdiff_t>(model.find("length name token_embd.weight")->offset));
        text("split.no"); number(2, 4); number(v.no, 2);
        text("split.count"); number(2, 4); number(v.count, 2);
        text("split.tensors.count"); number(5, 4); number(v.tensors, 4);
        const auto& list = g.tensors();
        const uint64_t base = first < last ? list[first].offset : 0;
        uint64_t end = base;
        for (size_t t = first; t < last; ++t)
        {
            text(list[t].name);
            number(list[t].dims.size(), 4);
            for (uint64_t d : list[t].dims) number(d, 8);
            number(static_cast<uint64_t>(list[t].type), 4);
            number(list[t].offset - base, 8);
            end = list[t].offset + list[t].nbytes;
        }
        while (b.size() % 32 != 0) b.push_back(0);
        b.insert(b.end(), model.bytes.begin() + static_cast<std::ptrdiff_t>(model.header_end + base),
            model.bytes.begin() + static_cast<std::ptrdiff_t>(model.header_end + end));
        return b;
    }
}

#endif // GULLIVER_TESTS_SPLIT_GGUF_H_
