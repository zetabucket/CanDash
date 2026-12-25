#include "params_table.h"

#include <cstdio>
#include <cstring>

namespace dash {

const ParamInfo* findParam(uint16_t id) {
    for (int i = 0; i < kParamCount; ++i)
        if (kParams[i].id == id) return &kParams[i];
    return nullptr;
}

const ParamInfo* findParamByName(const char* name) {
    for (int i = 0; i < kParamCount; ++i)
        if (std::strcmp(kParams[i].name, name) == 0) return &kParams[i];
    return nullptr;
}

const char* enumText(const ParamInfo& p, int32_t value, char* buf, int len) {
    if (len <= 0) return buf;
    buf[0] = 0;
    if (!p.enums) {
        std::snprintf(buf, len, "%ld", (long)value);
        return buf;
    }
    for (int i = 0; i < p.enumCount; ++i) {
        if (p.enums[i].value == value) {
            std::snprintf(buf, len, "%s", p.enums[i].name);
            return buf;
        }
    }
    if (p.bitfield && value > 0) {
        int used = 0;
        int32_t rest = value;
        for (int i = 0; i < p.enumCount && used < len - 1; ++i) {
            int32_t v = p.enums[i].value;
            if (v > 0 && (value & v) == v) {
                used += std::snprintf(buf + used, len - used, "%s%s", used ? "+" : "", p.enums[i].name);
                rest &= ~v;
            }
        }
        if (rest == 0 && used > 0) return buf;
    }
    std::snprintf(buf, len, "%ld", (long)value);
    return buf;
}

}  // namespace dash
