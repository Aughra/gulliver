// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.

/*
    Les primitives de chiffrement de Pseudalis venues de macOS (host/keys.cpp, Pseudalis 3.5.0) : AES-256-CTR,
    HMAC-SHA-256, HKDF-SHA-256, sur des entrées au hasard de toutes tailles ; et l'encodage base64 de host/crypto.cpp
    (3.6.0).  Jusqu'à Pseudalis 4.0.7, chaque résultat était comparé à celui de dlib (AES, HMAC, HKDF) et de Mbed TLS
    (base64) qu'elles remplacent ; depuis la phase 3 de la fusion (étape 3.2), le test garde l'empreinte de leurs
    résultats sur les mêmes entrées (tests/empreinte.h), relevée par ce test compilé contre eux.  Les octets doivent
    être identiques : la clé maîtresse, le coffre et les pseudonymes déjà donnés en dépendent.

        test_pseudalis_crypto [dossier des clés]   avec un dossier, vérifie aussi la dérivation de sa clé maîtresse, sans
                                         rien afficher d'elle
*/

#include <cstdio>
#include <random>
#include <string>

#include "../../host/crypto.h"
#include "../host/keys.h"
#include "empreinte.h"

using namespace gulliver;
using namespace gulliver::pseudalis;

namespace
{
    // L'empreinte des résultats de dlib et de Mbed TLS (Pseudalis 4.0.7, dlib du dépôt).
    const char* const reference = "8eae6c1b8770df45413bef04b0b0ee7f62fb05ef974c81b77d34c079374212cb";
}

int main(int argc, char** argv)
{
    std::mt19937_64 rng(20261201);
    const auto bytes = [&](size_t n) {
        std::string s(n, '\0');
        for (char& c : s) c = static_cast<char>(rng());
        return s;
    };
    pseudalis_tests::empreinte results;
    for (int i = 0; i < 3000; ++i)
    {
        const std::string key = bytes(32), data = bytes(rng() % 300);
        std::string iv = bytes(16);
        // Des compteurs proches de leur retenue, pour que l'incrément traverse plusieurs octets.
        if (i % 7 == 0) for (int k = 8; k < 16; ++k) iv[k] = '\xff';
        results.add("aes-ctr", aes256_ctr(key, iv, data));
        const std::string mac_key = bytes(rng() % 100);
        results.add("hmac", hmac_sha256(mac_key, data));
        const std::string salt = i % 5 == 0 ? std::string() : bytes(rng() % 40), info = bytes(rng() % 30);
        const size_t length = 1 + rng() % 100;
        results.add("hkdf", hkdf_sha256(data, salt, info, length));
        results.add("base64", base64_encode(data));
    }
    int failures = 0;
    const long kept = results.count();
    const std::string found = results.hex();
    std::printf("%ld results, fingerprint %s\n", kept, found.c_str());
    if (found != reference)
    {
        std::printf("FAIL the fingerprint differs from the one of dlib and Mbed TLS (%s)\n", reference);
        ++failures;
    }
    if (argc > 1)
    {
        std::string master, error;
        bool created = false;
        if (!load_master_key(argv[1], master, created, error) || created)
        {
            std::printf("FAIL the master key of the folder cannot be read\n");
            return 1;
        }
        // Les clés dérivées comme avant (HKDF de la clé maîtresse, aux mêmes noms), par le HKDF vérifié ci-dessus.
        const key_set now = derive_keys(master);
        const char* const salt = "Pseudalis key derivation 1";
        const bool same = now.pseudonymization == hkdf_sha256(master, salt, "pseudonymization", 32)
            && now.vault_encryption == hkdf_sha256(master, salt, "vault encryption", 32)
            && now.vault_authentication == hkdf_sha256(master, salt, "vault authentication", 32);
        wipe(master);
        std::printf("%s the keys derived from the real master key\n", same ? "ok  " : "FAIL");
        failures += !same;
    }
    if (failures) return 1;
    std::printf("all checks passed\n");
    return 0;
}
