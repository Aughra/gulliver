// Copyright (C) 2026 Cydral Technology (cydraltechnology@gmail.com)
// License: Boost Software License   See LICENSE.txt for the full license.
// memset_s, qui efface un secret sans que le compilateur puisse retirer l'écriture.
#define __STDC_WANT_LIB_EXT1__ 1
#include "keys.h"

#include <stdexcept>
#include <string.h>
#include <algorithm>
#include <array>

#include <cstring>

#include <CommonCrypto/CommonCryptor.h>
#include <CommonCrypto/CommonHMAC.h>
#include <Security/SecRandom.h>

#include "../../common/json.h"
#include "../common/commun.h"
#include "../../host/crypto.h"

namespace gulliver::pseudalis
{
    namespace
    {
        const char* const salt = "Pseudalis key derivation 1";

        std::string key_path(const std::string& dir)
        {
            return join_path(dir, "master.key");
        }

    }

    /*
        Les primitives de chiffrement viennent de macOS depuis Pseudalis 3.5.0 (CommonCrypto et Security, à la place de
        dlib/crypto) : mêmes algorithmes, mêmes octets (comparés à dlib sur des milliers d'entrées au hasard), pour que
        la clé maîtresse, le coffre et les pseudonymes déjà donnés restent lisibles.
    */
    void secure_wipe(void* p, size_t n)
    {
        if (n) memset_s(p, n, 0, n);
    }

    std::string secure_random_bytes(size_t n)
    {
        std::string out(n, '\0');
        if (n && SecRandomCopyBytes(kSecRandomDefault, n, &out[0]) != errSecSuccess)
            throw std::runtime_error("the system random generator failed");
        return out;
    }

    std::string to_hex(const std::string& bytes)
    {
        static const char digits[] = "0123456789abcdef";
        std::string out;
        out.reserve(bytes.size() * 2);
        for (unsigned char c : bytes)
        {
            out += digits[c >> 4];
            out += digits[c & 15];
        }
        return out;
    }

    // HKDF-SHA-256 (RFC 5869), un sel vide valant 32 octets nuls, comme dlib::hkdf_sha256.
    std::string hkdf_sha256(const std::string& ikm, const std::string& salt, const std::string& info, size_t length)
    {
        const std::string effective_salt = salt.empty() ? std::string(32, '\0') : salt;
        std::string prk = hmac_sha256(effective_salt, ikm);
        std::string okm, t;
        unsigned char counter = 1;
        while (okm.size() < length)
        {
            std::string message = t + info;
            message += static_cast<char>(counter);
            t = hmac_sha256(prk, message);
            wipe(message);
            okm.append(t, 0, std::min(t.size(), length - okm.size()));
            ++counter;
        }
        wipe(prk);
        wipe(t);
        return okm;
    }

    void wipe(std::string& s)
    {
        if (!s.empty()) secure_wipe(&s[0], s.size());
        s.clear();
    }

    void aes256_ctr_into(const std::string& key, const char* iv, const char* in, char* out, size_t size)
    {
        CCCryptorRef aes = nullptr;
        if (CCCryptorCreate(kCCEncrypt, kCCAlgorithmAES, kCCOptionECBMode, key.data(), key.size(), nullptr, &aes) != kCCSuccess)
            throw std::runtime_error("AES-256 is not available");
        unsigned char counter[16], stream[16];
        for (int k = 0; k < 16; ++k) counter[k] = static_cast<unsigned char>(iv[k]);
        for (size_t at = 0; at < size; at += 16)
        {
            size_t moved = 0;
            CCCryptorUpdate(aes, counter, 16, stream, 16, &moved);
            const size_t n = std::min<size_t>(16, size - at);
            for (size_t k = 0; k < n; ++k)
                out[at + k] = static_cast<char>(static_cast<unsigned char>(in[at + k]) ^ stream[k]);
            for (int k = 15; k >= 0 && ++counter[k] == 0; --k) {}
        }
        secure_wipe(stream, sizeof(stream));
        CCCryptorRelease(aes);
    }

    std::string aes256_ctr(const std::string& key, const std::string& iv, const std::string& data)
    {
        std::string out(data.size(), '\0');
        if (!data.empty()) aes256_ctr_into(key, iv.data(), data.data(), &out[0], data.size());
        return out;
    }

    std::string hmac_sha256(const std::string& key, const std::string& data)
    {
        std::string d(CC_SHA256_DIGEST_LENGTH, '\0');
        CCHmac(kCCHmacAlgSHA256, key.data(), key.size(), data.data(), data.size(), &d[0]);
        return d;
    }

    key_set::~key_set()
    {
        wipe(pseudonymization);
        wipe(vault_encryption);
        wipe(vault_authentication);
    }

    key_set derive_keys(const std::string& master)
    {
        key_set k;
        k.pseudonymization = hkdf_sha256(master, salt, "pseudonymization", 32);
        k.vault_encryption = hkdf_sha256(master, salt, "vault encryption", 32);
        k.vault_authentication = hkdf_sha256(master, salt, "vault authentication", 32);
        return k;
    }

    bool private_folder(const std::string& path, std::string& error)
    {
        return secure_folder(path, error);
    }

    bool save_master_key(const std::string& keys_dir, const std::string& master, std::string& error)
    {
        if (!private_folder(keys_dir, error)) return false;
        std::string stored;
        stored = master;
        const bool ok = write_file_restricted(key_path(keys_dir), "PSDK1" + stored);
        wipe(stored);
        if (!ok) error = "cannot write " + key_path(keys_dir);
        return ok;
    }

    bool load_master_key(const std::string& keys_dir, std::string& master, bool& created, std::string& error)
    {
        created = false;
        if (!private_folder(keys_dir, error)) return false;
        std::string data;
        if (!file_exists(key_path(keys_dir)))
        {
            master = secure_random_bytes(32);
            created = true;
            return save_master_key(keys_dir, master, error);
        }
        const bool read_ok = read_file(key_path(keys_dir), data, 64 * 1024);
        // "PSDK1" avant Gulliver 8.0.0 et depuis le retour au nom ; "GANK1" de la 8.0.0 à la 8.11.2.
        const bool current = read_ok && data.compare(0, 5, "PSDK1") == 0;
        const bool from_8_0 = read_ok && !current && data.compare(0, 5, "GANK1") == 0;
        if (!current && !from_8_0)
        {
            error = key_path(keys_dir) + " cannot be read";
            return false;
        }
        std::string stored = data.substr(5);
        wipe(data);
        master = stored;
        wipe(stored);
        if (master.size() != 32)
        {
            wipe(master);
            error = key_path(keys_dir) + " holds no key of 32 bytes";
            return false;
        }
        // Lue sous la signature de Gulliver 8.0.0 a 8.11.2 : elle est réécrite sous la sienne, une seule fois.
        // Un échec d'écriture n'empêche rien : la clé reste lisible, et la réécriture sera retentée au démarrage
        // suivant.
        if (from_8_0)
        {
            std::string again;
            if (save_master_key(keys_dir, master, again)) log_info("keys: the master key now carries its own mark");
            else log_warning("keys: the master key keeps the mark of 8.0.0 (" + again + ")");
        }
        return true;
    }
}
