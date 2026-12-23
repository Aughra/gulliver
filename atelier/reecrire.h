// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.
#ifndef GULLIVER_ATELIER_REECRIRE_H_
#define GULLIVER_ATELIER_REECRIRE_H_

/*
    Réécrire un GGUF dont certains tenseurs changent de format (chantier R6).

    Un élève en Q8_0 se réécrit sur place : chaque tenseur garde sa taille.  Une base en Q4_K_M, non : l'atelier
    ne sait pas refaire du Q4, et un tenseur plus gros décale tous les suivants.  Le fichier est donc refait :
    les métadonnées sont recopiées octet pour octet (seul general.file_type est corrigé, s'il y est), la table
    des tenseurs est réécrite avec ses nouveaux formats et ses nouvelles places, et chaque tenseur suit, l'un
    après l'autre, sans jamais tenir tout le modèle en mémoire.
*/

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <functional>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>

#include "../engine/model_file.h"
#include "../engine/qkernels.h"

namespace atelier
{
    using gulliver::ggml_type;
    using gulliver::model_file;
    using gulliver::tensor_view;

    // Donne les octets d'un tenseur qui change, dans son nouveau format.
    using fournisseur = std::function<void(const tensor_view&, ggml_type, std::vector<uint8_t>&)>;

    namespace detail
    {
        template <typename T> void poser(std::string& s, T v) { s.append(reinterpret_cast<const char*>(&v), sizeof v); }

        // La table des tenseurs, telle que l'écrit un GGUF ; ou(i) donne la place du tenseur i.
        template <typename TYPE, typename OU>
        std::string table(const std::vector<tensor_view>& ts, const TYPE& type, const OU& ou)
        {
            std::string s;
            for (size_t i = 0; i < ts.size(); ++i)
            {
                poser<uint64_t>(s, ts[i].name.size());
                s += ts[i].name;
                poser<uint32_t>(s, static_cast<uint32_t>(ts[i].dims.size()));
                for (uint64_t d : ts[i].dims) poser<uint64_t>(s, d);
                poser<uint32_t>(s, static_cast<uint32_t>(type(i)));
                poser<uint64_t>(s, ou(i));
            }
            return s;
        }
    }

    inline void reecrire_gguf(const model_file& file, const std::map<std::string, ggml_type>& nouveaux,
                              const std::string& sortie, const fournisseur& fournir)
    {
        if (file.part_count() > 1)
            throw std::runtime_error("atelier: a model in several files cannot be rewritten");
        const std::vector<tensor_view>& ts = file.tensors();
        const uint64_t pas = file.reader().alignment(), debut = file.reader().data_offset();
        const auto aligner = [pas](uint64_t x) { return (x + pas - 1) / pas * pas; };

        /*
            Le lecteur ne dit pas où finissent les métadonnées.  La table d'origine, refaite ici, doit se retrouver
            telle quelle juste avant les données, au bourrage d'alignement près : si elle n'y est pas, c'est que ce
            fichier n'est pas celui qu'on croit, et rien n'est écrit.
        */
        const std::string avant = detail::table(ts, [&](size_t i) { return ts[i].type; },
            [&](size_t i) { return static_cast<uint64_t>(ts[i].data - file.data()) - debut; });
        uint64_t fin_meta = 0;
        for (uint64_t b = 0; b < pas && fin_meta == 0; ++b)
        {
            if (debut < avant.size() + b) break;
            const uint64_t p = debut - b - avant.size();
            if (std::memcmp(file.data() + p, avant.data(), avant.size()) == 0) fin_meta = p;
        }
        if (fin_meta == 0) throw std::runtime_error("atelier: the tensor table of the model was not found");

        const auto type_de = [&](size_t i) {
            const auto it = nouveaux.find(ts[i].name);
            return it == nouveaux.end() ? ts[i].type : it->second;
        };
        std::vector<uint64_t> tailles(ts.size()), places(ts.size());
        uint64_t p = 0;
        for (size_t i = 0; i < ts.size(); ++i)
        {
            const long cols = static_cast<long>(ts[i].dims[0]);
            tailles[i] = type_de(i) == ts[i].type
                ? ts[i].nbytes : gulliver::qk_row_bytes(type_de(i), cols) * (ts[i].elements() / static_cast<uint64_t>(cols));
            places[i] = p;
            p = aligner(p + tailles[i]);
        }

        std::string tete(reinterpret_cast<const char*>(file.data()), static_cast<size_t>(fin_meta));
        std::string cle;
        detail::poser<uint64_t>(cle, 17);
        cle += "general.file_type";
        detail::poser<uint32_t>(cle, 4);   // UINT32
        const size_t ft = tete.find(cle);
        if (ft != std::string::npos && !nouveaux.empty())
        {
            const uint32_t q8 = 7;         // MOSTLY_Q8_0
            std::memcpy(tete.data() + ft + cle.size(), &q8, 4);
        }
        tete += detail::table(ts, type_de, [&](size_t i) { return places[i]; });
        tete.resize(static_cast<size_t>(aligner(tete.size())), '\0');

        const std::string tmp = sortie + ".partial";
        {
            std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
            out.write(tete.data(), static_cast<std::streamsize>(tete.size()));
            std::vector<uint8_t> buf;
            for (size_t i = 0; i < ts.size() && out; ++i)
            {
                const uint8_t* src = ts[i].data;
                if (nouveaux.count(ts[i].name) != 0)
                {
                    buf.assign(static_cast<size_t>(tailles[i]), 0);
                    fournir(ts[i], type_de(i), buf);
                    if (buf.size() != tailles[i])
                    {
                        out.close();
                        std::remove(tmp.c_str());
                        throw std::runtime_error("atelier: wrong size for " + ts[i].name);
                    }
                    src = buf.data();
                }
                out.write(reinterpret_cast<const char*>(src), static_cast<std::streamsize>(tailles[i]));
                const std::string vide(static_cast<size_t>(aligner(tailles[i]) - tailles[i]), '\0');
                out.write(vide.data(), static_cast<std::streamsize>(vide.size()));
            }
            out.close();
            if (!out) { std::remove(tmp.c_str()); throw std::runtime_error("atelier: cannot write " + tmp); }
        }
        if (std::rename(tmp.c_str(), sortie.c_str()) != 0) throw std::runtime_error("atelier: cannot rename " + tmp);
    }
}

#endif
