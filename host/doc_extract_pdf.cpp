// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.

/*
    L'extraction du texte d'un PDF par PDFKit (cadriciel natif de macOS), pour le service
    (fork pour macOS).  Remplace PDFium (abandonnée en 7.3.0) ; Gulliver n'embarque plus de
    bibliothèque PDF, le système fournit tout.  Le texte des pages vient de PDFKit par
    doc_extract_pdf.swift (Gulliver 7.41.0 ; avant : doc_extract_pdf.mm).

    Texte page par page, chaque page sous un titre "## Page N" ; un PDF sans aucune page lisible
    (un document numérisé, dont le texte est dans les pixels) lève doc_error("pdf-images"), et
    ses pages sont alors lues par le modèle de vision, côté page, comme avant (le dessin des
    pages passe par host/pdf_render.cpp, CoreGraphics, sans PDFium ni PDFKit).

    PDFKit n'est pas réentrant selon notre essai (extractions concurrentes très lentes) : un
    mutex sérialise les extractions, comme avec PDFium.
*/

#include "doc_extract.h"

#include <mutex>
#include <string>
#include <vector>

#include "swift_bridge.h"

extern "C" char* gulliver_pdf_pages(const void* bytes, long size, long* status, long* out);

namespace gulliver
{
    namespace
    {
        // Le nombre minimal de lettres et chiffres pour qu'une page compte comme lisible
        // (seuil hérité de la version PDFium, minPageChars côté page).
        constexpr int k_min_page_chars = 10;

        std::mutex& pdfkit_mutex()
        {
            static std::mutex m;
            return m;
        }

        // Le nombre de lettres et de chiffres (points de code) d'un texte UTF-8, pour mesurer
        // si une page est lisible.  Approximation : on compte les octets qui ne sont ni espace
        // ni ponctuation ASCII, et les débuts de séquence multioctet (toute lettre non ASCII
        // compte comme une).
        int letters_and_digits(const std::string& s)
        {
            int n = 0;
            for (unsigned char c : s)
            {
                if (c >= 0x80) { if ((c & 0xC0) != 0x80) ++n; }
                else if ((c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z')) ++n;
            }
            return n;
        }
    }

    // PDFKit est un cadriciel du système : toujours là sur un Mac qui fait tourner Gulliver.
    bool pdf_available()
    {
        return true;
    }

    std::string extract_pdf_text(const std::string& bytes)
    {
        std::lock_guard<std::mutex> lock(pdfkit_mutex());
        long status = 0, n = 0;
        char* p = gulliver_pdf_pages(bytes.data(), static_cast<long>(bytes.size()), &status, &n);
        const std::vector<std::string> pages = swift_bridge::take_list(p, n);
        if (status == 1) throw doc_error("pdf-invalid", "the PDF could not be opened");
        // Un PDF chiffré est refusé, qu'il demande un mot de passe à l'ouverture ou qu'il interdise
        // seulement la copie ou l'impression.  Décision de l'humain (2026-11-26) : Gulliver ne lit pas
        // les PDF protégés ; au lecteur, de retirer la protection avant de les joindre.
        if (status == 2) throw doc_error("pdf-password", "the PDF is password-protected");
        if (status == 3) throw doc_error("pdf-invalid", "the PDF has no pages");

        std::string text;
        int readable = 0;
        long long total_chars = 0;
        for (size_t i = 0; i < pages.size(); ++i)
        {
            const int count = letters_and_digits(pages[i]);
            total_chars += count;
            if (count >= k_min_page_chars) ++readable;
            if (!text.empty()) text += "\n\n";
            text += "## Page " + std::to_string(i + 1) + "\n" + pages[i];
        }
        if (readable == 0 || total_chars == 0)
            throw doc_error("pdf-images", "the PDF has " + std::to_string(pages.size()) + " pages of images");
        return text;
    }
}
