// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.
//
// La température de la puce du Mac (fork pour macOS, 2026-11-22 ; en Swift depuis le 2026-12-01, avant :
// temperature.m), sans droits d'administrateur : l'état thermique de macOS (ProcessInfo.thermalState), puis la plus
// chaude et la moyenne des sondes « PMU tdie » de la puce, lues par IOHIDEventSystemClient (interface interne d'Apple,
// celle qu'emploient des utilitaires comme Stats, déclarée dans le module GulliverPrivateIOKit de Gulliver).  Les
// sondes absentes rendent environ -9 200 °C et sont écartées.
//
// Puis la charge : le processeur (tous ses cœurs, en %, sur une seconde : host_processor_info relu deux fois) et le GPU
// (« Device Utilization % » des statistiques de l'IOAccelerator, que macOS publie).
//
//   swiftc -O -I host/swift_c -o build/temperature macos/temperature/temperature.swift
//   build/temperature

import Foundation
import GulliverPrivateIOKit
import IOKit

// Les tics de tous les cœurs : (occupés, total).
func cpuTicks() -> (busy: UInt64, total: UInt64) {
    var n: natural_t = 0
    var info: processor_info_array_t?
    var count: mach_msg_type_number_t = 0
    guard host_processor_info(mach_host_self(), PROCESSOR_CPU_LOAD_INFO, &n, &info, &count) == KERN_SUCCESS,
        let info
    else { return (0, 0) }
    var busy: UInt64 = 0, total: UInt64 = 0
    for i in 0..<Int(n) {
        let t = info + i * Int(CPU_STATE_MAX)
        let u = UInt64(t[Int(CPU_STATE_USER)]), s = UInt64(t[Int(CPU_STATE_SYSTEM)])
        let nice = UInt64(t[Int(CPU_STATE_NICE)]), idle = UInt64(t[Int(CPU_STATE_IDLE)])
        busy += u + s + nice
        total += u + s + nice + idle
    }
    vm_deallocate(mach_task_self_, vm_address_t(UInt(bitPattern: info)),
        vm_size_t(Int(count) * MemoryLayout<integer_t>.size))
    return (busy, total)
}

// L'utilisation du GPU, en %, ou -1.
func gpuUse() -> Int32 {
    var it: io_iterator_t = 0
    if IOServiceGetMatchingServices(kIOMainPortDefault, IOServiceMatching("IOAccelerator"), &it) != KERN_SUCCESS {
        return -1
    }
    var use: Int32 = -1
    while case let o = IOIteratorNext(it), o != 0 {
        if let stats = IORegistryEntryCreateCFProperty(o, "PerformanceStatistics" as CFString, kCFAllocatorDefault, 0)?
            .takeRetainedValue(), let d = stats as? NSDictionary,
            let v = d["Device Utilization %"] as? NSNumber
        {
            use = max(use, v.int32Value)
        }
        IOObjectRelease(o)
    }
    IOObjectRelease(it)
    return use
}

let states = ["normal", "assez chaud", "chaud", "critique"]
print("état thermique de macOS : \(states[ProcessInfo.processInfo.thermalState.rawValue])")
var mx = -1000.0, sum = 0.0
var n: Int32 = 0
if let client = IOHIDEventSystemClientCreate(kCFAllocatorDefault) {
    let match: NSDictionary = ["PrimaryUsagePage": 0xff00, "PrimaryUsage": 5]
    _ = IOHIDEventSystemClientSetMatching(client, match as CFDictionary)
    for item in (IOHIDEventSystemClientCopyServices(client) as NSArray?) ?? [] {
        let sc = unsafeBitCast(item as AnyObject, to: IOHIDServiceClient.self)
        let name = IOHIDServiceClientCopyProperty(sc, "Product" as CFString) as? NSString
        guard let e = IOHIDServiceClientCopyEvent(sc, 15, 0, 0) else { continue }
        let t = IOHIDEventGetFloatValue(e, 15 << 16)
        if name?.hasPrefix("PMU tdie") == true && t > -50 && t < 150 {
            mx = t > mx ? t : mx
            sum += t
            n += 1
        }
    }
}
print(String(format: "puce : %.1f °C au plus, %.1f °C en moyenne (%d sondes)", mx, n > 0 ? sum / Double(n) : 0, n))
let (b0, t0) = cpuTicks()
usleep(1_000_000)
let (b1, t1) = cpuTicks()
let cpu = t1 > t0 ? 100.0 * Double(b1 - b0) / Double(t1 - t0) : -1
print(String(format: "charge : processeur %.0f %%, GPU %d %%", cpu, gpuUse()))
