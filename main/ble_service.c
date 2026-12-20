/**
 * @file ble_service.c
 * @brief QuNav BLE GATT Service Implementation using NimBLE
 */

#include "ble_service.h"
#include "board_config.h"
#include "protocol.h"
#include "display.h"
#include <string.h>
#include <stdlib.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/queue.h>
#include <freertos/semphr.h>
#include <freertos/timers.h>
#include <esp_log.h>
#include <esp_system.h>
#include <esp_random.h>
#include <nimble/nimble_port.h>
#include <nimble/nimble_port_freertos.h>
#include <host/ble_hs.h>
#include <host/ble_uuid.h>
#include <host/ble_gatt.h>
#include <host/ble_store.h>
#include <services/gap/ble_svc_gap.h>
#include <services/gatt/ble_svc_gatt.h>

static const char *TAG = "BLE_SERVICE";

// ============================================================================
// UUID DEFINITIONS
// ============================================================================

// Service UUID: 7a4e0001-6f70-4d31-9a52-4e6176506f64
static const ble_uuid128_t ble_svc_uuid = BLE_UUID128_INIT(
    0x64, 0x6f, 0x50, 0x76, 0x4e, 0x52, 0x9a, 0x52,
    0x4d, 0x31, 0x6f, 0x70, 0x00, 0x01, 0x4e, 0x7a
);

// Navigation characteristic UUID: 7a4e0002-6f70-4d31-9a52-4e6176506f64
static const ble_uuid128_t ble_chr_nav_uuid = BLE_UUID128_INIT(
    0x64, 0x6f, 0x50, 0x76, 0x4e, 0x52, 0x9a, 0x52,
    0x4d, 0x31, 0x6f, 0x70, 0x00, 0x02, 0x4e, 0x7a
);

// Status characteristic UUID: 7a4e0003-6f70-4d31-9a52-4e6176506f64
static const ble_uuid128_t ble_chr_status_uuid = BLE_UUID128_INIT(
    0x64, 0x6f, 0x50, 0x76, 0x4e, 0x52, 0x9a, 0x52,
    0x4d, 0x31, 0x6f, 0x70, 0x00, 0x03, 0x4e, 0x7a
);

// ACK characteristic UUID: 7a4e0004-6f70-4d31-9a52-4e6176506f64
static const ble_uuid128_t ble_chr_ack_uuid = BLE_UUID128_INIT(
    0x64, 0x6f, 0x50, 0x76, 0x4e, 0x52, 0x9a, 0x52,
    0x4d, 0x31, 0x6f, 0x70, 0x00, 0x04, 0x4e, 0x7a
);

// Config characteristic UUID: 7a4e0005-6f70-4d31-9a52-4e6176506f64
static const ble_uuid128_t ble_chr_config_uuid = BLE_UUID128_INIT(
    0x64, 0x6f, 0x50, 0x76, 0x4e, 0x52, 0x9a, 0x52,
    0x4d, 0x31, 0x6f, 0x70, 0x00, 0x05, 0x4e, 0x7a
);

// OTA characteristic UUID: 7a4e0006-6f70-4d31-9a52-4e6176506f64 (DISABLED)
static const ble_uuid128_t ble_chr_ota_uuid = BLE_UUID128_INIT(
    0x64, 0x6f, 0x50, 0x76, 0x4e, 0x52, 0x9a, 0x52,
    0x4d, 0x31, 0x6f, 0x70, 0x00, 0x06, 0x4e, 0x7a
);

// Standard Battery Service: 0x180F
static const ble_uuid16_t ble_svc_battery_uuid = BLE_UUID16_INIT(0x180F);
static const ble_uuid16_t ble_chr_battery_level_uuid = BLE_UUID16_INIT(0x2A19);

// Standard Device Info Service: 0x180A
static const ble_uuid16_t ble_svc_device_info_uuid = BLE_UUID16_INIT(0x180A);
static const ble_uuid16_t ble_chr_firmware_version_uuid = BLE_UUID16_INIT(0x2A26);
static const ble_uuid16_t ble_chr_serial_number_uuid = BLE_UUID16_INIT(0x2A25);

// ============================================================================
// GLOBAL STATE
// ============================================================================

static ble_callbacks_t s_callbacks = {0};
static ble_state_t s_ble_state = BLE_STATE_DISCONNECTED;
static uint16_t s_conn_handle = BLE_HS_CONN_HANDLE_NONE;
static uint16_t s_nav_chr_handle = 0;
static uint16_t s_status_chr_handle = 0;
static uint16_t s_ack_chr_handle = 0;
static uint16_t s_battery_chr_handle = 0;
static uint16_t s_mtu = 23;
static uint8_t s_peer_addr[6] = {0};
static uint8_t s_own_addr_type = 0;

// ACK tracking
static uint8_t s_expected_ack_sequence = 0;
static bool s_waiting_for_ack = false;
static uint8_t s_ack_retries = 0;
static SemaphoreHandle_t s_ack_semaphore = NULL;

// Frame queue for serialized writes
typedef struct {
    uint8_t frame[BLE_MAX_FRAME_SIZE];
    uint16_t frame_len;
    uint8_t sequence;
    bool wait_for_ack;
} ble_frame_queue_item_t;

static QueueHandle_t s_frame_queue = NULL;
static TaskHandle_t s_tx_task_handle = NULL;
static bool s_tx_running = false;

// Sequence number tracking
static uint8_t s_tx_sequence = 0;
static bool s_rx_sequence_seen = false;
static uint8_t s_rx_last_sequence = 0;
static TickType_t s_rx_window_started = 0;
static uint8_t s_rx_window_count = 0;
#define BLE_RX_MAX_WRITES_PER_SECOND 20
#define BLE_PAIRING_WINDOW_SECONDS 60
static volatile bool s_pairing_window_open = false;
static volatile bool s_pairing_code_visible = false;
static uint32_t s_current_passkey = 0;
static TimerHandle_t s_pairing_window_timer = NULL;

// ============================================================================
// FORWARD DECLARATIONS
// ============================================================================

static int ble_gap_event_handler(struct ble_gap_event *event, void *arg);
static int ble_gatt_access_handler(uint16_t conn_handle, uint16_t attr_handle,
                                   struct ble_gatt_access_ctxt *ctxt, void *arg);
static void ble_tx_task(void *param);
static void ble_advertise(void);

// ============================================================================
// GATT CHARACTERISTIC ACCESS HANDLERS
// ============================================================================

static void ble_pairing_window_expired(TimerHandle_t timer) {
    (void)timer;
    s_pairing_window_open = false;
    s_pairing_code_visible = false;
    s_current_passkey = 0;
    display_show_disconnected();
}

static bool ble_rx_rate_limited(void) {
    const TickType_t now = xTaskGetTickCount();
    if ((TickType_t)(now - s_rx_window_started) >= pdMS_TO_TICKS(1000)) {
        s_rx_window_started = now;
        s_rx_window_count = 0;
    }
    if (s_rx_window_count >= BLE_RX_MAX_WRITES_PER_SECOND) return true;
    s_rx_window_count++;
    return false;
}

// Suppress duplicate/out-of-order writes within this connection. This is a
// reliability guard, not cryptographic replay protection across connections.
// 1 = fresh sequence, 0 = duplicate (ACK but do not re-apply), -1 = stale.
static int ble_rx_sequence_status(uint8_t sequence) {
    if (!s_rx_sequence_seen) {
        s_rx_sequence_seen = true;
        s_rx_last_sequence = sequence;
        return 1;
    }
    if (sequence == s_rx_last_sequence) return 0;
    if (!protocol_sequence_newer(sequence, s_rx_last_sequence)) return -1;
    s_rx_last_sequence = sequence;
    return 1;
}

static int ble_chr_nav_access(uint16_t conn_handle, uint16_t attr_handle,
                              struct ble_gatt_access_ctxt *ctxt, void *arg) {
    switch (ctxt->op) {
        case BLE_GATT_ACCESS_OP_WRITE_CHR: {
            if (ble_rx_rate_limited()) return BLE_ATT_ERR_INSUFFICIENT_RES;
            // Validate length
            if (OS_MBUF_PKTLEN(ctxt->om) < PROTOCOL_MIN_FRAME_SIZE) {
                if (s_callbacks.on_error) {
                    s_callbacks.on_error(PROTO_ERR_INVALID_LENGTH, 0xFF);
                }
                return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
            }

            // Copy data to flat buffer
            uint8_t buffer[BLE_MAX_FRAME_SIZE];
            uint16_t len = OS_MBUF_PKTLEN(ctxt->om);
            if (len > sizeof(buffer)) {
                if (s_callbacks.on_error) {
                    s_callbacks.on_error(PROTO_ERR_PAYLOAD_TOO_LONG, 0xFF);
                }
                return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
            }
            if (os_mbuf_copydata(ctxt->om, 0, len, buffer) != 0) {
                return BLE_ATT_ERR_UNLIKELY;
            }

            // Decode frame
            frame_t frame;
            int err = protocol_decode_frame(buffer, len, &frame);
            if (err != PROTO_ERR_NONE) {
                ESP_LOGW(TAG, "Navigation frame decode error: %s", protocol_error_str(err));
                if (s_callbacks.on_error) {
                    s_callbacks.on_error(err, buffer[5]);
                }
                // Send negative ACK
                ble_service_send_ack(buffer[5], false);
                return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
            }

            // Process navigation data
            if (frame.type == PKT_TYPE_NAVIGATION) {
                nav_data_t nav_data;
                err = protocol_decode_navigation(&frame, &nav_data);
                if (err != PROTO_ERR_NONE) {
                    ESP_LOGW(TAG, "Navigation data decode error: %s", protocol_error_str(err));
                    if (s_callbacks.on_error) {
                        s_callbacks.on_error(err, frame.sequence);
                    }
                    ble_service_send_ack(frame.sequence, false);
                    return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
                }

                const int sequence_status = ble_rx_sequence_status(frame.sequence);
                if (sequence_status <= 0) {
                    if (sequence_status < 0) {
                        ESP_LOGW(TAG, "Rejecting stale navigation sequence");
                        ble_service_send_ack(frame.sequence, false);
                        return BLE_ATT_ERR_UNLIKELY;
                    }
                    // Lost ACK retry: confirm receipt without reapplying data.
                    ble_service_send_ack(frame.sequence, true);
                    return 0;
                }

                // Send ACK
                ble_service_send_ack(frame.sequence, true);

                // Invoke callback
                if (s_callbacks.on_navigation) {
                    s_callbacks.on_navigation(&nav_data, frame.sequence);
                }
            } else if (frame.type == PKT_TYPE_ROUTE) {
                route_data_t route_data;
                err = protocol_decode_route(&frame, &route_data);
                if (err != PROTO_ERR_NONE) {
                    ESP_LOGW(TAG, "Route data decode error: %s", protocol_error_str(err));
                    ble_service_send_ack(frame.sequence, false);
                    return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
                }

                const int route_seq_status = ble_rx_sequence_status(frame.sequence);
                if (route_seq_status <= 0) {
                    if (route_seq_status < 0) {
                        ESP_LOGW(TAG, "Rejecting stale route sequence");
                        ble_service_send_ack(frame.sequence, false);
                        return BLE_ATT_ERR_UNLIKELY;
                    }
                    // Lost ACK retry: confirm receipt without reapplying data.
                    ble_service_send_ack(frame.sequence, true);
                    return 0;
                }

                ble_service_send_ack(frame.sequence, true);
                if (s_callbacks.on_route) {
                    s_callbacks.on_route(&route_data, frame.sequence);
                }
            } else if (frame.type == PKT_TYPE_CONFIGURATION) {
                config_data_t config;
                err = protocol_decode_configuration(&frame, &config);
                if (err != PROTO_ERR_NONE) {
                    ble_service_send_ack(frame.sequence, false);
                    return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
                }

                const int sequence_status = ble_rx_sequence_status(frame.sequence);
                if (sequence_status <= 0) {
                    if (sequence_status < 0) {
                        ESP_LOGW(TAG, "Rejecting stale configuration sequence");
                        ble_service_send_ack(frame.sequence, false);
                        return BLE_ATT_ERR_UNLIKELY;
                    }
                    ble_service_send_ack(frame.sequence, true);
                    return 0;
                }
                ble_service_send_ack(frame.sequence, true);
                if (s_callbacks.on_configuration) {
                    s_callbacks.on_configuration(&config, frame.sequence);
                }
            } else if (frame.type == PKT_TYPE_PING || frame.type == PKT_TYPE_KEEPALIVE) {
                // Just ACK pings and keepalives
                const int sequence_status = ble_rx_sequence_status(frame.sequence);
                if (sequence_status <= 0) {
                    if (sequence_status < 0) {
                        ble_service_send_ack(frame.sequence, false);
                        return BLE_ATT_ERR_UNLIKELY;
                    }
                    ble_service_send_ack(frame.sequence, true);
                    return 0;
                }
                ble_service_send_ack(frame.sequence, true);
            } else if (frame.type == PKT_TYPE_HEARTBEAT) {
                const int sequence_status = ble_rx_sequence_status(frame.sequence);
                if (sequence_status <= 0) {
                    if (sequence_status < 0) {
                        ble_service_send_ack(frame.sequence, false);
                        return BLE_ATT_ERR_UNLIKELY;
                    }
                    ble_service_send_ack(frame.sequence, true);
                    return 0;
                }
                ble_service_send_ack(frame.sequence, true);
            } else if (frame.type == PKT_TYPE_FIRMWARE_CHUNK) {
                // OTA is disabled - reject
                ESP_LOGW(TAG, "OTA is disabled, rejecting firmware chunk");
                ble_service_send_ack(frame.sequence, false);
                if (s_callbacks.on_error) {
                    s_callbacks.on_error(PROTO_ERR_INVALID_TYPE, frame.sequence);
                }
                return BLE_ATT_ERR_REQ_NOT_SUPPORTED;
            } else {
                // Unknown packet type - reject
                ble_service_send_ack(frame.sequence, false);
                if (s_callbacks.on_error) {
                    s_callbacks.on_error(PROTO_ERR_INVALID_TYPE, frame.sequence);
                }
                return BLE_ATT_ERR_REQ_NOT_SUPPORTED;
            }

            return 0;
        }

        case BLE_GATT_ACCESS_OP_READ_CHR: {
            // Return last known navigation state (or empty)
            // For now, return empty
            static const uint8_t empty[] = {0};
            return os_mbuf_append(ctxt->om, empty, 1);
        }

        default:
            return BLE_ATT_ERR_UNLIKELY;
    }
}

static int ble_chr_status_access(uint16_t conn_handle, uint16_t attr_handle,
                                 struct ble_gatt_access_ctxt *ctxt, void *arg) {
    if (ctxt->op == BLE_GATT_ACCESS_OP_READ_CHR) {
        // Return empty status for now
        static const uint8_t empty[] = {0};
        return os_mbuf_append(ctxt->om, empty, 1);
    }
    return BLE_ATT_ERR_UNLIKELY;
}

static int ble_chr_ack_access(uint16_t conn_handle, uint16_t attr_handle,
                              struct ble_gatt_access_ctxt *ctxt, void *arg) {
    if (ctxt->op == BLE_GATT_ACCESS_OP_READ_CHR) {
        // Return last ACK status
        static const uint8_t empty[] = {0};
        return os_mbuf_append(ctxt->om, empty, 1);
    }
    return BLE_ATT_ERR_UNLIKELY;
}

static int ble_chr_config_access(uint16_t conn_handle, uint16_t attr_handle,
                                 struct ble_gatt_access_ctxt *ctxt, void *arg) {
    if (ctxt->op == BLE_GATT_ACCESS_OP_WRITE_CHR) {
        if (ble_rx_rate_limited()) return BLE_ATT_ERR_INSUFFICIENT_RES;
        // Handle configuration writes
        uint8_t buffer[64];
        uint16_t len = OS_MBUF_PKTLEN(ctxt->om);
        if (len == 0 || len > sizeof(buffer)) return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
        if (os_mbuf_copydata(ctxt->om, 0, len, buffer) != 0)
            return BLE_ATT_ERR_UNLIKELY;

        // Try to decode as frame
        frame_t frame;
        int err = protocol_decode_frame(buffer, len, &frame);
        if (err == PROTO_ERR_NONE && frame.type == PKT_TYPE_CONFIGURATION) {
            config_data_t config;
            err = protocol_decode_configuration(&frame, &config);
            if (err == PROTO_ERR_NONE) {
                const int sequence_status = ble_rx_sequence_status(frame.sequence);
                if (sequence_status <= 0) {
                    if (sequence_status < 0) {
                        ESP_LOGW(TAG, "Rejecting stale configuration sequence");
                        ble_service_send_ack(frame.sequence, false);
                        return BLE_ATT_ERR_UNLIKELY;
                    }
                    ble_service_send_ack(frame.sequence, true);
                    return 0;
                }
                ble_service_send_ack(frame.sequence, true);
                if (s_callbacks.on_configuration) {
                    s_callbacks.on_configuration(&config, frame.sequence);
                }
                return 0;
            }
        }

        // Reject malformed, unframed and wrong-type configuration writes.
        return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
    }
    return BLE_ATT_ERR_UNLIKELY;
}

static int ble_chr_ota_access(uint16_t conn_handle, uint16_t attr_handle,
                              struct ble_gatt_access_ctxt *ctxt, void *arg) {
    // OTA is disabled - always reject
    ESP_LOGW(TAG, "OTA access attempted but OTA is disabled");
    return BLE_ATT_ERR_REQ_NOT_SUPPORTED;
}

static int ble_chr_battery_level_access(uint16_t conn_handle, uint16_t attr_handle,
                                        struct ble_gatt_access_ctxt *ctxt, void *arg) {
    if (ctxt->op == BLE_GATT_ACCESS_OP_READ_CHR) {
        // Return battery level (0-100)
        static uint8_t battery = 100;  // Default to full
        return os_mbuf_append(ctxt->om, &battery, 1);
    }
    return BLE_ATT_ERR_UNLIKELY;
}

static int ble_chr_firmware_version_access(uint16_t conn_handle, uint16_t attr_handle,
                                           struct ble_gatt_access_ctxt *ctxt, void *arg) {
    if (ctxt->op == BLE_GATT_ACCESS_OP_READ_CHR) {
        const char *version = FIRMWARE_VERSION_STRING;
        return os_mbuf_append(ctxt->om, version, strlen(version));
    }
    return BLE_ATT_ERR_UNLIKELY;
}

static int ble_chr_serial_number_access(uint16_t conn_handle, uint16_t attr_handle,
                                        struct ble_gatt_access_ctxt *ctxt, void *arg) {
    if (ctxt->op == BLE_GATT_ACCESS_OP_READ_CHR) {
        const char *serial = "QUNAV-001";
        return os_mbuf_append(ctxt->om, serial, strlen(serial));
    }
    return BLE_ATT_ERR_UNLIKELY;
}

// ============================================================================
// GATT SERVICE DEFINITION
// ============================================================================

static const struct ble_gatt_svc_def ble_svc_defs[] = {
    // Custom NavPod Service
    {
        .type = BLE_GATT_SVC_TYPE_PRIMARY,
        .uuid = &ble_svc_uuid.u,
        .characteristics = (struct ble_gatt_chr_def[]) {
            {
                // Navigation characteristic
                .uuid = &ble_chr_nav_uuid.u,
                .access_cb = ble_chr_nav_access,
                .val_handle = &s_nav_chr_handle,
                .flags = BLE_GATT_CHR_F_READ | BLE_GATT_CHR_F_WRITE |
                         BLE_GATT_CHR_F_READ_ENC | BLE_GATT_CHR_F_WRITE_ENC |
                         BLE_GATT_CHR_F_READ_AUTHEN | BLE_GATT_CHR_F_WRITE_AUTHEN |
                         BLE_GATT_CHR_F_NOTIFY | BLE_GATT_CHR_F_INDICATE,
            },
            {
                // Status characteristic
                .uuid = &ble_chr_status_uuid.u,
                .access_cb = ble_chr_status_access,
                .val_handle = &s_status_chr_handle,
                .flags = BLE_GATT_CHR_F_READ | BLE_GATT_CHR_F_READ_ENC |
                         BLE_GATT_CHR_F_READ_AUTHEN | BLE_GATT_CHR_F_NOTIFY |
                         BLE_GATT_CHR_F_INDICATE,
            },
            {
                // ACK characteristic
                .uuid = &ble_chr_ack_uuid.u,
                .access_cb = ble_chr_ack_access,
                .val_handle = &s_ack_chr_handle,
                .flags = BLE_GATT_CHR_F_READ | BLE_GATT_CHR_F_READ_ENC |
                         BLE_GATT_CHR_F_READ_AUTHEN | BLE_GATT_CHR_F_NOTIFY |
                         BLE_GATT_CHR_F_INDICATE,
            },
            {
                // Configuration characteristic
                .uuid = &ble_chr_config_uuid.u,
                .access_cb = ble_chr_config_access,
                .flags = BLE_GATT_CHR_F_WRITE | BLE_GATT_CHR_F_WRITE_ENC |
                         BLE_GATT_CHR_F_WRITE_AUTHEN,
            },
            {
                // OTA characteristic (disabled but registered for discovery)
                .uuid = &ble_chr_ota_uuid.u,
                .access_cb = ble_chr_ota_access,
                .flags = BLE_GATT_CHR_F_WRITE | BLE_GATT_CHR_F_WRITE_ENC |
                         BLE_GATT_CHR_F_WRITE_AUTHEN,
            },
            { 0 }  // Terminator
        },
    },
    // Standard Battery Service
    {
        .type = BLE_GATT_SVC_TYPE_PRIMARY,
        .uuid = &ble_svc_battery_uuid.u,
        .characteristics = (struct ble_gatt_chr_def[]) {
            {
                .uuid = &ble_chr_battery_level_uuid.u,
                .access_cb = ble_chr_battery_level_access,
                .val_handle = &s_battery_chr_handle,
                .flags = BLE_GATT_CHR_F_READ | BLE_GATT_CHR_F_READ_ENC |
                         BLE_GATT_CHR_F_READ_AUTHEN | BLE_GATT_CHR_F_NOTIFY,
            },
            { 0 }
        },
    },
    // Standard Device Info Service
    {
        .type = BLE_GATT_SVC_TYPE_PRIMARY,
        .uuid = &ble_svc_device_info_uuid.u,
        .characteristics = (struct ble_gatt_chr_def[]) {
            {
                .uuid = &ble_chr_firmware_version_uuid.u,
                .access_cb = ble_chr_firmware_version_access,
                .flags = BLE_GATT_CHR_F_READ | BLE_GATT_CHR_F_READ_ENC |
                         BLE_GATT_CHR_F_READ_AUTHEN,
            },
            {
                .uuid = &ble_chr_serial_number_uuid.u,
                .access_cb = ble_chr_serial_number_access,
                .flags = BLE_GATT_CHR_F_READ | BLE_GATT_CHR_F_READ_ENC |
                         BLE_GATT_CHR_F_READ_AUTHEN,
            },
            { 0 }
        },
    },
    { 0 }  // Terminator
};

// ============================================================================
// ADVERTISING DATA
// ============================================================================

static void ble_advertise(void) {
    struct ble_hs_adv_fields fields;
    memset(&fields, 0, sizeof(fields));

    fields.flags = BLE_HS_ADV_F_DISC_GEN | BLE_HS_ADV_F_BREDR_UNSUP;
    fields.tx_pwr_lvl_is_present = 1;
    fields.tx_pwr_lvl = BLE_HS_ADV_TX_PWR_LVL_AUTO;

    fields.name = (uint8_t *)BLE_DEVICE_NAME;
    fields.name_len = strlen(BLE_DEVICE_NAME);
    fields.name_is_complete = 1;

    fields.uuids128 = (ble_uuid128_t[]) { ble_svc_uuid };
    fields.num_uuids128 = 1;
    fields.uuids128_is_complete = 1;

    int rc = ble_gap_adv_set_fields(&fields);
    if (rc != 0) {
        ESP_LOGE(TAG, "Error setting advertisement data: %d", rc);
        return;
    }

    struct ble_gap_adv_params adv_params;
    memset(&adv_params, 0, sizeof(adv_params));
    adv_params.conn_mode = BLE_GAP_CONN_MODE_UND;
    adv_params.disc_mode = BLE_GAP_DISC_MODE_GEN;
    adv_params.itvl_min = BLE_GAP_ADV_ITVL_MS(30);
    adv_params.itvl_max = BLE_GAP_ADV_ITVL_MS(60);
    adv_params.channel_map = BLE_GAP_ADV_DFLT_CHANNEL_MAP;
    adv_params.filter_policy = BLE_HCI_ADV_FILT_NONE;
    adv_params.high_duty_cycle = 0;

    rc = ble_gap_adv_start(s_own_addr_type, NULL, BLE_HS_FOREVER,
                           &adv_params, ble_gap_event_handler, NULL);
    if (rc != 0) {
        ESP_LOGE(TAG, "Error enabling advertisement: %d", rc);
    }
}

// ============================================================================
// GAP EVENT HANDLER
// ============================================================================

static int ble_gap_event_handler(struct ble_gap_event *event, void *arg) {
    switch (event->type) {
        case BLE_GAP_EVENT_CONNECT:
            if (event->connect.status == 0) {
                s_conn_handle = event->connect.conn_handle;
                s_rx_window_started = xTaskGetTickCount();
                s_rx_window_count = 0;
                s_rx_sequence_seen = false;
                s_rx_last_sequence = 0;
                s_ble_state = BLE_STATE_CONNECTING;
                ESP_LOGI(TAG, "BLE link established; starting encrypted bonding");
                int sec_rc = ble_gap_security_initiate(s_conn_handle);
                if (sec_rc != 0) {
                    ESP_LOGW(TAG, "Security initiation failed: %d", sec_rc);
                    ble_gap_terminate(s_conn_handle, BLE_ERR_AUTH_FAIL);
                }
            } else {
                ESP_LOGW(TAG, "Connection failed, status=%d", event->connect.status);
                ble_advertise();
            }
            break;

        case BLE_GAP_EVENT_DISCONNECT:
            s_pairing_code_visible = false;
            s_current_passkey = 0;
            ESP_LOGI(TAG, "Disconnected, reason=%d", event->disconnect.reason);
            s_conn_handle = BLE_HS_CONN_HANDLE_NONE;
            s_rx_sequence_seen = false;
            s_rx_last_sequence = 0;
            s_ble_state = BLE_STATE_DISCONNECTED;
            if (s_callbacks.on_connection_change) {
                s_callbacks.on_connection_change(BLE_STATE_DISCONNECTED);
            }
            ble_advertise();
            break;

        case BLE_GAP_EVENT_ADV_COMPLETE:
            ESP_LOGI(TAG, "Advertisement complete");
            ble_advertise();
            break;

        case BLE_GAP_EVENT_ENC_CHANGE: {
            struct ble_gap_conn_desc desc;
            int rc = ble_gap_conn_find(event->enc_change.conn_handle, &desc);
            if (event->enc_change.status != 0 || rc != 0 ||
                !desc.sec_state.encrypted || !desc.sec_state.bonded ||
                !desc.sec_state.authenticated) {
                ESP_LOGW(TAG, "Encrypted BLE session not established; disconnecting");
                ble_gap_terminate(event->enc_change.conn_handle, BLE_ERR_AUTH_FAIL);
                break;
            }
            s_conn_handle = event->enc_change.conn_handle;
            const bool newly_paired = s_pairing_window_open;
            s_pairing_window_open = false;
            s_pairing_code_visible = false;
            s_current_passkey = 0;
            if (s_pairing_window_timer) xTimerStop(s_pairing_window_timer, 0);
            if (newly_paired) display_show_pairing_complete();
            memcpy(s_peer_addr, desc.peer_id_addr.val, 6);
            s_ble_state = BLE_STATE_CONNECTED;
            ESP_LOGI(TAG, "Encrypted bonded BLE session established");
            if (s_callbacks.on_connection_change) {
                s_callbacks.on_connection_change(BLE_STATE_CONNECTED);
            }
            break;
        }

        case BLE_GAP_EVENT_MTU:
            s_mtu = event->mtu.value;
            ESP_LOGI(TAG, "MTU updated to %d", s_mtu);
            break;

        case BLE_GAP_EVENT_SUBSCRIBE:
            ESP_LOGI(TAG, "Subscribe event: conn_handle=%d attr_handle=%d "
                     "cur_notify=%d cur_indicate=%d",
                     event->subscribe.conn_handle, event->subscribe.attr_handle,
                     event->subscribe.cur_notify, event->subscribe.cur_indicate);
            break;

        case BLE_GAP_EVENT_PASSKEY_ACTION: {
            // No pairing is accepted outside the locally opened window. The
            // passkey is shown only on the NavPod display, never logged.
            if (!s_pairing_window_open ||
                event->passkey.params.action != BLE_SM_IOACT_DISP) {
                ble_gap_terminate(event->passkey.conn_handle, BLE_ERR_AUTH_FAIL);
                break;
            }
            struct ble_sm_io io = {0};
            io.action = BLE_SM_IOACT_DISP;
            io.passkey = 100000U + (esp_random() % 900000U);
            s_current_passkey = io.passkey;
            s_pairing_code_visible = true;
            if (display_show_pairing_prompt(true, s_current_passkey,
                                            BLE_PAIRING_WINDOW_SECONDS) != ESP_OK) {
                s_pairing_code_visible = false;
                s_current_passkey = 0;
                ble_gap_terminate(event->passkey.conn_handle, BLE_ERR_AUTH_FAIL);
                break;
            }
            int rc = ble_sm_inject_io(event->passkey.conn_handle, &io);
            if (rc != 0) {
                s_pairing_code_visible = false;
                s_current_passkey = 0;
                ble_gap_terminate(event->passkey.conn_handle, BLE_ERR_AUTH_FAIL);
            }
            break;
        }

        case BLE_GAP_EVENT_REPEAT_PAIRING:
            // Do not let a peer-triggered retry erase or replace an owner bond.
            // A deliberate local recovery clears bonds before opening the
            // time-limited window. Returning IGNORE preserves the old bond.
            return BLE_GAP_REPEAT_PAIRING_IGNORE;

        case BLE_GAP_EVENT_AUTHORIZE:
            // No attribute-level application authorization is implemented.
            event->authorize.out_response = BLE_GAP_AUTHORIZE_REJECT;
            break;

        default:
            break;
    }
    return 0;
}

// ============================================================================
// TX TASK (Serialized frame transmission with ACK handling)
// ============================================================================

static void ble_tx_task(void *param) {
    ble_frame_queue_item_t item;

    while (s_tx_running) {
        if (xQueueReceive(s_frame_queue, &item, pdMS_TO_TICKS(1000)) == pdTRUE) {
            if (s_conn_handle == BLE_HS_CONN_HANDLE_NONE) {
                ESP_LOGW(TAG, "Dropping frame, not connected");
                continue;
            }

            // Send frame via notification
            struct os_mbuf *om = ble_hs_mbuf_from_flat(item.frame, item.frame_len);
            if (!om) {
                ESP_LOGE(TAG, "Failed to allocate mbuf for TX");
                continue;
            }

            // Select characteristic based on packet type
            uint16_t chr_handle = s_nav_chr_handle;
            if (item.frame_len > PROTOCOL_HEADER_SIZE) {
                uint8_t type = item.frame[3];
                if (type == PKT_TYPE_ACKNOWLEDGEMENT) {
                    chr_handle = s_ack_chr_handle;
                } else if (type == PKT_TYPE_STATUS || type == PKT_TYPE_BATTERY) {
                    chr_handle = s_status_chr_handle;
                }
            }

            // Send notification
            int rc = ble_gatts_notify_custom(s_conn_handle, chr_handle, om);
            if (rc != 0) {
                ESP_LOGW(TAG, "TX failed: %d", rc);
            }

            // If waiting for ACK, set up timeout
            if (item.wait_for_ack) {
                s_waiting_for_ack = true;
                s_expected_ack_sequence = item.sequence;
                s_ack_retries = 0;

                // Wait for ACK with timeout
                TickType_t start = xTaskGetTickCount();
                while (s_waiting_for_ack &&
                       (xTaskGetTickCount() - start) < pdMS_TO_TICKS(ACK_TIMEOUT_MS)) {
                    vTaskDelay(pdMS_TO_TICKS(10));
                }

                if (s_waiting_for_ack) {
                    // ACK timeout
                    s_waiting_for_ack = false;
                    ESP_LOGW(TAG, "ACK timeout for sequence %d", item.sequence);
                    if (s_callbacks.on_ack_timeout) {
                        s_callbacks.on_ack_timeout(item.sequence, s_ack_retries);
                    }
                }
            }

            vTaskDelay(pdMS_TO_TICKS(10));  // Small delay between frames
        }
    }

    vTaskDelete(NULL);
}

// ============================================================================
// PUBLIC API IMPLEMENTATION
// ============================================================================

static void ble_host_task(void *param) {
    nimble_port_run();
    nimble_port_freertos_deinit();
}

esp_err_t ble_service_init(const ble_callbacks_t *callbacks) {
    if (callbacks) {
        memcpy(&s_callbacks, callbacks, sizeof(ble_callbacks_t));
    }

    // Create frame queue
    s_frame_queue = xQueueCreate(BLE_MAX_QUEUE_SIZE, sizeof(ble_frame_queue_item_t));
    if (!s_frame_queue) {
        return ESP_ERR_NO_MEM;
    }

    // Create ACK semaphore
    s_ack_semaphore = xSemaphoreCreateBinary();
    if (!s_ack_semaphore) {
        vQueueDelete(s_frame_queue);
        return ESP_ERR_NO_MEM;
    }

    // Initialize the ESP BLE controller, HCI transport, and NimBLE host.
    esp_err_t rc = nimble_port_init();
    if (rc != ESP_OK) {
        ESP_LOGE(TAG, "NimBLE init failed: %d", rc);
        return rc;
    }

    // Initialize GAP and GATT services
    ble_svc_gap_init();
    ble_svc_gatt_init();

    // Register GATT services
    int ble_rc = ble_gatts_count_cfg(ble_svc_defs);
    if (ble_rc != 0) {
        ESP_LOGE(TAG, "GATT count cfg failed: %d", ble_rc);
        return ESP_FAIL;
    }

    ble_rc = ble_gatts_add_svcs(ble_svc_defs);
    if (ble_rc != 0) {
        ESP_LOGE(TAG, "GATT add svcs failed: %d", ble_rc);
        return ESP_FAIL;
    }

    // Set device name
    ble_svc_gap_device_name_set(BLE_DEVICE_NAME);

    // Set appearance (0x0300 = generic display)
    ble_svc_gap_device_appearance_set(0x0300);

    // A displayable, random passkey is entered on the phone. Pairing is gated
    // by a local pairing window, and authenticated links are required for data.
    ble_hs_cfg.sm_io_cap = BLE_SM_IO_CAP;
    ble_hs_cfg.sm_bonding = 1;
    ble_hs_cfg.sm_mitm = 1;
    ble_hs_cfg.sm_sc = 1;
    ble_hs_cfg.sm_our_key_dist = BLE_SM_PAIR_KEY_DIST_ENC | BLE_SM_PAIR_KEY_DIST_ID;
    ble_hs_cfg.sm_their_key_dist = BLE_SM_PAIR_KEY_DIST_ENC | BLE_SM_PAIR_KEY_DIST_ID;
    ble_hs_cfg.store_status_cb = ble_store_util_status_rr;

    // Set callbacks
    ble_hs_cfg.sync_cb = NULL;
    ble_hs_cfg.reset_cb = NULL;

    // Pairing remains closed until an explicit local button gesture.
    s_pairing_window_timer = xTimerCreate("pair_window",
        pdMS_TO_TICKS(BLE_PAIRING_WINDOW_SECONDS * 1000U), pdFALSE, NULL,
        ble_pairing_window_expired);
    if (!s_pairing_window_timer) {
        return ESP_ERR_NO_MEM;
    }

    // Start NimBLE host task
    nimble_port_freertos_init(ble_host_task);

    // Start TX task
    s_tx_running = true;
    xTaskCreate(ble_tx_task, "ble_tx", 4096, NULL, 5, &s_tx_task_handle);

    ESP_LOGI(TAG, "BLE service initialized");
    return ESP_OK;
}

esp_err_t ble_service_start_advertising(void) {
    ble_advertise();
    return ESP_OK;
}

esp_err_t ble_service_open_pairing_window(void) {
    if (s_ble_state != BLE_STATE_DISCONNECTED || s_conn_handle != BLE_HS_CONN_HANDLE_NONE) {
        return ESP_ERR_INVALID_STATE;
    }
    // Fail closed before any destructive bond removal if the local display is
    // not operational. This operation is reachable only from a physical event.
    if (display_show_pairing_prompt(false, 0,
                                    BLE_PAIRING_WINDOW_SECONDS) != ESP_OK) {
        return ESP_FAIL;
    }
    int rc = ble_store_clear();
    if (rc != 0) {
        display_show_disconnected();
        ESP_LOGE(TAG, "Could not clear stale BLE bonds for local recovery: %d", rc);
        return ESP_FAIL;
    }
    s_pairing_window_open = true;
    s_pairing_code_visible = false;
    s_current_passkey = 0;
    if (!s_pairing_window_timer ||
        xTimerChangePeriod(s_pairing_window_timer,
            pdMS_TO_TICKS(BLE_PAIRING_WINDOW_SECONDS * 1000U), 0) != pdPASS) {
        s_pairing_window_open = false;
        display_show_disconnected();
        return ESP_FAIL;
    }
    ble_advertise();
    ESP_LOGI(TAG, "Local BLE pairing/recovery window opened");
    return ESP_OK;
}

esp_err_t ble_service_stop_advertising(void) {
    int rc = ble_gap_adv_stop();
    if (rc != 0 && rc != BLE_HS_ENOENT) {
        return ESP_FAIL;
    }
    return ESP_OK;
}

ble_state_t ble_service_get_state(void) {
    return s_ble_state;
}

esp_err_t ble_service_send_ack(uint8_t sequence, bool accepted) {
    uint8_t buffer[PROTOCOL_MIN_FRAME_SIZE + 1];
    uint16_t frame_len;

    int err = protocol_encode_ack(buffer, sizeof(buffer), sequence, accepted, &frame_len);
    if (err != PROTO_ERR_NONE) {
        return ESP_FAIL;
    }

    return ble_service_queue_frame(buffer, frame_len, sequence, false);
}

esp_err_t ble_service_send_battery(uint8_t battery_pct) {
    uint8_t buffer[PROTOCOL_MIN_FRAME_SIZE + 1];
    uint16_t frame_len;

    int err = protocol_encode_battery(buffer, sizeof(buffer), battery_pct,
                                      s_tx_sequence++, &frame_len);
    if (err != PROTO_ERR_NONE) {
        return ESP_FAIL;
    }

    return ble_service_queue_frame(buffer, frame_len, s_tx_sequence - 1, false);
}

esp_err_t ble_service_send_status(const status_data_t *status) {
    uint8_t buffer[PROTOCOL_MIN_FRAME_SIZE + 9];
    uint16_t frame_len;

    int err = protocol_encode_status(buffer, sizeof(buffer), status,
                                     s_tx_sequence++, &frame_len);
    if (err != PROTO_ERR_NONE) {
        return ESP_FAIL;
    }

    return ble_service_queue_frame(buffer, frame_len, s_tx_sequence - 1, false);
}

esp_err_t ble_service_send_heartbeat(void) {
    uint8_t buffer[PROTOCOL_MIN_FRAME_SIZE + 1];
    uint16_t frame_len;

    int err = protocol_encode_heartbeat(buffer, sizeof(buffer), s_tx_sequence++, &frame_len);
    if (err != PROTO_ERR_NONE) {
        return ESP_FAIL;
    }

    return ble_service_queue_frame(buffer, frame_len, s_tx_sequence - 1, false);
}

esp_err_t ble_service_send_firmware_version(void) {
    uint8_t buffer[PROTOCOL_MIN_FRAME_SIZE + 32];
    uint16_t frame_len;

    int err = protocol_encode_firmware_version(buffer, sizeof(buffer),
                                               FIRMWARE_VERSION_STRING,
                                               s_tx_sequence++, &frame_len);
    if (err != PROTO_ERR_NONE) {
        return ESP_FAIL;
    }

    return ble_service_queue_frame(buffer, frame_len, s_tx_sequence - 1, false);
}

esp_err_t ble_service_queue_frame(const uint8_t *frame, uint16_t frame_len,
                                  uint8_t sequence, bool wait_for_ack) {
    if (!frame || frame_len < PROTOCOL_MIN_FRAME_SIZE ||
        frame_len > BLE_MAX_FRAME_SIZE || !s_frame_queue) {
        return ESP_ERR_INVALID_ARG;
    }

    ble_frame_queue_item_t item;
    memcpy(item.frame, frame, frame_len);
    item.frame_len = frame_len;
    item.sequence = sequence;
    item.wait_for_ack = wait_for_ack;

    if (xQueueSend(s_frame_queue, &item, 0) != pdTRUE) {
        ESP_LOGW(TAG, "Frame queue full, dropping frame");
        return ESP_ERR_NO_MEM;
    }

    return ESP_OK;
}

uint16_t ble_service_get_mtu(void) {
    return s_mtu;
}

esp_err_t ble_service_get_peer_addr(uint8_t *addr) {
    if (!addr) return ESP_ERR_INVALID_ARG;
    if (s_conn_handle == BLE_HS_CONN_HANDLE_NONE) return ESP_ERR_INVALID_STATE;
    memcpy(addr, s_peer_addr, 6);
    return ESP_OK;
}

esp_err_t ble_service_disconnect(void) {
    if (s_conn_handle == BLE_HS_CONN_HANDLE_NONE) {
        return ESP_OK;
    }
    int rc = ble_gap_terminate(s_conn_handle, BLE_ERR_REM_USER_CONN_TERM);
    if (rc != 0) {
        return ESP_FAIL;
    }
    return ESP_OK;
}

esp_err_t ble_service_deinit(void) {
    s_tx_running = false;
    vTaskDelay(pdMS_TO_TICKS(200));

    if (s_tx_task_handle) {
        vTaskDelete(s_tx_task_handle);
        s_tx_task_handle = NULL;
    }

    if (s_frame_queue) {
        vQueueDelete(s_frame_queue);
        s_frame_queue = NULL;
    }

    if (s_ack_semaphore) {
        vSemaphoreDelete(s_ack_semaphore);
        s_ack_semaphore = NULL;
    }

    nimble_port_stop();
    nimble_port_deinit();

    return ESP_OK;
}

bool ble_service_is_connected(void) {
    return s_ble_state == BLE_STATE_CONNECTED;
}

uint8_t ble_service_get_pending_count(void) {
    if (!s_frame_queue) return 0;
    return uxQueueMessagesWaiting(s_frame_queue);
}
