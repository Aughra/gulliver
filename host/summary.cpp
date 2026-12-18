// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.

/*
    Le résumé des longues discussions (voir summary.h) : la transcription, la consigne et le découpage en C++,
    les règles de texte en Swift (summary.swift), appelées par leurs fonctions C.
*/

#include "summary.h"

#include <algorithm>
#include <cmath>

#include "swift_bridge.h"
#include "titles.h"

extern "C"
{
    char* gulliver_distinct_lines(const char* text, long size, long* out);
}

namespace gulliver
{
    std::string distinct_lines(const std::string& text)
    {
        long n = 0;
        char* p = gulliver_distinct_lines(text.data(), static_cast<long>(text.size()), &n);
        return swift_bridge::take(p, n);
    }

    std::string summary_instructions(long words)
    {
        return "You keep the memory of a long discussion between a user and an assistant. Rewrite the previous "
            "summary, when there is one, together with the new exchanges, into a single summary that the assistant "
            "will read in place of these exchanges. Keep, in the order they came: the facts, figures, names, "
            "decisions and conclusions; the requests, preferences and constraints of the user; the code, commands "
            "and values that may be needed again, in short; the documents and the images by their names; the "
            "questions left open. Leave out greetings, repetitions and reasoning. Write in the language of the "
            "latest exchanges, as a compact list of points, in at most " + std::to_string(words) + " words.";
    }

    /*
        La transcription d'un seul message, telle que transcriptOf de web/js/context.js l'écrit : une question
        avec ses images nommées et ses documents, une réponse sans son raisonnement, les résultats des outils
        abrégés à 600 caractères.  Rend une chaîne vide pour une réponse qui n'a rien à dire, que la page
        n'ajoute pas à ses lignes.
        Un seul écart voulu avec la page, sur 1 824 cas comparés : une image ou un document **sans nom** donne
        ici une chaîne vide, là où JavaScript écrit le mot « undefined » ("[Image: undefined]").  La page ne
        produit jamais ce cas — les noms viennent du fichier choisi (web/js/files.js, web/js/images.js) — et
        donner ce mot à lire au modèle serait un défaut, non un comportement à garder.
    */
    static std::string transcript_line(const json& m)
    {
        if (m["role"].as_string() == "user")
        {
            std::string pictures, docs;
            if (m.contains("images") && m["images"].is_array())
                for (const auto& img : m["images"].elements())
                    pictures += (pictures.empty() ? "" : " ") + std::string("[Image: ") + img["name"].as_string() + "]";
            if (m.contains("attachments") && m["attachments"].is_array())
                for (const auto& a : m["attachments"].elements())
                    docs += (docs.empty() ? "" : ", ") + a["name"].as_string();
            return "User: " + (pictures.empty() ? "" : pictures + "\n") + m["content"].as_string()
                + (docs.empty() ? "" : "\n(documents: " + docs + ")");
        }
        std::string parts;
        if (m.contains("steps") && m["steps"].is_array())
            for (const auto& s : m["steps"].elements())
            {
                if (s.contains("toolCalls") && s["toolCalls"].is_array())
                    for (const auto& tc : s["toolCalls"].elements())
                        parts += (parts.empty() ? "" : "\n") + std::string("[") + tc["name"].as_string() + " "
                            + tc["arguments"].as_string() + ": " + keep_start(tc["result"].as_string(), 600) + "]";
                const std::string content = s["content"].as_string();
                if (!content.empty()) parts += (parts.empty() ? "" : "\n") + content;
            }
        return parts.empty() ? std::string() : "Assistant: " + parts;
    }

    std::string transcript_of(const json& messages)
    {
        std::string out;
        if (!messages.is_array()) return out;
        for (const auto& m : messages.elements())
        {
            const std::string line = transcript_line(m);
            // Une réponse vide ne donne aucune ligne, et ne compte donc pas dans les séparateurs.
            if (m["role"].as_string() != "user" && line.empty()) continue;
            out += (out.empty() ? "" : "\n\n") + line;
        }
        return out;
    }

    summary_part next_summary_part(const json& messages, long from, long to, long room, long limit, double scale,
        const std::string& summary)
    {
        summary_part part;
        part.from = from;
        part.to = from;
        if (!messages.is_array() || from >= to) return part;
        // chars de web/js/context.js : les caractères que tiennent n tokens.
        const auto chars = [scale](long n) {
            return static_cast<long>(std::floor(static_cast<double>(n) / std::max(scale, 1e-6)));
        };
        const long available = std::max(chars(static_cast<long>(std::floor(room / 4.0))),
            chars(room - limit - 400) - static_cast<long>(js_length(summary)));
        long j = from, length = 0;
        while (j < to)
        {
            json one = json::array();
            one.push_back(messages[static_cast<size_t>(j)]);
            const long piece = static_cast<long>(js_length(transcript_of(one))) + 2;
            if (j > from && length + piece > available) break;
            length += piece;
            ++j;
        }
        part.to = j;
        json slice = json::array();
        for (long i = from; i < j; ++i) slice.push_back(messages[static_cast<size_t>(i)]);
        part.transcript = keep_end(transcript_of(slice), static_cast<size_t>(std::max(0L, available)));
        return part;
    }
}
