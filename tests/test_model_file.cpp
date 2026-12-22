// Copyright (C) 2026 Cydral Technology (cydraltechnology@gmail.com)
// License: Boost Software License   See LICENSE.txt for the full license.
/*
    Vérifie le chargement de fichiers GGUF abîmés.

        test_model_file [folder]

    Un tout petit modèle est écrit dans le dossier (le dossier courant par défaut), puis des copies
    de lui avec un champ de l'en-tête abîmé : fichiers tronqués, nombres et tailles au-delà de
    toute borne, dimensions dont les produits débordent, décalages hors du fichier, vocabulaire
    absurde, alignement cassé, nombres non finis.  Chaque copie passe par le chargement du moteur
    (model_file, read_model_config, le tokenizer et cpu_runtime) et doit être refusée par une
    exception, sans plantage et sans aucune allocation de plus de 256 Mo ; le fichier intact doit
    se charger et calculer une passe.

    Une copie de plus de 2 Gio, dont le dernier tenseur se trouve au-delà de 2 Gio, le reste étant
    un trou qui ne prend pas de place sur le disque, doit se charger aussi, par le fichier mappé et
    par un flux de fichier : la bibliothèque standard de Visual Studio compte un tampon de flux
    dans un int.  Les valeurs de ce tenseur sont distinctes de celles de tous les autres tenseurs,
    pour qu'une lecture à un autre décalage se voie : chaque valeur lue est vérifiée, et le moteur
    doit calculer les logits du même modèle écrit dans un petit fichier.
*/

#include <fcntl.h>
#include <sys/types.h>
#include <unistd.h>

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <stdexcept>
#include <string>
#include <vector>

#include "../engine/hf_tokenizer.h"

#include "../engine/cpu_runtime.h"
#include "tiny_gguf.h"

namespace
{
    // La plus grande allocation qu'un chargement peut demander ; au-delà, l'allocateur la refuse et
    // le test la compte.
    const size_t allocation_limit = size_t(256) << 20;
    std::atomic<long> large_allocations{0};

    void* allocate(size_t n)
    {
        if (n > allocation_limit)
        {
            ++large_allocations;
            throw std::bad_alloc();
        }
        if (void* p = std::malloc(n ? n : 1)) return p;
        throw std::bad_alloc();
    }
}

void* operator new(size_t n) { return allocate(n); }
void* operator new[](size_t n) { return allocate(n); }
void operator delete(void* p) noexcept { std::free(p); }
void operator delete[](void* p) noexcept { std::free(p); }
void operator delete(void* p, size_t) noexcept { std::free(p); }
void operator delete[](void* p, size_t) noexcept { std::free(p); }

using namespace gulliver;
using gulliver_test::tiny_gguf;

namespace
{
    int failures = 0;

    void expect(bool ok, const std::string& what)
    {
        if (!ok)
        {
            ++failures;
            std::printf("FAILED: %s\n", what.c_str());
        }
    }

    // Le chargement du moteur, puis une passe sur quelques tokens, dont les logits vont dans out
    // quand il est donné ; la raison d'un refus.
    std::string load(const std::string& path, std::vector<float>* out = nullptr)
    {
        try
        {
            auto file = std::make_shared<model_file>(path);
            const model_config cfg = read_model_config(*file);
            gulliver::hf_tokenizer tok;
            tok.load_from_gguf(file->reader());
            if (static_cast<long>(tok.size()) != cfg.vocab) return "vocabulary";
            thread_pool pool(2);
            cpu_runtime rt(file, cfg, pool, size_t(4) << 20, 16);
            const int seq = rt.create_sequence();
            if (!rt.reserve_sequence(seq, 8)) return "reserve";
            forward_batch b;
            b.tokens = { 1, 2, 3, 4 };
            b.segments.push_back({ seq, 0, 4 });
            b.logit_rows.push_back(3);
            std::vector<float> logits;
            rt.forward(b, logits);
            if (static_cast<long>(logits.size()) != cfg.vocab) return "logits";
            for (float x : logits)
                if (!std::isfinite(x)) return "non-finite logits";
            if (out) out->swap(logits);
            return std::string();
        }
        catch (const std::exception& e)
        {
            return std::string("refused: ") + e.what();
        }
    }

    // Fixe le champ de l'étiquette donnée en octets, comme le fait tiny_gguf::with() dans une copie.
    void set_field(const tiny_gguf& model, std::vector<unsigned char>& bytes, const std::string& label, uint64_t value)
    {
        const gulliver_test::gguf_field* f = model.find(label);
        expect(f != nullptr, "no field " + label);
        if (f)
            for (size_t i = 0; i < f->size; ++i) bytes[f->offset + i] = static_cast<unsigned char>(value >> (8 * i));
    }

    /*
        Une copie du fichier avec un caractère d'une chaîne changé sur place : la chaîne dont le
        champ de longueur porte l'étiquette "length " + label, son caractère d'indice index mis à c.
    */
    std::vector<unsigned char> renamed(const tiny_gguf& model, const std::string& label, size_t index, char c)
    {
        std::vector<unsigned char> b = model.bytes;
        const gulliver_test::gguf_field* f = model.find("length " + label);
        expect(f != nullptr, "no string " + label);
        if (f) b[f->offset + f->size + index] = static_cast<unsigned char>(c);
        return b;
    }

    void refused(const tiny_gguf& model, const std::string& name, const std::vector<unsigned char>& bytes,
        const std::string& path)
    {
        expect(model.save(path, bytes), "write " + path);
        const long before = large_allocations.load();
        const std::string r = load(path);
        expect(r.compare(0, 8, "refused:") == 0, name + " loaded (" + (r.empty() ? std::string("no error") : r) + ")");
        expect(large_allocations.load() == before, name + " asked for more than 256 MB");
    }

    // Écrit head au début d'un fichier et tail au décalage at, les octets entre les deux formant un
    // trou qui ne prend pas de place sur le disque (un fichier creux sur NTFS).
    bool write_sparse(const std::string& path, const std::vector<unsigned char>& head, uint64_t at,
        const std::vector<unsigned char>& tail)
    {
        const int fd = ::open(path.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0644);
        if (fd < 0) return false;
        auto put = [&](uint64_t offset, const std::vector<unsigned char>& b) {
            return ::pwrite(fd, b.data(), b.size(), static_cast<off_t>(offset)) == static_cast<ssize_t>(b.size());
        };
        const bool ok = put(0, head) && put(at, tail);
        return ::close(fd) == 0 && ok;
    }

    // Les octets d'un tenseur lus par r, ou un vecteur vide avec la raison dans why.
    std::vector<uint8_t> tensor_bytes(gulliver::gguf_reader& r, const std::string& name, std::string& why)
    {
        try
        {
            for (const auto& t : r.tensors())
                if (t.name == name)
                {
                    std::vector<uint8_t> raw;
                    r.read_tensor_raw(t, raw);
                    return raw;
                }
            why = "no tensor " + name;
        }
        catch (const std::exception& e)
        {
            why = e.what();
        }
        return std::vector<uint8_t>();
    }

    // La valeur d'indice k de output_norm.weight dans le gros fichier : aucun autre tenseur ne la
    // contient.
    float pattern(size_t k)
    {
        return 0.5f + static_cast<float>(k) / 64.0f;
    }

    // Si raw contient les flottants pattern(0), pattern(1)... d'un tenseur de count valeurs.
    bool holds_pattern(const std::vector<uint8_t>& raw, size_t count)
    {
        if (raw.size() != count * sizeof(float)) return false;
        for (size_t k = 0; k < count; ++k)
        {
            float v;
            std::memcpy(&v, raw.data() + k * sizeof(float), sizeof(float));
            if (v != pattern(k)) return false;
        }
        return true;
    }

    /*
        Le tout petit modèle avec son dernier tenseur, output_norm.weight, rempli du motif et
        déplacé 2 Gio plus loin, lu de toutes les façons dont le moteur le lit.  Le moteur doit
        calculer les logits du même modèle écrit sans le trou.
    */
    void large_file(const tiny_gguf& model, const std::string& folder)
    {
        const char* field = "offset output_norm.weight";
        const gulliver_test::gguf_field* f = model.find(field);
        expect(f != nullptr && f->size == 8, std::string("no field ") + field);
        if (!f) return;
        uint64_t original = 0;
        for (size_t i = 0; i < 8; ++i) original |= static_cast<uint64_t>(model.bytes[f->offset + i]) << (8 * i);
        const size_t start = model.header_end + static_cast<size_t>(original);
        const size_t count = (model.bytes.size() - start) / sizeof(float);
        std::vector<unsigned char> bytes = model.bytes;
        for (size_t k = 0; k < count; ++k)
        {
            const float v = pattern(k);
            std::memcpy(&bytes[start + k * sizeof(float)], &v, sizeof(float));
        }

        const std::string small_path = folder + "test_model_file_pattern.gguf";
        std::vector<float> reference;
        expect(model.save(small_path, bytes), "write " + small_path);
        const std::string r0 = load(small_path, &reference);
        std::remove(small_path.c_str());
        expect(r0.empty(), "the model with the pattern does not load: " + r0);

        const std::string path = folder + "test_model_file_large.gguf";
        const uint64_t moved = original + (uint64_t(1) << 31);
        std::vector<unsigned char> head = bytes;
        set_field(model, head, field, moved);
        const std::vector<unsigned char> tail(head.begin() + static_cast<std::ptrdiff_t>(start), head.end());
        head.resize(start);
        const uint64_t size = model.header_end + moved + tail.size();
        if (!write_sparse(path, head, model.header_end + moved, tail))
        {
            expect(false, "write the file of more than 2 GiB");
            return;
        }
        std::vector<float> logits;
        const std::string r = load(path, &logits);
        expect(r.empty(), "the file of more than 2 GiB does not load: " + r);
        bool same = r.empty() && r0.empty() && logits.size() == reference.size();
        for (size_t i = 0; same && i < logits.size(); ++i)
            same = std::fabs(logits[i] - reference[i]) <= 1e-5f * std::max(1.0f, std::fabs(reference[i]));
        expect(same, "the logits computed from the file of more than 2 GiB differ from those of the small file");
        try
        {
            mapped_file m(path);
            gulliver::gguf_reader mapped(m.data(), m.size());
            std::string why;
            expect(mapped.size() == size, "the mapped reader gives " + std::to_string(mapped.size()) + " bytes");
            expect(holds_pattern(tensor_bytes(mapped, "output_norm.weight", why), count),
                "the mapped reader does not read the values of the tensor beyond 2 GiB " + why);
            gulliver::gguf_reader stream(path);
            expect(stream.size() == size, "the file reader gives " + std::to_string(stream.size()) + " bytes");
            expect(holds_pattern(tensor_bytes(stream, "output_norm.weight", why), count),
                "the file reader does not read the values of the tensor beyond 2 GiB " + why);
        }
        catch (const std::exception& e)
        {
            expect(false, std::string("the file of more than 2 GiB is refused: ") + e.what());
        }
        std::remove(path.c_str());
        std::printf("  file of %llu bytes, last tensor beyond 2 GiB: %s\n", static_cast<unsigned long long>(size),
            !r.empty() ? r.c_str() : same ? "loaded, the values read and the logits checked"
            : "loaded, other logits");
    }

    // Une partie d'un modèle coupé en plusieurs fichiers : les tenseurs [first, last) du modèle entier.
    struct split_values { uint64_t no = 0, count = 0, tensors = 0; };

    std::vector<unsigned char> make_part(const tiny_gguf& model, size_t first, size_t last, const split_values& v)
    {
        const gulliver::gguf_reader g(model.bytes.data(), model.bytes.size());
        std::vector<unsigned char> b;
        auto number = [&](uint64_t x, size_t bytes) {
            for (size_t i = 0; i < bytes; ++i) b.push_back(static_cast<unsigned char>(x >> (8 * i)));
        };
        auto text = [&](const std::string& s) {
            number(s.size(), 8);
            b.insert(b.end(), s.begin(), s.end());
        };
        number(0x46554747u, 4);
        number(3, 4);
        number(last - first, 8);
        uint64_t kv = 0;
        for (size_t i = 0; i < 8; ++i) kv |= static_cast<uint64_t>(model.bytes[16 + i]) << (8 * i);
        // Seule la première partie porte les métadonnées du modèle.
        number(v.no == 0 ? kv + 3 : 3, 8);
        if (v.no == 0)
            b.insert(b.end(), model.bytes.begin() + 24, model.bytes.begin()
                + static_cast<std::ptrdiff_t>(model.find("length name token_embd.weight")->offset));
        text("split.no"); number(2, 4); number(v.no, 2);
        text("split.count"); number(2, 4); number(v.count, 2);
        text("split.tensors.count"); number(5, 4); number(v.tensors, 4);
        const auto& list = g.tensors();
        const uint64_t base = first < last ? list[first].offset : 0;
        uint64_t end = base;
        for (size_t t = first; t < last; ++t)
        {
            text(list[t].name);
            number(list[t].dims.size(), 4);
            for (uint64_t d : list[t].dims) number(d, 8);
            number(static_cast<uint64_t>(list[t].type), 4);
            number(list[t].offset - base, 8);
            end = list[t].offset + list[t].nbytes;
        }
        while (b.size() % 32 != 0) b.push_back(0);
        b.insert(b.end(), model.bytes.begin() + static_cast<std::ptrdiff_t>(model.header_end + base),
            model.bytes.begin() + static_cast<std::ptrdiff_t>(model.header_end + end));
        return b;
    }

    // Un modèle en deux fichiers donne les nombres du modèle entier ; des parties mal assorties sont refusées.
    void split_model(const tiny_gguf& model, const std::string& folder)
    {
        const std::string whole = folder + "test_model_file_whole.gguf";
        const std::string one = folder + "test_model_file-00001-of-00002.gguf";
        const std::string two = folder + "test_model_file-00002-of-00002.gguf";
        const size_t n = gulliver::gguf_reader(model.bytes.data(), model.bytes.size()).tensors().size();
        const size_t half = n / 2;
        auto part_one = [&](split_values v, size_t last) { expect(model.save(one, make_part(model, 0, last, v)), "write " + one); };
        auto part_two = [&](split_values v, size_t first) { expect(model.save(two, make_part(model, first, n, v)), "write " + two); };
        auto refused_for = [&](const std::string& path, const std::string& reason) {
            const std::string r = load(path);
            expect(r.find(reason) != std::string::npos, "expected a refusal with \"" + reason + "\", got: " + r);
        };

        std::vector<float> reference, logits;
        expect(model.save(whole, model.bytes), "write " + whole);
        expect(load(whole, &reference).empty(), "the whole model does not load");
        part_one({ 0, 2, n }, half);
        part_two({ 1, 2, n }, half);
        const std::string r = load(one, &logits);
        expect(r.empty(), "the model in two files does not load: " + r);
        expect(!reference.empty() && logits == reference, "the model in two files gives other logits");
        try
        {
            model_file f(one);
            expect(f.part_count() == 2 && f.tensors().size() == n, "the model in two files lost tensors");
            const uint64_t before = f.resident_bytes();
            f.leave_on_disk("token_embd.weight");
            f.leave_on_disk("token_embd.weight");
            expect(before == f.size() && f.resident_bytes() == before - f.find("token_embd.weight")->nbytes,
                "the tensor left on the disk is counted");
            f.warm_up(false);
        }
        catch (const std::exception& e)
        {
            expect(false, std::string("the model in two files: ") + e.what());
        }

        refused_for(two, "open its first part");
        part_two({ 1, 3, n }, half);
        refused_for(one, "does not belong with the others");
        part_two({ 0, 2, n }, half);
        refused_for(one, "does not belong with the others");
        part_two({ 1, 2, n + 1 }, half);
        refused_for(one, "does not belong with the others");
        part_two({ 1, 2, n }, half + 1);
        refused_for(one, "expected");
        part_two({ 1, 2, n }, half - 1);
        refused_for(one, "two parts of the model hold the tensor");
        std::remove(two.c_str());
        refused_for(one, "cannot open");
        expect(model.save(whole, make_part(model, 0, half, { 0, 2, n })), "write " + whole);
        refused_for(whole, "lost its part number");
        for (const std::string& p : { whole, one, two }) std::remove(p.c_str());

        expect(model_parts("a.gguf").size() == 1 && model_parts("m-00001-of-0000x.gguf").size() == 1
            && model_parts("m-00001-of-00001.gguf").size() == 1, "a whole model is taken for a split one");
        const auto three = model_parts("d/m-00001-of-00003.gguf");
        expect(three.size() == 3 && three[2] == "d/m-00003-of-00003.gguf", "the names of the parts");
        std::printf("  model in two files: %s\n", r.empty() ? "loaded, same logits; 8 mismatches refused" : r.c_str());
    }
}

int main(int argc, char** argv)
{
    const std::string folder = argc > 1 ? std::string(argv[1]) + "/" : std::string();
    const std::string path = folder + "test_model_file.gguf";
    const tiny_gguf model = gulliver_test::tiny_gguf_writer().build();

    // Le fichier intact.
    expect(model.save(path, model.bytes), "write the model");
    const std::string intact = load(path);
    expect(intact.empty(), "the intact model does not load: " + intact);
    std::printf("  intact model: %s\n", intact.empty() ? "loaded, one pass computed" : intact.c_str());

    split_model(model, folder);

    long cases = 0;
    auto damaged = [&](const std::string& name, const std::vector<unsigned char>& bytes) {
        refused(model, name, bytes, path);
        ++cases;
    };

    // Fichiers tronqués.
    for (size_t cut : { size_t(0), size_t(3), size_t(8), size_t(20), size_t(100), model.header_end / 2,
        model.header_end - 1, model.header_end + 100, model.bytes.size() - 1 })
    {
        std::vector<unsigned char> b(model.bytes.begin(), model.bytes.begin() + static_cast<std::ptrdiff_t>(cut));
        damaged("a file truncated at " + std::to_string(cut) + " bytes", b);
    }

    // Nombres, longueurs et dimensions au-delà de toute borne.
    const uint64_t huge[] = { uint64_t(1) << 31, uint64_t(1) << 40, uint64_t(1) << 62, (uint64_t(1) << 62) + 2,
        ~uint64_t(0) };
    const char* fields[] = { "tensor_count", "kv_count", "count tokenizer.ggml.tokens", "count tokenizer.ggml.merges",
        "count tokenizer.ggml.token_type", "length key qwen3.block_count", "length value tokenizer.chat_template",
        "length name token_embd.weight", "dim0 token_embd.weight", "dim1 token_embd.weight",
        "dim0 blk.0.ffn_down.weight", "offset token_embd.weight", "offset output_norm.weight",
        "kv qwen3.block_count", "kv qwen3.embedding_length", "kv qwen3.feed_forward_length",
        "kv qwen3.attention.head_count", "kv qwen3.attention.head_count_kv", "kv qwen3.attention.key_length",
        "kv qwen3.attention.value_length", "kv qwen3.rope.dimension_count", "kv qwen3.context_length",
        "kv general.alignment" };
    for (const char* f : fields)
    {
        expect(model.find(f) != nullptr, std::string("no field ") + f);
        for (uint64_t v : huge) damaged(std::string(f) + " = " + std::to_string(v), model.with(f, v));
    }
    // Des valeurs qu'un fichier sain ne contient jamais.
    damaged("no layer", model.with("kv qwen3.block_count", 0));
    damaged("more layers than tensors", model.with("kv qwen3.block_count", 1000));
    damaged("heads not a multiple of the key/value heads", model.with("kv qwen3.attention.head_count_kv", 3));
    damaged("an odd head dimension", model.with("kv qwen3.attention.key_length", 15));
    damaged("an alignment of 0", model.with("kv general.alignment", 0));
    damaged("an alignment of 48", model.with("kv general.alignment", 48));
    damaged("a tensor of no dimension", model.with("ndim blk.0.attn_q.weight", 0));
    damaged("a tensor of 9 dimensions", model.with("ndim blk.0.attn_q.weight", 9));
    damaged("an unknown tensor type", model.with("type blk.0.attn_q.weight", 99));
    damaged("an unknown metadata type", model.with("vtype qwen3.block_count", 99));
    damaged("an unknown element type", model.with("element type tokenizer.ggml.token_type", 99));
    // Sur l'alignement, pour que ce soient les bornes des données, et non l'alignement, qui le refusent.
    damaged("a tensor at the end of the file", model.with("offset blk.1.ffn_down.weight",
        (model.bytes.size() - model.header_end) / 32 * 32 - 32));
    damaged("an empty vocabulary", model.with("count tokenizer.ggml.tokens", 0));
    const uint32_t nan = 0x7FC00000u, inf = 0x7F800000u;
    damaged("a rotary base NaN", model.with("kv qwen3.rope.freq_base", nan));
    damaged("an infinite rotary base", model.with("kv qwen3.rope.freq_base", inf));
    damaged("an infinite epsilon", model.with("kv qwen3.attention.layer_norm_rms_epsilon", inf));
    // Des noms donnés deux fois, que les lecteurs du fichier pourraient prendre pour des entrées
    // différentes.
    damaged("a metadata key given twice", renamed(model, "key tokenizer.ggml.eos_token_id", 15, 'b'));
    damaged("a tensor name given twice", renamed(model, "name blk.0.attn_k.weight", 11, 'q'));
    // Des données de tenseur hors de l'alignement, et des lignes qui coupent les blocs d'un type quantifié.
    damaged("a tensor off the alignment", model.with("offset token_embd.weight", 4));
    {
        std::vector<unsigned char> b = model.with("type blk.0.attn_q.weight", 8);   // Q8_0, blocs de 32
        set_field(model, b, "dim0 blk.0.attn_q.weight", 80);
        set_field(model, b, "dim1 blk.0.attn_q.weight", 64);
        damaged("rows of 80 values in blocks of 32", b);
    }

    std::remove(path.c_str());
    std::printf("  %ld damaged files refused, no allocation beyond %zu MB\n", cases, allocation_limit >> 20);
    large_file(model, folder);
    if (failures)
    {
        std::printf("%d checks FAILED\n", failures);
        return 1;
    }
    std::printf("all checks passed\n");
    return 0;
}
