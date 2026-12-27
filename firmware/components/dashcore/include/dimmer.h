// Software display dimming for panels whose backlight can only be switched on or off.
// The Waveshare ESP32-S3-Touch-LCD-7 drives its backlight from a CH422G expander output (EXIO2),
// so there is no PWM: dimming is done by scaling every RGB565 pixel on its way to the panel.
// That lowers the drawn image, not the backlight, so blacks stay at the panel's own leakage level.
#pragma once
#include <cstddef>
#include <cstdint>

namespace dash {

class Dimmer {
public:
    Dimmer() { set(100); }
    // percent = perceived brightness, clamped to 1..100. 100 turns scaling off (zero cost).
    void set(int percent);
    int percent() const { return pct_; }
    bool active() const { return pct_ < 100; }
    // Scale n RGB565 pixels (native byte order, LV_COLOR_16_SWAP 0) in place.
    void apply(uint16_t* px, size_t n) const;
    // Value scale actually applied to each channel, 0..1 (gamma-corrected from percent).
    float scale() const { return scale_; }

private:
    int pct_ = 100;
    float scale_ = 1.0f;
    uint16_t r_[32], g_[64], b_[32];
};

}  // namespace dash
