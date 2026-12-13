/**
 * @file battery.h
 * @brief QuNav Battery Management using MAX17048 Fuel Gauge
 *
 * Implements battery monitoring via MAX17048 I2C fuel gauge.
 * Also supports IP5306 power bank module for charging status.
 */

#pragma once

#include <stdint.h>
#include <stdbool.h>
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

// ============================================================================
// BATTERY DATA STRUCTURE
// ============================================================================

typedef struct {
    uint8_t percentage;         // Battery percentage (0-100)
    uint16_t voltage_mv;        // Battery voltage in millivolts
    int16_t current_ma;         // Current in milliamps (positive = charging, negative = discharging)
    bool charging;              // true if charging
    bool connected;             // true if external power connected
    bool low_battery;           // true if below low threshold
    bool critical;              // true if below critical threshold
    uint8_t health_pct;         // Battery health percentage (0-100)
    float temperature_c;        // Battery temperature in Celsius
} battery_state_t;

// ============================================================================
// BATTERY CALLBACK
// ============================================================================

/**
 * @brief Battery state change callback
 *
 * @param state Current battery state
 */
typedef void (*battery_callback_t)(const battery_state_t *state);

// ============================================================================
// PUBLIC API
// ============================================================================

/**
 * @brief Initialize battery monitoring
 *
 * Sets up I2C communication with MAX17048 and IP5306.
 *
 * @param callback Optional callback for battery state changes
 * @return ESP_OK on success, error code on failure
 */
esp_err_t battery_init(battery_callback_t callback);

/**
 * @brief Deinitialize battery monitoring
 *
 * @return ESP_OK on success, error code on failure
 */
esp_err_t battery_deinit(void);

/**
 * @brief Read current battery state
 *
 * Reads from MAX17048 and updates internal state.
 *
 * @param state Output: current battery state
 * @return ESP_OK on success, error code on failure
 */
esp_err_t battery_read_state(battery_state_t *state);

/**
 * @brief Get cached battery state
 *
 * Returns the last read battery state without I2C transaction.
 *
 * @param state Output: cached battery state
 * @return ESP_OK on success, error code on failure
 */
esp_err_t battery_get_state(battery_state_t *state);

/**
 * @brief Get battery percentage
 *
 * @return Battery percentage (0-100), or 0xFF if unavailable
 */
uint8_t battery_get_percentage(void);

/**
 * @brief Get battery voltage
 *
 * @return Battery voltage in millivolts, or 0 if unavailable
 */
uint16_t battery_get_voltage_mv(void);

/**
 * @brief Check if battery is charging
 *
 * @return true if charging, false otherwise
 */
bool battery_is_charging(void);

/**
 * @brief Check if external power is connected
 *
 * @return true if external power connected, false otherwise
 */
bool battery_is_power_connected(void);

/**
 * @brief Check if battery is low
 *
 * @return true if below low threshold, false otherwise
 */
bool battery_is_low(void);

/**
 * @brief Check if battery is critical
 *
 * @return true if below critical threshold, false otherwise
 */
bool battery_is_critical(void);

/**
 * @brief Put battery gauge into hibernate mode
 *
 * Reduces power consumption when not needed.
 *
 * @return ESP_OK on success, error code on failure
 */
esp_err_t battery_hibernate(void);

/**
 * @brief Wake battery gauge from hibernate
 *
 * @return ESP_OK on success, error code on failure
 */
esp_err_t battery_wake(void);

/**
 * @brief Reset battery gauge
 *
 * @return ESP_OK on success, error code on failure
 */
esp_err_t battery_reset(void);

/**
 * @brief Calibrate battery gauge
 *
 * Triggers a calibration cycle for accurate readings.
 *
 * @return ESP_OK on success, error code on failure
 */
esp_err_t battery_calibrate(void);

#ifdef __cplusplus
}
#endif
