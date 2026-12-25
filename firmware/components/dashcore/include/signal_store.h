// Latest value of every ZombieVerter parameter the dash has heard about.
// Single writer (CAN task) / single reader (UI task): guard with the platform lock (see lock()).
#pragma once
#include <cstdint>

#include "params_table.h"

namespace dash {

enum class SignalSource : uint8_t { None, Sdo, CanMap, Sim };

struct Signal {
    float value = 0.0f;          // engineering units (ZombieVerter fixed point / 32)
    int32_t raw = 0;             // value rounded toward zero, for enum lookups
    uint32_t updatedMs = 0;      // timestamp of last good update
    uint32_t updates = 0;        // count, wraps
    bool valid = false;          // ever received
    bool unsupported = false;    // ZombieVerter answered "no such parameter"
    SignalSource source = SignalSource::None;
};

class SignalStore {
public:
    SignalStore();
    Signal* get(uint16_t id);                 // nullptr if id not in the table
    const Signal* get(uint16_t id) const;
    void set(uint16_t id, float value, uint32_t nowMs, SignalSource src);
    void markUnsupported(uint16_t id);
    // True when the value is older than maxAgeMs (or never arrived).
    bool stale(uint16_t id, uint32_t nowMs, uint32_t maxAgeMs) const;

private:
    int indexOf(uint16_t id) const;
    Signal sig_[512];
    uint16_t ids_[512];
    int n_ = 0;
};

}  // namespace dash
