/**
 * @file display.h
 * @brief QuNav Display Abstraction Layer
 *
 * Provides an abstract interface for the TFT display.
 * Implementation uses TFT_eSPI library for ST7735R.
 */

#pragma once

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "esp_err.h"
#include "board_config.h"
#include "protocol.h"

#ifdef __cplusplus
extern "C" {
#endif

// ============================================================================
// DISPLAY CONFIGURATION
// ============================================================================

// Color format: RGB565
typedef uint16_t display_color_t;

// Common colors (RGB565)
#define COLOR_BLACK       0x0000
#define COLOR_WHITE       0xFFFF
#define COLOR_RED         0xF800
#define COLOR_GREEN       0x07E0
#define COLOR_BLUE        0x001F
#define COLOR_YELLOW      0xFFE0
#define COLOR_CYAN        0x07FF
#define COLOR_MAGENTA     0xF81F
#define COLOR_ORANGE      0xFD20
#define COLOR_GRAY        0x8410
#define COLOR_DARK_GRAY   0x4208
#define COLOR_LIGHT_GRAY  0xC618

// Convert RGB888 to RGB565
#define RGB565(r, g, b) ((((r) & 0xF8) << 8) | (((g) & 0xFC) << 3) | ((b) >> 3))

// ============================================================================
// NAVIGATION DISPLAY DATA
// ============================================================================

/**
 * @brief Navigation data for display rendering
 */
typedef struct {
    maneuver_type_t maneuver;
    uint32_t turn_distance_m;
    uint16_t heading_deg;       // Decidegrees (0-3599)
    uint16_t speed_kph;         // 0.1 km/h units
    uint32_t remaining_distance_m;
    bool arrived;
    uint8_t device_battery_pct;
    uint8_t phone_battery_pct;
    char street_name[MAX_STREET_NAME_LEN + 1];
    uint8_t alert_mask;
    nav_state_t nav_state;
    uint8_t brightness;
} display_nav_data_t;

// ============================================================================
// DISPLAY DRIVER INTERFACE
// ============================================================================

/**
 * @brief Display driver operations structure
 */
typedef struct {
    /**
     * @brief Initialize the display hardware
     * @return ESP_OK on success
     */
    esp_err_t (*init)(void);

    /**
     * @brief Deinitialize the display
     * @return ESP_OK on success
     */
    esp_err_t (*deinit)(void);

    /**
     * @brief Set display rotation
     * @param rotation 0=0°, 1=90°, 2=180°, 3=270°
     * @return ESP_OK on success
     */
    esp_err_t (*set_rotation)(uint8_t rotation);

    /**
     * @brief Fill entire screen with color
     * @param color Fill color
     * @return ESP_OK on success
     */
    esp_err_t (*fill_screen)(display_color_t color);

    /**
     * @brief Draw a pixel
     * @param x X coordinate
     * @param y Y coordinate
     * @param color Pixel color
     * @return ESP_OK on success
     */
    esp_err_t (*draw_pixel)(int16_t x, int16_t y, display_color_t color);

    /**
     * @brief Draw a horizontal line
     * @param x Start X
     * @param y Y coordinate
     * @param w Width
     * @param color Line color
     * @return ESP_OK on success
     */
    esp_err_t (*draw_hline)(int16_t x, int16_t y, int16_t w, display_color_t color);

    /**
     * @brief Draw a vertical line
     * @param x X coordinate
     * @param y Start Y
     * @param h Height
     * @param color Line color
     * @return ESP_OK on success
     */
    esp_err_t (*draw_vline)(int16_t x, int16_t y, int16_t h, display_color_t color);

    /**
     * @brief Fill a rectangle
     * @param x X coordinate
     * @param y Y coordinate
     * @param w Width
     * @param h Height
     * @param color Fill color
     * @return ESP_OK on success
     */
    esp_err_t (*fill_rect)(int16_t x, int16_t y, int16_t w, int16_t h, display_color_t color);

    /**
     * @brief Draw a rectangle outline
     * @param x X coordinate
     * @param y Y coordinate
     * @param w Width
     * @param h Height
     * @param color Outline color
     * @return ESP_OK on success
     */
    esp_err_t (*draw_rect)(int16_t x, int16_t y, int16_t w, int16_t h, display_color_t color);

    /**
     * @brief Draw a circle outline
     * @param x0 Center X
     * @param y0 Center Y
     * @param r Radius
     * @param color Circle color
     * @return ESP_OK on success
     */
    esp_err_t (*draw_circle)(int16_t x0, int16_t y0, int16_t r, display_color_t color);

    /**
     * @brief Fill a circle
     * @param x0 Center X
     * @param y0 Center Y
     * @param r Radius
     * @param color Fill color
     * @return ESP_OK on success
     */
    esp_err_t (*fill_circle)(int16_t x0, int16_t y0, int16_t r, display_color_t color);

    /**
     * @brief Draw a triangle
     * @param x0,y0 First vertex
     * @param x1,y1 Second vertex
     * @param x2,y2 Third vertex
     * @param color Triangle color
     * @return ESP_OK on success
     */
    esp_err_t (*draw_triangle)(int16_t x0, int16_t y0, int16_t x1, int16_t y1,
                               int16_t x2, int16_t y2, display_color_t color);

    /**
     * @brief Fill a triangle
     * @param x0,y0 First vertex
     * @param x1,y1 Second vertex
     * @param x2,y2 Third vertex
     * @param color Fill color
     * @return ESP_OK on success
     */
    esp_err_t (*fill_triangle)(int16_t x0, int16_t y0, int16_t x1, int16_t y1,
                               int16_t x2, int16_t y2, display_color_t color);

    /**
     * @brief Draw a character at position
     * @param x X coordinate
     * @param y Y coordinate
     * @param c Character to draw
     * @param color Text color
     * @param bg Background color
     * @param size Font size multiplier (1, 2, 3...)
     * @return ESP_OK on success
     */
    esp_err_t (*draw_char)(int16_t x, int16_t y, char c, display_color_t color,
                           display_color_t bg, uint8_t size);

    /**
     * @brief Draw a string at position
     * @param x X coordinate
     * @param y Y coordinate
     * @param str Null-terminated string
     * @param color Text color
     * @param bg Background color
     * @param size Font size multiplier
     * @return ESP_OK on success
     */
    esp_err_t (*draw_string)(int16_t x, int16_t y, const char *str,
                             display_color_t color, display_color_t bg, uint8_t size);

    /**
     * @brief Get text bounds (width/height of string)
     * @param str Null-terminated string
     * @param size Font size multiplier
     * @param width Output: width in pixels
     * @param height Output: height in pixels
     * @return ESP_OK on success
     */
    esp_err_t (*get_text_bounds)(const char *str, uint8_t size,
                                 int16_t *width, int16_t *height);

    /**
     * @brief Set display brightness
     * @param brightness 0-100 (percentage)
     * @return ESP_OK on success
     */
    esp_err_t (*set_brightness)(uint8_t brightness);

    /**
     * @brief Turn display on/off (sleep mode)
     * @param on true = on, false = off
     * @return ESP_OK on success
     */
    esp_err_t (*set_power)(bool on);

    /**
     * @brief Flush drawing buffer to display (if double-buffered)
     * @return ESP_OK on success
     */
    esp_err_t (*flush)(void);

    /**
     * @brief Get display width
     * @return Width in pixels
     */
    int16_t (*width)(void);

    /**
     * @brief Get display height
     * @return Height in pixels
     */
    int16_t (*height)(void);

    /**
     * @brief Draw a bitmap (raw RGB565 data)
     * @param x X coordinate
     * @param y Y coordinate
     * @param w Width
     * @param h Height
     * @param bitmap Pointer to RGB565 data
     * @return ESP_OK on success
     */
    esp_err_t (*draw_bitmap)(int16_t x, int16_t y, int16_t w, int16_t h,
                             const display_color_t *bitmap);

    /**
     * @brief Set text color (foreground and background)
     * @param color Foreground color
     * @param bg Background color
     */
    void (*set_text_color)(display_color_t color, display_color_t bg);

    /**
     * @brief Set text size
     * @param size Font size multiplier
     */
    void (*set_text_size)(uint8_t size);

    /**
     * @brief Set text cursor position
     * @param x X coordinate
     * @param y Y coordinate
     */
    void (*set_cursor)(int16_t x, int16_t y);

    /**
     * @brief Print formatted text at current cursor position
     * @param format printf-style format string
     * @return Number of characters written
     */
    int (*printf)(const char *format, ...);
} display_driver_t;

// ============================================================================
// HIGH-LEVEL DISPLAY API
// ============================================================================

/**
 * @brief Initialize display system
 * @return ESP_OK on success
 */
esp_err_t display_init(void);

/**
 * @brief Deinitialize display system
 * @return ESP_OK on success
 */
esp_err_t display_deinit(void);

/**
 * @brief Show navigation screen with maneuver data
 * @param nav_data Navigation data to display
 * @return ESP_OK on success
 */
esp_err_t display_show_navigation(const display_nav_data_t *nav_data);

/**
 * @brief Show the schematic route view (type 15 data)
 *
 * Heading-up polyline of the route ahead with a fixed position marker.
 *
 * @param route Route-ahead data (heading-up metres relative to position)
 * @param context Current nav/status data for the status strip (nullable)
 * @return ESP_OK on success
 */
esp_err_t display_show_route(const route_data_t *route,
                             const display_nav_data_t *context);

/**
 * @brief Show startup/splash screen
 * @return ESP_OK on success
 */
esp_err_t display_show_splash(void);

/**
 * @brief Show disconnected screen
 * @return ESP_OK on success
 */
esp_err_t display_show_disconnected(void);

/**
 * @brief Show battery low warning
 * @param battery_pct Current battery percentage
 * @return ESP_OK on success
 */
esp_err_t display_show_battery_low(uint8_t battery_pct);

/**
 * @brief Show error message
 * @param message Error message to display
 * @return ESP_OK on success
 */
esp_err_t display_show_error(const char *message);

/** Show the local owner-pairing window or the passkey used for authenticated BLE pairing. */
esp_err_t display_show_pairing_prompt(bool passkey_visible, uint32_t passkey,
                                      uint32_t seconds_remaining);

/** Clear the one-time pairing code after the pairing transaction ends. */
esp_err_t display_show_pairing_complete(void);

/**
 * @brief Set display brightness
 * @param brightness 0-100
 * @return ESP_OK on success
 */
esp_err_t display_set_brightness(uint8_t brightness);

/**
 * @brief Get display driver instance
 * @return Pointer to display driver, or NULL if not initialized
 */
const display_driver_t* display_get_driver(void);

/**
 * @brief Update only dynamic elements (distance, speed, etc.)
 * @param nav_data Navigation data with updated values
 * @return ESP_OK on success
 */
esp_err_t display_update_dynamic(const display_nav_data_t *nav_data);

/**
 * @brief Clear screen to black
 * @return ESP_OK on success
 */
esp_err_t display_clear(void);

/**
 * @brief Draw a maneuver arrow icon
 * @param x Center X
 * @param y Center Y
 * @param maneuver Maneuver type
 * @param size Icon size (radius)
 * @param color Arrow color
 * @param bg Background color
 * @return ESP_OK on success
 */
esp_err_t display_draw_maneuver_arrow(int16_t x, int16_t y, maneuver_type_t maneuver,
                                      int16_t size, display_color_t color, display_color_t bg);

/**
 * @brief Draw battery indicator
 * @param x Top-left X
 * @param y Top-left Y
 * @param battery_pct Battery percentage (0-100)
 * @param charging true if charging
 * @param color Foreground color
 * @param bg Background color
 * @return ESP_OK on success
 */
esp_err_t display_draw_battery(int16_t x, int16_t y, uint8_t battery_pct, bool charging,
                               display_color_t color, display_color_t bg);

/**
 * @brief Draw signal strength indicator
 * @param x Top-left X
 * @param y Top-left Y
 * @param rssi Signal strength in dBm (negative)
 * @param color Foreground color
 * @param bg Background color
 * @return ESP_OK on success
 */
esp_err_t display_draw_signal(int16_t x, int16_t y, int8_t rssi,
                              display_color_t color, display_color_t bg);

#ifdef __cplusplus
}
#endif