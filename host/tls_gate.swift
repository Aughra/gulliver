// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.

/*
    Le portier TLS du serveur local, par Network.framework (voir tls_gate.h), en Swift depuis Gulliver 7.43.0 (avant :
    tls_gate.mm, dont il suit chaque étape) : il termine le TLS avec l'identité du serveur et passe les octets en
    clair, dans les deux sens, au serveur de cpp-httplib qui écoute sur une prise Unix.  tls_gate.cpp garde la
    classe C++ et les dossiers privés des prises.
*/

import Foundation
import Network
import Security
import Synchronization

private let maxConnections = 128
/*
    Le délai d'une poignée de main TLS.  Le serveur n'écoute que le Mac lui-même, où une poignée de main prend une ou
    deux millisecondes.  Network.framework laisse attendre une connexion qui envoie autre chose que du TLS (une
    requête HTTP en clair, par exemple) au lieu de la refuser, comme le faisait Mbed TLS : c'est ce délai qui la
    ferme.  Un « framer » qui lirait le premier octet sous TLS a été essayé (2026-11-20) : Network ne tient pas compte
    de son refus pendant la poignée de main.
*/
private let handshakeSeconds = 10

private func connectUnix(_ path: String) -> Int32 {
    var a = sockaddr_un()
    let bytes = Array(path.utf8)
    if bytes.count >= MemoryLayout.size(ofValue: a.sun_path) { return -1 }
    let fd = socket(AF_UNIX, SOCK_STREAM, 0)
    if fd < 0 { return -1 }
    var one: Int32 = 1
    setsockopt(fd, SOL_SOCKET, SO_NOSIGPIPE, &one, socklen_t(MemoryLayout<Int32>.size))
    a.sun_family = sa_family_t(AF_UNIX)
    withUnsafeMutableBytes(of: &a.sun_path) { dst in
        dst.copyBytes(from: bytes)
        dst[bytes.count] = 0
    }
    let ok = withUnsafePointer(to: &a) {
        $0.withMemoryRebound(to: sockaddr.self, capacity: 1) { connect(fd, $0, socklen_t(MemoryLayout<sockaddr_un>.size)) }
    }
    if ok != 0 {
        close(fd)
        return -1
    }
    // Non bloquante : les lectures suivent une source de dispatch, les écritures attendent par poll().
    _ = fcntl(fd, F_SETFL, fcntl(fd, F_GETFL) | O_NONBLOCK)
    return fd
}

// Une connexion relayée : le TLS d'un côté (conn), la prise Unix du serveur de l'autre (fd).
private final class GateRelay: @unchecked Sendable {
    let conn: NWConnection
    let q = DispatchQueue(label: "gulliver.tls.connection")
    let wq = DispatchQueue(label: "gulliver.tls.write")
    let buffer = ReadBuffer(TLSRelay.chunk)
    var source: DispatchSourceRead?
    var fd: Int32 = -1
    var ready = false
    var closed = false
    var suspended = false

    init(_ conn: NWConnection) {
        self.conn = conn
    }
}

final class TLSGate: @unchecked Sendable {
    let identity: sec_identity_t?
    let q = DispatchQueue(label: "gulliver.tls.listener")
    var listener: NWListener?
    var backend = ""
    let count = Atomic<Int>(0)
    let lock = NSLock()
    private var open: [ObjectIdentifier: GateRelay] = [:]

    init(_ identity: sec_identity_t?) {
        self.identity = identity
    }

    private func close(_ r: GateRelay) {
        if r.closed { return }
        r.closed = true
        if let s = r.source {
            if r.suspended {
                r.suspended = false
                s.resume()
            }
            s.cancel()   // son gestionnaire d'annulation ferme fd
        } else if r.fd >= 0 {
            let fd = r.fd
            r.wq.async { Darwin.close(fd) }
        }
        r.conn.cancel()
        count.subtract(1, ordering: .relaxed)
        lock.withLock { _ = open.removeValue(forKey: ObjectIdentifier(r)) }
    }

    // Du client vers le serveur : une lecture TLS, son écriture dans fd, puis la suivante.
    private func upstream(_ r: GateRelay) {
        r.conn.receive(minimumIncompleteLength: 1, maximumLength: TLSRelay.chunk) { content, _, isComplete, error in
            if r.closed { return }
            let done = isComplete || error != nil
            if let content {
                r.wq.async {
                    let ok = TLSRelay.writeAll(r.fd, content)
                    r.q.async {
                        if r.closed { return }
                        if !ok {
                            self.close(r)
                            return
                        }
                        if done { shutdown(r.fd, SHUT_WR) } else { self.upstream(r) }
                    }
                }
                return
            }
            if done {
                r.wq.async { r.q.async { if !r.closed { shutdown(r.fd, SHUT_WR) } } }
                return
            }
            self.upstream(r)
        }
    }

    // Du serveur vers le client : une lecture de fd, son envoi TLS, puis la suivante.
    private func downstream(_ r: GateRelay) {
        let s = DispatchSource.makeReadSource(fileDescriptor: r.fd, queue: r.q)
        r.source = s
        let fd = r.fd
        let wq = r.wq
        // La prise se ferme sur la file des écritures, après celles qui attendent : fermée plus tôt, son numéro
        // pourrait être redonné à un autre fichier pendant qu'une écriture s'en sert.
        s.setCancelHandler { wq.async { Darwin.close(fd) } }
        s.setEventHandler {
            if r.closed { return }
            var n = 0
            if let data = r.buffer.read(r.fd, &n) {
                r.suspended = true
                s.suspend()
                r.conn.send(content: data, contentContext: .defaultMessage, isComplete: false,
                    completion: .contentProcessed { error in
                        if r.closed { return }
                        if error != nil {
                            self.close(r)
                            return
                        }
                        r.suspended = false
                        s.resume()
                    })
                return
            }
            if n < 0 && (errno == EAGAIN || errno == EINTR) { return }
            // Le serveur a fini (ou sa prise est fermée) : fin du flux TLS, puis fermeture.
            r.suspended = true
            s.suspend()
            r.conn.send(content: nil, contentContext: .finalMessage, isComplete: true,
                completion: .contentProcessed { _ in self.close(r) })
        }
        s.resume()
    }

    fileprivate func accept(_ c: NWConnection) {
        if count.load(ordering: .relaxed) >= maxConnections {
            c.cancel()
            return
        }
        count.add(1, ordering: .relaxed)
        let r = GateRelay(c)
        lock.withLock { open[ObjectIdentifier(r)] = r }
        let path = backend
        c.stateUpdateHandler = { state in
            if r.closed { return }
            switch state {
            case .ready:
                r.ready = true
                r.fd = connectUnix(path)
                if r.fd < 0 {
                    self.close(r)
                    return
                }
                self.downstream(r)
                self.upstream(r)
            case .failed, .cancelled:
                self.close(r)
            default:
                break
            }
        }
        // Une poignée de main qui n'aboutit pas libère sa place.
        r.q.asyncAfter(deadline: .now() + .seconds(handshakeSeconds)) {
            if !r.ready && !r.closed { self.close(r) }
        }
        c.start(queue: r.q)
    }

    /*
        L'écoute sur host:port : 1 prête, -1 sans identité, -2 l'écouteur ne peut pas être créé, 0 échec avec le code
        d'erreur dans code (le port pris, par exemple).
    */
    fileprivate func listen(_ host: String, _ port: Int, _ backendPath: String, _ code: inout Int) -> Int {
        guard let identity else { return -1 }
        backend = backendPath
        let tls = NWProtocolTLS.Options()
        let options = tls.securityProtocolOptions
        sec_protocol_options_set_local_identity(options, identity)
        sec_protocol_options_set_min_tls_protocol_version(options, .TLSv12)
        sec_protocol_options_add_tls_application_protocol(options, "http/1.1")
        let params = NWParameters(tls: tls, tcp: NWProtocolTCP.Options())
        guard let p = UInt16(exactly: port).flatMap({ NWEndpoint.Port(rawValue: $0) }) else { return -2 }
        params.requiredLocalEndpoint = NWEndpoint.hostPort(host: NWEndpoint.Host(host), port: p)
        guard let listener = try? NWListener(using: params) else { return -2 }
        listener.newConnectionHandler = { c in self.accept(c) }
        let settled = DispatchSemaphore(value: 0)
        let outcome = Mutex<(state: Int, code: Int)>((0, 0))   // 1 : prêt ; -1 : échec
        listener.stateUpdateHandler = { state in
            let changed: Bool = outcome.withLock { o in
                if o.state != 0 { return false }
                switch state {
                case .ready:
                    o.state = 1
                case .failed(let e), .waiting(let e):
                    o.state = -1
                    o.code = errorCode(e)
                default:
                    return false
                }
                return true
            }
            if changed { settled.signal() }
        }
        listener.start(queue: q)
        let result = settled.wait(timeout: .now() + .seconds(10))
        let (state, failure) = outcome.withLock { ($0.state, $0.code) }
        if result == .timedOut || state != 1 {
            listener.cancel()
            code = failure
            return 0
        }
        self.listener = listener
        return 1
    }

    fileprivate func stop() {
        if let l = listener {
            l.cancel()
            listener = nil
        }
        let relays = lock.withLock { Array(open.values) }
        for r in relays {
            r.q.sync { self.close(r) }
        }
    }
}

// Le code d'une erreur de Network, comme nw_error_get_error_code.
func errorCode(_ e: NWError) -> Int {
    switch e {
    case .posix(let c): return Int(c.rawValue)
    case .dns(let c): return Int(c)
    case .tls(let c): return Int(c)
    default: return 0
    }
}

@_cdecl("gulliver_gate_create")
public func gulliverGateCreate(_ identity: UnsafeRawPointer?, _ chain: UnsafeRawPointer?) -> UnsafeMutableRawPointer {
    var id: sec_identity_t?
    if let identity {
        let secIdentity = Unmanaged<SecIdentity>.fromOpaque(identity).takeUnretainedValue()
        if let chain {
            id = sec_identity_create_with_certificates(secIdentity,
                Unmanaged<CFArray>.fromOpaque(chain).takeUnretainedValue())
        } else {
            id = sec_identity_create(secIdentity)
        }
    }
    return Unmanaged.passRetained(TLSGate(id)).toOpaque()
}

@_cdecl("gulliver_gate_listen")
public func gulliverGateListen(_ gate: UnsafeMutableRawPointer, _ host: UnsafePointer<CChar>?, _ port: Int,
    _ backend: UnsafePointer<CChar>?, _ code: UnsafeMutablePointer<Int>) -> Int
{
    let g = Unmanaged<TLSGate>.fromOpaque(gate).takeUnretainedValue()
    var c = 0
    let r = g.listen(TLSRelay.text(host), port, TLSRelay.text(backend), &c)
    code.pointee = c
    return r
}

@_cdecl("gulliver_gate_stop")
public func gulliverGateStop(_ gate: UnsafeMutableRawPointer) {
    Unmanaged<TLSGate>.fromOpaque(gate).takeUnretainedValue().stop()
}

@_cdecl("gulliver_gate_release")
public func gulliverGateRelease(_ gate: UnsafeMutableRawPointer) {
    Unmanaged<TLSGate>.fromOpaque(gate).release()
}
