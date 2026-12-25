// ZombieVerter parameter/value catalogue (generated table lives in params_table.cpp).
#pragma once
#include <cstdint>

namespace dash {

enum class ParamKind : uint8_t { Value, Setting };

struct EnumItem {
    int32_t value;
    const char* name;
};

struct ParamInfo {
    uint16_t id;            // ZombieVerter unique parameter id (SDO 0x2100|id>>8, sub id&0xFF)
    const char* name;
    const char* unit;
    const char* category;   // "Values" for live values, else the ZombieVerter settings category
    ParamKind kind;
    const EnumItem* enums;  // nullptr unless the value is an enumeration
    uint8_t enumCount;
    bool bitfield;          // enum values are flags that can be OR'ed together
};

extern const ParamInfo kParams[];
extern const int kParamCount;
extern const char* const kZvFirmwareVersion;

const ParamInfo* findParam(uint16_t id);
const ParamInfo* findParamByName(const char* name);

// Text for an enumerated value, e.g. opmode 1 -> "Run". Writes into buf, returns buf.
// Bitfields print the set flags joined by '+'. Unknown values print the number.
const char* enumText(const ParamInfo& p, int32_t value, char* buf, int len);

}  // namespace dash
