// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.

/*
    Les règles de texte du résumé des longues discussions (voir summary.h), en Swift : le texte passe par
    NSString, qui compte en unités UTF-16 comme JavaScript, et les expressions par NSRegularExpression (ICU),
    avec les espaces de JavaScript (js_text.swift).  Chaque fonction suit sa jumelle de web/js/context.js
    ligne à ligne ; summary.cpp les donne au C++.
*/

import Foundation

/*
    distinctLines de web/js/context.js : les lignes d'un texte écrit par un modèle qui a bouclé.  Une ligne de
    24 unités ou plus, hors des blocs de code, qui revient trois fois ou plus ne garde que sa première place ;
    une suite de lignes vides n'en garde qu'une.  La casse est repliée et les suites d'espaces ramenées à un
    seul pour les comparer, comme la page le fait (keyOf).
*/
func distinctLines(_ text: NSString) -> NSString {
    let lines = JS.split(text, "\n")
    let keyOf = { (line: NSString) -> String in
        JS.replace(JS.trim(line), #"[WS]+"#, " ").lowercased as String
    }
    // Les lignes d'un bloc de code, balises comprises : elles ne sont jamais retirées.
    var fenced: [Bool] = []
    var inCode = false
    for line in lines {
        let fence = JS.matches(line, #"\A[WS]*(```|~~~)"#).count > 0
        fenced.append(inCode || fence)
        if fence { inCode = !inCode }
    }
    var times: [String: Int] = [:]
    for (i, line) in lines.enumerated() {
        let key = keyOf(line)
        if !fenced[i] && (key as NSString).length >= 24 { times[key] = (times[key] ?? 0) + 1 }
    }
    var seen = Set<String>()
    var out: [NSString] = []
    for (i, line) in lines.enumerated() {
        let key = keyOf(line)
        if !fenced[i] && (times[key] ?? 0) >= 3 {
            if seen.contains(key) { continue }
            seen.insert(key)
        } else if key.isEmpty && !fenced[i]
            && (out.isEmpty || JS.trim(out[out.count - 1]).length == 0) {
            continue
        }
        out.append(line)
    }
    return JS.trim((out as NSArray).componentsJoined(by: "\n") as NSString)
}

@_cdecl("gulliver_distinct_lines")
public func gulliverDistinctLines(_ text: UnsafePointer<CChar>?, _ size: Int, _ out: UnsafeMutablePointer<Int>)
    -> UnsafeMutablePointer<CChar>?
{
    autoreleasepool { JS.give(distinctLines(JS.ns(text, size)), out) }
}
