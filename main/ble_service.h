/**
 * @file ble_service.h
 * @brief QuNav BLE GATT Service Implementation
 *
 * Implements the NavPod BLE service with characteristics for navigation,
 * status, ACK, configuration, and OTA (disabled).
 *
 * Service UUID: 7a4e0001-6f70-4d31-9a52-4e6176506f64
 * Navigation:   7a4e0002-6f70-4d31-9a52-4e6176506f64 (Read/Write/Notify)
 * Status:       7a4e0003-6f70-4d31-9a52-4e6176506f64 (Read/Notify)
 * ACK:          7a4e0004-6f70-4d31-9a52-4e6176506f64 (Read/Notify)
 * Config:       7a4e0005-6f70-4d31-9a52-4e6176506f64 (Write)
 * OTA:          7a4e0006-6f70-4d31-9a52-4e6176506f64 (Write) - DISABLED
 */

#pragma once

#include <stdint.h>
#include <stdbool.h>
#include "protocol.h"
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

// ============================================================================
// BLE SERVICE CONFIGURATION
// ============================================================================

// Maximum frame size for BLE MTU
#define BLE_MAX_FRAME_SIZE 247

// Maximum queued frames for serialized writes
#define BLE_MAX_QUEUE_SIZE 16

// Connection state
typedef enum {
    BLE_STATE_DISCONNECTED = 0,
    BLE_STATE_CONNECTING,
    BLE_STATE_CONNECTED,
    BLE_STATE_DISCONNECTING,
} ble_state_t;

// ============================================================================
// CALLBACKS
// ============================================================================

/**
 * @brief Navigation packet received callback
 *
 * Called when a valid navigation packet is received from the phone.
 * The nav_data structure contains the parsed navigation data.
 *
 * @param nav_data Parsed navigation data
 * @param sequence Sequence number of the received packet
 */
typedef void (*ble_nav_callback_t)(const nav_data_t *nav_data, uint8_t sequence);

/**
 * @brief Route packet received callback
 *
 * Called when a route-ahead packet (type 15) is received.
 *
 * @param route Parsed route data (heading-up polyline)
 * @param sequence Sequence number of the received packet
 */
typedef void (*ble_route_callback_t)(const route_data_t *route, uint8_t sequence);

/**
 * @brief Configuration packet received callback
 *
 * Called when a configuration packet is received.
 *
 * @param config Parsed configuration data
 * @param sequence Sequence number of the received packet
 */
typedef void (*ble_config_callback_t)(const config_data_t *config, uint8_t sequence);

/**
 * @brief Connection state change callback
 *
 * @param state New connection state
 */
typedef void (*ble_connection_callback_t)(ble_state_t state);

/**
 * @brief ACK timeout callback
 *
 * Called when an ACK is not received within timeout.
 *
 * @param sequence Sequence number of the unacknowledged packet
 * @param retries Number of retries attempted
 */
typedef void (*ble_ack_timeout_callback_t)(uint8_t sequence, uint8_t retries);

/**
 * @brief Error callback
 *
 * Called when a protocol error occurs during packet reception.
 *
 * @param err Protocol error code
 * @param sequence Sequence number of the problematic packet (0xFF if unknown)
 */
typedef void (*ble_error_callback_t)(protocol_error_t err, uint8_t sequence);

// ============================================================================
// CALLBACK REGISTRATION STRUCTURE
// ============================================================================

typedef struct {
    ble_nav_callback_t on_navigation;
    ble_route_callback_t on_route;
    ble_config_callback_t on_configuration;
    ble_connection_callback_t on_connection_change;
    ble_ack_timeout_callback_t on_ack_timeout;
    ble_error_callback_t on_error;
} ble_callbacks_t;

// ============================================================================
// PUBLIC API
// ============================================================================

/**
 * @brief Initialize the BLE service
 *
 * Sets up the GATT server, registers characteristics, and starts advertising.
 *
 * @param callbacks Callback functions for events
 * @return ESP_OK on success, error code on failure
 */
esp_err_t ble_service_init(const ble_callbacks_t *callbacks);

/**
 * @brief Start BLE advertising
 *
 * @return ESP_OK on success, error code on failure
 */
esp_err_t ble_service_start_advertising(void);

/**
 * Open a short, physical-presence pairing/recovery window. Call only from a
 * confirmed local button action. This clears stored bonds so an owner who used
 * Forget can pair again; the user must enter the passkey shown on the display.
 */
esp_err_t ble_service_open_pairing_window(void);

/**
 * @brief Stop BLE advertising
 *
 * @return ESP_OK on success, error code on failure
 */
esp_err_t ble_service_stop_advertising(void);

/**
 * @brief Get current connection state
 *
 * @return Current BLE connection state
 */
ble_state_t ble_service_get_state(void);

/**
 * @brief Send navigation ACK
 *
 * Sends an ACK packet for a received navigation packet.
 * This is called automatically when a navigation packet is received.
 *
 * @param sequence Sequence number to acknowledge
 * @param accepted true = accepted, false = rejected
 * @return ESP_OK on success, error code on failure
 */
esp_err_t ble_service_send_ack(uint8_t sequence, bool accepted);

/**
 * @brief Send battery status notification
 *
 * Notifies the connected phone of the device battery level.
 *
 * @param battery_pct Battery percentage (0-100)
 * @return ESP_OK on success, error code on failure
 */
esp_err_t ble_service_send_battery(uint8_t battery_pct);

/**
 * @brief Send status notification
 *
 * Notifies the connected phone of device status.
 *
 * @param status Status data
 * @return ESP_OK on success, error code on failure
 */
esp_err_t ble_service_send_status(const status_data_t *status);

/**
 * @brief Send heartbeat notification
 *
 * Sends a heartbeat packet to maintain connection.
 *
 * @return ESP_OK on success, error code on failure
 */
esp_err_t ble_service_send_heartbeat(void);

/**
 * @brief Send firmware version notification
 *
 * Sends the firmware version string.
 *
 * @return ESP_OK on success, error code on failure
 */
esp_err_t ble_service_send_firmware_version(void);

/**
 * @brief Queue a frame for serialized transmission
 *
 * Frames are sent in order with ACK waiting.
 *
 * @param frame Frame data to send
 * @param frame_len Frame length
 * @param sequence Sequence number
 * @param wait_for_ack true = wait for ACK, false = fire and forget
 * @return ESP_OK on success, error code on failure
 */
esp_err_t ble_service_queue_frame(const uint8_t *frame, uint16_t frame_len,
                                  uint8_t sequence, bool wait_for_ack);

/**
 * @brief Get current MTU size
 *
 * @return Negotiated MTU size
 */
uint16_t ble_service_get_mtu(void);

/**
 * @brief Get connected device address
 *
 * @param addr Output buffer (6 bytes)
 * @return ESP_OK on success, error code on failure
 */
esp_err_t ble_service_get_peer_addr(uint8_t *addr);

/**
 * @brief Disconnect from peer
 *
 * @return ESP_OK on success, error code on failure
 */
esp_err_t ble_service_disconnect(void);

/**
 * @brief Deinitialize BLE service
 *
 * Stops advertising, disconnects, and cleans up resources.
 *
 * @return ESP_OK on success, error code on failure
 */
esp_err_t ble_service_deinit(void);

/**
 * @brief Check if BLE is connected
 *
 * @return true if connected, false otherwise
 */
bool ble_service_is_connected(void);

/**
 * @brief Get number of pending frames in queue
 *
 * @return Number of frames waiting to be sent
 */
uint8_t ble_service_get_pending_count(void);

#ifdef __cplusplus
}
#endif
