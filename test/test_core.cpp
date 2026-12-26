// Unit tests for dashcore (no LVGL, no hardware). Focus: the CAN side can only ever read.
#include <cmath>
#include <cstdio>
#include <cstring>
#include <initializer_list>

#include "canmap_rx.h"
#include "dash_config.h"
#include "dash_poll.h"
#include "fuse_model.h"
#include "demo_zv.h"
#include "params_table.h"
#include "signal_store.h"
#include "zv_sdo.h"

using namespace dash;

static int fails = 0, checks = 0;
#define CHECK(c)                                                         \
    do {                                                                 \
        checks++;                                                        \
        if (!(c)) {                                                      \
            fails++;                                                     \
            std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c);     \
        }                                                                \
    } while (0)

static CanFrame reply(uint8_t cmd, uint16_t id, int32_t data) {
    CanFrame f;
    f.id = 0x583;
    f.len = 8;
    uint16_t idx = 0x2100 | (id >> 8);
    f.data[0] = cmd;
    f.data[1] = idx & 0xFF;
    f.data[2] = idx >> 8;
    f.data[3] = id & 0xFF;
    for (int i = 0; i < 4; ++i) f.data[4 + i] = (uint8_t)((uint32_t)data >> (8 * i));
    return f;
}

static void testRequestFormat() {
    SdoPoller p;
    p.subscribe(2017, 100);  // Veh_Speed = 0x7E1
    CanFrame f;
    CHECK(p.poll(0, f));
    CHECK(f.id == 0x603 && f.len == 8 && !f.extended);
    const uint8_t expect[8] = {0x40, 0x07, 0x21, 0xE1, 0, 0, 0, 0};
    CHECK(std::memcmp(f.data, expect, 8) == 0);
    CHECK(sdoTxAllowed(f, 3));
}

static void testTxGateRefusesEverythingElse() {
    CanFrame ok;
    ok.id = 0x603;
    ok.len = 8;
    ok.data[0] = 0x40;
    ok.data[1] = 0x07;
    ok.data[2] = 0x21;
    ok.data[3] = 0xE1;
    CHECK(sdoTxAllowed(ok, 3));
    // Every SDO download (write) command specifier, at every index.
    for (int cmd = 0; cmd < 256; ++cmd) {
        CanFrame f = ok;
        f.data[0] = (uint8_t)cmd;
        CHECK(sdoTxAllowed(f, 3) == (cmd == 0x40));
    }
    CanFrame f = ok;
    f.id = 0x604;  // other node
    CHECK(!sdoTxAllowed(f, 3));
    f = ok;
    f.extended = true;
    CHECK(!sdoTxAllowed(f, 3));
    f = ok;
    f.len = 4;
    CHECK(!sdoTxAllowed(f, 3));
    f = ok;
    f.data[1] = 0x00;  // index 0x2000 (by position) - not allowed, ids only
    f.data[2] = 0x20;
    CHECK(!sdoTxAllowed(f, 3));
    f = ok;
    f.data[2] = 0x30;  // 0x3000 CAN map TX
    f.data[1] = 0x00;
    CHECK(!sdoTxAllowed(f, 3));
    f = ok;
    f.data[2] = 0x50;  // 0x5002 commands (save, start, stop...)
    f.data[1] = 0x02;
    CHECK(!sdoTxAllowed(f, 3));
    f = ok;
    f.data[4] = 1;  // payload must be zero for a read
    CHECK(!sdoTxAllowed(f, 3));
    f = ok;
    f.id = 0x5B0;  // a normal data frame
    CHECK(!sdoTxAllowed(f, 3));
}

static void testReplyAndScaling() {
    SignalStore s;
    SdoPoller p;
    p.subscribe(2011, 100);  // power
    CanFrame f;
    CHECK(p.poll(0, f));
    CHECK(p.onFrame(reply(0x43, 2011, -1234 * 32 / 10), 5, s));  // -123.4 kW in s32fp (x32)
    const Signal* sig = s.get(2011);
    CHECK(sig && sig->valid);
    CHECK(std::fabs(sig->value - (-123.4f)) < 0.05f);
    CHECK(p.link() == LinkState::Ok);
    CHECK(p.stats().lastRoundTripMs == 5);
}

static void testStrayRepliesIgnored() {
    SignalStore s;
    SdoPoller p;
    p.subscribe(2011, 100);
    CanFrame f;
    // Unsolicited reply (another SDO client on the bus): must not update anything.
    CHECK(p.onFrame(reply(0x43, 2011, 999 * 32), 1, s));
    CHECK(!s.get(2011)->valid);
    CHECK(p.poll(10, f));
    // Reply for a different id while ours is outstanding.
    p.onFrame(reply(0x43, 2012, 5 * 32), 12, s);
    CHECK(!s.get(2012)->valid);
    CHECK(p.stats().stray == 2);
}

static void testRateLimitAndScheduling() {
    SdoPoller p;
    SdoPoller::Config c;
    c.maxRequestsPerSec = 50;  // 20 ms spacing
    p.setConfig(c);
    SignalStore s;
    for (uint16_t id : {2006, 2011, 2012, 2015, 2017}) p.subscribe(id, 100);
    int sent = 0;
    uint32_t last = 0;
    bool spacingOk = true;
    for (uint32_t t = 0; t < 1000; ++t) {
        CanFrame f;
        if (p.poll(t, f)) {
            if (sent && t - last < 20) spacingOk = false;
            last = t;
            sent++;
            uint16_t id = (uint16_t)(((f.data[1] | (f.data[2] << 8)) & 0xFF) << 8 | f.data[3]);
            p.onFrame(reply(0x43, id, 32), t + 2, s);
        }
    }
    CHECK(spacingOk);
    CHECK(sent >= 45 && sent <= 50);  // 5 ids at 10 Hz = 50/s, capped at 50/s
    for (uint16_t id : {2006, 2011, 2012, 2015, 2017}) CHECK(s.get(id)->updates >= 8);
}

static void testTimeoutAndOfflineBackoff() {
    SdoPoller p;
    SignalStore s;
    p.subscribe(2017, 100);
    int sent = 0;
    for (uint32_t t = 0; t < 5000; ++t) {
        CanFrame f;
        if (p.poll(t, f)) sent++;  // nobody answers
    }
    CHECK(p.link() == LinkState::NoResponse);
    // ~5 tries at 100 ms then one probe per 500 ms: far below the 100/s budget.
    CHECK(sent < 20);
    CHECK(p.stats().timeouts >= 5);
}

static void testAbortMarksUnsupported() {
    SdoPoller p;
    SignalStore s;
    p.subscribe(2017, 100);
    CanFrame f;
    CHECK(p.poll(0, f));
    p.onFrame(reply(0x80, 2017, (int32_t)0x06020000), 3, s);
    CHECK(s.get(2017)->unsupported);
    // Never asked again.
    bool again = false;
    for (uint32_t t = 4; t < 2000; ++t)
        if (p.poll(t, f)) again = true;
    CHECK(!again);
}

static void testCanMapDecode() {
    SignalStore s;
    CanFrame f;
    f.id = 0x5B0;
    f.len = 8;
    int16_t power = -125;  // -12.5 kW x10
    int16_t idc = 3456;    // 345.6 A x10
    uint16_t udc = 3421;   // 342.1 V x10
    f.data[0] = power & 0xFF;
    f.data[1] = (uint16_t)power >> 8;
    f.data[2] = idc & 0xFF;
    f.data[3] = idc >> 8;
    f.data[4] = udc & 0xFF;
    f.data[5] = udc >> 8;
    f.data[6] = 68;
    f.data[7] = 1;
    int n = canMapDecode(f, kDefaultCanMap, kDefaultCanMapCount, 100, s);
    CHECK(n == 5);
    CHECK(std::fabs(s.get(2011)->value + 12.5f) < 0.01f);
    CHECK(std::fabs(s.get(2012)->value - 345.6f) < 0.01f);
    CHECK(std::fabs(s.get(2006)->value - 342.1f) < 0.01f);
    CHECK(s.get(2015)->value == 68);
    CHECK(s.get(2002)->value == 1);
}

static void testConfig() {
    DashConfig c;
    configDefaults(c);
    CHECK(configValid(c));
    for (int p = 0; p < kPages; ++p)
        for (int i = 0; i < kSlots; ++i) CHECK(c.pages[p].tiles[i].paramId != 0);  // every default resolved
    c.pages[0].tiles[3].decimals = 2;
    CHECK(!configValid(c));  // CRC catches an unsealed change
    configSeal(c);
    CHECK(configValid(c));
    c.settings.nodeId = 0;
    configSeal(c);
    CHECK(!configValid(c));
    std::printf("DashConfig blob: %zu bytes\n", sizeof(DashConfig));
}

static void testTileStateAndFormat() {
    DashConfig c;
    configDefaults(c);
    SignalStore s;
    TileCfg t = c.pages[0].tiles[5];  // tmpm, warn 100, alarm 120
    char b[24];
    CHECK(evalTile(t, s, 0) == TileState::NoData);
    formatValue(t, s, 0, b, sizeof(b));
    CHECK(std::strcmp(b, "---") == 0);
    s.set(t.paramId, 74, 1000, SignalSource::Sdo);
    CHECK(evalTile(t, s, 1000) == TileState::Normal);
    s.set(t.paramId, 101, 1000, SignalSource::Sdo);
    CHECK(evalTile(t, s, 1000) == TileState::Warn);
    s.set(t.paramId, 125, 1000, SignalSource::Sdo);
    CHECK(evalTile(t, s, 1000) == TileState::Alarm);
    CHECK(evalTile(t, s, 1000 + 3 * 1000 + 501) == TileState::Stale);  // slow rate: 3 periods + 0.5 s

    TileCfg op = c.pages[0].tiles[11];  // opmode
    s.set(op.paramId, 2, 0, SignalSource::Sdo);
    formatValue(op, s, 0, b, sizeof(b));
    CHECK(std::strcmp(b, "Precharge") == 0);

    const ParamInfo* st = findParamByName("status");
    CHECK(st && st->bitfield);
    enumText(*st, 1 | 16, b, sizeof(b));
    CHECK(std::strcmp(b, "UdcLow+EmcyStop") == 0);

    const ParamInfo* le = findParamByName("lasterr");
    enumText(*le, 3, b, sizeof(b));
    CHECK(std::strcmp(b, "PRECHARGE") == 0);
}

static void testPollListBounded() {
    DashConfig c;
    configDefaults(c);
    SdoPoller p;
    for (int page = 0; page < kPages; ++page) {
        buildPollList(c, page, p);
        CHECK(p.subscriptionCount() <= kSlots + 4);
    }
}

// Demo source: the WLTC trace matches GTR 15, the model is plausible, and the in-process
// "ZombieVerter" only ever answers read requests, through the same poller path as live data.
static void testDemoWltp() {
    double d[4] = {0, 0, 0, 0};
    int edges[5] = {0, 590, 1023, 1478, 1801};
    float vmax = 0;
    for (int p = 0; p < 4; ++p)
        for (int i = edges[p]; i < edges[p + 1]; ++i) {
            d[p] += kWltc3b[i] * 0.1 / 3600;
            if (kWltc3b[i] * 0.1f > vmax) vmax = kWltc3b[i] * 0.1f;
        }
    CHECK(std::fabs(d[0] - 3.095) < 0.002 && std::fabs(d[1] - 4.756) < 0.002);
    CHECK(std::fabs(d[2] - 7.162) < 0.002 && std::fabs(d[3] - 8.254) < 0.002);
    CHECK(std::fabs(vmax - 131.3f) < 0.01f);
    CHECK(kWltc3b[0] == 0 && kWltc3b[kWltcSeconds] == 0);
    CHECK(std::strcmp(wltcPhase(100), "LOW") == 0 && std::strcmp(wltcPhase(1600), "EXTRA HIGH") == 0);

    DemoZv zv;
    float pmax = 0, pmin = 0;
    for (int t = 1; t <= kWltcSeconds; ++t) {
        zv.advanceTo((float)t);
        if (zv.powerKw > pmax) pmax = zv.powerKw;
        if (zv.powerKw < pmin) pmin = zv.powerKw;
    }
    CHECK(std::fabs(zv.distKm - 23.27f) < 0.1f);
    float whPerKm = zv.kwhUsed * 1000 / zv.distKm;
    CHECK(whPerKm > 110 && whPerKm < 220);       // typical small EV on WLTP
    CHECK(pmax > 40 && pmax < 120 && pmin < -10 && pmin >= -40.01f);
    CHECK(zv.soc < 85 && zv.soc > 70);
    CHECK(zv.tMotor > 35 && zv.tMotor < 110 && zv.tInv < 90);

    // SDO path: a read gets a reply that the real poller decodes; nothing else gets a reply.
    SdoPoller p;
    SignalStore st;
    p.subscribe(2017, 100);
    CanFrame req, rep;
    CHECK(p.poll(0, req));
    CHECK(zv.handle(req, rep));
    CHECK(rep.id == 0x583 && rep.data[0] == 0x43);
    CHECK(p.onFrame(rep, 5, st));
    CanFrame w = req;
    w.data[0] = 0x23;  // download (write) request
    CHECK(!zv.handle(w, rep));
    w = req;
    w.id = 0x604;
    CHECK(!zv.handle(w, rep));
    CanFrame unk = req;
    unk.data[3] = 0xFF;
    unk.data[1] = 0x7F;  // id 0x7FFF does not exist
    CHECK(zv.handle(unk, rep) && rep.data[0] == 0x80);
    zv.advanceTo(10);  // time going backwards restarts the cycle
    CHECK(zv.cycleTime() == 10 && zv.distKm < 0.1f);
}

// Fuse estimate: never predicts later than the 30EV minimum melting curve, adiabatic limit near
// the datasheet melting I2t, rated current never "melts", and it cools back down.
static void testFuseModel() {
    struct Case { const FuseParams* p; float i2t; };
    for (Case cs : {Case{&kFuse30EV300, 91910}, Case{&kFuse30EV200, 29091}}) {
        FuseModel f(*cs.p);
        float in = cs.p->ithA;
        CHECK(std::fabs(f.adiabaticI2t() - cs.i2t) < 0.01f * cs.i2t);
        const float minMelt[3][2] = {{2, 1.0f}, {3, 0.2f}, {5, 0.05f}};
        for (auto& m : minMelt) {
            float t = f.secondsToMelt(m[0] * in);
            CHECK(t > 0 && t <= m[1] * 0.95f && t >= m[1] * 0.5f);
        }
        CHECK(f.secondsToMelt(in) < 0 && f.secondsToMelt(-0.75f * in) < 0);
        CHECK(f.secondsToMelt(1.1f * in) > 100);  // 110 % takes minutes, not seconds
        // Constant 3 x In, stepped at 10 ms: heat reaches 1 within 2 % of the closed-form time.
        float tm = f.secondsToMelt(3 * in);
        float t = 0;
        while (f.heat() < 1 && t < 5) { f.update(-3 * in, 0.01f); t += 0.01f; }  // sign ignored (regen)
        CHECK(std::fabs(t - tm) < 0.02f + 0.02f * tm);
        for (int i = 0; i < 3000; ++i) f.update(0, 1.0f);  // 50 min at 0 A
        CHECK(f.heat() < 0.01f);
        // Steady In/2 settles at 0.25; step size doesn't matter (exact update).
        FuseModel a(*cs.p), b(*cs.p);
        for (int i = 0; i < 300000; ++i) a.update(in / 2, 0.01f);
        for (int i = 0; i < 3000; ++i) b.update(in / 2, 1.0f);
        CHECK(std::fabs(a.heat() - 0.25f) < 0.003f && std::fabs(a.heat() - b.heat()) < 1e-3f);
        // A 3 ms pulse at 15 x In (much shorter than every tau) adds I2t / adiabatic I2t
        FuseModel c(*cs.p);
        c.update(15 * in, 0.003f);
        CHECK(std::fabs(c.heat() - 15 * in * 15 * in * 0.003f / c.adiabaticI2t()) < 0.05f);
    }
    CHECK(std::strcmp(kMainFuse.name, "30EV300") == 0);
}

int main() {
    testRequestFormat();
    testTxGateRefusesEverythingElse();
    testReplyAndScaling();
    testStrayRepliesIgnored();
    testRateLimitAndScheduling();
    testTimeoutAndOfflineBackoff();
    testAbortMarksUnsupported();
    testCanMapDecode();
    testConfig();
    testTileStateAndFormat();
    testPollListBounded();
    testDemoWltp();
    testFuseModel();
    std::printf("%d checks, %d failed\n", checks, fails);
    return fails ? 1 : 0;
}
