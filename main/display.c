/**
 * @file display.c
 * @brief QuNav Display Implementation using TFT_eSPI for ST7735R
 *
 * Uses the TFT_eSPI library for high-performance rendering on ESP32-C6.
 * Configuration is entirely driven by board_config.h - no hardcoded pins.
 */

#include "display.h"
#include "board_config.h"
#include <string.h>
#include <stdio.h>
#include <stdarg.h>
#include <math.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <driver/ledc.h>
#include <driver/spi_master.h>
#include <esp_log.h>
#include <esp_check.h>

// TFT_eSPI include
#include "TFT_eSPI.h"

static const char *TAG = "DISPLAY";

// ============================================================================
// TFT_eSPI INSTANCE
// ============================================================================

static TFT_eSPI *s_tft = NULL;
static bool s_initialized = false;
static uint8_t s_brightness = 80;
static uint8_t s_rotation = TFT_ROTATION;
static display_color_t s_text_color = COLOR_WHITE;
static display_color_t s_text_bg = COLOR_BLACK;
static uint8_t s_text_size = 1;
static int16_t s_cursor_x = 0;
static int16_t s_cursor_y = 0;

// Backlight PWM configuration
static ledc_timer_config_t s_bl_timer = {
    .speed_mode = LEDC_LOW_SPEED_MODE,
    .duty_resolution = TFT_BL_PWM_RES_BITS,
    .timer_num = TFT_BL_PWM_TIMER,
    .freq_hz = TFT_BL_PWM_FREQ_HZ,
    .clk_cfg = LEDC_AUTO_CLK,
};

static ledc_channel_config_t s_bl_channel = {
    .gpio_num = PIN_TFT_BL,
    .speed_mode = LEDC_LOW_SPEED_MODE,
    .channel = TFT_BL_PWM_CHANNEL,
    .timer_sel = TFT_BL_PWM_TIMER,
    .duty = 0,
    .hpoint = 0,
};

// ============================================================================
// ST7735R INITIALIZATION SEQUENCE (via TFT_eSPI)
// ============================================================================

static esp_err_t display_tft_init(void) {
    if (s_tft) {
        return ESP_OK;
    }

    ESP_LOGI(TAG, "Initializing ST7735R display via TFT_eSPI");

    // Allocate and initialize TFT_eSPI instance defaults
    s_tft = TFT_eSPI_new();
    if (!s_tft) {
        ESP_LOGE(TAG, "Failed to allocate TFT_eSPI instance");
        return ESP_ERR_NO_MEM;
    }

    // Check if pins are configured
    if (!board_pin_valid(PIN_TFT_SCK) || !board_pin_valid(PIN_TFT_MOSI) ||
        !board_pin_valid(PIN_TFT_CS) || !board_pin_valid(PIN_TFT_DC)) {
        ESP_LOGE(TAG, "Display pins not configured in board_config.h");
        TFT_eSPI_delete(s_tft);
        s_tft = NULL;
        return ESP_ERR_NOT_FOUND;
    }

    // Configure TFT_eSPI pins
    s_tft->spi_sck  = PIN_TFT_SCK;
    s_tft->spi_mosi = PIN_TFT_MOSI;
    s_tft->spi_miso = board_pin_valid(PIN_TFT_MISO) ? PIN_TFT_MISO : GPIO_NUM_NC;
    s_tft->spi_cs   = PIN_TFT_CS;
    s_tft->spi_dc   = PIN_TFT_DC;
    s_tft->rst_pin  = board_pin_valid(PIN_TFT_RST) ? PIN_TFT_RST : GPIO_NUM_NC;

    // Display parameters
    s_tft->width  = TFT_WIDTH;
    s_tft->height = TFT_HEIGHT;

    // Initialize TFT_eSPI
    esp_err_t err = TFT_eSPI_init(s_tft);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "TFT_eSPI init failed: %d", err);
        TFT_eSPI_delete(s_tft);
        s_tft = NULL;
        return err;
    }

    // ST7735R-specific configuration
    // TFT_eSPI handles most of this via the driver selection
    TFT_eSPI_setRotation(s_tft, s_rotation);
    TFT_eSPI_fillScreen(s_tft, COLOR_BLACK);

    // Set color order if needed
#if ST7735R_INVERT_COLORS
    TFT_eSPI_invertDisplay(s_tft, true);
#endif

    // Set column/row offsets if needed
    if (ST7735R_OFFSET_X != 0 || ST7735R_OFFSET_Y != 0) {
        TFT_eSPI_setAddrWindow(s_tft, ST7735R_OFFSET_X, ST7735R_OFFSET_Y,
                               TFT_WIDTH + ST7735R_OFFSET_X - 1,
                               TFT_HEIGHT + ST7735R_OFFSET_Y - 1);
    }

    // Initialize backlight PWM if pin is configured
    if (board_pin_valid(PIN_TFT_BL)) {
        s_bl_channel.gpio_num = PIN_TFT_BL;
        err = ledc_timer_config(&s_bl_timer);
        if (err == ESP_OK) {
            err = ledc_channel_config(&s_bl_channel);
        }
        if (err != ESP_OK) {
            ESP_LOGW(TAG, "Backlight PWM config failed: %d", err);
        } else {
            display_set_brightness(s_brightness);
        }
    }

    s_initialized = true;
    ESP_LOGI(TAG, "ST7735R display initialized successfully");
    return ESP_OK;
}

// ============================================================================
// DISPLAY DRIVER IMPLEMENTATION
// ============================================================================

static esp_err_t drv_init(void) {
    return display_tft_init();
}

static esp_err_t drv_deinit(void) {
    if (s_tft) {
        TFT_eSPI_writecommand(s_tft, ST7735_DISPOFF);
        TFT_eSPI_writecommand(s_tft, ST7735_SLPIN);
        TFT_eSPI_delete(s_tft);
        s_tft = NULL;
    }
    if (board_pin_valid(PIN_TFT_BL)) {
        ledc_stop(s_bl_channel.speed_mode, s_bl_channel.channel, 0);
    }
    s_initialized = false;
    return ESP_OK;
}

static esp_err_t drv_set_rotation(uint8_t rotation) {
    if (!s_tft) return ESP_ERR_INVALID_STATE;
    if (rotation > 3) return ESP_ERR_INVALID_ARG;
    s_rotation = rotation;
    TFT_eSPI_setRotation(s_tft, rotation);
    return ESP_OK;
}

static esp_err_t drv_fill_screen(display_color_t color) {
    if (!s_tft) return ESP_ERR_INVALID_STATE;
    TFT_eSPI_fillScreen(s_tft, color);
    return ESP_OK;
}

static esp_err_t drv_draw_pixel(int16_t x, int16_t y, display_color_t color) {
    if (!s_tft) return ESP_ERR_INVALID_STATE;
    TFT_eSPI_drawPixel(s_tft, x, y, color);
    return ESP_OK;
}

static esp_err_t drv_draw_hline(int16_t x, int16_t y, int16_t w, display_color_t color) {
    if (!s_tft) return ESP_ERR_INVALID_STATE;
    TFT_eSPI_drawFastHLine(s_tft, x, y, w, color);
    return ESP_OK;
}

static esp_err_t drv_draw_vline(int16_t x, int16_t y, int16_t h, display_color_t color) {
    if (!s_tft) return ESP_ERR_INVALID_STATE;
    TFT_eSPI_drawFastVLine(s_tft, x, y, h, color);
    return ESP_OK;
}

static esp_err_t drv_fill_rect(int16_t x, int16_t y, int16_t w, int16_t h, display_color_t color) {
    if (!s_tft) return ESP_ERR_INVALID_STATE;
    TFT_eSPI_fillRect(s_tft, x, y, w, h, color);
    return ESP_OK;
}

static esp_err_t drv_draw_rect(int16_t x, int16_t y, int16_t w, int16_t h, display_color_t color) {
    if (!s_tft) return ESP_ERR_INVALID_STATE;
    TFT_eSPI_drawRect(s_tft, x, y, w, h, color);
    return ESP_OK;
}

static esp_err_t drv_draw_circle(int16_t x0, int16_t y0, int16_t r, display_color_t color) {
    if (!s_tft) return ESP_ERR_INVALID_STATE;
    TFT_eSPI_drawCircle(s_tft, x0, y0, r, color);
    return ESP_OK;
}

static esp_err_t drv_fill_circle(int16_t x0, int16_t y0, int16_t r, display_color_t color) {
    if (!s_tft) return ESP_ERR_INVALID_STATE;
    TFT_eSPI_fillCircle(s_tft, x0, y0, r, color);
    return ESP_OK;
}

static esp_err_t drv_draw_triangle(int16_t x0, int16_t y0, int16_t x1, int16_t y1,
                                   int16_t x2, int16_t y2, display_color_t color) {
    if (!s_tft) return ESP_ERR_INVALID_STATE;
    TFT_eSPI_drawTriangle(s_tft, x0, y0, x1, y1, x2, y2, color);
    return ESP_OK;
}

static esp_err_t drv_fill_triangle(int16_t x0, int16_t y0, int16_t x1, int16_t y1,
                                   int16_t x2, int16_t y2, display_color_t color) {
    if (!s_tft) return ESP_ERR_INVALID_STATE;
    TFT_eSPI_fillTriangle(s_tft, x0, y0, x1, y1, x2, y2, color);
    return ESP_OK;
}

static esp_err_t drv_draw_char(int16_t x, int16_t y, char c, display_color_t color,
                               display_color_t bg, uint8_t size) {
    if (!s_tft) return ESP_ERR_INVALID_STATE;
    TFT_eSPI_setTextColor(s_tft, color, bg);
    TFT_eSPI_setTextSize(s_tft, size);
    TFT_eSPI_setCursor(s_tft, x, y);
    TFT_eSPI_write(s_tft, c);
    return ESP_OK;
}

static esp_err_t drv_draw_string(int16_t x, int16_t y, const char *str,
                                 display_color_t color, display_color_t bg, uint8_t size) {
    if (!s_tft || !str) return ESP_ERR_INVALID_ARG;
    TFT_eSPI_setTextColor(s_tft, color, bg);
    TFT_eSPI_setTextSize(s_tft, size);
    TFT_eSPI_setCursor(s_tft, x, y);
    TFT_eSPI_print(s_tft, str);
    return ESP_OK;
}

static esp_err_t drv_get_text_bounds(const char *str, uint8_t size,
                                     int16_t *width, int16_t *height) {
    if (!s_tft || !str || !width || !height) return ESP_ERR_INVALID_ARG;
    TFT_eSPI_setTextSize(s_tft, size);
    int16_t x1, y1;
    uint16_t w, h;
    TFT_eSPI_getTextBounds(s_tft, str, 0, 0, &x1, &y1, &w, &h);
    *width = w;
    *height = h;
    return ESP_OK;
}

static esp_err_t drv_set_brightness(uint8_t brightness) {
    if (!board_pin_valid(PIN_TFT_BL)) return ESP_ERR_NOT_FOUND;
    if (brightness > 100) brightness = 100;
    s_brightness = brightness;

    uint32_t duty = (brightness * ((1 << TFT_BL_PWM_RES_BITS) - 1)) / 100;
    ledc_set_duty(s_bl_channel.speed_mode, s_bl_channel.channel, duty);
    ledc_update_duty(s_bl_channel.speed_mode, s_bl_channel.channel);
    return ESP_OK;
}

static esp_err_t drv_set_power(bool on) {
    if (!s_tft) return ESP_ERR_INVALID_STATE;
    if (on) {
        TFT_eSPI_writecommand(s_tft, ST7735_DISPON);
        drv_set_brightness(s_brightness);
    } else {
        TFT_eSPI_writecommand(s_tft, ST7735_DISPOFF);
        if (board_pin_valid(PIN_TFT_BL)) {
            ledc_set_duty(s_bl_channel.speed_mode, s_bl_channel.channel, 0);
            ledc_update_duty(s_bl_channel.speed_mode, s_bl_channel.channel);
        }
    }
    return ESP_OK;
}

static esp_err_t drv_flush(void) {
    // TFT_eSPI writes directly, no double buffering needed
    return ESP_OK;
}

static int16_t drv_width(void) {
    return s_tft ? TFT_eSPI_width(s_tft) : TFT_WIDTH;
}

static int16_t drv_height(void) {
    return s_tft ? TFT_eSPI_height(s_tft) : TFT_HEIGHT;
}

static esp_err_t drv_draw_bitmap(int16_t x, int16_t y, int16_t w, int16_t h,
                                 const display_color_t *bitmap) {
    if (!s_tft || !bitmap) return ESP_ERR_INVALID_ARG;
    TFT_eSPI_pushImage(s_tft, x, y, w, h, (const uint16_t *)bitmap);
    return ESP_OK;
}

static void drv_set_text_color(display_color_t color, display_color_t bg) {
    s_text_color = color;
    s_text_bg = bg;
    if (s_tft) {
        TFT_eSPI_setTextColor(s_tft, color, bg);
    }
}

static void drv_set_text_size(uint8_t size) {
    s_text_size = size;
    if (s_tft) {
        TFT_eSPI_setTextSize(s_tft, size);
    }
}

static void drv_set_cursor(int16_t x, int16_t y) {
    s_cursor_x = x;
    s_cursor_y = y;
    if (s_tft) {
        TFT_eSPI_setCursor(s_tft, x, y);
    }
}

static int drv_printf(const char *format, ...) {
    if (!s_tft || !format) return 0;
    va_list args;
    va_start(args, format);
    char buffer[256];
    int len = vsnprintf(buffer, sizeof(buffer), format, args);
    va_end(args);
    if (len > 0) {
        TFT_eSPI_print(s_tft, buffer);
    }
    return len;
}

// Display driver instance
static const display_driver_t s_tft_driver = {
    .init = drv_init,
    .deinit = drv_deinit,
    .set_rotation = drv_set_rotation,
    .fill_screen = drv_fill_screen,
    .draw_pixel = drv_draw_pixel,
    .draw_hline = drv_draw_hline,
    .draw_vline = drv_draw_vline,
    .fill_rect = drv_fill_rect,
    .draw_rect = drv_draw_rect,
    .draw_circle = drv_draw_circle,
    .fill_circle = drv_fill_circle,
    .draw_triangle = drv_draw_triangle,
    .fill_triangle = drv_fill_triangle,
    .draw_char = drv_draw_char,
    .draw_string = drv_draw_string,
    .get_text_bounds = drv_get_text_bounds,
    .set_brightness = drv_set_brightness,
    .set_power = drv_set_power,
    .flush = drv_flush,
    .width = drv_width,
    .height = drv_height,
    .draw_bitmap = drv_draw_bitmap,
    .set_text_color = drv_set_text_color,
    .set_text_size = drv_set_text_size,
    .set_cursor = drv_set_cursor,
    .printf = drv_printf,
};

// ============================================================================
// HIGH-LEVEL DISPLAY API IMPLEMENTATION
// ============================================================================

esp_err_t display_init(void) {
    ESP_LOGI(TAG, "Initializing display system (ST7735R via TFT_eSPI)");

    // Initialize backlight PWM if pin is configured
    if (board_pin_valid(PIN_TFT_BL)) {
        esp_err_t rc = ledc_timer_config(&s_bl_timer);
        if (rc != ESP_OK) {
            ESP_LOGE(TAG, "Backlight timer config failed: %d", rc);
            return rc;
        }
        rc = ledc_channel_config(&s_bl_channel);
        if (rc != ESP_OK) {
            ESP_LOGE(TAG, "Backlight channel config failed: %d", rc);
            return rc;
        }
    }

    // Initialize TFT driver
    esp_err_t rc = s_tft_driver.init();
    if (rc != ESP_OK) {
        return rc;
    }

    // Set initial brightness
    s_tft_driver.set_brightness(s_brightness);

    // Show splash screen
    display_show_splash();

    ESP_LOGI(TAG, "Display initialized (ST7735R)");
    return ESP_OK;
}

esp_err_t display_deinit(void) {
    return s_tft_driver.deinit();
}

esp_err_t display_show_navigation(const display_nav_data_t *nav_data) {
    if (!nav_data) return ESP_ERR_INVALID_ARG;
    if (!s_tft) return ESP_ERR_INVALID_STATE;

    const display_driver_t *drv = &s_tft_driver;
    int16_t w = drv->width();
    int16_t h = drv->height();

    // Clear screen
    drv->fill_screen(COLOR_BLACK);

    // Draw top bar with status indicators
    drv->fill_rect(0, 0, w, 20, COLOR_DARK_GRAY);

    // Draw phone battery (top right)
    display_draw_battery(w - 40, 2, nav_data->phone_battery_pct, false, COLOR_WHITE, COLOR_DARK_GRAY);

    // Draw device battery (top left)
    display_draw_battery(5, 2, nav_data->device_battery_pct, false, COLOR_WHITE, COLOR_DARK_GRAY);

    // Draw street name (center, below top bar)
    if (nav_data->street_name[0]) {
        int16_t text_w, text_h;
        drv->get_text_bounds(nav_data->street_name, 1, &text_w, &text_h);
        int16_t x = (w - text_w) / 2;
        drv->draw_string(x, 25, nav_data->street_name, COLOR_WHITE, COLOR_BLACK, 1);
    }

    // Draw maneuver arrow (center)
    int16_t arrow_x = w / 2;
    int16_t arrow_y = h / 2 + 5;
    int16_t arrow_size = 30;
    display_color_t arrow_color = nav_data->arrived ? COLOR_GREEN : COLOR_CYAN;
    display_draw_maneuver_arrow(arrow_x, arrow_y, nav_data->maneuver, arrow_size, arrow_color, COLOR_BLACK);

    // Draw turn distance (below arrow)
    char dist_str[32];
    if (nav_data->turn_distance_m >= 1000) {
        snprintf(dist_str, sizeof(dist_str), "%.1f km", nav_data->turn_distance_m / 1000.0);
    } else {
        snprintf(dist_str, sizeof(dist_str), "%u m", (unsigned)nav_data->turn_distance_m);
    }
    int16_t dist_w, dist_h;
    drv->get_text_bounds(dist_str, 2, &dist_w, &dist_h);
    drv->draw_string((w - dist_w) / 2, arrow_y + arrow_size + 5, dist_str, COLOR_WHITE, COLOR_BLACK, 2);

    // Draw remaining distance (bottom left)
    char remain_str[32];
    if (nav_data->remaining_distance_m >= 1000) {
        snprintf(remain_str, sizeof(remain_str), "%.1f km", nav_data->remaining_distance_m / 1000.0);
    } else {
        snprintf(remain_str, sizeof(remain_str), "%u m", (unsigned)nav_data->remaining_distance_m);
    }
    drv->draw_string(5, h - 30, remain_str, COLOR_GRAY, COLOR_BLACK, 1);

    // Draw speed (bottom right)
    char speed_str[32];
    snprintf(speed_str, sizeof(speed_str), "%u km/h", nav_data->speed_kph / 10);
    int16_t speed_w, speed_h;
    drv->get_text_bounds(speed_str, 1, &speed_w, &speed_h);
    drv->draw_string(w - speed_w - 5, h - 30, speed_str, COLOR_GRAY, COLOR_BLACK, 1);

    // Draw heading (bottom center)
    char heading_str[16];
    snprintf(heading_str, sizeof(heading_str), "%u°", nav_data->heading_deg / 10);
    int16_t heading_w, heading_h;
    drv->get_text_bounds(heading_str, 1, &heading_w, &heading_h);
    drv->draw_string((w - heading_w) / 2, h - 15, heading_str, COLOR_GRAY, COLOR_BLACK, 1);

    // Draw arrival overlay
    if (nav_data->arrived) {
        const char *arrived_str = "ARRIVED";
        int16_t arr_w, arr_h;
        drv->get_text_bounds(arrived_str, 2, &arr_w, &arr_h);
        drv->fill_rect((w - arr_w) / 2 - 10, h / 2 - 20, arr_w + 20, 40, COLOR_GREEN);
        drv->draw_string((w - arr_w) / 2, h / 2 - 8, arrived_str, COLOR_WHITE, COLOR_GREEN, 2);
    }

    // Draw alerts
    if (nav_data->alert_mask & ALERT_OFF_ROUTE) {
        drv->draw_string(5, 45, "OFF ROUTE", COLOR_RED, COLOR_BLACK, 1);
    }
    if (nav_data->alert_mask & ALERT_LOW_DEVICE_BATTERY) {
        drv->draw_string(5, h - 45, "LOW BATT", COLOR_RED, COLOR_BLACK, 1);
    }
    if (nav_data->alert_mask & ALERT_LOW_PHONE_BATTERY) {
        drv->draw_string(w - 60, 45, "PHONE LOW", COLOR_RED, COLOR_BLACK, 1);
    }
    if (nav_data->alert_mask & ALERT_BLE_WEAK) {
        drv->draw_string(w - 60, h - 45, "BLE WEAK", COLOR_ORANGE, COLOR_BLACK, 1);
    }
    if (nav_data->alert_mask & ALERT_ARRIVING) {
        drv->draw_string(w - 60, 45, "ARRIVING", COLOR_GREEN, COLOR_BLACK, 1);
    }

    drv->flush();
    return ESP_OK;
}

esp_err_t display_show_splash(void) {
    if (!s_tft) return ESP_ERR_INVALID_STATE;

    const display_driver_t *drv = &s_tft_driver;
    int16_t w = drv->width();
    int16_t h = drv->height();

    drv->fill_screen(COLOR_BLACK);

    // Draw "NavPod" title
    const char *title = "NavPod";
    int16_t tw, th;
    drv->get_text_bounds(title, 3, &tw, &th);
    drv->draw_string((w - tw) / 2, h / 2 - 30, title, COLOR_CYAN, COLOR_BLACK, 3);

    // Draw version
    const char *version = "v" FIRMWARE_VERSION_STRING;
    drv->get_text_bounds(version, 1, &tw, &th);
    drv->draw_string((w - tw) / 2, h / 2 + 5, version, COLOR_GRAY, COLOR_BLACK, 1);

    // Draw "Waiting for connection..."
    const char *status = "Waiting for BLE";
    drv->get_text_bounds(status, 1, &tw, &th);
    drv->draw_string((w - tw) / 2, h / 2 + 25, status, COLOR_WHITE, COLOR_BLACK, 1);

    // Draw small logo/icon
    drv->draw_circle(w / 2, h / 2 - 50, 15, COLOR_CYAN);
    drv->fill_circle(w / 2, h / 2 - 50, 8, COLOR_CYAN);

    drv->flush();
    return ESP_OK;
}

esp_err_t display_show_disconnected(void) {
    if (!s_tft) return ESP_ERR_INVALID_STATE;

    const display_driver_t *drv = &s_tft_driver;
    int16_t w = drv->width();
    int16_t h = drv->height();

    drv->fill_screen(COLOR_BLACK);

    // Draw disconnected icon (broken link)
    drv->draw_circle(w / 2, h / 2 - 20, 20, COLOR_RED);
    drv->draw_circle(w / 2, h / 2 - 20, 18, COLOR_RED);

    // Draw "DISCONNECTED"
    const char *msg = "DISCONNECTED";
    int16_t tw, th;
    drv->get_text_bounds(msg, 2, &tw, &th);
    drv->draw_string((w - tw) / 2, h / 2 + 10, msg, COLOR_RED, COLOR_BLACK, 2);

    // Draw "Searching..."
    const char *sub = "Searching...";
    drv->get_text_bounds(sub, 1, &tw, &th);
    drv->draw_string((w - tw) / 2, h / 2 + 35, sub, COLOR_GRAY, COLOR_BLACK, 1);

    drv->flush();
    return ESP_OK;
}

esp_err_t display_show_pairing_prompt(bool passkey_visible, uint32_t passkey,
                                      uint32_t seconds_remaining) {
    if (!s_tft) return ESP_ERR_INVALID_STATE;
    if (passkey > 999999) return ESP_ERR_INVALID_ARG;

    const display_driver_t *drv = &s_tft_driver;
    const int16_t width = drv->width();
    const int16_t height = drv->height();
    drv->fill_screen(COLOR_BLACK);
    const char *title = passkey_visible ? "PAIRING CODE" : "PAIRING WINDOW";
    int16_t text_width, text_height;
    drv->get_text_bounds(title, 1, &text_width, &text_height);
    drv->draw_string((width - text_width) / 2, height / 4, title,
                     COLOR_CYAN, COLOR_BLACK, 1);

    if (passkey_visible) {
        char code[7];
        snprintf(code, sizeof(code), "%06lu", (unsigned long)passkey);
        drv->get_text_bounds(code, 3, &text_width, &text_height);
        drv->draw_string((width - text_width) / 2, height / 2 - text_height / 2,
                         code, COLOR_WHITE, COLOR_BLACK, 3);
        const char *instruction = "Enter on phone";
        drv->get_text_bounds(instruction, 1, &text_width, &text_height);
        drv->draw_string((width - text_width) / 2, (height * 3) / 4,
                         instruction, COLOR_LIGHT_GRAY, COLOR_BLACK, 1);
    } else {
        const char *instruction = "Connect phone now";
        drv->get_text_bounds(instruction, 1, &text_width, &text_height);
        drv->draw_string((width - text_width) / 2, height / 2,
                         instruction, COLOR_WHITE, COLOR_BLACK, 1);
        char expiry[24];
        snprintf(expiry, sizeof(expiry), "Expires in %lu sec",
                 (unsigned long)seconds_remaining);
        drv->get_text_bounds(expiry, 1, &text_width, &text_height);
        drv->draw_string((width - text_width) / 2, height / 2 + 22,
                         expiry, COLOR_LIGHT_GRAY, COLOR_BLACK, 1);
    }
    return drv->flush();
}

esp_err_t display_show_pairing_complete(void) {
    if (!s_tft) return ESP_ERR_INVALID_STATE;
    const display_driver_t *drv = &s_tft_driver;
    const int16_t width = drv->width();
    const int16_t height = drv->height();
    drv->fill_screen(COLOR_BLACK);
    const char *message = "PAIRING COMPLETE";
    int16_t text_width, text_height;
    drv->get_text_bounds(message, 1, &text_width, &text_height);
    drv->draw_string((width - text_width) / 2, (height - text_height) / 2,
                     message, COLOR_GREEN, COLOR_BLACK, 1);
    return drv->flush();
}

esp_err_t display_show_battery_low(uint8_t battery_pct) {
    if (!s_tft) return ESP_ERR_INVALID_STATE;

    const display_driver_t *drv = &s_tft_driver;
    int16_t w = drv->width();
    int16_t h = drv->height();

    // Draw battery low warning at bottom of screen
    drv->fill_rect(0, h - 20, w, 20, COLOR_RED);

    char msg[32];
    snprintf(msg, sizeof(msg), "LOW BATTERY: %u%%", battery_pct);
    int16_t tw, th;
    drv->get_text_bounds(msg, 1, &tw, &th);
    drv->draw_string((w - tw) / 2, h - 15, msg, COLOR_WHITE, COLOR_RED, 1);

    drv->flush();
    return ESP_OK;
}

esp_err_t display_show_error(const char *message) {
    if (!message || !s_tft) return ESP_ERR_INVALID_ARG;

    const display_driver_t *drv = &s_tft_driver;
    int16_t w = drv->width();
    int16_t h = drv->height();

    drv->fill_screen(COLOR_BLACK);

    // Draw error icon
    drv->draw_circle(w / 2, h / 2 - 20, 25, COLOR_RED);
    drv->draw_circle(w / 2, h / 2 - 20, 23, COLOR_RED);

    // Draw X in circle
    drv->draw_hline(w / 2 - 10, h / 2 - 20, 20, COLOR_RED);
    drv->draw_vline(w / 2, h / 2 - 30, 20, COLOR_RED);

    // Draw error message
    int16_t tw, th;
    drv->get_text_bounds(message, 1, &tw, &th);
    drv->draw_string((w - tw) / 2, h / 2 + 15, message, COLOR_RED, COLOR_BLACK, 1);

    drv->flush();
    return ESP_OK;
}

// ============================================================================
// ROUTE VIEW (schematic heading-up polyline)
// ============================================================================

// Palette: cream line echoes the app mark; lime is the "live" accent.
#define ROUTE_LINE_RGB  RGB565(0xF5, 0xF0, 0xE6)
#define ROUTE_LIME_RGB  RGB565(0xC8, 0xF7, 0x51)

// Bresenham line via per-pixel writes. Segment counts are small (<= 40) and
// updates are ~1 Hz, so simplicity wins over run-merge optimisation here.
static void route_draw_line(const display_driver_t *drv,
                            int16_t x0, int16_t y0, int16_t x1, int16_t y1,
                            display_color_t color) {
    int16_t dx = (x1 > x0) ? (x1 - x0) : (x0 - x1);
    int16_t dy = (y1 > y0) ? (y1 - y0) : (y0 - y1);
    int16_t sx = (x0 < x1) ? 1 : -1;
    int16_t sy = (y0 < y1) ? 1 : -1;
    int16_t err = dx - dy;

    while (1) {
        drv->draw_pixel(x0, y0, color);
        if (x0 == x1 && y0 == y1) break;
        int16_t e2 = (int16_t)(2 * err);
        if (e2 > -dy) { err = (int16_t)(err - dy); x0 = (int16_t)(x0 + sx); }
        if (e2 < dx)  { err = (int16_t)(err + dx); y0 = (int16_t)(y0 + sy); }
    }
}

esp_err_t display_show_route(const route_data_t *route,
                             const display_nav_data_t *context) {
    if (!route || route->point_count == 0) return ESP_ERR_INVALID_ARG;
    if (!s_tft) return ESP_ERR_INVALID_STATE;

    const display_driver_t *drv = &s_tft_driver;
    const int16_t w = drv->width();
    const int16_t h = drv->height();
    const int16_t view_top = 18;          // below status strip
    const int16_t ax = w / 2;             // anchor: you are here
    const int16_t ay = h - 26;

    drv->fill_screen(COLOR_BLACK);

    // Status strip: device battery left, phone battery right (mirrors card view)
    drv->fill_rect(0, 0, w, view_top, COLOR_DARK_GRAY);
    if (context) {
        display_draw_battery(4, 2, context->device_battery_pct, false,
                             COLOR_WHITE, COLOR_DARK_GRAY);
        display_draw_battery(w - 38, 2, context->phone_battery_pct, false,
                             COLOR_WHITE, COLOR_DARK_GRAY);
    }

    // Street name under the strip
    if (context && context->street_name[0]) {
        int16_t tw, th;
        drv->get_text_bounds(context->street_name, 1, &tw, &th);
        int16_t tx = (w - tw) / 2;
        if (tx < 0) tx = 0;
        drv->draw_string(tx, view_top + 2, context->street_name,
                         COLOR_WHITE, COLOR_BLACK, 1);
    }

    // Fit scale: metres per pixel, adaptive with a 1 m/px floor
    float max_ahead = 1.0f, max_lat = 1.0f;
    for (uint8_t i = 0; i < route->point_count; i++) {
        float ahead = (float)route->points[i][0];
        float lat = (float)route->points[i][1];
        if (ahead > max_ahead) max_ahead = ahead;
        float alat = (lat < 0) ? -lat : lat;
        if (alat > max_lat) max_lat = alat;
    }
    float scale = max_ahead / (float)(ay - view_top - 6);
    float scale_lat = max_lat / (float)(w / 2 - 6);
    if (scale_lat > scale) scale = scale_lat;
    if (scale < 1.0f) scale = 1.0f;

    // Transform heading-up: ahead -> up, left -> left; clamp into viewport
    int16_t px[MAX_ROUTE_POINTS], py[MAX_ROUTE_POINTS];
    for (uint8_t i = 0; i < route->point_count; i++) {
        float sx_f = (float)ax - ((float)route->points[i][1] / scale);
        float sy_f = (float)ay - ((float)route->points[i][0] / scale);
        int32_t sx_i = (int32_t)sx_f;
        int32_t sy_i = (int32_t)sy_f;
        if (sx_i < 0) sx_i = 0;
        if (sx_i > w - 1) sx_i = w - 1;
        if (sy_i < view_top) sy_i = view_top;
        if (sy_i > h - 1) sy_i = h - 1;
        px[i] = (int16_t)sx_i;
        py[i] = (int16_t)sy_i;
    }

    // Polyline
    for (uint8_t i = 1; i < route->point_count; i++) {
        if (px[i] == px[i - 1] && py[i] == py[i - 1]) continue;
        route_draw_line(drv, px[i - 1], py[i - 1], px[i], py[i],
                        ROUTE_LINE_RGB);
    }

    // Position marker: lime dot + quiet ring + heading chevron
    drv->fill_circle(ax, ay, 4, ROUTE_LIME_RGB);
    drv->draw_circle(ax, ay, 7, ROUTE_LIME_RGB);
    drv->draw_triangle(ax, ay - 12, ax - 5, ay - 6, ax + 5, ay - 6,
                       ROUTE_LIME_RGB);

    // Bottom overlay: turn distance left, remaining right (bg fills keep
    // text legible over the polyline)
    if (context) {
        char turn_str[24], remain_str[24];
        if (context->turn_distance_m >= 1000) {
            snprintf(turn_str, sizeof(turn_str), "next %.1f km",
                     context->turn_distance_m / 1000.0);
        } else {
            snprintf(turn_str, sizeof(turn_str), "next %u m",
                     (unsigned)context->turn_distance_m);
        }
        if (context->remaining_distance_m >= 1000) {
            snprintf(remain_str, sizeof(remain_str), "%.1f km left",
                     context->remaining_distance_m / 1000.0);
        } else {
            snprintf(remain_str, sizeof(remain_str), "%u m left",
                     (unsigned)context->remaining_distance_m);
        }
        drv->draw_string(4, h - 14, turn_str, ROUTE_LIME_RGB, COLOR_BLACK, 1);
        int16_t rw, rh;
        drv->get_text_bounds(remain_str, 1, &rw, &rh);
        drv->draw_string(w - rw - 4, h - 14, remain_str, COLOR_GRAY,
                         COLOR_BLACK, 1);
    }

    drv->flush();
    return ESP_OK;
}

esp_err_t display_set_brightness(uint8_t brightness) {
    return s_tft_driver.set_brightness(brightness);
}

const display_driver_t* display_get_driver(void) {
    return &s_tft_driver;
}

esp_err_t display_update_dynamic(const display_nav_data_t *nav_data) {
    if (!nav_data || !s_tft) return ESP_ERR_INVALID_ARG;

    // For ST7735R, just redraw everything for simplicity
    // Could be optimized to only update changed regions
    return display_show_navigation(nav_data);
}

esp_err_t display_clear(void) {
    if (!s_tft) return ESP_ERR_INVALID_STATE;
    return s_tft_driver.fill_screen(COLOR_BLACK);
}

// ============================================================================
// HELPER FUNCTIONS
// ============================================================================

esp_err_t display_draw_maneuver_arrow(int16_t x, int16_t y, maneuver_type_t maneuver,
                                      int16_t size, display_color_t color, display_color_t bg) {
    if (!s_tft) return ESP_ERR_INVALID_STATE;

    const display_driver_t *drv = &s_tft_driver;
    int16_t half = size / 2;

    switch (maneuver) {
        case MANEUVER_STRAIGHT:
            // Up arrow
            drv->fill_triangle(x, y - half, x - half/2, y + half/2, x + half/2, y + half/2, color);
            drv->fill_rect(x - 3, y + half/2, 6, half, color);
            break;

        case MANEUVER_LEFT:
            // Left arrow
            drv->fill_triangle(x - half, y, x + half/2, y - half/2, x + half/2, y + half/2, color);
            drv->fill_rect(x + half/2, y - 3, half, 6, color);
            break;

        case MANEUVER_RIGHT:
            // Right arrow
            drv->fill_triangle(x + half, y, x - half/2, y - half/2, x - half/2, y + half/2, color);
            drv->fill_rect(x - half, y - 3, half, 6, color);
            break;

        case MANEUVER_SLIGHT_LEFT:
            // Slight left arrow (curved)
            drv->fill_triangle(x - half, y - half/2, x + half/2, y - half/2, x, y + half/2, color);
            break;

        case MANEUVER_SLIGHT_RIGHT:
            // Slight right arrow (curved)
            drv->fill_triangle(x + half, y - half/2, x - half/2, y - half/2, x, y + half/2, color);
            break;

        case MANEUVER_SHARP_LEFT:
            // Sharp left arrow
            drv->fill_triangle(x - half, y + half/2, x, y - half/2, x + half/2, y + half/2, color);
            break;

        case MANEUVER_SHARP_RIGHT:
            // Sharp right arrow
            drv->fill_triangle(x + half, y + half/2, x, y - half/2, x - half/2, y + half/2, color);
            break;

        case MANEUVER_UTURN:
            // U-turn arrow
            drv->draw_circle(x, y, half, color);
            drv->draw_circle(x, y, half - 2, color);
            // Arrow head on the U
            drv->fill_triangle(x - half/2, y - half, x - half/2 - 5, y - half/2, x - half/2 + 5, y - half/2, color);
            break;

        case MANEUVER_ROUNDABOUT:
            // Roundabout icon
            drv->draw_circle(x, y, half, color);
            drv->draw_circle(x, y, half - 2, color);
            drv->fill_circle(x, y, 3, color);
            break;

        case MANEUVER_ARRIVE:
            // Checkmark / flag
            drv->fill_rect(x - half/2, y - half, 4, size, color);
            drv->fill_triangle(x - half/2, y, x + half/2, y + half/2, x + half/2, y - half/2, color);
            break;

        case MANEUVER_MERGE:
            // Merge arrows
            drv->fill_triangle(x - half/2, y - half/2, x - half/2 - 5, y + half/2, x - half/2 + 5, y + half/2, color);
            drv->fill_triangle(x + half/2, y - half/2, x + half/2 - 5, y + half/2, x + half/2 + 5, y + half/2, color);
            break;

        case MANEUVER_FORK:
            // Fork arrows
            drv->fill_triangle(x, y - half/2, x - half/2, y + half/2, x + half/2, y + half/2, color);
            drv->fill_triangle(x - half/2, y - half/2, x - half, y + half/2, x, y + half/2, color);
            break;

        case MANEUVER_DEPART:
        default:
            // Default: up arrow
            drv->fill_triangle(x, y - half, x - half/2, y + half/2, x + half/2, y + half/2, color);
            drv->fill_rect(x - 3, y + half/2, 6, half, color);
            break;
    }

    return ESP_OK;
}

esp_err_t display_draw_battery(int16_t x, int16_t y, uint8_t battery_pct, bool charging,
                               display_color_t color, display_color_t bg) {
    if (!s_tft) return ESP_ERR_INVALID_STATE;

    const display_driver_t *drv = &s_tft_driver;

    // Battery outline
    int16_t bw = 20;
    int16_t bh = 10;
    drv->draw_rect(x, y, bw, bh, color);
    drv->fill_rect(x + bw, y + 2, 3, bh - 4, color);  // Battery tip

    // Fill level
    int16_t fill_w = ((bw - 4) * battery_pct) / 100;
    if (fill_w > 0) {
        display_color_t fill_color = COLOR_GREEN;
        if (battery_pct <= 20) fill_color = COLOR_RED;
        else if (battery_pct <= 50) fill_color = COLOR_YELLOW;
        drv->fill_rect(x + 2, y + 2, fill_w, bh - 4, fill_color);
    }

    // Charging indicator
    if (charging) {
        drv->draw_char(x + bw/2 - 3, y + 1, '+', color, bg, 1);
    }

    return ESP_OK;
}

esp_err_t display_draw_signal(int16_t x, int16_t y, int8_t rssi,
                              display_color_t color, display_color_t bg) {
    if (!s_tft) return ESP_ERR_INVALID_STATE;

    const display_driver_t *drv = &s_tft_driver;

    // Signal bars (0-4 bars based on RSSI)
    int bars = 0;
    if (rssi >= -50) bars = 4;
    else if (rssi >= -60) bars = 3;
    else if (rssi >= -70) bars = 2;
    else if (rssi >= -80) bars = 1;
    else bars = 0;

    for (int i = 0; i < 4; i++) {
        int16_t bar_h = 3 + i * 2;
        display_color_t bar_color = (i < bars) ? color : bg;
        drv->fill_rect(x + i * 4, y + 10 - bar_h, 3, bar_h, bar_color);
    }

    return ESP_OK;
}