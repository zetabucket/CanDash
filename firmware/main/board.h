// Waveshare ESP32-S3-Touch-LCD-7 (800x480 RGB ST7262, GT911 touch, CH422G IO expander, TWAI).
// Pin data: Waveshare wiki + Espressif ESP32_Display_Panel board file BOARD_WAVESHARE_ESP32_S3_TOUCH_LCD_7.h
#pragma once
#include <cstdint>

#include "esp_err.h"
#include "esp_lcd_panel_ops.h"

namespace board {

constexpr int kWidth = 800;
constexpr int kHeight = 480;

// I2C bus shared by CH422G and GT911
constexpr int kI2cSda = 8;
constexpr int kI2cScl = 9;
constexpr int kTouchInt = 4;

// TWAI. GPIO19/20 are also native USB D-/D+: CH422G EXIO5 high routes them to the CAN transceiver.
// Flash and log through the "UART" USB-C port (CH343), which is unaffected.
constexpr int kCanTx = 20;
constexpr int kCanRx = 19;

// CH422G output bits
constexpr uint8_t kExTpRst = 1 << 1;
constexpr uint8_t kExBacklight = 1 << 2;
constexpr uint8_t kExLcdRst = 1 << 3;
constexpr uint8_t kExSdCs = 1 << 4;
constexpr uint8_t kExCanSel = 1 << 5;

esp_err_t init();                     // I2C, expander, touch reset, RGB panel (backlight off)
esp_lcd_panel_handle_t panel();
void backlight(bool on);
// GT911: true + coordinates while a finger is down.
bool touchRead(int16_t& x, int16_t& y);

}  // namespace board
