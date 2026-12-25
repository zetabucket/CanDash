// Read-only SDO client for the ZombieVerter (libopeninv CanSdo).
//
// Request  (dash -> ZV): ID 0x600+node, [0x40, idx_lo, idx_hi, sub, 0,0,0,0]
// Reply    (ZV -> dash): ID 0x580+node, [0x43, idx_lo, idx_hi, sub, value int32 LE]  value = fixed point x32
// Abort    (ZV -> dash): ID 0x580+node, [0x80, idx_lo, idx_hi, sub, abort code LE]
// Index 0x2100 | (paramId >> 8), subindex paramId & 0xFF  looks a parameter up by its unique id.
//
// Interlock: this class can only build upload (read) requests, and sdoTxAllowed() is the gate the
// CAN driver applies to EVERY outgoing frame. A download (write, cmd 0x22/0x23), any other ID, or
// any other index is refused there, so a bug in the UI or poller cannot change a ZombieVerter
// parameter, command a contactor or save to flash.
#pragma once
#include <cstdint>

#include "can_frame.h"
#include "signal_store.h"

namespace dash {

constexpr uint8_t kSdoCmdRead = 0x40;
constexpr uint8_t kSdoCmdReadReply = 0x43;
constexpr uint8_t kSdoCmdAbort = 0x80;
constexpr uint32_t kSdoAbortNoIndex = 0x06020000;

// The one and only TX gate. True only for an expedited SDO *read* of a parameter by unique id.
bool sdoTxAllowed(const CanFrame& f, uint8_t nodeId);

enum class LinkState : uint8_t { Idle, Ok, NoResponse };

struct SdoStats {
    uint32_t requests = 0, replies = 0, timeouts = 0, aborts = 0, stray = 0;
    uint32_t lastRoundTripMs = 0;
};

class SdoPoller {
public:
    struct Config {
        uint8_t nodeId = 3;                 // ZombieVerter is fixed at node 3 (0x603 / 0x583)
        uint16_t maxRequestsPerSec = 100;   // ~4.5 % load on a 500 kbit/s bus incl. replies
        uint16_t replyTimeoutMs = 50;
        uint8_t offlineAfterMisses = 5;     // consecutive timeouts before link = NoResponse
        uint16_t offlineProbeMs = 500;      // request spacing while NoResponse (don't flood a dead bus)
    };

    static constexpr int kMaxSubs = 64;

    void setConfig(const Config& c) { cfg_ = c; }
    const Config& config() const { return cfg_; }

    // Rebuild the poll list: call clear(), then subscribe() for every visible tile.
    void clear();
    void subscribe(uint16_t paramId, uint16_t periodMs);  // keeps the faster period on duplicates

    // Call every 1..5 ms. Returns true and fills `out` when a request should go on the bus.
    bool poll(uint32_t nowMs, CanFrame& out);
    // Feed every received frame. Returns true if it was an SDO reply for this node.
    bool onFrame(const CanFrame& f, uint32_t nowMs, SignalStore& store);

    LinkState link() const { return link_; }
    const SdoStats& stats() const { return stats_; }
    int subscriptionCount() const { return nSubs_; }

private:
    struct Sub {
        uint16_t id;
        uint16_t periodMs;
        uint32_t dueMs;
        bool dead;  // ZombieVerter said the id does not exist
    };
    Config cfg_;
    Sub subs_[kMaxSubs];
    int nSubs_ = 0;
    bool outstanding_ = false;
    uint16_t outId_ = 0;
    uint32_t sentMs_ = 0;
    uint32_t lastTxMs_ = 0;
    bool anyTx_ = false;
    uint8_t misses_ = 0;
    LinkState link_ = LinkState::Idle;
    SdoStats stats_;
};

}  // namespace dash
