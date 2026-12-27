// RX7 fault interface, version 3 (ZombieVerter rx7 fork fault manager). Read-only on the dash:
// the values are read over SDO like any other (or decoded from a CAN-map frame in listen-only).
//   2306 ContStat  enum: 0 Off, 1 Closed, 2 Bleeding, 3 Ok, 4 NoSense, 5 Welded, 6 BusLost
//   2400 FltRed    14-bit mask of active red faults      2402 FltRedEn  red checks switched on
//   2401 FltAmber  10-bit mask of active amber faults    2403 FltAmbEn  amber checks switched on
// (Version 3 moved the masks from 2307-2310 to 2400-2403; ContStat stayed at 2306.)
// A bit's tier never changes. CONTWELD and BUSLOST latch until a power cycle; the rest clear 2 s
// after their condition. A check switched off in the ZombieVerter never sets its bit.
// Spec: /mnt/project-files/zombieverter/rx7_fault_frame.md (shared with the ZombieVerter thread).
#pragma once
#include <cstdint>

#include "signal_store.h"

namespace dash {

constexpr uint16_t kIdContStat = 2306;
constexpr uint16_t kIdFltRed = 2400;
constexpr uint16_t kIdFltAmber = 2401;
constexpr uint16_t kIdFltRedEn = 2402;
constexpr uint16_t kIdFltAmbEn = 2403;
constexpr uint32_t kFaultStaleMs = 1000;  // polled at 4 Hz: no reply for 1 s = NO DATA FROM VCU

enum class FaultTier : uint8_t { None = 0, Info = 1, Amber = 2, Red = 3 };

struct FaultInfo {
    const char* name;      // ZombieVerter name, e.g. CONTWELD
    const char* headline;  // status bar text
    const char* action;    // what to do
};
constexpr int kRedFaultCount = 14;
constexpr int kAmberFaultCount = 10;
const FaultInfo* redFault(int bit);    // nullptr outside 0..13
const FaultInfo* amberFault(int bit);  // nullptr outside 0..9

// Snapshot of the fault values, taken under the data lock.
struct FaultInputs {
    bool supported = true;   // false: the ZombieVerter answered "no such parameter" (stock firmware)
    bool received = false;   // FltRed has arrived at least once
    bool stale = true;       // FltRed or FltAmber older than kFaultStaleMs
    bool hvOn = false;       // last known opmode is Run, Precharge, Charge or Preheat
    uint32_t red = 0, amber = 0;
    bool enKnown = false;
    uint32_t redEn = 0, amberEn = 0;
    int contStat = -1;
};
FaultInputs readFaults(const SignalStore& s, uint32_t nowMs);

// One status bar line. key is unique per message: 0x100 + bit for red, 0x200 + bit for amber,
// 0 for dash-side messages (NO DATA, limit breaches) and info.
struct FaultMsg {
    FaultTier tier = FaultTier::None;
    uint16_t key = 0;
    const char* headline = "";
    const char* action = "";
};

// Ordered list for the status bar: NO DATA first if the values are stale (red if HV was on, else
// amber), then red faults by bit, amber by bit, then info (HV DISCHARGING, checks switched off).
// While stale the last known faults stay listed after NO DATA. Unknown bits are listed as
// "VCU FAULT Rn" (red) or "VCU WARNING An" (amber). Returns the number written.
int faultList(const FaultInputs& in, FaultMsg* out, int max);

}  // namespace dash
