// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.
#include "text_search.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <set>

#include <CoreFoundation/CoreFoundation.h>
#include <unicode/uchar.h>

namespace gulliver
{
    namespace
    {
        // Le texte UTF-8 en unités UTF-16 ; un texte UTF-8 invalide est lu avec des caractères de remplacement.
        std::u16string utf16_of(const std::string& s)
        {
            std::u16string out;
            CFStringRef cf = CFStringCreateWithBytes(nullptr, reinterpret_cast<const UInt8*>(s.data()),
                static_cast<CFIndex>(s.size()), kCFStringEncodingUTF8, false);
            if (!cf)
            {
                // Lecture point par point, avec U+FFFD pour chaque octet invalide.
                for (size_t i = 0; i < s.size();)
                {
                    const unsigned char c = static_cast<unsigned char>(s[i]);
                    uint32_t cp = 0xfffd;
                    size_t n = 1;
                    if (c < 0x80) cp = c;
                    else if ((c >> 5) == 6 && i + 1 < s.size()) { cp = ((c & 0x1f) << 6) | (s[i + 1] & 0x3f); n = 2; }
                    else if ((c >> 4) == 14 && i + 2 < s.size())
                    { cp = ((c & 0x0f) << 12) | ((s[i + 1] & 0x3f) << 6) | (s[i + 2] & 0x3f); n = 3; }
                    else if ((c >> 3) == 30 && i + 3 < s.size())
                    { cp = ((c & 0x07) << 18) | ((s[i + 1] & 0x3f) << 12) | ((s[i + 2] & 0x3f) << 6) | (s[i + 3] & 0x3f); n = 4; }
                    i += n;
                    if (cp >= 0x10000) { cp -= 0x10000; out.push_back(char16_t(0xd800 + (cp >> 10))); out.push_back(char16_t(0xdc00 + (cp & 0x3ff))); }
                    else out.push_back(char16_t(cp));
                }
                return out;
            }
            out.resize(static_cast<size_t>(CFStringGetLength(cf)));
            if (!out.empty()) CFStringGetCharacters(cf, CFRangeMake(0, CFStringGetLength(cf)), reinterpret_cast<UniChar*>(out.data()));
            CFRelease(cf);
            return out;
        }

        // Des unités UTF-16 en UTF-8 ; une moitié de paire seule (une tranche qui coupe un émoji, comme slice)
        // devient U+FFFD.
        std::string utf8_of(const std::u16string& s)
        {
            std::string out;
            out.reserve(s.size());
            for (size_t i = 0; i < s.size(); ++i)
            {
                uint32_t cp = s[i];
                if (cp >= 0xd800 && cp <= 0xdbff && i + 1 < s.size() && s[i + 1] >= 0xdc00 && s[i + 1] <= 0xdfff)
                    cp = 0x10000 + ((cp - 0xd800) << 10) + (s[++i] - 0xdc00);
                else if (cp >= 0xd800 && cp <= 0xdfff)
                    cp = 0xfffd;
                if (cp < 0x80) out.push_back(char(cp));
                else if (cp < 0x800) { out.push_back(char(0xc0 | (cp >> 6))); out.push_back(char(0x80 | (cp & 0x3f))); }
                else if (cp < 0x10000)
                { out.push_back(char(0xe0 | (cp >> 12))); out.push_back(char(0x80 | ((cp >> 6) & 0x3f))); out.push_back(char(0x80 | (cp & 0x3f))); }
                else
                {
                    out.push_back(char(0xf0 | (cp >> 18))); out.push_back(char(0x80 | ((cp >> 12) & 0x3f)));
                    out.push_back(char(0x80 | ((cp >> 6) & 0x3f))); out.push_back(char(0x80 | (cp & 0x3f)));
                }
            }
            return out;
        }

        // toLowerCase() puis normalize('NFKD'), comme la page.
        std::u16string lower_nfkd(const std::u16string& s)
        {
            if (s.empty()) return s;
            CFMutableStringRef m = CFStringCreateMutable(nullptr, 0);
            CFStringAppendCharacters(m, reinterpret_cast<const UniChar*>(s.data()), static_cast<CFIndex>(s.size()));
            CFStringLowercase(m, nullptr);
            CFStringNormalize(m, kCFStringNormalizationFormKD);
            std::u16string out(static_cast<size_t>(CFStringGetLength(m)), u'\0');
            if (!out.empty()) CFStringGetCharacters(m, CFRangeMake(0, CFStringGetLength(m)), reinterpret_cast<UniChar*>(out.data()));
            CFRelease(m);
            return out;
        }

        // \p{L}, \p{N} ou « _ ».
        bool word_char(uint32_t cp)
        {
            if (cp == '_') return true;
            switch (u_charType(static_cast<UChar32>(cp)))
            {
                case U_UPPERCASE_LETTER: case U_LOWERCASE_LETTER: case U_TITLECASE_LETTER: case U_MODIFIER_LETTER:
                case U_OTHER_LETTER: case U_DECIMAL_DIGIT_NUMBER: case U_LETTER_NUMBER: case U_OTHER_NUMBER:
                    return true;
                default:
                    return false;
            }
        }

        const std::set<std::u16string>& stop_words()
        {
            static const std::set<std::u16string> words = [] {
                const char* list = "the a an and or of to in on for with is are was were be by as at it this that from not "
                    "le la les un une des et ou de du en dans pour par sur avec est sont au aux ce cette qui que "
                    "der die das und oder ein eine zu im mit ist sind von den dem il lo gli e di da per con che "
                    "el los las y o del para por con es son que";
                std::set<std::u16string> out;
                std::u16string w;
                for (const char* p = list;; ++p)
                {
                    if (*p == ' ' || *p == '\0') { if (!w.empty()) out.insert(w); w.clear(); if (!*p) break; }
                    else w.push_back(char16_t(*p));
                }
                return out;
            }();
            return words;
        }

        std::vector<std::u16string> terms16(const std::u16string& text)
        {
            const std::u16string t = lower_nfkd(text);
            std::vector<std::u16string> out;
            std::u16string word;
            auto flush = [&]() {
                if (word.size() > 1 && !stop_words().count(word)) out.push_back(word);
                word.clear();
            };
            for (size_t i = 0; i < t.size(); ++i)
            {
                uint32_t cp = t[i];
                size_t n = 1;
                if (cp >= 0xd800 && cp <= 0xdbff && i + 1 < t.size() && t[i + 1] >= 0xdc00 && t[i + 1] <= 0xdfff)
                {
                    cp = 0x10000 + ((cp - 0xd800) << 10) + (t[i + 1] - 0xdc00);
                    n = 2;
                }
                // Les diacritiques U+0300 à U+036F sont retirés avant la coupure : les lettres autour se rejoignent.
                if (cp >= 0x300 && cp <= 0x36f) continue;
                if (word_char(cp)) word.append(t, i, n);
                else flush();
                i += n - 1;
            }
            flush();
            return out;
        }

        struct piece
        {
            std::string name;
            long long start;
            std::u16string text;
        };
    }

    std::vector<std::string> text_search_terms(const std::string& text)
    {
        std::vector<std::string> out;
        for (const auto& w : terms16(utf16_of(text))) out.push_back(utf8_of(w));
        return out;
    }

    std::vector<text_hit> search_texts(const std::vector<named_text>& documents, const std::string& query, int limit)
    {
        // Les passages, comme passages(text, 1200, 200) de la page.
        const size_t size = 1200, overlap = 200;
        std::vector<piece> all;
        for (const auto& d : documents)
        {
            const std::u16string t = utf16_of(d.text);
            for (size_t i = 0; i < t.size(); i += size - overlap)
            {
                all.push_back({ d.name, static_cast<long long>(i), t.substr(i, size) });
                if (i + size >= t.size()) break;
            }
        }
        // BM25, comme bm25Scores de la page : les mots de la question sans doublon, dans leur ordre.
        std::vector<std::u16string> q;
        for (const auto& w : terms16(utf16_of(query)))
            if (std::find(q.begin(), q.end(), w) == q.end()) q.push_back(w);
        std::vector<double> scores(all.size(), 0.0);
        if (!q.empty() && !all.empty())
        {
            std::map<std::u16string, int> df;
            std::vector<std::map<std::u16string, int>> tfs;
            std::vector<double> lengths;
            for (const auto& p : all)
            {
                std::map<std::u16string, int> tf;
                const std::vector<std::u16string> words = terms16(p.text);
                for (const auto& w : words) ++tf[w];
                for (const auto& w : q) if (tf.count(w)) ++df[w];
                tfs.push_back(std::move(tf));
                lengths.push_back(static_cast<double>(words.size()));
            }
            double sum = 0;
            for (double x : lengths) sum += x;
            double avg = sum / static_cast<double>(lengths.size());
            if (avg == 0 || std::isnan(avg)) avg = 1;
            const double k1 = 1.2, b = 0.75, n = static_cast<double>(all.size());
            for (size_t i = 0; i < all.size(); ++i)
            {
                double score = 0;
                for (const auto& w : q)
                {
                    const auto f_it = tfs[i].find(w);
                    const double f = f_it == tfs[i].end() ? 0 : f_it->second;
                    if (!f) continue;
                    const double d = df.count(w) ? df[w] : 0;
                    const double idf = std::log(1 + (n - d + 0.5) / (d + 0.5));
                    score += idf * (f * (k1 + 1)) / (f + k1 * (1 - b + b * lengths[i] / avg));
                }
                scores[i] = score;
            }
        }
        std::vector<size_t> order;
        for (size_t i = 0; i < all.size(); ++i) if (scores[i] > 0) order.push_back(i);
        std::stable_sort(order.begin(), order.end(), [&](size_t a, size_t b) { return scores[a] > scores[b]; });
        std::vector<text_hit> out;
        for (size_t k = 0; k < order.size() && static_cast<int>(out.size()) < limit; ++k)
        {
            const piece& p = all[order[k]];
            out.push_back({ p.name, p.start, utf8_of(p.text), scores[order[k]] });
        }
        return out;
    }
}
