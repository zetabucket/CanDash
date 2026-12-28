// Desktop simulator: the real dashcore + dashui code, LVGL rendering into memory, a scripted
// touch panel and a fake ZombieVerter on a virtual CAN bus. Writes PNG screenshots.
//   ./dash_sim out_dir
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include "dash_poll.h"
#include "dash_ui.h"
#include "demo_zv.h"
#include "dimmer.h"
#include "fake_zv.h"
#include "lvgl.h"
#include "zv_sdo.h"

using namespace dash;

static constexpr int W = 800, H = 480;
static lv_color_t fb[W * H];
static lv_color_t drawBuf[W * 60];
static uint32_t nowMs = 0;
static bool touchDown = false;
static int touchX = 0, touchY = 0;

static DashConfig cfg;
static SignalStore store;
static SdoPoller poller;
static FakeZv zv;
static uint32_t rxFrames = 0, txBlocked = 0, saves = 0;
// Built-in WLTP demo, as on the board: requests answered in-process, no virtual-bus traffic.
static DemoZv demo;
static bool demoOn = false;
static uint32_t demoStartMs = 0;
static float demoScale = 1;  // cycle seconds per real second (the board runs at 1)
// Redraw telemetry, as the firmware reports it (per second of simulated time)
static uint32_t monFrames = 0, monPx = 0, monMs = 0, monStart = 0;
static int16_t simFps = -1;
static uint32_t simPxPerFrame = 0;
static float simRenderMs = 0;
static Dimmer dimmer;  // brightness, applied in flush as on the board
static void monitor(lv_disp_drv_t*, uint32_t ms, uint32_t px) { monFrames++; monPx += px; monMs += ms; }

struct SimHost : UiHost {
    uint32_t nowMs() override { return ::nowMs; }
    void configChanged(const DashConfig& c, int page) override {
        saves++;
        SdoPoller::Config pc = poller.config();
        pc.nodeId = c.settings.nodeId;
        pc.maxRequestsPerSec = c.settings.maxRequestsPerSec;
        poller.setConfig(pc);
        buildPollList(c, page, poller);
    }
    UiDiag diag() override {
        UiDiag d;
        d.link = poller.link();
        d.sdo = poller.stats();
        d.rxFrames = rxFrames;
        d.txBlocked = txBlocked;
        d.bus = demoOn ? "DEMO" : cfg.settings.listenOnly ? "LISTEN" : "RUN";
        d.demo = demoOn;
        d.demoPhase = wltcPhase(demo.cycleTime());
        d.demoSecond = (uint16_t)demo.cycleTime() % kWltcSeconds;
        d.fps = simFps;
        d.renderMs = simRenderMs;
        d.pxPerFrame = simPxPerFrame;
        return d;
    }
    bool setDemo(bool on) override {
        demoOn = on;
        demoStartMs = ::nowMs;
        demo.reset();
        return true;
    }
    void setBrightness(int percent) override { dimmer.set(percent); }
} host;

// Bench counters: pixels pushed to the panel and flush calls (the panel-bus load)
static uint64_t flushPx = 0, flushCalls = 0;
static bool benchLog = false;
static void flush(lv_disp_drv_t* drv, const lv_area_t* a, lv_color_t* px) {
    flushPx += (uint64_t)(a->x2 - a->x1 + 1) * (a->y2 - a->y1 + 1);
    if (getenv("BENCH_AREAS") && benchLog) std::printf("AREA %d %d %d %d\n", a->x1, a->y1, a->x2, a->y2);
    flushCalls++;
    if (dimmer.active()) dimmer.apply(&px->full, (size_t)(a->x2 - a->x1 + 1) * (a->y2 - a->y1 + 1));
    for (int y = a->y1; y <= a->y2; ++y)
        for (int x = a->x1; x <= a->x2; ++x) fb[y * W + x] = *px++;
    lv_disp_flush_ready(drv);
}

static void touchRead(lv_indev_drv_t*, lv_indev_data_t* d) {
    d->point.x = touchX;
    d->point.y = touchY;
    d->state = touchDown ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}

// Advance simulated time: CAN poll loop every 2 ms, UI every 20 ms.
static void run(uint32_t ms) {
    for (uint32_t i = 0; i < ms; i += 2) {
        nowMs += 2;
        lv_tick_inc(2);
        zv.t = nowMs / 1000.0f;
        CanFrame req, rep;
        if (demoOn) {
            float t = (nowMs - demoStartMs) / 1000.0f * demoScale;
            if (t >= kWltcSeconds) { demoStartMs = nowMs; t = 0; }
            demo.advanceTo(t);
            if (poller.poll(nowMs, req) && sdoTxAllowed(req, cfg.settings.nodeId) &&
                demo.handle(req, rep, cfg.settings.nodeId))
                poller.onFrame(rep, nowMs + 1, store);
        } else if (!cfg.settings.listenOnly && poller.poll(nowMs, req)) {
            if (!sdoTxAllowed(req, cfg.settings.nodeId)) {
                txBlocked++;
            } else if (zv.handle(req, rep)) {
                rxFrames++;
                poller.onFrame(rep, nowMs + 1, store);
            }
        }
        if (nowMs - monStart >= 1000) {
            simFps = (int16_t)monFrames;
            simPxPerFrame = monFrames ? monPx / monFrames : 0;
            simRenderMs = monFrames ? (float)monMs / monFrames : 0;
            monFrames = monPx = monMs = 0;
            monStart = nowMs;
        }
        if (nowMs % 20 == 0) {
            if (nowMs % 60 == 0) uiRefresh();
            lv_timer_handler();
        }
    }
}

static void writeRgb(FILE* f) {
    for (int i = 0; i < W * H; ++i) {
#if LV_COLOR_DEPTH == 8
        uint8_t c = fb[i].full;  // RGB332
        unsigned char rgb[3] = {(unsigned char)(((c >> 5) & 7) * 255 / 7), (unsigned char)(((c >> 2) & 7) * 255 / 7),
                                (unsigned char)((c & 3) * 255 / 3)};
#else
        uint16_t c = fb[i].full;
        unsigned char rgb[3] = {(unsigned char)(((c >> 11) & 0x1F) * 255 / 31),
                                (unsigned char)(((c >> 5) & 0x3F) * 255 / 63),
                                (unsigned char)((c & 0x1F) * 255 / 31)};
#endif
        std::fwrite(rgb, 1, 3, f);
    }
}

static void shot(const std::string& dir, const char* name) {
    lv_refr_now(nullptr);
    std::string path = dir + "/" + name + ".ppm";
    FILE* f = std::fopen(path.c_str(), "wb");
    std::fprintf(f, "P6\n%d %d\n255\n", W, H);
    writeRgb(f);
    std::fclose(f);
    std::printf("wrote %s\n", path.c_str());
}

static void press(int x, int y, uint32_t holdMs) {
    touchX = x;
    touchY = y;
    touchDown = true;
    run(holdMs);
    touchDown = false;
    run(100);
}

static void swipe(int x0, int x1, int y) {
    touchY = y;
    touchDown = true;
    for (int k = 0; k <= 10; ++k) {
        touchX = x0 + (x1 - x0) * k / 10;
        run(20);
    }
    touchDown = false;
    run(200);
}

#define CHECK(c) do { if (!(c)) { std::printf("SIM CHECK FAILED: %s (line %d)\n", #c, __LINE__); std::exit(1); } } while (0)

static void bench();
static void wltpVideo(const char* path, float scale);
static void limitsVideo(const char* path);
static bool benchMode = false;
int main(int argc, char** argv) {
    std::string out = argc > 1 ? argv[1] : ".";
    benchMode = out == "bench";
    lv_init();
    static lv_disp_draw_buf_t db;
    lv_disp_draw_buf_init(&db, drawBuf, nullptr, W * 60);
    static lv_disp_drv_t dd;
    lv_disp_drv_init(&dd);
    dd.hor_res = W;
    dd.ver_res = H;
    dd.flush_cb = flush;
    dd.monitor_cb = monitor;
    dd.draw_buf = &db;
    lv_disp_drv_register(&dd);
    static lv_indev_drv_t id;
    lv_indev_drv_init(&id);
    id.type = LV_INDEV_TYPE_POINTER;
    id.read_cb = touchRead;
    id.long_press_time = 800;
    lv_indev_drv_register(&id);

    configDefaults(cfg);
    uiInit(&cfg, &store, &host);
    if (benchMode) { bench(); return 0; }
    if (out == "limits") { limitsVideo(argc > 2 ? argv[2] : "limits.rgb"); return 0; }
    if (out == "wltp") { wltpVideo(argc > 2 ? argv[2] : "wltp.rgb", argc > 3 ? std::atof(argv[3]) : 20); return 0; }

    // 1. No ZombieVerter yet: everything shows "---" and the link goes to NO RESPONSE.
    zv.online = false;
    run(1500);
    CHECK(poller.link() == LinkState::NoResponse);
    shot(out, "01_no_zombieverter");

    // 2. ZombieVerter online, normal driving.
    zv.online = true;
    run(3000);
    CHECK(poller.link() == LinkState::Ok);
    shot(out, "02_drive");

    // 3. Motor over temperature: tile alarm + status message.
    zv.scenario = FakeZv::Hot;
    run(2600);
    shot(out, "03_drive_alarm");
    zv.scenario = FakeZv::Drive;

    // 4. Swipe left -> battery page.
    swipe(700, 100, 240);
    CHECK(uiCurrentPage() == 1);
    run(2000);
    shot(out, "04_battery");

    // 5. Charging page.
    zv.scenario = FakeZv::Charge;
    swipe(700, 100, 240);
    CHECK(uiCurrentPage() == 2);
    run(2000);
    shot(out, "05_charge");

    // 6. Edit lock: back to drive page, car moving -> long press refused.
    zv.scenario = FakeZv::Drive;
    swipe(100, 700, 240);
    swipe(100, 700, 240);
    CHECK(uiCurrentPage() == 0);
    run(1500);
    press(100, 230, 1000);
    run(300);
    shot(out, "06_edit_locked_while_moving");
    run(2500);

    // 7. Car stopped (charge scenario => speed 0): long-press LEFT 2 opens the editor.
    zv.scenario = FakeZv::Charge;
    run(1500);
    press(100, 230, 1000);
    shot(out, "07_editor");

    // 8. Search "tmp", pick tmpaux, set an alarm, save.
    uiEditorSetSearch("tmp");
    run(200);
    shot(out, "08_editor_search");
    press(200, 40 + 58 + 25, 150);  // first row in the result list
    run(200);
    shot(out, "09_editor_picked");
    press(700, 446, 150);           // SAVE
    run(500);
    CHECK(cfg.pages[0].tiles[3].paramId != 2006);  // slot changed from udc
    std::printf("LEFT 2 now shows param id %u\n", cfg.pages[0].tiles[3].paramId);
    run(1500);
    shot(out, "10_drive_after_edit");

    // 9. Settings via long press on the status bar.
    press(400, 465, 1000);
    run(600);
    shot(out, "11_settings");
    uiCloseOverlays();

    // 10. Brightness slider in the Settings header: live preview, DONE saves, other exits revert.
    CHECK(cfg.settings.brightness == 100 && !dimmer.active());
    uiOpenSettings();
    run(200);
    press(583, 21, 150);  // about 40 % along the 10..100 slider
    run(300);
    CHECK(dimmer.active() && dimmer.percent() >= 35 && dimmer.percent() <= 45);
    CHECK(cfg.settings.brightness == 100);  // preview only until DONE
    shot(out, "13_settings_brightness");
    press(700, 446, 150);  // DONE
    run(400);
    CHECK(cfg.settings.brightness == dimmer.percent());
    std::printf("Brightness saved at %d%%\n", cfg.settings.brightness);
    uiOpenSettings();
    run(200);
    press(500, 21, 150);  // near the minimum, then leave without DONE
    run(300);
    CHECK(dimmer.percent() < 20);
    uiCloseOverlays();
    run(100);
    CHECK(dimmer.percent() == cfg.settings.brightness);  // preview dropped
    cfg.settings.brightness = 100;
    host.setBrightness(100);
    lv_obj_invalidate(lv_scr_act());
    run(200);

    // 11. ZombieVerter faults on the status bar (RX7 interface v2).
    zv.fltRed = 1u << 0;     // CONTWELD
    zv.fltAmber = 1u << 9;   // ISOLOW
    run(1500);
    shot(out, "16_fault_banner");
    run(2500);               // the action line alternates with the headline
    shot(out, "17_fault_banner_action");
    press(300, 465, 120);    // tap: next message
    run(300);
    shot(out, "18_fault_banner_next");
    zv.fltRed = zv.fltAmber = 0;
    run(1500);
    zv.contStat = 2;         // bleeding: info message
    zv.fltRedEn = 0x3FFF & ~(1u << 4);
    run(1500);
    shot(out, "19_fault_info");
    zv.contStat = 3;
    zv.fltRedEn = 0x3FFF;
    run(1500);

    // 12. WLTP demo. Interlock: refused while the ZombieVerter answers.
    uiOpenSettings();
    run(200);
    press(400, 446, 150);
    run(300);
    CHECK(!demoOn);
    uiCloseOverlays();
    zv.online = false;
    run(4000);
    CHECK(poller.link() == LinkState::NoResponse);
    uiOpenSettings();
    run(200);
    press(400, 446, 150);
    CHECK(demoOn);
    demoScale = 20;  // 20x so the sim reaches the Medium phase quickly
    run(36000);
    CHECK(poller.link() == LinkState::Ok && demo.cycleTime() > 700);
    cfg.settings.showFps = 1;  // frame-rate readout on the status bar
    run(2300);  // let the start toast clear
    shot(out, "12_wltp_demo");
    cfg.settings.showFps = 0;
    uiOpenSettings();
    run(200);
    press(400, 446, 150);  // STOP DEMO
    CHECK(!demoOn);
    uiCloseOverlays();
    zv.online = true;

    CHECK(txBlocked == 0);
    std::printf("SDO: %lu requests, %lu replies, %lu timeouts, %lu aborts; layout saves %lu\n",
                (unsigned long)poller.stats().requests, (unsigned long)poller.stats().replies,
                (unsigned long)poller.stats().timeouts, (unsigned long)poller.stats().aborts, (unsigned long)saves);
    std::printf("SIM OK\n");
    return 0;
}

// Bench: drive page, live data, UI refreshed every 12.5 ms (80 fps). Reports panel-bus load
// (pixels and bytes per frame) and LVGL render CPU per frame on this PC (relative numbers only).
#include <chrono>
static void bench() {
    zv.online = true;
    zv.scenario = FakeZv::Drive;
    run(3000);  // settle: link up, values live
    const int frames = 800;  // 10 s at 80 fps
    flushPx = flushCalls = 0;
    double renderUs = 0, logicUs = 0;
    for (int f = 0; f < frames; ++f) {
        // 12.5 ms of CAN polling, then one UI update + render
        for (int i = 0; i < 6; ++i) {
            nowMs += 2; lv_tick_inc(2); zv.t = nowMs / 1000.0f;
            CanFrame req, rep;
            if (poller.poll(nowMs, req) && sdoTxAllowed(req, cfg.settings.nodeId) && zv.handle(req, rep))
                poller.onFrame(rep, nowMs + 1, store);
        }
        benchLog = f >= 400 && f < 405;
        auto t0 = std::chrono::steady_clock::now();
        uiRefresh();
        auto t1 = std::chrono::steady_clock::now();
        logicUs += std::chrono::duration<double, std::micro>(t1 - t0).count();
        lv_refr_now(nullptr);
        renderUs += std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - t0).count();
    }
    double pxPerFrame = (double)flushPx / frames;
    std::printf("BENCH frames=%d px/frame=%.0f (%.1f%% of screen) flushes/frame=%.1f\n", frames, pxPerFrame,
                100.0 * pxPerFrame / (W * H), (double)flushCalls / frames);
    std::printf("BENCH bus at 80 fps: %.1f MB/s @16bpp, %.1f MB/s @8bpp (this build: %d bpp)\n", pxPerFrame * 2 * 80 / 1e6,
                pxPerFrame * 80 / 1e6, LV_COLOR_DEPTH);
    std::printf("BENCH CPU on this PC: %.0f us/frame (UI logic %.0f, LVGL draw %.0f)\n", renderUs / frames,
                logicUs / frames, (renderUs - logicUs) / frames);
}

// WLTP video: the whole 1800 s cycle through the real UI, sped up `scale` times, as raw rgb24
// frames (800x480) every 100 ms of dash time. Encode with, for example:
//   ffmpeg -f rawvideo -pix_fmt rgb24 -s 800x480 -r 15 -i wltp.rgb -c:v libx264 -pix_fmt yuv420p wltp.mp4
static void wltpVideo(const char* path, float scale) {
    FILE* f = std::fopen(path, "wb");
    if (!f) { std::printf("can't write %s\n", path); std::exit(1); }
    zv.online = false;  // no car on the bus
    run(1500);
    demoScale = scale;
    host.setDemo(true);
    int frames = 0;
    uint32_t endMs = nowMs + (uint32_t)(kWltcSeconds * 1000 / scale);
    while (nowMs + 100 < endMs) {
        run(100);
        lv_refr_now(nullptr);
        writeRgb(f);
        frames++;
    }
    std::fclose(f);
    std::printf("wrote %s: %d frames, %.1f km, %.0f Wh/km, SOC %.1f %%\n", path, frames, demo.distKm,
                demo.kwhUsed * 1000 / (demo.distKm > 0 ? demo.distKm : 1), demo.soc);
}

// Limit-watch video: the demo from the start of the Extra High phase, where hard pulls pass the
// demo's idcmax (100 A) and the inverter heatsink passes tmphsmax (70 C). The drive cycle runs 4x;
// the dash itself (and so the 1 Hz flash) runs in real time: frames every 100 ms, play at 10 fps.
static void limitsVideo(const char* path) {
    FILE* f = std::fopen(path, "wb");
    if (!f) { std::printf("can't write %s\n", path); std::exit(1); }
    zv.online = false;
    run(1500);
    demoScale = 4;
    host.setDemo(true);
    const float t0 = 1528, t1 = 1700;
    demoStartMs = nowMs - (uint32_t)(t0 * 1000 / demoScale);
    run(2500);  // let the polls fill in and the toast clear
    int frames = 0, flashFrames = 0;
    while (demo.cycleTime() < t1) {
        run(100);
        lv_refr_now(nullptr);
        writeRgb(f);
        frames++;
        if (frames % 10 == 0 && std::getenv("LIMIT_STILLS")) {
            char nm[64];
            std::snprintf(nm, sizeof(nm), "lim_%04d_t%.0f", frames, demo.cycleTime());
            shot(std::getenv("LIMIT_STILLS"), nm);
        }
        (void)flashFrames;
    }
    std::fclose(f);
    std::printf("wrote %s: %d frames (cycle %.0f-%.0f s)\n", path, frames, t0, demo.cycleTime());
}
