// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.

/*
    La mémoire de l'utilisateur (voir memory.h) : l'assemblage et les consignes au modèle, en C++, et les règles de
    texte, en Swift (memory.swift, depuis Gulliver 7.40.0 ; avant : memory.mm), appelées par leurs fonctions C.
*/

#include "memory.h"

#include "swift_bridge.h"
#include "titles.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

extern "C"
{
    char* gulliver_memory_sentence(const char* text, long size, long* out);
    char* gulliver_memory_sentences(const char* text, long size, bool sensitive, long* out);
    bool gulliver_list_memory(const char* text, long size);
    long gulliver_word_count(const char* text, long size);
    bool gulliver_same_fact(const char* a, long a_size, const char* b, long b_size);
    char* gulliver_grounded_facts(const char* answer, long answer_size, const char* read, long read_size, bool sensitive,
        long* out);
    char* gulliver_translated_sentences(const char* answer, long size, long count, long* out);
}

namespace gulliver
{
    namespace
    {
        using swift_bridge::take;
        using swift_bridge::take_list;

        // La langue de la mémoire, celle de l'interface, nommée en anglais pour le modèle : le français.
        const std::string memory_language = "French";

        std::string sensitive_rule(bool sensitive)
        {
            return sensitive ? "Information the user shares about themselves may be kept, sensitive or not. "
                : "Leave out sensitive information: health, finances, passwords, keys and identifiers, political, "
                  "religious or philosophical opinions, sexual orientation, private matters, and information about "
                  "other people. ";
        }

        long long decimal(const std::string& s)
        {
            return std::strtoll(s.c_str(), nullptr, 10);
        }
    }

    long memory_limit_words(long context_tokens)
    {
        const double c = context_tokens ? static_cast<double>(context_tokens) : 8192.0;
        return std::max(30L, std::min(400L, static_cast<long>(std::floor(0.04 * c * 0.7))));
    }

    std::string sentence_of(const std::string& text)
    {
        long n = 0;
        char* p = gulliver_memory_sentence(text.data(), static_cast<long>(text.size()), &n);
        return take(p, n);
    }

    std::vector<std::string> memory_sentences(const std::string& text, bool sensitive)
    {
        long n = 0;
        char* p = gulliver_memory_sentences(text.data(), static_cast<long>(text.size()), sensitive, &n);
        return take_list(p, n);
    }

    bool list_memory(const std::string& text)
    {
        return gulliver_list_memory(text.data(), static_cast<long>(text.size()));
    }

    long word_count(const std::vector<std::string>& lines)
    {
        std::string all;
        for (size_t i = 0; i < lines.size(); ++i) all += (i ? " " : "") + lines[i];
        return gulliver_word_count(all.data(), static_cast<long>(all.size()));
    }

    long learned_room(long words, const std::vector<std::string>& pinned)
    {
        return std::max(words - word_count(pinned), static_cast<long>(std::floor(static_cast<double>(words) / 2)));
    }

    std::string memory_paragraph(const std::vector<std::string>& in, long words, const std::set<std::string>& pinned)
    {
        std::vector<std::string> list = in;
        while (list.size() > 1 && word_count(list) > words)
        {
            const auto k = std::find_if(list.begin(), list.end(), [&](const std::string& x) { return !pinned.count(x); });
            if (k == list.end()) break;
            list.erase(k);
        }
        std::string out;
        for (size_t i = 0; i < list.size(); ++i) out += (i ? " " : "") + list[i];
        return out;
    }

    bool same_fact(const std::string& a, const std::string& b)
    {
        return gulliver_same_fact(a.data(), static_cast<long>(a.size()), b.data(), static_cast<long>(b.size()));
    }

    grounded grounded_facts(const std::string& answer, const std::string& read, bool sensitive)
    {
        long n = 0;
        char* p = gulliver_grounded_facts(answer.data(), static_cast<long>(answer.size()), read.data(),
            static_cast<long>(read.size()), sensitive, &n);
        const std::vector<std::string> list = take_list(p, n);
        grounded g;
        if (list.size() < 2) return g;
        g.proposed = static_cast<int>(decimal(list[0]));
        g.discarded = static_cast<int>(decimal(list[1]));
        for (size_t i = 2; i + 1 < list.size(); i += 2) g.facts.push_back({ list[i], decimal(list[i + 1]) });
        return g;
    }

    bool translated_sentences(const std::vector<std::string>& lines, const std::string& answer,
        std::vector<std::string>& out)
    {
        long n = 0;
        char* p = gulliver_translated_sentences(answer.data(), static_cast<long>(answer.size()),
            static_cast<long>(lines.size()), &n);
        const std::vector<std::string> list = take_list(p, n);
        out = lines;
        int found = 0;
        for (size_t i = 0; i + 1 < list.size(); i += 2)
        {
            out[static_cast<size_t>(decimal(list[i]))] = list[i + 1];
            ++found;
        }
        return found > 0;
    }

    std::string memory_reading(const std::vector<memory_item>& items, long chars, std::vector<memory_mark>& marks)
    {
        marks.clear();
        std::string read;
        size_t parts = 0;
        long used = 0;
        for (const memory_item& item : items)
        {
            size_t taken = 0;
            for (const memory_question& a : item.asked)
            {
                // La longueur en unités UTF-16, comme JavaScript (js_length).
                const std::string part = "User: " + keep_start(a.text, 1500);
                const long length = static_cast<long>(js_length(part));
                if (parts && used + length + 2 > chars) break;
                read += (parts ? "\n\n" : "") + part;
                ++parts;
                used += length + 2;
                ++taken;
            }
            if (taken == item.asked.size())
            {
                marks.push_back({ item.id, item.to });
                continue;
            }
            if (taken) marks.push_back({ item.id, item.asked[taken - 1].to });
            break;
        }
        return read;
    }

    std::string memory_delta_instructions(long words, bool sensitive)
    {
        // La langue de l'interface est le français : l'exemple montre un message en anglais et ses faits en français.
        const std::string a = "Travaille comme infirmière à Lyon.", b = "Préfère les réponses courtes.";
        const std::string message = "I am a nurse in Lyon and I prefer short answers. What does triage mean?";
        const std::string qa = "I am a nurse in Lyon", qb = "I prefer short answers";
        const std::string request = "Write a Python program that computes the integral of x squared between 0 and 1.";
        return "You keep a short memory about the user for the future discussions of an assistant. From the new messages "
            "of the user, write the lasting facts about the user that the memory does not hold yet, those that will help "
            "in other discussions: the role, the profession and the field of the user, the organization they work for, "
            "their projects and the goals of these projects, the languages, tools, frameworks, systems and computers they "
            "use, their level of expertise, their habits of work, and the way they want to be answered (language, length, "
            "format, style), with their standing instructions (\"always...\", \"never...\"). A fact says who the user is, what "
            "the user does, uses or wants over time, as the user says it about themselves, even inside a question (\"As a "
            "teacher, how do I...\"). A request of the user (write, create, explain, translate or compute something) and the "
            "topic of a question are not facts about the user: leave them out, whatever their words. Leave out what serves "
            "one discussion only, the content of documents, and what the memory already holds, even in other words. "
            + sensitive_rule(sensitive)
            + "Write each new fact on a line of its own: \"- \", the fact as a short sentence in " + memory_language
            + " about the user, without naming the user, \" | \", then the statement of the user that says it, copied "
            "exactly as the user wrote it, in its language, between double quotes; a request of the user states no fact. "
            "The facts of the memory are numbered: a new fact that changes one of them, a new role or another preference, "
            "starts with its number between brackets, \"- [3] \", and replaces it. A fact the user did not state in so many "
            "words is left out. The facts take at most " + std::to_string(words) + " words in all. For example, for the message \""
            + message + "\":\n"
            + "- " + a + " | \"" + qa + "\"\n"
            + "- " + b + " | \"" + qb + "\"\n"
            + "For the message \"" + request + "\": NONE\n"
            + "When there is no new fact, answer NONE.";
    }

    std::string memory_compact_instructions(long words, bool sensitive)
    {
        return "You keep a short memory about the user for the future discussions of an assistant. Rewrite it in at most "
            + std::to_string(words) + " words, as short sentences one after the other in a single paragraph, without a list, a bullet or a "
            "line break: merge the sentences that say the same thing, keep the most lasting facts about the user, those "
            "that help in any discussion first (role, field, projects, tools, standing preferences), the newest last, and "
            "leave out the requests and the tasks of past discussions. " + sensitive_rule(sensitive)
            + "Write every sentence in " + memory_language + ", the sentences written in another language included. "
            "Answer with the paragraph alone.";
    }

    std::string memory_translate_instructions()
    {
        return "You keep a short memory about the user for the future discussions of an assistant. Its sentences are "
            "numbered. Rewrite each of them in " + memory_language + ", on a line of its own that starts with its number "
            "between brackets, as \"[1] \": translate the sentences written in another language, and keep the sentences "
            "already written in " + memory_language + " as they are. Answer with the numbered lines alone.";
    }
}
