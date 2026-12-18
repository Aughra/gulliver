// Copyright (C) 2026 Cydral Technology (cydraltechnology@gmail.com)
// License: Boost Software License   See LICENSE.txt for the full license.
// Repris de dlib (dlib/crypto/sha256.h) le 2026-12-02 (phase 2 de la fusion, docs/pseudalis/fusion-plan.md) : la copie du
// moteur de Pseudalis, dans l'espace de noms psd, la seule qui vit pour lui ; dlib garde la sienne.
// Étape 2.1 : SHA-256, HMAC et PBKDF2 viennent de CommonCrypto (macOS) ; HKDF garde le calcul de dlib, sur ce HMAC.
#ifndef PSD_SHA256_H_
#define PSD_SHA256_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#include <CommonCrypto/CommonCryptor.h>
#include <CommonCrypto/CommonDigest.h>
#include <CommonCrypto/CommonHMAC.h>
#include <CommonCrypto/CommonKeyDerivation.h>

#include "crypto_utils.h"

namespace psd
{

// ----------------------------------------------------------------------------------------

    // SHA-256 par CommonCrypto ; finalize() rend l'empreinte et remet l'objet à zéro, comme celui de dlib.
    class sha256
    {
    public:
        sha256() { clear(); }

        ~sha256() { secure_wipe(&ctx_, sizeof(ctx_)); }

        sha256(const sha256&) = default;
        sha256& operator=(const sha256&) = default;

        void clear() { CC_SHA256_Init(&ctx_); }

        void update(const void* data, std::size_t size)
        {
            const unsigned char* p = static_cast<const unsigned char*>(data);
            // CC_SHA256_Update prend une longueur sur 32 bits : les très gros morceaux passent en plusieurs fois.
            while (size > 0)
            {
                const CC_LONG n = size > 0x40000000u ? 0x40000000u : static_cast<CC_LONG>(size);
                CC_SHA256_Update(&ctx_, p, n);
                p += n;
                size -= n;
            }
        }

        void update(const std::string& data) { update(data.data(), data.size()); }

        std::array<unsigned char,32> finalize()
        {
            std::array<unsigned char,32> digest;
            CC_SHA256_Final(digest.data(), &ctx_);
            clear();
            return digest;
        }

    private:
        CC_SHA256_CTX ctx_;
    };

    inline std::array<unsigned char,32> sha256_digest(const void* data, std::size_t size)
    {
        sha256 h;
        h.update(data, size);
        return h.finalize();
    }

    inline std::array<unsigned char,32> sha256_digest(const std::string& data)
    {
        return sha256_digest(data.data(), data.size());
    }

// ----------------------------------------------------------------------------------------

    // HMAC-SHA-256 par CommonCrypto.  L'état juste après la clé est gardé : finalize() y revient, comme dans dlib,
    // pour que le même objet calcule plusieurs MAC de suite (PBKDF2, HKDF).
    class hmac_sha256
    {
    public:
        hmac_sha256(const void* key, std::size_t key_size) { init(key, key_size); }
        explicit hmac_sha256(const std::string& key) { init(key.data(), key.size()); }

        hmac_sha256(const hmac_sha256&) = default;
        hmac_sha256& operator=(const hmac_sha256&) = default;

        ~hmac_sha256()
        {
            secure_wipe(&keyed_, sizeof(keyed_));
            secure_wipe(&ctx_, sizeof(ctx_));
        }

        void update(const void* data, std::size_t size) { CCHmacUpdate(&ctx_, data, size); }
        void update(const std::string& data) { CCHmacUpdate(&ctx_, data.data(), data.size()); }

        std::array<unsigned char,32> finalize()
        {
            std::array<unsigned char,32> mac;
            CCHmacFinal(&ctx_, mac.data());
            ctx_ = keyed_;
            return mac;
        }

    private:
        void init(const void* key, std::size_t key_size)
        {
            CCHmacInit(&keyed_, kCCHmacAlgSHA256, key, key_size);
            ctx_ = keyed_;
        }

        CCHmacContext keyed_;
        CCHmacContext ctx_;
    };

    inline std::array<unsigned char,32> hmac_sha256_digest(
        const std::string& key,
        const std::string& message
    )
    {
        std::array<unsigned char,32> mac;
        CCHmac(kCCHmacAlgSHA256, key.data(), key.size(), message.data(), message.size(), mac.data());
        return mac;
    }

// ----------------------------------------------------------------------------------------

    inline std::string hkdf_sha256(
        const std::string& input_key_material,
        const std::string& salt,
        const std::string& info,
        std::size_t length
    )
    {
        if (length > 255 * 32)
            throw crypto_error("hkdf_sha256(): requested length exceeds 255 hash blocks");

        const std::string effective_salt = salt.empty() ? std::string(32, '\0') : salt;
        std::array<unsigned char,32> prk = hmac_sha256_digest(effective_salt, input_key_material);

        hmac_sha256 mac(prk.data(), prk.size());
        secure_wipe(prk.data(), prk.size());
        std::string okm;
        okm.reserve(length);
        std::array<unsigned char,32> t{};
        std::size_t t_len = 0;
        unsigned char counter = 1;
        while (okm.size() < length)
        {
            mac.update(t.data(), t_len);
            mac.update(info);
            mac.update(&counter, 1);
            t = mac.finalize();
            t_len = t.size();
            const std::size_t take = (length - okm.size() < t.size()) ? length - okm.size() : t.size();
            okm.append(reinterpret_cast<const char*>(t.data()), take);
            ++counter;
        }
        secure_wipe(t.data(), t.size());
        return okm;
    }

    // PBKDF2-HMAC-SHA-256 par CommonCrypto, avec les mêmes refus que dlib.
    inline std::string pbkdf2_hmac_sha256(
        const std::string& password,
        const std::string& salt,
        unsigned long iterations,
        std::size_t length
    )
    {
        if (iterations == 0)
            throw crypto_error("pbkdf2_hmac_sha256(): the iteration count must be positive");
        if (length == 0)
            throw crypto_error("pbkdf2_hmac_sha256(): the output length must be positive");
        if (iterations > 0xFFFFFFFFul)
            throw crypto_error("pbkdf2_hmac_sha256(): the iteration count is too large");

        std::string out(length, '\0');
        const int status = CCKeyDerivationPBKDF(kCCPBKDF2, password.data(), password.size(),
            reinterpret_cast<const std::uint8_t*>(salt.data()), salt.size(), kCCPRFHmacAlgSHA256,
            static_cast<unsigned int>(iterations), reinterpret_cast<std::uint8_t*>(&out[0]), out.size());
        if (status != kCCSuccess)
        {
            secure_wipe(&out[0], out.size());
            throw crypto_error("pbkdf2_hmac_sha256(): CommonCrypto refused the derivation");
        }
        return out;
    }

// ----------------------------------------------------------------------------------------

}

#endif // PSD_SHA256_H_
