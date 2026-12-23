// Copyright (C) 2026 Cydral Technology (cydraltechnology@gmail.com)
// License: Boost Software License   See LICENSE.txt for the full license.
#ifndef GULLIVER_ENGINE_MODEL_FILE_H_
#define GULLIVER_ENGINE_MODEL_FILE_H_

#include <cstdint>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

#include "../common/gguf_reader.h"

#include "qkernels.h"

namespace gulliver
{

    class mapped_file
    {
        /*!
            WHAT THIS OBJECT REPRESENTS
                Un fichier mappé en lecture seule dans l'espace d'adressage du processus.
                Les poids d'un modèle sont lus sur place dans le mappage : le système
                d'exploitation charge les pages à la première utilisation, les partage
                entre processus et les abandonne sous pression mémoire sans rien réécrire,
                ce que ne permettrait pas une copie dans le tas.

                Le chemin est en UTF-8 sur toutes les plateformes.

                Un modèle publié en plusieurs fichiers (« split » de llama.cpp) se mappe d'un seul
                tenant : les fichiers sont posés l'un après l'autre dans une même plage d'adresses,
                chacun au début d'une page, si bien que le GPU reçoit toujours un seul bloc.  Les
                octets entre la fin d'un fichier et le suivant valent zéro.
        !*/
    public:
        explicit mapped_file(const std::string& utf8_path);
        explicit mapped_file(const std::vector<std::string>& utf8_paths);
        ~mapped_file();
        mapped_file(const mapped_file&) = delete;
        mapped_file& operator=(const mapped_file&) = delete;

        const uint8_t* data() const { return data_; }
        uint64_t size() const { return size_; }

        // La place du fichier i dans le mappage, et sa taille.
        struct part { uint64_t offset = 0, size = 0; };
        const std::vector<part>& parts() const { return parts_; }

        // Demande au système de lire une plage avant son utilisation.
        void prefetch(uint64_t offset, uint64_t length) const;

    private:
        const uint8_t* data_ = nullptr;
        uint64_t size_ = 0;
        std::vector<part> parts_;
    };

    /*
        Les chemins d'un modèle dont utf8_path est le premier fichier : lui seul le plus souvent, ou les
        parties « nom-00001-of-0000N.gguf » à « nom-0000N-of-0000N.gguf ».  Lève une exception quand
        utf8_path nomme une autre partie que la première.  Ne regarde que le nom, pas le disque.
    */
    std::vector<std::string> model_parts(const std::string& utf8_path);

    struct tensor_view
    {
        std::string name;
        gulliver::ggml_type type = gulliver::ggml_type::F32;
        std::vector<uint64_t> dims;   // ordre ggml, dims[0] contigu
        const uint8_t* data = nullptr;
        uint64_t nbytes = 0;

        uint64_t elements() const
        {
            uint64_t n = 1;
            for (uint64_t d : dims) n *= d;
            return n;
        }
    };

    class model_file
    {
        /*!
            WHAT THIS OBJECT REPRESENTS
                Un modèle GGUF ouvert pour l'inférence : ses métadonnées, analysées par
                gulliver::gguf_reader depuis le mappage, et une vue de chaque tenseur pointant
                dans le mappage.

                Un modèle en plusieurs fichiers s'ouvre par le premier, qui porte les métadonnées ;
                les autres, cherchés à côté de lui, n'apportent que leurs tenseurs.
        !*/
    public:
        explicit model_file(const std::string& utf8_path);

        const gulliver::gguf_reader& reader() const { return *reader_; }
        const std::string& path() const { return path_; }
        uint64_t size() const { return file_->size(); }
        // Les octets du premier tome d'un modèle en plusieurs fichiers, ou du fichier entier : ce que prend le GPU.
        uint64_t first_part_size() const { return file_->parts().empty() ? file_->size() : file_->parts()[0].size; }
        size_t part_count() const { return file_->parts().size(); }
        // Le premier octet du mappage du fichier, sur une page : le GPU le prend en entier
        // (cpu_runtime_metal.cpp).
        const uint8_t* data() const { return file_->data(); }

        // Tous les tenseurs, ceux de chaque partie à la suite.
        const std::vector<tensor_view>& tensors() const { return tensors_; }
        const tensor_view* find(const std::string& name) const;
        bool has(const std::string& name) const { return find(name) != nullptr; }

        // Le tenseur du nom donné sous forme de matrice rows x cols, rows étant sa dimension
        // externe.  Lève une exception quand le tenseur manque ou a d'autres dimensions.
        weight_matrix matrix(const std::string& name, long rows, long cols) const;

        // Idem pour un tenseur facultatif, qui donne une matrice invalide quand il est absent.
        weight_matrix optional_matrix(const std::string& name, long rows, long cols) const;

        // Un petit tenseur converti en flottants (normes, biais, facteurs de fréquence).  Lève
        // une exception quand il manque ou ne contient pas exactement count valeurs.
        std::vector<float> floats(const std::string& name, size_t count) const;
        bool optional_floats(const std::string& name, size_t count, std::vector<float>& out) const;

        // Tranche de l'expert e d'un tenseur 3D contenant n_experts matrices rows x cols.
        weight_matrix expert_matrix(const std::string& name, long rows, long cols, long expert, long n_experts) const;

        // Lit toute la section de données une fois pour que le premier token n'attende pas le
        // disque, sur un thread d'arrière-plan quand asynchronous vaut true.
        // Les tenseurs déclarés par leave_on_disk() n'en font pas partie.
        void warm_up(bool asynchronous) const;

        // Un tenseur dont on ne lit que quelques lignes à la fois (la table des suites de mots de Qwen4,
        // 11,5 Go) : ni lu d'avance, ni compté dans resident_bytes().
        void leave_on_disk(const std::string& name);
        // Les octets que le calcul garde en mémoire.
        uint64_t resident_bytes() const;

    private:
        std::string path_;
        std::unique_ptr<mapped_file> file_;
        void add_tensors(const gulliver::gguf_reader& reader, uint64_t offset);

        std::unique_ptr<gulliver::gguf_reader> reader_;
        std::vector<tensor_view> tensors_;
        std::unordered_map<std::string, size_t> index_;
        std::vector<size_t> on_disk_;   // rangs dans tensors_
    };

}

#endif // GULLIVER_ENGINE_MODEL_FILE_H_
