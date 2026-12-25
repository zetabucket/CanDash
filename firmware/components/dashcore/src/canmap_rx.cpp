#include "canmap_rx.h"

namespace dash {

// Matches the "can tx" lines in README.md (section "Listen-only mode"). IDs 0x5B0-0x5B3 are free
// on this car (see can/test-broadcast/README.md for the ID survey).
const CanMapEntry kDefaultCanMap[] = {
    // id 2011 power kW x10, 2012 idc A x10, 2006 udc V x10, 2015 SOC %
    {2011, 0x5B0, 0, 16, 10.0f, 0, true},
    {2012, 0x5B0, 16, 16, 10.0f, 0, true},
    {2006, 0x5B0, 32, 16, 10.0f, 0, false},
    {2015, 0x5B0, 48, 8, 1.0f, 0, false},
    {2002, 0x5B0, 56, 8, 1.0f, 0, false},  // opmode
    // 2016 motor rpm, 2017 vehicle kph x10, 2029 tmpm and 2028 tmphs as signed 8-bit degC
    {2016, 0x5B1, 0, 16, 1.0f, 0, true},
    {2017, 0x5B1, 16, 16, 10.0f, 0, false},
    {2029, 0x5B1, 32, 8, 1.0f, 0, true},
    {2028, 0x5B1, 40, 8, 1.0f, 0, true},
    {2004, 0x5B1, 48, 8, 1.0f, 0, false},  // lasterr
    // 2084 BMS_Vmin mV, 2085 BMS_Vmax mV, 2087 BMS_Tmax, 2031 uaux x10
    {2084, 0x5B2, 0, 16, 1000.0f, 0, false},
    {2085, 0x5B2, 16, 16, 1000.0f, 0, false},
    {2087, 0x5B2, 32, 8, 1.0f, 0, true},
    {2031, 0x5B2, 40, 16, 10.0f, 0, false},
};
const int kDefaultCanMapCount = sizeof(kDefaultCanMap) / sizeof(kDefaultCanMap[0]);

int canMapDecode(const CanFrame& f, const CanMapEntry* map, int n, uint32_t nowMs, SignalStore& store) {
    if (f.extended) return 0;
    uint64_t word = 0;
    for (int i = 0; i < f.len && i < 8; ++i) word |= (uint64_t)f.data[i] << (8 * i);
    int count = 0;
    for (int i = 0; i < n; ++i) {
        const CanMapEntry& e = map[i];
        if (e.canId != f.id || e.bits == 0 || e.bits > 32 || e.gain == 0.0f) continue;
        if (e.startBit + e.bits > f.len * 8) continue;
        uint32_t mask = e.bits == 32 ? 0xFFFFFFFFu : ((1u << e.bits) - 1);
        uint32_t u = (uint32_t)(word >> e.startBit) & mask;
        int32_t v = (int32_t)u;
        if (e.isSigned && e.bits < 32 && (u & (1u << (e.bits - 1)))) v = (int32_t)(u | ~mask);
        store.set(e.paramId, ((float)v - e.offset) / e.gain, nowMs, SignalSource::CanMap);
        count++;
    }
    return count;
}

}  // namespace dash
