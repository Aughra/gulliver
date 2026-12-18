// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.
//
// Sonde des experts MoE (chantier Vitesse, 2026-12-18) : le produit groupé quantifié du moteur (mm_id_nax64), compilé
// depuis les vraies sources Metal, contre MPSMatrixMultiplication aux mêmes tailles (poids déjà développés en
// demi-précision).  Tailles de Qwen3-30B-A3B : 128 experts, 8 par token, 768 x 2048 et 2048 x 768.
//
//   swiftc -O -o build/experts-sonde macos/metal-sonde/experts_probe.swift
//   build/experts-sonde engine [essais=20]
//
// Cinq chemins, mesurés en alternance sur trois tours : notre noyau (experts routés au hasard), MPS expert par
// expert, notre noyau avec un seul expert qui reçoit toutes les cases, MPS d'un seul bloc (le plafond), et notre noyau en tuiles de 32 cases (essai).

import Foundation
import Metal
import MetalPerformanceShaders

let extra = """

// Les poids d'un bloc développés en demi-précision, comme le noyau des experts les développe (sonde seulement).
template <typename F>
kernel void expert_dq(device const uchar* W [[buffer(0)]], device half* out [[buffer(1)]],
    constant uint& row_bytes [[buffer(2)]], constant uint& cols [[buffer(3)]], uint2 p [[thread_position_in_grid]])
{
    float v[8];
    const uint c = p.x * 8;
    F::dq8(W + ulong(p.y) * row_bytes + (c / F::values) * F::bytes, c % F::values, v);
    for (uint i = 0; i < 8; ++i) out[ulong(p.y) * cols + c + i] = half(v[i]);
}
template [[host_name("expert_dq_q4_K")]] [[kernel]] void expert_dq<fmt_q4_K>(device const uchar*, device half*,
    constant uint&, constant uint&, uint2);
template [[host_name("expert_dq_q8_0")]] [[kernel]] void expert_dq<fmt_q8_0>(device const uchar*, device half*,
    constant uint&, constant uint&, uint2);
MM_ID_NAX(q4_K, fmt_q4_K, 32) MM_ID_NAX(q8_0, fmt_q8_0, 32)
"""

struct MMArgs {
    var expertBytes: UInt64
    var rowBytes, cols, xStride, xDiv, yStride, capacity: UInt32
}

// Un générateur à graine fixe (SplitMix64), pour des nombres identiques d'une fois à l'autre.
struct Rng: RandomNumberGenerator {
    var s: UInt64
    mutating func next() -> UInt64 {
        s &+= 0x9E37_79B9_7F4A_7C15
        var z = s
        z = (z ^ (z >> 30)) &* 0xBF58_476D_1CE4_E5B9
        z = (z ^ (z >> 27)) &* 0x94D0_49BB_1331_11EB
        return z ^ (z >> 31)
    }
}

let args = CommandLine.arguments
if args.count < 2 {
    print("usage: experts-sonde dossier_engine [essais]")
    exit(2)
}
let rounds = args.count > 2 ? Int(args[2]) ?? 20 : 20
let dev = MTLCreateSystemDefaultDevice()!
let queue = dev.makeCommandQueue()!
let source = try String(contentsOfFile: args[1] + "/metal_formats.metal", encoding: .utf8)
    + String(contentsOfFile: args[1] + "/metal_kernels_nax.metal", encoding: .utf8) + extra
let options = MTLCompileOptions()
options.languageVersion = .version4_0
let lib = try dev.makeLibrary(source: source, options: options)
func pipe(_ name: String) throws -> MTLComputePipelineState {
    try dev.makeComputePipelineState(function: lib.makeFunction(name: name)!)
}
func buffer(_ bytes: Int) -> MTLBuffer { dev.makeBuffer(length: bytes, options: .storageModeShared)! }

let experts = 128, topK = 8, tileSlots = 64, tileRows = 64

// Des poids au hasard : octets quelconques, échelles des blocs petites et valides.
func weights(_ format: String, _ count: Int, _ rows: Int, _ cols: Int, _ rng: inout Rng) -> (MTLBuffer, Int) {
    let (values, bytes) = format == "q4_K" ? (256, 144) : (32, 34)
    let rowBytes = cols / values * bytes
    let total = count * rows * rowBytes
    let b = buffer(total)
    let p = b.contents().assumingMemoryBound(to: UInt8.self)
    for i in 0..<total { p[i] = UInt8(truncatingIfNeeded: rng.next()) }
    for off in stride(from: 0, to: total, by: bytes) {
        let h = b.contents() + off
        h.storeBytes(of: Float16.random(in: 0.0005...0.002, using: &rng), as: Float16.self)
        if format == "q4_K" { h.storeBytes(of: Float16.random(in: 0.0005...0.002, using: &rng), toByteOffset: 2, as: Float16.self) }
    }
    return (b, rowBytes)
}

for (format, tokens, rows, cols) in [("q4_K", 512, 768, 2048), ("q4_K", 512, 2048, 768),
                                     ("q4_K", 4096, 768, 2048), ("q4_K", 4096, 2048, 768),
                                     ("q8_0", 512, 768, 2048), ("q8_0", 4096, 768, 2048)] {
    var rng = Rng(s: 7)
    let slots = tokens * topK
    let (w, rowBytes) = weights(format, experts, rows, cols, &rng)
    // Les activations : floats pour notre noyau (un vecteur par token), demi-précision rangée par expert pour MPS.
    let x = buffer(tokens * cols * 4)
    let xp = x.contents().assumingMemoryBound(to: Float.self)
    for i in 0..<tokens * cols { xp[i] = Float(Float16(Float.random(in: -1...1, using: &rng))) }
    // Le routage : 8 experts différents par token, tirés au hasard.
    var lists = [[Int]](repeating: [], count: experts)
    for t in 0..<tokens {
        for (k, e) in Array(0..<experts).shuffled(using: &rng).prefix(topK).enumerated() { lists[e].append(t * topK + k) }
    }

    // Une disposition : les listes, les comptes et les tuiles pour notre noyau.
    func layout(_ ls: [[Int]], _ tileSlots: Int = tileSlots) -> (MTLBuffer, MTLBuffer, MTLBuffer, Int) {
        let list = buffer(experts * slots * 4), counts = buffer(experts * 4)
        var work: [Int32] = []
        for e in 0..<experts {
            let n = e < ls.count ? ls[e].count : 0
            counts.contents().assumingMemoryBound(to: Int32.self)[e] = Int32(n)
            for i in 0..<n { list.contents().assumingMemoryBound(to: Int32.self)[e * slots + i] = Int32(ls[e][i]) }
            for first in stride(from: 0, to: n, by: tileSlots) { work += [Int32(e), Int32(first)] }
        }
        return (list, counts, dev.makeBuffer(bytes: work, length: work.count * 4, options: .storageModeShared)!, work.count / 2)
    }
    let routed = layout(lists), single = layout([Array(0..<slots)])
    let small = layout(lists, 32)
    let ours32 = try pipe("mm_id_nax32_" + format)
    let y = buffer(slots * rows * 4)
    var a = MMArgs(expertBytes: UInt64(rows * rowBytes), rowBytes: UInt32(rowBytes), cols: UInt32(cols),
                   xStride: UInt32(cols), xDiv: UInt32(topK), yStride: UInt32(rows), capacity: UInt32(slots))
    let ours = try pipe("mm_id_nax64_" + format)

    // Les poids développés et les activations rassemblées, pour MPS (le rassemblement n'est pas chronométré).
    let dense = buffer(experts * rows * cols * 2)
    let dq = try pipe("expert_dq_" + format)
    var rb = UInt32(rowBytes), nc = UInt32(cols)
    let cb0 = queue.makeCommandBuffer()!
    let e0 = cb0.makeComputeCommandEncoder()!
    e0.setComputePipelineState(dq)
    e0.setBuffer(w, offset: 0, index: 0)
    e0.setBuffer(dense, offset: 0, index: 1)
    e0.setBytes(&rb, length: 4, index: 2)
    e0.setBytes(&nc, length: 4, index: 3)
    e0.dispatchThreads(MTLSize(width: cols / 8, height: experts * rows, depth: 1),
                       threadsPerThreadgroup: MTLSize(width: 64, height: 1, depth: 1))
    e0.endEncoding()
    cb0.commit()
    cb0.waitUntilCompleted()
    let xg = buffer(slots * cols * 2)
    let gp = xg.contents().assumingMemoryBound(to: Float16.self)
    var offsets = [Int](), at = 0
    for e in 0..<experts {
        offsets.append(at)
        for s in lists[e] {
            for c in 0..<cols { gp[at * cols + c] = Float16(xp[(s / topK) * cols + c]) }
            at += 1
        }
    }
    let out = buffer(slots * rows * 4)

    func matrix(_ b: MTLBuffer, _ offset: Int, _ r: Int, _ c: Int, _ t: MPSDataType, _ size: Int) -> MPSMatrix {
        MPSMatrix(buffer: b, offset: offset,
                  descriptor: MPSMatrixDescriptor(rows: r, columns: c, rowBytes: c * size, dataType: t))
    }
    func mps(_ cb: MTLCommandBuffer, _ n: Int, _ xo: Int, _ wo: Int, _ yo: Int) {
        let mm = MPSMatrixMultiplication(device: dev, transposeLeft: false, transposeRight: true, resultRows: n,
            resultColumns: rows, interiorColumns: cols, alpha: 1, beta: 0)
        mm.encode(commandBuffer: cb, leftMatrix: matrix(xg, xo, n, cols, .float16, 2),
                  rightMatrix: matrix(dense, wo, rows, cols, .float16, 2),
                  resultMatrix: matrix(out, yo, n, rows, .float32, 4))
    }
    // Les noyaux MPS sont créés une fois.
    let kernels: [MPSMatrixMultiplication?] = lists.map { l in
        l.isEmpty ? nil : MPSMatrixMultiplication(device: dev, transposeLeft: false, transposeRight: true,
            resultRows: l.count, resultColumns: rows, interiorColumns: cols, alpha: 1, beta: 0)
    }
    let whole = MPSMatrixMultiplication(device: dev, transposeLeft: false, transposeRight: true, resultRows: slots,
        resultColumns: rows, interiorColumns: cols, alpha: 1, beta: 0)

    func run(_ path: Int, _ count: Int) -> Double {
        let cb = queue.makeCommandBuffer()!
        for _ in 0..<count {
            if path == 1 {
                for e in 0..<experts {
                    let n = lists[e].count
                    if n == 0 { continue }
                    kernels[e]!.encode(commandBuffer: cb, leftMatrix: matrix(xg, offsets[e] * cols * 2, n, cols, .float16, 2),
                        rightMatrix: matrix(dense, e * rows * cols * 2, rows, cols, .float16, 2),
                        resultMatrix: matrix(out, offsets[e] * rows * 4, n, rows, .float32, 4))
                }
            } else if path == 3 {
                whole.encode(commandBuffer: cb, leftMatrix: matrix(xg, 0, slots, cols, .float16, 2),
                    rightMatrix: matrix(dense, 0, rows, cols, .float16, 2),
                    resultMatrix: matrix(out, 0, slots, rows, .float32, 4))
            } else {
                let l = path == 0 ? routed : path == 4 ? small : single
                let enc = cb.makeComputeCommandEncoder()!
                enc.setComputePipelineState(path == 4 ? ours32 : ours)
                enc.setBuffer(w, offset: 0, index: 0)
                enc.setBuffer(x, offset: 0, index: 1)
                enc.setBuffer(y, offset: 0, index: 2)
                enc.setBuffer(l.0, offset: 0, index: 3)
                enc.setBuffer(l.1, offset: 0, index: 4)
                enc.setBuffer(l.2, offset: 0, index: 5)
                enc.setBytes(&a, length: MemoryLayout<MMArgs>.stride, index: 6)
                enc.dispatchThreadgroups(MTLSize(width: rows / tileRows, height: l.3, depth: 1),
                    threadsPerThreadgroup: MTLSize(width: (path == 4 ? 32 : tileSlots) * 2, height: 1, depth: 1))
                enc.endEncoding()
            }
        }
        let t = DispatchTime.now()
        cb.commit()
        cb.waitUntilCompleted()
        if let e = cb.error { print("erreur du GPU : \(e)") }
        return Double(DispatchTime.now().uptimeNanoseconds - t.uptimeNanoseconds) / 1e6 / Double(count)
    }

    // Exactitude : 64 sorties tirées au hasard, contre un calcul en double sur les mêmes demi-précisions.
    var worst = [0.0, 0.0], scale = 0.0
    _ = run(0, 1)
    _ = run(1, 1)
    let wd = dense.contents().assumingMemoryBound(to: Float16.self)
    for _ in 0..<64 {
        let e = Int.random(in: 0..<experts, using: &rng)
        if lists[e].isEmpty { continue }
        let i = Int.random(in: 0..<lists[e].count, using: &rng), r = Int.random(in: 0..<rows, using: &rng)
        let s = lists[e][i]
        var ref = 0.0
        for c in 0..<cols { ref += Double(wd[(e * rows + r) * cols + c]) * Double(xp[(s / topK) * cols + c]) }
        scale = max(scale, abs(ref))
        worst[0] = max(worst[0], abs(ref - Double(y.contents().assumingMemoryBound(to: Float.self)[s * rows + r])))
        worst[1] = max(worst[1], abs(ref - Double(out.contents().assumingMemoryBound(to: Float.self)[(offsets[e] + i) * rows + r])))
    }

    for p in 0..<5 { _ = run(p, 2) }
    var all: [[Double]] = [[], [], [], [], []]
    for _ in 0..<3 { for p in 0..<5 { all[p].append(run(p, rounds)) } }
    let flops = 2.0 * Double(slots) * Double(rows) * Double(cols)
    print("\n\(format), \(tokens) tokens, \(rows) x \(cols), \(slots / experts) cases par expert en moyenne, tuiles remplies à "
        + String(format: "%.0f %%", 100 * Double(slots) / Double(routed.3 * tileSlots))
        + String(format: " ; écart relatif : nous %.1g, MPS %.1g", worst[0] / scale, worst[1] / scale))
    for (p, name) in ["notre noyau, 128 experts", "MPS, 128 experts", "notre noyau, 1 expert", "MPS, un seul bloc", "nous, tuiles de 32"].enumerated() {
        let best = all[p].min()!
        print("  \(name.padding(toLength: 26, withPad: " ", startingAt: 0))"
            + all[p].map { String(format: " %8.3f", $0) }.joined()
            + String(format: " ms  %6.1f Tflop/s", flops / (best * 1e-3) / 1e12))
    }
}
