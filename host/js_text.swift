// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.

/*
    Le texte comme JavaScript le voit, pour les règles reprises de la page (titles.swift, memory.swift), en Swift
    depuis Gulliver 7.39.0 (avant : js_text.h, Objective-C++) : NSString compte en unités UTF-16 comme JavaScript ;
    NSRegularExpression (ICU) sert les expressions, où « WS » tient lieu des espaces de JavaScript (ICU en a un autre
    jeu) et « JB » de sa limite de mot sans drapeau u (ASCII seulement).

    Le C++ appelle ce code par des fonctions C (@_cdecl) : un texte entre en pointeur et longueur d'octets UTF-8, un
    texte sort dans un tampon pris par malloc, que le C++ rend par free (host/swift_bridge.h).
*/

import Foundation

enum JS {
    // Les espaces et fins de ligne de « \s » et de trim() en JavaScript (ECMAScript : WhiteSpace et LineTerminator).
    static let space = #"\t\n\x{000B}\f\r \x{00A0}\x{1680}\x{2000}-\x{200A}\x{2028}\x{2029}"#
        + #"\x{202F}\x{205F}\x{3000}\x{FEFF}"#
    // « \b » de JavaScript sans drapeau u : entre un caractère de mot ASCII et un autre.
    static let boundary = #"(?:(?<=[A-Za-z0-9_])(?![A-Za-z0-9_])|(?<![A-Za-z0-9_])(?=[A-Za-z0-9_]))"#

    // Le texte UTF-8 donné par le C++ ; un texte qui n'est pas de l'UTF-8 valide devient vide, comme avant.
    static func ns(_ p: UnsafePointer<CChar>?, _ n: Int) -> NSString {
        guard let p, n > 0 else { return "" }
        return NSString(bytes: p, length: n, encoding: String.Encoding.utf8.rawValue) ?? ""
    }

    static func ns(_ s: String) -> NSString {
        s as NSString
    }

    // Le texte en UTF-8 ; une moitié de paire de substitution isolée devient « ? » (conversion avec perte).
    static func utf8(_ s: NSString) -> Data {
        s.data(using: String.Encoding.utf8.rawValue, allowLossyConversion: true) ?? Data()
    }

    // Le texte rendu au C++ : un tampon de malloc et sa longueur dans size.
    static func give(_ s: NSString, _ size: UnsafeMutablePointer<Int>) -> UnsafeMutablePointer<CChar>? {
        give(utf8(s), size)
    }

    static func give(_ d: Data, _ size: UnsafeMutablePointer<Int>) -> UnsafeMutablePointer<CChar>? {
        guard let p = malloc(max(d.count, 1))?.assumingMemoryBound(to: CChar.self) else {
            size.pointee = 0
            return nil
        }
        d.withUnsafeBytes { raw in
            if let base = raw.baseAddress { memcpy(p, base, d.count) }
        }
        size.pointee = d.count
        return p
    }

    // Une liste de textes rendue au C++ : pour chacun, sa longueur sur 8 octets (petit-boutiste), puis ses octets
    // (swift_bridge::take_list).
    static func giveList(_ items: [Data], _ size: UnsafeMutablePointer<Int>) -> UnsafeMutablePointer<CChar>? {
        var all = Data()
        for d in items {
            var n = UInt64(d.count).littleEndian
            withUnsafeBytes(of: &n) { all.append(contentsOf: $0) }
            all.append(d)
        }
        return give(all, size)
    }

    static func pattern(_ p: String) -> String {
        p.replacingOccurrences(of: "WS", with: space).replacingOccurrences(of: "JB", with: boundary)
    }

    static func regex(_ p: String, _ options: NSRegularExpression.Options = []) -> NSRegularExpression? {
        try? NSRegularExpression(pattern: pattern(p), options: options)
    }

    static func replace(_ s: NSString, _ p: String, _ with: String, _ options: NSRegularExpression.Options = [])
        -> NSString
    {
        guard let r = regex(p, options) else { return "" }
        return r.stringByReplacingMatches(in: s as String, options: [], range: NSRange(location: 0, length: s.length),
            withTemplate: with) as NSString
    }

    static func first(_ s: NSString, _ p: String, _ options: NSRegularExpression.Options = []) -> NSTextCheckingResult? {
        regex(p, options)?.firstMatch(in: s as String, options: [], range: NSRange(location: 0, length: s.length))
    }

    static func test(_ s: NSString, _ p: String, _ options: NSRegularExpression.Options = []) -> Bool {
        first(s, p, options) != nil
    }

    static func matches(_ s: NSString, _ p: String, _ options: NSRegularExpression.Options = []) -> [NSTextCheckingResult] {
        regex(p, options)?.matches(in: s as String, options: [], range: NSRange(location: 0, length: s.length)) ?? []
    }

    static func trim(_ s: NSString) -> NSString {
        replace(s, #"^[WS]+|[WS]+\z"#, "")
    }

    // fold de web/js/lists.js : décomposé, sans ses accents, en minuscules.
    static func fold(_ s: NSString) -> NSString {
        replace(s.decomposedStringWithCanonicalMapping as NSString, #"[\x{0300}-\x{036F}]"#, "").lowercased as NSString
    }

    // Les morceaux de s entre les correspondances de p, comme String.prototype.split(regex) sans groupe.
    static func split(_ s: NSString, _ p: String) -> [NSString] {
        var out: [NSString] = []
        var from = 0
        for m in matches(s, p) {
            if m.range.length == 0 { continue }
            out.append(s.substring(with: NSRange(location: from, length: m.range.location - from)) as NSString)
            from = NSMaxRange(m.range)
        }
        out.append(s.substring(from: from) as NSString)
        return out
    }

    // La première unité en majuscule (charAt(0).toLocaleUpperCase() + slice(1)).
    static func capitalized(_ s: NSString) -> NSString {
        if s.length == 0 { return s }
        let head = s.substring(to: 1) as NSString
        return (head.uppercased as NSString).appending(s.substring(from: 1)) as NSString
    }

    /*
        Une règle pour tout ce fichier et ceux qui s'en servent : un texte reste un NSString d'un bout à l'autre, et ne
        passe que par des méthodes de NSString.  Les opérations propres aux String de Swift (+, uppercased()...)
        réparent une moitié de paire de substitution isolée en U+FFFD, là où NSString la garde (une coupe au milieu
        d'un emoji) : les textes ne seraient plus ceux de la page, ni de la version Objective-C++.
    */
}
