// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.

/*
    Ce que partagent les deux ponts TLS de Gulliver (tls_gate.swift, le portier du serveur ; tls_client.swift, les
    connexions sortantes), en Swift depuis Gulliver 7.43.0 (avant : tls_gate.mm et tls_client.mm) : l'écriture
    complète dans une prise non bloquante, et un tampon de lecture par connexion.

    Une connexion relayée a deux files : q, où tournent les rappels de Network et la lecture de la prise, et wq,
    où se font les écritures dans la prise, pour qu'une écriture qui attend ne bloque pas la lecture de l'autre sens.
    Ses champs ne sont lus et écrits que sur q (d'où @unchecked Sendable).
*/

import Foundation

enum TLSRelay {
    static let chunk = 64 * 1024

    // Écrit tout data dans fd, en attendant qu'il accepte la suite ; false quand fd est fermé.
    static func writeAll(_ fd: Int32, _ data: Data) -> Bool {
        data.withUnsafeBytes { raw -> Bool in
            guard var p = raw.baseAddress else { return true }
            var size = raw.count
            while size > 0 {
                let n = write(fd, p, size)
                if n > 0 {
                    p += n
                    size -= n
                    continue
                }
                if n < 0 && (errno == EAGAIN || errno == EINTR) {
                    var w = pollfd(fd: fd, events: Int16(POLLOUT), revents: 0)
                    _ = poll(&w, 1, 1000)
                    continue
                }
                return false
            }
            return true
        }
    }

    // Le texte C donné par le C++, en String.
    static func text(_ p: UnsafePointer<CChar>?) -> String {
        p.map { String(cString: $0) } ?? ""
    }
}

// Un tampon de lecture d'une connexion, lu sur sa file q seulement.
final class ReadBuffer: @unchecked Sendable {
    let size: Int
    let bytes: UnsafeMutableRawPointer

    init(_ size: Int) {
        self.size = size
        bytes = UnsafeMutableRawPointer.allocate(byteCount: size, alignment: 16)
    }

    deinit {
        bytes.deallocate()
    }

    // Une lecture de fd : les octets lus, ou nil avec n (0 à la fin, -1 et errno en cas d'erreur).
    func read(_ fd: Int32, _ n: inout Int) -> Data? {
        n = Darwin.read(fd, bytes, size)
        return n > 0 ? Data(bytes: bytes, count: n) : nil
    }
}
