// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

class DrwEntityEncodeTestAccess {
public:
    static void seed(DRW_Entity& value) {
        value.dwgEedLayerWriteRefs.push_back({7u, 0x1234u, 0x123456789ABCDEF0ULL, true});
        value.dwgEedAppIdWriteRefs.push_back({9u, 0x2345u, 0xFEDCBA9876543210ULL, true});
    }
    static bool preserved(const DRW_Entity& value) {
        return value.dwgEedLayerWriteRefs.size() == 1u
            && value.dwgEedAppIdWriteRefs.size() == 1u
            && value.dwgEedLayerWriteRefs[0].indexInExtData == 7u
            && value.dwgEedLayerWriteRefs[0].handleRef == 0x1234u
            && value.dwgEedLayerWriteRefs[0].rawHandleRef == 0x123456789ABCDEF0ULL
            && value.dwgEedLayerWriteRefs[0].useRawHandleRef
            && value.dwgEedAppIdWriteRefs[0].indexInExtData == 9u
            && value.dwgEedAppIdWriteRefs[0].handleRef == 0x2345u
            && value.dwgEedAppIdWriteRefs[0].rawHandleRef == 0xFEDCBA9876543210ULL
            && value.dwgEedAppIdWriteRefs[0].useRawHandleRef;
    }
};
