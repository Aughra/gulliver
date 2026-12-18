// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.

/*
    Les deux modèles appris du moteur (phase 2 de la fusion, étapes 2.5 et 2.6) : le marqueur de séquences et le
    modèle des passages, lus des modèles compilés dans le moteur, sur des milliers de textes composés au hasard de
    données personnelles inventées.  Jusqu'à Pseudalis 4.0.7, chaque passage était comparé à celui de dlib (même
    octet, même étiquette, même confiance au bit près) ; depuis la phase 3 (étape 3.2), le test garde l'empreinte des
    passages de dlib sur les mêmes textes (tests/empreinte.h), relevée par ce test compilé contre dlib.

        test_pseudalis_modeles [graine]   une autre graine donne l'empreinte de ses textes, sans la comparer
*/

#include <cstdio>
#include <cstring>
#include <random>
#include <sstream>
#include <string>
#include <vector>

#include "../engine/base/base64.h"
#include "../engine/zip/deflate.h"
#include "../engine/privacy/pii_recognizers.h"
#include "empreinte.h"

#include PSEUDALIS_MODELS_HEADER

namespace
{
    std::string model(const std::string& text) { return psd::zlib_decompress(psd::base64_decode(text)); }

    // Les passages d'un texte : leur nombre, puis chacun (bornes, étiquette, type, confiance au bit près).
    template <typename S>
    void keep(pseudalis_tests::empreinte& e, const char* what, const std::vector<S>& spans)
    {
        e.number(what, static_cast<std::uint64_t>(spans.size()));
        for (const S& s : spans)
        {
            e.number("début", static_cast<std::uint64_t>(s.begin));
            e.number("fin", static_cast<std::uint64_t>(s.end));
            e.add("étiquette", s.label);
            e.number("type", static_cast<int>(s.type));
            e.number("confiance", static_cast<double>(s.confidence));
        }
    }

    const char* const fragments[] = {
        "Jean Dupont", "Marie-Claire Lefèvre", "M. Karim Benali", "Mme Camille Rousseau", "le Dr. Antoine Petit",
        "Léa Fontaine", "Hélène Garnier", "Thomas Moreau", "Paul Girard", "Sophie Martin", "lucie.bernard@laposte.net",
        "jean.dupont@exemple.fr", "06 12 34 56 78", "+33 1 42 68 53 00", "04 42 00 00 00", "07 98 76 54 32",
        "FR76 3000 6000 0112 3456 7890 189", "FR7630006000011234567890189", "BIC AGRIFRPP", "2 81 04 69 123 456 78",
        "SIRET 552 100 554 00025", "AB-123-CD", "192.168.1.24", "2001:db8::1", "12 rue de la Paix, 75002 Paris",
        "45 avenue Jean Jaurès, 69007 Lyon", "8 bis chemin des Vignes, 13100 Aix-en-Provence", "né le 03/04/1981",
        "le 15 mars 2024", "le 2 décembre 2025", "https://intranet.exemple.fr/dossiers/rousseau", "CHU de Bordeaux",
        "Facture n° 2025-0412", "permis 12AB34567", "adhérent 123456789", "Société Atelier Bois SARL", "Rennes",
        "Nantes", "Marseille", "Bonjour,", "Objet : demande de rendez-vous", "Je reste joignable au", "ou à",
        "Signature :", "Fait à", "nom;prenom;email", "Dupont;Jean;jean.dupont@exemple.fr;0612345678", "client:",
        "  nom: Thomas Moreau", "{\"nom\": \"Karim Benali\"}", "<nom>Hélène Garnier</nom>", "réunion du conseil",
        "le présent contrat", "Madame, Monsieur,", "Cordialement", "Patient : Sophie Martin, 7 ans", "tél.",
    };
    const char* const separators[] = { " ", " ", " ", ", ", ".\n", "\n", "\t", "; ", " : ", "\r\n", "  " };

    // L'empreinte des passages de dlib pour les graines 20261202, 1 et 2 (Pseudalis 4.0.7, dlib du dépôt).
    const char* const reference = "7cd00376ee9480f0db6be6381f92fdc4746df8e400d79b3166cb2da241663442";
}

int main(int argc, char** argv)
{
    const bool default_seeds = argc < 2;
    const std::vector<unsigned long long> seeds = default_seeds ? std::vector<unsigned long long>{ 20261202, 1, 2 }
        : std::vector<unsigned long long>{ std::stoull(argv[1]) };

    psd::pii_sequence_tagger tagger;
    {
        std::istringstream in(model(anonymizer_models::tagger()));
        deserialize(tagger, in);
    }
    std::istringstream span_in(model(anonymizer_models::span_model()));
    const psd::pii_span_recognizer span(span_in);

    pseudalis_tests::empreinte results;
    long texts = 0, spans_tagger = 0, spans_span = 0;
    const std::size_t nf = sizeof(fragments) / sizeof(fragments[0]), ns = sizeof(separators) / sizeof(separators[0]);
    for (const unsigned long long seed : seeds)
    {
        std::mt19937_64 rng(seed);
        for (int i = 0; i < 4000; ++i)
        {
            std::string t;
            // Des textes courts, et quelques longs qui passent par plusieurs fenêtres du modèle des passages.
            const int parts = i % 50 == 0 ? 200 + static_cast<int>(rng() % 300) : 1 + static_cast<int>(rng() % 12);
            for (int k = 0; k < parts; ++k)
            {
                if (k) t += separators[rng() % ns];
                t += fragments[rng() % nf];
            }
            const auto a = tagger.find(t);
            const auto b = span.find(t);
            keep(results, "marqueur", a);
            keep(results, "passages", b);
            spans_tagger += static_cast<long>(a.size());
            spans_span += static_cast<long>(b.size());
            ++texts;
        }
    }
    const std::string found = results.hex();
    std::printf("test_pseudalis_modeles: %ld textes ; marqueur : %ld passages ; modèle des passages : %ld passages ; "
                "empreinte %s\n", texts, spans_tagger, spans_span, found.c_str());
    if (!default_seeds) return 0;
    if (found != reference)
    {
        std::printf("test_pseudalis_modeles: empreinte différente de celle de dlib (%s)\n", reference);
        return 1;
    }
    std::printf("test_pseudalis_modeles: identique à dlib, 0 différence\n");
    return 0;
}
