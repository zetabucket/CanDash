// Screen layout and per-tile settings. Plain-old-data so it can be stored as one NVS blob.
#pragma once
#include <cstddef>
#include <cstdint>

#include "signal_store.h"

namespace dash {

constexpr int kPages = 3;
constexpr int kSlots = 12;  // every page has 12 slots

// Drive page slot map: 0 = top bar graph, 1 = centre readout, 2..4 left column,
// 5..7 right column, 8..11 bottom row. Grid page: 12 equal tiles, 3 rows x 4.
enum class PageType : uint8_t { Drive = 0, Grid = 1 };
enum class Rate : uint8_t { Slow = 0, Normal = 1, Fast = 2 };  // 1 Hz, 4 Hz, 10 Hz

enum LimitFlags : uint8_t { kWarnLo = 1, kWarnHi = 2, kAlarmLo = 4, kAlarmHi = 8 };

struct TileCfg {
    uint16_t paramId;   // 0 = empty tile
    char label[14];     // "" = use parameter name
    int8_t decimals;    // -1 = auto
    Rate rate;
    uint8_t limits;     // LimitFlags
    uint8_t reserved;
    float warnLo, warnHi, alarmLo, alarmHi;
    float rangeMin, rangeMax;  // bar graph scale (slot 0 on Drive page)
};

struct PageCfg {
    PageType type;
    char name[11];
    TileCfg tiles[kSlots];
};

struct Settings {
    uint8_t nodeId;            // ZombieVerter SDO node (3)
    uint8_t listenOnly;        // 1 = never transmit; decode CAN-map frames only
    uint8_t editLockMoving;    // 1 = no layout edits while vehicle moving
    uint8_t showFps;           // 1 = frame rate on the status bar (was a reserved byte, so old layouts read 0)
    uint16_t maxRequestsPerSec;
    uint16_t movingParamId;    // Veh_Speed
    float movingThreshold;     // kph
    uint8_t brightness;        // display brightness, percent (kMinBrightness..100). Added in config v2.
    uint8_t reserved2[3];
};

constexpr uint8_t kMinBrightness = 10;

struct DashConfig {
    uint32_t magic;
    uint16_t version;
    uint16_t size;
    Settings settings;
    PageCfg pages[kPages];
    uint32_t crc;
};

constexpr uint32_t kConfigMagic = 0x44415348;  // "DASH"
constexpr uint16_t kConfigVersion = 2;

void configDefaults(DashConfig& c);
void pageDefaults(DashConfig& c, int page);
void tileForParam(TileCfg& t, uint16_t paramId);  // sensible defaults for a newly picked value
void configSeal(DashConfig& c);                    // fill magic/version/size/crc before saving
bool configValid(const DashConfig& c);             // check after loading
// Load a stored blob of `len` bytes into `out`. Accepts the current version, and upgrades a v1
// blob (no brightness byte) so a saved layout survives the firmware update. False = use defaults.
bool configLoad(const void* blob, size_t len, DashConfig& out);
uint32_t crc32(const void* data, size_t len);

uint16_t ratePeriodMs(Rate r);
const char* rateName(Rate r);

enum class TileState : uint8_t { Empty, NoData, Stale, Normal, Warn, Alarm };
TileState evalTile(const TileCfg& t, const SignalStore& store, uint32_t nowMs);

// Text for the tile's value: enum names, auto decimals, "---" when stale.
void formatValue(const TileCfg& t, const SignalStore& store, uint32_t nowMs, char* buf, int len);
const char* tileLabel(const TileCfg& t);
const char* tileUnit(const TileCfg& t);

}  // namespace dash
