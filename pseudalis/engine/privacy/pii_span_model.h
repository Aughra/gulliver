// Copyright (C) 2026 Cydral Technology (cydraltechnology@gmail.com)
// License: Boost Software License   See LICENSE.txt for the full license.
// Repris de dlib (dlib/privacy/pii_span_model.h) le 2026-12-02 (phase 2 de la fusion, docs/pseudalis/fusion-plan.md) : la copie du
// moteur de Pseudalis, dans l'espace de noms psd, la seule qui vit pour lui ; dlib garde la sienne.
// Étape 2.6 : le moteur ne fait que lire et appliquer le modèle.  Le réseau est calculé par pii_span_network.h, sans
// dlib/dnn, avec les mêmes logits au bit près ; l'entraînement reste à dlib et à l'atelier.
#ifndef PSD_PII_SPAN_MODEL_H_
#define PSD_PII_SPAN_MODEL_H_


#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <memory>
#include <mutex>
#include <string>
#include <vector>
#include "../base/error.h"
#include "../base/serialisation.h"
#include "pii_span_network.h"
#include "pii_types.h"
#include "pii_dataset.h"
#include "unicode_text.h"

namespace psd
{

// ----------------------------------------------------------------------------------------

    namespace privacy_impl
    {
        /* The most probable class sequence under the BIO constraint, from per position log
           probabilities stored row by row (n rows of c values). Positions flagged in
           outside can only take the O class: line breaks and tabs, which no span crosses. */
        inline std::vector<unsigned long> viterbi_bio(const std::vector<float>& logp, long n, long c,
                                                      const std::vector<bool>& outside = std::vector<bool>())
        {
            auto allowed = [&](long t, long k) {
                return k == 0 || outside.empty() || !outside[static_cast<std::size_t>(t)];
            };
            std::vector<unsigned long> out(static_cast<std::size_t>(n), 0);
            if (n == 0) return out;
            const float neg = -std::numeric_limits<float>::infinity();
            std::vector<float> score(static_cast<std::size_t>(c)), next(static_cast<std::size_t>(c));
            std::vector<unsigned char> back(static_cast<std::size_t>(n * c), 0);
            for (long k = 0; k < c; ++k)
                score[k] = pii_bio_transition_allowed(0, static_cast<unsigned long>(k)) && allowed(0, k) ? logp[k] : neg;
            for (long t = 1; t < n; ++t)
            {
                for (long k = 0; k < c; ++k)
                {
                    float best = neg;
                    long arg = 0;
                    for (long p = 0; p < c; ++p)
                    {
                        if (score[p] == neg || !pii_bio_transition_allowed(static_cast<unsigned long>(p),
                                                                           static_cast<unsigned long>(k)))
                            continue;
                        if (score[p] > best) { best = score[p]; arg = p; }
                    }
                    next[k] = best == neg || !allowed(t, k) ? neg : best + logp[t * c + k];
                    back[t * c + k] = static_cast<unsigned char>(arg);
                }
                score.swap(next);
            }
            long arg = 0;
            for (long k = 1; k < c; ++k)
                if (score[k] > score[arg]) arg = k;
            for (long t = n - 1; t >= 0; --t)
            {
                out[static_cast<std::size_t>(t)] = static_cast<unsigned long>(arg);
                if (t > 0) arg = back[t * c + arg];
            }
            return out;
        }

        inline bool trim_byte(const std::string& s, std::size_t i)
        {
            const char c = s[i];
            return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == ',' || c == ';' || c == ':';
        }

        /* Moves the ends of the spans to UTF-8 character boundaries and leaves spaces,
           no-break spaces and separators outside them. */
        inline void tidy_spans(const std::string& text, std::vector<pii_span>& spans)
        {
            auto continuation = [&](std::size_t i) {
                return i < text.size() && (static_cast<unsigned char>(text[i]) & 0xC0) == 0x80;
            };
            auto nbsp_at = [&](std::size_t i) {
                return i + 1 < text.size() && static_cast<unsigned char>(text[i]) == 0xC2 &&
                       static_cast<unsigned char>(text[i + 1]) == 0xA0;
            };
            std::vector<pii_span> out;
            for (pii_span s : spans)
            {
                s.end = std::min(s.end, text.size());
                while (s.begin > 0 && continuation(s.begin)) --s.begin;
                while (s.end < text.size() && continuation(s.end)) ++s.end;
                for (bool moved = true; moved && s.begin < s.end;)
                {
                    moved = false;
                    if (trim_byte(text, s.begin)) { ++s.begin; moved = true; }
                    else if (s.end >= s.begin + 2 && nbsp_at(s.begin)) { s.begin += 2; moved = true; }
                }
                for (bool moved = true; moved && s.begin < s.end;)
                {
                    moved = false;
                    if (trim_byte(text, s.end - 1)) { --s.end; moved = true; }
                    else if (s.end >= s.begin + 2 && nbsp_at(s.end - 2)) { s.end -= 2; moved = true; }
                }
                if (!out.empty() && s.begin < out.back().end) s.begin = out.back().end;
                if (s.end > s.begin) out.push_back(s);
            }
            spans.swap(out);
        }

        /* The text without its invisible marks (soft hyphens, zero width spaces and
           joiners, byte order marks), which the model reads as it was trained, and for
           each byte of it the offset of the same byte in text, plus text.size(). */
        inline std::string visible_bytes(const std::string& text, std::vector<std::size_t>& origin)
        {
            std::string view;
            origin.clear();
            std::size_t i = 0;
            while (i < text.size())
            {
                const std::size_t at = i;
                const char32_t c = utf8_next(text, i);
                if (is_invisible_mark(c)) continue;
                for (std::size_t k = at; k < i; ++k)
                {
                    view.push_back(text[k]);
                    origin.push_back(k);
                }
            }
            origin.push_back(text.size());
            return view;
        }

        inline bool glued_word_start(const utf8_text& t, std::size_t i)
        {
            // Code point i starts a word glued to the previous one: "DupontMarie", "DUPONTMarie".
            const char32_t prev = t.before(i), next = t.at(i);
            if (is_lower(prev) && is_upper(next)) return true;
            return is_upper(prev) && is_upper(next) && is_lower(t.at(i + 1));
        }

        inline void snap_to_words(const std::string& text, std::vector<pii_span>& spans)
        {
            /* Reading bytes, the model sometimes stops a letter or two short of a word or
               starts inside one, which would leave part of the word readable once the value
               is replaced. A boundary between two word characters moves to the word limit,
               unless a change of case marks a word start there, and never across the next
               or the previous span. */
            const utf8_text t(text);
            auto index_of = [&](std::size_t byte) {
                return static_cast<std::size_t>(std::lower_bound(t.offsets.begin(), t.offsets.end(), byte) -
                                                t.offsets.begin());
            };
            auto inside_word = [&](std::size_t i) {
                return i > 0 && i < t.size() && is_word_char(t.before(i)) && is_word_char(t.at(i)) &&
                       !glued_word_start(t, i);
            };
            for (std::size_t k = 0; k < spans.size(); ++k)
            {
                pii_span& s = spans[k];
                const std::size_t lowest = k > 0 ? spans[k - 1].end : 0;
                const std::size_t highest = k + 1 < spans.size() ? spans[k + 1].begin : text.size();
                std::size_t b = index_of(s.begin), e = index_of(s.end);
                while (inside_word(e) && t.offsets[e + 1] <= highest) ++e;
                while (inside_word(b) && t.offsets[b - 1] >= lowest) --b;
                s.begin = t.offsets[b];
                s.end = t.offsets[e];
            }
        }
    }

// ----------------------------------------------------------------------------------------

    template <long EMBEDDING_DIM, long NUM_LAYERS, long NUM_HEADS>
    class pii_span_model
    {
        static_assert(EMBEDDING_DIM % NUM_HEADS == 0 && (EMBEDDING_DIM / NUM_HEADS) % 2 == 0,
                      "the head dimension must be an even divisor of the embedding dimension");
    public:
        static constexpr long num_classes = 15;
        static constexpr long vocabulary = 260;
        static constexpr long max_window = 4096;

        pii_span_model() = default;
        pii_span_model(const pii_span_model&) = delete;
        pii_span_model& operator=(const pii_span_model&) = delete;

        long window() const { return window_; }

        bool is_trained() const { return trained_; }

        // Le calcul ne garde rien d'un appel à l'autre : plusieurs fils appellent find() en même temps sans verrou.
        std::vector<pii_span> find(
            const std::string& original
        ) const
        {
            PSD_CHECK(trained_, "pii_span_model::find(): the model is not trained");
            const long window = window_;
            std::vector<std::size_t> origin;
            const std::string text = privacy_impl::visible_bytes(original, origin);
            const long n = static_cast<long>(text.size());
            if (n == 0) return std::vector<pii_span>();
            const long w = std::min<long>(window, n);
            std::vector<long> starts;
            if (n <= window)
            {
                starts.push_back(0);
            }
            else
            {
                const long stride = std::max<long>(1, window * 3 / 4);
                for (long s = 0; s + w < n; s += stride) starts.push_back(s);
                if (starts.empty() || starts.back() != n - w) starts.push_back(n - w);
            }

            const long c = num_classes;
            std::vector<float> logp(static_cast<std::size_t>(n * c), 0.0f);
            std::vector<long> owner(static_cast<std::size_t>(n), -1), centrality(static_cast<std::size_t>(n), -1);
            for (std::size_t k = 0; k < starts.size(); ++k)
                for (long q = starts[k]; q < starts[k] + w; ++q)
                {
                    const long central = std::min(q - starts[k], starts[k] + w - 1 - q);
                    if (central > centrality[q]) { centrality[q] = central; owner[q] = static_cast<long>(k); }
                }

            // Chaque fenêtre passe seule dans le réseau : dlib les passait par paquets de 16, mais chaque position
            // ne dépend que de sa fenêtre, et chaque calcul y garde son ordre (mêmes bits).
            std::vector<float> out;
            for (std::size_t k = 0; k < starts.size(); ++k)
            {
                span_network::forward(network_, reinterpret_cast<const unsigned char*>(text.data()) + starts[k], w, out);
                for (long q = 0; q < w; ++q)
                {
                    const long pos = starts[k] + q;
                    if (owner[pos] != static_cast<long>(k)) continue;
                    const float* row = out.data() + q * c;
                    float m = row[0];
                    for (long j = 1; j < c; ++j) m = std::max(m, row[j]);
                    double sum = 0;
                    for (long j = 0; j < c; ++j) sum += std::exp(static_cast<double>(row[j] - m));
                    const float lse = m + static_cast<float>(std::log(sum));
                    for (long j = 0; j < c; ++j) logp[static_cast<std::size_t>(pos * c + j)] = row[j] - lse;
                }
            }

            std::vector<bool> outside(static_cast<std::size_t>(n), false);
            for (long q = 0; q < n; ++q)
            {
                const char b = text[static_cast<std::size_t>(q)];
                outside[static_cast<std::size_t>(q)] = b == '\n' || b == '\r' || b == '\t';
            }
            const std::vector<unsigned long> classes = privacy_impl::viterbi_bio(logp, n, c, outside);
            std::vector<double> confidence(static_cast<std::size_t>(n));
            std::vector<std::pair<std::size_t, std::size_t>> units(static_cast<std::size_t>(n));
            for (long q = 0; q < n; ++q)
            {
                units[q] = std::make_pair(static_cast<std::size_t>(q), static_cast<std::size_t>(q + 1));
                confidence[q] = std::exp(static_cast<double>(logp[static_cast<std::size_t>(q * c) + classes[q]]));
            }
            std::vector<pii_span> spans = pii_bio_to_spans(units, classes, confidence);
            privacy_impl::tidy_spans(text, spans);
            privacy_impl::snap_to_words(text, spans);
            // Back to the offsets of the original text.
            if (text.size() != original.size())
                for (pii_span& s : spans)
                {
                    s.begin = origin[s.begin];
                    s.end = origin[s.end - 1] + 1;
                }
            return spans;
        }

        // Le modèle écrit par dlib (pii_span_model) : son nom, ses dimensions, s'il est entraîné, sa fenêtre et son
        // réseau.
        friend void deserialize(pii_span_model& item, std::istream& in)
        {
            std::string name;
            serialisation::deserialize(name, in);
            if (name != "pii_span_model")
                throw serialization_error("Unexpected version found while deserializing dlib::pii_span_model.");
            long d = 0, l = 0, h = 0;
            serialisation::deserialize(d, in);
            serialisation::deserialize(l, in);
            serialisation::deserialize(h, in);
            if (d != EMBEDDING_DIM || l != NUM_LAYERS || h != NUM_HEADS)
                throw serialization_error("This pii_span_model was trained with embedding dimension " + std::to_string(d) +
                                          ", " + std::to_string(l) + " layers and " + std::to_string(h) +
                                          " heads, not " + std::to_string(EMBEDDING_DIM) + ", " + std::to_string(NUM_LAYERS) +
                                          " and " + std::to_string(NUM_HEADS) + ".");
            bool trained = false;
            long window = 0;
            serialisation::deserialize(trained, in);
            serialisation::deserialize(window, in);
            if (window < 16 || window > max_window)
                throw serialization_error("Invalid window length found while deserializing dlib::pii_span_model.");
            span_network::network net;
            if (trained) net = span_network::parse(in, EMBEDDING_DIM, NUM_LAYERS, NUM_HEADS, num_classes, vocabulary);
            item.network_ = std::move(net);
            item.window_ = window;
            item.trained_ = trained;
        }

    private:
        bool trained_ = false;
        long window_ = 256;
        span_network::network network_;
    };

    typedef pii_span_model<64, 2, 2> pii_span_model_tiny;
    typedef pii_span_model<128, 4, 4> pii_span_model_small;
    typedef pii_span_model<256, 6, 8> pii_span_model_base;

// ----------------------------------------------------------------------------------------

}

#endif // PSD_PII_SPAN_MODEL_H_
