// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.

/*
    Les règles de texte de la mémoire (voir memory.h), en Swift depuis Gulliver 7.40.0 (avant : memory.mm), chacune à
    côté de sa jumelle de web/js/memory.js.  Les expressions sont celles de la page, réécrites pour ICU : « \s »
    devient WS, « \b » sans drapeau u devient JB, « \d » [0-9], « . » [^\n\r\x{2028}\x{2029}] et « $ » \z, pour garder
    le sens qu'elles ont en JavaScript.  Les textes restent des NSString (règle de js_text.swift) ; les mots se
    comparent octet pour octet, comme en C++, pas à l'équivalence canonique des String de Swift.  memory.cpp
    assemble le reste (paragraphe, lecture des questions, consignes).
*/

import Foundation

private func data(_ s: String) -> Data {
    Data(s.utf8)
}

// evidenceText : en minuscules, une seule sorte d'apostrophe, sans guillemets doubles, les espaces réduites.
private func evidenceText(_ text: NSString) -> NSString {
    var s = JS.replace(text.lowercased as NSString, #"[\x{2018}\x{2019}\x{201A}\x{201B}\x{2032}`\x{00B4}]"#, "'")
    s = JS.replace(s, #"["\x{201C}\x{201D}\x{201E}\x{201F}\x{00AB}\x{00BB}\x{2033}]"#, "")
    return JS.trim(JS.replace(s, "[WS]+", " "))
}

private let requestOpeners: Set<Data> = Set(
    ("ecris ecrivez cree creez fais faites genere generez calcule calculez explique "
        + "expliquez decris decrivez donne donnez montre montrez liste listez resume resumez traduis traduisez "
        + "convertis convertissez corrige corrigez reecris reecrivez redige redigez dessine dessinez trouve "
        + "trouvez cherche cherchez dis dites aide aidez implemente implementez ajoute ajoutez supprime "
        + "supprimez verifie verifiez resous resolvez analysez comparez preparez concois concevez developpe "
        + "developpez optimisez proposez suggere suggerez completez simplifie simplifiez ameliore ameliorez "
        + "peux pourrais pouvez pourriez").split(separator: " ").map { data(String($0)) })

private let requestPronouns: Set<Data> = Set(
    ["moi", "toi", "nous", "vous", "le", "la", "les", "lui", "leur", "en", "y"].map { data($0) })

// asksForTask : la proposition commence par une demande, seule ou avant les pronoms d'un impératif.
private func asksForTask(_ clause: NSString) -> Bool {
    let words = JS.split(JS.trim(JS.replace(JS.fold(clause), #"[^\p{L}WS'-]+"#, " ")), "[WS]+")
    var k = 0
    if words[0].isEqual(to: "s'il") && words.count > 1 && (words[1].isEqual(to: "te") || words[1].isEqual(to: "vous")) {
        k = 3
    }
    let w = k < words.count ? JS.utf8(words[k]) : Data()
    if requestOpeners.contains(w) { return true }
    let parts = (JS.ns(String(decoding: w, as: UTF8.self))).components(separatedBy: "-").map { JS.utf8($0 as NSString) }
    if parts.count <= 1 || !requestOpeners.contains(parts[0]) { return false }
    for part in parts.dropFirst() where !requestPronouns.contains(part) {
        return false
    }
    return true
}

private func standing(_ s: NSString) -> Bool {
    JS.test(s, "JB(always|never|from now on|toujours|jamais|desormais|dorenavant|a l'avenir|immer|nie"
        + "|niemals|ab jetzt|kunftig|sempre|mai|d'ora in poi|siempre|nunca|a partir de ahora|de ahora en adelante)JB")
}

private func statementOpener(_ s: NSString) -> Bool {
    JS.test(s, "^(as an? |en tant qu|in qualita di |als |i am |i'm |i work |i use |i develop "
        + "|i teach |i study |i manage |i lead |je suis |je travaille |j'utilise |je developpe |j'enseigne |j'etudie "
        + "|je dirige |ich bin |ich arbeite |ich nutze |ich verwende |ich entwickle |ich unterrichte |ich studiere |sono "
        + "|lavoro |insegno |studio |soy |trabajo |utilizo |desarrollo |enseno |estudio )")
}

// statedIn : la citation se trouve dans une partie de phrase qui ne demande rien.
private func statedIn(_ quote: NSString, _ where_: NSString) -> Bool {
    let found = quote.length > 0 ? where_.range(of: quote as String, options: .literal)
        : NSRange(location: NSNotFound, length: 0)
    if found.location == NSNotFound { return false }
    let at = found.location
    var clause = at
    while clause > 0
        && !JS.test(where_.substring(with: NSRange(location: clause - 1, length: 1)) as NSString, #"[.!?:;,\x{2026}]"#)
    {
        clause -= 1
    }
    let said = where_.substring(with: NSRange(location: clause, length: at + quote.length - clause)) as NSString
    if asksForTask(said) && !standing(said) { return false }
    let personal = statementOpener(quote)
    let end = at + quote.length
    for m in JS.matches(where_, #"[^.!?:;\x{2026}]+[.!?:;\x{2026}]*"#) {
        let from = max(at, m.range.location)
        let to = min(end, NSMaxRange(m.range))
        if from >= to || (JS.test(where_.substring(with: m.range) as NSString, #"\?[WS]*\z"#) && !personal) { continue }
        let part = JS.trim(JS.replace(where_.substring(with: NSRange(location: from, length: to - from)) as NSString,
            #"[.!?;:,\x{2026}]+\z"#, ""))
        var words = 0
        for w in part.components(separatedBy: " ") where (w as NSString).length > 0 {
            words += 1
        }
        if words >= 3 || part.length >= 12 { return true }
    }
    return false
}

// quotePieces : les morceaux d'une citation raccourcie, chacun dans les questions, dans leur ordre ; nil sinon.
private func quotePieces(_ quote: NSString, _ where_: NSString) -> [NSString]? {
    var pieces: [NSString] = []
    for x in JS.split(quote, #"[WS]*(?:\x{2026}|\.\.\.)[WS]*"#) {
        let t = JS.trim(x)
        if t.length > 0 { pieces.append(t) }
    }
    var from = 0
    for piece in pieces {
        let r = where_.range(of: piece as String, options: .literal,
            range: NSRange(location: from, length: where_.length - from))
        if r.location == NSNotFound { return nil }
        from = r.location + piece.length
    }
    return pieces
}

// Les caractères hors ASCII que la casse d'ICU rapproche de lettres ASCII, ce que JavaScript sans drapeau u ne fait
// pas (ſ, K, İ, ı) : remplacés par un caractère sans lettre avant les motifs des secrets.
private func asciiCaseSafe(_ s: NSString) -> NSString {
    JS.replace(s, #"[\x{017F}\x{212A}\x{0130}\x{0131}]"#, #"\x{0001}"#)
}

private func secret(_ s: NSString) -> Bool {
    let safe = asciiCaseSafe(s)
    return JS.test(safe, #"JB(mots? de passe|passwords?|passw[o\x{00F6}]rt|kennwort|contrase[n\x{00F1}]as?"#
            + #"|parol[ae] d'ordine|passphrase|passcode)JB"#, .caseInsensitive)
        || JS.test(safe, "JB(pin|cvv|cvc|iban|bic|swift)JB", .caseInsensitive)
        || JS.test(safe, #"JB(api[ _-]?keys?|cl[e\x{00E9}]s? d'api|access[ _-]?tokens?|bearer|secret[ _-]?keys?"#
            + #"|private[ _-]?keys?|cl[e\x{00E9}]s? priv[e\x{00E9}]es?)JB"#, .caseInsensitive)
        || JS.test(s, "JB(?:[0-9][ -]?){13,19}JB")
        || JS.test(s, "[A-Za-z0-9+/=_-]{32,}")
}

private func sentence(_ s: NSString) -> NSString {
    var x = JS.trim(JS.replace(s, "[WS]+", " "))
    x = JS.replace(x, #"^[-*\x{2022}][WS]*"#, "")
    x = JS.trim(JS.replace(x, #"^["'\x{00AB}\x{201C}\x{201E}]+|["'\x{00BB}\x{201D}]+\z"#, ""))
    if x.length == 0 { return "" }
    x = JS.capitalized(x)
    return JS.test(x, #"[.!?\x{2026}]\z"#) ? x : x.appending(".") as NSString
}

private func sentences(_ text: NSString, _ sensitive: Bool) -> [Data] {
    var out: [Data] = []
    for raw in text.components(separatedBy: "\n") {
        let line = JS.trim(raw as NSString)
        if line.length == 0 { continue }
        if JS.test(line, #"^[-*\x{2022}][WS]*[^WS]"#) {
            let x = sentence(line)
            if x.length > 0 && (sensitive || !secret(x)) { out.append(JS.utf8(x)) }
            continue
        }
        for piece in JS.split(line, #"(?<=[.!?\x{2026}])[WS]+(?=[^WS])"#) {
            let x = sentence(piece)
            if x.length > 0 && (sensitive || !secret(x)) { out.append(JS.utf8(x)) }
        }
    }
    return out
}

private func factWords(_ line: NSString) -> Set<[unichar]> {
    var s = JS.replace((line.lowercased as NSString).decomposedStringWithCanonicalMapping as NSString,
        #"[\x{0300}-\x{036F}]"#, "")
    s = JS.replace(s, #"[^\p{L}\p{N}]+"#, " ")
    var out = Set<[unichar]>()
    for word in s.components(separatedBy: " ") {
        let w = word as NSString
        if w.length <= 2 { continue }
        let five = w.substring(to: min(5, w.length)) as NSString
        out.insert((0..<five.length).map { five.character(at: $0) })
    }
    return out
}

// Number() d'une suite de chiffres, bornée pour rester un entier.
private func numberOf(_ digits: NSString) -> Int64 {
    var v: Int64 = 0
    for i in 0..<digits.length {
        v = v * 10 + Int64(digits.character(at: i)) - 0x30
        if v > (1 << 53) { return 1 << 53 }
    }
    return v
}

private func decimal(_ v: Int64) -> Data {
    data(String(v))
}

@_cdecl("gulliver_memory_sentence")
public func gulliverMemorySentence(_ text: UnsafePointer<CChar>?, _ size: Int, _ out: UnsafeMutablePointer<Int>)
    -> UnsafeMutablePointer<CChar>?
{
    autoreleasepool { JS.give(sentence(JS.ns(text, size)), out) }
}

@_cdecl("gulliver_memory_sentences")
public func gulliverMemorySentences(_ text: UnsafePointer<CChar>?, _ size: Int, _ sensitive: Bool,
    _ out: UnsafeMutablePointer<Int>) -> UnsafeMutablePointer<CChar>?
{
    autoreleasepool { JS.giveList(sentences(JS.ns(text, size), sensitive), out) }
}

@_cdecl("gulliver_list_memory")
public func gulliverListMemory(_ text: UnsafePointer<CChar>?, _ size: Int) -> Bool {
    autoreleasepool {
        JS.test(JS.ns(text, size), #"(?:^|(?<=[\n\r\x{2028}\x{2029}]))[WS]*[-*\x{2022}][WS]*[^WS]"#)
    }
}

// Les mots d'un texte, comme split(/\s+/) de la page sans les morceaux vides.
@_cdecl("gulliver_word_count")
public func gulliverWordCount(_ text: UnsafePointer<CChar>?, _ size: Int) -> Int {
    autoreleasepool { JS.split(JS.ns(text, size), "[WS]+").filter { $0.length > 0 }.count }
}

@_cdecl("gulliver_same_fact")
public func gulliverSameFact(_ a: UnsafePointer<CChar>?, _ aSize: Int, _ b: UnsafePointer<CChar>?, _ bSize: Int)
    -> Bool
{
    autoreleasepool {
        let x = factWords(JS.ns(a, aSize)), y = factWords(JS.ns(b, bSize))
        if x.isEmpty || y.isEmpty { return false }
        let shared = x.intersection(y).count
        return Double(shared) / Double(x.count + y.count - shared) >= 0.7
    }
}

/*
    Les faits appuyés par les mots de l'utilisateur (grounded_facts de memory.h) : la liste rendue commence par le
    nombre de faits proposés et celui des faits écartés, puis chaque fait et le numéro qu'il remplace, en décimal.
*/
@_cdecl("gulliver_grounded_facts")
public func gulliverGroundedFacts(_ answer: UnsafePointer<CChar>?, _ answerSize: Int, _ read: UnsafePointer<CChar>?,
    _ readSize: Int, _ sensitive: Bool, _ out: UnsafeMutablePointer<Int>) -> UnsafeMutablePointer<CChar>?
{
    autoreleasepool {
        var proposed: Int64 = 0, discarded: Int64 = 0
        var facts: [Data] = []
        let where_ = JS.fold(evidenceText(JS.ns(read, readSize)))
        var cited = Set<Data>()
        for raw in JS.ns(answer, answerSize).components(separatedBy: "\n") {
            let line = JS.trim(raw as NSString)
            if !JS.test(line, #"^[-*\x{2022}][WS]*[^WS]"#) { continue }
            proposed += 1
            let m = JS.first(line, #"^[-*\x{2022}][WS]*(?:\[([0-9]+)\][WS]*)?"#
                + #"([^\n\r\x{2028}\x{2029}]+?)[WS]*\|[WS]*([^\n\r\x{2028}\x{2029}]+)\z"#)
            let quote: NSString = m.map {
                JS.trim(JS.replace(JS.fold(evidenceText(line.substring(with: $0.range(at: 3)) as NSString)),
                    #"[.!?;:,\x{2026}]+\z"#, ""))
            } ?? ""
            let pieces = quote.length > 0 ? quotePieces(quote, where_) : nil
            var longest: NSString = ""
            for p in pieces ?? [] where p.length > longest.length {
                longest = p
            }
            guard let m, JS.trim(line.substring(with: m.range(at: 2)) as NSString).length > 0, pieces != nil,
                !cited.contains(JS.utf8(quote)), statedIn(longest, where_)
            else {
                discarded += 1
                continue
            }
            cited.insert(JS.utf8(quote))
            let number = m.range(at: 1)
            let replaces = number.location == NSNotFound ? 0 : numberOf(line.substring(with: number) as NSString)
            for x in sentences(sentence(line.substring(with: m.range(at: 2)) as NSString), sensitive) {
                facts.append(x)
                facts.append(decimal(replaces))
            }
        }
        return JS.giveList([decimal(proposed), decimal(discarded)] + facts, out)
    }
}

/*
    Les phrases traduites (translated_sentences de memory.h) : pour chaque ligne « [n] … » de la réponse dont le numéro
    désigne l'une des count phrases, son indice (n - 1, en décimal) puis sa phrase, dans l'ordre de la réponse.
*/
@_cdecl("gulliver_translated_sentences")
public func gulliverTranslatedSentences(_ answer: UnsafePointer<CChar>?, _ size: Int, _ count: Int,
    _ out: UnsafeMutablePointer<Int>) -> UnsafeMutablePointer<CChar>?
{
    autoreleasepool {
        var list: [Data] = []
        for raw in JS.ns(answer, size).components(separatedBy: "\n") {
            let line = raw as NSString
            guard let m = JS.first(line, #"^[WS]*\[([0-9]+)\][WS]*([^\n\r\x{2028}\x{2029}]+)\z"#) else { continue }
            let k = numberOf(line.substring(with: m.range(at: 1)) as NSString) - 1
            if k < 0 || k >= Int64(count) { continue }
            var joined = Data()
            for x in sentences(line.substring(with: m.range(at: 2)) as NSString, true) {
                if !joined.isEmpty { joined.append(0x20) }
                joined.append(x)
            }
            if joined.isEmpty { continue }
            list.append(decimal(k))
            list.append(joined)
        }
        return JS.giveList(list, out)
    }
}
