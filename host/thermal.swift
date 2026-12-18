// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.

/*
    La température de la puce du Mac (voir thermal.h et macos/temperature), en Swift depuis Gulliver 7.42.0 (avant :
    thermal.mm) : l'état thermique de macOS (ProcessInfo.thermalState) et les sondes « PMU tdie » de la puce, par
    les événements HID (host/swift_c/private_iokit.h).  thermal.cpp garde la cadence, la charge et l'historique.
*/

import Foundation
import GulliverPrivateIOKit

private let temperatureEvent: Int64 = 15

// Un client gardé pour la vie du service : le créer coûte bien plus qu'une lecture.  Lu sous le verrou de
// read_chip_thermal (thermal.cpp), d'un seul fil à la fois.
nonisolated(unsafe) private let hidClient: IOHIDEventSystemClient? = {
    guard let client = IOHIDEventSystemClientCreate(kCFAllocatorDefault) else { return nil }
    let match: NSDictionary = ["PrimaryUsagePage": 0xff00, "PrimaryUsage": 5]
    _ = IOHIDEventSystemClientSetMatching(client, match as CFDictionary)
    return client
}()

/*
    Un relevé : state reçoit l'état thermique (0 nominal, 1 fair, 2 serious, 3 critical), maxC et meanC la plus
    chaude et la moyenne des sondes (-1 sans sonde) ; rend le nombre de sondes lues.
*/
@_cdecl("gulliver_chip_sample")
public func gulliverChipSample(_ state: UnsafeMutablePointer<Int>, _ maxC: UnsafeMutablePointer<Double>,
    _ meanC: UnsafeMutablePointer<Double>) -> Int
{
    autoreleasepool {
        state.pointee = ProcessInfo.processInfo.thermalState.rawValue
        maxC.pointee = -1
        meanC.pointee = -1
        guard let client = hidClient, let services = IOHIDEventSystemClientCopyServices(client) as NSArray? else {
            return 0
        }
        var sensors = 0
        var sum = 0.0
        for item in services {
            let service = unsafeBitCast(item as AnyObject, to: IOHIDServiceClient.self)
            guard let product = IOHIDServiceClientCopyProperty(service, "Product" as CFString) as? NSString,
                product.hasPrefix("PMU tdie"),
                let event = IOHIDServiceClientCopyEvent(service, temperatureEvent, 0, 0)
            else { continue }
            let c = IOHIDEventGetFloatValue(event, Int32(temperatureEvent << 16))
            // Les sondes absentes rendent environ -9 200 degrés.
            if c < -50 || c > 150 { continue }
            maxC.pointee = sensors == 0 ? c : max(maxC.pointee, c)
            sum += c
            sensors += 1
        }
        if sensors > 0 { meanC.pointee = sum / Double(sensors) }
        return sensors
    }
}
