// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.

/*
    Le GPU du Mac via Metal (voir metal_device.h), en Swift depuis Gulliver 7.45.0 (avant : metal_device.mm) : le
    périphérique, la file, les noyaux compilés à l'ouverture, les tampons, et les gestes d'un encodeur (choisir un
    noyau, poser un tampon ou des octets, lancer une grille), les produits de Metal Performance Shaders, l'envoi des
    commandes et le relevé par noyau (GULLIVER_GPU_PROFILE).  metal_device.cpp garde toute la logique : quel noyau,
    quels arguments, quelle grille ; il appelle ces gestes par leurs fonctions C, un à un, comme l'Objective-C++
    appelait Metal.

    Les objets passent au C++ comme pointeurs opaques retenus (Unmanaged) : le C++ les rend par les fonctions
    *_release.  Un tampon est enveloppé dans une classe (MetalBuffer) pour qu'aucune conversion dynamique ne coûte à
    chaque pose.
*/

import Foundation
import Metal
import MetalPerformanceShaders

final class MetalGPU {
    let device: MTLDevice
    let queue: MTLCommandQueue
    var pipelines: [MTLComputePipelineState] = []
    var nax: [MTLComputePipelineState] = []
    var naxNote = ""

    init(_ device: MTLDevice, _ queue: MTLCommandQueue) {
        self.device = device
        self.queue = queue
    }
}

final class MetalBuffer {
    let buffer: MTLBuffer

    init(_ buffer: MTLBuffer) {
        self.buffer = buffer
    }
}

/*
    GULLIVER_GPU_PROFILE : pour les mesures du chantier Vitesse, chaque noyau dans un encodeur à lui, horodaté par le
    GPU au début et à la fin (compteurs aux limites de passe) ; finish() additionne le temps par noyau et en donne le
    tableau toutes les N passes (la valeur de la variable, 64 si elle n'en est pas une), dans la sortie d'erreur.  Les
    encodeurs séparés ralentissent un peu le tout : la répartition compte, pas le total.
*/
private let profiling = ProcessInfo.processInfo.environment["GULLIVER_GPU_PROFILE"] != nil
private let profilePeriod: Int = {
    let v = Int(atoi(ProcessInfo.processInfo.environment["GULLIVER_GPU_PROFILE"] ?? "0"))
    return v > 0 ? v : 64
}()
// Le relevé accumulé d'une passe à l'autre ; le relevé ne sert qu'aux mesures, d'un seul fil.
nonisolated(unsafe) private var profileTotal: [String: (time: Double, count: Int)] = [:]
nonisolated(unsafe) private var profilePasses = 0
nonisolated(unsafe) private var profileToldEmpty = false

final class MetalCommands {
    let gpu: MetalGPU
    var buffer: MTLCommandBuffer
    var encoder: MTLComputeCommandEncoder?
    // Les tampons déjà envoyés par flush(), dans l'ordre.
    var sent: [MTLCommandBuffer] = []
    var samples: MTLCounterSampleBuffer?
    var sampled: [String] = []

    init(_ gpu: MetalGPU) {
        self.gpu = gpu
        buffer = gpu.queue.makeCommandBuffer()!
        encoder = buffer.makeComputeCommandEncoder()
    }

    func close() {
        encoder?.endEncoding()
        encoder = nil
    }

    func profiledEncoder(_ name: String) {
        close()
        if samples == nil {
            for set in gpu.device.counterSets ?? [] where set.name == MTLCommonCounterSet.timestamp.rawValue {
                let d = MTLCounterSampleBufferDescriptor()
                d.counterSet = set
                d.storageMode = .shared
                d.sampleCount = 2048
                do {
                    samples = try gpu.device.makeCounterSampleBuffer(descriptor: d)
                } catch {
                    fputs("gpu profile: \((error as NSError).localizedDescription)\n", stderr)
                }
            }
        }
        guard let samples, sampled.count < 1024 else {
            encoder = buffer.makeComputeCommandEncoder()
            return
        }
        let d = MTLComputePassDescriptor()
        d.sampleBufferAttachments[0].sampleBuffer = samples
        d.sampleBufferAttachments[0].startOfEncoderSampleIndex = 2 * sampled.count
        d.sampleBufferAttachments[0].endOfEncoderSampleIndex = 2 * sampled.count + 1
        encoder = buffer.makeComputeCommandEncoder(descriptor: d)
        encoder?.label = name
        sampled.append(name)
    }

    func reportProfile() {
        guard let samples, !sampled.isEmpty else {
            if !profileToldEmpty {
                fputs("gpu profile: no samples (\(samples != nil ? "nothing sampled" : "no sample buffer"))\n", stderr)
            }
            profileToldEmpty = true
            return
        }
        guard let data = try? samples.resolveCounterRange(0..<(2 * sampled.count)) else {
            fputs("gpu profile: the samples do not resolve\n", stderr)
            return
        }
        data.withUnsafeBytes { raw in
            let t = raw.bindMemory(to: MTLCounterResultTimestamp.self)
            for (i, name) in sampled.enumerated() {
                let a = t[2 * i].timestamp, b = t[2 * i + 1].timestamp
                if a == MTLCounterErrorValue || b == MTLCounterErrorValue || b < a { continue }
                var e = profileTotal[name] ?? (0, 0)
                e.time += Double(b - a)
                e.count += 1
                profileTotal[name] = e
            }
        }
        sampled.removeAll()
        profilePasses += 1
        if profilePasses < profilePeriod { return }
        var rows: [(Double, String)] = []
        var sum = 0.0
        for (name, e) in profileTotal {
            rows.append((e.time, name + " x" + String(e.count / profilePasses)))
            sum += e.time
        }
        rows.sort { $0 > $1 }
        fputs("gpu profile over \(profilePasses) passes (timestamp units per pass, share):\n", stderr)
        for (time, label) in rows {
            let padded = label + String(repeating: " ", count: max(0, 34 - label.utf8.count))
            fputs(String(format: "  %@ %10.0f  %5.1f %%\n", padded, time / Double(profilePasses), 100.0 * time / sum),
                stderr)
        }
        profileTotal.removeAll()
        profilePasses = 0
    }
}

@inline(__always) private func gpu(_ p: UnsafeMutableRawPointer) -> MetalGPU {
    Unmanaged<MetalGPU>.fromOpaque(p).takeUnretainedValue()
}

@inline(__always) private func commands(_ p: UnsafeMutableRawPointer) -> MetalCommands {
    Unmanaged<MetalCommands>.fromOpaque(p).takeUnretainedValue()
}

@inline(__always) private func buffer(_ p: UnsafeMutableRawPointer) -> MTLBuffer {
    Unmanaged<MetalBuffer>.fromOpaque(p).takeUnretainedValue().buffer
}

// Un texte rendu au C++ : un tampon de malloc et sa longueur (le moteur a sa propre bibliothèque Swift, sans js_text).
private func text(_ s: String, _ size: UnsafeMutablePointer<Int>) -> UnsafeMutablePointer<CChar>? {
    let bytes = Array(s.utf8)
    guard let p = malloc(max(bytes.count, 1))?.assumingMemoryBound(to: CChar.self) else {
        size.pointee = 0
        return nil
    }
    bytes.withUnsafeBytes { if let base = $0.baseAddress { memcpy(p, base, bytes.count) } }
    size.pointee = bytes.count
    return p
}

/*
    Ouvre le GPU : la file, la bibliothèque des noyaux (source), un pipeline par nom de names, et, quand le GPU a des
    accélérateurs neuronaux (M5 : génération 17 de l'architecture, 18 pour les puces « p », la règle de MLX ; macOS
    26.2 ou plus), ceux de naxSource, en Metal 4.  Rien, avec la raison dans why, quand le GPU ou un noyau manque ;
    note dit ce qu'il en est des accélérateurs.
*/
@_cdecl("gulliver_mtl_open")
public func gulliverMtlOpen(_ source: UnsafePointer<CChar>, _ naxSource: UnsafePointer<CChar>,
    _ names: UnsafePointer<UnsafePointer<CChar>?>, _ count: Int, _ naxNames: UnsafePointer<UnsafePointer<CChar>?>,
    _ naxCount: Int, _ why: UnsafeMutablePointer<UnsafeMutablePointer<CChar>?>, _ whySize: UnsafeMutablePointer<Int>)
    -> UnsafeMutableRawPointer?
{
    autoreleasepool {
        why.pointee = nil
        whySize.pointee = 0
        guard let device = MTLCreateSystemDefaultDevice(), let queue = device.makeCommandQueue() else {
            why.pointee = text("no GPU that Metal reaches", whySize)
            return nil
        }
        let g = MetalGPU(device, queue)
        let library: MTLLibrary
        do {
            library = try device.makeLibrary(source: String(cString: source), options: MTLCompileOptions())
        } catch {
            why.pointee = text("the Metal kernels do not compile: \((error as NSError).localizedDescription)", whySize)
            return nil
        }
        for i in 0..<count {
            let k = String(cString: names[i]!)
            do {
                guard let f = library.makeFunction(name: k) else { throw CocoaError(.featureUnsupported) }
                g.pipelines.append(try device.makeComputePipelineState(function: f))
            } catch {
                let detail = library.makeFunction(name: k) == nil ? "" : ": \((error as NSError).localizedDescription)"
                why.pointee = text("the Metal kernel \(k) cannot be prepared\(detail)", whySize)
                return nil
            }
        }
        if ProcessInfo.processInfo.environment["GULLIVER_NO_NAX"] != nil {
            g.naxNote = "neural accelerators off (GULLIVER_NO_NAX)"
        } else if #available(macOS 26.2, *) {
            let arch = device.architecture.name   // « applegpu_g17s »
            var gen = 0
            if let r = arch.range(of: "_g") { gen = Int(atoi(String(arch[r.upperBound...]))) }
            let pChip = arch.last == "p"
            if gen < (pChip ? 18 : 17) {
                g.naxNote = "no neural accelerators (\(arch))"
            } else {
                let options = MTLCompileOptions()
                options.languageVersion = .version4_0
                do {
                    let lib = try device.makeLibrary(source: String(cString: naxSource), options: options)
                    var p: [MTLComputePipelineState] = []
                    var missing: String?
                    for i in 0..<naxCount {
                        let k = String(cString: naxNames[i]!)
                        guard let f = lib.makeFunction(name: k), let s = try? device.makeComputePipelineState(function: f)
                        else {
                            missing = k
                            break
                        }
                        p.append(s)
                    }
                    if let missing {
                        g.naxNote = "the kernel \(missing) cannot be prepared"
                    } else {
                        g.nax = p
                        g.naxNote = "neural accelerators (\(arch))"
                    }
                } catch {
                    g.naxNote = "neural accelerator kernels do not compile: \((error as NSError).localizedDescription)"
                }
            }
        } else {
            g.naxNote = "no neural accelerators (macOS before 26.2)"
        }
        return Unmanaged.passRetained(g).toOpaque()
    }
}

@_cdecl("gulliver_mtl_release")
public func gulliverMtlRelease(_ g: UnsafeMutableRawPointer) {
    Unmanaged<MetalGPU>.fromOpaque(g).release()
}

// Le nom du GPU (0), la note des accélérateurs (1).
@_cdecl("gulliver_mtl_text")
public func gulliverMtlText(_ g: UnsafeMutableRawPointer, _ which: Int, _ size: UnsafeMutablePointer<Int>)
    -> UnsafeMutablePointer<CChar>?
{
    text(which == 0 ? gpu(g).device.name : gpu(g).naxNote, size)
}

// La plus grande longueur d'un tampon (0), la mémoire de travail conseillée (1), les noyaux (2), ceux des
// accélérateurs (3).
@_cdecl("gulliver_mtl_number")
public func gulliverMtlNumber(_ g: UnsafeMutableRawPointer, _ which: Int) -> UInt64 {
    let d = gpu(g)
    switch which {
    case 0: return UInt64(d.device.maxBufferLength)
    case 1: return d.device.recommendedMaxWorkingSetSize
    case 2: return UInt64(d.pipelines.count)
    default: return UInt64(d.nax.count)
    }
}

// Un tampon partagé de bytes octets ; contents reçoit son adresse.
/*
    Pourquoi ces fonctions enferment leur corps dans un autoreleasepool.

    Metal et MPS sont de l'Objective-C : leurs fabriques rendent un objet *autoreleased*, c'est-à-dire relâché non
    pas tout de suite, mais au prochain vidage du pool d'autorelease du fil.  Une application à boucle
    d'événements en vide un à chaque tour ; un programme qui part d'un main() C++ n'en ouvre jamais, et les objets
    s'y empilent jusqu'à la fin.  C'est une corbeille qu'on ne vient jamais vider : l'entraîneur de l'atelier y
    perdait 161 Mo par pas, et trois entraînements complets sont morts tués par le noyau vers le pas 550 (mesuré
    le 2026-12-08).  Le moteur passe par le même code et fuyait de même.

    Seules les fonctions qui *fabriquent* un objet en portent un.  gulliverMtlBind, gulliverMtlArgs et
    gulliverMtlGroups n'appellent que des méthodes d'un encodeur déjà ouvert, ne fabriquent rien, et sont les plus
    appelées de tout le moteur : un pool leur coûterait pour rien.

    Vider le pool ne détruit pas ce qu'on garde : un objet rangé dans une propriété Swift est retenu par ARC en
    plus du pool, et le vidage ne fait tomber que la référence du pool.  autoreleasepool rend la valeur de son
    corps, que Swift retient avant le vidage.
*/
@_cdecl("gulliver_mtl_allocate")
public func gulliverMtlAllocate(_ g: UnsafeMutableRawPointer, _ bytes: Int,
    _ contents: UnsafeMutablePointer<UnsafeMutableRawPointer?>) -> UnsafeMutableRawPointer?
{
    autoreleasepool {
        guard let b = gpu(g).device.makeBuffer(length: bytes, options: .storageModeShared) else { return nil }
        contents.pointee = b.contents()
        return Unmanaged.passRetained(MetalBuffer(b)).toOpaque()
    }
}

// La mémoire donnée (des pages entières), enveloppée sans copie.
@_cdecl("gulliver_mtl_wrap")
public func gulliverMtlWrap(_ g: UnsafeMutableRawPointer, _ data: UnsafeMutableRawPointer, _ bytes: Int)
    -> UnsafeMutableRawPointer?
{
    autoreleasepool {
        guard let b = gpu(g).device.makeBuffer(bytesNoCopy: data, length: bytes, options: .storageModeShared,
            deallocator: nil)
        else { return nil }
        return Unmanaged.passRetained(MetalBuffer(b)).toOpaque()
    }
}

@_cdecl("gulliver_mtl_buffer_release")
public func gulliverMtlBufferRelease(_ b: UnsafeMutableRawPointer) {
    Unmanaged<MetalBuffer>.fromOpaque(b).release()
}

@_cdecl("gulliver_mtl_begin")
public func gulliverMtlBegin(_ g: UnsafeMutableRawPointer) -> UnsafeMutableRawPointer {
    autoreleasepool { Unmanaged.passRetained(MetalCommands(gpu(g))).toOpaque() }
}

// Les commandes jamais terminées sont abandonnées : leur encodeur se termine avant de disparaître.
@_cdecl("gulliver_mtl_commands_release")
public func gulliverMtlCommandsRelease(_ c: UnsafeMutableRawPointer) {
    commands(c).close()
    Unmanaged<MetalCommands>.fromOpaque(c).release()
}

// Le noyau k (des accélérateurs avec nax) sur l'encodeur, ouvert au besoin ; name sert au relevé par noyau.
@_cdecl("gulliver_mtl_use")
public func gulliverMtlUse(_ c: UnsafeMutableRawPointer, _ k: Int, _ nax: Bool, _ name: UnsafePointer<CChar>) {
    let cmds = commands(c)
    if profiling {
        cmds.profiledEncoder(String(cString: name))
    } else if cmds.encoder == nil {
        cmds.encoder = autoreleasepool { cmds.buffer.makeComputeCommandEncoder() }
    }
    cmds.encoder!.setComputePipelineState(nax ? cmds.gpu.nax[k] : cmds.gpu.pipelines[k])
}

@_cdecl("gulliver_mtl_bind")
public func gulliverMtlBind(_ c: UnsafeMutableRawPointer, _ b: UnsafeMutableRawPointer, _ offset: Int, _ index: Int) {
    commands(c).encoder!.setBuffer(buffer(b), offset: offset, index: index)
}

@_cdecl("gulliver_mtl_args")
public func gulliverMtlArgs(_ c: UnsafeMutableRawPointer, _ bytes: UnsafeRawPointer, _ length: Int, _ index: Int) {
    commands(c).encoder!.setBytes(bytes, length: length, index: index)
}

@_cdecl("gulliver_mtl_groups")
public func gulliverMtlGroups(_ c: UnsafeMutableRawPointer, _ x: Int, _ y: Int, _ z: Int, _ threads: Int) {
    commands(c).encoder!.dispatchThreadgroups(MTLSize(width: x, height: y, depth: z),
        threadsPerThreadgroup: MTLSize(width: threads, height: 1, depth: 1))
}

// Un lancement dont les nombres de threadgroups sont dans le tampon b, à l'octet offset, écrits par un noyau
// précédent de la même commande.
@_cdecl("gulliver_mtl_groups_indirect")
public func gulliverMtlGroupsIndirect(_ c: UnsafeMutableRawPointer, _ b: UnsafeMutableRawPointer, _ offset: Int,
    _ threads: Int)
{
    commands(c).encoder!.dispatchThreadgroups(indirectBuffer: buffer(b), indirectBufferOffset: offset,
        threadsPerThreadgroup: MTLSize(width: threads, height: 1, depth: 1))
}

@_cdecl("gulliver_mtl_grid")
public func gulliverMtlGrid(_ c: UnsafeMutableRawPointer, _ x: Int, _ y: Int, _ z: Int) {
    commands(c).encoder!.dispatchThreads(MTLSize(width: x, height: y, depth: z),
        threadsPerThreadgroup: MTLSize(width: min(x, 256), height: 1, depth: 1))
}

@_cdecl("gulliver_mtl_close")
public func gulliverMtlClose(_ c: UnsafeMutableRawPointer) {
    commands(c).close()
}

/*
    Y (rows x cols, floats) = alpha op(X) . op(W) + beta Y par MPSMatrixMultiplication, après la fin de l'encodeur
    ouvert : X et W en floats, ou en demi-précision avec half.  op(M) transpose M quand son drapeau est vrai, d'où
    les quatre formes du produit ; ta = false et tb = true donnent X . W^T, la seule que le moteur emploie.
    Les descripteurs décrivent la mémoire *avant* transposition : la gauche est inner x rows quand ta, rows x inner
    sinon ; la droite cols x inner quand tb, inner x cols sinon.
*/
@_cdecl("gulliver_mtl_gemm")
public func gulliverMtlGemm(_ c: UnsafeMutableRawPointer, _ x: UnsafeMutableRawPointer, _ xOffset: Int, _ rows: Int,
    _ inner: Int, _ xStride: Int, _ w: UnsafeMutableRawPointer, _ wOffset: Int, _ cols: Int, _ wStride: Int,
    _ y: UnsafeMutableRawPointer, _ yOffset: Int, _ yStride: Int, _ alpha: Float, _ beta: Float, _ ta: Bool,
    _ tb: Bool, _ half: Bool)
{
    let cmds = commands(c)
    cmds.close()
    // Les matrices et le produit ne servent plus au retour : encode() a déjà tout écrit dans le tampon de
    // commandes, qui retient de son côté ce dont le GPU aura besoin.
    autoreleasepool {
        func matrix(_ b: UnsafeMutableRawPointer, _ offset: Int, _ r: Int, _ cl: Int, _ stride: Int,
            _ t: MPSDataType, _ bytes: Int) -> MPSMatrix
        {
            MPSMatrix(buffer: buffer(b), offset: offset,
                descriptor: MPSMatrixDescriptor(rows: r, columns: cl, rowBytes: stride * bytes, dataType: t))
        }
        let mm = MPSMatrixMultiplication(device: cmds.gpu.device, transposeLeft: ta, transposeRight: tb,
            resultRows: rows, resultColumns: cols, interiorColumns: inner, alpha: Double(alpha),
            beta: Double(beta))
        let t: MPSDataType = half ? .float16 : .float32
        let size = half ? 2 : 4
        mm.encode(commandBuffer: cmds.buffer,
            leftMatrix: matrix(x, xOffset, ta ? inner : rows, ta ? rows : inner, xStride, t, size),
            rightMatrix: matrix(w, wOffset, tb ? cols : inner, tb ? inner : cols, wStride, t, size),
            resultMatrix: matrix(y, yOffset, rows, cols, yStride, .float32, 4))
    }
}

// Le même produit répété sur un **lot** de matrices régulièrement espacées dans les mêmes tampons : MPS n'encode
// alors qu'un noyau au lieu d'un par matrice.  Écrit pour les têtes de l'attention de l'atelier (chantier X9), où
// seize produits de 400 x 400 x 64 à la file ne donnent au GPU que le quart de son débit : mesurer d'abord si le
// lot suffit, avant d'écrire un noyau d'attention.  Les pas entre deux matrices d'un lot sont en éléments.
@_cdecl("gulliver_mtl_gemm_batch")
public func gulliverMtlGemmBatch(_ c: UnsafeMutableRawPointer, _ x: UnsafeMutableRawPointer, _ xOffset: Int,
    _ rows: Int, _ inner: Int, _ xStride: Int, _ xMatrix: Int, _ w: UnsafeMutableRawPointer, _ wOffset: Int,
    _ cols: Int, _ wStride: Int, _ wMatrix: Int, _ y: UnsafeMutableRawPointer, _ yOffset: Int, _ yStride: Int,
    _ yMatrix: Int, _ alpha: Float, _ beta: Float, _ ta: Bool, _ tb: Bool, _ batch: Int)
{
    let cmds = commands(c)
    cmds.close()
    autoreleasepool {
        func matrix(_ b: UnsafeMutableRawPointer, _ offset: Int, _ r: Int, _ cl: Int, _ stride: Int,
            _ matrixElements: Int) -> MPSMatrix
        {
            MPSMatrix(buffer: buffer(b), offset: offset,
                descriptor: MPSMatrixDescriptor(rows: r, columns: cl, matrices: batch, rowBytes: stride * 4,
                    matrixBytes: matrixElements * 4, dataType: .float32))
        }
        let mm = MPSMatrixMultiplication(device: cmds.gpu.device, transposeLeft: ta, transposeRight: tb,
            resultRows: rows, resultColumns: cols, interiorColumns: inner, alpha: Double(alpha),
            beta: Double(beta))
        mm.batchSize = batch
        mm.encode(commandBuffer: cmds.buffer,
            leftMatrix: matrix(x, xOffset, ta ? inner : rows, ta ? rows : inner, xStride, xMatrix),
            rightMatrix: matrix(w, wOffset, tb ? cols : inner, tb ? inner : cols, wStride, wMatrix),
            resultMatrix: matrix(y, yOffset, rows, cols, yStride, yMatrix))
    }
}

// Envoie les commandes encodées et en ouvre de nouvelles (rien pendant le relevé par noyau, qui lit ses horodatages
// dans un seul tampon).
@_cdecl("gulliver_mtl_flush")
public func gulliverMtlFlush(_ c: UnsafeMutableRawPointer) {
    if profiling { return }
    let cmds = commands(c)
    cmds.close()
    cmds.buffer.commit()
    cmds.sent.append(cmds.buffer)
    // sent garde le tampon envoyé par ARC : le vidage du pool ne lui prend que sa référence de pool.
    autoreleasepool {
        cmds.buffer = cmds.gpu.queue.makeCommandBuffer()!
        cmds.encoder = cmds.buffer.makeComputeCommandEncoder()
    }
}

// Envoie, attend la fin, et rend l'erreur du GPU (un texte, rien sans erreur).
@_cdecl("gulliver_mtl_finish")
public func gulliverMtlFinish(_ c: UnsafeMutableRawPointer, _ size: UnsafeMutablePointer<Int>)
    -> UnsafeMutablePointer<CChar>?
{
    let cmds = commands(c)
    cmds.close()
    autoreleasepool {
        cmds.buffer.commit()
        cmds.buffer.waitUntilCompleted()
    }
    if profiling { cmds.reportProfile() }
    // Les tampons envoyés plus tôt se sont exécutés avant le dernier.
    cmds.sent.append(cmds.buffer)
    size.pointee = 0
    for b in cmds.sent where b.status == .error {
        return text("the GPU failed the commands: " + ((b.error as NSError?)?.localizedDescription ?? "unknown error"),
            size)
    }
    return nil
}

@_cdecl("gulliver_mtl_gpu_milliseconds")
public func gulliverMtlGpuMilliseconds(_ c: UnsafeMutableRawPointer) -> Double {
    let cmds = commands(c)
    let first = cmds.sent.first ?? cmds.buffer
    return (cmds.buffer.gpuEndTime - first.gpuStartTime) * 1000.0
}

// La somme des durées de chaque tampon envoyé : un **minorant** de l'occupation du GPU, là où la fonction
// ci-dessus en donne un majorant.  Entre deux tampons d'une même passe, le GPU attend que le processeur encode la
// suite, et ce trou est compté par le majorant, pas par celui-ci.  Les deux encadrent donc le temps où le GPU a
// réellement calculé, et c'est de cet encadrement que dépend la question « le GPU est-il saturé ? ».
// Les trous d'une passe : pour chaque paire de tampons consécutifs, le temps où le GPU avait fini le premier et
// attendait le second, en millisecondes, dans l'ordre d'envoi.  Pour n tampons il y a n-1 trous : le dernier n'a
// pas de trou après lui.  Rend le nombre écrit, borné par max.
@_cdecl("gulliver_mtl_gpu_gaps")
public func gulliverMtlGpuGaps(_ c: UnsafeMutableRawPointer, _ out: UnsafeMutablePointer<Double>,
    _ max: Int) -> Int
{
    let cmds = commands(c)
    var n = 0
    var i = 1
    while i < cmds.sent.count && n < max {
        out[n] = (cmds.sent[i].gpuStartTime - cmds.sent[i - 1].gpuEndTime) * 1000.0
        n += 1
        i += 1
    }
    return n
}

@_cdecl("gulliver_mtl_gpu_busy_milliseconds")
public func gulliverMtlGpuBusyMilliseconds(_ c: UnsafeMutableRawPointer) -> Double {
    let cmds = commands(c)
    var total = 0.0
    for b in cmds.sent { total += b.gpuEndTime - b.gpuStartTime }
    if cmds.sent.isEmpty { total = cmds.buffer.gpuEndTime - cmds.buffer.gpuStartTime }
    return total * 1000.0
}

// Le GPU par défaut, pour la description de la machine : son nom, sa mémoire de travail, sa plus grande longueur de
// tampon, s'il partage la mémoire ; faux sans GPU.
@_cdecl("gulliver_mtl_describe")
public func gulliverMtlDescribe(_ name: UnsafeMutablePointer<UnsafeMutablePointer<CChar>?>,
    _ nameSize: UnsafeMutablePointer<Int>, _ memory: UnsafeMutablePointer<UInt64>,
    _ maxBuffer: UnsafeMutablePointer<UInt64>, _ unified: UnsafeMutablePointer<Bool>) -> Bool
{
    autoreleasepool {
        guard let device = MTLCreateSystemDefaultDevice() else { return false }
        name.pointee = text(device.name, nameSize)
        memory.pointee = device.recommendedMaxWorkingSetSize
        maxBuffer.pointee = UInt64(device.maxBufferLength)
        unified.pointee = device.hasUnifiedMemory
        return true
    }
}
