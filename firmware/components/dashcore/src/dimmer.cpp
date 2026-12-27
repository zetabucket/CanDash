#include "dimmer.h"

#include <cmath>

namespace dash {

void Dimmer::set(int percent) {
    if (percent < 1) percent = 1;
    if (percent > 100) percent = 100;
    pct_ = percent;
    // The slider is in perceived (luminance) terms; panels follow roughly gamma 2.2, so the
    // channel value scale is percent^(1/2.2). 50 % on the slider is about half as bright.
    scale_ = std::pow(percent / 100.0f, 1.0f / 2.2f);
    for (int i = 0; i < 32; ++i) {
        uint16_t v = (uint16_t)std::lround(i * scale_);
        r_[i] = (uint16_t)(v << 11);
        b_[i] = v;
    }
    for (int i = 0; i < 64; ++i) g_[i] = (uint16_t)((uint16_t)std::lround(i * scale_) << 5);
}

void Dimmer::apply(uint16_t* px, size_t n) const {
    if (pct_ >= 100) return;
    for (size_t i = 0; i < n; ++i) {
        uint16_t v = px[i];
        px[i] = r_[v >> 11] | g_[(v >> 5) & 63] | b_[v & 31];
    }
}

}  // namespace dash
