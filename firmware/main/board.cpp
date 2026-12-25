#include "board.h"

#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "esp_lcd_panel_rgb.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char* TAG = "board";

namespace board {
namespace {

i2c_master_bus_handle_t s_bus;
i2c_master_dev_handle_t s_exMode;  // CH422G "system parameter" command address 0x24
i2c_master_dev_handle_t s_exOut;   // CH422G "set IO output" command address 0x38
i2c_master_dev_handle_t s_touch;   // GT911 at 0x5D (INT held low during reset)
esp_lcd_panel_handle_t s_panel;
uint8_t s_exState = 0;
bool s_touchOk = false;

i2c_master_dev_handle_t addDev(uint8_t addr) {
    i2c_device_config_t c = {};
    c.dev_addr_length = I2C_ADDR_BIT_LEN_7;
    c.device_address = addr;
    c.scl_speed_hz = 400000;
    i2c_master_dev_handle_t h = nullptr;
    ESP_ERROR_CHECK(i2c_master_bus_add_device(s_bus, &c, &h));
    return h;
}

esp_err_t exWrite(uint8_t state) {
    s_exState = state;
    return i2c_master_transmit(s_exOut, &state, 1, 50);
}

esp_err_t gtWrite(uint16_t reg, const uint8_t* data, size_t n) {
    uint8_t buf[8] = {(uint8_t)(reg >> 8), (uint8_t)reg};
    for (size_t i = 0; i < n && i < 6; ++i) buf[2 + i] = data[i];
    return i2c_master_transmit(s_touch, buf, 2 + n, 20);
}

esp_err_t gtRead(uint16_t reg, uint8_t* data, size_t n) {
    uint8_t r[2] = {(uint8_t)(reg >> 8), (uint8_t)reg};
    return i2c_master_transmit_receive(s_touch, r, 2, data, n, 20);
}

}  // namespace

esp_err_t init() {
    i2c_master_bus_config_t bc = {};
    bc.i2c_port = I2C_NUM_0;
    bc.sda_io_num = (gpio_num_t)kI2cSda;
    bc.scl_io_num = (gpio_num_t)kI2cScl;
    bc.clk_source = I2C_CLK_SRC_DEFAULT;
    bc.glitch_ignore_cnt = 7;
    bc.flags.enable_internal_pullup = true;
    ESP_ERROR_CHECK(i2c_new_master_bus(&bc, &s_bus));
    s_exMode = addDev(0x24);
    s_exOut = addDev(0x38);

    // CH422G: IO0-7 as push-pull outputs. Everything off: backlight off, touch + LCD in reset,
    // SD deselected, GPIO19/20 on USB until the CAN driver claims them.
    uint8_t mode = 0x01;
    ESP_ERROR_CHECK(i2c_master_transmit(s_exMode, &mode, 1, 50));
    ESP_ERROR_CHECK(exWrite(kExSdCs));

    // GT911 address select: INT low through reset -> 0x5D.
    gpio_set_direction((gpio_num_t)kTouchInt, GPIO_MODE_OUTPUT);
    gpio_set_level((gpio_num_t)kTouchInt, 0);
    vTaskDelay(pdMS_TO_TICKS(10));
    exWrite(s_exState & ~kExTpRst);
    vTaskDelay(pdMS_TO_TICKS(100));
    exWrite(s_exState | kExTpRst | kExLcdRst | kExCanSel);
    vTaskDelay(pdMS_TO_TICKS(200));
    gpio_reset_pin((gpio_num_t)kTouchInt);
    gpio_set_direction((gpio_num_t)kTouchInt, GPIO_MODE_INPUT);
    s_touch = addDev(0x5D);
    uint8_t id[4] = {};
    s_touchOk = gtRead(0x8140, id, 4) == ESP_OK;
    ESP_LOGI(TAG, "GT911 %s (id %c%c%c%c)", s_touchOk ? "found" : "NOT FOUND", id[0], id[1], id[2], id[3]);

    esp_lcd_rgb_panel_config_t pc = {};
    pc.clk_src = LCD_CLK_SRC_DEFAULT;
    pc.timings.pclk_hz = 16 * 1000 * 1000;
    pc.timings.h_res = kWidth;
    pc.timings.v_res = kHeight;
    pc.timings.hsync_pulse_width = 4;
    pc.timings.hsync_back_porch = 8;
    pc.timings.hsync_front_porch = 8;
    pc.timings.vsync_pulse_width = 4;
    pc.timings.vsync_back_porch = 8;
    pc.timings.vsync_front_porch = 8;
    pc.timings.flags.pclk_active_neg = 1;
    pc.data_width = 16;
    pc.bits_per_pixel = 16;
    pc.num_fbs = 1;
    pc.bounce_buffer_size_px = kWidth * 10;  // keeps the panel fed while flash/PSRAM is busy (no drift)
    pc.psram_trans_align = 64;
    pc.hsync_gpio_num = 46;
    pc.vsync_gpio_num = 3;
    pc.de_gpio_num = 5;
    pc.pclk_gpio_num = 7;
    pc.disp_gpio_num = -1;
    const int data[16] = {14, 38, 18, 17, 10, 39, 0, 45, 48, 47, 21, 1, 2, 42, 41, 40};
    for (int i = 0; i < 16; ++i) pc.data_gpio_nums[i] = data[i];
    pc.flags.fb_in_psram = 1;
    ESP_ERROR_CHECK(esp_lcd_new_rgb_panel(&pc, &s_panel));
    ESP_ERROR_CHECK(esp_lcd_panel_reset(s_panel));
    ESP_ERROR_CHECK(esp_lcd_panel_init(s_panel));
    return ESP_OK;
}

esp_lcd_panel_handle_t panel() { return s_panel; }

void backlight(bool on) {
    exWrite(on ? (s_exState | kExBacklight) : (s_exState & ~kExBacklight));
}

bool touchRead(int16_t& x, int16_t& y) {
    if (!s_touchOk) return false;
    uint8_t status = 0;
    static bool lastDown = false;
    static int16_t lastX = 0, lastY = 0;
    if (gtRead(0x814E, &status, 1) != ESP_OK) return false;
    if (!(status & 0x80)) {  // no new sample yet: report the previous one
        x = lastX;
        y = lastY;
        return lastDown;
    }
    bool down = false;
    if ((status & 0x0F) > 0) {
        uint8_t p[8];
        if (gtRead(0x814F, p, 8) == ESP_OK) {
            x = (int16_t)(p[1] | (p[2] << 8));
            y = (int16_t)(p[3] | (p[4] << 8));
            down = x >= 0 && x < kWidth && y >= 0 && y < kHeight;
        }
    }
    uint8_t zero = 0;
    gtWrite(0x814E, &zero, 1);
    lastDown = down;
    lastX = x;
    lastY = y;
    return down;
}

}  // namespace board
