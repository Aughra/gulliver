// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.
#ifndef PSD_ERROR_H_
#define PSD_ERROR_H_

/*
    L'erreur de base du moteur de Pseudalis (phase 2 de la fusion, étape 2.1), à la place de dlib::error : toutes les
    erreurs des fichiers repris de dlib (xml_error, pdf_error, deflate_error, crypto_error...) en dérivent.  Son texte
    est celui de dlib::error, puisqu'il peut finir dans un résultat : le message donné, ou "EUNSPECIFIED" s'il est
    vide (le seul type d'erreur que le moteur emploie).
*/

#include <exception>
#include <string>

/*
    Les vérifications des fichiers repris de dlib : DLIB_CASSERT, toujours active, devient PSD_CHECK, qui lève une
    psd::error (le nom du fichier sans son chemin, pour ne rien dire du Mac qui a construit le moteur) ;
    DLIB_ASSERT, que le moteur coupait déjà (DLIB_DISABLE_ASSERTS), devient PSD_ASSERT, qui ne fait rien.
*/
#define PSD_CHECK(cond, ...)                                                                                    \
    do                                                                                                          \
    {                                                                                                           \
        if (!(cond))                                                                                            \
            throw ::psd::error(std::string("internal check failed: ") + #cond + " (" + __FILE_NAME__ + ":" +   \
                               std::to_string(__LINE__) + ")");                                                 \
    } while (0)
#define PSD_ASSERT(...) ((void)0)

namespace psd
{
    class error : public std::exception
    {
    public:
        error() = default;
        explicit error(const std::string& message) : info(message) {}

        const char* what() const noexcept override { return info.empty() ? "EUNSPECIFIED" : info.c_str(); }

        const std::string info;
    };
}

#endif // PSD_ERROR_H_
