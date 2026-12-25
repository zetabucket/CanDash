// Passive decode of ZombieVerter CAN-map frames ("can tx <param> <id> <start> <len> <gain> <offset>").
// Used in listen-only mode, where the dash never transmits. The ZombieVerter sends
// value*gain+offset, little-endian, starting at bit <start>; this undoes that.
#pragma once
#include <cstdint>

#include "can_frame.h"
#include "signal_store.h"

namespace dash {

struct CanMapEntry {
    uint16_t paramId;
    uint32_t canId;
    uint8_t startBit;
    uint8_t bits;     // 1..32
    float gain;       // as typed in "can tx" (must not be 0)
    int8_t offset;
    bool isSigned;    // sign-extend (for values that go negative: idc, power, torque)
};

extern const CanMapEntry kDefaultCanMap[];
extern const int kDefaultCanMapCount;

// Returns number of signals updated from this frame.
int canMapDecode(const CanFrame& f, const CanMapEntry* map, int n, uint32_t nowMs, SignalStore& store);

}  // namespace dash
