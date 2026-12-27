// Motorsport-style dash UI (LVGL 8.4, 800x480). Platform independent: the ESP32 firmware and
// the desktop simulator both drive it through UiHost.
#pragma once
#include <cstdint>

#include "dash_config.h"
#include "signal_store.h"
#include "zv_sdo.h"

namespace dash {

struct UiDiag {
    LinkState link = LinkState::Idle;
    SdoStats sdo;
    uint32_t rxFrames = 0;
    uint32_t txBlocked = 0;     // frames refused by the read-only TX gate (should stay 0)
    const char* bus = "?";      // "RUN", "BUS-OFF", "LISTEN", ...
    bool demo = false;          // values come from the built-in WLTP demo, not the car
    const char* demoPhase = ""; // WLTC phase name while the demo runs
    uint16_t demoSecond = 0;    // seconds into the 1800 s cycle
    // Display telemetry over the last second: LVGL redraws (only when something changed),
    // average render time and pixels per redraw. fps < 0 = not measured on this platform.
    int16_t fps = -1;
    float renderMs = 0;
    uint32_t pxPerFrame = 0;
};

class UiHost {
public:
    virtual ~UiHost() = default;
    virtual uint32_t nowMs() = 0;
    virtual void lockData() {}
    virtual void unlockData() {}
    // Layout or settings changed: persist it and rebuild the poll list for `page`.
    virtual void configChanged(const DashConfig& cfg, int page) = 0;
    virtual UiDiag diag() = 0;
    // Start or stop the built-in WLTP demo. Returns false if the platform has no demo.
    virtual bool setDemo(bool on) { (void)on; return false; }
    // Apply display brightness, percent (kMinBrightness..100). The UI redraws the whole screen after.
    virtual void setBrightness(int percent) { (void)percent; }
};

// Call once after lv_init() and display/touch registration.
void uiInit(DashConfig* cfg, SignalStore* store, UiHost* host);
// Call every ~50 ms from the LVGL task (it only updates labels; no allocation).
void uiRefresh();
int uiCurrentPage();
void uiShowPage(int page);

// Simulator/test hooks.
void uiOpenEditor(int page, int slot);
void uiOpenSettings();
void uiCloseOverlays();
void uiEditorSetSearch(const char* text);  // types into the editor's search box

}  // namespace dash
