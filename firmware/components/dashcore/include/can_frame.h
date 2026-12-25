#pragma once
#include <cstdint>

namespace dash {

struct CanFrame {
    uint32_t id = 0;
    uint8_t len = 0;
    bool extended = false;
    uint8_t data[8] = {0};
};

}  // namespace dash
