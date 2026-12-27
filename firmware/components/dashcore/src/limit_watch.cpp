#include "limit_watch.h"

#include <cmath>

namespace dash {

// value id, limit id, above, hysteresis
const LimitRule kLimitRules[kLimitRuleCount] = {
    {2006, 20, true, 2.0f},       // udc > udclim
    {2006, 19, false, 2.0f},      // udc < udcmin
    {2012, 21, true, 5.0f},       // idc > idcmax
    {2012, 22, false, 5.0f},      // idc < idcmin (regen)
    {2016, 15, true, 100.0f},     // speed (motor rpm) > revlim
    {2028, 23, true, 2.0f},       // tmphs > tmphsmax
    {2029, 24, true, 2.0f},       // tmpm > tmpmmax
    {2085, 93, true, 0.01f},      // BMS_Vmax > BMS_VmaxLimit
    {2084, 92, false, 0.01f},     // BMS_Vmin < BMS_VminLimit
    {2087, 95, true, 1.0f},       // BMS_Tmax > BMS_TmaxLimit
    {2086, 94, false, 1.0f},      // BMS_Tmin < BMS_TminLimit
};

float limitValue(const LimitRule& r, float stored) {
    if (r.limitId == 22) return -std::fabs(stored);
    return stored;
}

void LimitWatch::reset() {
    for (bool& a : active_) a = false;
    n_ = 0;
}

int LimitWatch::update(const SignalStore& s, uint32_t nowMs) {
    n_ = 0;
    for (int i = 0; i < kLimitRuleCount; ++i) {
        const LimitRule& r = kLimitRules[i];
        const Signal* v = s.get(r.valueId);
        const Signal* l = s.get(r.limitId);
        if (!v || !l || v->unsupported || l->unsupported || s.stale(r.valueId, nowMs, kValueStaleMs) ||
            s.stale(r.limitId, nowMs, kLimitStaleMs)) {
            active_[i] = false;  // unknown is not a breach: fail quiet, the ZV still protects itself
            continue;
        }
        float lim = limitValue(r, l->value);
        float x = v->value;
        bool past = r.above ? x > lim : x < lim;
        bool inside = r.above ? x <= lim - r.hysteresis : x >= lim + r.hysteresis;
        if (past) active_[i] = true;
        else if (inside) active_[i] = false;
        if (active_[i]) list_[n_++] = LimitBreach{&r, x, lim};
    }
    return n_;
}

}  // namespace dash
