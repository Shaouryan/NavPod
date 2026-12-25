/**
 * @file buttons.c
 * @brief QuNav Button Handling Implementation
 *
 * Interrupt-driven debouncing with configurable GPIO pins.
 * Supports short press, long press, double click, and hold events.
 */

#include "buttons.h"
#include "board_config.h"
#include <string.h>
#include <driver/gpio.h>
#include <esp_log.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/timers.h>

static const char *TAG = "BUTTONS";

// ============================================================================
// INTERNAL STATE
// ============================================================================

typedef struct {
    gpio_num_t pin;
    button_id_t id;
    const char *name;

    // Debounce state
    bool last_state;
    bool debounced_state;
    uint32_t last_change_time;

    // Event detection
    bool pressed;
    uint32_t press_start_time;
    bool long_press_fired;
    uint32_t last_release_time;
    bool waiting_for_double;

    // Enabled state
    bool enabled;
} button_state_t;

static button_state_t s_buttons[3] = {
    { .pin = PIN_BUTTON_PWR,  .id = BTN_ID_POWER, .name = "POWER" },
    { .pin = PIN_BUTTON_PREV, .id = BTN_ID_PREV,  .name = "PREV" },
    { .pin = PIN_BUTTON_NEXT, .id = BTN_ID_NEXT,  .name = "NEXT" },
};

static button_callback_t s_callback = NULL;
static bool s_initialized = false;
static TimerHandle_t s_poll_timer = NULL;
static bool s_use_interrupts = true;

// Timing parameters
static uint32_t s_debounce_ms = BUTTON_DEBOUNCE_MS;
static uint32_t s_long_press_ms = BUTTON_LONG_PRESS_MS;
static uint32_t s_double_click_ms = BUTTON_DOUBLE_CLICK_MS;

// ============================================================================
// FORWARD DECLARATIONS
// ============================================================================

static void IRAM_ATTR button_isr_handler(void *arg);
static void button_poll_callback(TimerHandle_t timer);
static void button_process(button_state_t *btn, bool current_state);
static void button_fire_event(button_state_t *btn, button_event_t event, uint32_t duration);

// ============================================================================
// ISR HANDLER
// ============================================================================

static void IRAM_ATTR button_isr_handler(void *arg) {
    button_state_t *btn = (button_state_t*)arg;
    if (!btn->enabled) return;

    // Get current pin state (active LOW)
    bool current_state = (gpio_get_level(btn->pin) == 0);

    // Schedule poll timer to process in task context
    if (s_poll_timer) {
        xTimerStartFromISR(s_poll_timer, NULL);
    }
}

// ============================================================================
// POLL TIMER CALLBACK
// ============================================================================

static void button_poll_callback(TimerHandle_t timer) {
    for (int i = 0; i < 3; i++) {
        if (!s_buttons[i].enabled || !board_pin_valid(s_buttons[i].pin)) continue;

        // Read current state (active LOW)
        bool current_state = (gpio_get_level(s_buttons[i].pin) == 0);
        button_process(&s_buttons[i], current_state);
    }
}

// ============================================================================
// BUTTON PROCESSING LOGIC
// ============================================================================

static void button_process(button_state_t *btn, bool current_state) {
    uint32_t now = xTaskGetTickCount() * portTICK_PERIOD_MS;

    // Debounce
    if (current_state != btn->last_state) {
        btn->last_change_time = now;
        btn->last_state = current_state;
        return;
    }

    if (now - btn->last_change_time < s_debounce_ms) {
        return;
    }

    // State changed and debounced
    if (current_state != btn->debounced_state) {
        btn->debounced_state = current_state;

        if (current_state) {
            // Pressed
            btn->pressed = true;
            btn->press_start_time = now;
            btn->long_press_fired = false;

            // Check for double click
            if (btn->waiting_for_double && (now - btn->last_release_time <= s_double_click_ms)) {
                btn->waiting_for_double = false;
                button_fire_event(btn, BTN_EVENT_DOUBLE_CLICK, 0);
            }
        } else {
            // Released
            if (btn->pressed) {
                uint32_t press_duration = now - btn->press_start_time;
                btn->pressed = false;

                if (!btn->long_press_fired) {
                    if (press_duration >= s_long_press_ms) {
                        // This was a long press (already fired)
                    } else {
                        // Short press - wait for potential double click
                        btn->waiting_for_double = true;
                        btn->last_release_time = now;
                        // Don't fire yet, wait for double-click window
                    }
                }
            }
        }
    }

    // Check for long press while held
    if (btn->pressed && !btn->long_press_fired) {
        uint32_t press_duration = now - btn->press_start_time;
        if (press_duration >= s_long_press_ms) {
            btn->long_press_fired = true;
            btn->waiting_for_double = false;  // Cancel double-click
            button_fire_event(btn, BTN_EVENT_LONG_PRESS, press_duration);
        }
    }

    // Check for hold event (continuous firing during long press)
    if (btn->pressed && btn->long_press_fired) {
        uint32_t press_duration = now - btn->press_start_time;
        if (press_duration >= s_long_press_ms + 500) {  // Fire hold every 500ms after long press
            btn->press_start_time = now - s_long_press_ms;  // Reset to fire periodically
            button_fire_event(btn, BTN_EVENT_HOLD, press_duration);
        }
    }

    // Check for double-click timeout
    if (btn->waiting_for_double && (now - btn->last_release_time > s_double_click_ms)) {
        btn->waiting_for_double = false;
        button_fire_event(btn, BTN_EVENT_SHORT_PRESS, 0);
    }
}

static void button_fire_event(button_state_t *btn, button_event_t event, uint32_t duration) {
    if (s_callback) {
        s_callback(btn->id, event, duration);
    }
    ESP_LOGI(TAG, "Button %s: event %d, duration %lu ms", btn->name, event, duration);
}

// ============================================================================
// PUBLIC API
// ============================================================================

esp_err_t buttons_init(button_callback_t callback) {
    if (s_initialized) {
        return ESP_OK;
    }

    s_callback = callback;

    // Count valid buttons
    int valid_count = 0;
    for (int i = 0; i < 3; i++) {
        if (board_pin_valid(s_buttons[i].pin)) {
            valid_count++;
        }
    }

    if (valid_count == 0) {
        ESP_LOGW(TAG, "No buttons configured in board_config.h");
        return ESP_ERR_NOT_FOUND;
    }

    esp_err_t isr_svc_rc = gpio_install_isr_service(0);
    if (isr_svc_rc != ESP_OK && isr_svc_rc != ESP_ERR_INVALID_STATE) {
        ESP_LOGE(TAG, "Failed to install GPIO ISR service: %d", isr_svc_rc);
        return isr_svc_rc;
    }

    // Configure GPIO for each button
    for (int i = 0; i < 3; i++) {
        button_state_t *btn = &s_buttons[i];

        if (!board_pin_valid(btn->pin)) {
            btn->enabled = false;
            continue;
        }

        btn->enabled = true;
        btn->last_state = true;  // Released (active LOW)
        btn->debounced_state = true;
        btn->pressed = false;
        btn->long_press_fired = false;
        btn->waiting_for_double = false;

        // Configure GPIO
        gpio_config_t io_conf = {
            .pin_bit_mask = (1ULL << btn->pin),
            .mode = GPIO_MODE_INPUT,
            .pull_up_en = GPIO_PULLUP_ENABLE,
            .pull_down_en = GPIO_PULLDOWN_DISABLE,
            .intr_type = GPIO_INTR_ANYEDGE,
        };
        esp_err_t err = gpio_config(&io_conf);
        if (err != ESP_OK) {
            ESP_LOGE(TAG, "Failed to configure GPIO %d: %d", btn->pin, err);
            return err;
        }

        // Install ISR
        err = gpio_isr_handler_add(btn->pin, button_isr_handler, btn);
        if (err != ESP_OK) {
            ESP_LOGE(TAG, "Failed to add ISR for GPIO %d: %d", btn->pin, err);
            return err;
        }
    }

    // Create poll timer (fallback for processing in task context)
    s_poll_timer = xTimerCreate("btn_poll", pdMS_TO_TICKS(10), pdTRUE, NULL, button_poll_callback);
    if (!s_poll_timer) {
        ESP_LOGE(TAG, "Failed to create poll timer");
        return ESP_ERR_NO_MEM;
    }
    xTimerStart(s_poll_timer, 0);

    s_initialized = true;
    ESP_LOGI(TAG, "Buttons initialized (%d buttons)", valid_count);
    return ESP_OK;
}

esp_err_t buttons_deinit(void) {
    if (!s_initialized) return ESP_OK;

    // Remove ISRs
    for (int i = 0; i < 3; i++) {
        if (board_pin_valid(s_buttons[i].pin)) {
            gpio_isr_handler_remove(s_buttons[i].pin);
            gpio_reset_pin(s_buttons[i].pin);
        }
    }

    // Stop and delete timer
    if (s_poll_timer) {
        xTimerStop(s_poll_timer, 0);
        xTimerDelete(s_poll_timer, 0);
        s_poll_timer = NULL;
    }

    s_initialized = false;
    s_callback = NULL;
    return ESP_OK;
}

bool buttons_is_pressed(button_id_t btn_id) {
    if (!s_initialized) return false;

    for (int i = 0; i < 3; i++) {
        if (s_buttons[i].id == btn_id) {
            return s_buttons[i].debounced_state == false;  // Active LOW
        }
    }
    return false;
}

void buttons_get_states(bool *power, bool *prev, bool *next) {
    if (power) *power = buttons_is_pressed(BTN_ID_POWER);
    if (prev) *prev = buttons_is_pressed(BTN_ID_PREV);
    if (next) *next = buttons_is_pressed(BTN_ID_NEXT);
}

esp_err_t buttons_set_callback(button_callback_t callback) {
    s_callback = callback;
    return ESP_OK;
}

esp_err_t buttons_enable(button_id_t btn_id, bool enable) {
    for (int i = 0; i < 3; i++) {
        if (s_buttons[i].id == btn_id) {
            s_buttons[i].enabled = enable;
            return ESP_OK;
        }
    }
    return ESP_ERR_NOT_FOUND;
}

esp_err_t buttons_config_timing(uint32_t debounce_ms, uint32_t long_press_ms, uint32_t double_click_ms) {
    s_debounce_ms = debounce_ms;
    s_long_press_ms = long_press_ms;
    s_double_click_ms = double_click_ms;
    return ESP_OK;
}

esp_err_t buttons_poll(void) {
    if (!s_initialized) return ESP_ERR_INVALID_STATE;

    for (int i = 0; i < 3; i++) {
        if (!s_buttons[i].enabled || !board_pin_valid(s_buttons[i].pin)) continue;

        bool current_state = (gpio_get_level(s_buttons[i].pin) == 0);
        button_process(&s_buttons[i], current_state);
    }

    return ESP_OK;
}