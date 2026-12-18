// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.

/*
    Le texte des pages d'un PDF par PDFKit (cadriciel natif de macOS), en Swift depuis Gulliver 7.41.0 (avant :
    doc_extract_pdf.mm) ; doc_extract_pdf.cpp en fait le texte du document et ses erreurs.

    Le texte vient de PDFPage.attributedString.string (plus fidèle que .string, qui perdait des lettres doublées sur
    des PDF comme la licence japonaise de macOS : « Hollyhill » → « Holyhil », « iii » → « i »), normalisé en NFKC
    (CFStringNormalize) pour ramener l'arabe aux formes génériques (U+0600-06FF) plutôt qu'aux formes de
    présentation (U+FB50-FDFF, U+FE70-FEFF) que PDFKit rend par défaut.  Chaque page est rendue par UTF8String, comme
    avant : vide quand elle ne se convertit pas, coupée à un caractère nul.
*/

import Foundation
import PDFKit

// Une page normalisée en NFKC, en octets UTF-8 ; rien pour un texte absent ou vide.
private func pageText(_ s: String?) -> Data {
    guard let s, (s as NSString).length > 0 else { return Data() }
    let m = NSMutableString(string: s)
    CFStringNormalize(m as CFMutableString, .KC)
    guard let u = m.utf8String else { return Data() }
    return Data(bytes: u, count: strlen(u))
}

/*
    Les textes des pages d'un PDF, dans l'ordre, et dans status : 0 lu, 1 illisible, 2 protégé (mot de passe à
    l'ouverture, ou copie et impression interdites : décision de l'humain du 2026-11-26), 3 sans page.
*/
@_cdecl("gulliver_pdf_pages")
public func gulliverPDFPages(_ bytes: UnsafeRawPointer?, _ size: Int, _ status: UnsafeMutablePointer<Int>,
    _ out: UnsafeMutablePointer<Int>) -> UnsafeMutablePointer<CChar>?
{
    autoreleasepool {
        out.pointee = 0
        guard let bytes else {
            status.pointee = 1
            return nil
        }
        let data = Data(bytesNoCopy: UnsafeMutableRawPointer(mutating: bytes), count: size, deallocator: .none)
        guard let doc = PDFDocument(data: data) else {
            status.pointee = 1
            return nil
        }
        if doc.isLocked || doc.isEncrypted {
            status.pointee = 2
            return nil
        }
        if doc.pageCount == 0 {
            status.pointee = 3
            return nil
        }
        var pages: [Data] = []
        for i in 0..<doc.pageCount {
            guard let page = doc.page(at: i) else {
                pages.append(Data())
                continue
            }
            pages.append(pageText(page.attributedString.map { $0.string } ?? page.string))
        }
        status.pointee = 0
        return JS.giveList(pages, out)
    }
}
