// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.

/*
    Le texte de l'épreuve des 40 questions (voir epreuve_core.h), en Swift depuis Gulliver 7.44.0 (avant :
    epreuve_core.mm) : la réponse finale d'un bloc, le texte sans accents ni casse, les nombres, les motifs et les
    mots entiers, comme le faisait le Python d'origine (tools/epreuve_modeles.py).  Les expressions passent par
    NSRegularExpression et les catégories Unicode par l'ICU de macOS (GulliverICU), comme avant ; les textes restent
    des NSString (règle de host/js_text.swift).  epreuve_core.cpp garde les questions, les blocs et la note.
*/

import Foundation
import GulliverICU

// Le texte en UTF-8 par UTF8String, comme avant : vide quand il ne se convertit pas, coupé à un caractère nul.
private func utf8String(_ s: NSString) -> Data {
    guard let p = s.utf8String else { return Data() }
    return Data(bytes: p, count: strlen(p))
}

private func rx(_ pattern: String, _ options: NSRegularExpression.Options = []) -> NSRegularExpression? {
    try? NSRegularExpression(pattern: pattern, options: options)
}

private func replace(_ text: NSString, _ r: NSRegularExpression?, _ with: String) -> NSString {
    guard let r else { return text }
    return r.stringByReplacingMatches(in: text as String, options: [], range: NSRange(location: 0, length: text.length),
        withTemplate: with) as NSString
}

// Les blancs de str.strip() de Python : les espaces Unicode et les fins de ligne.
private func pythonSpace(_ c: UChar32) -> Bool {
    (c >= 0x09 && c <= 0x0d) || (c >= 0x1c && c <= 0x20) || c == 0x85 || u_isUWhiteSpace(c) != 0
}

private func strip(_ s: NSString) -> NSString {
    var a = 0, b = s.length
    // Les blancs de Python sont tous dans le plan de base : une unité UTF-16 chacun.
    while a < b && pythonSpace(UChar32(s.character(at: a))) { a += 1 }
    while b > a && pythonSpace(UChar32(s.character(at: b - 1))) { b -= 1 }
    return s.substring(with: NSRange(location: a, length: b - a)) as NSString
}

private func rstripChars(_ s: NSString, _ chars: NSString) -> NSString {
    var b = s.length
    while b > 0 && chars.range(of: s.substring(with: NSRange(location: b - 1, length: 1))).location != NSNotFound {
        b -= 1
    }
    return s.substring(to: b) as NSString
}

// Python : float(re.sub("[   ]", "", s).replace(",", ".")).
private func toNumber(_ s: NSString) -> Double {
    var t = replace(s, rx(#"[ \x{00A0}\x{202F}]"#), "")
    t = t.replacingOccurrences(of: ",", with: ".") as NSString
    let back = JS.ns(String(decoding: utf8String(t), as: UTF8.self))
    // Des chiffres d'autres écritures (\d d'ICU et de Python) : ramenés aux chiffres ASCII.
    var ascii: [CChar] = []
    for i in 0..<back.length {
        let c = back.character(at: i)
        let d = u_charDigitValue(UChar32(c))
        if d >= 0 && c > 0x7f {
            ascii.append(CChar(0x30 + d))
        } else {
            ascii.append(CChar(bitPattern: UInt8(c < 0x80 ? c : 0x3f)))
        }
    }
    ascii.append(0)
    return strtod(ascii, nil)
}

private func matchesWholeWord(_ text: NSString, _ word: NSString) -> Bool {
    let pattern = "(?<![a-z0-9])" + NSRegularExpression.escapedPattern(for: word as String) + "(?![a-z0-9])"
    guard let r = rx(pattern) else { return false }
    return r.firstMatch(in: text as String, options: [], range: NSRange(location: 0, length: text.length)) != nil
}

private func finalAnswer(_ block: NSString) -> NSString {
    let mark = rx(#"r[ée]ponse(?:\s+finale)?\s*:\s*"#, .caseInsensitive)
    let marks = mark?.matches(in: block as String, options: [], range: NSRange(location: 0, length: block.length)) ?? []
    var line: NSString = ""
    if let last = marks.last {
        let r = last.range
        let rest = strip(block.substring(from: r.location + r.length) as NSString)
        if rest.length > 0 {
            let nl = rest.range(of: "\n")
            line = strip(nl.location == NSNotFound ? rest : rest.substring(to: nl.location) as NSString)
        }
    } else {
        for x in strip(block).components(separatedBy: "\n") where strip(x as NSString).length > 0 {
            line = strip(x as NSString)
        }
    }
    // Les formules : \frac{1}{6} se lit 1/6, et les délimiteurs \( \) $ et les chevrons s'effacent.
    line = replace(line, rx(#"\\d?frac\{([^{}]*)\}\{([^{}]*)\}"#), "$1/$2")
    line = replace(line, rx(#"\\[()\[\]]|\$|\\boxed\{([^{}]*)\}"#), "$1")
    line = strip(replace(line, rx(#"[*_`«»"“”<>]"#), ""))
    return strip(rstripChars(line, " .!"))
}

private func plain(_ text: NSString) -> NSString {
    let t = ((text.replacingOccurrences(of: "’", with: "'") as NSString).lowercased as NSString)
        .decomposedStringWithCanonicalMapping as NSString
    let out = NSMutableString(capacity: t.length)
    t.enumerateSubstrings(in: NSRange(location: 0, length: t.length), options: .byComposedCharacterSequences) {
        piece, _, _, _ in
        guard let piece = piece.map({ $0 as NSString }) else { return }
        // Chaque point de code de la séquence, sans les marques non espaçantes (catégorie Mn).
        var i = 0
        while i < piece.length {
            var c = UChar32(piece.character(at: i))
            var n = 1
            if CFStringIsSurrogateHighCharacter(UniChar(c)) && i + 1 < piece.length {
                c = UChar32(CFStringGetLongCharacterForSurrogatePair(UniChar(c), piece.character(at: i + 1)))
                n = 2
            }
            if u_charType(c) != Int8(U_NON_SPACING_MARK.rawValue) {
                out.append(piece.substring(with: NSRange(location: i, length: n)))
            }
            i += n
        }
    }
    return out
}

@_cdecl("gulliver_epreuve_strip")
public func gulliverEpreuveStrip(_ text: UnsafePointer<CChar>?, _ size: Int, _ out: UnsafeMutablePointer<Int>)
    -> UnsafeMutablePointer<CChar>?
{
    autoreleasepool { JS.give(utf8String(strip(JS.ns(text, size))), out) }
}

@_cdecl("gulliver_epreuve_final_answer")
public func gulliverEpreuveFinalAnswer(_ text: UnsafePointer<CChar>?, _ size: Int, _ out: UnsafeMutablePointer<Int>)
    -> UnsafeMutablePointer<CChar>?
{
    autoreleasepool { JS.give(utf8String(finalAnswer(JS.ns(text, size))), out) }
}

@_cdecl("gulliver_epreuve_plain")
public func gulliverEpreuvePlain(_ text: UnsafePointer<CChar>?, _ size: Int, _ out: UnsafeMutablePointer<Int>)
    -> UnsafeMutablePointer<CChar>?
{
    autoreleasepool { JS.give(utf8String(plain(JS.ns(text, size))), out) }
}

// Le premier nombre de la réponse (found), et sa valeur.
@_cdecl("gulliver_epreuve_number")
public func gulliverEpreuveNumber(_ text: UnsafePointer<CChar>?, _ size: Int, _ found: UnsafeMutablePointer<Bool>)
    -> Double
{
    autoreleasepool {
        let answer = JS.ns(text, size)
        let number = rx(#"-?\d{1,3}(?:[ \x{00A0}\x{202F}]\d{3})+(?:[.,]\d+)?|-?\d+(?:[.,]\d+)?"#)
        guard let m = number?.firstMatch(in: answer as String, options: [],
            range: NSRange(location: 0, length: answer.length))
        else {
            found.pointee = false
            return 0
        }
        found.pointee = true
        return toNumber(answer.substring(with: m.range) as NSString)
    }
}

// La réponse commence par le motif (ancré au début) ; faux pour un motif qui ne se lit pas.
@_cdecl("gulliver_epreuve_motif")
public func gulliverEpreuveMotif(_ text: UnsafePointer<CChar>?, _ size: Int, _ pattern: UnsafePointer<CChar>?,
    _ patternSize: Int) -> Bool
{
    autoreleasepool {
        let answer = JS.ns(text, size)
        guard let r = rx(JS.ns(pattern, patternSize) as String) else { return false }
        return r.firstMatch(in: answer as String, options: .anchored,
            range: NSRange(location: 0, length: answer.length)) != nil
    }
}

// Le mot (déjà sans accents ni casse) est dans le texte, entier.
@_cdecl("gulliver_epreuve_whole_word")
public func gulliverEpreuveWholeWord(_ text: UnsafePointer<CChar>?, _ size: Int, _ word: UnsafePointer<CChar>?,
    _ wordSize: Int) -> Bool
{
    autoreleasepool { matchesWholeWord(JS.ns(text, size), JS.ns(word, wordSize)) }
}
