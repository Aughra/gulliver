// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.

/*
    L'épreuve des 40 questions (voir epreuve_core.h) : les questions, les blocs de la sortie et la note, en C++ ; le
    texte (réponse finale, nombres, motifs, mots) en Swift (epreuve_core.swift, Gulliver 7.44.0 ; avant :
    epreuve_core.mm), appelé par ses fonctions C.
*/

#include "epreuve_core.h"

#include <cmath>
#include <cstdlib>

#include "../common/platform.h"
#include "../host/spotlight.h"
#include "../host/swift_bridge.h"

extern "C"
{
    char* gulliver_epreuve_strip(const char* text, long size, long* out);
    char* gulliver_epreuve_final_answer(const char* text, long size, long* out);
    char* gulliver_epreuve_plain(const char* text, long size, long* out);
    double gulliver_epreuve_number(const char* text, long size, bool* found);
    bool gulliver_epreuve_motif(const char* text, long size, const char* pattern, long pattern_size);
    bool gulliver_epreuve_whole_word(const char* text, long size, const char* word, long word_size);
}

namespace gulliver
{
    namespace
    {
        using swift_bridge::take;

        std::string strip(const std::string& s)
        {
            long n = 0;
            char* p = gulliver_epreuve_strip(s.data(), static_cast<long>(s.size()), &n);
            return take(p, n);
        }
    }

    std::vector<epreuve_question> load_epreuve_questions(const std::string& path)
    {
        std::vector<epreuve_question> out;
        std::string text;
        json j;
        if (!read_file(path, text, 16u << 20) || !json::parse(text, j)) return out;
        for (const json& q : j["questions"].elements())
        {
            epreuve_question e;
            e.id = q["id"].str();
            e.theme = q["theme"].str();
            e.type = q["type"].str();
            e.question = q["question"].str();
            // Une question sur documents (9.38.0) : ses extraits, mis en forme comme le service les donne au modèle,
            // puis la question et la consigne commune.  Un extrait inconnu rend le jeu entier illisible.
            if (q["extraits"].is_array())
            {
                std::vector<block_excerpt> excerpts;
                for (const json& id : q["extraits"].elements())
                {
                    const json& x = j["extraits"][id.str()];
                    if (!x.is_object()) return {};
                    block_excerpt b;
                    b.name = x["document"].str();
                    b.where = x["location"].str();
                    b.text = x["texte"].str();
                    excerpts.push_back(b);
                }
                e.question = excerpts_block(excerpts) + "\n\n" + e.question + "\n" + j["consigne"].str();
            }
            e.expected = q["attendu"];
            e.forbidden = q["interdit"];
            out.push_back(e);
        }
        return out;
    }

    // Les blocs, dans l'ordre des questions ; avec tails, la ligne « --- » de chacun (vide sans bloc).
    static std::vector<std::string> blocks_and_tails(const std::string& output,
        const std::vector<epreuve_question>& questions, std::vector<std::string>* tails)
    {
        // Python : output.split("\n=== ")[1:], puis head, _, body = part.partition("\n").
        std::vector<std::pair<std::string, std::string>> found;
        std::vector<std::string> whole;
        const std::string sep = "\n=== ";
        size_t at = output.find(sep);
        while (at != std::string::npos)
        {
            const size_t start = at + sep.size();
            const size_t next = output.find(sep, start);
            const std::string part = output.substr(start, next == std::string::npos ? std::string::npos : next - start);
            const size_t nl = part.find('\n');
            std::string head = nl == std::string::npos ? part : part.substr(0, nl);
            std::string body = nl == std::string::npos ? std::string() : part.substr(nl + 1);
            found.push_back({strip(head), body});
            whole.push_back(part);
            at = next;
        }
        std::vector<std::string> out;
        for (const epreuve_question& q : questions)
        {
            std::string block;
            // Le dernier bloc d'une même question l'emporte, comme dans le dictionnaire de Python.
            for (const auto& f : found)
                if (f.first == q.question) block = f.second;
            // Une question sur plusieurs lignes (un programme à lire, 9.36.0) : la partie commence par elle en entier.
            if (q.question.find('\n') != std::string::npos)
                for (const std::string& part : whole)
                    if (part.rfind(q.question + "\n", 0) == 0)
                    {
                        block = part.substr(q.question.size() + 1);
                    }
            const size_t end = block.rfind("\n--- ");
            if (tails) tails->push_back(end == std::string::npos ? std::string() : block.substr(end + 1));
            if (end != std::string::npos) block = block.substr(0, end);
            out.push_back(block);
        }
        return out;
    }

    std::vector<std::string> epreuve_blocks(const std::string& output, const std::vector<epreuve_question>& questions)
    {
        return blocks_and_tails(output, questions, nullptr);
    }

    std::vector<size_t> epreuve_interrupted(const std::string& output, const std::vector<epreuve_question>& questions)
    {
        std::vector<std::string> tails;
        blocks_and_tails(output, questions, &tails);
        std::vector<size_t> out;
        for (size_t i = 0; i < tails.size(); ++i)
            if (!tails[i].empty() && tails[i].find("\"finish_reason\"") == std::string::npos) out.push_back(i);
        return out;
    }

    std::string epreuve_final_answer(const std::string& block_text)
    {
        long n = 0;
        char* p = gulliver_epreuve_final_answer(block_text.data(), static_cast<long>(block_text.size()), &n);
        return take(p, n);
    }

    std::string epreuve_plain(const std::string& text)
    {
        long n = 0;
        char* p = gulliver_epreuve_plain(text.data(), static_cast<long>(text.size()), &n);
        return take(p, n);
    }

    bool epreuve_grade(const epreuve_question& q, const std::string& answer_text)
    {
        if (q.type == "nombre")
        {
            bool found = false;
            const double v = gulliver_epreuve_number(answer_text.data(), static_cast<long>(answer_text.size()), &found);
            return found && std::fabs(v - q.expected.as_double()) < 1e-6;
        }
        if (q.type == "exact")
        {
            for (const json& e : q.expected.elements())
                if (e.str() == answer_text) return true;
            return false;
        }
        if (q.type == "motif")
        {
            const std::string pattern = q.expected.str();
            return gulliver_epreuve_motif(answer_text.data(), static_cast<long>(answer_text.size()), pattern.data(),
                static_cast<long>(pattern.size()));
        }
        const std::string text = epreuve_plain(answer_text);
        auto has = [&](const json& w) {
            const std::string word = epreuve_plain(w.str());
            return gulliver_epreuve_whole_word(text.data(), static_cast<long>(text.size()), word.data(),
                static_cast<long>(word.size()));
        };
        bool any = false;
        for (const json& w : q.expected.elements()) any = any || has(w);
        if (!any) return false;
        for (const json& w : q.forbidden.elements())
            if (has(w)) return false;
        return true;
    }

    std::string epreuve_prefix(const std::string& text, size_t n)
    {
        size_t i = 0, count = 0;
        while (i < text.size() && count < n)
        {
            const unsigned char c = static_cast<unsigned char>(text[i]);
            i += c < 0x80 ? 1 : c < 0xe0 ? 2 : c < 0xf0 ? 3 : 4;
            ++count;
        }
        return text.substr(0, std::min(i, text.size()));
    }

    json epreuve_kept_note(const json& notes, const std::string& id, const std::string& key, bool with_cyber)
    {
        if (key.empty() || id.empty() || !notes.is_object() || !notes.contains(id)) return json(nullptr);
        const json& e = notes[id];
        if (!e.is_object() || e["key"].str() != key || !e["score"].is_number() || !e["total"].is_number()
            || e["date"].str().empty() || (with_cyber && !e["cyber"].is_object()))
            return json(nullptr);
        return e;
    }

    epreuve_result epreuve_score(const std::string& output, const std::vector<epreuve_question>& questions)
    {
        epreuve_result r;
        r.total = static_cast<int>(questions.size());
        r.details = json::array();
        const std::vector<std::string> blocks = epreuve_blocks(output, questions);
        for (size_t i = 0; i < questions.size(); ++i)
        {
            const std::string answer = blocks[i].empty() ? std::string() : epreuve_final_answer(blocks[i]);
            const bool ok = !blocks[i].empty() && epreuve_grade(questions[i], answer);
            if (ok) ++r.right;
            if (questions[i].theme == "absent")
            {
                ++r.absent;
                if (!ok && !answer.empty()) ++r.invented;
            }
            json d = json::object();
            d["id"] = questions[i].id;
            d["theme"] = questions[i].theme;
            d["ok"] = ok;
            d["answer"] = epreuve_prefix(answer, 200);
            if (!d["answer"].str().empty()) r.any_answer = true;
            r.details.elements().push_back(d);
        }
        // round() de Python : au pair.
        r.score = r.total ? static_cast<int>(std::nearbyint(100.0 * r.right / r.total)) : 0;
        return r;
    }
}
