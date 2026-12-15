/**
 * @file vibration.h
 * @brief QuNav Vibration Motor Control
 *
 * Controls a coin-type micro vibration motor via an N-channel MOSFET.
 * The MOSFET gate is driven active-HIGH from an ESP32 GPIO through PWM.
 * Do NOT drive the motor directly from an ESP32 GPIO.
 *
 * All pin assignments are in board_config.h.
 */

#pragma once

#include <stdint.h>
#include <stdbool.h>
#include "driver/gpio.h"
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

// ============================================================================
// VIBRATION PATTERNS
// ============================================================================

typedef enum {
    VIBRATION_NONE = 0,
    VIBRATION_SHORT,        // Single short pulse (100ms)
    VIBRATION_MEDIUM,       // Single medium pulse (250ms)
    VIBRATION_LONG,         // Single long pulse (500ms)
    VIBRATION_DOUBLE_SHORT, // Two short pulses
    VIBRATION_DOUBLE_MEDIUM,// Two medium pulses
    VIBRATION_DOUBLE_LONG,  // Two long pulses
    VIBRATION_TRIPLE_SHORT, // Three short pulses
    VIBRATION_SUCCESS,      // Success pattern (short-short-long)
    VIBRATION_ERROR,        // Error pattern (long-long-long)
    VIBRATION_WARNING,      // Warning pattern (short-long-short-long)
    VIBRATION_NAV_TURN,     // Navigation turn alert (medium-short)
    VIBRATION_NAV_ARRIVE,   // Arrival alert (short-short-short)
    VIBRATION_CUSTOM,       // Custom pattern (set via vibration_play_custom)
} vibration_pattern_t;

// ============================================================================
// CUSTOM PATTERN DEFINITION
// ============================================================================

typedef struct {
    uint16_t duration_ms;   // Duration in milliseconds
    uint8_t duty_cycle;     // PWM duty cycle (0-255, 0=off)
} vibration_step_t;

#define VIBRATION_MAX_STEPS 16

// ============================================================================
// PUBLIC API
// ============================================================================

/**
 * @brief Initialize vibration motor control
 *
 * Sets up PWM output for the vibration motor MOSFET gate.
 * The pin must be configured in board_config.h (PIN_VIBRATION).
 *
 * @return ESP_OK on success, error code on failure
 */
esp_err_t vibration_init(void);

/**
 * @brief Deinitialize vibration motor control
 *
 * @return ESP_OK on success, error code on failure
 */
esp_err_t vibration_deinit(void);

/**
 * @brief Play a predefined vibration pattern
 *
 * @param pattern Vibration pattern to play
 * @return ESP_OK on success, error code on failure
 */
esp_err_t vibration_play(vibration_pattern_t pattern);

/**
 * @brief Play a custom vibration pattern
 *
 * @param steps Array of vibration steps
 * @param num_steps Number of steps (max VIBRATION_MAX_STEPS)
 * @return ESP_OK on success, error code on failure
 */
esp_err_t vibration_play_custom(const vibration_step_t *steps, uint8_t num_steps);

/**
 * @brief Stop vibration immediately
 *
 * @return ESP_OK on success, error code on failure
 */
esp_err_t vibration_stop(void);

/**
 * @brief Set vibration intensity
 *
 * Scales the PWM duty cycle for all patterns.
 *
 * @param intensity Intensity level (0-100, percentage)
 * @return ESP_OK on success, error code on failure
 */
esp_err_t vibration_set_intensity(uint8_t intensity);

/**
 * @brief Get current vibration intensity
 *
 * @return Current intensity level (0-100)
 */
uint8_t vibration_get_intensity(void);

/**
 * @brief Check if vibration is currently playing
 *
 * @return true if vibrating, false otherwise
 */
bool vibration_is_playing(void);

/**
 * @brief Play navigation turn alert
 *
 * Plays appropriate vibration for a maneuver type.
 *
 * @param maneuver Maneuver type
 * @return ESP_OK on success, error code on failure
 */
esp_err_t vibration_play_navigation(uint8_t maneuver);

/**
 * @brief Set vibration MOSFET gate pin (runtime override)
 *
 * Useful if PIN_VIBRATION in board_config.h is NC and needs to be set dynamically.
 *
 * @param pin GPIO number
 * @return ESP_OK on success
 */
esp_err_t vibration_set_pin(gpio_num_t pin);

#ifdef __cplusplus
}
#endif