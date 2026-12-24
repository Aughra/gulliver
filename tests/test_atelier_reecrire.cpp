// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.
/*
    La réécriture d'un GGUF par l'atelier (chantier R6) : un modèle minuscule dont une matrice change de format doit
    se relire, garder ses métadonnées et tous ses autres tenseurs au bit près, et porter la matrice donnée.
*/

#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "../atelier/reecrire.h"
#include "tiny_gguf.h"

using namespace gulliver;

namespace
{
    int echecs = 0;

    void verifier(bool ok, const char* quoi)
    {
        if (ok) return;
        std::printf("FAIL: %s\n", quoi);
        ++echecs;
    }

    std::vector<uint8_t> octets(const std::string& chemin)
    {
        std::ifstream in(chemin, std::ios::binary);
        return { std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>() };
    }
}

int main(int argc, char** argv)
{
    const std::filesystem::path dossier = argc > 1 ? argv[1] : std::filesystem::temp_directory_path() / "gulliver-reecrire";
    std::filesystem::create_directories(dossier);
    const std::string origine = (dossier / "origine.gguf").string(), sortie = (dossier / "sortie.gguf").string();
    {
        const gulliver_test::tiny_gguf g = gulliver_test::tiny_gguf_writer().build();
        std::ofstream(origine, std::ios::binary)
            .write(reinterpret_cast<const char*>(g.bytes.data()), static_cast<std::streamsize>(g.bytes.size()));
    }
    try
    {
        const model_file a(origine);

        // Rien à changer : le même fichier, au bit près.
        atelier::reecrire_gguf(a, {}, sortie, [](const tensor_view&, ggml_type, std::vector<uint8_t>&) {});
        verifier(octets(origine) == octets(sortie), "a rewrite without any change gives the same bytes");

        // Une matrice de la première couche passe en F16 : elle rétrécit, et toutes les suivantes se décalent.
        const std::string nom = "blk.0.attn_q.weight";
        const tensor_view* q = a.find(nom);
        verifier(q != nullptr && q->type == ggml_type::F32, "the small model has the matrix the test changes");
        if (q == nullptr) return 1;
        int appels = 0;
        atelier::reecrire_gguf(a, { { nom, ggml_type::F16 } }, sortie,
            [&](const tensor_view& t, ggml_type type, std::vector<uint8_t>& buf) {
                ++appels;
                verifier(t.name == nom && type == ggml_type::F16 && buf.size() == t.elements() * 2,
                         "the new matrix is asked for by its name, with room for its new format");
                for (size_t i = 0; i < buf.size(); ++i) buf[i] = static_cast<uint8_t>(i % 59);
            });
        verifier(appels == 1, "only the changed matrix is asked for");

        const model_file b(sortie);
        verifier(b.tensors().size() == a.tensors().size(), "the rewritten model has all its tensors");
        verifier(b.size() < a.size(), "the rewritten model is smaller");
        verifier(b.reader().at("general.architecture").s == a.reader().at("general.architecture").s,
                 "the metadata are kept");
        bool pareils = true, neuf = true;
        for (const tensor_view& t : a.tensors())
        {
            const tensor_view* u = b.find(t.name);
            if (u == nullptr || u->dims != t.dims) { pareils = false; continue; }
            if (t.name == nom)
            {
                neuf = u->type == ggml_type::F16;
                for (size_t i = 0; neuf && i < u->nbytes; ++i) neuf = u->data[i] == i % 59;
            }
            else
                pareils = pareils && u->type == t.type && u->nbytes == t.nbytes && std::memcmp(u->data, t.data, t.nbytes) == 0;
        }
        verifier(pareils, "every other tensor is the same, bit for bit");
        verifier(neuf, "the changed matrix holds the bytes that were given");

        // Un fournisseur qui se trompe de taille : refus, et le fichier d'avant reste en place.
        const std::vector<uint8_t> garde = octets(sortie);
        bool refuse = false;
        try
        {
            atelier::reecrire_gguf(a, { { nom, ggml_type::F16 } }, sortie,
                [](const tensor_view&, ggml_type, std::vector<uint8_t>& buf) { buf.pop_back(); });
        }
        catch (const std::exception&) { refuse = true; }
        verifier(refuse && octets(sortie) == garde, "a matrix of the wrong size is refused, the previous file stays");

        // Un bloc retiré (chantier R9) : les autres se renumérotent et gardent leurs octets.
        const long blocs = static_cast<long>(a.reader().at("qwen3.block_count").as_int());
        verifier(blocs >= 2, "the small model has at least two blocks");
        atelier::retirer_blocs(a, { 0 }, sortie);
        const model_file c(sortie);
        verifier(c.reader().at("qwen3.block_count").as_int() == blocs - 1, "the block count follows");
        size_t attendus = 0;
        bool gardes = true;
        for (const tensor_view& t : a.tensors())
        {
            if (t.name.starts_with("blk.0.")) continue;
            ++attendus;
            std::string neuf_nom = t.name;
            if (t.name.starts_with("blk."))
            {
                size_t lus = 0;
                const long n = std::stol(t.name.substr(4), &lus);
                neuf_nom = "blk." + std::to_string(n - 1) + t.name.substr(4 + lus);
            }
            const tensor_view* u = c.find(neuf_nom);
            gardes = gardes && u != nullptr && u->type == t.type && u->dims == t.dims && u->nbytes == t.nbytes &&
                std::memcmp(u->data, t.data, t.nbytes) == 0;
        }
        verifier(gardes && c.tensors().size() == attendus, "the blocks that stay move down with the same bytes");
        std::set<long> tous;
        for (long i = 0; i < blocs; ++i) tous.insert(i);
        for (const std::set<long>& mauvais : { std::set<long>{}, std::set<long>{ blocs }, std::set<long>{ -1 }, tous })
        {
            bool non = false;
            try { atelier::retirer_blocs(a, mauvais, sortie); }
            catch (const std::exception&) { non = true; }
            verifier(non, "no block, an unknown block or every block: refused");
        }

        // Un modèle dont des réglages se rangent bloc par bloc : ces tableaux perdent le même bloc.
        const auto poser = [&](const gulliver_test::tiny_gguf& g) {
            std::ofstream(origine, std::ios::binary)
                .write(reinterpret_cast<const char*>(g.bytes.data()), static_cast<std::streamsize>(g.bytes.size()));
        };
        std::filesystem::remove(origine);
        poser(gulliver_test::tiny_gguf_writer().build_mistral5());
        const model_file m(origine);
        atelier::retirer_blocs(m, { 1 }, sortie);
        const model_file n(sortie);
        verifier(n.reader().at("nemochonk.block_count").as_int() == 3, "one block less in the second model");
        bool autres = n.reader().metadata().size() == m.reader().metadata().size();
        int raccourcis = 0;
        for (const auto& [cle, v] : m.reader().metadata())
        {
            auto voulu = v.arr_int;
            if (cle.ends_with("feed_forward_length") || cle == "nemochonk.attention.head_count_kv")
            {
                voulu.erase(voulu.begin() + 1);
                ++raccourcis;
            }
            autres = autres && n.reader().at(cle).arr_int == voulu && n.reader().at(cle).arr_str == v.arr_str;
        }
        verifier(autres && raccourcis == 3, "the settings kept block by block lose the same block, the others stay");
        const tensor_view *x = m.find("blk.2.attn_norm.weight"), *y = n.find("blk.1.attn_norm.weight");
        verifier(x != nullptr && y != nullptr && std::memcmp(x->data, y->data, x->nbytes) == 0,
                 "the weights are still found after shorter metadata");

        // Un tableau par bloc que l'atelier ne connaît pas : refus.
        const std::string inconnu = (dossier / "inconnu.gguf").string();
        {
            const gulliver_test::tiny_gguf g = gulliver_test::tiny_gguf_writer().build_qwen4();
            std::ofstream(inconnu, std::ios::binary)
                .write(reinterpret_cast<const char*>(g.bytes.data()), static_cast<std::streamsize>(g.bytes.size()));
        }
        bool non = false;
        try { atelier::retirer_blocs(model_file(inconnu), { 1 }, sortie); }
        catch (const std::exception&) { non = true; }
        verifier(non, "an unknown setting kept block by block is refused");
    }
    catch (const std::exception& e)
    {
        std::printf("FAIL: %s\n", e.what());
        ++echecs;
    }
    if (echecs == 0) std::printf("all checks passed\n");
    else std::printf("%d check(s) failed\n", echecs);
    return echecs == 0 ? 0 : 1;
}
