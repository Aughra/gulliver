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

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <functional>
#include <iterator>
#include <map>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>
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

        /*
            La place où finissent les métadonnées, que le lecteur ne dit pas.  La table d'origine, refaite ici, doit
            se retrouver telle quelle juste avant les données, au bourrage d'alignement près : si elle n'y est pas,
            c'est que ce fichier n'est pas celui qu'on croit, et rien n'est écrit.
        */
        inline uint64_t fin_des_metadonnees(const model_file& file)
        {
            const std::vector<tensor_view>& ts = file.tensors();
            const uint64_t pas = file.reader().alignment(), debut = file.reader().data_offset();
            const std::string avant = table(ts, [&](size_t i) { return ts[i].type; },
                [&](size_t i) { return static_cast<uint64_t>(ts[i].data - file.data()) - debut; });
            for (uint64_t b = 0; b < pas && debut >= avant.size() + b; ++b)
            {
                const uint64_t p = debut - b - avant.size();
                if (std::memcmp(file.data() + p, avant.data(), avant.size()) == 0) return p;
            }
            throw std::runtime_error("atelier: the tensor table of the model was not found");
        }

        // La place de la valeur d'un entier dans les métadonnées, et sa taille ; 0 si la clé n'y est pas.
        inline std::pair<size_t, size_t> place_entier(const std::string& tete, const std::string& nom)
        {
            for (const auto& [type, taille] : { std::pair<uint32_t, size_t>{ 4, 4 }, { 5, 4 }, { 10, 8 }, { 11, 8 } })
            {
                std::string cle;
                poser<uint64_t>(cle, nom.size());
                cle += nom;
                poser<uint32_t>(cle, type);
                const size_t p = tete.find(cle);
                if (p != std::string::npos) return { p + cle.size(), taille };
            }
            return { 0, 0 };
        }

        /*
            Raccourcit un tableau d'entiers rangé bloc par bloc : ses valeurs aux blocs retirés s'en vont, les autres
            gardent leurs octets.  Rend false si la clé n'y est pas sous la forme attendue (rien n'est alors changé).
        */
        inline bool raccourcir(std::string& tete, const std::string& nom, uint64_t blocs, const std::set<long>& retires)
        {
            for (const uint32_t type : { 4u, 5u })         // UINT32, INT32 : quatre octets par valeur
            {
                std::string cle;
                poser<uint64_t>(cle, nom.size());
                cle += nom;
                poser<uint32_t>(cle, 9);                    // un tableau
                poser<uint32_t>(cle, type);
                const size_t compte = cle.size();
                poser<uint64_t>(cle, blocs);
                const size_t p = tete.find(cle);
                if (p == std::string::npos) continue;
                const size_t debut = p + cle.size();
                if (tete.size() - debut < blocs * 4) return false;
                std::string restent;
                for (uint64_t b = 0; b < blocs; ++b)
                    if (retires.count(static_cast<long>(b)) == 0) restent.append(tete, debut + b * 4, 4);
                const uint64_t n = restent.size() / 4;
                std::memcpy(tete.data() + p + compte, &n, 8);
                tete.replace(debut, blocs * 4, restent);
                return true;
            }
            return false;
        }

        /*
            Le fichier : les métadonnées données, la table des tenseurs ts, puis leurs octets, demandés un tenseur à
            la fois.  Écrit à côté puis renommé : un échec laisse le fichier d'avant en place.
        */
        template <typename OCTETS>
        void ecrire(std::string tete, const std::vector<tensor_view>& ts, uint64_t pas, const std::string& sortie,
                    const OCTETS& octets)
        {
            const auto aligner = [pas](uint64_t x) { return (x + pas - 1) / pas * pas; };
            std::vector<uint64_t> places(ts.size());
            uint64_t p = 0;
            for (size_t i = 0; i < ts.size(); ++i) { places[i] = p; p = aligner(p + ts[i].nbytes); }
            tete += table(ts, [&](size_t i) { return ts[i].type; }, [&](size_t i) { return places[i]; });
            tete.resize(static_cast<size_t>(aligner(tete.size())), '\0');

            const std::string tmp = sortie + ".partial";
            try
            {
                std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
                out.write(tete.data(), static_cast<std::streamsize>(tete.size()));
                for (size_t i = 0; i < ts.size() && out; ++i)
                {
                    out.write(reinterpret_cast<const char*>(octets(i)), static_cast<std::streamsize>(ts[i].nbytes));
                    const std::string vide(static_cast<size_t>(aligner(ts[i].nbytes) - ts[i].nbytes), '\0');
                    out.write(vide.data(), static_cast<std::streamsize>(vide.size()));
                }
                out.close();
                if (!out) throw std::runtime_error("atelier: cannot write " + tmp);
                if (std::rename(tmp.c_str(), sortie.c_str()) != 0)
                    throw std::runtime_error("atelier: cannot rename " + tmp);
            }
            catch (...) { std::remove(tmp.c_str()); throw; }
        }
    }

    inline void reecrire_gguf(const model_file& file, const std::map<std::string, ggml_type>& nouveaux,
                              const std::string& sortie, const fournisseur& fournir)
    {
        if (file.part_count() > 1)
            throw std::runtime_error("atelier: a model in several files cannot be rewritten");
        std::string tete(reinterpret_cast<const char*>(file.data()),
                         static_cast<size_t>(detail::fin_des_metadonnees(file)));
        const std::vector<tensor_view>& avant = file.tensors();
        std::vector<tensor_view> ts = avant;
        for (tensor_view& t : ts)
        {
            const auto it = nouveaux.find(t.name);
            if (it == nouveaux.end() || it->second == t.type) continue;
            const long cols = static_cast<long>(t.dims[0]);
            t.type = it->second;
            t.nbytes = gulliver::qk_row_bytes(t.type, cols) * (t.elements() / static_cast<uint64_t>(cols));
        }
        const auto [ft, taille] = detail::place_entier(tete, "general.file_type");
        if (taille == 4 && !nouveaux.empty())
        {
            const uint32_t q8 = 7;         // MOSTLY_Q8_0
            std::memcpy(tete.data() + ft, &q8, 4);
        }
        std::vector<uint8_t> buf;
        detail::ecrire(std::move(tete), ts, file.reader().alignment(), sortie, [&](size_t i) -> const uint8_t* {
            if (nouveaux.count(ts[i].name) == 0) return ts[i].data;
            buf.assign(static_cast<size_t>(ts[i].nbytes), 0);
            fournir(avant[i], ts[i].type, buf);
            if (buf.size() != ts[i].nbytes) throw std::runtime_error("atelier: wrong size for " + ts[i].name);
            return buf.data();
        });
    }

    /*
        Le même modèle sans certains de ses blocs (chantier R9) : les blocs qui restent gardent leurs poids au bit
        près et se renumérotent à la suite.  Les têtes d'attention et la largeur du calcul interne se rangent parfois
        bloc par bloc (Granite) : ces tableaux perdent les mêmes blocs.  Tout autre tableau aussi long fait refuser le
        modèle : il faudrait savoir ce qu'il veut dire pour le raccourcir.
    */
    inline void retirer_blocs(const model_file& file, const std::set<long>& retires, const std::string& sortie)
    {
        if (file.part_count() > 1)
            throw std::runtime_error("atelier: a model in several files cannot be rewritten");
        const std::string arch = file.reader().at("general.architecture").s, cle = arch + ".block_count";
        const long blocs = static_cast<long>(file.reader().at(cle).as_int());
        if (retires.empty() || *retires.begin() < 0 || *retires.rbegin() >= blocs ||
            static_cast<long>(retires.size()) >= blocs)
            throw std::runtime_error("atelier: these blocks cannot be removed from a model of " + std::to_string(blocs));
        std::string tete(reinterpret_cast<const char*>(file.data()),
                         static_cast<size_t>(detail::fin_des_metadonnees(file)));
        const std::set<std::string> par_bloc{ arch + ".attention.head_count", arch + ".attention.head_count_kv",
                                              arch + ".feed_forward_length",
                                              arch + ".expert_feed_forward_length" };
        for (const auto& [nom, v] : file.reader().metadata())
        {
            if (!v.is_array() || !nom.starts_with(arch + ".") ||
                static_cast<long>(std::max({ v.arr_int.size(), v.arr_float.size(), v.arr_str.size() })) < blocs)
                continue;
            if (par_bloc.count(nom) == 0 || !detail::raccourcir(tete, nom, static_cast<uint64_t>(blocs), retires))
                throw std::runtime_error("atelier: " + nom + " has one value per block, blocks cannot be removed");
        }

        std::vector<tensor_view> ts;
        for (tensor_view t : file.tensors())
        {
            if (t.name.starts_with("blk."))
            {
                size_t lus = 0;
                const long b = std::stol(t.name.substr(4), &lus);
                if (retires.count(b) != 0) continue;
                const long avant = std::distance(retires.begin(), retires.lower_bound(b));
                t.name = "blk." + std::to_string(b - avant) + t.name.substr(4 + lus);
            }
            ts.push_back(std::move(t));
        }
        const auto [ou, taille] = detail::place_entier(tete, cle);
        if (taille == 0) throw std::runtime_error("atelier: " + cle + " was not found in the model");
        const uint64_t reste = static_cast<uint64_t>(blocs) - retires.size(), nombre = ts.size();
        std::memcpy(tete.data() + ou, &reste, taille);   // petit-boutiste : les premiers octets suffisent
        std::memcpy(tete.data() + 8, &nombre, 8);        // après « GGUF » et la version : le nombre de tenseurs
        detail::ecrire(std::move(tete), ts, file.reader().alignment(), sortie,
                       [&](size_t i) { return ts[i].data; });
    }
}

#endif
