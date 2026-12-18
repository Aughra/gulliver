// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.
#ifndef PSD_CRC32_H_
#define PSD_CRC32_H_

/*
    Le CRC-32 des archives ZIP, des paquets Office et des images PNG (phase 2 de la fusion, étape 2.1) : à la place
    de dlib/crc32 (dlib/crc32/crc32_kernel_1.h), le calcul de la zlib de macOS, qui donne le même nombre (CRC-32 de
    l'IEEE, celui du ZIP).  La classe garde l'interface de dlib dont le moteur se sert.
*/

#include <string>
#include <vector>

#include <zlib.h>

namespace psd
{
    class crc32
    {
    public:
        crc32() = default;
        explicit crc32(const std::string& item) { add(item); }
        explicit crc32(const std::vector<char>& item) { add(item); }

        void clear() { crc_ = 0; }

        void add(unsigned char item) { crc_ = ::crc32(crc_, &item, 1); }

        void add(const std::string& item) { add_bytes(item.data(), item.size()); }

        void add(const std::vector<char>& item) { add_bytes(item.data(), item.size()); }

        unsigned long get_checksum() const { return crc_; }

        operator unsigned long() const { return get_checksum(); }

        void swap(crc32& item) { std::swap(crc_, item.crc_); }

    private:
        void add_bytes(const char* p, std::size_t n)
        {
            // crc32_z prend une longueur de la taille d'un pointeur : pas de découpe à faire.
            crc_ = ::crc32_z(crc_, reinterpret_cast<const Bytef*>(p), n);
        }

        unsigned long crc_ = 0;
    };

    inline void swap(crc32& a, crc32& b) { a.swap(b); }
}

#endif // PSD_CRC32_H_
