// RX7 dash: Waveshare ESP32-S3-Touch-LCD-7 showing ZombieVerter values read over CAN.
//
// Tasks
//   can   (core 0, prio 6)  TWAI rx -> SDO replies / CAN-map decode -> SignalStore; SDO poll tx
//   ui    (core 1, prio 4)  LVGL timer handler, touch, uiRefresh() every 12 ms (80 Hz)
// Shared state (SignalStore + SdoPoller) is guarded by s_data. Only the ui task touches LVGL.
//
// The dash is an indicator, not a protection device. It never writes ZombieVerter parameters:
// every frame passes dash::sdoTxAllowed() (read requests only) before twai_transmit, and in
// listen-only mode the TWAI controller is started in TWAI_MODE_LISTEN_ONLY, so it cannot even ACK.
//
// Demo (Settings > PLAY WLTP DEMO): the TWAI driver is stopped (no frames in or out), and each
// poll request is answered in-process by dash::DemoZv driving the WLTC Class 3b cycle. The demo
// is refused while a ZombieVerter is answering, is never saved, and is off after every power-up.

#include <atomic>
#include <cstdlib>
#include <cstring>

#include "board.h"
#include "dash_poll.h"
#include "dash_ui.h"
#include "canmap_rx.h"
#include "demo_zv.h"
#include "dimmer.h"
#include "driver/twai.h"
#include "esp_log.h"
#include "esp_task_wdt.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "lvgl.h"
#include "nvs.h"
#include "nvs_flash.h"

using namespace dash;

static const char* TAG = "dash";

static DashConfig s_cfg;
static SignalStore s_store;
static SdoPoller s_poller;
static SemaphoreHandle_t s_data;
static uint32_t s_savedCrc = 0;
// Brightness: the stock board's backlight is on/off only (CH422G EXIO2), so pixels are scaled on
// their way to the panel. At 100 % this is skipped entirely. Touched only from the LVGL task.
static dash::Dimmer s_dimmer;

static std::atomic<uint32_t> s_rxFrames{0}, s_txBlocked{0};
static std::atomic<bool> s_wantListenOnly{false};
static std::atomic<const char*> s_busState{"INIT"};
static std::atomic<bool> s_wantDemo{false};
static std::atomic<uint16_t> s_demoSecond{0};
static std::atomic<const char*> s_demoPhase{""};
static DemoZv s_demo;  // only touched by the can task
// Last full second, for the status bar and Settings (written by the ui task, read in diag()).
static std::atomic<int16_t> s_fps{-1};
static std::atomic<uint32_t> s_pxPerFrame{0}, s_renderUsPerFrame{0};

static uint32_t nowMs() { return (uint32_t)(esp_timer_get_time() / 1000); }

// ------------------------------------------------------------------ persistence
static void loadConfig() {
    nvs_handle_t h;
    size_t len = 0;
    bool ok = nvs_open("dash", NVS_READONLY, &h) == ESP_OK;
    if (ok) {
        // Read whatever size is stored: configLoad upgrades an older layout version in place.
        ok = nvs_get_blob(h, "cfg", nullptr, &len) == ESP_OK && len > 0 && len <= 2 * sizeof(DashConfig);
        void* buf = ok ? malloc(len) : nullptr;
        ok = buf && nvs_get_blob(h, "cfg", buf, &len) == ESP_OK && configLoad(buf, len, s_cfg);
        free(buf);
        nvs_close(h);
        if (ok && len != sizeof(DashConfig)) ESP_LOGI(TAG, "layout upgraded from an older version");
    }
    bool upgraded = ok && len != sizeof(DashConfig);
    if (!ok) {
        ESP_LOGW(TAG, "no valid layout in NVS, using defaults");
        configDefaults(s_cfg);
    }
    s_savedCrc = upgraded ? 0 : s_cfg.crc;  // an upgraded layout is written back on the first save
}

static void saveConfig(const DashConfig& c) {
    if (c.crc == s_savedCrc) return;  // page swipes call configChanged too; don't wear the flash
    nvs_handle_t h;
    if (nvs_open("dash", NVS_READWRITE, &h) != ESP_OK) return;
    if (nvs_set_blob(h, "cfg", &c, sizeof(c)) == ESP_OK && nvs_commit(h) == ESP_OK) s_savedCrc = c.crc;
    nvs_close(h);
    ESP_LOGI(TAG, "layout saved");
}

// ------------------------------------------------------------------ CAN
static bool twaiStart(bool listenOnly) {
    twai_general_config_t g =
        TWAI_GENERAL_CONFIG_DEFAULT((gpio_num_t)board::kCanTx, (gpio_num_t)board::kCanRx,
                                    listenOnly ? TWAI_MODE_LISTEN_ONLY : TWAI_MODE_NORMAL);
    g.rx_queue_len = 64;
    g.tx_queue_len = 4;
    g.alerts_enabled = TWAI_ALERT_BUS_OFF | TWAI_ALERT_BUS_RECOVERED | TWAI_ALERT_ERR_PASS | TWAI_ALERT_BUS_ERROR;
    twai_timing_config_t t = TWAI_TIMING_CONFIG_500KBITS();  // ZombieVerter CAN1 is fixed at 500k
    twai_filter_config_t f = TWAI_FILTER_CONFIG_ACCEPT_ALL();
    if (twai_driver_install(&g, &t, &f) != ESP_OK) return false;
    if (twai_start() != ESP_OK) {
        twai_driver_uninstall();
        return false;
    }
    s_busState = listenOnly ? "LISTEN" : "RUN";
    return true;
}

static void twaiStop() {
    twai_stop();
    twai_driver_uninstall();
}

static void canTask(void*) {
    esp_task_wdt_add(nullptr);
    bool listenOnly = s_wantListenOnly;
    bool running = twaiStart(listenOnly);
    uint32_t busOffSince = 0;
    bool demo = false;
    uint32_t demoStartMs = 0;
    for (;;) {
        esp_task_wdt_reset();
        if (demo != s_wantDemo) {
            demo = s_wantDemo;
            if (demo) {
                if (running) twaiStop();
                running = false;
                s_demo.reset();
                demoStartMs = nowMs();
                s_busState = "DEMO";
                ESP_LOGI(TAG, "WLTP demo started, CAN driver stopped");
            } else {
                running = twaiStart(listenOnly);
                ESP_LOGI(TAG, "WLTP demo stopped, CAN driver restarted");
            }
        }
        if (demo) {
            // No TWAI calls at all in here: the poller's requests go to the in-process model.
            uint32_t now = nowMs();
            float t = (now - demoStartMs) / 1000.0f;
            s_demo.advanceTo(t);
            s_demoSecond = (uint16_t)s_demo.cycleTime() % kWltcSeconds;
            s_demoPhase = wltcPhase(s_demo.cycleTime());
            if (s_demo.cycleTime() >= kWltcSeconds) demoStartMs = now;  // loop the cycle
            CanFrame req, rep;
            xSemaphoreTake(s_data, portMAX_DELAY);
            if (s_poller.poll(now, req) && sdoTxAllowed(req, s_poller.config().nodeId) &&
                s_demo.handle(req, rep, s_poller.config().nodeId))
                s_poller.onFrame(rep, now, s_store);
            xSemaphoreGive(s_data);
            vTaskDelay(pdMS_TO_TICKS(2));
            continue;
        }
        if (listenOnly != s_wantListenOnly) {
            if (running) twaiStop();
            listenOnly = s_wantListenOnly;
            running = twaiStart(listenOnly);
        }
        if (!running) {
            s_busState = "NO DRIVER";
            vTaskDelay(pdMS_TO_TICKS(500));
            running = twaiStart(listenOnly);
            continue;
        }

        uint32_t alerts = 0;
        if (twai_read_alerts(&alerts, 0) == ESP_OK) {
            if (alerts & TWAI_ALERT_BUS_OFF) {
                s_busState = "BUS-OFF";
                busOffSince = nowMs();
            }
            if (alerts & TWAI_ALERT_BUS_RECOVERED) {
                twai_start();
                s_busState = listenOnly ? "LISTEN" : "RUN";
            }
            if (alerts & TWAI_ALERT_ERR_PASS) s_busState = "ERR-PASSIVE";
        }
        // Bus-off: wait 1 s before trying again so a wiring fault can't make us babble.
        if (busOffSince && nowMs() - busOffSince > 1000) {
            busOffSince = 0;
            twai_initiate_recovery();
        }

        twai_message_t m;
        while (twai_receive(&m, pdMS_TO_TICKS(2)) == ESP_OK) {
            if (m.rtr) continue;
            CanFrame f;
            f.id = m.identifier;
            f.extended = m.extd;
            f.len = m.data_length_code > 8 ? 8 : m.data_length_code;
            std::memcpy(f.data, m.data, f.len);
            s_rxFrames++;
            uint32_t now = nowMs();
            xSemaphoreTake(s_data, portMAX_DELAY);
            if (!s_poller.onFrame(f, now, s_store))
                canMapDecode(f, kDefaultCanMap, kDefaultCanMapCount, now, s_store);
            xSemaphoreGive(s_data);
        }

        if (!listenOnly && !busOffSince) {
            CanFrame f;
            xSemaphoreTake(s_data, portMAX_DELAY);
            bool send = s_poller.poll(nowMs(), f);
            uint8_t node = s_poller.config().nodeId;
            xSemaphoreGive(s_data);
            if (send) {
                if (!sdoTxAllowed(f, node)) {
                    s_txBlocked++;  // interlock: never reached by design; counted in Settings
                } else {
                    twai_message_t t = {};
                    t.identifier = f.id;
                    t.data_length_code = 8;
                    std::memcpy(t.data, f.data, 8);
                    twai_transmit(&t, 0);
                }
            }
        }
    }
}

// ------------------------------------------------------------------ UI host
struct Host : UiHost {
    uint32_t nowMs() override { return ::nowMs(); }
    void lockData() override { xSemaphoreTake(s_data, portMAX_DELAY); }
    void unlockData() override { xSemaphoreGive(s_data); }
    void configChanged(const DashConfig& c, int page) override {
        xSemaphoreTake(s_data, portMAX_DELAY);
        SdoPoller::Config pc = s_poller.config();
        pc.nodeId = c.settings.nodeId;
        pc.maxRequestsPerSec = c.settings.maxRequestsPerSec;
        s_poller.setConfig(pc);
        buildPollList(c, page, s_poller);
        xSemaphoreGive(s_data);
        s_wantListenOnly = c.settings.listenOnly != 0;
        saveConfig(c);
    }
    UiDiag diag() override {
        UiDiag d;
        xSemaphoreTake(s_data, portMAX_DELAY);
        d.link = s_poller.link();
        d.sdo = s_poller.stats();
        xSemaphoreGive(s_data);
        d.rxFrames = s_rxFrames;
        d.txBlocked = s_txBlocked;
        d.bus = s_busState.load();
        d.demo = s_wantDemo;
        d.demoPhase = s_demoPhase.load();
        d.demoSecond = s_demoSecond;
        d.fps = s_fps;
        d.renderMs = s_renderUsPerFrame / 1000.0f;
        d.pxPerFrame = s_pxPerFrame;
        return d;
    }
    bool setDemo(bool on) override {
        s_wantDemo = on;
        return true;
    }
    void setBrightness(int percent) override { s_dimmer.set(percent); }
} s_host;

// ------------------------------------------------------------------ LVGL glue
// Frame-rate telemetry: LVGL reports each refresh (render time, pixels); logged every 5 s.
static uint32_t s_frames = 0, s_px = 0, s_renderMs = 0;
static void monitorCb(lv_disp_drv_t*, uint32_t ms, uint32_t px) {
    s_frames++;
    s_px += px;
    s_renderMs += ms;
}

static void flushCb(lv_disp_drv_t* drv, const lv_area_t* a, lv_color_t* px) {
    if (s_dimmer.active())
        s_dimmer.apply(reinterpret_cast<uint16_t*>(px), (size_t)(a->x2 - a->x1 + 1) * (a->y2 - a->y1 + 1));
    esp_lcd_panel_draw_bitmap(board::panel(), a->x1, a->y1, a->x2 + 1, a->y2 + 1, px);
    lv_disp_flush_ready(drv);
}

static void touchCb(lv_indev_drv_t*, lv_indev_data_t* d) {
    int16_t x, y;
    if (board::touchRead(x, y)) {
        d->point.x = x;
        d->point.y = y;
        d->state = LV_INDEV_STATE_PRESSED;
    } else {
        d->state = LV_INDEV_STATE_RELEASED;
    }
}

static void tickCb(void*) { lv_tick_inc(2); }

static void uiTask(void*) {
    esp_task_wdt_add(nullptr);
    lv_init();
    // Two partial draw buffers in internal RAM (DMA-capable, fast); the panel keeps its own
    // full frame buffer in PSRAM.
    const size_t lines = 40;
    auto* b1 = (lv_color_t*)heap_caps_malloc(board::kWidth * lines * sizeof(lv_color_t), MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA);
    auto* b2 = (lv_color_t*)heap_caps_malloc(board::kWidth * lines * sizeof(lv_color_t), MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA);
    static lv_disp_draw_buf_t db;
    lv_disp_draw_buf_init(&db, b1, b2, board::kWidth * lines);
    static lv_disp_drv_t dd;
    lv_disp_drv_init(&dd);
    dd.hor_res = board::kWidth;
    dd.ver_res = board::kHeight;
    dd.flush_cb = flushCb;
    dd.monitor_cb = monitorCb;
    dd.draw_buf = &db;
    lv_disp_drv_register(&dd);
    static lv_indev_drv_t id;
    lv_indev_drv_init(&id);
    id.type = LV_INDEV_TYPE_POINTER;
    id.read_cb = touchCb;
    id.long_press_time = 800;  // deliberate hold to edit; a brush while driving does nothing
    lv_indev_drv_register(&id);

    const esp_timer_create_args_t ta = {.callback = tickCb, .arg = nullptr, .dispatch_method = ESP_TIMER_TASK,
                                        .name = "lv_tick", .skip_unhandled_events = true};
    esp_timer_handle_t tick;
    ESP_ERROR_CHECK(esp_timer_create(&ta, &tick));
    ESP_ERROR_CHECK(esp_timer_start_periodic(tick, 2000));

    uiInit(&s_cfg, &s_store, &s_host);
    lv_refr_now(nullptr);
    board::backlight(true);

    // 80 Hz: data -> widgets every 12 ms, LVGL refresh period 12 ms (CONFIG_LV_DISP_DEF_REFR_PERIOD).
    // Only changed regions are redrawn, so a typical frame is about 2% of the screen.
    constexpr uint32_t kFrameMs = 12;
    uint32_t lastRefresh = 0, lastLog = 0, logTick = 0;
    for (;;) {
        esp_task_wdt_reset();
        uint32_t now = nowMs();
        if (now - lastRefresh >= kFrameMs) {
            lastRefresh = now;
            uiRefresh();
        }
        uint32_t wait = lv_timer_handler();
        if (now - lastLog >= 1000) {
            uint32_t span = now - lastLog;
            s_fps = (int16_t)(s_frames * 1000 / span);
            s_pxPerFrame = s_frames ? s_px / s_frames : 0;
            s_renderUsPerFrame = s_frames ? s_renderMs * 1000 / s_frames : 0;
            if (++logTick >= 5) {
                logTick = 0;
                ESP_LOGI(TAG, "ui: %d fps redrawn, %lu px/frame, %lu us render/frame", (int)s_fps.load(),
                         (unsigned long)s_pxPerFrame.load(), (unsigned long)s_renderUsPerFrame.load());
            }
            s_frames = s_px = s_renderMs = 0;
            lastLog = now;
        }
        vTaskDelay(pdMS_TO_TICKS(wait < 1 ? 1 : (wait > kFrameMs ? kFrameMs : wait)));
    }
}

extern "C" void app_main() {
    esp_err_t e = nvs_flash_init();
    if (e == ESP_ERR_NVS_NO_FREE_PAGES || e == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        nvs_flash_erase();
        nvs_flash_init();
    }
    s_data = xSemaphoreCreateMutex();
    loadConfig();
    s_wantListenOnly = s_cfg.settings.listenOnly != 0;
    ESP_LOGI(TAG, "ZombieVerter table %s, %d params, layout %u bytes", kZvFirmwareVersion, kParamCount,
             (unsigned)sizeof(DashConfig));

    ESP_ERROR_CHECK(board::init());
    xTaskCreatePinnedToCore(canTask, "can", 4096, nullptr, 6, nullptr, 0);
    xTaskCreatePinnedToCore(uiTask, "ui", 8192, nullptr, 4, nullptr, 1);
}
