// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.
#ifndef PSD_WORD_FIELDS_H_
#define PSD_WORD_FIELDS_H_

#include <algorithm>
#include <cstddef>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

/*
    Les codes de champ de Word (« HYPERLINK "mailto:…" \o "Bulle" », « PAGEREF _Toc123 \h ») : ce qui y est
    structure, que Word doit retrouver intact, et ce qui est valeur, où une donnée personnelle peut se trouver.
*/

namespace psd::privacy_impl
{
    typedef std::vector<std::pair<std::size_t, std::size_t>> field_ranges;

    enum class field_kind
    {
        unknown,    // mot-clé inconnu : tout est lu comme du texte, par prudence
        values,     // mot-clé et options protégés, arguments lus
        named,      // le premier argument est un nom que Word cherche : signet, champ de fusion, style
        layout      // tout est structure : table des matières, index
    };

    inline field_kind field_kind_of(const std::string& keyword)
    {
        static const std::string_view values[] = {
            "ADDIN", "ADDRESSBLOCK", "ADVANCE", "AUTHOR", "AUTONUM", "AUTONUMLGL", "AUTONUMOUT", "BARCODE",
            "BIBLIOGRAPHY", "COMMENTS", "COMPARE", "CREATEDATE", "DATABASE", "DATE", "DDE", "DDEAUTO",
            "DISPLAYBARCODE", "EDITTIME", "EMBED", "EQ", "FILENAME", "FILESIZE", "FILLIN", "FORMCHECKBOX",
            "FORMDROPDOWN", "FORMTEXT", "GREETINGLINE", "HYPERLINK", "IF", "INCLUDEPICTURE", "INCLUDETEXT", "INFO",
            "KEYWORDS", "LASTSAVEDBY", "LINK", "LISTNUM", "MERGEBARCODE", "MERGEREC", "MERGESEQ", "NEXT", "NEXTIF",
            "NUMCHARS", "NUMPAGES", "NUMWORDS", "PAGE", "PRINT", "PRINTDATE", "PRIVATE", "QUOTE", "RD", "REVNUM",
            "SAVEDATE", "SECTION", "SECTIONPAGES", "SKIPIF", "SUBJECT", "SYMBOL", "TA", "TC", "TEMPLATE", "TIME",
            "TITLE", "USERADDRESS", "USERINITIALS", "USERNAME", "XE" };
        static const std::string_view named[] = {
            "ASK", "AUTOTEXT", "AUTOTEXTLIST", "CITATION", "DOCPROPERTY", "DOCVARIABLE", "GLOSSARY", "GOTOBUTTON",
            "MACROBUTTON", "MERGEFIELD", "NOTEREF", "PAGEREF", "REF", "SEQ", "SET", "STYLEREF" };
        static const std::string_view layout[] = { "INDEX", "TOA", "TOC" };
        auto in = [&](const auto& list) { return std::find(std::begin(list), std::end(list), keyword) != std::end(list); };
        if (in(values)) return field_kind::values;
        if (in(named)) return field_kind::named;
        if (in(layout)) return field_kind::layout;
        return field_kind::unknown;
    }

    /*
        Les morceaux de structure de code, triés et disjoints.  cuts sont les endroits où un champ commence, passe
        à son résultat ou finit : chaque tronçon entre deux coupures se lit seul, car un champ peut en contenir un autre.
    */
    inline field_ranges field_structure(const std::string& code, const std::vector<std::size_t>& cuts)
    {
        field_ranges out;
        auto space = [](char c) {
            return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\v' || c == '\f';
        };
        auto upper = [](std::string s) {
            for (char& c : s)
                if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 32);
            return s;
        };
        std::vector<std::size_t> ends(cuts);
        ends.push_back(code.size());
        std::size_t from = 0;
        for (const std::size_t end : ends)
        {
            if (end <= from || end > code.size()) continue;
            const std::size_t begin = from;
            from = end;
            std::size_t i = begin;
            while (i < end && space(code[i])) ++i;
            std::size_t w = i;
            while (w < end && !space(code[w]) && code[w] != '"' && code[w] != '\\') ++w;
            const std::string keyword = upper(code.substr(i, w - i));
            const field_kind kind = field_kind_of(keyword);
            if (kind == field_kind::layout)
            {
                out.emplace_back(begin, end);
                continue;
            }
            if (kind != field_kind::unknown)
            {
                out.emplace_back(i, w);
                i = w;
            }
            // La suite d'un champ après un champ imbriqué : un guillemet seul y ferme un texte ouvert avant.
            else if (std::count(code.begin() + static_cast<long>(begin), code.begin() + static_cast<long>(end), '"') % 2)
            {
                const std::size_t q = code.find('"', begin);
                i = q + 1;
            }
            bool name_due = kind == field_kind::named, address = false;
            char option = 0;    // l'option dont la valeur vient
            while (i < end)
            {
                if (space(code[i])) { ++i; continue; }
                std::size_t e = i;
                if (code[i] == '\\' && i + 1 < end && !space(code[i + 1]) &&
                    (i + 2 >= end || space(code[i + 2]) || code[i + 2] == '"'))
                {
                    option = code[i + 1];
                    if (option >= 'A' && option <= 'Z') option = static_cast<char>(option + 32);
                    out.emplace_back(i, i + 2);
                    i += 2;
                    continue;
                }
                if (code[i] == '"')
                {
                    for (++e; e < end && code[e] != '"'; ++e)
                        if (code[e] == '\\' && e + 1 < end) ++e;
                    if (e < end) ++e;
                }
                else
                    while (e < end && !space(code[e]) && (e == i || code[e] != '"')) ++e;
                bool structure = option == '*' || option == '@' || option == '#';       // les formats
                if (keyword == "HYPERLINK" && (option == 't' || (option == 'l' && !address))) structure = true;
                if (keyword == "CITATION" && (option == 'l' || option == 'm')) structure = true;
                if (keyword == "BIBLIOGRAPHY" && option == 'l') structure = true;
                if (name_due && option == 0)
                {
                    structure = true;
                    name_due = false;
                }
                if (option == 0) address = true;
                if (structure) out.emplace_back(i, e);
                option = 0;
                i = e;
            }
        }
        return out;
    }

    // Le code d'un champ, sa structure remplacée par des espaces : les positions ne bougent pas.
    inline std::string without_structure(std::string code, const field_ranges& structure)
    {
        for (const auto& r : structure)
            for (std::size_t k = r.first; k < r.second && k < code.size(); ++k) code[k] = ' ';
        return code;
    }

    // Ce qui reste de [begin, end) hors de la structure.
    inline field_ranges outside_structure(std::size_t begin, std::size_t end, const field_ranges& structure)
    {
        field_ranges out;
        for (const auto& r : structure)
        {
            if (r.second <= begin) continue;
            if (r.first >= end) break;
            if (r.first > begin) out.emplace_back(begin, r.first);
            begin = r.second;
        }
        if (begin < end) out.emplace_back(begin, end);
        return out;
    }
}

#endif // PSD_WORD_FIELDS_H_
