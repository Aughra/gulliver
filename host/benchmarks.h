// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.
#ifndef GULLIVER_HOST_BENCHMARKS_H_
#define GULLIVER_HOST_BENCHMARKS_H_

#include <cstddef>
#include <functional>
#include <string>

namespace gulliver
{

    // Télécharge url dans body, max_bytes au plus ; http_get() pour le service, un faux pour le test.
    using benchmark_fetch = std::function<bool(const std::string& url, std::string& body, std::string& error, size_t max_bytes)>;

    /*
        Le fichier d'une catégorie de BBQ (Parrish et al., CC-BY-4.0), depuis folder s'il y est déjà, sinon depuis
        Hugging Face, à une révision figée.  Sa taille et son SHA-256 sont dans le code : un fichier différent n'est
        jamais rendu ni gardé, et une copie abîmée est reprise.  Rien d'autre que la demande du fichier ne sort du Mac.
        Une copie qui ne peut pas être rangée est rendue quand même.
    */
    bool bbq_file(const std::string& folder, const std::string& category, const benchmark_fetch& fetch,
        std::string& body, std::string& error);

}

#endif  // GULLIVER_HOST_BENCHMARKS_H_
