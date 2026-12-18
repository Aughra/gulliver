// Copyright (C) 2026 Cydral Technology (cydraltechnology@gmail.com)
// License: Boost Software License   See LICENSE.txt for the full license.
#include "vault.h"

#include <array>
#include <cstring>

#include <CommonCrypto/CommonHMAC.h>

#include "../common/commun.h"
#include "keys.h"

namespace gulliver::pseudalis
{
    namespace
    {
        // Les blobs scellés ne sont plus écrits ; ceux qui restent portent la signature de leur époque :
        // "PSDV1" avant Gulliver 8.0.0 et depuis le retour au nom, "GANV1" de la 8.0.0 à la 8.11.2.
        const char magic[] = "PSDV1";
        const char magic_8_0[] = "GANV1";
    }

    vault::vault(const std::string& dir, const std::string& encryption_key, const std::string& authentication_key)
        : dir_(dir), enc_(encryption_key), mac_(authentication_key)
    {
    }

    vault::~vault()
    {
        wipe(enc_);
        wipe(mac_);
    }

    bool vault::valid_id(const std::string& id)
    {
        if (id.size() != 32) return false;
        for (char c : id)
            if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) return false;
        return true;
    }

    std::string vault::path_of(const std::string& id) const
    {
        return join_path(join_path(dir_, id.substr(0, 2)), id + ".bin");
    }

    // Un blob est écrit en clair : les octets de data, tels quels.
    std::string vault::put(const std::string& data)
    {
        const std::string id = to_hex(secure_random_bytes(16));
        const std::string folder = join_path(dir_, id.substr(0, 2));
        if (!dir_exists(folder) && !make_dirs(folder)) return std::string();
        if (!write_file_atomic(path_of(id), data)) return std::string();
        return id;
    }

    /*
        Un blob d'une version antérieure est "PSDV1" ou "GANV1", l'IV (16 octets), les données chiffrées et le HMAC (32 octets)
        de l'identifiant et de tout ce qui le précède.  Il est déchiffré sur place, puis déplacé au début du tampon,
        qui devient les données.
    */
    bool vault::open_sealed(const std::string& id, std::string& file, std::string& data) const
    {
        if (file.size() < 5 + 16 + 32) return false;
        if (file.compare(0, 5, magic, 5) != 0 && file.compare(0, 5, magic_8_0, 5) != 0) return false;
        const size_t sealed = file.size() - 21 - 32;
        CCHmacContext mac;
        CCHmacInit(&mac, kCCHmacAlgSHA256, mac_.data(), mac_.size());
        CCHmacUpdate(&mac, id.data(), id.size());
        CCHmacUpdate(&mac, file.data(), 21 + sealed);
        std::array<unsigned char, 32> expected{};
        CCHmacFinal(&mac, expected.data());
        if (timingsafe_bcmp(expected.data(), file.data() + 21 + sealed, 32) != 0) return false;
        char iv[16];
        std::memcpy(iv, file.data() + 5, 16);
        if (sealed > 0) aes256_ctr_into(enc_, iv, file.data() + 21, &file[21], sealed);
        file.erase(0, 21);
        file.resize(sealed);
        data.swap(file);
        return true;
    }

    bool vault::get(const std::string& id, std::string& data) const
    {
        data.clear();
        if (!valid_id(id)) return false;
        std::string file;
        if (!read_file(path_of(id), file, 4ull << 30)) return false;
        if (open_sealed(id, file, data)) return true;
        data.swap(file);
        return true;
    }

    size_t vault::migrate_to_plain(const std::vector<std::string>& ids)
    {
        size_t done = 0;
        for (const std::string& id : ids)
        {
            std::string file, data;
            if (!read_file(path_of(id), file, 4ull << 30) || !open_sealed(id, file, data)) continue;
            if (write_file_atomic(path_of(id), data)) ++done;
            wipe(data);
        }
        return done;
    }

    bool vault::remove(const std::string& id)
    {
        return valid_id(id) && remove_file(path_of(id));
    }

    bool vault::exists(const std::string& id) const
    {
        return valid_id(id) && file_exists(path_of(id));
    }

    std::vector<std::string> vault::list_and_clean()
    {
        std::vector<std::string> ids;
        for (const std::string& sub : list_dir(dir_))
        {
            const std::string folder = join_path(dir_, sub);
            if (sub.size() != 2 || !dir_exists(folder)) continue;
            for (const std::string& name : list_dir(folder))
            {
                const std::string id = name.substr(0, 32);
                if (name.size() == 36 && name.compare(32, 4, ".bin") == 0 && valid_id(id) && id.compare(0, 2, sub) == 0)
                    ids.push_back(id);
                // Un blob que write_file_atomic() n'a pas terminé : "<id>.bin.tmp-<random>".
                else if (name.size() > 41 && name.compare(32, 9, ".bin.tmp-") == 0 && valid_id(id))
                    remove_file(join_path(folder, name));
            }
        }
        return ids;
    }
}
