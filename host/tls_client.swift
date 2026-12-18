// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.

/*
    Le pont TLS des connexions sortantes, par Network.framework (voir tls_client.h), en Swift depuis Gulliver 7.43.0
    (avant : tls_client.mm, dont il suit chaque étape).  Le client de cpp-httplib parle HTTP en clair à une prise Unix
    privée ; pour chacune de ses connexions, le pont lit l'en-tête de la requête, y remet le nom du serveur, puis
    ouvre une connexion TLS vers lui (à l'adresse épinglée quand elle est donnée, à travers le mandataire quand il y
    en a un) et relaie les octets dans les deux sens.  Le certificat est vérifié par le nom du serveur, contre les
    autorités de macOS ou contre celles d'un fichier seules ; la cause d'un échec est retenue pour tls_error().
    tls_client.cpp garde le client C++, la prise d'écoute, la lecture des autorités et le registre des ponts.
*/

import Foundation
import Network
import Security
import Synchronization

private let maxHeaderBytes = 64 * 1024

// Les causes d'un échec, dans l'ordre de l'énumération failure de tls_client.cpp.
private enum Failure: Int {
    case none = 0, connection, handshake, certificate, hostname
}

/*
    La requête avec value dans sa ligne Host (remplacée, ou ajoutée après la ligne de requête), comme with_host de
    l'ancienne version : octet pour octet, le nom de l'en-tête comparé sans casse ASCII.
*/
private func withHost(_ head: [UInt8], _ value: String) -> [UInt8] {
    let crlf: [UInt8] = [13, 10]
    func find(_ from: Int) -> Int? {
        var i = from
        while i + 1 < head.count {
            if head[i] == 13 && head[i + 1] == 10 { return i }
            i += 1
        }
        return nil
    }
    guard let first = find(0) else { return head }
    var out = Array(head[0..<(first + 2)])
    let hostLine = Array("Host: \(value)\r\n".utf8)
    var done = false
    var at = first + 2
    while at < head.count {
        let eol = find(at)
        let stop = eol.map { $0 + 2 } ?? head.count
        let line = head[at..<stop]
        let named = line.count > 5 && zip(line.prefix(5), Array("host:".utf8)).allSatisfy { a, b in
            (a >= 65 && a <= 90 ? a + 32 : a) == b
        }
        if !done && named {
            out += hostLine
            done = true
        } else if !done && Array(line) == crlf {
            out += hostLine + crlf
            done = true
        } else {
            out += line
        }
        at = stop
    }
    return out
}

// Une connexion du client relayée : la prise Unix (fd) d'un côté, la connexion TLS de l'autre.
private final class BridgeLink: @unchecked Sendable {
    var conn: NWConnection?
    let q = DispatchQueue(label: "gulliver.tls.client")
    let wq = DispatchQueue(label: "gulliver.tls.client.write")
    let buffer = ReadBuffer(TLSRelay.chunk)
    var source: DispatchSourceRead?
    let fd: Int32
    var head = Data()            // l'en-tête de la requête, lu avant d'ouvrir la connexion
    var closed = false
    var suspended = false
    var handedOff = false        // l'en-tête lu, la prise passe à upstream() : la source de l'en-tête ne la ferme plus

    init(_ fd: Int32) {
        self.fd = fd
    }
}

final class TLSBridge: @unchecked Sendable {
    let host: String
    let port: Int
    let address: String
    let anchors: [SecCertificate]?
    let proxyHost: String
    let proxyPort: Int
    let proxyUser: String
    let proxyPassword: String
    let connectSeconds: Int
    let listenFD: Int32
    let q = DispatchQueue(label: "gulliver.tls.client.accept")
    var acceptSource: DispatchSourceRead?
    // La cause du dernier échec, que les vérifications des certificats retiennent.
    let last = Atomic<Int>(Failure.none.rawValue)
    let lock = NSLock()
    private var open: [ObjectIdentifier: BridgeLink] = [:]

    init(host: String, port: Int, address: String, anchors: [SecCertificate]?, proxyHost: String, proxyPort: Int,
        proxyUser: String, proxyPassword: String, connectSeconds: Int, listenFD: Int32)
    {
        self.host = host
        self.port = port
        self.address = address
        self.anchors = anchors
        self.proxyHost = proxyHost
        self.proxyPort = proxyPort
        self.proxyUser = proxyUser
        self.proxyPassword = proxyPassword
        self.connectSeconds = connectSeconds
        self.listenFD = listenFD
    }

    func shut() {
        if let s = acceptSource {
            s.cancel()
            acceptSource = nil
            q.sync {}   // un acceptOne() en cours se termine avant la suite
        }
        let links = lock.withLock { Array(open.values) }
        for l in links {
            l.q.sync { self.close(l) }
        }
    }

    private func close(_ l: BridgeLink) {
        if l.closed { return }
        l.closed = true
        if let s = l.source {
            if l.suspended {
                l.suspended = false
                s.resume()
            }
            s.cancel()
        } else if l.fd >= 0 {
            let fd = l.fd
            l.wq.async { Darwin.close(fd) }
        }
        l.conn?.cancel()
        lock.withLock { _ = open.removeValue(forKey: ObjectIdentifier(l)) }
    }

    private func parameters() -> NWParameters {
        let tls = NWProtocolTLS.Options()
        let options = tls.securityProtocolOptions
        sec_protocol_options_set_tls_server_name(options, host)
        sec_protocol_options_set_min_tls_protocol_version(options, .TLSv12)
        sec_protocol_options_add_tls_application_protocol(options, "http/1.1")
        // La vérification du certificat : par le nom du serveur, contre les autorités de macOS ou celles du fichier
        // donné seules ; la cause d'un refus est retenue pour le message.
        let name = host
        let pinned = anchors
        sec_protocol_options_set_verify_block(options, { _, trustRef, complete in
            let trust = sec_trust_copy_ref(trustRef).takeRetainedValue()
            SecTrustSetPolicies(trust, SecPolicyCreateSSL(true, name as CFString))
            if let pinned {
                SecTrustSetAnchorCertificates(trust, pinned as CFArray)
                SecTrustSetAnchorCertificatesOnly(trust, true)
            }
            var error: CFError?
            let ok = SecTrustEvaluateWithError(trust, &error)
            if !ok {
                let code = error.map { CFErrorGetCode($0) } ?? 0
                self.last.store(code == Int(errSecHostNameMismatch) ? Failure.hostname.rawValue
                    : Failure.certificate.rawValue, ordering: .relaxed)
            }
            complete(ok)
        }, q)
        let tcp = NWProtocolTCP.Options()
        tcp.connectionTimeout = connectSeconds
        let params = NWParameters(tls: tls, tcp: tcp)
        if !proxyHost.isEmpty, let p = UInt16(exactly: proxyPort).flatMap({ NWEndpoint.Port(rawValue: $0) }) {
            let config = ProxyConfiguration(httpCONNECTProxy: .hostPort(host: NWEndpoint.Host(proxyHost), port: p),
                tlsOptions: nil)
            if !proxyUser.isEmpty { config.applyCredential(username: proxyUser, password: proxyPassword) }
            let privacy = NWParameters.PrivacyContext(description: "gulliver-proxy")
            privacy.proxyConfigurations = [config]
            params.setPrivacyContext(privacy)
        }
        return params
    }

    // Du client vers le serveur : la suite de la requête (son corps), après son en-tête.
    private func upstream(_ l: BridgeLink) {
        let s = DispatchSource.makeReadSource(fileDescriptor: l.fd, queue: l.q)
        l.source = s
        let fd = l.fd
        let wq = l.wq
        s.setCancelHandler { wq.async { Darwin.close(fd) } }
        s.setEventHandler {
            if l.closed { return }
            var n = 0
            if let data = l.buffer.read(l.fd, &n) {
                l.suspended = true
                s.suspend()
                l.conn?.send(content: data, contentContext: .defaultMessage, isComplete: false,
                    completion: .contentProcessed { error in
                        if l.closed { return }
                        if error != nil {
                            self.close(l)
                            return
                        }
                        l.suspended = false
                        s.resume()
                    })
                return
            }
            if n < 0 && (errno == EAGAIN || errno == EINTR) { return }
            // Le client a fini d'écrire : fin du flux vers le serveur, la réponse continue d'arriver.
            l.suspended = true
            s.suspend()
            l.conn?.send(content: nil, contentContext: .finalMessage, isComplete: true,
                completion: .contentProcessed { _ in })
        }
        s.resume()
    }

    // Du serveur vers le client : une lecture TLS, son écriture dans fd, puis la suivante.
    private func downstream(_ l: BridgeLink) {
        l.conn?.receive(minimumIncompleteLength: 1, maximumLength: TLSRelay.chunk) { content, _, isComplete, error in
            if l.closed { return }
            let done = isComplete || error != nil
            if let content {
                l.wq.async {
                    let ok = TLSRelay.writeAll(l.fd, content)
                    l.q.async {
                        if l.closed { return }
                        if !ok || done { self.close(l) } else { self.downstream(l) }
                    }
                }
                return
            }
            if done {
                l.wq.async { l.q.async { self.close(l) } }
                return
            }
            self.downstream(l)
        }
    }

    // La connexion TLS vers le serveur, une fois l'en-tête de la requête lu.
    private func connect(_ l: BridgeLink) {
        let target = address.isEmpty ? host : address
        guard let p = UInt16(exactly: port).flatMap({ NWEndpoint.Port(rawValue: $0) }) else {
            last.store(Failure.connection.rawValue, ordering: .relaxed)
            close(l)
            return
        }
        let conn = NWConnection(to: .hostPort(host: NWEndpoint.Host(target), port: p), using: parameters())
        l.conn = conn
        last.store(Failure.none.rawValue, ordering: .relaxed)
        conn.stateUpdateHandler = { state in
            if l.closed { return }
            switch state {
            case .ready:
                conn.send(content: l.head, contentContext: .defaultMessage, isComplete: false,
                    completion: .contentProcessed { e in
                        if e != nil && !l.closed { self.close(l) }
                    })
                self.upstream(l)
                self.downstream(l)
            case .failed(let error), .waiting(let error):
                // Une cause déjà retenue par la vérification du certificat reste la bonne.
                if self.last.load(ordering: .relaxed) == Failure.none.rawValue {
                    var tlsLevel = false
                    if case .tls = error { tlsLevel = true }
                    self.last.store(tlsLevel ? Failure.handshake.rawValue : Failure.connection.rawValue,
                        ordering: .relaxed)
                }
                self.close(l)
            case .cancelled:
                self.close(l)
            default:
                break
            }
        }
        conn.start(queue: l.q)
    }

    // Lit l'en-tête de la requête du client, le corrige, puis ouvre la connexion.
    private func readHead(_ l: BridgeLink) {
        let s = DispatchSource.makeReadSource(fileDescriptor: l.fd, queue: l.q)
        l.source = s
        let fd = l.fd
        let wq = l.wq
        /* Fermée pendant la lecture de l'en-tête, la prise se ferme avec la source ; passée à la suite du relais, elle
           reste ouverte.  Un drapeau, et non un autre gestionnaire posé au moment de l'annulation : celui qui était
           posé s'exécuterait quand même. */
        s.setCancelHandler {
            if !l.handedOff { wq.async { Darwin.close(fd) } }
        }
        let headSize = 4096
        let chunk = ReadBuffer(headSize)
        s.setEventHandler {
            if l.closed { return }
            var n = 0
            let data = chunk.read(l.fd, &n)
            if n < 0 && (errno == EAGAIN || errno == EINTR) { return }
            guard let data else {
                self.close(l)
                return
            }
            l.head.append(data)
            guard let end = l.head.firstRange(of: Data([13, 10, 13, 10]))?.lowerBound else {
                if l.head.count > maxHeaderBytes { self.close(l) }
                return
            }
            // L'en-tête complet : la source de lecture s'arrête, la suite passera par upstream().
            l.handedOff = true
            s.cancel()
            l.source = nil
            let defaultPort = self.port == 443 ? "" : ":\(self.port)"
            let written = self.host.contains(":") ? "[\(self.host)]" : self.host
            let headEnd = l.head.startIndex + (end - l.head.startIndex) + 4
            let fixed = withHost(Array(l.head[l.head.startIndex..<headEnd]), written + defaultPort)
            l.head = Data(fixed) + l.head[headEnd...]
            self.connect(l)
        }
        s.resume()
    }

    private func acceptOne() {
        let fd = Darwin.accept(listenFD, nil, nil)
        if fd < 0 { return }
        var one: Int32 = 1
        setsockopt(fd, SOL_SOCKET, SO_NOSIGPIPE, &one, socklen_t(MemoryLayout<Int32>.size))
        _ = fcntl(fd, F_SETFL, fcntl(fd, F_GETFL) | O_NONBLOCK)
        let l = BridgeLink(fd)
        lock.withLock { open[ObjectIdentifier(l)] = l }
        l.q.async { self.readHead(l) }
    }

    func start() {
        let s = DispatchSource.makeReadSource(fileDescriptor: listenFD, queue: q)
        let lfd = listenFD
        s.setEventHandler { self.acceptOne() }
        s.setCancelHandler { Darwin.close(lfd) }
        acceptSource = s
        s.resume()
    }
}

/*
    Le pont d'un client sortant, qui accepte sur la prise listenFD (créée et liée par tls_client.cpp, fermée par le
    pont) ; anchors : les certificats DER à approuver seuls (liste de JS.giveList), ou rien pour ceux de macOS.
*/
@_cdecl("gulliver_bridge_create")
public func gulliverBridgeCreate(_ listenFD: Int32, _ host: UnsafePointer<CChar>?, _ port: Int,
    _ address: UnsafePointer<CChar>?, _ anchors: UnsafePointer<CChar>?, _ anchorsSize: Int,
    _ proxyHost: UnsafePointer<CChar>?, _ proxyPort: Int, _ proxyUser: UnsafePointer<CChar>?,
    _ proxyPassword: UnsafePointer<CChar>?, _ connectSeconds: Int) -> UnsafeMutableRawPointer
{
    var pinned: [SecCertificate]?
    if let anchors, anchorsSize > 0 {
        var list: [SecCertificate] = []
        var at = 0
        let raw = UnsafeRawPointer(anchors)
        while at + 8 <= anchorsSize {
            var n: UInt64 = 0
            for k in (0..<8).reversed() { n = (n << 8) | UInt64(raw.load(fromByteOffset: at + k, as: UInt8.self)) }
            at += 8
            if n > UInt64(anchorsSize - at) { break }
            let der = Data(bytes: raw + at, count: Int(n)) as CFData
            if let cert = SecCertificateCreateWithData(nil, der) { list.append(cert) }
            at += Int(n)
        }
        if !list.isEmpty { pinned = list }
    }
    let bridge = TLSBridge(host: TLSRelay.text(host), port: port, address: TLSRelay.text(address), anchors: pinned,
        proxyHost: TLSRelay.text(proxyHost), proxyPort: proxyPort, proxyUser: TLSRelay.text(proxyUser),
        proxyPassword: TLSRelay.text(proxyPassword), connectSeconds: connectSeconds, listenFD: listenFD)
    bridge.start()
    return Unmanaged.passRetained(bridge).toOpaque()
}

// La cause du dernier échec : 0 aucune, 1 connexion, 2 poignée de main, 3 certificat, 4 nom du serveur.
@_cdecl("gulliver_bridge_failure")
public func gulliverBridgeFailure(_ bridge: UnsafeMutableRawPointer) -> Int {
    Unmanaged<TLSBridge>.fromOpaque(bridge).takeUnretainedValue().last.load(ordering: .relaxed)
}

@_cdecl("gulliver_bridge_shut")
public func gulliverBridgeShut(_ bridge: UnsafeMutableRawPointer) {
    Unmanaged<TLSBridge>.fromOpaque(bridge).takeUnretainedValue().shut()
}

@_cdecl("gulliver_bridge_release")
public func gulliverBridgeRelease(_ bridge: UnsafeMutableRawPointer) {
    Unmanaged<TLSBridge>.fromOpaque(bridge).release()
}
