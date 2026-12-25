// Desktop simulator: the real dashcore + dashui code, LVGL rendering into memory, a scripted
// touch panel and a fake ZombieVerter on a virtual CAN bus. Writes PNG screenshots.
//   ./dash_sim out_dir
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include "dash_poll.h"
#include "dash_ui.h"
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
        d.bus = cfg.settings.listenOnly ? "LISTEN" : "RUN";
        return d;
    }
} host;

static void flush(lv_disp_drv_t* drv, const lv_area_t* a, lv_color_t* px) {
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
        if (!cfg.settings.listenOnly && poller.poll(nowMs, req)) {
            if (!sdoTxAllowed(req, cfg.settings.nodeId)) {
                txBlocked++;
            } else if (zv.handle(req, rep)) {
                rxFrames++;
                poller.onFrame(rep, nowMs + 1, store);
            }
        }
        if (nowMs % 20 == 0) {
            if (nowMs % 60 == 0) uiRefresh();
            lv_timer_handler();
        }
    }
}

static void shot(const std::string& dir, const char* name) {
    lv_refr_now(nullptr);
    std::string path = dir + "/" + name + ".ppm";
    FILE* f = std::fopen(path.c_str(), "wb");
    std::fprintf(f, "P6\n%d %d\n255\n", W, H);
    for (int i = 0; i < W * H; ++i) {
        uint16_t c = fb[i].full;
        unsigned char rgb[3] = {(unsigned char)(((c >> 11) & 0x1F) * 255 / 31),
                                (unsigned char)(((c >> 5) & 0x3F) * 255 / 63),
                                (unsigned char)((c & 0x1F) * 255 / 31)};
        std::fwrite(rgb, 1, 3, f);
    }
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

int main(int argc, char** argv) {
    std::string out = argc > 1 ? argv[1] : ".";
    lv_init();
    static lv_disp_draw_buf_t db;
    lv_disp_draw_buf_init(&db, drawBuf, nullptr, W * 60);
    static lv_disp_drv_t dd;
    lv_disp_drv_init(&dd);
    dd.hor_res = W;
    dd.ver_res = H;
    dd.flush_cb = flush;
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

    CHECK(txBlocked == 0);
    std::printf("SDO: %lu requests, %lu replies, %lu timeouts, %lu aborts; layout saves %lu\n",
                (unsigned long)poller.stats().requests, (unsigned long)poller.stats().replies,
                (unsigned long)poller.stats().timeouts, (unsigned long)poller.stats().aborts, (unsigned long)saves);
    std::printf("SIM OK\n");
    return 0;
}
