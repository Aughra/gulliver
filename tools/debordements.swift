// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.
/*
    Les débordements de registres des noyaux Metal, lus dans une trace d'Instruments (Gulliver 7.25.0, à la place du
    programme Python glissé dans tools/gpu_debordements.sh ; en Swift depuis 7.44.0, avant : debordements.mm).

        build/macos-gulliver/bin/debordements encoders.xml spills.xml

    Les deux fichiers sont les tables exportées par « xctrace export » : metal-application-encoders-list (colonne 8 le
    nom de l'encodeur, 12 son identifiant) et graphics-compiler-spill-events (colonne 2 l'encodeur, 3 les octets).  Dans
    ces exports, une valeur déjà écrite plus haut est remplacée par une référence (attribut ref) à l'élément qui la
    porte (attribut id).  Écrit, pour chaque noyau qui déborde, le nombre d'encodeurs touchés et les octets débordés,
    du plus touché au moins touché ; « aucun débordement » sinon.  Le XML est lu par XMLDocument, de macOS.  Les noms
    et les identifiants se comparent octet pour octet (UTF8String), comme avant.
*/

import Foundation

// Le texte en UTF-8 par UTF8String ; vide pour rien.
private func str(_ s: String?) -> [UInt8] {
    guard let s, let p = (s as NSString).utf8String else { return [] }
    return Array(UnsafeBufferPointer(start: UnsafeRawPointer(p).assumingMemoryBound(to: UInt8.self), count: strlen(p)))
}

private func write(_ bytes: [UInt8]) {
    bytes.withUnsafeBufferPointer { _ = fwrite($0.baseAddress, 1, $0.count, stdout) }
}

private func errorLine(_ text: String) {
    fputs(text, stderr)
}

// Le texte propre d'un élément, avant son premier enfant (Element.text d'ElementTree) ; nil s'il n'en a pas.
private func ownText(_ e: XMLElement) -> String? {
    var out: String?
    for c in e.children ?? [] {
        if c.kind == .element { break }
        if c.kind == .text { out = (out ?? "") + (c.stringValue ?? "") }
    }
    return out
}

private func registerIDs(_ e: XMLElement, _ ids: inout [[UInt8]: XMLElement]) {
    if let id = e.attribute(forName: "id") { ids[str(id.stringValue)] = e }
    for c in e.children ?? [] where c.kind == .element {
        if let child = c as? XMLElement { registerIDs(child, &ids) }
    }
}

private func collectRows(_ e: XMLElement, _ rows: inout [XMLElement]) {
    if e.name == "row" { rows.append(e) }
    for c in e.children ?? [] where c.kind == .element {
        if let child = c as? XMLElement { collectRows(child, &rows) }
    }
}

// Les lignes d'une table exportée, les références (ref) remplacées par l'élément qu'elles désignent (id) ; rien en cas
// d'échec, avec le message.
private func rowsOf(_ path: String) -> (XMLDocument, [[XMLElement]])? {
    let doc: XMLDocument
    do {
        doc = try XMLDocument(contentsOf: URL(fileURLWithPath: path), options: [])
    } catch {
        errorLine("debordements: cannot read \(path): \((error as NSError).localizedDescription)\n")
        return nil
    }
    var rows: [XMLElement] = []
    if let root = doc.rootElement() { collectRows(root, &rows) }
    var ids: [[UInt8]: XMLElement] = [:]
    var out: [[XMLElement]] = []
    for row in rows {
        var values: [XMLElement] = []
        for c in row.children ?? [] {
            guard c.kind == .element, var el = c as? XMLElement else { continue }
            if let ref = el.attribute(forName: "ref") {
                guard let target = ids[str(ref.stringValue)] else {
                    errorLine("debordements: unknown ref \(String(decoding: str(ref.stringValue), as: UTF8.self)) in \(path)\n")
                    return nil
                }
                el = target
            } else {
                registerIDs(el, &ids)
            }
            values.append(el)
        }
        out.append(values)
    }
    return (doc, out)
}

// Le nombre de caractères (points de code) d'un texte UTF-8.
private func width(_ s: [UInt8]) -> Int {
    s.reduce(0) { $0 + ($1 & 0xc0 != 0x80 ? 1 : 0) }
}

@main
struct Debordements {
    static func main() {
        let args = CommandLine.arguments
        if args.count != 3 {
            errorLine("usage: debordements encoders.xml spills.xml\n")
            exit(2)
        }
        guard let (_, encoders) = rowsOf(args[1]), let (_, spills) = rowsOf(args[2]) else { exit(1) }
        var names: [[UInt8]: [UInt8]] = [:]
        for v in encoders where v.count > 12 {
            var name = ownText(v[8])
            if (name.map { ($0 as NSString).length } ?? 0) == 0 { name = v[8].attribute(forName: "fmt")?.stringValue }
            names[str(ownText(v[12]))] = name.map { str($0) } ?? Array("None".utf8)
        }
        // Les noyaux dans l'ordre de leur premier débordement, comme collections.Counter.
        var order: [[UInt8]] = []
        var count: [[UInt8]: Int] = [:]
        var size: [[UInt8]: [UInt8]] = [:]
        for v in spills where v.count > 3 {
            let keyText = ownText(v[2])
            let key = str(keyText)
            let name = names[key] ?? Array("encodeur ".utf8) + (keyText != nil ? key : Array("None".utf8))
            if count[name] == nil { order.append(name) }
            count[name, default: 0] += 1
            let digits = str(ownText(v[3])) + [0]
            size[name] = Array(String(digits.withUnsafeBufferPointer {
                strtoll(UnsafeRawPointer($0.baseAddress!).assumingMemoryBound(to: CChar.self), nil, 10)
            }).utf8)
        }
        if order.isEmpty { write(Array("aucun débordement\n".utf8)) }
        // Du plus touché au moins touché, les égaux dans l'ordre de leur premier débordement (tri stable).
        let sorted = order.enumerated().sorted { a, b in
            let (ca, cb) = (count[a.element]!, count[b.element]!)
            return ca != cb ? ca > cb : a.offset < b.offset
        }.map { $0.element }
        for name in sorted {
            var padded = name
            for _ in width(name)..<max(width(name), 32) { padded.append(0x20) }
            write(padded + Array(String(format: " %5d encodeurs, ", count[name]!).utf8) + size[name]! + Array(" octets\n".utf8))
        }
        exit(0)
    }
}
