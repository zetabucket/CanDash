// Dash UI. Layout (800 x 480):
//
//   +--------------------------------------------------------------------------+
//   | BAR LABEL                                                    value unit   |  slot 0
//   | [|||||||||||||||||||||||||||||||                    ]  segmented bar      |
//   +------------+------------------------------------------+------------------+
//   | slot 2     |                                          | slot 5           |
//   +------------+            slot 1 (centre)               +------------------+
//   | slot 3     |               188                        | slot 6           |
//   +------------+                                          +------------------+
//   | slot 4     |                                          | slot 7           |
//   +-------+----+------+-------------+-------------+-------+------------------+
//   | slot 8        | slot 9         | slot 10       | slot 11                  |
//   +---------------+----------------+---------------+--------------------------+
//   | OPMODE | message / alarm                          | link | page          |
//   +--------------------------------------------------------------------------+
//
// Grid pages: 12 equal tiles (3 x 4) and the same status bar.
// Touch: swipe left/right = page; long-press a tile = edit it; long-press status bar = settings.

#include "dash_ui.h"
#include "fuse_model.h"
#include "faults.h"
#include "limit_watch.h"

#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "lvgl.h"
#include "dash_poll.h"
#include "params_table.h"

LV_FONT_DECLARE(dash_font_label_16);
LV_FONT_DECLARE(dash_font_label_22);
LV_FONT_DECLARE(dash_font_value_40);
LV_FONT_DECLARE(dash_font_value_60);
LV_FONT_DECLARE(dash_font_big_160);

namespace dash {
namespace {

// ---------------------------------------------------------------- palette
// Decimated palette: 12 colours, every one exact in RGB332 (R,G in 8 steps of 0/36/73/109/146/182/219/255,
// B in 4 steps of 0/85/170/255). The same image then renders at 16 bpp (RGB panel) or 8 bpp
// (QSPI panel, half the bus bytes) with no dithering or banding.
constexpr uint32_t C_BG = 0x000000;
constexpr uint32_t C_TILE = 0x000000;
constexpr uint32_t C_BORDER = 0x494955;
constexpr uint32_t C_LABEL = 0xB6B6AA;
constexpr uint32_t C_UNIT = 0x6D6D55;
constexpr uint32_t C_VALUE = 0xFFFFFF;
constexpr uint32_t C_OK = 0x24DB55;
constexpr uint32_t C_WARN = 0xFFB600;
constexpr uint32_t C_WARN_BG = 0x242400;
constexpr uint32_t C_ALARM = 0xDB2400;
constexpr uint32_t C_ALARM_DIM = 0x490000;
constexpr uint32_t C_STALE = 0x494955;
constexpr uint32_t C_REGEN = 0x24B6FF;
constexpr uint32_t C_SEG_OFF = 0x000055;
constexpr uint32_t C_PANEL = 0x000000;   // editor / settings panels
constexpr uint32_t C_BUTTON = 0x242455;
constexpr uint32_t C_SELECT = 0x2449AA;
constexpr uint32_t C_GOOD_BG = 0x246D24;
constexpr uint32_t C_WARN_BTN = 0x492400;
constexpr uint32_t C_ALARM_BTN = 0x6D2400;

lv_color_t col(uint32_t c) { return lv_color_hex(c); }

// Restyle only on a real change: every style write invalidates (redraws) the object.
void bgCol(lv_obj_t* o, uint32_t c) {
    if (lv_obj_get_style_bg_color(o, 0).full != col(c).full) lv_obj_set_style_bg_color(o, col(c), 0);
}
void txtCol(lv_obj_t* o, uint32_t c) {
    if (lv_obj_get_style_text_color(o, 0).full != col(c).full) lv_obj_set_style_text_color(o, col(c), 0);
}
void bdCol(lv_obj_t* o, uint32_t c) {
    if (lv_obj_get_style_border_color(o, 0).full != col(c).full) lv_obj_set_style_border_color(o, col(c), 0);
}

constexpr int W = 800;
constexpr int H = 480;
constexpr int kSegs = 39;
// A bar whose range crosses zero puts zero 1/3 from the left: the left 13 segments cover
// rangeMin..0 (regen) and the right 26 cover 0..rangeMax (drive), each side scaled on its own.
constexpr int kZeroSegs = kSegs / 3;
// Number text is decimated to 20 Hz: nobody reads digits faster, and it is most of the redraw.
// Bars, colours and alarm states still follow every frame.
constexpr uint32_t kValuePeriodMs = 50;

enum class TileKind { Bar, Center, Side, Bottom, Grid };

struct TileW {
    TileKind kind;
    int slot;
    lv_obj_t* obj = nullptr;
    lv_obj_t* accent = nullptr;
    lv_obj_t* name = nullptr;
    lv_obj_t* unit = nullptr;
    lv_obj_t* value = nullptr;
    lv_obj_t* seg[kSegs] = {};
    uint32_t segCol[kSegs] = {};  // last colour per segment: restyle (and redraw) only what changed
    char lastText[40] = "";
    // Value drawn as one label per character ("cells"): when a number changes, only the
    // cells whose character moved or changed are redrawn, not the whole label box.
    static constexpr int kCells = 12;
    lv_obj_t* cell[kCells] = {};
    char cellCh[kCells] = {};
    int16_t cellX[kCells] = {};
    bool centred = false;
    lv_align_t vAlign = LV_ALIGN_DEFAULT;
    int16_t vx = 0, vy = 0;
    int lastState = -1;
    uint32_t lastTextMs = 0;
    int lastSegs = -999;
    bool lastBlink = false;
};

struct Ui {
    DashConfig* cfg = nullptr;
    SignalStore* store = nullptr;
    UiHost* host = nullptr;
    int page = 0;

    lv_obj_t* scr = nullptr;
    lv_obj_t* pageRoot = nullptr;
    TileW tiles[kSlots];

    lv_obj_t* status = nullptr;
    lv_obj_t* opmode = nullptr;
    lv_obj_t* opmodeTxt = nullptr;
    lv_obj_t* msg = nullptr;
    lv_obj_t* link = nullptr;
    lv_obj_t* pageLbl = nullptr;

    // Main HV fuse heating estimate (Drive page strip). The model runs on every page.
    FuseModel fuse;
    uint32_t fuseMs = 0;
    bool fuseLive = false;
    lv_obj_t* fuseObj = nullptr;
    lv_obj_t* fuseName = nullptr;
    lv_obj_t* fuseTxt = nullptr;
    lv_obj_t* fuseSeg[kSegs] = {};
    uint32_t fuseSegCol[kSegs] = {};
    char fuseLast[40] = "";

    // ZombieVerter limit watch: full-screen red flash at 1 Hz plus a banner naming the breach.
    LimitWatch limits;
    lv_obj_t* limFlash = nullptr;
    bool limFlashOn = false;

    // Fault banner in the status bar: ZombieVerter faults, NO DATA, limit breaches.
    lv_obj_t* fltBox = nullptr;
    lv_obj_t* fltTxt = nullptr;
    lv_obj_t* fltCnt = nullptr;
    uint16_t fltSelKey = 0;      // message picked by tapping (0xFFFF = none)
    int fltSelIdx = -1;
    uint32_t fltSelMs = 0;
    uint32_t fltPrevRed = 0;     // for the 5 s flash on a new red fault
    bool fltPrevNoDataRed = false;
    uint32_t fltFlashUntil = 0;
    uint32_t fltCol = 0;
    char fltLast[128] = "";
    char fltCntLast[12] = "";
    int fltShown = 0;           // messages currently in the list

    lv_obj_t* overlay = nullptr;  // editor or settings
    bool blink = false;
} g;

// ---------------------------------------------------------------- helpers
void noScroll(lv_obj_t* o) {
    lv_obj_clear_flag(o, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scrollbar_mode(o, LV_SCROLLBAR_MODE_OFF);
}

lv_obj_t* box(lv_obj_t* parent, int x, int y, int w, int h, uint32_t bg, uint32_t border, int radius) {
    lv_obj_t* o = lv_obj_create(parent);
    lv_obj_remove_style_all(o);
    lv_obj_set_pos(o, x, y);
    lv_obj_set_size(o, w, h);
    lv_obj_set_style_bg_color(o, col(bg), 0);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
    if (border) {
        lv_obj_set_style_border_color(o, col(border), 0);
        lv_obj_set_style_border_width(o, 1, 0);
    }
    lv_obj_set_style_radius(o, radius, 0);
    noScroll(o);
    return o;
}

lv_obj_t* label(lv_obj_t* parent, const lv_font_t* f, uint32_t c, const char* txt) {
    lv_obj_t* l = lv_label_create(parent);
    lv_obj_set_style_text_font(l, f, 0);
    lv_obj_set_style_text_color(l, col(c), 0);
    lv_label_set_text(l, txt);
    return l;
}

// Value container: transparent box carrying font and colour (inherited by its cells).
lv_obj_t* valueBox(TileW& t, lv_obj_t* parent, const lv_font_t* f, uint32_t c, int w, lv_align_t al, int x, int y,
                   bool centred) {
    lv_obj_t* o = lv_obj_create(parent);
    lv_obj_remove_style_all(o);
    noScroll(o);
    lv_obj_clear_flag(o, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_text_font(o, f, 0);
    lv_obj_set_style_text_color(o, col(c), 0);
    lv_obj_set_size(o, w, lv_font_get_line_height(f));
    lv_obj_align(o, al, x, y);
    t.vAlign = al;
    t.vx = (int16_t)x;
    t.vy = (int16_t)y;
    t.centred = centred;
    for (int i = 0; i < TileW::kCells; ++i) {
        t.cell[i] = lv_label_create(o);
        lv_label_set_text(t.cell[i], "");
        t.cellCh[i] = 0;
        t.cellX[i] = -1;
    }
    return o;
}

void valueFont(TileW& t, const lv_font_t* f) {
    if (lv_obj_get_style_text_font(t.value, 0) == f) return;
    lv_obj_set_style_text_font(t.value, f, 0);
    lv_obj_set_height(t.value, lv_font_get_line_height(f));
    lv_obj_align(t.value, t.vAlign, t.vx, t.vy);
    for (int i = 0; i < TileW::kCells; ++i) t.cellX[i] = -1;  // force re-layout
}

void valueText(TileW& t, const char* txt) {
    const lv_font_t* f = lv_obj_get_style_text_font(t.value, 0);
    int digitW = 0;
    for (char d = '0'; d <= '9'; ++d) {
        int gw = lv_font_get_glyph_width(f, (uint32_t)d, 0);
        if (gw > digitW) digitW = gw;
    }
    int n = (int)std::strlen(txt);
    if (n > TileW::kCells) n = TileW::kCells;
    int wid[TileW::kCells], total = 0;
    for (int i = 0; i < n; ++i) {
        unsigned char ch = (unsigned char)txt[i];
        wid[i] = std::isdigit(ch) ? digitW : lv_font_get_glyph_width(f, ch, 0);
        total += wid[i];
    }
    int boxW = lv_obj_get_width(t.value);
    int x = t.centred ? (boxW - total) / 2 : boxW - total;
    for (int i = 0; i < n; ++i) {
        unsigned char ch = (unsigned char)txt[i];
        int gx = x + (std::isdigit(ch) ? (digitW - lv_font_get_glyph_width(f, ch, 0)) / 2 : 0);
        if (t.cellCh[i] != (char)ch) {
            char one[2] = {(char)ch, 0};
            lv_label_set_text(t.cell[i], one);
            t.cellCh[i] = (char)ch;
        }
        if (t.cellX[i] != gx) {
            lv_obj_set_x(t.cell[i], gx);
            t.cellX[i] = (int16_t)gx;
        }
        x += wid[i];
    }
    for (int i = n; i < TileW::kCells; ++i)
        if (t.cellCh[i]) {
            lv_label_set_text(t.cell[i], "");
            t.cellCh[i] = 0;
        }
}

void upperCopy(char* dst, int len, const char* src) {
    int i = 0;
    for (; src[i] && i < len - 1; ++i) dst[i] = (char)std::toupper((unsigned char)src[i]);
    dst[i] = 0;
}

bool fitsBigFont(const char* s) {
    for (; *s; ++s)
        if (!std::strchr("0123456789-.,+ DNPR", *s)) return false;
    return true;
}

TileCfg& cfgTile(int slot) { return g.cfg->pages[g.page].tiles[slot]; }

bool vehicleMoving() {
    const Settings& s = g.cfg->settings;
    if (!s.editLockMoving || !s.movingParamId) return false;
    uint32_t now = g.host->nowMs();
    g.host->lockData();
    const Signal* sig = g.store->get(s.movingParamId);
    bool fresh = sig && sig->valid && !g.store->stale(s.movingParamId, now, 1500);
    bool moving = fresh && std::fabs(sig->value) > s.movingThreshold;
    g.host->unlockData();
    return moving;
}

void toast(const char* text, uint32_t color = C_WARN) {
    lv_obj_t* t = box(lv_layer_top(), 0, 0, 460, 70, C_PANEL, color, 8);
    lv_obj_align(t, LV_ALIGN_CENTER, 0, 0);
    lv_obj_t* l = label(t, &dash_font_label_22, color, text);
    lv_obj_center(l);
    lv_obj_del_delayed(t, 2200);
}

void notifyChanged() {
    configSeal(*g.cfg);
    g.host->configChanged(*g.cfg, g.page);
}

void buildPage();

// ---------------------------------------------------------------- events
void onTileLongPress(lv_event_t* e) {
    int slot = (int)(intptr_t)lv_event_get_user_data(e);
    if (vehicleMoving()) {
        toast("Stop the car to edit the layout");
        return;
    }
    uiOpenEditor(g.page, slot);
}

void onStatusLongPress(lv_event_t*) {
    if (vehicleMoving()) {
        toast("Stop the car to change settings");
        return;
    }
    uiOpenSettings();
}

void onGesture(lv_event_t*) {
    if (g.overlay) return;
    lv_dir_t d = lv_indev_get_gesture_dir(lv_indev_get_act());
    int next = g.page;
    if (d == LV_DIR_LEFT) next = (g.page + 1) % kPages;
    else if (d == LV_DIR_RIGHT) next = (g.page + kPages - 1) % kPages;
    else return;
    // Rebuilding the page deletes the touched object, which resets the input device; without
    // this the same finger movement would be read as a second (and third) swipe.
    lv_indev_wait_release(lv_indev_get_act());
    uiShowPage(next);
}

void onPageTap(lv_event_t*) {
    if (!g.overlay) uiShowPage((g.page + 1) % kPages);
}

// ---------------------------------------------------------------- tiles
void makeTile(TileW& t, TileKind kind, int slot, int x, int y, int w, int h) {
    t = TileW{};
    t.kind = kind;
    t.slot = slot;
    bool framed = kind != TileKind::Bar;
    // Flat tiles: square corners (no anti-aliased corner masks) and a 1 px frame
    t.obj = box(g.pageRoot, x, y, w, h, framed ? C_TILE : C_BG, framed ? C_BORDER : 0, 0);
    lv_obj_add_flag(t.obj, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(t.obj, LV_OBJ_FLAG_GESTURE_BUBBLE);
    lv_obj_add_event_cb(t.obj, onTileLongPress, LV_EVENT_LONG_PRESSED, (void*)(intptr_t)slot);

    const TileCfg& c = cfgTile(slot);
    char name[24];
    upperCopy(name, sizeof(name), tileLabel(c));

    switch (kind) {
        case TileKind::Bar: {
            t.name = label(t.obj, &dash_font_label_22, C_LABEL, name);
            lv_obj_set_pos(t.name, 4, 0);
            t.value = valueBox(t, t.obj, &dash_font_label_22, C_VALUE, 220, LV_ALIGN_TOP_RIGHT, -4, 0, false);
            t.unit = label(t.obj, &dash_font_label_16, C_UNIT, "");
            lv_obj_align(t.unit, LV_ALIGN_TOP_MID, 0, 4);
            const int segW = 17, gap = 2;
            int x0 = (w - (kSegs * segW + (kSegs - 1) * gap)) / 2;
            for (int i = 0; i < kSegs; ++i) {
                // Segments grow taller toward the top of the range, like a shift-light ramp.
                int sh = 14 + (8 * i) / (kSegs - 1);
                t.seg[i] = box(t.obj, x0 + i * (segW + gap), h - sh - 2, segW, sh, C_SEG_OFF, 0, 0);
                t.segCol[i] = C_SEG_OFF;
                lv_obj_clear_flag(t.seg[i], LV_OBJ_FLAG_CLICKABLE);
            }
            break;
        }
        case TileKind::Center: {
            t.name = label(t.obj, &dash_font_label_22, C_LABEL, name);
            lv_obj_align(t.name, LV_ALIGN_TOP_MID, 0, 10);
            t.value = valueBox(t, t.obj, &dash_font_big_160, C_VALUE, w - 8, LV_ALIGN_CENTER, 0, 6, true);
            t.unit = label(t.obj, &dash_font_label_22, C_UNIT, tileUnit(c));
            lv_obj_align(t.unit, LV_ALIGN_BOTTOM_MID, 0, -10);
            break;
        }
        case TileKind::Side:
        case TileKind::Grid: {
            t.accent = box(t.obj, 2, 2, 5, h - 4, C_STALE, 0, 0);
            const lv_font_t* nf = kind == TileKind::Grid ? &dash_font_label_22 : &dash_font_label_16;
            t.name = label(t.obj, nf, C_LABEL, name);
            lv_obj_set_pos(t.name, 14, 6);
            t.unit = label(t.obj, &dash_font_label_16, C_UNIT, tileUnit(c));
            lv_obj_align(t.unit, LV_ALIGN_TOP_RIGHT, -10, 8);
            t.value = valueBox(t, t.obj, &dash_font_value_60, C_VALUE, w - 24, LV_ALIGN_BOTTOM_RIGHT, -10,
                               kind == TileKind::Grid ? -12 : 2, false);
            break;
        }
        case TileKind::Bottom: {
            t.accent = box(t.obj, 2, 2, 5, h - 4, C_STALE, 0, 0);
            t.name = label(t.obj, &dash_font_label_16, C_LABEL, name);
            lv_obj_set_pos(t.name, 14, 5);
            t.unit = label(t.obj, &dash_font_label_16, C_UNIT, tileUnit(c));
            lv_obj_align(t.unit, LV_ALIGN_BOTTOM_LEFT, 14, -5);
            t.value = valueBox(t, t.obj, &dash_font_value_40, C_VALUE, w - 24, LV_ALIGN_RIGHT_MID, -10, 0, false);
            break;
        }
    }
    if (c.paramId == 0) {
        lv_label_set_text(t.name, kind == TileKind::Bar ? "HOLD TO ASSIGN BAR" : "HOLD TO ASSIGN");
        lv_obj_set_style_text_color(t.name, col(C_STALE), 0);
    }
}

void applyTileStyle(TileW& t, TileState st, bool blink) {
    uint32_t bg = C_TILE, border = C_BORDER, value = C_VALUE, accent = C_OK, name = C_LABEL;
    switch (st) {
        case TileState::Empty:
        case TileState::NoData:
        case TileState::Stale:
            value = C_STALE;
            accent = C_STALE;
            break;
        case TileState::Normal:
            break;
        case TileState::Warn:
            bg = C_WARN_BG;
            border = C_WARN;
            value = C_WARN;
            accent = C_WARN;
            break;
        case TileState::Alarm:
            bg = blink ? C_ALARM : C_ALARM_DIM;
            border = C_ALARM;
            accent = C_VALUE;
            name = C_VALUE;
            break;
    }
    if (t.kind == TileKind::Bar) {
        txtCol(t.value, st == TileState::Alarm ? C_ALARM : value);
        return;
    }
    bgCol(t.obj, bg);
    bdCol(t.obj, border);
    txtCol(t.value, value);
    if (cfgTile(t.slot).paramId) txtCol(t.name, name);
    if (t.unit) txtCol(t.unit, st == TileState::Alarm ? C_VALUE : C_UNIT);
    if (t.accent) bgCol(t.accent, accent);
}

// Value range covered by segment i. Ranges crossing zero use the 1/3 zero point (kZeroSegs).
void segRange(const TileCfg& c, int i, float& a, float& b) {
    float lo = c.rangeMin, hi = c.rangeMax;
    if (hi <= lo) hi = lo + 1;
    if (lo < 0 && hi > 0) {
        if (i < kZeroSegs) {
            float w = -lo / kZeroSegs;
            a = lo + i * w;
            b = a + w;
        } else {
            float w = hi / (kSegs - kZeroSegs);
            a = (i - kZeroSegs) * w;
            b = a + w;
        }
    } else {
        float w = (hi - lo) / kSegs;
        a = lo + i * w;
        b = a + w;
    }
}

void updateBar(TileW& t, const TileCfg& c, TileState st, float v) {
    float lo = c.rangeMin, hi = c.rangeMax;
    if (hi <= lo) hi = lo + 1;
    bool live = st == TileState::Normal || st == TileState::Warn || st == TileState::Alarm;
    float zero = lo < 0 && hi > 0 ? 0 : lo;
    // Encode the lit extent as an int so we only restyle when it changes.
    int key = -1000;
    if (live) {
        key = 0;
        for (int i = 0; i < kSegs; ++i) {
            float a, b;
            segRange(c, i, a, b);
            if (v >= a) key = i + 1;
        }
    }
    if (key == t.lastSegs && t.lastBlink == g.blink) return;
    t.lastSegs = key;
    t.lastBlink = g.blink;
    for (int i = 0; i < kSegs; ++i) {
        float a, b;
        segRange(c, i, a, b);
        float mid = (a + b) / 2;
        bool lit = live && ((v >= zero && mid >= zero && a < v) || (v < zero && mid < zero && b > v));
        uint32_t c2 = C_SEG_OFF;
        if (lit) {
            if (mid < 0) c2 = C_REGEN;
            else if ((c.limits & kAlarmHi) && mid >= c.alarmHi) c2 = (st == TileState::Alarm && !g.blink) ? C_ALARM_DIM : C_ALARM;
            else if ((c.limits & kWarnHi) && mid >= c.warnHi) c2 = C_WARN;
            else c2 = C_OK;
        }
        if (t.segCol[i] != c2) {
            t.segCol[i] = c2;
            bgCol(t.seg[i], c2);
        }
    }
}

void refreshTile(TileW& t, uint32_t now) {
    const TileCfg& c = cfgTile(t.slot);
    char buf[24];
    g.host->lockData();
    TileState st = evalTile(c, *g.store, now);
    // A value past its ZombieVerter limit also shows as an alarm on its own tile, so the readout
    // behind the red flash is easy to spot.
    for (int i = 0; i < g.limits.count() && c.paramId; ++i)
        if (g.limits.breach(i).rule->valueId == c.paramId) st = TileState::Alarm;
    formatValue(c, *g.store, now, buf, sizeof(buf));
    const Signal* s = c.paramId ? g.store->get(c.paramId) : nullptr;
    float v = s ? s->value : 0;
    g.host->unlockData();

    if (t.kind == TileKind::Bar) {
        updateBar(t, c, st, v);
        char withUnit[40];
        std::snprintf(withUnit, sizeof(withUnit), "%s %s", buf, tileUnit(c));
        if (std::strcmp(withUnit, t.lastText) != 0 && (now - t.lastTextMs >= kValuePeriodMs || (int)st != t.lastState)) {
            t.lastTextMs = now;
            std::snprintf(t.lastText, sizeof(t.lastText), "%s", withUnit);
            valueText(t, withUnit);
        }
    } else if (std::strcmp(buf, t.lastText) != 0 &&
               (now - t.lastTextMs >= kValuePeriodMs || (int)st != t.lastState)) {
        t.lastTextMs = now;
        std::snprintf(t.lastText, sizeof(t.lastText), "%s", buf);
        if (t.kind == TileKind::Center)
            valueFont(t, fitsBigFont(buf) ? &dash_font_big_160 : &dash_font_value_60);
        else if (t.kind == TileKind::Side || t.kind == TileKind::Grid)
            valueFont(t, std::strlen(buf) > 6 ? &dash_font_value_40 : &dash_font_value_60);
        else if (t.kind == TileKind::Bottom)
            valueFont(t, std::strlen(buf) > 8 ? &dash_font_label_22 : &dash_font_value_40);
        valueText(t, buf);
    }
    bool blinkMatters = st == TileState::Alarm;
    if ((int)st != t.lastState || (blinkMatters && t.lastBlink != g.blink)) {
        applyTileStyle(t, st, g.blink);
        t.lastState = (int)st;
        if (t.kind != TileKind::Bar) t.lastBlink = g.blink;
    }
}

// ---------------------------------------------------------------- status bar
void onFaultTap(lv_event_t*);

void buildStatus() {
    g.status = box(g.scr, 0, 450, W, 30, C_PANEL, 0, 0);
    lv_obj_set_style_border_side(g.status, LV_BORDER_SIDE_TOP, 0);
    lv_obj_set_style_border_color(g.status, col(C_BORDER), 0);
    lv_obj_set_style_border_width(g.status, 1, 0);
    lv_obj_add_flag(g.status, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(g.status, onStatusLongPress, LV_EVENT_LONG_PRESSED, nullptr);

    g.opmode = box(g.status, 6, 3, 120, 24, C_STALE, 0, 4);
    g.opmodeTxt = label(g.opmode, &dash_font_label_16, C_BG, "---");
    lv_obj_center(g.opmodeTxt);

    g.msg = label(g.status, &dash_font_label_16, C_LABEL, "");
    lv_obj_set_pos(g.msg, 140, 6);
    lv_obj_set_width(g.msg, 420);
    lv_label_set_long_mode(g.msg, LV_LABEL_LONG_CLIP);

    g.link = label(g.status, &dash_font_label_16, C_UNIT, "");
    lv_obj_align(g.link, LV_ALIGN_RIGHT_MID, -120, 0);

    g.pageLbl = label(g.status, &dash_font_label_16, C_LABEL, "");
    lv_obj_align(g.pageLbl, LV_ALIGN_RIGHT_MID, -8, 0);
    lv_obj_add_flag(g.pageLbl, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_ext_click_area(g.pageLbl, 12);
    lv_obj_add_event_cb(g.pageLbl, onPageTap, LV_EVENT_SHORT_CLICKED, nullptr);

    // Fault banner over the message area, drawn above the link text: tap to cycle when there is
    // more than one message.
    g.fltBox = box(g.status, 132, 2, 450, 26, C_ALARM, 0, 4);
    lv_obj_add_flag(g.fltBox, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(g.fltBox, LV_OBJ_FLAG_EVENT_BUBBLE);  // long press still opens Settings
    lv_obj_add_event_cb(g.fltBox, onFaultTap, LV_EVENT_SHORT_CLICKED, nullptr);
    g.fltTxt = label(g.fltBox, &dash_font_label_16, C_VALUE, "");
    lv_obj_set_width(g.fltTxt, 390);
    lv_label_set_long_mode(g.fltTxt, LV_LABEL_LONG_CLIP);
    lv_obj_align(g.fltTxt, LV_ALIGN_LEFT_MID, 6, 0);
    g.fltCnt = label(g.fltBox, &dash_font_label_16, C_VALUE, "");
    lv_obj_align(g.fltCnt, LV_ALIGN_RIGHT_MID, -6, 0);
    lv_obj_add_flag(g.fltBox, LV_OBJ_FLAG_HIDDEN);
}

void refreshStatus(uint32_t now) {
    char buf[96];
    // Opmode pill
    g.host->lockData();
    const Signal* op = g.store->get(kIdOpmode);
    bool opFresh = op && op->valid && !g.store->stale(kIdOpmode, now, 1500);
    int opv = opFresh ? (int)std::lround(op->value) : -1;
    const Signal* le = g.store->get(kIdLasterr);
    bool leFresh = le && le->valid && !g.store->stale(kIdLasterr, now, 2500);
    int lev = leFresh ? (int)std::lround(le->value) : 0;
    g.host->unlockData();

    uint32_t pill = C_STALE;
    const char* opTxt = "NO DATA";
    if (opFresh) {
        const ParamInfo* p = findParam(kIdOpmode);
        static char tmp[24];
        enumText(*p, opv, tmp, sizeof(tmp));
        upperCopy(tmp, sizeof(tmp), tmp);
        opTxt = tmp;
        pill = opv == 1 ? C_OK : opv == 3 ? C_ALARM : opv == 0 ? C_STALE : C_WARN;  // Run / PchFail / Off / other
    }
    bgCol(g.opmode, pill);
    if (std::strcmp(lv_label_get_text(g.opmodeTxt), opTxt) != 0) lv_label_set_text(g.opmodeTxt, opTxt);

    // Message: first alarm on this page, else ZombieVerter last error, else blank.
    buf[0] = 0;
    uint32_t mc = C_LABEL;
    for (int i = 0; i < kSlots; ++i) {
        if (g.tiles[i].lastState == (int)TileState::Alarm) {
            char name[24];
            upperCopy(name, sizeof(name), tileLabel(cfgTile(i)));
            std::snprintf(buf, sizeof(buf), "ALARM  %s  %s %s", name, g.tiles[i].kind == TileKind::Bar ? "" : g.tiles[i].lastText,
                          g.tiles[i].kind == TileKind::Bar ? g.tiles[i].lastText : tileUnit(cfgTile(i)));
            mc = g.blink ? C_ALARM : C_VALUE;
            break;
        }
    }
    if (!buf[0] && lev > 0) {
        const ParamInfo* p = findParam(kIdLasterr);
        char e[32];
        enumText(*p, lev, e, sizeof(e));
        std::snprintf(buf, sizeof(buf), "ZV LAST ERROR  %s", e);
        mc = C_WARN;
    }
    if (std::strcmp(lv_label_get_text(g.msg), buf) != 0) lv_label_set_text(g.msg, buf);
    txtCol(g.msg, mc);

    UiDiag d = g.host->diag();
    uint32_t lc = C_UNIT;
    if (d.demo) {
        // Never let demo data pass for live data: amber, always labelled, with the cycle clock.
        std::snprintf(buf, sizeof(buf), "DEMO  WLTP %s  %u s", d.demoPhase, (unsigned)d.demoSecond);
        lc = C_WARN;
    } else if (g.cfg->settings.listenOnly) {
        std::snprintf(buf, sizeof(buf), "LISTEN-ONLY  %s", d.bus);
    } else if (d.link == LinkState::Ok) {
        std::snprintf(buf, sizeof(buf), "ZV LINK %lu ms", (unsigned long)d.sdo.lastRoundTripMs);
        lc = C_OK;
    } else if (d.link == LinkState::NoResponse) {
        std::snprintf(buf, sizeof(buf), "ZV NO RESPONSE  %s", d.bus);
        lc = C_ALARM;
    } else {
        std::snprintf(buf, sizeof(buf), "CAN %s", d.bus);
    }
    if (g.cfg->settings.showFps && d.fps >= 0) {
        size_t n = std::strlen(buf);
        std::snprintf(buf + n, sizeof(buf) - n, "   %d FPS", (int)d.fps);
    }
    // Link text (round-trip time) changes every poll; show it at 2 Hz unless the state changes.
    static uint32_t linkMs = 0;
    static uint32_t linkCol = 0;
    if (std::strcmp(lv_label_get_text(g.link), buf) != 0 && (now - linkMs >= 500 || lc != linkCol)) {
        lv_label_set_text(g.link, buf);
        lv_obj_align(g.link, LV_ALIGN_RIGHT_MID, -120, 0);
        linkMs = now;
        linkCol = lc;
    }
    txtCol(g.link, lc);

    std::snprintf(buf, sizeof(buf), "%s  %d/%d", g.cfg->pages[g.page].name, g.page + 1, kPages);
    if (std::strcmp(lv_label_get_text(g.pageLbl), buf) != 0) {
        lv_label_set_text(g.pageLbl, buf);
        lv_obj_align(g.pageLbl, LV_ALIGN_RIGHT_MID, -8, 0);
    }
}

// ---------------------------------------------------------------- page build
// ---------------------------------------------------------------- fuse heating strip
// FUSE I2T: estimated heat in the main HV fuse as % of its predicted melt point (FuseModel), fed
// by pack current. An indicator of how hard the fuse is being worked, not a protection.
void buildFuseStrip(int x, int y, int w, int h) {
    g.fuseObj = box(g.pageRoot, x, y, w, h, C_BG, 0, 0);
    lv_obj_clear_flag(g.fuseObj, LV_OBJ_FLAG_CLICKABLE);
    g.fuseName = label(g.fuseObj, &dash_font_label_16, C_LABEL, "FUSE I2T");
    lv_obj_align(g.fuseName, LV_ALIGN_LEFT_MID, 4, 0);
    g.fuseTxt = label(g.fuseObj, &dash_font_label_16, C_UNIT, "");
    lv_obj_align(g.fuseTxt, LV_ALIGN_RIGHT_MID, -4, 0);
    g.fuseLast[0] = 0;
    const int segW = 12, gap = 2, x0 = 84;
    for (int i = 0; i < kSegs; ++i) {
        g.fuseSeg[i] = box(g.fuseObj, x0 + i * (segW + gap), 3, segW, h - 6, C_SEG_OFF, 0, 0);
        g.fuseSegCol[i] = C_SEG_OFF;
    }
}

// ----------------------------------------------------------------- ZombieVerter limit flash
// Lives on the system layer, above pages, Settings and the editor, and never takes touches, so
// the screen stays usable while it flashes. Not latched: it stops once every value is back
// inside its limit (with a little hysteresis, see limit_watch.cpp).
void buildLimitFlash() {
    lv_obj_t* sys = lv_layer_sys();
    g.limFlash = box(sys, 0, 0, W, H, C_ALARM, 0, 0);
    lv_obj_set_style_bg_opa(g.limFlash, LV_OPA_50, 0);  // readouts stay readable through it
    lv_obj_clear_flag(g.limFlash, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(g.limFlash, LV_OBJ_FLAG_HIDDEN);
}

void fmtLimitValue(char* b, size_t n, const ParamInfo* pi, float v) {
    float a = std::fabs(v);
    int dec = a < 10 ? 2 : a < 1000 ? 1 : 0;
    std::snprintf(b, n, "%.*f%s%s", dec, (double)v, pi && pi->unit[0] ? " " : "", pi ? pi->unit : "");
}

// Limit breach lines for the fault banner (dash-side, red).
char gLimTxt[kLimitRuleCount][72];

void onFaultTap(lv_event_t*) {
    // Cycle through the messages; after 10 s untouched the banner goes back to the top one.
    if (g.fltShown <= 1) return;
    g.fltSelIdx = g.fltSelIdx < 0 ? 1 : (g.fltSelIdx + 1) % g.fltShown;
    g.fltSelMs = g.host->nowMs();
}

void refreshLimits(uint32_t now) {
    g.host->lockData();
    int n = g.limits.update(*g.store, now);
    FaultInputs fi = readFaults(*g.store, now);
    g.host->unlockData();

    // Message list: limit breaches and ZombieVerter faults, red first.
    FaultMsg zv[40];
    int nz = faultList(fi, zv, 40);
    FaultMsg all[56];
    int na = 0;
    for (int i = 0; i < nz && zv[i].tier == FaultTier::Red; ++i) all[na++] = zv[i];
    for (int i = 0; i < n && na < 56; ++i) {
        const LimitBreach& b = g.limits.breach(i);
        const ParamInfo* vi = findParam(b.rule->valueId);
        const ParamInfo* li = findParam(b.rule->limitId);
        char v[24], l[24];
        fmtLimitValue(v, sizeof(v), vi, b.value);
        fmtLimitValue(l, sizeof(l), vi, b.limit);
        std::snprintf(gLimTxt[i], sizeof(gLimTxt[i]), "LIMIT  %s %s %s %s %s", vi ? vi->name : "?", v,
                      b.rule->above ? ">" : "<", li ? li->name : "?", l);
        all[na++] = FaultMsg{FaultTier::Red, (uint16_t)(0x400 + i), gLimTxt[i], "Past the ZombieVerter's own limit."};
    }
    for (int i = 0; i < nz && na < 56; ++i)
        if (zv[i].tier != FaultTier::Red) all[na++] = zv[i];
    g.fltShown = na;

    // Red flash: continuous while a limit is breached, 5 s when a new red fault appears.
    uint32_t redNow = fi.red;
    bool noDataRed = nz > 0 && zv[0].key == 0 && zv[0].tier == FaultTier::Red;
    if ((redNow & ~g.fltPrevRed) || (noDataRed && !g.fltPrevNoDataRed)) g.fltFlashUntil = now + 5000;
    g.fltPrevRed = redNow;
    g.fltPrevNoDataRed = noDataRed;
    bool flashing = n > 0 || (int32_t)(g.fltFlashUntil - now) > 0;
    bool on = flashing && (now % 1000) < 500;  // 1 Hz, 50 % duty
    if (on != g.limFlashOn) {
        g.limFlashOn = on;
        if (on) lv_obj_clear_flag(g.limFlash, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(g.limFlash, LV_OBJ_FLAG_HIDDEN);
    }

    if (na == 0) {
        if (g.fltLast[0]) {
            g.fltLast[0] = 0;
            lv_obj_add_flag(g.fltBox, LV_OBJ_FLAG_HIDDEN);
            lv_obj_clear_flag(g.msg, LV_OBJ_FLAG_HIDDEN);
        }
        g.fltSelIdx = -1;
        return;
    }
    if (g.fltSelIdx >= na || (g.fltSelIdx >= 0 && (uint32_t)(now - g.fltSelMs) > 10000)) g.fltSelIdx = -1;
    int sel = g.fltSelIdx < 0 ? 0 : g.fltSelIdx;
    const FaultMsg& m = all[sel];
    // Headline and action line alternate every 2.5 s (they don't fit together at this width).
    bool action = (now / 2500) % 2 == 1;
    char t[128];
    std::snprintf(t, sizeof(t), "%s", action ? m.action : m.headline);
    uint32_t bg = m.tier == FaultTier::Red ? C_ALARM : m.tier == FaultTier::Amber ? C_WARN : C_BUTTON;
    uint32_t fg = m.tier == FaultTier::Amber ? C_BG : C_VALUE;
    char cnt[12] = "";
    if (na > 1) std::snprintf(cnt, sizeof(cnt), "%d/%d", sel + 1, na);
    if (std::strcmp(t, g.fltLast) != 0 || bg != g.fltCol || std::strcmp(cnt, g.fltCntLast) != 0) {
        if (!g.fltLast[0]) {
            lv_obj_clear_flag(g.fltBox, LV_OBJ_FLAG_HIDDEN);
            lv_obj_add_flag(g.msg, LV_OBJ_FLAG_HIDDEN);
        }
        std::snprintf(g.fltLast, sizeof(g.fltLast), "%s", t);
        std::snprintf(g.fltCntLast, sizeof(g.fltCntLast), "%s", cnt);
        g.fltCol = bg;
        bgCol(g.fltBox, bg);
        lv_label_set_text(g.fltTxt, t);
        txtCol(g.fltTxt, fg);
        lv_label_set_text(g.fltCnt, cnt);
        txtCol(g.fltCnt, fg);
    }
}

void refreshFuse(uint32_t now) {
    g.host->lockData();
    const Signal* s = g.store->get(kIdIdc);
    bool fresh = s && s->valid && !g.store->stale(kIdIdc, now, 500);
    float amps = fresh ? s->value : 0;
    g.host->unlockData();
    float dt = g.fuseMs ? (now - g.fuseMs) / 1000.0f : 0;
    g.fuseMs = now;
    if (fresh) g.fuse.update(amps, dt > 1 ? 1 : dt);  // stale: freeze (unknown current)
    g.fuseLive = fresh;
    if (!g.fuseObj) return;

    float heat = g.fuse.heat();
    int lit = fresh ? (int)std::lround(heat * kSegs) : 0;
    for (int i = 0; i < kSegs; ++i) {
        float frac = (i + 0.5f) / kSegs;
        uint32_t c2 = C_SEG_OFF;
        if (i < lit) c2 = frac >= 0.8f ? (g.blink ? C_ALARM : C_ALARM_DIM) : frac >= 0.5f ? C_WARN : C_OK;
        if (g.fuseSegCol[i] != c2) {
            g.fuseSegCol[i] = c2;
            bgCol(g.fuseSeg[i], c2);
        }
    }
    char buf[40];
    uint32_t tc = C_UNIT;
    if (!fresh) {
        std::snprintf(buf, sizeof(buf), "---");
    } else {
        float ttm = g.fuse.secondsToMelt(amps);
        if (ttm >= 0 && ttm < 600)
            std::snprintf(buf, sizeof(buf), "%d%%  MELT %.0f s", (int)std::lround(heat * 100), (double)(ttm < 1 ? 1 : ttm));
        else
            std::snprintf(buf, sizeof(buf), "%d%%", (int)std::lround(heat * 100));
        tc = heat >= 0.8f ? C_ALARM : heat >= 0.5f ? C_WARN : C_VALUE;
    }
    if (std::strcmp(buf, g.fuseLast) != 0) {
        std::snprintf(g.fuseLast, sizeof(g.fuseLast), "%s", buf);
        lv_label_set_text(g.fuseTxt, buf);
        lv_obj_align(g.fuseTxt, LV_ALIGN_RIGHT_MID, -4, 0);
    }
    txtCol(g.fuseTxt, tc);
}

void buildPage() {
    if (g.pageRoot) lv_obj_del(g.pageRoot);
    g.fuseObj = nullptr;  // children of pageRoot
    g.pageRoot = box(g.scr, 0, 0, W, 450, C_BG, 0, 0);
    lv_obj_add_flag(g.pageRoot, LV_OBJ_FLAG_GESTURE_BUBBLE);
    const PageCfg& p = g.cfg->pages[g.page];
    if (p.type == PageType::Drive) {
        makeTile(g.tiles[0], TileKind::Bar, 0, 6, 2, 788, 50);
        buildFuseStrip(6, 54, 788, 16);
        makeTile(g.tiles[1], TileKind::Center, 1, 214, 72, 372, 302);
        for (int i = 0; i < 3; ++i) {
            makeTile(g.tiles[2 + i], TileKind::Side, 2 + i, 6, 72 + i * 102, 200, 98);
            makeTile(g.tiles[5 + i], TileKind::Side, 5 + i, 594, 72 + i * 102, 200, 98);
        }
        for (int i = 0; i < 4; ++i) makeTile(g.tiles[8 + i], TileKind::Bottom, 8 + i, 6 + i * 198, 380, 194, 64);
    } else {
        for (int r = 0; r < 3; ++r)
            for (int c = 0; c < 4; ++c) {
                int s = r * 4 + c;
                makeTile(g.tiles[s], TileKind::Grid, s, 6 + c * 198, 6 + r * 146, 194, 142);
            }
    }
}

// ================================================================= editor
struct Editor {
    int page = 0, slot = 0;
    TileCfg t{};
    lv_obj_t* root = nullptr;
    lv_obj_t* catDd = nullptr;
    lv_obj_t* search = nullptr;
    lv_obj_t* list = nullptr;
    lv_obj_t* selLbl = nullptr;
    lv_obj_t* labelTa = nullptr;
    lv_obj_t* decLbl = nullptr;
    lv_obj_t* rateBm = nullptr;
    lv_obj_t* limCb[4] = {};
    lv_obj_t* limTa[4] = {};
    lv_obj_t* rangeTa[2] = {};
    lv_obj_t* kb = nullptr;
    lv_obj_t* right = nullptr;
    const char* cats[40] = {};
    int nCats = 0;
} ed;

const char* rateMap[] = {"1 Hz", "4 Hz", "10 Hz", ""};

void closeOverlay() {
    if (g.overlay) lv_obj_del(g.overlay);
    g.overlay = nullptr;
    ed.root = nullptr;
}

lv_obj_t* button(lv_obj_t* parent, const char* txt, uint32_t bg, lv_event_cb_t cb, int w = 120, int h = 48) {
    lv_obj_t* b = lv_btn_create(parent);
    lv_obj_set_size(b, w, h);
    lv_obj_set_style_bg_color(b, col(bg), 0);
    lv_obj_set_style_radius(b, 6, 0);
    lv_obj_t* l = label(b, &dash_font_label_22, C_VALUE, txt);
    lv_obj_center(l);
    lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, nullptr);
    return b;
}

void fmtNum(char* b, int n, float v) {
    std::snprintf(b, n, "%g", (double)v);
}

void edShowDecimals() {
    char b[16];
    if (ed.t.decimals < 0) std::snprintf(b, sizeof(b), "AUTO");
    else std::snprintf(b, sizeof(b), "%d", ed.t.decimals);
    lv_label_set_text(ed.decLbl, b);
}

void edShowSelection() {
    const ParamInfo* p = findParam(ed.t.paramId);
    char b[80];
    if (p) std::snprintf(b, sizeof(b), "%s  [%s]  id %u", p->name, p->unit[0] ? p->unit : (p->enums ? "list" : "-"), p->id);
    else std::snprintf(b, sizeof(b), "(empty)");
    lv_label_set_text(ed.selLbl, b);
}

void edLoadFields() {
    edShowSelection();
    lv_textarea_set_text(ed.labelTa, ed.t.label);
    edShowDecimals();
    lv_btnmatrix_set_btn_ctrl(ed.rateBm, (uint16_t)ed.t.rate, LV_BTNMATRIX_CTRL_CHECKED);
    const uint8_t flags[4] = {kWarnLo, kWarnHi, kAlarmLo, kAlarmHi};
    const float vals[4] = {ed.t.warnLo, ed.t.warnHi, ed.t.alarmLo, ed.t.alarmHi};
    for (int i = 0; i < 4; ++i) {
        if (ed.t.limits & flags[i]) lv_obj_add_state(ed.limCb[i], LV_STATE_CHECKED);
        else lv_obj_clear_state(ed.limCb[i], LV_STATE_CHECKED);
        char b[24];
        fmtNum(b, sizeof(b), vals[i]);
        lv_textarea_set_text(ed.limTa[i], (ed.t.limits & flags[i]) ? b : "");
    }
    if (ed.rangeTa[0]) {
        char b[24];
        fmtNum(b, sizeof(b), ed.t.rangeMin);
        lv_textarea_set_text(ed.rangeTa[0], b);
        fmtNum(b, sizeof(b), ed.t.rangeMax);
        lv_textarea_set_text(ed.rangeTa[1], b);
    }
}

bool containsCI(const char* hay, const char* needle) {
    if (!*needle) return true;
    for (; *hay; ++hay) {
        const char *h = hay, *n = needle;
        while (*h && *n && std::tolower((unsigned char)*h) == std::tolower((unsigned char)*n)) ++h, ++n;
        if (!*n) return true;
    }
    return false;
}

void onPick(lv_event_t* e) {
    uint16_t id = (uint16_t)(intptr_t)lv_event_get_user_data(e);
    tileForParam(ed.t, id);
    edLoadFields();
    // Highlight the picked row.
    lv_obj_t* btn = lv_event_get_target(e);
    uint32_t n = lv_obj_get_child_cnt(ed.list);
    for (uint32_t i = 0; i < n; ++i) lv_obj_clear_state(lv_obj_get_child(ed.list, i), LV_STATE_CHECKED);
    lv_obj_add_state(btn, LV_STATE_CHECKED);
}

void edFillList() {
    lv_obj_clean(ed.list);
    const char* q = lv_textarea_get_text(ed.search);
    int ci = lv_dropdown_get_selected(ed.catDd);
    const char* cat = ci < ed.nCats ? ed.cats[ci] : "";
    int shown = 0;
    for (int i = 0; i < kParamCount && shown < 160; ++i) {
        const ParamInfo& p = kParams[i];
        if (*q) {
            if (!containsCI(p.name, q)) continue;
        } else if (std::strcmp(p.category, cat) != 0) {
            continue;
        }
        char b[64];
        std::snprintf(b, sizeof(b), "%s   %s", p.name, p.unit);
        lv_obj_t* btn = lv_list_add_btn(ed.list, nullptr, b);
        lv_obj_set_style_text_font(btn, &dash_font_label_22, 0);
        lv_obj_set_style_bg_color(btn, col(C_BUTTON), 0);
        lv_obj_set_style_bg_color(btn, col(C_SELECT), LV_STATE_CHECKED);
        lv_obj_set_style_text_color(btn, col(C_VALUE), 0);
        lv_obj_set_style_pad_ver(btn, 10, 0);
        lv_obj_add_event_cb(btn, onPick, LV_EVENT_CLICKED, (void*)(intptr_t)p.id);
        if (p.id == ed.t.paramId) lv_obj_add_state(btn, LV_STATE_CHECKED);
        shown++;
    }
}

void onCat(lv_event_t*) {
    lv_textarea_set_text(ed.search, "");
    edFillList();
}

void onSearchChanged(lv_event_t*) { edFillList(); }

void onTaFocus(lv_event_t* e) {
    lv_obj_t* ta = lv_event_get_target(e);
    bool numeric = ta != ed.labelTa && ta != ed.search;
    lv_keyboard_set_mode(ed.kb, numeric ? LV_KEYBOARD_MODE_NUMBER : LV_KEYBOARD_MODE_TEXT_UPPER);
    lv_keyboard_set_textarea(ed.kb, ta);
    lv_obj_clear_flag(ed.kb, LV_OBJ_FLAG_HIDDEN);
    lv_obj_scroll_to_view_recursive(ta, LV_ANIM_OFF);
}

void onKbDone(lv_event_t*) {
    lv_obj_add_flag(ed.kb, LV_OBJ_FLAG_HIDDEN);
    lv_obj_t* ta = lv_keyboard_get_textarea(ed.kb);
    if (ta) lv_obj_clear_state(ta, LV_STATE_FOCUSED);
}

void onDec(lv_event_t* e) {
    int d = (int)(intptr_t)lv_event_get_user_data(e);
    int v = ed.t.decimals + d;
    if (v < -1) v = -1;
    if (v > 3) v = 3;
    ed.t.decimals = (int8_t)v;
    edShowDecimals();
}

void onLimitText(lv_event_t* e) {
    int i = (int)(intptr_t)lv_event_get_user_data(e);
    // Typing a number arms the limit; clearing it disarms.
    if (*lv_textarea_get_text(ed.limTa[i])) lv_obj_add_state(ed.limCb[i], LV_STATE_CHECKED);
    else lv_obj_clear_state(ed.limCb[i], LV_STATE_CHECKED);
}

void onCancel(lv_event_t*) { closeOverlay(); }

void onClearTile(lv_event_t*) {
    ed.t = TileCfg{};
    ed.t.decimals = -1;
    ed.t.rangeMin = cfgTile(ed.slot).rangeMin;
    ed.t.rangeMax = cfgTile(ed.slot).rangeMax;
    edLoadFields();
}

void onSave(lv_event_t*) {
    TileCfg t = ed.t;
    std::snprintf(t.label, sizeof(t.label), "%s", lv_textarea_get_text(ed.labelTa));
    uint16_t sel = lv_btnmatrix_get_selected_btn(ed.rateBm);
    for (uint16_t i = 0; i < 3; ++i)
        if (lv_btnmatrix_has_btn_ctrl(ed.rateBm, i, LV_BTNMATRIX_CTRL_CHECKED)) sel = i;
    t.rate = sel <= 2 ? (Rate)sel : Rate::Normal;
    const uint8_t flags[4] = {kWarnLo, kWarnHi, kAlarmLo, kAlarmHi};
    float* dst[4] = {&t.warnLo, &t.warnHi, &t.alarmLo, &t.alarmHi};
    t.limits = 0;
    for (int i = 0; i < 4; ++i) {
        const char* s = lv_textarea_get_text(ed.limTa[i]);
        if (lv_obj_has_state(ed.limCb[i], LV_STATE_CHECKED) && *s) {
            t.limits |= flags[i];
            *dst[i] = std::strtof(s, nullptr);
        }
    }
    if ((t.limits & kWarnHi) && (t.limits & kAlarmHi) && t.warnHi > t.alarmHi) {
        toast("Warn high must be below alarm high", C_ALARM);
        return;
    }
    if ((t.limits & kWarnLo) && (t.limits & kAlarmLo) && t.warnLo < t.alarmLo) {
        toast("Warn low must be above alarm low", C_ALARM);
        return;
    }
    if (ed.rangeTa[0]) {
        t.rangeMin = std::strtof(lv_textarea_get_text(ed.rangeTa[0]), nullptr);
        t.rangeMax = std::strtof(lv_textarea_get_text(ed.rangeTa[1]), nullptr);
        if (t.rangeMax <= t.rangeMin) {
            toast("Bar max must be above bar min", C_ALARM);
            return;
        }
    }
    g.cfg->pages[ed.page].tiles[ed.slot] = t;
    closeOverlay();
    notifyChanged();
    buildPage();
}

lv_obj_t* textarea(lv_obj_t* parent, int w, const char* placeholder, bool numeric) {
    lv_obj_t* ta = lv_textarea_create(parent);
    lv_textarea_set_one_line(ta, true);
    lv_obj_set_width(ta, w);
    lv_obj_set_style_text_font(ta, &dash_font_label_22, 0);
    lv_textarea_set_placeholder_text(ta, placeholder);
    if (numeric) lv_textarea_set_accepted_chars(ta, "0123456789.-");
    lv_obj_add_event_cb(ta, onTaFocus, LV_EVENT_FOCUSED, nullptr);
    return ta;
}

lv_obj_t* row(lv_obj_t* parent, int h = 52) {
    lv_obj_t* r = lv_obj_create(parent);
    lv_obj_remove_style_all(r);
    lv_obj_set_size(r, LV_PCT(100), h);
    lv_obj_set_flex_flow(r, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(r, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(r, 8, 0);
    noScroll(r);
    return r;
}

const char* slotName(PageType type, int slot) {
    static const char* drive[kSlots] = {"TOP BAR", "CENTRE", "LEFT 1", "LEFT 2", "LEFT 3", "RIGHT 1",
                                        "RIGHT 2", "RIGHT 3", "BOTTOM 1", "BOTTOM 2", "BOTTOM 3", "BOTTOM 4"};
    static char b[24];
    if (type == PageType::Drive) return drive[slot];
    std::snprintf(b, sizeof(b), "TILE %d", slot + 1);
    return b;
}

}  // namespace

// ---------------------------------------------------------------- public: editor
void uiOpenEditor(int page, int slot) {
    closeOverlay();
    if (page != g.page) uiShowPage(page);
    ed = Editor{};
    ed.page = page;
    ed.slot = slot;
    ed.t = g.cfg->pages[page].tiles[slot];
    bool isBar = g.cfg->pages[page].type == PageType::Drive && slot == 0;

    g.overlay = ed.root = box(lv_layer_top(), 0, 0, W, H, C_PANEL, 0, 0);
    lv_obj_add_flag(ed.root, LV_OBJ_FLAG_CLICKABLE);

    // Title
    char title[64];
    std::snprintf(title, sizeof(title), "EDIT  %s  /  %s", g.cfg->pages[page].name, slotName(g.cfg->pages[page].type, slot));
    lv_obj_t* tl = label(ed.root, &dash_font_label_22, C_WARN, title);
    lv_obj_set_pos(tl, 12, 8);
    ed.selLbl = label(ed.root, &dash_font_label_16, C_LABEL, "");
    lv_obj_set_pos(ed.selLbl, 420, 12);

    // Left: value picker
    lv_obj_t* left = box(ed.root, 8, 40, 396, 372, C_PANEL, C_BORDER, 6);
    ed.nCats = 0;
    static char catOpts[1024];
    catOpts[0] = 0;
    for (int i = 0; i < kParamCount && ed.nCats < 40; ++i) {
        bool seen = false;
        for (int k = 0; k < ed.nCats; ++k)
            if (std::strcmp(ed.cats[k], kParams[i].category) == 0) seen = true;
        if (!seen) {
            ed.cats[ed.nCats++] = kParams[i].category;
            if (catOpts[0]) std::strncat(catOpts, "\n", sizeof(catOpts) - std::strlen(catOpts) - 1);
            std::strncat(catOpts, kParams[i].category, sizeof(catOpts) - std::strlen(catOpts) - 1);
        }
    }
    ed.catDd = lv_dropdown_create(left);
    lv_dropdown_set_options(ed.catDd, catOpts);
    lv_obj_set_style_text_font(ed.catDd, &dash_font_label_22, 0);
    lv_obj_set_style_text_font(ed.catDd, &lv_font_montserrat_22, LV_PART_INDICATOR);  // arrow glyph
    lv_obj_set_pos(ed.catDd, 6, 6);
    lv_obj_set_width(ed.catDd, 200);
    lv_obj_add_event_cb(ed.catDd, onCat, LV_EVENT_VALUE_CHANGED, nullptr);
    const ParamInfo* cur = findParam(ed.t.paramId);
    if (cur)
        for (int k = 0; k < ed.nCats; ++k)
            if (std::strcmp(ed.cats[k], cur->category) == 0) lv_dropdown_set_selected(ed.catDd, k);

    ed.search = textarea(left, 176, "Search", false);
    lv_obj_set_pos(ed.search, 212, 6);
    lv_obj_add_event_cb(ed.search, onSearchChanged, LV_EVENT_VALUE_CHANGED, nullptr);

    ed.list = lv_list_create(left);
    lv_obj_set_pos(ed.list, 6, 58);
    lv_obj_set_size(ed.list, 382, 306);
    lv_obj_set_style_bg_color(ed.list, col(C_PANEL), 0);
    lv_obj_set_style_border_width(ed.list, 0, 0);
    lv_obj_set_style_pad_row(ed.list, 2, 0);

    // Right: tile settings (scrollable so the keyboard never hides a field)
    ed.right = lv_obj_create(ed.root);
    lv_obj_set_pos(ed.right, 412, 40);
    lv_obj_set_size(ed.right, 380, 372);
    lv_obj_set_style_bg_color(ed.right, col(C_PANEL), 0);
    lv_obj_set_style_border_color(ed.right, col(C_BORDER), 0);
    lv_obj_set_flex_flow(ed.right, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(ed.right, 4, 0);
    lv_obj_set_style_pad_all(ed.right, 8, 0);

    lv_obj_t* r = row(ed.right);
    label(r, &dash_font_label_22, C_LABEL, "Label");
    ed.labelTa = textarea(r, 250, "(value name)", false);
    lv_textarea_set_max_length(ed.labelTa, sizeof(TileCfg::label) - 1);

    r = row(ed.right);
    label(r, &dash_font_label_22, C_LABEL, "Decimals");
    lv_obj_t* b = button(r, "-", C_BUTTON, onDec, 56, 44);
    lv_obj_remove_event_cb(b, onDec);
    lv_obj_add_event_cb(b, onDec, LV_EVENT_CLICKED, (void*)(intptr_t)-1);
    ed.decLbl = label(r, &dash_font_label_22, C_VALUE, "");
    lv_obj_set_width(ed.decLbl, 70);
    lv_obj_set_style_text_align(ed.decLbl, LV_TEXT_ALIGN_CENTER, 0);
    b = button(r, "+", C_BUTTON, onDec, 56, 44);
    lv_obj_remove_event_cb(b, onDec);
    lv_obj_add_event_cb(b, onDec, LV_EVENT_CLICKED, (void*)(intptr_t)1);

    r = row(ed.right);
    label(r, &dash_font_label_22, C_LABEL, "Update");
    ed.rateBm = lv_btnmatrix_create(r);
    lv_btnmatrix_set_map(ed.rateBm, rateMap);
    lv_btnmatrix_set_btn_ctrl_all(ed.rateBm, LV_BTNMATRIX_CTRL_CHECKABLE);
    lv_btnmatrix_set_one_checked(ed.rateBm, true);
    lv_obj_set_size(ed.rateBm, 270, 52);
    lv_obj_set_style_pad_all(ed.rateBm, 4, 0);
    lv_obj_set_style_text_font(ed.rateBm, &dash_font_label_22, LV_PART_ITEMS);
    lv_obj_set_style_bg_color(ed.rateBm, col(C_BUTTON), LV_PART_ITEMS);
    lv_obj_set_style_bg_color(ed.rateBm, col(C_SELECT), (lv_style_selector_t)LV_PART_ITEMS | LV_STATE_CHECKED);
    lv_obj_set_style_text_color(ed.rateBm, col(C_VALUE), LV_PART_ITEMS);

    const char* limNames[4] = {"Warn below", "Warn above", "Alarm below", "Alarm above"};
    for (int i = 0; i < 4; ++i) {
        r = row(ed.right);
        ed.limCb[i] = lv_checkbox_create(r);
        lv_checkbox_set_text(ed.limCb[i], limNames[i]);
        lv_obj_set_style_text_font(ed.limCb[i], &dash_font_label_22, 0);
        lv_obj_set_style_text_font(ed.limCb[i], &lv_font_montserrat_22, LV_PART_INDICATOR);  // tick glyph
        lv_obj_set_width(ed.limCb[i], 190);
        ed.limTa[i] = textarea(r, 150, "off", true);
        lv_obj_add_event_cb(ed.limTa[i], onLimitText, LV_EVENT_VALUE_CHANGED, (void*)(intptr_t)i);
    }
    if (isBar) {
        r = row(ed.right);
        label(r, &dash_font_label_22, C_LABEL, "Bar min");
        ed.rangeTa[0] = textarea(r, 90, "0", true);
        label(r, &dash_font_label_22, C_LABEL, "max");
        ed.rangeTa[1] = textarea(r, 90, "100", true);
    }
    lv_obj_t* note = label(ed.right, &dash_font_label_16, C_UNIT,
                           "Colours only. Protection stays in the ZombieVerter,\nBMS and hardware interlocks.");
    (void)note;

    // Bottom buttons
    lv_obj_t* bc = button(ed.root, "CANCEL", C_BUTTON, onCancel, 150, 52);
    lv_obj_set_pos(bc, 8, 420);
    lv_obj_t* bclr = button(ed.root, "CLEAR TILE", C_WARN_BTN, onClearTile, 170, 52);
    lv_obj_set_pos(bclr, 412, 420);
    lv_obj_t* bs = button(ed.root, "SAVE", C_GOOD_BG, onSave, 190, 52);
    lv_obj_set_pos(bs, 602, 420);

    ed.kb = lv_keyboard_create(ed.root);
    lv_obj_set_size(ed.kb, W, 220);
    lv_obj_set_style_text_font(ed.kb, &lv_font_montserrat_22, LV_PART_ITEMS);  // key symbols
    lv_obj_align(ed.kb, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_obj_add_flag(ed.kb, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_event_cb(ed.kb, onKbDone, LV_EVENT_READY, nullptr);
    lv_obj_add_event_cb(ed.kb, onKbDone, LV_EVENT_CANCEL, nullptr);

    edLoadFields();
    edFillList();
}

// ================================================================= settings
namespace {
struct SettingsUi {
    lv_obj_t* listenSw = nullptr;
    lv_obj_t* lockSw = nullptr;
    lv_obj_t* fpsSw = nullptr;
    lv_obj_t* rate = nullptr;
    lv_obj_t* rateLbl = nullptr;
    lv_obj_t* bright = nullptr;
    lv_obj_t* brightLbl = nullptr;
    lv_obj_t* diag = nullptr;
    lv_timer_t* timer = nullptr;
} st;

void stRateLabel() {
    char b[48];
    std::snprintf(b, sizeof(b), "Max SDO requests: %d /s", (int)lv_slider_get_value(st.rate));
    lv_label_set_text(st.rateLbl, b);
}

// Brightness: previewed live while dragging, saved by DONE, reverted if Settings closes any other way.
void applyBrightness(int pct) {
    g.host->setBrightness(pct);
    lv_obj_invalidate(lv_scr_act());  // every pixel changes, so redraw the whole frame once
}

void stBrightLabel() {
    char b[24];
    std::snprintf(b, sizeof(b), "BRIGHTNESS %d%%", (int)lv_slider_get_value(st.bright));
    lv_label_set_text(st.brightLbl, b);
}

void stBrightChanged(lv_event_t*) {
    stBrightLabel();
    applyBrightness((int)lv_slider_get_value(st.bright));
}

void stDiag(lv_timer_t*) {
    if (!st.diag) return;
    UiDiag d = g.host->diag();
    char b[480];
    char fps[64] = "not measured";
    if (d.fps >= 0)
        std::snprintf(fps, sizeof(fps), "%d redraws/s, %.1f ms render, %lu px each", (int)d.fps, (double)d.renderMs,
                      (unsigned long)d.pxPerFrame);
    std::snprintf(b, sizeof(b),
                  "Display: %s\n"
                  "ZombieVerter SDO node %u  (requests 0x%03X, replies 0x%03X)\n"
                  "Bus state: %s      Frames received: %lu\n"
                  "Requests %lu   Replies %lu   Timeouts %lu   Aborts %lu   Stray %lu\n"
                  "Last round trip %lu ms      TX refused by read-only gate: %lu\n"
                  "Parameter table: ZombieVerter firmware %s, %d entries",
                  fps, g.cfg->settings.nodeId, 0x600 + g.cfg->settings.nodeId, 0x580 + g.cfg->settings.nodeId, d.bus,
                  (unsigned long)d.rxFrames, (unsigned long)d.sdo.requests, (unsigned long)d.sdo.replies,
                  (unsigned long)d.sdo.timeouts, (unsigned long)d.sdo.aborts, (unsigned long)d.sdo.stray,
                  (unsigned long)d.sdo.lastRoundTripMs, (unsigned long)d.txBlocked, kZvFirmwareVersion, kParamCount);
    lv_label_set_text(st.diag, b);
}

void stClose(lv_event_t*) {
    Settings& s = g.cfg->settings;
    s.listenOnly = lv_obj_has_state(st.listenSw, LV_STATE_CHECKED) ? 1 : 0;
    s.editLockMoving = lv_obj_has_state(st.lockSw, LV_STATE_CHECKED) ? 1 : 0;
    s.showFps = lv_obj_has_state(st.fpsSw, LV_STATE_CHECKED) ? 1 : 0;
    s.maxRequestsPerSec = (uint16_t)lv_slider_get_value(st.rate);
    s.brightness = (uint8_t)lv_slider_get_value(st.bright);
    if (st.timer) lv_timer_del(st.timer);
    st = SettingsUi{};
    closeOverlay();
    notifyChanged();
}

void stRateChanged(lv_event_t*) { stRateLabel(); }

// Demo interlock: refuse to start while a real ZombieVerter is answering, so demo values can't
// replace live ones in a running car. The demo is never saved: it is off after every power-up.
void stDemo(lv_event_t* e) {
    UiDiag d = g.host->diag();
    if (d.demo) {
        g.host->setDemo(false);
        toast("Demo stopped", C_OK);
    } else if (d.link == LinkState::Ok) {
        toast("Demo refused: ZombieVerter is answering", C_ALARM);
        return;
    } else if (!g.host->setDemo(true)) {
        toast("No demo on this build", C_WARN);
        return;
    } else {
        toast("WLTP demo running (no CAN traffic)", C_WARN);
    }
    stClose(e);  // keeps any switch changes, closes Settings
}

void stResetPage(lv_event_t*) {
    pageDefaults(*g.cfg, g.page);
    notifyChanged();
    buildPage();
    toast("Page reset to defaults", C_OK);
}

lv_obj_t* stSwitchRow(lv_obj_t* parent, const char* text, bool on) {
    lv_obj_t* r = row(parent, 50);
    lv_obj_t* sw = lv_switch_create(r);
    if (on) lv_obj_add_state(sw, LV_STATE_CHECKED);
    label(r, &dash_font_label_22, C_LABEL, text);
    return sw;
}
}  // namespace

void uiOpenSettings() {
    closeOverlay();
    g.overlay = box(lv_layer_top(), 0, 0, W, H, C_PANEL, 0, 0);
    lv_obj_add_flag(g.overlay, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_t* tl = label(g.overlay, &dash_font_label_22, C_WARN, "SETTINGS");
    lv_obj_set_pos(tl, 12, 8);
    st.brightLbl = label(g.overlay, &dash_font_label_22, C_LABEL, "");
    lv_obj_set_pos(st.brightLbl, 300, 8);
    st.bright = lv_slider_create(g.overlay);
    lv_obj_set_pos(st.bright, 490, 16);
    lv_obj_set_width(st.bright, 280);
    lv_slider_set_range(st.bright, kMinBrightness, 100);
    lv_slider_set_value(st.bright, g.cfg->settings.brightness, LV_ANIM_OFF);
    lv_obj_add_event_cb(st.bright, stBrightChanged, LV_EVENT_VALUE_CHANGED, nullptr);
    lv_obj_set_ext_click_area(st.bright, 14);  // easier to grab with a gloved finger
    stBrightLabel();

    lv_obj_t* body = lv_obj_create(g.overlay);
    lv_obj_set_pos(body, 8, 40);
    lv_obj_set_size(body, 784, 372);
    lv_obj_set_style_bg_color(body, col(C_PANEL), 0);
    lv_obj_set_style_border_color(body, col(C_BORDER), 0);
    lv_obj_set_flex_flow(body, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(body, 6, 0);

    const Settings& s = g.cfg->settings;
    st.listenSw = stSwitchRow(body, "Listen-only: never transmit (CAN-map frames only)", s.listenOnly);
    st.lockSw = stSwitchRow(body, "Lock layout editing while the car is moving", s.editLockMoving);
    st.fpsSw = stSwitchRow(body, "Show display frame rate on the status bar", s.showFps);
    st.rateLbl = label(body, &dash_font_label_22, C_LABEL, "");
    st.rate = lv_slider_create(body);
    lv_obj_set_width(st.rate, 700);
    lv_slider_set_range(st.rate, 20, 200);
    lv_slider_set_value(st.rate, s.maxRequestsPerSec, LV_ANIM_OFF);
    lv_obj_add_event_cb(st.rate, stRateChanged, LV_EVENT_VALUE_CHANGED, nullptr);
    stRateLabel();
    st.diag = label(body, &dash_font_label_16, C_UNIT, "");
    stDiag(nullptr);
    st.timer = lv_timer_create(stDiag, 500, nullptr);

    lv_obj_t* br = button(g.overlay, "RESET THIS PAGE", C_ALARM_BTN, stResetPage, 230, 52);
    lv_obj_set_pos(br, 8, 420);
    lv_obj_t* bd = button(g.overlay, g.host->diag().demo ? "STOP DEMO" : "PLAY WLTP DEMO", C_BUTTON, stDemo, 230, 52);
    lv_obj_set_pos(bd, 285, 420);
    lv_obj_t* bc = button(g.overlay, "DONE", C_GOOD_BG, stClose, 190, 52);
    lv_obj_set_pos(bc, 602, 420);
}

void uiCloseOverlays() {
    if (st.timer) {
        lv_timer_del(st.timer);
        st = SettingsUi{};
        applyBrightness(g.cfg->settings.brightness);  // closed without DONE: drop the preview
    }
    closeOverlay();
}

// ================================================================= public
void uiInit(DashConfig* cfg, SignalStore* store, UiHost* host) {
    g.cfg = cfg;
    g.store = store;
    g.host = host;
    lv_disp_t* disp = lv_disp_get_default();
    lv_theme_t* th = lv_theme_default_init(disp, lv_palette_main(LV_PALETTE_BLUE), lv_palette_main(LV_PALETTE_AMBER),
                                           true, &dash_font_label_16);
    lv_disp_set_theme(disp, th);
    g.scr = lv_scr_act();
    lv_obj_set_style_bg_color(g.scr, col(C_BG), 0);
    noScroll(g.scr);
    lv_obj_add_event_cb(g.scr, onGesture, LV_EVENT_GESTURE, nullptr);
    buildStatus();
    buildLimitFlash();
    buildPage();
    host->setBrightness(cfg->settings.brightness);
    host->configChanged(*cfg, g.page);
}

void uiRefresh() {
    uint32_t now = g.host->nowMs();
    g.blink = (now / 250) % 2 == 0;
    const PageCfg& p = g.cfg->pages[g.page];
    (void)p;
    for (int i = 0; i < kSlots; ++i)
        if (g.tiles[i].obj) refreshTile(g.tiles[i], now);
    refreshFuse(now);
    refreshLimits(now);
    refreshStatus(now);
}

int uiCurrentPage() { return g.page; }

void uiEditorSetSearch(const char* text) {
    if (ed.root) lv_textarea_set_text(ed.search, text);
}

void uiShowPage(int page) {
    if (page < 0 || page >= kPages || page == g.page) return;
    g.page = page;
    buildPage();
    g.host->configChanged(*g.cfg, g.page);
}

}  // namespace dash
