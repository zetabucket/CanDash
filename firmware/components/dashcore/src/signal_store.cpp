#include "signal_store.h"

#include <algorithm>

namespace dash {

SignalStore::SignalStore() {
    n_ = std::min(kParamCount, (int)(sizeof(ids_) / sizeof(ids_[0])));
    for (int i = 0; i < n_; ++i) ids_[i] = kParams[i].id;
    std::sort(ids_, ids_ + n_);
}

int SignalStore::indexOf(uint16_t id) const {
    const uint16_t* it = std::lower_bound(ids_, ids_ + n_, id);
    if (it == ids_ + n_ || *it != id) return -1;
    return (int)(it - ids_);
}

Signal* SignalStore::get(uint16_t id) {
    int i = indexOf(id);
    return i < 0 ? nullptr : &sig_[i];
}

const Signal* SignalStore::get(uint16_t id) const {
    int i = indexOf(id);
    return i < 0 ? nullptr : &sig_[i];
}

void SignalStore::set(uint16_t id, float value, uint32_t nowMs, SignalSource src) {
    Signal* s = get(id);
    if (!s) return;
    s->value = value;
    s->raw = (int32_t)value;
    s->updatedMs = nowMs;
    s->updates++;
    s->valid = true;
    s->unsupported = false;
    s->source = src;
}

void SignalStore::markUnsupported(uint16_t id) {
    if (Signal* s = get(id)) s->unsupported = true;
}

bool SignalStore::stale(uint16_t id, uint32_t nowMs, uint32_t maxAgeMs) const {
    const Signal* s = get(id);
    if (!s || !s->valid) return true;
    return (uint32_t)(nowMs - s->updatedMs) > maxAgeMs;
}

}  // namespace dash
