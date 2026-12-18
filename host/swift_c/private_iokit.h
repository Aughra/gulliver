// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.
#ifndef GULLIVER_PRIVATE_IOKIT_H_
#define GULLIVER_PRIVATE_IOKIT_H_

/*
    Les sondes de température de la puce (thermal.swift, Gulliver 7.42.0 ; avant : thermal.mm) passent par les
    événements HID, une interface interne d'Apple, sans droits d'administrateur (comme macos/temperature) : macOS ne
    déclare pas ces fonctions dans ses en-têtes publics.  Elles sont déclarées ici telles que thermal.mm les
    déclarait, avec ce qu'elles rendent (CF_RETURNS_RETAINED : Swift libère lui-même ce qu'il reçoit).
*/

#include <CoreFoundation/CoreFoundation.h>
#include <IOKit/hidsystem/IOHIDEventSystemClient.h>
#include <IOKit/hidsystem/IOHIDServiceClient.h>

CF_ASSUME_NONNULL_BEGIN

typedef struct CF_BRIDGED_TYPE(id) __IOHIDEvent* IOHIDEventRef;

IOHIDEventSystemClientRef _Nullable IOHIDEventSystemClientCreate(CFAllocatorRef _Nullable allocator)
    CF_RETURNS_RETAINED;
int IOHIDEventSystemClientSetMatching(IOHIDEventSystemClientRef client, CFDictionaryRef matching);
IOHIDEventRef _Nullable IOHIDServiceClientCopyEvent(IOHIDServiceClientRef service, int64_t type, int32_t options,
    int64_t timestamp) CF_RETURNS_RETAINED;
double IOHIDEventGetFloatValue(IOHIDEventRef event, int32_t field);

CF_ASSUME_NONNULL_END

#endif  // GULLIVER_PRIVATE_IOKIT_H_
