// Copyright (C) 2026 Cydral Technology (cydraltechnology@gmail.com)
// License: Boost Software License   See LICENSE.txt for the full license.
// Repris de dlib (dlib/crypto/aes.h) le 2026-12-02 (phase 2 de la fusion, docs/pseudalis/fusion-plan.md) : la copie du
// moteur de Pseudalis, dans l'espace de noms psd, la seule qui vit pour lui ; dlib garde la sienne.
// Étape 2.1 : le chiffrement d'un bloc vient de CommonCrypto (macOS), qui se sert des instructions AES de la puce ;
// le calcul portable de dlib et sa voie x86 (AES-NI) sont retirés.
#ifndef PSD_AES_H_
#define PSD_AES_H_

#include <cstddef>
#include <cstdint>
#include <cstring>

#include <CommonCrypto/CommonCryptor.h>

#include "crypto_utils.h"

namespace psd
{

// ----------------------------------------------------------------------------------------

    /*
        Le chiffrement AES d'un bloc de 16 octets (FF1 et le chiffrement des adresses IP s'en servent).  Chaque bloc
        passe par un appel complet de CCCrypt en mode ECB : aucun état partagé, donc un même objet sert sans danger
        à plusieurs fils à la fois, comme celui de dlib (encrypt_block est const).
    */
    class aes_block_cipher
    {
    public:
        aes_block_cipher() : key_size_(0)
        {
            std::memset(key_, 0, sizeof(key_));
        }

        aes_block_cipher(const void* key, std::size_t key_size) : aes_block_cipher()
        {
            set_key(key, key_size);
        }

        aes_block_cipher(const aes_block_cipher&) = default;
        aes_block_cipher& operator=(const aes_block_cipher&) = default;

        ~aes_block_cipher()
        {
            secure_wipe(key_, sizeof(key_));
        }

        void set_key(const void* key, std::size_t key_size)
        {
            if (key_size != 16 && key_size != 24 && key_size != 32)
                throw crypto_error("aes_block_cipher: the key must be 16, 24 or 32 bytes long");
            secure_wipe(key_, sizeof(key_));
            std::memcpy(key_, key, key_size);
            key_size_ = key_size;
        }

        bool has_key() const { return key_size_ != 0; }
        std::size_t key_size() const { return key_size_; }
        bool uses_hardware_acceleration() const { return true; }

        void encrypt_block(const unsigned char* in, unsigned char* out) const
        {
            if (!has_key())
                throw crypto_error("aes_block_cipher::encrypt_block(): the cipher has no key");
            // CCCrypt n'accepte pas une entrée et une sortie qui se chevauchent sans être égales : le bloc est copié.
            unsigned char block[16];
            std::memcpy(block, in, 16);
            std::size_t written = 0;
            const CCCryptorStatus status = CCCrypt(kCCEncrypt, kCCAlgorithmAES, kCCOptionECBMode, key_, key_size_,
                nullptr, block, 16, out, 16, &written);
            secure_wipe(block, sizeof(block));
            if (status != kCCSuccess || written != 16)
                throw crypto_error("aes_block_cipher::encrypt_block(): CommonCrypto refused the block");
        }

    private:
        unsigned char key_[32];
        std::size_t key_size_;
    };

// ----------------------------------------------------------------------------------------

}

#endif // PSD_AES_H_
