// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.
#ifndef GULLIVER_HOST_EXTERNAL_LIBRARY_H_
#define GULLIVER_HOST_EXTERNAL_LIBRARY_H_

/*
    La bibliothèque externe (2026-12-28) : les passages que Gulliver copie d'autres projets du Mac, les référentiels de
    Tortue Tech ("tortuetech"), les mails ("mails") et les articles ("articles") de Robby.  Elle vit dans sa propre base
    (externe/bibliotheque.db), que le programme bibliotheque_externe écrit et que le service lit.

    Plus de cent mille passages : les relire à chaque question prendrait des secondes.  Les vecteurs sont donc gardés en
    mémoire, sur 8 bits par nombre (un kilo-octet par passage), et tous comparés à la question ; les textes restent dans
    la base.  Ils sont chargés à la première question, et relus quand la révision de la base change.

    Un passage "flagged" porte des signes de consignes cachées (content_guard.h) : il est gardé, jamais cherché.
*/

#include <cstdint>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include "sqlite_db.h"
#include "store.h"

namespace gulliver
{
    struct external_passage
    {
        std::string source;
        std::string key;       // l'identité du passage chez lui
        std::string hash;      // change quand son texte ou son titre change
        std::string doc;
        std::string name;      // ce que la réponse cite
        std::string where;
        int64_t ordinal = 0;
        std::string text;
        bool flagged = false;
        std::vector<float> vector;
    };

    struct external_source
    {
        std::string source;
        int64_t documents = 0;
        int64_t passages = 0;
        int64_t flagged = 0;
        int64_t updated = 0;   // la dernière mise à jour menée à son terme, 0 s'il n'y en a pas
    };

    class external_library
    {
    public:
        explicit external_library(std::string path) : path_(std::move(path)) {}

        // La base existe-t-elle ?  Lire n'en crée jamais une.
        bool exists() const;

        // Pour le programme qui l'écrit.  use_model() crée la base et la vide si elle vient d'un autre modèle.
        void use_model(const std::string& model);
        std::map<std::string, std::string> hashes(const std::string& source);
        void put(const std::vector<external_passage>& passages);
        void remove(const std::string& source, const std::vector<std::string>& keys);
        void forget(const std::string& source);
        void publish();                                          // les écritures deviennent cherchables
        void finished(const std::string& source, int64_t now);   // publish(), et la date de la source

        std::vector<external_source> sources();

        /*
            Les passages de ces sources les plus proches de la question, le meilleur d'abord : au plus limit, de cosinus
            d'au moins floor.  Rien si la base n'existe pas ou vient d'un autre modèle que model.
        */
        std::vector<chunk_record> search(const std::vector<float>& question, const std::string& model,
            const std::vector<std::string>& sources, size_t limit, double floor);

    private:
        struct table
        {
            int64_t revision = -1;
            size_t dimension = 0;
            std::string model;
            std::vector<std::string> names;    // les sources
            std::vector<int64_t> ids;
            std::vector<uint8_t> source;       // un rang dans names
            std::vector<int8_t> vectors;
            std::vector<float> norms;
        };

        gulliver::database& db();
        std::string meta(const std::string& key);
        void set_meta(const std::string& key, const std::string& value);
        std::shared_ptr<const table> loaded();

        std::string path_;
        std::mutex m_;
        gulliver::database db_;
        std::shared_ptr<const table> table_;
    };
}

#endif // GULLIVER_HOST_EXTERNAL_LIBRARY_H_
