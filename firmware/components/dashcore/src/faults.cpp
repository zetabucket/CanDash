#include "faults.h"

#include <cmath>
#include <cstdio>

#include "dash_poll.h"

namespace dash {

namespace {
const FaultInfo kRed[kRedFaultCount] = {
    {"CONTWELD", "HV CONTACTOR WELDED", "HV may be live. Do not service. Pull MSD."},
    {"BUSLOST", "HV POWER LOST", "Pull over safely. Fuse or contactor open."},
    {"PRECHARGE", "HV START FAILED", "Car will not drive."},
    {"OVERVOLT", "HV OVERVOLTAGE", "Regen off. Stop charging."},
    {"HVIL", "HV INTERLOCK OPEN", "HV cover or connector open."},
    {"BMSLOST", "BATTERY MONITOR OFFLINE", "Battery not protected. Stop driving."},
    {"CELLHIGH", "BATTERY OVERVOLTAGE", "Charging stopped."},
    {"CELLLOW", "BATTERY CRITICALLY LOW", "Pull over. Will not restart."},
    {"BATTHOT", "BATTERY OVERHEATING", "Stop safely and leave the car."},
    {"MOTORHOT", "MOTOR OVERHEATING", "Power cut. Stop safely."},
    {"INVHOT", "INVERTER OVERHEATING", "Power cut. Stop safely."},
    {"LVFAIL", "12 V FAILING", "Car will shut down. Pull over."},
    {"ISOFAULT", "HV ISOLATION FAULT", "Stop safely. Do not touch car or charge cable."},
    {"SOCCRIT", "BATTERY EMPTY", "Pull over and charge."},
};
const FaultInfo kAmber[kAmberFaultCount] = {
    {"BATTCOLD", "BATTERY TOO COLD", "Charging blocked until it warms."},
    {"IMBALANCE", "BATTERY UNBALANCED", "Charge to full to balance."},
    {"SOCLOW", "BATTERY LOW", "Charge soon."},
    {"HOTDERATE", "POWER REDUCED", "Motor, inverter or battery hot."},
    {"LVLOW", "12 V LOW", "DC-DC converter fault."},
    {"SHUNTLOST", "SHUNT OFFLINE", "Service soon."},
    {"CONTNOSENSE", "CONTACTOR CHECK UNAVAILABLE", "Service soon."},
    {"KEYPADLOST", "KEYPAD OFFLINE", "Use backup controls."},
    {"INVCANLOST", "DRIVE DATA LOST", "Service soon."},
    {"ISOLOW", "ISOLATION LOW", "Service soon."},
};
// Text for bits this table doesn't know (a newer ZombieVerter) and the checks-off count.
char gUnknownRed[24][20], gUnknownAmber[24][20], gChecksOff[40];

uint32_t maskOf(const Signal* s) {
    if (!s || !s->valid) return 0;
    long v = std::lround(s->value);
    return v > 0 ? (uint32_t)v & 0xFFFFFFu : 0;  // the interface is at most 24 bits
}
int popcount(uint32_t m) {
    int n = 0;
    for (; m; m &= m - 1) ++n;
    return n;
}
}  // namespace

const FaultInfo* redFault(int bit) { return bit >= 0 && bit < kRedFaultCount ? &kRed[bit] : nullptr; }
const FaultInfo* amberFault(int bit) { return bit >= 0 && bit < kAmberFaultCount ? &kAmber[bit] : nullptr; }

FaultInputs readFaults(const SignalStore& s, uint32_t nowMs) {
    FaultInputs in;
    const Signal* r = s.get(kIdFltRed);
    const Signal* a = s.get(kIdFltAmber);
    in.supported = !(r && r->unsupported);
    in.received = r && r->valid;
    in.stale = s.stale(kIdFltRed, nowMs, kFaultStaleMs) || s.stale(kIdFltAmber, nowMs, kFaultStaleMs);
    in.red = maskOf(r);
    in.amber = maskOf(a);
    const Signal* re = s.get(kIdFltRedEn);
    const Signal* ae = s.get(kIdFltAmbEn);
    in.enKnown = re && re->valid && ae && ae->valid;
    in.redEn = maskOf(re);
    in.amberEn = maskOf(ae);
    const Signal* cs = s.get(kIdContStat);
    if (cs && cs->valid && !s.stale(kIdContStat, nowMs, kFaultStaleMs)) in.contStat = (int)std::lround(cs->value);
    // Last known opmode, even if stale: it decides whether losing the VCU is red or amber.
    const Signal* op = s.get(kIdOpmode);
    int opv = op && op->valid ? (int)std::lround(op->value) : 0;
    in.hvOn = opv == 1 || opv == 2 || opv == 4 || opv == 5;
    return in;
}

int faultList(const FaultInputs& in, FaultMsg* out, int max) {
    int n = 0;
    auto push = [&](FaultTier t, uint16_t key, const char* h, const char* a) {
        if (n < max) out[n++] = FaultMsg{t, key, h, a};
    };
    if (!in.supported) {
        push(FaultTier::Amber, 0, "NO FAULT DATA FROM VCU", "VCU firmware has no fault reporting.");
        return n;
    }
    if (!in.received) {
        push(in.hvOn ? FaultTier::Red : FaultTier::Amber, 0, "NO DATA FROM VCU", "Warnings unavailable. Stop safely.");
        return n;
    }
    if (in.stale)
        push(in.hvOn ? FaultTier::Red : FaultTier::Amber, 0, "NO DATA FROM VCU", "Warnings unavailable. Stop safely.");
    for (int b = 0; b < 24; ++b) {
        if (!(in.red & (1u << b))) continue;
        if (const FaultInfo* f = redFault(b)) {
            push(FaultTier::Red, 0x100 + b, f->headline, f->action);
        } else {
            std::snprintf(gUnknownRed[b], sizeof(gUnknownRed[b]), "VCU FAULT R%d", b);
            push(FaultTier::Red, 0x100 + b, gUnknownRed[b], "Check the ZombieVerter.");
        }
    }
    for (int b = 0; b < 24; ++b) {
        if (!(in.amber & (1u << b))) continue;
        if (const FaultInfo* f = amberFault(b)) {
            push(FaultTier::Amber, 0x200 + b, f->headline, f->action);
        } else {
            std::snprintf(gUnknownAmber[b], sizeof(gUnknownAmber[b]), "VCU WARNING A%d", b);
            push(FaultTier::Amber, 0x200 + b, gUnknownAmber[b], "Check the ZombieVerter.");
        }
    }
    if (in.contStat == 2) push(FaultTier::Info, 0, "HV DISCHARGING", "Wait to restart.");
    if (in.enKnown) {
        int off = (kRedFaultCount - popcount(in.redEn & ((1u << kRedFaultCount) - 1))) +
                  (kAmberFaultCount - popcount(in.amberEn & ((1u << kAmberFaultCount) - 1)));
        if (off > 0) {
            std::snprintf(gChecksOff, sizeof(gChecksOff), "%d FAULT CHECK%s OFF", off, off == 1 ? "" : "S");
            push(FaultTier::Info, 0, gChecksOff, "Switched off in the ZombieVerter config.");
        }
    }
    return n;
}

}  // namespace dash
