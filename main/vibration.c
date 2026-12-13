/**
 * @file vibration.c
 * @brief QuNav Vibration Motor Control Implementation
 *
 * Controls a coin-type micro vibration motor via an N-channel MOSFET.
 * The MOSFET gate is driven active-HIGH from an ESP32 GPIO through PWM.
 * Do NOT drive the motor directly from an ESP32 GPIO.
 */

#include "vibration.h"
#include "board_config.h"
#include <string.h>
#include <driver/ledc.h>
#include <esp_log.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

static const char *TAG = "VIBRATION";

// ============================================================================
// PWM CONFIGURATION
// ============================================================================

static ledc_timer_config_t s_vib_timer = {
    .speed_mode = LEDC_LOW_SPEED_MODE,
    .duty_resolution = VIBRATION_PWM_RES_BITS,
    .timer_num = VIBRATION_PWM_TIMER,
    .freq_hz = VIBRATION_PWM_FREQ_HZ,
    .clk_cfg = LEDC_AUTO_CLK,
};

static ledc_channel_config_t s_vib_channel = {
    .gpio_num = PIN_VIBRATION,
    .speed_mode = LEDC_LOW_SPEED_MODE,
    .channel = VIBRATION_PWM_CHANNEL,
    .timer_sel = VIBRATION_PWM_TIMER,
    .duty = 0,
    .hpoint = 0,
};

// ============================================================================
// GLOBAL STATE
// ============================================================================

static bool s_initialized = false;
static bool s_playing = false;
static uint8_t s_intensity = 80;  // Default intensity percentage
static TaskHandle_t s_pattern_task = NULL;
static vibration_step_t s_custom_steps[VIBRATION_MAX_STEPS];
static uint8_t s_custom_num_steps = 0;
static vibration_pattern_t s_current_pattern = VIBRATION_NONE;
static gpio_num_t s_vibration_pin = PIN_VIBRATION;

// ============================================================================
// PATTERN DEFINITIONS
// ============================================================================

// Pattern step definitions: {duration_ms, duty_cycle}
static const vibration_step_t pattern_short[] = {
    {100, 200}, {0, 0}
};

static const vibration_step_t pattern_medium[] = {
    {250, 200}, {0, 0}
};

static const vibration_step_t pattern_long[] = {
    {500, 200}, {0, 0}
};

static const vibration_step_t pattern_double_short[] = {
    {100, 200}, {100, 0}, {100, 200}, {0, 0}
};

static const vibration_step_t pattern_double_medium[] = {
    {250, 200}, {100, 0}, {250, 200}, {0, 0}
};

static const vibration_step_t pattern_double_long[] = {
    {500, 200}, {100, 0}, {500, 200}, {0, 0}
};

static const vibration_step_t pattern_triple_short[] = {
    {100, 200}, {100, 0}, {100, 200}, {100, 0}, {100, 200}, {0, 0}
};

static const vibration_step_t pattern_success[] = {
    {100, 200}, {50, 0}, {100, 200}, {50, 0}, {500, 200}, {0, 0}
};

static const vibration_step_t pattern_error[] = {
    {500, 200}, {100, 0}, {500, 200}, {100, 0}, {500, 200}, {0, 0}
};

static const vibration_step_t pattern_warning[] = {
    {100, 200}, {50, 0}, {300, 200}, {50, 0},
    {100, 200}, {50, 0}, {300, 200}, {0, 0}
};

static const vibration_step_t pattern_nav_turn[] = {
    {250, 200}, {50, 0}, {100, 200}, {0, 0}
};

static const vibration_step_t pattern_nav_arrive[] = {
    {100, 200}, {50, 0}, {100, 200}, {50, 0}, {100, 200}, {0, 0}
};

// ============================================================================
// HELPER FUNCTIONS
// ============================================================================

static void vibration_set_duty(uint8_t duty) {
    if (!s_initialized) return;

    // Scale duty by intensity
    uint32_t scaled_duty = (duty * s_intensity) / 100;
    if (scaled_duty > 255) scaled_duty = 255;

    ledc_set_duty(s_vib_channel.speed_mode, s_vib_channel.channel, scaled_duty);
    ledc_update_duty(s_vib_channel.speed_mode, s_vib_channel.channel);
}

static void vibration_stop_internal(void) {
    vibration_set_duty(0);
    s_playing = false;
    s_current_pattern = VIBRATION_NONE;
}

static const vibration_step_t* get_pattern_steps(vibration_pattern_t pattern, uint8_t *num_steps) {
    const vibration_step_t *steps = NULL;

    switch (pattern) {
        case VIBRATION_SHORT:
            steps = pattern_short;
            *num_steps = 2;
            break;
        case VIBRATION_MEDIUM:
            steps = pattern_medium;
            *num_steps = 2;
            break;
        case VIBRATION_LONG:
            steps = pattern_long;
            *num_steps = 2;
            break;
        case VIBRATION_DOUBLE_SHORT:
            steps = pattern_double_short;
            *num_steps = 4;
            break;
        case VIBRATION_DOUBLE_MEDIUM:
            steps = pattern_double_medium;
            *num_steps = 4;
            break;
        case VIBRATION_DOUBLE_LONG:
            steps = pattern_double_long;
            *num_steps = 4;
            break;
        case VIBRATION_TRIPLE_SHORT:
            steps = pattern_triple_short;
            *num_steps = 6;
            break;
        case VIBRATION_SUCCESS:
            steps = pattern_success;
            *num_steps = 6;
            break;
        case VIBRATION_ERROR:
            steps = pattern_error;
            *num_steps = 6;
            break;
        case VIBRATION_WARNING:
            steps = pattern_warning;
            *num_steps = 8;
            break;
        case VIBRATION_NAV_TURN:
            steps = pattern_nav_turn;
            *num_steps = 4;
            break;
        case VIBRATION_NAV_ARRIVE:
            steps = pattern_nav_arrive;
            *num_steps = 6;
            break;
        case VIBRATION_CUSTOM:
            steps = s_custom_steps;
            *num_steps = s_custom_num_steps;
            break;
        default:
            *num_steps = 0;
            break;
    }

    return steps;
}

// ============================================================================
// PATTERN PLAYBACK TASK
// ============================================================================

static void vibration_pattern_task(void *param) {
    vibration_pattern_t pattern = s_current_pattern;

    uint8_t num_steps;
    const vibration_step_t *steps = get_pattern_steps(pattern, &num_steps);

    if (!steps || num_steps == 0) {
        s_pattern_task = NULL;
        vTaskDelete(NULL);
        return;
    }

    s_playing = true;

    for (uint8_t i = 0; i < num_steps && s_playing; i++) {
        if (steps[i].duration_ms > 0) {
            vibration_set_duty(steps[i].duty_cycle);
            vTaskDelay(pdMS_TO_TICKS(steps[i].duration_ms));
        }
    }

    vibration_stop_internal();
    s_pattern_task = NULL;
    vTaskDelete(NULL);
}

// ============================================================================
// PUBLIC API IMPLEMENTATION
// ============================================================================

esp_err_t vibration_init(void) {
    if (s_initialized) {
        return ESP_OK;
    }

    // Check if pin is valid
    if (!board_pin_valid(s_vibration_pin)) {
        ESP_LOGW(TAG, "Vibration pin not configured in board_config.h, vibration disabled");
        return ESP_ERR_NOT_FOUND;
    }

    // Update channel config with actual pin
    s_vib_channel.gpio_num = s_vibration_pin;

    // Configure PWM timer
    esp_err_t rc = ledc_timer_config(&s_vib_timer);
    if (rc != ESP_OK) {
        ESP_LOGE(TAG, "Vibration timer config failed: %d", rc);
        return rc;
    }

    // Configure PWM channel
    rc = ledc_channel_config(&s_vib_channel);
    if (rc != ESP_OK) {
        ESP_LOGE(TAG, "Vibration channel config failed: %d", rc);
        return rc;
    }

    // Ensure motor is off (gate LOW)
    vibration_set_duty(0);

    s_initialized = true;
    ESP_LOGI(TAG, "Vibration motor initialized (N-channel MOSFET, active HIGH gate)");
    return ESP_OK;
}

esp_err_t vibration_deinit(void) {
    if (!s_initialized) {
        return ESP_OK;
    }

    vibration_stop();

    ledc_stop(s_vib_channel.speed_mode, s_vib_channel.channel, 0);

    s_initialized = false;
    return ESP_OK;
}

esp_err_t vibration_play(vibration_pattern_t pattern) {
    if (!s_initialized) return ESP_ERR_INVALID_STATE;
    if (pattern == VIBRATION_NONE) return ESP_OK;

    // Stop any ongoing vibration
    vibration_stop();

    s_current_pattern = pattern;

    // Create pattern task
    BaseType_t rc = xTaskCreate(vibration_pattern_task, "vib_pattern", 2048,
                                NULL, 3, &s_pattern_task);
    if (rc != pdPASS) {
        return ESP_ERR_NO_MEM;
    }

    return ESP_OK;
}

esp_err_t vibration_play_custom(const vibration_step_t *steps, uint8_t num_steps) {
    if (!s_initialized) return ESP_ERR_INVALID_STATE;
    if (!steps || num_steps == 0 || num_steps > VIBRATION_MAX_STEPS) {
        return ESP_ERR_INVALID_ARG;
    }

    // Copy custom steps
    memcpy(s_custom_steps, steps, num_steps * sizeof(vibration_step_t));
    s_custom_num_steps = num_steps;

    // Play custom pattern
    return vibration_play(VIBRATION_CUSTOM);
}

esp_err_t vibration_stop(void) {
    if (!s_initialized) return ESP_OK;

    s_playing = false;

    // Wait for pattern task to finish
    if (s_pattern_task) {
        // Give task time to stop
        for (int i = 0; i < 10 && s_pattern_task; i++) {
            vTaskDelay(pdMS_TO_TICKS(10));
        }
        // Force delete if still running
        if (s_pattern_task) {
            vTaskDelete(s_pattern_task);
            s_pattern_task = NULL;
        }
    }

    vibration_stop_internal();
    return ESP_OK;
}

esp_err_t vibration_set_intensity(uint8_t intensity) {
    if (intensity > 100) intensity = 100;
    s_intensity = intensity;
    return ESP_OK;
}

uint8_t vibration_get_intensity(void) {
    return s_intensity;
}

bool vibration_is_playing(void) {
    return s_playing;
}

esp_err_t vibration_play_navigation(uint8_t maneuver) {
    if (!s_initialized) return ESP_ERR_INVALID_STATE;

    // Select pattern based on maneuver type
    vibration_pattern_t pattern;

    switch (maneuver) {
        case MANEUVER_LEFT:
        case MANEUVER_SLIGHT_LEFT:
        case MANEUVER_SHARP_LEFT:
            pattern = VIBRATION_NAV_TURN;
            break;
        case MANEUVER_RIGHT:
        case MANEUVER_SLIGHT_RIGHT:
        case MANEUVER_SHARP_RIGHT:
            pattern = VIBRATION_NAV_TURN;
            break;
        case MANEUVER_UTURN:
            pattern = VIBRATION_DOUBLE_MEDIUM;
            break;
        case MANEUVER_ROUNDABOUT:
            pattern = VIBRATION_DOUBLE_SHORT;
            break;
        case MANEUVER_ARRIVE:
            pattern = VIBRATION_NAV_ARRIVE;
            break;
        default:
            pattern = VIBRATION_SHORT;
            break;
    }

    return vibration_play(pattern);
}

esp_err_t vibration_set_pin(gpio_num_t pin) {
    if (s_initialized) {
        ESP_LOGW(TAG, "Cannot change pin while vibration is initialized, deinit first");
        return ESP_ERR_INVALID_STATE;
    }
    s_vibration_pin = pin;
    return ESP_OK;
}