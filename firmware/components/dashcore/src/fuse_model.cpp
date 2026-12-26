#include "fuse_model.h"

#include <cmath>

namespace dash {

void FuseModel::update(float amps, float dtS) {
    if (dtS <= 0) return;
    float x = (amps / p_.ithA) * (amps / p_.ithA);
    for (int k = 0; k < 3; ++k) th_[k] += (p_.a[k] * x - th_[k]) * (1 - std::exp(-dtS / p_.tauS[k]));
}

float FuseModel::adiabaticI2t() const {
    float s = 0;
    for (int k = 0; k < 3; ++k) s += p_.a[k] / p_.tauS[k];
    return p_.ithA * p_.ithA / s;
}

float FuseModel::heatAfter(float x, float t) const {
    float h = 0;
    for (int k = 0; k < 3; ++k) h += p_.a[k] * x + (th_[k] - p_.a[k] * x) * std::exp(-t / p_.tauS[k]);
    return h;
}

float FuseModel::secondsToMelt(float amps) const {
    if (heat() >= 1) return 0;
    float x = (amps / p_.ithA) * (amps / p_.ithA);
    if (x <= 1) return -1;  // settles at x <= 1: never reaches the melt threshold
    float lo = 0, hi = 1e-3f;
    while (heatAfter(x, hi) < 1) {
        lo = hi;
        hi *= 4;
        if (hi > 1e6f) return -1;
    }
    for (int i = 0; i < 40; ++i) {
        float m = 0.5f * (lo + hi);
        if (heatAfter(x, m) >= 1) hi = m;
        else lo = m;
    }
    return hi;
}

}  // namespace dash
