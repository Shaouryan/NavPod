/**
 * @file protocol.c
 * @brief QuNav BLE Protocol v2 Implementation
 */

#include "protocol.h"
#include <string.h>
#include <stdlib.h>
#include "esp_timer.h"

// ============================================================================
// CRC16-CCITT IMPLEMENTATION
// ============================================================================

uint16_t crc16_ccitt(const uint8_t *data, size_t length) {
    return crc16_ccitt_init(data, length, CRC16_CCITT_INIT);
}

uint16_t crc16_ccitt_init(const uint8_t *data, size_t length, uint16_t init) {
    uint16_t crc = init;
    for (size_t i = 0; i < length; i++) {
        crc ^= (uint16_t)data[i] << 8;
        for (unsigned bit = 0; bit < 8; bit++) {
            crc = (crc & 0x8000) ? (uint16_t)((crc << 1) ^ 0x1021)
                                 : (uint16_t)(crc << 1);
        }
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

    // Reserved flags are currently required to be zero (v1/v2 compatibility).
    if (data[4] != 0) return PROTO_ERR_INVALID_PARAM;

    // Check known packet type before dispatch.
    if (data[3] < PKT_TYPE_NAVIGATION || data[3] > PKT_TYPE_ROUTE) {
        return PROTO_ERR_INVALID_TYPE;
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
        if (frame->length < 5) return PROTO_ERR_PAYLOAD_TOO_SHORT;

        const uint8_t *p = frame->payload;
        uint8_t direction = p[0];
        uint16_t turn_distance = p[1] | (p[2] << 8);
        uint8_t device_battery = p[3];
        uint8_t street_len = p[4];

        // Validate legacy direction enum (0-11)
        if (direction > 11) direction = MANEUVER_UNKNOWN;

        if (street_len > MAX_STREET_NAME_LEN) return PROTO_ERR_PAYLOAD_TOO_LONG;
        if (frame->length != 5 + street_len) return PROTO_ERR_INVALID_LENGTH;
        if (device_battery > 100) return PROTO_ERR_INVALID_NAV_STATE;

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

    if (street_len > MAX_STREET_NAME_LEN) return PROTO_ERR_PAYLOAD_TOO_LONG;
    if (frame->length != 17 + street_len) return PROTO_ERR_INVALID_LENGTH;
    if (direction > MANEUVER_DEPART) return PROTO_ERR_INVALID_MANEUVER;
    if (heading > 3599 || arrived > 1 || device_battery > 100 ||
        phone_battery > 100) return PROTO_ERR_INVALID_NAV_STATE;

    // Validate UTF-8
    size_t valid_len;
    int utf8_err = protocol_validate_utf8((const char*)&p[17], street_len, &valid_len);
    if (utf8_err != PROTO_ERR_NONE) return utf8_err;

    nav_data->direction = (maneuver_type_t)direction;
    nav_data->turn_distance = turn_distance;
    nav_data->heading = heading > 3599 ? 0 : heading;  // clamp to valid range
    nav_data->speed_kph = speed;  // u16 wire value already bounds the range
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
    if (frame->length != 2) return PROTO_ERR_INVALID_LENGTH;

    config_data->brightness = frame->payload[0] > 100 ? 100 : frame->payload[0];
    config_data->auto_brightness = (frame->payload[1] != 0);

    return PROTO_ERR_NONE;
}

int protocol_decode_route(const frame_t *frame, route_data_t *route_data) {
    if (!frame || !route_data) return PROTO_ERR_INVALID_PARAM;
    if (frame->type != PKT_TYPE_ROUTE) return PROTO_ERR_INVALID_TYPE;

    // Payload: count(1) + window_meters(2) + count * (ahead(2) + left(2))
    if (frame->length < 3) return PROTO_ERR_PAYLOAD_TOO_SHORT;

    const uint8_t *p = frame->payload;
    uint8_t count = p[0];
    if (count < 1 || count > MAX_ROUTE_POINTS) return PROTO_ERR_INVALID_LENGTH;
    // Minimum viable frame carries exactly one point: 3 + 4 = 7 bytes.
    if (frame->length != (uint16_t)(3 + 4 * count)) {
        return PROTO_ERR_INVALID_LENGTH;
    }

    route_data->point_count = count;
    route_data->window_meters = (uint16_t)(p[1] | (p[2] << 8));
    for (uint8_t i = 0; i < count; i++) {
        const uint8_t *q = &p[3 + 4 * i];
        route_data->points[i][0] = (int16_t)(q[0] | (q[1] << 8));
        route_data->points[i][1] = (int16_t)(q[2] | (q[3] << 8));
    }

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
    uint8_t diff = (uint8_t)(received - previous);
    return diff > 0 && diff < 128;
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
