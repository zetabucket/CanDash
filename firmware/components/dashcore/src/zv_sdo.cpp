#include "zv_sdo.h"

namespace dash {

static constexpr uint32_t kSdoReqBase = 0x600;
static constexpr uint32_t kSdoRepBase = 0x580;
static constexpr uint16_t kIndexParamUid = 0x2100;

bool sdoTxAllowed(const CanFrame& f, uint8_t nodeId) {
    if (f.extended || f.len != 8) return false;
    if (nodeId == 0 || nodeId > 127) return false;
    if (f.id != kSdoReqBase + nodeId) return false;
    if (f.data[0] != kSdoCmdRead) return false;  // upload request only, never download/write
    uint16_t index = (uint16_t)(f.data[1] | (f.data[2] << 8));
    if ((index & 0xFF00) != kIndexParamUid) return false;  // parameter-by-id only (no map, no commands)
    for (int i = 4; i < 8; ++i)
        if (f.data[i] != 0) return false;
    return true;
}

void SdoPoller::clear() {
    nSubs_ = 0;
}

void SdoPoller::subscribe(uint16_t paramId, uint16_t periodMs) {
    if (periodMs == 0) return;
    for (int i = 0; i < nSubs_; ++i) {
        if (subs_[i].id == paramId) {
            if (periodMs < subs_[i].periodMs) subs_[i].periodMs = periodMs;
            return;
        }
    }
    if (nSubs_ >= kMaxSubs) return;
    subs_[nSubs_++] = Sub{paramId, periodMs, 0, false};
}

bool SdoPoller::poll(uint32_t nowMs, CanFrame& out) {
    if (outstanding_) {
        if ((uint32_t)(nowMs - sentMs_) < cfg_.replyTimeoutMs) return false;
        outstanding_ = false;
        stats_.timeouts++;
        if (misses_ < 255) misses_++;
        if (misses_ >= cfg_.offlineAfterMisses) link_ = LinkState::NoResponse;
    }
    if (nSubs_ == 0) return false;

    uint32_t spacing = cfg_.maxRequestsPerSec ? 1000u / cfg_.maxRequestsPerSec : 1000u;
    if (spacing == 0) spacing = 1;
    if (link_ == LinkState::NoResponse && spacing < cfg_.offlineProbeMs) spacing = cfg_.offlineProbeMs;
    if (anyTx_ && (uint32_t)(nowMs - lastTxMs_) < spacing) return false;

    // Most overdue live subscription.
    int best = -1;
    int32_t bestLate = -1;
    for (int i = 0; i < nSubs_; ++i) {
        if (subs_[i].dead) continue;
        int32_t late = (int32_t)(nowMs - subs_[i].dueMs);
        if (late >= 0 && late > bestLate) {
            bestLate = late;
            best = i;
        }
    }
    if (best < 0) return false;

    Sub& s = subs_[best];
    s.dueMs = nowMs + s.periodMs;

    out = CanFrame{};
    out.id = kSdoReqBase + cfg_.nodeId;
    out.len = 8;
    uint16_t index = kIndexParamUid | (s.id >> 8);
    out.data[0] = kSdoCmdRead;
    out.data[1] = index & 0xFF;
    out.data[2] = index >> 8;
    out.data[3] = s.id & 0xFF;

    outstanding_ = true;
    outId_ = s.id;
    sentMs_ = nowMs;
    lastTxMs_ = nowMs;
    anyTx_ = true;
    stats_.requests++;
    return true;
}

bool SdoPoller::onFrame(const CanFrame& f, uint32_t nowMs, SignalStore& store) {
    if (f.extended || f.id != kSdoRepBase + cfg_.nodeId) return false;
    if (f.len != 8) {
        stats_.stray++;
        return true;
    }
    uint16_t index = (uint16_t)(f.data[1] | (f.data[2] << 8));
    uint16_t id = (uint16_t)(((index & 0xFF) << 8) | f.data[3]);
    // Another SDO client on the bus (e.g. the web UI in CAN mode) gets replies on the same ID.
    // Only accept the reply to our own outstanding request.
    if (!outstanding_ || (index & 0xFF00) != kIndexParamUid || id != outId_) {
        stats_.stray++;
        return true;
    }
    int32_t data = (int32_t)((uint32_t)f.data[4] | ((uint32_t)f.data[5] << 8) | ((uint32_t)f.data[6] << 16) |
                             ((uint32_t)f.data[7] << 24));
    outstanding_ = false;
    misses_ = 0;
    link_ = LinkState::Ok;
    stats_.lastRoundTripMs = nowMs - sentMs_;

    if (f.data[0] == kSdoCmdReadReply) {
        stats_.replies++;
        store.set(id, (float)data / 32.0f, nowMs, SignalSource::Sdo);
    } else if (f.data[0] == kSdoCmdAbort) {
        stats_.aborts++;
        if ((uint32_t)data == kSdoAbortNoIndex) {
            store.markUnsupported(id);
            for (int i = 0; i < nSubs_; ++i)
                if (subs_[i].id == id) subs_[i].dead = true;
        }
    } else {
        stats_.stray++;
    }
    return true;
}

}  // namespace dash
