// Copyright (C) 2026 Cydral Technology (cydraltechnology@gmail.com)
// License: Boost Software License   See LICENSE.txt for the full license.
// Repris de dlib (dlib/crypto/secure_random.h) le 2026-12-02 (phase 2 de la fusion, docs/pseudalis/fusion-plan.md) : la copie du
// moteur de Pseudalis, dans l'espace de noms psd, la seule qui vit pour lui ; dlib garde la sienne.
#ifndef PSD_SECURE_RANDOM_H_
#define PSD_SECURE_RANDOM_H_


#include <cstddef>
#include <string>
#include "crypto_utils.h"

// Les octets d'arc4random_buf, que macOS tire de son propre générateur.
#include <stdlib.h>

namespace psd
{

// ----------------------------------------------------------------------------------------

    inline void generate_secure_random_bytes(
        void* buffer,
        std::size_t size
    )
    {
        if (size == 0)
            return;
#ifdef PSEUDALIS_JUDGE_BUILD
        /*
            Le moteur du juge seulement (cible pseudalis-engine-juge, étape 2.1) : une suite figée (splitmix64 à
            partir d'une graine constante), la même que celle de dlib/crypto/secure_random.h sous
            PSEUDALIS_DETERMINISTIC_RANDOM_FOR_TESTS, pour que deux moteurs donnent les mêmes octets.  Jamais dans un
            vrai moteur (engine_api.cpp refuse de compiler sans PSEUDALIS_JUDGE_BUILD) : ces octets n'ont rien de
            hasardeux.
        */
        static unsigned long long state = 0x9E3779B97F4A7C15ull;
        unsigned char* out = static_cast<unsigned char*>(buffer);
        for (std::size_t i = 0; i < size; ++i)
        {
            unsigned long long z = (state += 0x9E3779B97F4A7C15ull);
            z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
            z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
            out[i] = static_cast<unsigned char>(z ^ (z >> 31));
        }
#else
        arc4random_buf(buffer, size);
#endif
    }

    inline std::string generate_secure_random_bytes(
        std::size_t size
    )
    {
        std::string out(size, '\0');
        if (size > 0)
            generate_secure_random_bytes(&out[0], size);
        return out;
    }

// ----------------------------------------------------------------------------------------

}

#endif // PSD_SECURE_RANDOM_H_
