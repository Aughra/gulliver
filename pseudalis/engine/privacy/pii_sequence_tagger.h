// Copyright (C) 2026 Cydral Technology (cydraltechnology@gmail.com)
// License: Boost Software License   See LICENSE.txt for the full license.
// Repris de dlib (dlib/privacy/pii_sequence_tagger.h) le 2026-12-02 (phase 2 de la fusion, docs/pseudalis/fusion-plan.md) : la copie du
// moteur de Pseudalis, dans l'espace de noms psd, la seule qui vit pour lui ; dlib garde la sienne.
// Étape 2.5 : le moteur ne fait que lire et appliquer le marqueur.  L'étiquetage le plus probable est calculé ici
// (Viterbi d'ordre 1, celui de dlib/optimization/find_max_factor_graph_viterbi.h pas à pas, égalités comprises), et
// les poids sont lus par base/serialisation.h ; l'entraînement (SVM structurel de dlib) reste à dlib et à l'atelier.
#ifndef PSD_PII_SEQUENCE_TAGGER_H_
#define PSD_PII_SEQUENCE_TAGGER_H_


#include <cmath>
#include <cstdint>
#include <iostream>
#include <limits>
#include <string>
#include <vector>
#include "../base/error.h"
#include "../base/serialisation.h"
#include "pii_types.h"
#include "pii_dataset.h"
#include "pii_detector.h"
#include "unicode_text.h"

namespace psd
{

// ----------------------------------------------------------------------------------------

    struct pii_token
    {
        std::size_t begin = 0;
        std::size_t end = 0;
    };

    inline std::vector<pii_token> tokenize_for_tagging(
        const std::string& text
    )
    {
        using namespace privacy_impl;
        const utf8_text t(text, true);
        std::vector<pii_token> tokens;
        std::size_t i = 0;
        const std::size_t n = t.size();
        /* Identifiers keep their underscores and inner periods (jean_dupont, olga.horvath,
           12.03.1985), and a handle keeps its at sign (@jdupont35); an at sign inside a
           word, as in an e-mail address, stays a token of its own. Words glued together
           are split where the case or the kind of character tells a new word starts:
           "DupontMarie", "DUPONTMarie", "75008Paris", and "J.Dupont" after an initial. */
        auto word = [&](char32_t c) { return is_word_char(c) || c == '_'; };
        auto starts_word = [&](std::size_t j) {
            const char32_t prev = t.cps[j - 1], c = t.cps[j], next = t.at(j + 1);
            if (is_lower(prev) && is_upper(c)) return true;
            if (is_upper(prev) && is_upper(c) && is_lower(next)) return true;
            return is_ascii_digit(prev) && is_upper(c) && is_lower(next);
        };
        while (i < n)
        {
            const char32_t c = t.cps[i];
            if (is_space(c)) { ++i; continue; }
            pii_token tok;
            tok.begin = t.offsets[i];
            const bool handle = c == '@' && i + 1 < n && word(t.cps[i + 1]) && (i == 0 || !word(t.cps[i - 1]));
            if (word(c) || handle)
            {
                std::size_t j = i + 1;
                while (j < n)
                {
                    if (word(t.cps[j]))
                    {
                        if (j > i + (handle ? 1 : 0) && starts_word(j)) break;
                        ++j;
                        continue;
                    }
                    // An inner period, except the one of an initial before a capital: "J.Dupont".
                    const bool initial = j == i + 1 && is_upper(t.cps[i]) && is_upper(t.at(j + 1));
                    if (t.cps[j] == '.' && j + 1 < n && word(t.cps[j + 1]) && word(t.cps[j - 1]) && !initial)
                    {
                        ++j;
                        continue;
                    }
                    break;
                }
                tok.end = t.offsets[j];
                i = j;
            }
            else
            {
                tok.end = t.offsets[i + 1];
                ++i;
            }
            tokens.push_back(tok);
        }
        return tokens;
    }

// ----------------------------------------------------------------------------------------

    namespace privacy_impl
    {
        inline unsigned long long fnv1a(const std::string& s, unsigned long long h = 1469598103934665603ULL)
        {
            for (unsigned char c : s)
            {
                h ^= c;
                h *= 1099511628211ULL;
            }
            return h;
        }

        // The hash of a feature: its name, a separator byte that no name holds, its value.
        inline unsigned long long feature_hash(const char* name, const std::string& value)
        {
            unsigned long long h = fnv1a(name);
            h ^= 0x1F;
            h *= 1099511628211ULL;
            return fnv1a(value, h);
        }

        inline unsigned long long mix_label(unsigned long long f, unsigned long label)
        {
            unsigned long long h = f ^ (0x9E3779B97F4A7C15ULL * (label + 1));
            h ^= h >> 29;
            h *= 0xBF58476D1CE4E5B9ULL;
            h ^= h >> 32;
            return h;
        }

        inline std::string token_shape(const std::string& raw, bool collapse)
        {
            std::string shape;
            std::size_t i = 0;
            while (i < raw.size())
            {
                const char32_t c = utf8_next(raw, i);
                if (is_invisible_mark(c)) continue;
                char s;
                if (is_upper(c)) s = 'X';
                else if (is_lower(c)) s = 'x';
                else if (is_ascii_digit(c)) s = 'd';
                else if (c < 0x80) s = static_cast<char>(c);
                else s = '?';
                if (collapse && !shape.empty() && shape.back() == s) continue;
                if (!collapse && shape.size() >= 2 && shape[shape.size() - 1] == s && shape[shape.size() - 2] == s)
                    continue;
                shape.push_back(s);
            }
            return shape;
        }

        inline std::string length_bucket(std::size_t n)
        {
            if (n <= 1) return "1";
            if (n == 2) return "2";
            if (n <= 4) return "3-4";
            if (n <= 7) return "5-7";
            return "8+";
        }

        inline std::vector<const char*> lexicon_flags(const std::string& key)
        {
            std::vector<const char*> flags;
            if (first_names().count(key)) flags.push_back("first");
            if (ambiguous_first_names().count(key)) flags.push_back("ambiguous_first");
            if (person_titles().count(key)) flags.push_back("title");
            if (person_particles().count(key)) flags.push_back("particle");
            if (person_cues_before().count(key)) flags.push_back("cue_before");
            if (person_cues_after().count(key)) flags.push_back("cue_after");
            if (street_types().count(key)) flags.push_back("street");
            if (organization_forms().count(key)) flags.push_back("legal_form");
            if (organization_heads().count(key)) flags.push_back("org_head");
            if (location_triggers().count(key)) flags.push_back("place_trigger");
            if (common_words().count(key)) flags.push_back("common");
            if (acronym_words().count(key)) flags.push_back("acronym");
            return flags;
        }
    }

// ----------------------------------------------------------------------------------------

    class pii_tagger_features
    {
    public:
        struct unit
        {
            std::vector<std::uint32_t> features;    // hashed, before the conjunction with a label
            bool opens_segment = false;             // first token of a line or of a cell
        };
        typedef std::vector<unit> sequence_type;

        explicit pii_tagger_features(
            unsigned long hash_bits = 20
        ) : bits_(hash_bits)
        {
            PSD_CHECK(10 <= hash_bits && hash_bits <= 26);
        }

        unsigned long hash_bits() const { return bits_; }
        unsigned long num_labels() const { return pii_bio_class_count(); }
        unsigned long order() const { return 1; }

        unsigned long num_features() const
        {
            const unsigned long l = num_labels();
            return (1UL << bits_) + l * l + l;
        }

        unsigned long emission_index(std::uint32_t feature, unsigned long label) const
        {
            return static_cast<unsigned long>(privacy_impl::mix_label(feature, label) & ((1ULL << bits_) - 1));
        }

        /*
            Ce que faisaient reject_labeling() et get_features() pour le labeler de dlib, à l'ordre 1 : label est
            l'étiquette du mot, previous celle du mot d'avant quand il y en a un (has_previous).
        */
        bool reject_labeling(
            const sequence_type& x,
            unsigned long label,
            bool has_previous,
            unsigned long previous,
            unsigned long position
        ) const
        {
            // A span never crosses a line break or a tab: values end with their cell.
            if (x[position].opens_segment && pii_bio_class_inside(label)) return true;
            return !pii_bio_transition_allowed(has_previous ? previous : 0, label);
        }

        // La somme des poids des traits, dans l'ordre où dlib les additionnait (fe_helpers::dot).
        double score(
            const std::vector<double>& w,
            const sequence_type& x,
            unsigned long label,
            bool has_previous,
            unsigned long previous,
            unsigned long position
        ) const
        {
            double value = 0;
            for (std::uint32_t f : x[position].features)
                value += w[emission_index(f, label)];
            const unsigned long l = num_labels();
            const unsigned long base = 1UL << bits_;
            if (has_previous)
                value += w[base + previous * l + label];
            else
                value += w[base + l * l + label];
            return value;
        }

        sequence_type make_sequence(
            const std::string& text,
            const std::vector<pii_token>& tokens
        ) const
        {
            using namespace privacy_impl;
            const std::size_t n = tokens.size();
            std::vector<std::string> raw(n), key(n), shape(n), short_shape(n);
            std::vector<bool> line_start(n, false), line_end(n, false), after_tab(n, false);
            for (std::size_t i = 0; i < n; ++i)
            {
                raw[i] = text.substr(tokens[i].begin, tokens[i].end - tokens[i].begin);
                key[i] = fold_key(raw[i]);
                shape[i] = token_shape(raw[i], false);
                short_shape[i] = token_shape(raw[i], true);
                const std::size_t from = i == 0 ? 0 : tokens[i - 1].end;
                const std::string gap = text.substr(from, tokens[i].begin - from);
                if (i == 0 || gap.find('\n') != std::string::npos || gap.find('\r') != std::string::npos)
                    line_start[i] = true;
                if (gap.find('\t') != std::string::npos) after_tab[i] = true;
            }
            for (std::size_t i = 0; i < n; ++i)
                line_end[i] = i + 1 == n || line_start[i + 1];

            /* The field label a value follows: "Nom : DUPONT", "Ville\tRennes". The text
               of a segment up to a colon, or a whole segment before a tab, is looked up
               in the labels of the detector. */
            std::vector<pii_type> field(n, pii_type::none);
            {
                pii_type current = pii_type::none;
                bool open = false;      // a label just closed by its colon, value still to come
                std::size_t segment_start = 0;
                for (std::size_t i = 0; i < n; ++i)
                {
                    if (i > 0 && (line_start[i] || after_tab[i]))
                    {
                        if (open)
                        {
                            // "Nom :" at the end of a line or a cell: the value follows.
                        }
                        else
                        {
                            // A segment made of a label alone ("Ville", "E-mail") types the next one.
                            const std::string seg = text.substr(tokens[segment_start].begin,
                                                                tokens[i - 1].end - tokens[segment_start].begin);
                            current = lookup_label(normalize_label(seg));
                            open = current != pii_type::none;
                        }
                        segment_start = i;
                    }
                    if (raw[i] == ":" && i > segment_start)
                    {
                        const std::string seg = text.substr(tokens[segment_start].begin,
                                                            tokens[i - 1].end - tokens[segment_start].begin);
                        const pii_type t = lookup_label(normalize_label(seg));
                        if (t != pii_type::none)
                        {
                            current = t;
                            open = true;
                            continue;
                        }
                    }
                    field[i] = current;
                    if (open && current != pii_type::none) open = false;
                    if (line_end[i] && !open) current = pii_type::none;
                }
            }

            sequence_type seq(n);
            for (std::size_t i = 0; i < n; ++i) seq[i].opens_segment = line_start[i] || after_tab[i];
            auto word = [&](long k) -> const std::string& {
                static const std::string bos = "<s>", eos = "</s>";
                if (k < 0) return bos;
                if (k >= static_cast<long>(n)) return eos;
                return key[static_cast<std::size_t>(k)];
            };
            auto sh = [&](long k) -> const std::string& {
                static const std::string none = "_";
                if (k < 0 || k >= static_cast<long>(n)) return none;
                return short_shape[static_cast<std::size_t>(k)];
            };
            for (std::size_t i = 0; i < n; ++i)
            {
                std::vector<std::uint32_t>& f = seq[i].features;
                // Both halves of the hash folded into the 32 bits kept for each feature.
                auto add = [&](const char* name, const std::string& value) {
                    const unsigned long long h = feature_hash(name, value);
                    f.push_back(static_cast<std::uint32_t>(h ^ (h >> 32)));
                };
                const long k = static_cast<long>(i);
                add("b", "");
                add("w", key[i]);
                add("s", shape[i]);
                add("ss", short_shape[i]);
                add("len", length_bucket(raw[i].size()));
                const std::string& w = key[i];
                for (std::size_t p = 1; p <= 4 && p < w.size(); ++p)
                {
                    add("p", w.substr(0, p));
                    add("x", w.substr(w.size() - p));
                }
                for (const char* flag : lexicon_flags(w)) add("lex", flag);
                for (long d : { -2L, -1L, 1L, 2L })
                {
                    const std::string tag = "w" + std::to_string(d);
                    add(tag.c_str(), word(k + d));
                    const std::string stag = "s" + std::to_string(d);
                    add(stag.c_str(), sh(k + d));
                }
                if (i > 0)
                    for (const char* flag : lexicon_flags(key[i - 1])) add("lex-1", flag);
                if (i + 1 < n)
                    for (const char* flag : lexicon_flags(key[i + 1])) add("lex+1", flag);
                add("bg-1", word(k - 1) + "|" + w);
                add("bg+1", w + "|" + word(k + 1));
                add("sh3", sh(k - 1) + "|" + short_shape[i] + "|" + sh(k + 1));
                if (line_start[i]) add("pos", "bol");
                if (line_end[i]) add("pos", "eol");
                if (after_tab[i]) add("pos", "tab");
                if (i > 0 && raw[i - 1] == ":") add("pos", "colon");
                if (raw[i].find('_') != std::string::npos) add("has", "underscore");
                if (raw[i].find('.') != std::string::npos && raw[i].size() > 2) add("has", "inner_period");
                if (raw[i][0] == '@') add("has", "at_sign");
                if (field[i] != pii_type::none) add("field", pii_type_keyword(field[i]));
                if (field[i] != pii_type::none) add("field_s", std::string(pii_type_keyword(field[i])) + short_shape[i]);
            }
            return seq;
        }

        friend void deserialize(pii_tagger_features& item, std::istream& in)
        {
            std::string version;
            serialisation::deserialize(version, in);
            if (version != "pii_tagger_features")
                throw serialization_error("Unexpected version found while deserializing dlib::pii_tagger_features.");
            unsigned long bits = 0;
            serialisation::deserialize(bits, in);
            if (bits < 10 || bits > 26)
                throw serialization_error("Invalid hash size found while deserializing dlib::pii_tagger_features.");
            item.bits_ = bits;
        }

    private:
        unsigned long bits_;
    };

// ----------------------------------------------------------------------------------------

    class pii_sequence_tagger
    {
    public:
        pii_sequence_tagger() = default;

        bool is_trained() const { return trained_; }

        std::vector<pii_span> find(
            const std::string& text
        ) const
        {
            PSD_CHECK(is_trained(), "pii_sequence_tagger::find(): the tagger is not trained");
            const std::vector<pii_token> tokens = tokenize_for_tagging(text);
            if (tokens.empty()) return std::vector<pii_span>();
            // The extractor the labeler was trained with, so that both read the same features.
            const pii_tagger_features& fe = fe_;
            const pii_tagger_features::sequence_type x = fe.make_sequence(text, tokens);
            const std::vector<unsigned long> classes = label(x);
            const std::vector<double>& w = weights_;
            std::vector<double> confidence(classes.size(), 1.0);
            std::vector<std::pair<std::size_t, std::size_t>> units;
            for (std::size_t i = 0; i < tokens.size(); ++i)
            {
                units.push_back(std::make_pair(tokens[i].begin, tokens[i].end));
                if (classes[i] == 0) continue;
                double margin = 0;
                for (std::uint32_t f : x[i].features)
                    margin += w[fe.emission_index(f, classes[i])] - w[fe.emission_index(f, 0)];
                confidence[i] = 1.0 / (1.0 + std::exp(-margin));
            }
            return pii_bio_to_spans(units, classes, confidence);
        }

        const pii_tagger_features& get_feature_extractor() const { return fe_; }

        // Le marqueur écrit par dlib (pii_sequence_tagger) : son nom, s'il est entraîné, ses traits et ses poids en
        // simple précision, rendus en double comme le faisait matrix_cast<double>.
        friend void deserialize(pii_sequence_tagger& item, std::istream& in)
        {
            std::string name;
            serialisation::deserialize(name, in);
            if (name != "pii_sequence_tagger")
                throw serialization_error("Unexpected version found while deserializing dlib::pii_sequence_tagger.");
            bool trained = false;
            serialisation::deserialize(trained, in);
            pii_tagger_features fe;
            std::vector<double> weights;
            if (trained)
            {
                deserialize(fe, in);
                std::vector<float> single;
                serialisation::read_float_column(in, single);
                if (static_cast<unsigned long>(single.size()) != fe.num_features())
                    throw serialization_error("The weights of a pii_sequence_tagger do not match its features.");
                weights.assign(single.begin(), single.end());
            }
            item.fe_ = fe;
            item.weights_ = std::move(weights);
            item.trained_ = trained;
        }

    private:
        /*
            L'étiquetage le plus probable de la suite x : le Viterbi d'ordre 1 de dlib
            (find_max_factor_graph_viterbi, avec sequence_labeler::map_prob), dans le même ordre de calcul pour les
            mêmes bits : pour chaque mot et chaque étiquette, la meilleure étiquette d'avant, la première à égalité
            (comparaison stricte), une étiquette refusée valant -infini.
        */
        std::vector<unsigned long> label(const pii_tagger_features::sequence_type& x) const
        {
            const unsigned long n = static_cast<unsigned long>(x.size());
            const unsigned long states = fe_.num_labels();
            if (n == 0) return std::vector<unsigned long>();
            const double minus_infinity = -std::numeric_limits<double>::infinity();
            const auto factor = [&](unsigned long node, unsigned long current, bool has_previous, unsigned long previous) {
                if (fe_.reject_labeling(x, current, has_previous, previous, node)) return minus_infinity;
                return fe_.score(weights_, x, current, has_previous, previous, node);
            };
            struct cell
            {
                double val = -std::numeric_limits<double>::infinity();
                unsigned long back = 0;
            };
            std::vector<cell> trellis(static_cast<std::size_t>(n) * states);
            for (unsigned long s = 0; s < states; ++s)
                trellis[s].val = factor(0, s, false, 0);
            for (unsigned long node = 1; node < n; ++node)
            {
                const cell* before = &trellis[static_cast<std::size_t>(node - 1) * states];
                cell* row = &trellis[static_cast<std::size_t>(node) * states];
                for (unsigned long current = 0; current < states; ++current)
                {
                    unsigned long back = 0;
                    double best = minus_infinity;
                    for (unsigned long previous = 0; previous < states; ++previous)
                    {
                        const double temp = factor(node, current, true, previous) + before[previous].val;
                        if (temp > best)
                        {
                            best = temp;
                            back = previous;
                        }
                    }
                    row[current].val = best;
                    row[current].back = back;
                }
            }
            std::vector<unsigned long> assignment(n);
            unsigned long back = 0;
            double best = minus_infinity;
            const cell* last = &trellis[static_cast<std::size_t>(n - 1) * states];
            for (unsigned long s = 0; s < states; ++s)
                if (last[s].val > best)
                {
                    best = last[s].val;
                    back = s;
                }
            for (unsigned long node = n; node-- > 0;)
            {
                assignment[node] = back;
                back = trellis[static_cast<std::size_t>(node) * states + back].back;
            }
            return assignment;
        }

        bool trained_ = false;
        pii_tagger_features fe_;
        std::vector<double> weights_;
    };

// ----------------------------------------------------------------------------------------

}

#endif // PSD_PII_SEQUENCE_TAGGER_H_
