/**
 * @file main.c
 * @brief QuNav ESP32-C6 Firmware - Main Application
 *
 * Integrates BLE service, protocol handling, display, battery, and vibration
 * into a cohesive navigation display device.
 */

#include <stdio.h>
#include <string.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/event_groups.h>
#include <esp_system.h>
#include <esp_log.h>
#include <esp_timer.h>
#include <nvs_flash.h>

#include "board_config.h"
#include "protocol.h"
#include "ble_service.h"
#include "display.h"
#include "battery.h"
#include "vibration.h"
#include "buttons.h"

static const char *TAG = "MAIN";

// ============================================================================
// GLOBAL STATE
// ============================================================================

static EventGroupHandle_t s_event_group;
static const int EVENT_BLE_CONNECTED = BIT0;
static const int EVENT_BLE_DISCONNECTED = BIT1;
static const int EVENT_NAVIGATION_UPDATE = BIT2;
static const int EVENT_BATTERY_UPDATE = BIT3;
static const int EVENT_CONFIG_UPDATE = BIT4;
static const int EVENT_SHUTDOWN = BIT5;

static display_nav_data_t s_nav_data = {
    .maneuver = MANEUVER_STRAIGHT,
    .turn_distance_m = 0,
    .heading_deg = 0,
    .speed_kph = 0,
    .remaining_distance_m = 0,
    .arrived = false,
    .device_battery_pct = 100,
    .phone_battery_pct = 0,
    .street_name = "",
    .alert_mask = 0,
    .nav_state = NAV_STATE_IDLE,
    .brightness = 80,
};

static battery_state_t s_battery_state;
static uint8_t s_brightness = 80;
static bool s_auto_brightness = false;
static uint8_t s_phone_battery = 0;

// Timers
static esp_timer_handle_t s_heartbeat_timer = NULL;
static esp_timer_handle_t s_status_timer = NULL;
static esp_timer_handle_t s_battery_timer = NULL;

// ============================================================================
// FORWARD DECLARATIONS
// ============================================================================

static void ble_navigation_callback(const nav_data_t *nav_data, uint8_t sequence);
static void ble_config_callback(const config_data_t *config, uint8_t sequence);
static void ble_connection_callback(ble_state_t state);
static void ble_ack_timeout_callback(uint8_t sequence, uint8_t retries);
static void ble_error_callback(protocol_error_t err, uint8_t sequence);
static void battery_state_callback(const battery_state_t *state);
static void heartbeat_timer_callback(void *arg);
static void status_timer_callback(void *arg);
static void battery_timer_callback(void *arg);
static void update_display(void);
static void button_event_callback(button_id_t btn_id, button_event_t event, uint32_t duration_ms);

// ============================================================================
// BLE CALLBACKS
// ============================================================================

static void ble_navigation_callback(const nav_data_t *nav_data, uint8_t sequence) {
    ESP_LOGI(TAG, "Navigation update: maneuver=%d, distance=%u, seq=%d",
             nav_data->direction, (unsigned)nav_data->turn_distance, sequence);

    // Update display data
    s_nav_data.maneuver = nav_data->direction;
    s_nav_data.turn_distance_m = nav_data->turn_distance;
    s_nav_data.heading_deg = nav_data->heading;
    s_nav_data.speed_kph = nav_data->speed_kph;
    s_nav_data.remaining_distance_m = nav_data->remaining_distance;
    s_nav_data.arrived = nav_data->arrived;
    s_nav_data.device_battery_pct = nav_data->device_battery;
    s_nav_data.phone_battery_pct = nav_data->phone_battery;
    s_nav_data.nav_state = nav_data->arrived ? NAV_STATE_ARRIVED : NAV_STATE_NAVIGATING;

    // Copy street name
    strncpy(s_nav_data.street_name, nav_data->street, MAX_STREET_NAME_LEN);
    s_nav_data.street_name[MAX_STREET_NAME_LEN] = '\0';

    // Update alerts based on battery
    s_nav_data.alert_mask &= ~(ALERT_LOW_DEVICE_BATTERY | ALERT_LOW_PHONE_BATTERY);
    if (nav_data->device_battery <= BATTERY_LOW_THRESHOLD_PCT) {
        s_nav_data.alert_mask |= ALERT_LOW_DEVICE_BATTERY;
    }
    if (nav_data->phone_battery <= 15) {
        s_nav_data.alert_mask |= ALERT_LOW_PHONE_BATTERY;
    }
    if (nav_data->arrived) {
        s_nav_data.alert_mask |= ALERT_ARRIVING;
    } else {
        s_nav_data.alert_mask &= ~ALERT_ARRIVING;
    }

    // Play vibration for maneuver (if significant)
    if (nav_data->turn_distance < 200 && nav_data->turn_distance > 0) {
        vibration_play_navigation(nav_data->direction);
    }

    // Play arrival vibration
    if (nav_data->arrived) {
        vibration_play(VIBRATION_NAV_ARRIVE);
    }

    // Signal display update
    xEventGroupSetBits(s_event_group, EVENT_NAVIGATION_UPDATE);
}

static void ble_config_callback(const config_data_t *config, uint8_t sequence) {
    ESP_LOGI(TAG, "Configuration update: brightness=%d, auto=%d, seq=%d",
             config->brightness, config->auto_brightness, sequence);

    s_brightness = config->brightness;
    s_auto_brightness = config->auto_brightness;
    s_nav_data.brightness = s_brightness;

    // Apply brightness
    display_set_brightness(s_brightness);

    xEventGroupSetBits(s_event_group, EVENT_CONFIG_UPDATE);
}

static void ble_connection_callback(ble_state_t state) {
    switch (state) {
        case BLE_STATE_CONNECTED:
            ESP_LOGI(TAG, "BLE connected");
            xEventGroupSetBits(s_event_group, EVENT_BLE_CONNECTED);
            xEventGroupClearBits(s_event_group, EVENT_BLE_DISCONNECTED);

            // Send initial status
            status_data_t status = {
                .battery_pct = battery_get_percentage(),
                .storage_used_bytes = 0,
                .storage_total_bytes = 0,
            };
            ble_service_send_status(&status);
            ble_service_send_firmware_version();

            // Start heartbeat timer
            if (s_heartbeat_timer) {
                esp_timer_start_periodic(s_heartbeat_timer, HEARTBEAT_INTERVAL_MS * 1000);
            }
            if (s_status_timer) {
                esp_timer_start_periodic(s_status_timer, STATUS_REPORT_INTERVAL_MS * 1000);
            }
            break;

        case BLE_STATE_DISCONNECTED:
            ESP_LOGI(TAG, "BLE disconnected");
            xEventGroupSetBits(s_event_group, EVENT_BLE_DISCONNECTED);
            xEventGroupClearBits(s_event_group, EVENT_BLE_CONNECTED);

            // Stop timers
            if (s_heartbeat_timer) {
                esp_timer_stop(s_heartbeat_timer);
            }
            if (s_status_timer) {
                esp_timer_stop(s_status_timer);
            }

            // Show disconnected screen
            display_show_disconnected();

            // Reset navigation data
            memset(&s_nav_data, 0, sizeof(s_nav_data));
            s_nav_data.maneuver = MANEUVER_STRAIGHT;
            s_nav_data.device_battery_pct = battery_get_percentage();
            s_nav_data.nav_state = NAV_STATE_IDLE;
            break;

        default:
            break;
    }
}

static void ble_ack_timeout_callback(uint8_t sequence, uint8_t retries) {
    ESP_LOGW(TAG, "ACK timeout for sequence %d after %d retries", sequence, retries);
    // Could trigger reconnection logic here if needed
}

static void ble_error_callback(protocol_error_t err, uint8_t sequence) {
    ESP_LOGW(TAG, "BLE error: %s (seq=%d)", protocol_error_str(err), sequence);

    // Show error on display for critical errors
    if (err == PROTO_ERR_CRC_MISMATCH || err == PROTO_ERR_INVALID_UTF8) {
        display_show_error(protocol_error_str(err));
    }
}

// ============================================================================
// BATTERY CALLBACK
// ============================================================================

static void battery_state_callback(const battery_state_t *state) {
    s_battery_state = *state;
    s_nav_data.device_battery_pct = state->percentage;

    // Update alerts
    if (state->low_battery) {
        s_nav_data.alert_mask |= ALERT_LOW_DEVICE_BATTERY;
    } else {
        s_nav_data.alert_mask &= ~ALERT_LOW_DEVICE_BATTERY;
    }

    // Show low battery warning
    if (state->critical) {
        display_show_battery_low(state->percentage);
        vibration_play(VIBRATION_WARNING);
    }

    xEventGroupSetBits(s_event_group, EVENT_BATTERY_UPDATE);
}

// ============================================================================
// TIMER CALLBACKS
// ============================================================================

static void heartbeat_timer_callback(void *arg) {
    if (ble_service_is_connected()) {
        ble_service_send_heartbeat();
    }
}

static void status_timer_callback(void *arg) {
    if (ble_service_is_connected()) {
        status_data_t status = {
            .battery_pct = battery_get_percentage(),
            .storage_used_bytes = 0,
            .storage_total_bytes = 0,
        };
        ble_service_send_status(&status);
    }
}

static void battery_timer_callback(void *arg) {
    battery_read_state(&s_battery_state);

    // Send battery notification if connected
    if (ble_service_is_connected()) {
        ble_service_send_battery(s_battery_state.percentage);
    }
}

// ============================================================================
// DISPLAY UPDATE
// ============================================================================

static void update_display(void) {
    display_show_navigation(&s_nav_data);
}

// ============================================================================
// MAIN APPLICATION TASK
// ============================================================================

static void main_task(void *param) {
    ESP_LOGI(TAG, "Main task started");

    while (1) {
        EventBits_t bits = xEventGroupWaitBits(
            s_event_group,
            EVENT_BLE_CONNECTED | EVENT_BLE_DISCONNECTED | EVENT_NAVIGATION_UPDATE |
            EVENT_BATTERY_UPDATE | EVENT_CONFIG_UPDATE | EVENT_SHUTDOWN,
            pdTRUE,  // Clear bits on exit
            pdFALSE, // Wait for any bit
            pdMS_TO_TICKS(100)
        );

        if (bits & EVENT_SHUTDOWN) {
            ESP_LOGI(TAG, "Shutdown requested");
            break;
        }

        if (bits & EVENT_BLE_CONNECTED) {
            ESP_LOGI(TAG, "Processing BLE connection");
            // Connection handling done in callback
        }

        if (bits & EVENT_BLE_DISCONNECTED) {
            ESP_LOGI(TAG, "Processing BLE disconnection");
            // Disconnection handling done in callback
        }

        if (bits & (EVENT_NAVIGATION_UPDATE | EVENT_BATTERY_UPDATE | EVENT_CONFIG_UPDATE)) {
            update_display();
        }
    }

    vTaskDelete(NULL);
}

// ============================================================================
// BOARD INITIALIZATION
// ============================================================================

esp_err_t board_init(void) {
    ESP_LOGI(TAG, "Initializing board: %s rev %s", BOARD_NAME, BOARD_REVISION);

    // Initialize GPIO
    board_gpio_init();

    // Initialize I2C
    board_i2c_init();

    // Initialize SPI
    board_spi_init();

    // Initialize PWM
    board_pwm_init();

    return ESP_OK;
}

esp_err_t board_i2c_init(void) {
    // I2C is initialized by battery_init()
    return ESP_OK;
}

esp_err_t board_spi_init(void) {
    // SPI initialization would go here when TFT driver is implemented
    ESP_LOGI(TAG, "SPI init (stub - TFT driver not implemented)");
    return ESP_OK;
}

esp_err_t board_pwm_init(void) {
    // PWM initialization is done by display_init() and vibration_init()
    return ESP_OK;
}

esp_err_t board_gpio_init(void) {
    // Configure GPIO pins
    // Most pins are configured by their respective modules
    return ESP_OK;
}

const char* board_get_revision(void) {
    return BOARD_REVISION;
}

// ============================================================================
// APPLICATION ENTRY POINT
// ============================================================================

void app_main(void) {
    ESP_LOGI(TAG, "QuNav firmware starting...");

    // Initialize NVS
    esp_err_t rc = nvs_flash_init();
    if (rc == ESP_ERR_NVS_NO_FREE_PAGES || rc == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_LOGW(TAG, "NVS flash needs erase");
        ESP_ERROR_CHECK(nvs_flash_erase());
        rc = nvs_flash_init();
    }
    ESP_ERROR_CHECK(rc);

    // Create event group
    s_event_group = xEventGroupCreate();
    if (!s_event_group) {
        ESP_LOGE(TAG, "Failed to create event group");
        return;
    }

    // Initialize board hardware
    board_init();

    // Initialize display
    rc = display_init();
    if (rc != ESP_OK) {
        ESP_LOGE(TAG, "Display init failed: %d", rc);
    }

    // Initialize battery
    rc = battery_init(battery_state_callback);
    if (rc != ESP_OK) {
        ESP_LOGE(TAG, "Battery init failed: %d", rc);
    }

    // Initialize vibration
    rc = vibration_init();
    if (rc != ESP_OK) {
        ESP_LOGW(TAG, "Vibration init failed: %d", rc);
    }

    // Initialize BLE service
    ble_callbacks_t ble_callbacks = {
        .on_navigation = ble_navigation_callback,
        .on_configuration = ble_config_callback,
        .on_connection_change = ble_connection_callback,
        .on_ack_timeout = ble_ack_timeout_callback,
        .on_error = ble_error_callback,
    };

    rc = ble_service_init(&ble_callbacks);
    if (rc != ESP_OK) {
        ESP_LOGE(TAG, "BLE init failed: %d", rc);
        display_show_error("BLE Init Failed");
        return;
    }

    // Start BLE advertising
    ble_service_start_advertising();

    // Create timers
    const esp_timer_create_args_t heartbeat_args = {
        .callback = heartbeat_timer_callback,
        .name = "heartbeat",
    };
    esp_timer_create(&heartbeat_args, &s_heartbeat_timer);

    const esp_timer_create_args_t status_args = {
        .callback = status_timer_callback,
        .name = "status",
    };
    esp_timer_create(&status_args, &s_status_timer);

    const esp_timer_create_args_t battery_args = {
        .callback = battery_timer_callback,
        .name = "battery",
    };
    esp_timer_create(&battery_args, &s_battery_timer);

    // Start battery polling timer
    esp_timer_start_periodic(s_battery_timer, BATTERY_POLL_INTERVAL_MS * 1000);

    // Create main task
    xTaskCreate(main_task, "main", 4096, NULL, 5, NULL);

    // ============================================================================
// BUTTON CALLBACK
// ============================================================================

static void button_event_callback(button_id_t btn_id, button_event_t event, uint32_t duration_ms) {
    ESP_LOGI(TAG, "Button event: btn=%d, event=%d, duration=%lu ms", btn_id, event, duration_ms);

    switch (btn_id) {
        case BTN_ID_POWER:
            if (event == BTN_EVENT_SHORT_PRESS) {
                // Toggle display power
                const display_driver_t *drv = display_get_driver();
                if (drv) {
                    static bool display_on = true;
                    display_on = !display_on;
                    drv->set_power(display_on);
                }
            } else if (event == BTN_EVENT_LONG_PRESS) {
                // Long press: disconnect BLE or shutdown
                if (ble_service_is_connected()) {
                    ble_service_disconnect();
                } else {
                    // Trigger shutdown
                    xEventGroupSetBits(s_event_group, EVENT_SHUTDOWN);
                }
            }
            break;

        case BTN_ID_PREV:
            if (event == BTN_EVENT_SHORT_PRESS) {
                // Decrease brightness
                if (s_brightness > 10) {
                    s_brightness -= 10;
                    display_set_brightness(s_brightness);
                }
            }
            break;

        case BTN_ID_NEXT:
            if (event == BTN_EVENT_SHORT_PRESS) {
                // Increase brightness
                if (s_brightness < 100) {
                    s_brightness += 10;
                    display_set_brightness(s_brightness);
                }
            } else if (event == BTN_EVENT_LONG_PRESS &&
                       !ble_service_is_connected()) {
                // Physical-presence owner recovery; window is short and
                // pairing passkey is shown only on the device display.
                esp_err_t pairing_rc = ble_service_open_pairing_window();
                if (pairing_rc != ESP_OK) {
                    ESP_LOGW(TAG, "Could not open local pairing window: %s",
                             esp_err_to_name(pairing_rc));
                }
            }
            break;

        default:
            break;
    }
}

// ============================================================================
// APPLICATION ENTRY POINT
// ============================================================================

void app_main(void) {
    ESP_LOGI(TAG, "QuNav firmware starting...");

    // Initialize NVS
    esp_err_t rc = nvs_flash_init();
    if (rc == ESP_ERR_NVS_NO_FREE_PAGES || rc == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_LOGW(TAG, "NVS flash needs erase");
        ESP_ERROR_CHECK(nvs_flash_erase());
        rc = nvs_flash_init();
    }
    ESP_ERROR_CHECK(rc);

    // Create event group
    s_event_group = xEventGroupCreate();
    if (!s_event_group) {
        ESP_LOGE(TAG, "Failed to create event group");
        return;
    }

    // Initialize board hardware
    board_init();

    // Initialize display
    rc = display_init();
    if (rc != ESP_OK) {
        ESP_LOGE(TAG, "Display init failed: %d", rc);
    }

    // Initialize battery
    rc = battery_init(battery_state_callback);
    if (rc != ESP_OK) {
        ESP_LOGE(TAG, "Battery init failed: %d", rc);
    }

    // Initialize vibration
    rc = vibration_init();
    if (rc != ESP_OK) {
        ESP_LOGW(TAG, "Vibration init failed: %d", rc);
    }

    // Initialize buttons
    rc = buttons_init(button_event_callback);
    if (rc != ESP_OK) {
        ESP_LOGW(TAG, "Buttons init failed: %d", rc);
    }

    // Initialize BLE service
    ble_callbacks_t ble_callbacks = {
        .on_navigation = ble_navigation_callback,
        .on_configuration = ble_config_callback,
        .on_connection_change = ble_connection_callback,
        .on_ack_timeout = ble_ack_timeout_callback,
        .on_error = ble_error_callback,
    };

    rc = ble_service_init(&ble_callbacks);
    if (rc != ESP_OK) {
        ESP_LOGE(TAG, "BLE init failed: %d", rc);
        display_show_error("BLE Init Failed");
        return;
    }

    // Start BLE advertising
    ble_service_start_advertising();

    // Create timers
    const esp_timer_create_args_t heartbeat_args = {
        .callback = heartbeat_timer_callback,
        .name = "heartbeat",
    };
    esp_timer_create(&heartbeat_args, &s_heartbeat_timer);

    const esp_timer_create_args_t status_args = {
        .callback = status_timer_callback,
        .name = "status",
    };
    esp_timer_create(&status_args, &s_status_timer);

    const esp_timer_create_args_t battery_args = {
        .callback = battery_timer_callback,
        .name = "battery",
    };
    esp_timer_create(&battery_args, &s_battery_timer);

    // Start battery polling timer
    esp_timer_start_periodic(s_battery_timer, BATTERY_POLL_INTERVAL_MS * 1000);

    // Create main task
    xTaskCreate(main_task, "main", 4096, NULL, 5, NULL);

    ESP_LOGI(TAG, "QuNav firmware initialized, waiting for BLE connection...");
}
