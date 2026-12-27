// ZombieVerter limit watch: compares live values with the limit settings the ZombieVerter itself
// is configured with (udclim, idcmax, tmphsmax, ...), read back over SDO. The UI flashes the
// whole screen red at 1 Hz while any value is past its limit.
//
// Indicator only. The ZombieVerter enforces these limits itself (derating, cut-back); the dash
// just makes a breach impossible to miss. A rule is skipped while its value or its limit is
// unknown or stale, so in listen-only mode (no SDO) nothing is checked.
#pragma once
#include <cstdint>

#include "signal_store.h"

namespace dash {

struct LimitRule {
    uint16_t valueId;   // live value, e.g. udc
    uint16_t limitId;   // ZombieVerter setting, e.g. udclim
    bool above;         // true: breach when value > limit; false: when value < limit
    float hysteresis;   // must come back inside by this much (value units) to clear
};

constexpr int kLimitRuleCount = 11;
extern const LimitRule kLimitRules[kLimitRuleCount];

struct LimitBreach {
    const LimitRule* rule = nullptr;
    float value = 0;
    float limit = 0;
};

class LimitWatch {
public:
    static constexpr uint32_t kValueStaleMs = 2000;   // values are polled at 2 Hz or faster
    static constexpr uint32_t kLimitStaleMs = 10000;  // limits are polled every 2 s
    // Re-evaluate every rule. Returns the number of active breaches.
    int update(const SignalStore& s, uint32_t nowMs);
    int count() const { return n_; }
    const LimitBreach& breach(int i) const { return list_[i]; }
    void reset();

private:
    bool active_[kLimitRuleCount] = {};
    LimitBreach list_[kLimitRuleCount];
    int n_ = 0;
};

// Effective limit for a rule. idcmin is the regen current limit; it is used as a negative
// current whichever sign it is stored with.
float limitValue(const LimitRule& r, float stored);

}  // namespace dash
