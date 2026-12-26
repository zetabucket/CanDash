// Fuse heating estimate for the dash: a two-node thermal model of the main HV fuse, driven by
// pack current, that reports how close the element is to melting (0 = cold, 1 = predicted melt).
//
// INDICATOR ONLY. The fuse is the protection; this is a guess about it. It is fed by SDO samples
// at 10 Hz, so it cannot see short current peaks between samples, and it knows nothing about the
// fuse's real temperature, ambient, age or previous overloads. Never use it to decide anything
// that protects the car.
//
// Model: three thermal nodes (element, element+filler, body/terminals),
// theta = sum theta_k, d(theta_k)/dt = (a_k * (I/Ith)^2 - theta_k) / tau_k, sum a_k = 1, melt at
// theta = 1. Steady current at or below Ith settles at theta <= 1, so it never melts. For a short
// pulse theta grows as I^2 t / (Ith^2 / sum(a_k/tau_k)), so the adiabatic limit is the melting I^2 t.
#pragma once

namespace dash {

// Littelfuse 30EV series (500 V DC, 30 kA). Datasheet time-current table, series-wide:
// minimum melting time at 200 % In 1 s, 300 % 0.2 s, 500 % 0.05 s; at 100 % at least 4 h.
// Constants are fitted so every predicted melt time is 5-30 % inside that MINIMUM curve (the
// estimate errs early), with Ith = rated current (never melts at or below it) and an adiabatic
// limit of 91 % of the typical melting I^2t. Nodes: fast (element), mid (element + filler),
// slow (body and terminals).
struct FuseParams {
    const char* name;
    float ithA;
    float a[3];
    float tauS[3];
};

// 30EV300: typical melting I^2t 101,000 A^2s. Model: 600 A 0.85 s, 900 A 0.17 s, 1500 A 0.046 s,
// 330 A about 160 s, 310 A about 470 s. Adiabatic 91,900 A^2s.
constexpr FuseParams kFuse30EV300 = {"30EV300", 300, {0.13f, 0.57f, 0.30f}, {0.1585f, 3.608f, 300.0f}};
// 30EV200: typical melting I^2t 32,000 A^2s. Model: 400 A 0.84 s, 600 A 0.18 s, 1000 A 0.036 s,
// 220 A about 160 s, 205 A about 550 s. Adiabatic 29,100 A^2s.
constexpr FuseParams kFuse30EV200 = {"30EV200", 200, {0.07f, 0.63f, 0.30f}, {0.0623f, 2.512f, 300.0f}};
// The car's main HV fuse
inline constexpr const FuseParams& kMainFuse = kFuse30EV300;

class FuseModel {
public:
    explicit FuseModel(const FuseParams& p = kMainFuse) : p_(p) {}
    void reset() { th_[0] = th_[1] = th_[2] = 0; }
    // Advance by dt seconds at current `amps` (sign ignored). Exact for constant current over dt.
    void update(float amps, float dtS);
    // Accumulated heat as a fraction of the melt threshold (1.0 = predicted melt).
    float heat() const { return th_[0] + th_[1] + th_[2]; }
    // Equivalent accumulated I^2t (A^2s): heat x the model's adiabatic melting I^2t.
    float i2tEquivalent() const { return heat() * adiabaticI2t(); }
    float adiabaticI2t() const;
    // Seconds until predicted melt if `amps` holds from now; negative if it never melts.
    float secondsToMelt(float amps) const;
    const FuseParams& params() const { return p_; }

private:
    float heatAfter(float x, float t) const;
    FuseParams p_;
    float th_[3] = {0, 0, 0};
};

}  // namespace dash
