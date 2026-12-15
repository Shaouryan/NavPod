/**
 * @file board_config.h
 * @brief QuNav ESP32-C6 Board Configuration
 *
 * This file defines all hardware-specific pin assignments and configuration
 * for the ESP32-C6 DevKitC-1 board with connected peripherals.
 *
 * IMPORTANT: All pin assignments are PLACEHOLDERS and MUST be updated
 * once the exact hardware wiring is confirmed.
 *
 * Hardware status:
 * - ESP32-C6-DevKitC-1: CONFIRMED
 * - MAX17048 Battery Fuel Gauge: CONFIRMED (I2C address 0x36)
 * - IP5306 Power Bank Module: CONFIRMED
 * - 1.8" TFT LCD: ST7735R CONFIRMED (128x160, SPI)
 * - Vibration Motor: CONFIRMED (driven via N-channel MOSFET)
 * - Buttons: CONFIRMED (3 buttons: Power, Prev, Next)
 * - GPS: NOT PRESENT (smartphone handles all GPS/navigation)
 */

#pragma once

#include <stdint.h>
#include "driver/gpio.h"
#include "driver/i2c.h"
#include "driver/spi_master.h"
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

// ============================================================================
// BOARD IDENTIFICATION
// ============================================================================

#define BOARD_NAME "QuNav-ESP32-C6-DevKitC-1"
#define BOARD_REVISION "proto-1"

// ============================================================================
// GPIO PIN ASSIGNMENTS (PLACEHOLDERS - UPDATE WHEN WIRING CONFIRMED)
// ============================================================================

// TFT Display ST7735R (SPI) - PLACEHOLDER PINS
// TODO: Update with actual wiring once hardware is assembled
#define PIN_TFT_SCK     GPIO_NUM_NC  // SPI Clock
#define PIN_TFT_MOSI    GPIO_NUM_NC  // SPI MOSI
#define PIN_TFT_MISO    GPIO_NUM_NC  // Not used for display output
#define PIN_TFT_CS      GPIO_NUM_NC  // Chip Select
#define PIN_TFT_DC      GPIO_NUM_NC  // Data/Command
#define PIN_TFT_RST     GPIO_NUM_NC  // Reset (optional, can be NC if hardwired)
#define PIN_TFT_BL      GPIO_NUM_NC  // Backlight (PWM)

// MAX17048 Battery Fuel Gauge (I2C) - CONFIRMED
#define PIN_I2C_SDA     GPIO_NUM_NC  // I2C Data
#define PIN_I2C_SCL     GPIO_NUM_NC  // I2C Clock
#define I2C_PORT_NUM    I2C_NUM_0
#define I2C_FREQ_HZ     100000
#define MAX17048_ADDR   0x36

// Vibration Motor - driven via N-channel MOSFET
// Active HIGH on gate = motor ON
#define PIN_VIBRATION   GPIO_NUM_NC  // PWM output to MOSFET gate

// Buttons - PLACEHOLDER PINS
// Active LOW with internal pull-up (buttons connect GPIO to GND)
#define PIN_BUTTON_PWR  GPIO_NUM_NC  // Power button
#define PIN_BUTTON_PREV GPIO_NUM_NC  // Previous Page button
#define PIN_BUTTON_NEXT GPIO_NUM_NC  // Next Page button

// Button configuration
#define BUTTON_DEBOUNCE_MS       50
#define BUTTON_LONG_PRESS_MS     1000
#define BUTTON_DOUBLE_CLICK_MS   400

// GPS UART - NOT PRESENT (handled by smartphone)
#define PIN_GPS_TX      GPIO_NUM_NC
#define PIN_GPS_RX      GPIO_NUM_NC

// IP5306 Power Bank - CONFIRMED (I2C address 0x75)
// Uses same I2C bus as MAX17048
#define IP5306_ADDR     0x75

// Battery ADC (for raw voltage reading backup) - OPTIONAL
#define PIN_BATTERY_ADC ADC_CHANNEL_0  // GPIO1 on ESP32-C6

// Status LED (built-in on DevKitC-1)
#define PIN_STATUS_LED  GPIO_NUM_NC

// ============================================================================
// DISPLAY CONFIGURATION (ST7735R)
// ============================================================================

#define TFT_CONTROLLER_ST7735R

// Display dimensions
#define TFT_WIDTH       128
#define TFT_HEIGHT      160
#define TFT_ROTATION    1  // 0=portrait, 1=landscape, 2=inverted portrait, 3=inverted landscape

// Color format
#define TFT_COLOR_DEPTH 16  // RGB565
#define TFT_RGB_ORDER   0   // 0=RGB, 1=BGR (ST7735R uses RGB)

// SPI settings
#define TFT_SPI_HOST    SPI2_HOST
#define TFT_SPI_MODE    0
#define TFT_SPI_CLK_HZ  40000000  // 40 MHz max for ST7735R

// Backlight PWM
#define TFT_BL_PWM_TIMER    LEDC_TIMER_0
#define TFT_BL_PWM_CHANNEL  LEDC_CHANNEL_0
#define TFT_BL_PWM_FREQ_HZ  5000
#define TFT_BL_PWM_RES_BITS 8

// ST7735R-specific settings
#define ST7735R_GREEN_TAB       1  // Green tab variant (most common)
#define ST7735R_RED_TAB         0  // Red tab variant
#define ST7735R_BLACK_TAB       0  // Black tab variant
#define ST7735R_INVERT_COLORS   0  // Set to 1 if colors appear inverted
#define ST7735R_OFFSET_X        0  // Column offset
#define ST7735R_OFFSET_Y        0  // Row offset

// ============================================================================
// BLE CONFIGURATION
// ============================================================================

// Service UUID: 7a4e0001-6f70-4d31-9a52-4e6176506f64
#define BLE_SERVICE_UUID_BASE "7a4e0001-6f70-4d31-9a52-4e6176506f64"

// Characteristic UUIDs (base + offset)
#define BLE_NAV_UUID        "7a4e0002-6f70-4d31-9a52-4e6176506f64"
#define BLE_STATUS_UUID     "7a4e0003-6f70-4d31-9a52-4e6176506f64"
#define BLE_ACK_UUID        "7a4e0004-6f70-4d31-9a52-4e6176506f64"
#define BLE_CONFIG_UUID     "7a4e0005-6f70-4d31-9a52-4e6176506f64"
#define BLE_OTA_UUID        "7a4e0006-6f70-4d31-9a52-4e6176506f64"

// BLE device name
#define BLE_DEVICE_NAME "NavPod"

// BLE security: Just Works pairing with bonding (MITM not required for display-only device)
#define BLE_SM_IO_CAP       BLE_SM_IO_CAP_DISP_ONLY
#define BLE_SM_MITM         0
#define BLE_SM_BONDING      1
#define BLE_SM_SC           1

// Preferred MTU (negotiated)
#define BLE_PREFERRED_MTU   247

// Connection parameters
#define BLE_CONN_INTERVAL_MIN_MS  15
#define BLE_CONN_INTERVAL_MAX_MS  30
#define BLE_CONN_LATENCY          0
#define BLE_CONN_SUPERVISION_TO_MS 5000

// ============================================================================
// PROTOCOL CONFIGURATION
// ============================================================================

#define PROTOCOL_VERSION 2
#define PROTOCOL_SYNC_BYTE_1 0x4E  // 'N'
#define PROTOCOL_SYNC_BYTE_2 0x50  // 'P'

// Packet type IDs (must match Flutter app)
#define PKT_TYPE_NAVIGATION       1
#define PKT_TYPE_BATTERY          2
#define PKT_TYPE_STATUS           3
#define PKT_TYPE_HEARTBEAT        4
#define PKT_TYPE_ACKNOWLEDGEMENT  5
#define PKT_TYPE_FIRMWARE_CHUNK   6
#define PKT_TYPE_SENSOR           7
#define PKT_TYPE_CONFIGURATION    8
#define PKT_TYPE_PING             9
#define PKT_TYPE_KEEPALIVE        10
#define PKT_TYPE_PHONE_BATTERY    11
#define PKT_TYPE_FIRMWARE_VERSION 12
#define PKT_TYPE_TELEMETRY        13
#define PKT_TYPE_ALERT            14

// Maximum payload sizes
#define MAX_NAV_PAYLOAD_SIZE      64
#define MAX_FRAME_SIZE            256
#define MAX_STREET_NAME_LEN       31

// Sequence number wraparound
#define SEQUENCE_MAX              255

// ACK timeout and retry
#define ACK_TIMEOUT_MS            900
#define ACK_MAX_RETRIES           3

// CRC16-CCITT polynomial
#define CRC16_CCITT_POLY          0x1021
#define CRC16_CCITT_INIT          0xFFFF

// ============================================================================
// MANEUVER TYPES (must match Flutter app ManeuverType enum)
// ============================================================================

typedef enum {
    MANEUVER_STRAIGHT     = 0,
    MANEUVER_LEFT         = 1,
    MANEUVER_RIGHT        = 2,
    MANEUVER_SLIGHT_LEFT  = 3,
    MANEUVER_SLIGHT_RIGHT = 4,
    MANEUVER_SHARP_LEFT   = 5,
    MANEUVER_SHARP_RIGHT  = 6,
    MANEUVER_UTURN        = 7,
    MANEUVER_MERGE        = 8,
    MANEUVER_FORK         = 9,
    MANEUVER_ROUNDABOUT   = 10,
    MANEUVER_ARRIVE       = 11,
    MANEUVER_DEPART       = 12,
    MANEUVER_UNKNOWN      = 255
} maneuver_type_t;

// ============================================================================
// NAVIGATION STATE (must match Flutter app NavigationState enum)
// ============================================================================

typedef enum {
    NAV_STATE_IDLE        = 0,
    NAV_STATE_NAVIGATING  = 1,
    NAV_STATE_PAUSED      = 2,
    NAV_STATE_REROUTING   = 3,
    NAV_STATE_ARRIVED     = 4
} nav_state_t;

// ============================================================================
// ALERT FLAGS (must match Flutter app AlertFlag enum)
// ============================================================================

#define ALERT_OFF_ROUTE         (1 << 0)
#define ALERT_GPS_WEAK          (1 << 1)
#define ALERT_BLE_WEAK          (1 << 2)
#define ALERT_LOW_DEVICE_BATTERY (1 << 3)
#define ALERT_LOW_PHONE_BATTERY  (1 << 4)
#define ALERT_ARRIVING          (1 << 5)

// ============================================================================
// BATTERY CONFIGURATION
// ============================================================================

#define BATTERY_CAPACITY_MAH      2000
#define BATTERY_LOW_THRESHOLD_PCT 15
#define BATTERY_CRITICAL_PCT      5
#define BATTERY_VOLTAGE_MIN_MV    3000
#define BATTERY_VOLTAGE_MAX_MV    4200

// MAX17048 registers
#define MAX17048_REG_VCELL        0x02
#define MAX17048_REG_SOC          0x04
#define MAX17048_REG_MODE         0x06
#define MAX17048_REG_VERSION      0x08
#define MAX17048_REG_HIBRT        0x0A
#define MAX17048_REG_CONFIG       0x0C
#define MAX17048_REG_VALRT        0x14
#define MAX17048_REG_CRATE        0x16
#define MAX17048_REG_DESIGN_CAP   0x18
#define MAX17048_REG_ICHG_TERM    0x1E
#define MAX17048_REG_RCOMP        0x3A
#define MAX17048_REG_TEMPCO       0x3B
#define MAX17048_REG_CONFIG2      0x3C
#define MAX17048_REG_COMMAND      0xFE

// IP5306 registers
#define IP5306_REG_SYS_CTL0       0x00
#define IP5306_REG_SYS_CTL1       0x01
#define IP5306_REG_READ0          0x70
#define IP5306_REG_READ1          0x71
#define IP5306_REG_READ2          0x72
#define IP5306_REG_READ3          0x73

// ============================================================================
// VIBRATION CONFIGURATION (N-channel MOSFET, active HIGH)
// ============================================================================

#define VIBRATION_PWM_TIMER       LEDC_TIMER_1
#define VIBRATION_PWM_CHANNEL     LEDC_CHANNEL_1
#define VIBRATION_PWM_FREQ_HZ     2000
#define VIBRATION_PWM_RES_BITS    8
#define VIBRATION_DEFAULT_DUTY    200  // ~78% duty cycle

// Vibration patterns
#define VIBRATION_SHORT_MS        100
#define VIBRATION_MEDIUM_MS       250
#define VIBRATION_LONG_MS         500
#define VIBRATION_DOUBLE_GAP_MS   100

// ============================================================================
// TIMING CONFIGURATION
// ============================================================================

#define HEARTBEAT_INTERVAL_MS     5000
#define KEEPALIVE_INTERVAL_MS     15000
#define STATUS_REPORT_INTERVAL_MS 30000
#define BATTERY_POLL_INTERVAL_MS  10000
#define DISPLAY_UPDATE_INTERVAL_MS 100

// ============================================================================
// FIRMWARE VERSION
// ============================================================================

#define FIRMWARE_VERSION_MAJOR 1
#define FIRMWARE_VERSION_MINOR 0
#define FIRMWARE_VERSION_PATCH 0
#define FIRMWARE_VERSION_STRING "1.0.0"

// ============================================================================
// BUTTON TYPES
// ============================================================================

/**
 * @brief Button ID enumeration
 */
typedef enum {
    BTN_ID_NONE     = 0,   // No button
    BTN_ID_POWER    = 1,   // Power button
    BTN_ID_PREV     = 2,   // Previous Page button
    BTN_ID_NEXT     = 3    // Next Page button
} button_id_t;

/**
 * @brief Button event enumeration
 */
typedef enum {
    BTN_EVENT_NONE         = 0,   // No event
    BTN_EVENT_SHORT_PRESS  = 1,   // Short press (debounce time)
    BTN_EVENT_LONG_PRESS   = 2,   // Long press (> long_press_ms)
    BTN_EVENT_DOUBLE_CLICK = 3    // Double click (within double_click_ms window)
} button_event_t;

// ============================================================================
// BOARD INITIALIZATION
// ============================================================================

/**
 * @brief Initialize board-specific hardware
 * @return ESP_OK on success, error code on failure
 */
esp_err_t board_init(void);

/**
 * @brief Initialize I2C bus for MAX17048 and IP5306
 * @return ESP_OK on success, error code on failure
 */
esp_err_t board_i2c_init(void);

/**
 * @brief Initialize SPI bus for TFT display
 * @return ESP_OK on success, error code on failure
 */
esp_err_t board_spi_init(void);

/**
 * @brief Initialize PWM for backlight and vibration
 * @return ESP_OK on success, error code on failure
 */
esp_err_t board_pwm_init(void);

/**
 * @brief Initialize GPIO pins (including buttons)
 * @return ESP_OK on success, error code on failure
 */
esp_err_t board_gpio_init(void);

/**
 * @brief Get board revision string
 * @return Board revision string
 */
const char* board_get_revision(void);

/**
 * @brief Check if a GPIO pin is valid (not NC)
 * @param pin GPIO number
 * @return true if valid, false if NC
 */
static inline bool board_pin_valid(gpio_num_t pin) {
    return pin != GPIO_NUM_NC && pin < GPIO_NUM_MAX;
}

#ifdef __cplusplus
}
#endif