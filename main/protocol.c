/**
 * @file protocol.c
 * @brief QuNav BLE Protocol v2 Implementation
 */

#include "protocol.h"
#include <string.h>
#include <stdlib.h>

// ============================================================================
// CRC16-CCITT IMPLEMENTATION
// ============================================================================

/**
 * CRC16-CCITT lookup table for fast computation
 * Polynomial: 0x1021, Initial: 0xFFFF, No reflection
 */
static const uint16_t crc16_table[256] = {
    0x0000, 0x1021, 0x2042, 0x3063, 0x4084, 0x50A5, 0x60C6, 0x70E7,
    0x8108, 0x9129, 0xA14A, 0xB16B, 0xC18C, 0xD1AD, 0xE1CE, 0xF1EF,
    0x1231, 0x0210, 0x3273, 0x2252, 0x52B5, 0x4294, 0x72F7, 0x62D6,
    0x9339, 0x8318, 0xB37B, 0xA35A, 0xD3DD, 0xC3FC, 0xF39F, 0xE3BE,
    0x2462, 0x3443, 0x0420, 0x1401, 0x64E6, 0x74C7, 0x44A4, 0x5485,
    0xA56A, 0xB54B, 0x8528, 0x9509, 0xE5EE, 0xF5CF, 0xC5AC, 0xD58D,
    0x3653, 0x2672, 0x1611, 0x0630, 0x76D7, 0x66F6, 0x5695, 0x46B4,
    0xB75B, 0xA77A, 0x9719, 0x8738, 0xF7FF, 0xE7DE, 0xD7BD, 0xC79C,
    0x48C4, 0x58E5, 0x6886, 0x78A7, 0x0840, 0x1861, 0x2802, 0x3823,
    0xC9CC, 0xD9ED, 0xE98E, 0xF9AF, 0x8948, 0x9969, 0xA90A, 0xB92B,
    0x5AF5, 0x4AD4, 0x7AB7, 0x6A96, 0x1A71, 0x0A50, 0x3A33, 0x2A12,
    0xDBFD, 0xCBDC, 0xFBBF, 0xEB9E, 0x9B79, 0x8B58, 0xBB3B, 0xAB1A,
    0x6CA6, 0x7C87, 0x4CE4, 0x5CC5, 0x2C22, 0x3C03, 0x0C60, 0x1C41,
    0xEDAE, 0xFD8F, 0xCDEC, 0xDDCD, 0xAD2A, 0xBD0B, 0x8D68, 0x9D49,
    0x7E97, 0x6EB6, 0x5ED5, 0x4EF4, 0x3E13, 0x2E32, 0x1E51, 0x0E70,
    0xFF9F, 0xEFBE, 0xDFDD, 0xCFFC, 0xBF1B, 0xAF3A, 0x9F59, 0x8F78,
    0x9188, 0x81A9, 0xB1CA, 0xA1EB, 0xD10C, 0xC12D, 0xF14E, 0xE16F,
    0x1080, 0x00A1, 0x30C2, 0x20E3, 0x5004, 0x4025, 0x7046, 0x6067,
    0x83B9, 0x9398, 0xA3FB, 0xB3DA, 0xC33D, 0xD31C, 0xE37F, 0xF35E,
    0x02B1, 0x1290, 0x22F3, 0x32D2, 0x4235, 0x5214, 0x6277, 0x7256,
    0xB5EA, 0xA5CB, 0x95A8, 0x8589, 0xF56E, 0xE54F, 0xD52C, 0xC50D,
    0x34E2, 0x24C3, 0x14A0, 0x0481, 0x7466, 0x6447, 0x5424, 0x4405,
    0xA7DB, 0xB7FA, 0x8799, 0x97B8, 0xE77F, 0xF75E, 0xC73D, 0xD71C,
    0x26D3, 0x36F2, 0x0691, 0x16B0, 0x6657, 0x7676, 0x4615, 0x5634,
    0xD94C, 0xC96D, 0xF90E, 0xE92F, 0x99C8, 0x89E9, 0xB98A, 0xA9AB,
    0x5844, 0x4865, 0x7806, 0x6827, 0x18CE, 0x08EF, 0x388C, 0x28AD,
    0xCB7D, 0xDB5C, 0xEB3F, 0xFB1E, 0x8B99, 0x9BBA, 0xABD9, 0xBBF8,
    0x4A17, 0x5A36, 0x6A55, 0x7A74, 0x0A93, 0x1AB2, 0x2AD1, 0x3AF0,
    0xC93C, 0xD91D, 0xE97E, 0xF95F, 0x89B8, 0x9999, 0xA9FA, 0xB9DB,
    0x5A24, 0x4A05, 0x7A66, 0x6A47, 0x1AA0, 0x0A81, 0x3AE2, 0x2AC3,
    0xDB2D, 0xCB0C, 0xFB6F, 0xEB4E, 0x9B89, 0x8BA8, 0xBBCB, 0xABEA,
    0x6836, 0x7817, 0x4874, 0x5855, 0x28B2, 0x3893, 0x08F0, 0x18D1,
    0xED3E, 0xFD1F, 0xCD7C, 0xDD5D, 0xAD9A, 0xBDDB, 0x8DB8, 0x9D99,
    0x7C47, 0x6C66, 0x5C05, 0x4C24, 0x3CC3, 0x2CE2, 0x1C81, 0x0CA0,
    0xFDE0, 0xEDC1, 0xDDA2, 0xCD83, 0xBD64, 0xAD45, 0x9D26, 0x8D07,
    0x86E8, 0x96C9, 0xA6AA, 0xB68B, 0xC64C, 0xD66D, 0xE60E, 0xF62F,
    0x07C0, 0x17E1, 0x2782, 0x37A3, 0x4744, 0x5765, 0x6706, 0x7727,
    0xB09B, 0xA0BA, 0x90D9, 0x80F8, 0xF01F, 0xE03E, 0xD05D, 0xC07C,
    0x31B3, 0x2192, 0x11F1, 0x01D0, 0x7137, 0x6116, 0x5155, 0x4174,
    0xC0EC, 0xD0CD, 0xE0AE, 0xF08F, 0x8048, 0x9069, 0xA00A, 0xB02B,
    0x41C4, 0x51E5, 0x6186, 0x71A7, 0x0140, 0x1161, 0x2102, 0x3123,
    0xD2FD, 0xC2DC, 0xF2BF, 0xE29E, 0x9259, 0x8278, 0xB21B, 0xA23A
};

uint16_t crc16_ccitt(const uint8_t *data, size_t length) {
    return crc16_ccitt_init(data, length, CRC16_CCITT_INIT);
}

uint16_t crc16_ccitt_init(const uint8_t *data, size_t length, uint16_t init) {
    uint16_t crc = init;
    for (size_t i = 0; i < length; i++) {
        crc = (crc << 8) ^ crc16_table[((crc >> 8) ^ data[i]) & 0xFF];
    }
    return crc;
}

// ============================================================================
// FRAME ENCODING
// ============================================================================

int protocol_encode_frame(uint8_t *buffer, size_t buffer_size,
                          uint8_t type, uint8_t sequence,
                          const uint8_t *payload, uint16_t payload_len,
                          uint8_t version, uint16_t *frame_len) {
    if (!buffer || !frame_len) return PROTO_ERR_INVALID_PARAM;
    if (payload_len > 0 && !payload) return PROTO_ERR_INVALID_PARAM;
    if (payload_len > MAX_PAYLOAD_SIZE) return PROTO_ERR_PAYLOAD_TOO_LONG;

    size_t total_size = PROTOCOL_HEADER_SIZE + payload_len + PROTOCOL_FOOTER_SIZE;
    if (buffer_size < total_size) return PROTO_ERR_BUFFER_OVERFLOW;

    // Sync bytes
    buffer[0] = FRAME_SYNC_1;
    buffer[1] = FRAME_SYNC_2;

    // Version
    buffer[2] = version;

    // Type
    buffer[3] = type;

    // Flags (reserved, must be 0)
    buffer[4] = 0;

    // Sequence
    buffer[5] = sequence;

    // Length (little-endian)
    buffer[6] = payload_len & 0xFF;
    buffer[7] = (payload_len >> 8) & 0xFF;

    // Payload
    if (payload_len > 0) {
        memcpy(&buffer[PROTOCOL_HEADER_SIZE], payload, payload_len);
    }

    // CRC16-CCITT (covers version through payload)
    uint16_t crc = crc16_ccitt(&buffer[2], PROTOCOL_HEADER_SIZE - 2 + payload_len);
    buffer[PROTOCOL_HEADER_SIZE + payload_len] = crc & 0xFF;
    buffer[PROTOCOL_HEADER_SIZE + payload_len + 1] = (crc >> 8) & 0xFF;

    *frame_len = total_size;
    return PROTO_ERR_NONE;
}

// ============================================================================
// SPECIFIC PACKET ENCODERS
// ============================================================================

int protocol_encode_navigation(uint8_t *buffer, size_t buffer_size,
                               const nav_data_t *data, uint8_t sequence,
                               uint16_t *frame_len) {
    if (!data) return PROTO_ERR_INVALID_PARAM;

    // Build navigation payload (v2 format)
    // Minimum 17 bytes + street name
    if (data->street_len > MAX_STREET_NAME_LEN) return PROTO_ERR_PAYLOAD_TOO_LONG;

    uint8_t payload[17 + MAX_STREET_NAME_LEN];
    size_t payload_len = 17 + data->street_len;

    // Offset 0: ManeuverType (u8)
    payload[0] = (uint8_t)data->direction;

    // Offset 1: Distance to maneuver (u32 LE)
    payload[1] = data->turn_distance & 0xFF;
    payload[2] = (data->turn_distance >> 8) & 0xFF;
    payload[3] = (data->turn_distance >> 16) & 0xFF;
    payload[4] = (data->turn_distance >> 24) & 0xFF;

    // Offset 5: Heading (u16 LE, decidegrees)
    payload[5] = data->heading & 0xFF;
    payload[6] = (data->heading >> 8) & 0xFF;

    // Offset 7: Speed (u16 LE, 0.1 km/h)
    payload[7] = data->speed_kph & 0xFF;
    payload[8] = (data->speed_kph >> 8) & 0xFF;

    // Offset 9: Remaining route (u32 LE)
    payload[9] = data->remaining_distance & 0xFF;
    payload[10] = (data->remaining_distance >> 8) & 0xFF;
    payload[11] = (data->remaining_distance >> 16) & 0xFF;
    payload[12] = (data->remaining_distance >> 24) & 0xFF;

    // Offset 13: Arrival flag (u8)
    payload[13] = data->arrived ? 1 : 0;

    // Offset 14: Device battery % (u8)
    payload[14] = data->device_battery > 100 ? 100 : data->device_battery;

    // Offset 15: Phone battery % (u8)
    payload[15] = data->phone_battery > 100 ? 100 : data->phone_battery;

    // Offset 16: UTF-8 street byte length (u8)
    payload[16] = data->street_len;

    // Offset 17: UTF-8 street name
    if (data->street_len > 0) {
        memcpy(&payload[17], data->street, data->street_len);
    }

    return protocol_encode_frame(buffer, buffer_size, PKT_TYPE_NAVIGATION,
                                 sequence, payload, payload_len, PROTOCOL_VERSION_2, frame_len);
}

int protocol_encode_ack(uint8_t *buffer, size_t buffer_size,
                        uint8_t sequence, bool accepted, uint16_t *frame_len) {
    uint8_t payload = accepted ? ACK_ACCEPTED : ACK_REJECTED;
    return protocol_encode_frame(buffer, buffer_size, PKT_TYPE_ACKNOWLEDGEMENT,
                                 sequence, &payload, 1, PROTOCOL_VERSION_2, frame_len);
}

int protocol_encode_battery(uint8_t *buffer, size_t buffer_size,
                            uint8_t battery_pct, uint8_t sequence,
                            uint16_t *frame_len) {
    uint8_t payload = battery_pct > 100 ? 100 : battery_pct;
    return protocol_encode_frame(buffer, buffer_size, PKT_TYPE_BATTERY,
                                 sequence, &payload, 1, PROTOCOL_VERSION_2, frame_len);
}

int protocol_encode_status(uint8_t *buffer, size_t buffer_size,
                           const status_data_t *status, uint8_t sequence,
                           uint16_t *frame_len) {
    if (!status) return PROTO_ERR_INVALID_PARAM;

    // Payload: battery_pct (1) + storage_used (4) + storage_total (4) = 9 bytes
    uint8_t payload[9];
    payload[0] = status->battery_pct > 100 ? 100 : status->battery_pct;
    payload[1] = status->storage_used_bytes & 0xFF;
    payload[2] = (status->storage_used_bytes >> 8) & 0xFF;
    payload[3] = (status->storage_used_bytes >> 16) & 0xFF;
    payload[4] = (status->storage_used_bytes >> 24) & 0xFF;
    payload[5] = status->storage_total_bytes & 0xFF;
    payload[6] = (status->storage_total_bytes >> 8) & 0xFF;
    payload[7] = (status->storage_total_bytes >> 16) & 0xFF;
    payload[8] = (status->storage_total_bytes >> 24) & 0xFF;

    return protocol_encode_frame(buffer, buffer_size, PKT_TYPE_STATUS,
                                 sequence, payload, 9, PROTOCOL_VERSION_2, frame_len);
}

int protocol_encode_heartbeat(uint8_t *buffer, size_t buffer_size,
                              uint8_t sequence, uint16_t *frame_len) {
    // Payload: timestamp (1 byte, low 8 bits of seconds since boot)
    uint8_t payload = (uint8_t)(esp_timer_get_time() / 1000000);
    return protocol_encode_frame(buffer, buffer_size, PKT_TYPE_HEARTBEAT,
                                 sequence, &payload, 1, PROTOCOL_VERSION_2, frame_len);
}

int protocol_encode_firmware_version(uint8_t *buffer, size_t buffer_size,
                                     const char *version_str, uint8_t sequence,
                                     uint16_t *frame_len) {
    if (!version_str) return PROTO_ERR_INVALID_PARAM;

    size_t len = strlen(version_str);
    if (len > MAX_PAYLOAD_SIZE) return PROTO_ERR_PAYLOAD_TOO_LONG;

    return protocol_encode_frame(buffer, buffer_size, PKT_TYPE_FIRMWARE_VERSION,
                                 sequence, (const uint8_t*)version_str, len,
                                 PROTOCOL_VERSION_2, frame_len);
}

// ============================================================================
// FRAME DECODING
// ============================================================================

int protocol_decode_frame(const uint8_t *data, size_t data_len, frame_t *frame) {
    if (!data || !frame) return PROTO_ERR_INVALID_PARAM;
    if (data_len < PROTOCOL_MIN_FRAME_SIZE) return PROTO_ERR_INVALID_LENGTH;

    // Check sync bytes
    if (data[0] != FRAME_SYNC_1 || data[1] != FRAME_SYNC_2) {
        return PROTO_ERR_INVALID_SYNC;
    }

    // Check version
    uint8_t version = data[2];
    if (version != PROTOCOL_VERSION_1 && version != PROTOCOL_VERSION_2) {
        return PROTO_ERR_UNSUPPORTED_VERSION;
    }

    // Extract length
    uint16_t length = data[6] | (data[7] << 8);

    // Validate total frame size
    size_t expected_len = PROTOCOL_HEADER_SIZE + length + PROTOCOL_FOOTER_SIZE;
    if (data_len != expected_len) {
        return PROTO_ERR_INVALID_LENGTH;
    }

    if (length > MAX_PAYLOAD_SIZE) {
        return PROTO_ERR_PAYLOAD_TOO_LONG;
    }

    // Verify CRC16
    uint16_t expected_crc = data[PROTOCOL_HEADER_SIZE + length] |
                           (data[PROTOCOL_HEADER_SIZE + length + 1] << 8);
    uint16_t computed_crc = crc16_ccitt(&data[2], PROTOCOL_HEADER_SIZE - 2 + length);

    if (expected_crc != computed_crc) {
        return PROTO_ERR_CRC_MISMATCH;
    }

    // Fill frame structure
    frame->version = version;
    frame->type = data[3];
    frame->flags = data[4];
    frame->sequence = data[5];
    frame->length = length;
    frame->payload = &data[PROTOCOL_HEADER_SIZE];
    frame->crc = computed_crc;

    return PROTO_ERR_NONE;
}

int protocol_decode_navigation(const frame_t *frame, nav_data_t *nav_data) {
    if (!frame || !nav_data) return PROTO_ERR_INVALID_PARAM;
    if (frame->type != PKT_TYPE_NAVIGATION) return PROTO_ERR_INVALID_TYPE;

    if (frame->version == PROTOCOL_VERSION_1) {
        // v1 format: direction(1) + turn_distance(2) + device_battery(1) + street_len(1) + street
        // Total minimum: 6 bytes + street
        if (frame->length < 6) return PROTO_ERR_PAYLOAD_TOO_SHORT;

        const uint8_t *p = frame->payload;
        uint8_t direction = p[0];
        uint16_t turn_distance = p[1] | (p[2] << 8);
        uint8_t device_battery = p[3];
        uint8_t street_len = p[4];

        // Validate legacy direction enum (0-11)
        if (direction > 11) direction = MANEUVER_UNKNOWN;

        if (frame->length < 5 + street_len) return PROTO_ERR_PAYLOAD_TOO_SHORT;
        if (street_len > MAX_STREET_NAME_LEN) return PROTO_ERR_PAYLOAD_TOO_LONG;

        // Validate UTF-8
        size_t valid_len;
        int utf8_err = protocol_validate_utf8((const char*)&p[5], street_len, &valid_len);
        if (utf8_err != PROTO_ERR_NONE) return utf8_err;

        nav_data->direction = (maneuver_type_t)direction;
        nav_data->turn_distance = turn_distance;
        nav_data->heading = 0;
        nav_data->speed_kph = 0;
        nav_data->remaining_distance = turn_distance;
        nav_data->arrived = false;
        nav_data->device_battery = device_battery;
        nav_data->phone_battery = 0;
        nav_data->street_len = (uint8_t)valid_len;
        memcpy(nav_data->street, &p[5], valid_len);
        nav_data->street[valid_len] = '\0';

        return PROTO_ERR_NONE;
    }

    // v2 format: direction(1) + turn_distance(4) + heading(2) + speed(2) +
    //            remaining_distance(4) + arrived(1) + device_battery(1) +
    //            phone_battery(1) + street_len(1) + street
    // Total minimum: 17 bytes + street
    if (frame->length < 17) return PROTO_ERR_PAYLOAD_TOO_SHORT;

    const uint8_t *p = frame->payload;
    uint8_t direction = p[0];
    uint32_t turn_distance = p[1] | (p[2] << 8) | (p[3] << 16) | (p[4] << 24);
    uint16_t heading = p[5] | (p[6] << 8);
    uint16_t speed = p[7] | (p[8] << 8);
    uint32_t remaining = p[9] | (p[10] << 8) | (p[11] << 16) | (p[12] << 24);
    uint8_t arrived = p[13];
    uint8_t device_battery = p[14];
    uint8_t phone_battery = p[15];
    uint8_t street_len = p[16];

    // Validate direction enum
    if (direction > MANEUVER_DEPART) direction = MANEUVER_UNKNOWN;

    if (frame->length < 17 + street_len) return PROTO_ERR_PAYLOAD_TOO_SHORT;
    if (street_len > MAX_STREET_NAME_LEN) return PROTO_ERR_PAYLOAD_TOO_LONG;

    // Validate UTF-8
    size_t valid_len;
    int utf8_err = protocol_validate_utf8((const char*)&p[17], street_len, &valid_len);
    if (utf8_err != PROTO_ERR_NONE) return utf8_err;

    nav_data->direction = (maneuver_type_t)direction;
    nav_data->turn_distance = turn_distance;
    nav_data->heading = heading > 3599 ? 0 : heading;  // clamp to valid range
    nav_data->speed_kph = speed > 65535 ? 0 : speed;  // clamp to valid range
    nav_data->remaining_distance = remaining;
    nav_data->arrived = (arrived == 1);
    nav_data->device_battery = device_battery > 100 ? 100 : device_battery;
    nav_data->phone_battery = phone_battery > 100 ? 100 : phone_battery;
    nav_data->street_len = (uint8_t)valid_len;
    memcpy(nav_data->street, &p[17], valid_len);
    nav_data->street[valid_len] = '\0';

    return PROTO_ERR_NONE;
}

int protocol_decode_battery(const frame_t *frame, battery_data_t *battery_data) {
    if (!frame || !battery_data) return PROTO_ERR_INVALID_PARAM;
    if (frame->type != PKT_TYPE_BATTERY) return PROTO_ERR_INVALID_TYPE;
    if (frame->length < 1) return PROTO_ERR_PAYLOAD_TOO_SHORT;

    // NavPod sends only navpod_battery_pct in battery packet
    // Phone battery is sent separately via phone battery packet (type 11)
    battery_data->navpod_battery_pct = frame->payload[0] > 100 ? 100 : frame->payload[0];
    battery_data->phone_battery_pct = 0;
    battery_data->phone_charging = false;
    battery_data->navpod_charging = false;

    // Check for extended format
    if (frame->length >= 4) {
        battery_data->phone_battery_pct = frame->payload[1] > 100 ? 100 : frame->payload[1];
        battery_data->phone_charging = (frame->payload[2] & 0x01) != 0;
        battery_data->navpod_charging = (frame->payload[3] & 0x01) != 0;
    }

    return PROTO_ERR_NONE;
}

int protocol_decode_configuration(const frame_t *frame, config_data_t *config_data) {
    if (!frame || !config_data) return PROTO_ERR_INVALID_PARAM;
    if (frame->type != PKT_TYPE_CONFIGURATION) return PROTO_ERR_INVALID_TYPE;
    if (frame->length < 2) return PROTO_ERR_PAYLOAD_TOO_SHORT;

    config_data->brightness = frame->payload[0] > 100 ? 100 : frame->payload[0];
    config_data->auto_brightness = (frame->payload[1] != 0);

    return PROTO_ERR_NONE;
}

// ============================================================================
// UTF-8 VALIDATION
// ============================================================================

int protocol_validate_utf8(const char *str, size_t max_len, size_t *valid_len) {
    if (!str || !valid_len) return PROTO_ERR_INVALID_PARAM;

    size_t len = 0;
    *valid_len = 0;

    while (len < max_len && str[len] != '\0') {
        uint8_t c = (uint8_t)str[len];

        if (c < 0x80) {
            // ASCII: 0xxxxxxx
            len++;
        } else if ((c & 0xE0) == 0xC0) {
            // 2-byte: 110xxxxx 10xxxxxx
            if (len + 1 >= max_len) return PROTO_ERR_INVALID_UTF8;
            if ((str[len + 1] & 0xC0) != 0x80) return PROTO_ERR_INVALID_UTF8;
            // Reject overlong sequences
            if ((c & 0x1E) == 0) return PROTO_ERR_INVALID_UTF8;
            len += 2;
        } else if ((c & 0xF0) == 0xE0) {
            // 3-byte: 1110xxxx 10xxxxxx 10xxxxxx
            if (len + 2 >= max_len) return PROTO_ERR_INVALID_UTF8;
            if ((str[len + 1] & 0xC0) != 0x80) return PROTO_ERR_INVALID_UTF8;
            if ((str[len + 2] & 0xC0) != 0x80) return PROTO_ERR_INVALID_UTF8;
            // Reject surrogates and overlong
            if (c == 0xE0 && (str[len + 1] & 0x20) == 0) return PROTO_ERR_INVALID_UTF8;
            len += 3;
        } else if ((c & 0xF8) == 0xF0) {
            // 4-byte: 11110xxx 10xxxxxx 10xxxxxx 10xxxxxx
            if (len + 3 >= max_len) return PROTO_ERR_INVALID_UTF8;
            if ((str[len + 1] & 0xC0) != 0x80) return PROTO_ERR_INVALID_UTF8;
            if ((str[len + 2] & 0xC0) != 0x80) return PROTO_ERR_INVALID_UTF8;
            if ((str[len + 3] & 0xC0) != 0x80) return PROTO_ERR_INVALID_UTF8;
            // Reject overlong and > U+10FFFF
            if (c == 0xF0 && (str[len + 1] & 0x30) == 0) return PROTO_ERR_INVALID_UTF8;
            if (c > 0xF4) return PROTO_ERR_INVALID_UTF8;
            if (c == 0xF4 && (str[len + 1] & 0x30) != 0) return PROTO_ERR_INVALID_UTF8;
            len += 4;
        } else {
            // Invalid leading byte
            return PROTO_ERR_INVALID_UTF8;
        }
    }

    *valid_len = len;
    return PROTO_ERR_NONE;
}

int protocol_safe_strcpy(char *dest, size_t dest_size,
                         const char *src, size_t src_len) {
    if (!dest || !src || dest_size == 0) return PROTO_ERR_INVALID_PARAM;

    size_t valid_len;
    int err = protocol_validate_utf8(src, src_len, &valid_len);
    if (err != PROTO_ERR_NONE) return err;

    if (valid_len >= dest_size) valid_len = dest_size - 1;
    memcpy(dest, src, valid_len);
    dest[valid_len] = '\0';

    return PROTO_ERR_NONE;
}

// ============================================================================
// SEQUENCE NUMBER HANDLING
// ============================================================================

bool protocol_sequence_matches(uint8_t received, uint8_t expected) {
    return received == expected;
}

bool protocol_sequence_newer(uint8_t received, uint8_t previous) {
    // Handle wraparound: sequence is newer if (received - previous) mod 256 < 128
    // This handles the case where previous is near 255 and received wraps to 0
    uint8_t diff = received - previous;
    return diff < 128;
}

// ============================================================================
// ERROR STRING CONVERSION
// ============================================================================

const char* protocol_error_str(protocol_error_t err) {
    switch (err) {
        case PROTO_ERR_NONE: return "No error";
        case PROTO_ERR_INVALID_SYNC: return "Invalid sync bytes";
        case PROTO_ERR_UNSUPPORTED_VERSION: return "Unsupported protocol version";
        case PROTO_ERR_INVALID_LENGTH: return "Invalid frame length";
        case PROTO_ERR_CRC_MISMATCH: return "CRC mismatch";
        case PROTO_ERR_PAYLOAD_TOO_SHORT: return "Payload too short";
        case PROTO_ERR_PAYLOAD_TOO_LONG: return "Payload too long";
        case PROTO_ERR_INVALID_TYPE: return "Invalid packet type";
        case PROTO_ERR_INVALID_UTF8: return "Invalid UTF-8 encoding";
        case PROTO_ERR_BUFFER_OVERFLOW: return "Buffer overflow";
        case PROTO_ERR_INVALID_PARAM: return "Invalid parameter";
        case PROTO_ERR_SEQUENCE_MISMATCH: return "Sequence number mismatch";
        case PROTO_ERR_DUPLICATE_PACKET: return "Duplicate packet";
        case PROTO_ERR_INVALID_MANEUVER: return "Invalid maneuver type";
        case PROTO_ERR_INVALID_NAV_STATE: return "Invalid navigation state";
        default: return "Unknown error";
    }
}

// Need esp_timer for heartbeat
#include "esp_timer.h"
