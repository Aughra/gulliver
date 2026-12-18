// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.

/*
    Les titres des discussions (voir titles.h) : la demande au modèle, en C++, et les règles de texte, en Swift
    (titles.swift, depuis Gulliver 7.39.0 ; avant : titles.mm), appelées par leurs fonctions C.
*/

#include "titles.h"

#include "swift_bridge.h"

extern "C"
{
    char* gulliver_js_trim(const char* text, long size, long* out);
    long gulliver_js_length(const char* text, long size);
    char* gulliver_keep_start(const char* text, long size, long max, long* out);
    char* gulliver_keep_end(const char* text, long size, long max, long* out);
    char* gulliver_clean_title(const char* text, long size, long* out);
    bool gulliver_poor_title(const char* title, long title_size, const char* question, long question_size);
}

namespace gulliver
{
    using swift_bridge::take;

    std::string js_trim(const std::string& text)
    {
        long n = 0;
        char* p = gulliver_js_trim(text.data(), static_cast<long>(text.size()), &n);
        return take(p, n);
    }

    size_t js_length(const std::string& text)
    {
        return static_cast<size_t>(gulliver_js_length(text.data(), static_cast<long>(text.size())));
    }

    std::string keep_start(const std::string& text, size_t max)
    {
        long n = 0;
        char* p = gulliver_keep_start(text.data(), static_cast<long>(text.size()), static_cast<long>(max), &n);
        return take(p, n);
    }

    std::string keep_end(const std::string& text, size_t max)
    {
        long n = 0;
        char* p = gulliver_keep_end(text.data(), static_cast<long>(text.size()), static_cast<long>(max), &n);
        return take(p, n);
    }

    std::string clean_title(const std::string& text)
    {
        long n = 0;
        char* p = gulliver_clean_title(text.data(), static_cast<long>(text.size()), &n);
        return take(p, n);
    }

    bool poor_title(const std::string& title, const std::string& question)
    {
        return gulliver_poor_title(title.data(), static_cast<long>(title.size()), question.data(),
            static_cast<long>(question.size()));
    }

    json title_messages(const std::string& question, bool again)
    {
        // Des exemples de titres, qui montrent à un petit modèle qu'un titre nomme le sujet du message en quelques mots
        // et dans sa langue, sans sa réponse ni ses premiers mots.  Le français est la seule langue du fork.
        static const char* const examples[][3] = {
            { "French", "Je suis infirmière à Lyon. En une ligne, c'est quoi le triage ?", "Définition du triage" },
            { "French", "Peux-tu m'expliquer comment fonctionne la photosynthèse ?", "Fonctionnement de la photosynthèse" },
            { "French", "Calcule 15 % de 80 et explique le calcul.", "Calcul de pourcentage" },
            { "French", "Écris un court poème sur la mer.", "Poème sur la mer" },
            { "French", "Comment inverser une liste chaînée en Java ?", "Inversion d'une liste en Java" }
        };
        json out = json::array();
        const auto message = [](const char* role, const std::string& content) {
            json m = json::object();
            m["role"] = role;
            m["content"] = content;
            return m;
        };
        out.push_back(message("system", "You give a short title to a discussion from its first message. The title names "
            "the topic in two to six words, as a noun phrase, in the language given. It never answers the message and "
            "never copies it. Answer with the title alone."));
        for (const auto& e : examples)
        {
            out.push_back(message("user", std::string("Language: ") + e[0] + "\nMessage: " + e[1]));
            out.push_back(message("assistant", e[2]));
        }
        out.push_back(message("user", "Language: French\nMessage: " + question
            + (again ? "\nThe title uses other words than the message: it names the kind of request." : "")));
        return out;
    }
}
