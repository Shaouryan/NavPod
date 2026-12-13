/**
 * @file buttons.h
 * @brief QuNav Button Handling
 *
 * Supports three buttons: Power, Previous Page, Next Page.
 * Uses interrupt-driven debouncing with configurable GPIO pins.
 * All pin assignments are in board_config.h.
 */

#pragma once

#include <stdint.h>
#include <stdbool.h>
#include "esp_err.h"
#include "board_config.h"

#ifdef __cplusplus
extern "C" {
#endif

// ============================================================================
// BUTTON EVENT TYPES (from board_config.h)
// ============================================================================

// Button IDs
typedef enum {
    BTN_ID_NONE = 0,
    BTN_ID_POWER,
    BTN_ID_PREV,
    BTN_ID_NEXT
} button_id_t;

// Button events
typedef enum {
    BTN_EVENT_NONE = 0,
    BTN_EVENT_SHORT_PRESS,
    BTN_EVENT_LONG_PRESS,
    BTN_EVENT_DOUBLE_CLICK,
    BTN_EVENT_HOLD
} button_event_t;

// ============================================================================
// BUTTON CALLBACK
// ============================================================================

/**
 * @brief Button event callback
 *
 * Called when a button event is detected.
 *
 * @param btn_id Button ID
 * @param event Event type
 * @param duration_ms Press duration in milliseconds (for HOLD events)
 */
typedef void (*button_callback_t)(button_id_t btn_id, button_event_t event, uint32_t duration_ms);

// ============================================================================
// PUBLIC API
// ============================================================================

/**
 * @brief Initialize button handling
 *
 * Sets up GPIO interrupts and debouncing timers.
 *
 * @param callback Optional callback for button events
 * @return ESP_OK on success, error code on failure
 */
esp_err_t buttons_init(button_callback_t callback);

/**
 * @brief Deinitialize button handling
 *
 * @return ESP_OK on success, error code on failure
 */
esp_err_t buttons_deinit(void);

/**
 * @brief Get current button state (debounced)
 *
 * @param btn_id Button ID
 * @return true if pressed, false if released
 */
bool buttons_is_pressed(button_id_t btn_id);

/**
 * @brief Get current states of all buttons
 *
 * @param power Output: Power button state
 * @param prev Output: Previous button state
 * @param next Output: Next button state
 */
void buttons_get_states(bool *power, bool *prev, bool *next);

/**
 * @brief Register a callback for button events
 *
 * @param callback Callback function
 * @return ESP_OK on success
 */
esp_err_t buttons_set_callback(button_callback_t callback);

/**
 * @brief Enable/disable a specific button
 *
 * @param btn_id Button ID
 * @param enable true to enable, false to disable
 * @return ESP_OK on success
 */
esp_err_t buttons_enable(button_id_t btn_id, bool enable);

/**
 * @brief Configure button timing parameters
 *
 * @param debounce_ms Debounce time in ms
 * @param long_press_ms Long press threshold in ms
 * @param double_click_ms Double-click window in ms
 * @return ESP_OK on success
 */
esp_err_t buttons_config_timing(uint32_t debounce_ms, uint32_t long_press_ms, uint32_t double_click_ms);

/**
 * @brief Poll button states (call periodically if not using interrupts)
 *
 * Should be called from a periodic task if interrupt mode is not used.
 *
 * @return ESP_OK on success
 */
esp_err_t buttons_poll(void);

#ifdef __cplusplus
}
#endif