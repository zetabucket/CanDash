#include "dash_config.h"

#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstring>

namespace dash {

namespace {

TileCfg tile(const char* name, int8_t dec, Rate rate) {
    TileCfg t{};
    const ParamInfo* p = findParamByName(name);
    t.paramId = p ? p->id : 0;
    t.decimals = dec;
    t.rate = rate;
    return t;
}
TileCfg& hi(TileCfg& t, float warn, float alarm) {
    t.limits |= kWarnHi | kAlarmHi;
    t.warnHi = warn;
    t.alarmHi = alarm;
    return t;
}
TileCfg& lo(TileCfg& t, float warn, float alarm) {
    t.limits |= kWarnLo | kAlarmLo;
    t.warnLo = warn;
    t.alarmLo = alarm;
    return t;
}
void lbl(TileCfg& t, const char* l) {
    std::snprintf(t.label, sizeof(t.label), "%s", l);
}
void setName(PageCfg& p, const char* n) {
    std::snprintf(p.name, sizeof(p.name), "%s", n);
}

}  // namespace

// PLACEHOLDER LIMITS. They only colour the display; the ZombieVerter, Orion BMS and hardware
// interlocks do the protecting. Set them to the real motor, inverter and cell limits.
void pageDefaults(DashConfig& c, int page) {
    PageCfg& p = c.pages[page];
    p = PageCfg{};
    TileCfg* t = p.tiles;
    switch (page) {
        case 0: {
            p.type = PageType::Drive;
            setName(p, "DRIVE");
            t[0] = tile("power", 0, Rate::Fast);
            t[0].rangeMin = -100;  // max regen, kW: left third of the bar
            t[0].rangeMax = 300;   // max drive power, kW: right two thirds
            hi(t[0], 240, 280);
            t[1] = tile("Veh_Speed", 0, Rate::Fast);
            t[2] = tile("SOC", 0, Rate::Slow);
            lo(t[2], 20, 10);
            t[3] = tile("udc", 0, Rate::Normal);
            t[4] = tile("idc", 0, Rate::Fast);
            t[5] = tile("tmpm", 0, Rate::Slow);
            hi(t[5], 100, 120);
            t[6] = tile("tmphs", 0, Rate::Slow);
            hi(t[6], 65, 80);
            t[7] = tile("BMS_Tmax", 0, Rate::Slow);
            hi(t[7], 45, 55);
            t[8] = tile("BMS_Vmin", 2, Rate::Normal);
            lo(t[8], 3.30f, 3.00f);
            t[9] = tile("speed", 0, Rate::Fast);
            t[10] = tile("uaux", 1, Rate::Slow);
            lo(t[10], 12.0f, 11.5f);
            t[11] = tile("opmode", 0, Rate::Normal);
            lbl(t[0], "POWER");
            lbl(t[1], "SPEED");
            lbl(t[2], "SOC");
            lbl(t[3], "PACK V");
            lbl(t[4], "PACK A");
            lbl(t[5], "MOTOR");
            lbl(t[6], "INVERTER");
            lbl(t[7], "CELL T MAX");
            lbl(t[8], "CELL V MIN");
            lbl(t[9], "MOTOR RPM");
            lbl(t[10], "12V");
            lbl(t[11], "MODE");
            break;
        }
        case 1: {
            p.type = PageType::Grid;
            setName(p, "BATTERY");
            t[0] = tile("SOC", 0, Rate::Slow);
            lo(t[0], 20, 10);
            t[1] = tile("udc", 1, Rate::Normal);
            t[2] = tile("idc", 0, Rate::Fast);
            t[3] = tile("power", 1, Rate::Fast);
            t[4] = tile("BMS_Vmin", 3, Rate::Normal);
            lo(t[4], 3.30f, 3.00f);
            t[5] = tile("BMS_Vmax", 3, Rate::Normal);
            hi(t[5], 4.15f, 4.20f);
            t[6] = tile("deltaV", 3, Rate::Normal);
            hi(t[6], 0.05f, 0.10f);
            t[7] = tile("KWh", 1, Rate::Slow);
            t[8] = tile("BMS_Tmin", 0, Rate::Slow);
            lo(t[8], 5, 0);
            t[9] = tile("BMS_Tmax", 0, Rate::Slow);
            hi(t[9], 45, 55);
            t[10] = tile("BMS_ChargeLim", 0, Rate::Slow);
            t[11] = tile("BMS_Isolation", 0, Rate::Slow);
            lo(t[11], 500000, 200000);
            lbl(t[0], "SOC");
            lbl(t[1], "PACK V");
            lbl(t[2], "PACK A");
            lbl(t[3], "POWER");
            lbl(t[4], "CELL V MIN");
            lbl(t[5], "CELL V MAX");
            lbl(t[6], "CELL DELTA");
            lbl(t[7], "ENERGY");
            lbl(t[8], "CELL T MIN");
            lbl(t[9], "CELL T MAX");
            lbl(t[10], "CHG LIMIT");
            lbl(t[11], "ISOLATION");
            break;
        }
        default: {
            p.type = PageType::Grid;
            setName(p, "CHARGE");
            t[0] = tile("chgtyp", 0, Rate::Slow);
            t[1] = tile("PlugDet", 0, Rate::Slow);
            t[2] = tile("PilotLim", 0, Rate::Slow);
            t[3] = tile("CableLim", 0, Rate::Slow);
            t[4] = tile("AC_Volts", 0, Rate::Normal);
            t[5] = tile("AC_Amps", 1, Rate::Normal);
            t[6] = tile("ChgTemp", 0, Rate::Slow);
            hi(t[6], 70, 85);
            t[7] = tile("BMS_ChargeLim", 0, Rate::Slow);
            t[8] = tile("SOC", 0, Rate::Slow);
            t[9] = tile("udc", 1, Rate::Normal);
            t[10] = tile("idc", 1, Rate::Normal);
            t[11] = tile("ChgT", 0, Rate::Slow);
            lbl(t[0], "CHARGE TYPE");
            lbl(t[1], "PLUG");
            lbl(t[2], "PILOT LIMIT");
            lbl(t[3], "CABLE LIMIT");
            lbl(t[4], "AC VOLTS");
            lbl(t[5], "AC AMPS");
            lbl(t[6], "CHARGER T");
            lbl(t[7], "CHG LIMIT");
            lbl(t[8], "SOC");
            lbl(t[9], "PACK V");
            lbl(t[10], "PACK A");
            lbl(t[11], "CHG TIME");
            break;
        }
    }
}

void configDefaults(DashConfig& c) {
    std::memset(&c, 0, sizeof(c));
    c.settings.nodeId = 3;
    c.settings.listenOnly = 0;
    c.settings.editLockMoving = 1;
    c.settings.showFps = 0;
    c.settings.maxRequestsPerSec = 100;
    const ParamInfo* v = findParamByName("Veh_Speed");
    c.settings.movingParamId = v ? v->id : 0;
    c.settings.movingThreshold = 3.0f;
    c.settings.brightness = 100;
    for (int i = 0; i < kPages; ++i) pageDefaults(c, i);
    configSeal(c);
}

void tileForParam(TileCfg& t, uint16_t paramId) {
    float rmin = t.rangeMin, rmax = t.rangeMax;
    t = TileCfg{};
    t.paramId = paramId;
    t.decimals = -1;
    t.rate = Rate::Normal;
    t.rangeMin = rmin;
    t.rangeMax = rmax;
}

uint32_t crc32(const void* data, size_t len) {
    const uint8_t* p = static_cast<const uint8_t*>(data);
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0; i < len; ++i) {
        crc ^= p[i];
        for (int k = 0; k < 8; ++k) crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
    }
    return ~crc;
}

void configSeal(DashConfig& c) {
    c.magic = kConfigMagic;
    c.version = kConfigVersion;
    c.size = sizeof(DashConfig);
    c.crc = crc32(&c, offsetof(DashConfig, crc));
}

bool configValid(const DashConfig& c) {
    if (c.magic != kConfigMagic || c.version != kConfigVersion || c.size != sizeof(DashConfig)) return false;
    if (c.crc != crc32(&c, offsetof(DashConfig, crc))) return false;
    if (c.settings.nodeId == 0 || c.settings.nodeId > 127) return false;
    if (c.settings.brightness < kMinBrightness || c.settings.brightness > 100) return false;
    return true;
}

// configLoad's v1 upgrade relies on this layout: header, Settings, pages, crc, with no padding.
static_assert(offsetof(DashConfig, settings) == 8, "config header layout");
static_assert(offsetof(DashConfig, pages) == 8 + sizeof(Settings), "config settings layout");
static_assert(offsetof(Settings, brightness) == 12 && sizeof(Settings) == 16, "v1 Settings was 12 bytes");

bool configLoad(const void* blob, size_t len, DashConfig& out) {
    // v1 was the same layout without the 4 bytes at the end of Settings.
    constexpr size_t kAdded = sizeof(Settings) - offsetof(Settings, brightness);
    constexpr size_t kSetV1 = offsetof(DashConfig, settings) + offsetof(Settings, brightness);
    constexpr size_t kLenV1 = sizeof(DashConfig) - kAdded;
    if (len == sizeof(DashConfig)) {
        std::memcpy(&out, blob, len);
        return configValid(out);
    }
    if (len != kLenV1) return false;
    const auto* b = static_cast<const uint8_t*>(blob);
    uint32_t magic, crc;
    uint16_t version, size;
    std::memcpy(&magic, b, 4);
    std::memcpy(&version, b + 4, 2);
    std::memcpy(&size, b + 6, 2);
    std::memcpy(&crc, b + kLenV1 - 4, 4);
    if (magic != kConfigMagic || version != 1 || size != kLenV1 || crc != crc32(b, kLenV1 - 4)) return false;
    DashConfig c;
    std::memset(&c, 0, sizeof(c));
    std::memcpy(&c, b, kSetV1);
    std::memcpy(reinterpret_cast<uint8_t*>(&c) + kSetV1 + kAdded, b + kSetV1, kLenV1 - 4 - kSetV1);
    c.settings.brightness = 100;
    configSeal(c);
    if (!configValid(c)) return false;
    out = c;
    return true;
}

uint16_t ratePeriodMs(Rate r) {
    switch (r) {
        case Rate::Fast: return 100;
        case Rate::Normal: return 250;
        default: return 1000;
    }
}

const char* rateName(Rate r) {
    switch (r) {
        case Rate::Fast: return "FAST 10 Hz";
        case Rate::Normal: return "NORMAL 4 Hz";
        default: return "SLOW 1 Hz";
    }
}

static uint32_t staleAfterMs(const TileCfg& t) {
    return 3u * ratePeriodMs(t.rate) + 500u;
}

TileState evalTile(const TileCfg& t, const SignalStore& store, uint32_t nowMs) {
    if (t.paramId == 0) return TileState::Empty;
    const Signal* s = store.get(t.paramId);
    if (!s || s->unsupported || !s->valid) return TileState::NoData;
    if (store.stale(t.paramId, nowMs, staleAfterMs(t))) return TileState::Stale;
    float v = s->value;
    if (((t.limits & kAlarmHi) && v >= t.alarmHi) || ((t.limits & kAlarmLo) && v <= t.alarmLo))
        return TileState::Alarm;
    if (((t.limits & kWarnHi) && v >= t.warnHi) || ((t.limits & kWarnLo) && v <= t.warnLo))
        return TileState::Warn;
    return TileState::Normal;
}

const char* tileLabel(const TileCfg& t) {
    if (t.label[0]) return t.label;
    const ParamInfo* p = findParam(t.paramId);
    return p ? p->name : "";
}

const char* tileUnit(const TileCfg& t) {
    const ParamInfo* p = findParam(t.paramId);
    return p ? p->unit : "";
}

void formatValue(const TileCfg& t, const SignalStore& store, uint32_t nowMs, char* buf, int len) {
    TileState st = evalTile(t, store, nowMs);
    if (st == TileState::Empty) {
        std::snprintf(buf, len, " ");
        return;
    }
    const Signal* s = store.get(t.paramId);
    if (st == TileState::NoData) {
        std::snprintf(buf, len, (s && s->unsupported) ? "N/A" : "---");
        return;
    }
    if (st == TileState::Stale) {
        std::snprintf(buf, len, "---");
        return;
    }
    const ParamInfo* p = findParam(t.paramId);
    if (p && p->enums) {
        enumText(*p, (int32_t)std::lround(s->value), buf, len);
        return;
    }
    int dec = t.decimals;
    float a = std::fabs(s->value);
    if (dec < 0) dec = a >= 100.0f ? 0 : (a >= 10.0f ? 1 : 2);
    if (dec > 4) dec = 4;
    if (a >= 1e6f) {
        std::snprintf(buf, len, "%.1fM", s->value / 1e6f);
    } else if (a >= 1e5f) {
        std::snprintf(buf, len, "%.0fk", s->value / 1e3f);
    } else {
        std::snprintf(buf, len, "%.*f", dec, s->value);
    }
}

}  // namespace dash
