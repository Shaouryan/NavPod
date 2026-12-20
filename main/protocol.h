/**
 * @file protocol.h
 * @brief QuNav BLE Protocol v2 Implementation
 *
 * Implements the NavPod wire protocol v2 frame format with CRC16-CCITT,
 * packet parsing, sequence handling, and v1 navigation decoding support.
 *
 * Protocol specification:
 * - Frame: 0x4E 0x50 | version u8 | type u8 | flags u8 | sequence u8 |
 *          length u16 LE | payload | CRC16-CCITT u16 LE
 * - CRC covers version through payload
 * - Sequence numbers wrap at 255
 * - ACK payload byte 1 = accepted, other = rejected
 */

#pragma once

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "board_config.h"

#ifdef __cplusplus
extern "C" {
#endif

// ============================================================================
// FRAME STRUCTURE
// ============================================================================

#define PROTOCOL_HEADER_SIZE  8   // sync(2) + version(1) + type(1) + flags(1) + seq(1) + len(2)
#define PROTOCOL_FOOTER_SIZE  2   // CRC16(2)
#define PROTOCOL_MIN_FRAME_SIZE (PROTOCOL_HEADER_SIZE + PROTOCOL_FOOTER_SIZE)

// Frame sync bytes
#define FRAME_SYNC_1 0x4E  // 'N'
#define FRAME_SYNC_2 0x50  // 'P'

// Protocol versions
#define PROTOCOL_VERSION_1 1
#define PROTOCOL_VERSION_2 2

// Maximum sizes
#define MAX_PAYLOAD_SIZE (MAX_FRAME_SIZE - PROTOCOL_MIN_FRAME_SIZE)

// ACK values
#define ACK_ACCEPTED 0x01
#define ACK_REJECTED 0x00

// Route-ahead packet (type 15): compact heading-up polyline sent phone -> device.
// Defined here (not board_config.h) so hardware pin config stays untouched.
#ifndef PKT_TYPE_ROUTE
#define PKT_TYPE_ROUTE 15
#endif
#define MAX_ROUTE_POINTS 40

// ============================================================================
// ERROR CODES
// ============================================================================

typedef enum {
    PROTO_ERR_NONE = 0,
    PROTO_ERR_INVALID_SYNC,
    PROTO_ERR_UNSUPPORTED_VERSION,
    PROTO_ERR_INVALID_LENGTH,
    PROTO_ERR_CRC_MISMATCH,
    PROTO_ERR_PAYLOAD_TOO_SHORT,
    PROTO_ERR_PAYLOAD_TOO_LONG,
    PROTO_ERR_INVALID_TYPE,
    PROTO_ERR_INVALID_UTF8,
    PROTO_ERR_BUFFER_OVERFLOW,
    PROTO_ERR_INVALID_PARAM,
    PROTO_ERR_SEQUENCE_MISMATCH,
    PROTO_ERR_DUPLICATE_PACKET,
    PROTO_ERR_INVALID_MANEUVER,
    PROTO_ERR_INVALID_NAV_STATE,
} protocol_error_t;

// ============================================================================
// NAVIGATION DATA STRUCTURE
// ============================================================================

/**
 * @brief Navigation packet data structure (v2)
 *
 * Matches the Flutter app's NavPacket class and protocol v2 payload format.
 */
typedef struct {
    maneuver_type_t direction;      // Turn direction/maneuver
    uint32_t turn_distance;         // Distance to maneuver in metres
    uint16_t heading;               // Current heading in decidegrees (0-3599)
    uint16_t speed_kph;             // Speed in 0.1 km/h (0-65535 = 0-6553.5 km/h)
    uint32_t remaining_distance;    // Remaining route distance in metres
    bool arrived;                   // Arrival flag
    uint8_t device_battery;         // Device battery percentage (0-100)
    uint8_t phone_battery;          // Phone battery percentage (0-100)
    uint8_t street_len;             // UTF-8 street name byte length (max 31)
    char street[MAX_STREET_NAME_LEN + 1];  // UTF-8 street name (null-terminated)
} nav_data_t;

/**
 * @brief Route-ahead packet data (type 15)
 *
 * Heading-up polyline relative to the phone's current position:
 *   points[i][0] = metres ahead (positive = forward, negative = behind)
 *   points[i][1] = metres left  (positive = left,  negative = right)
 * Point (0,0) is the current position; point_count is 1..MAX_ROUTE_POINTS.
 * Wire payload: count u8 | window_meters u16 LE | count x {ahead i16, left i16} LE
 */
typedef struct {
    uint8_t point_count;            // 1..MAX_ROUTE_POINTS
    uint16_t window_meters;         // nominal lookahead distance shown (metres)
    int16_t points[MAX_ROUTE_POINTS][2];  // [0]=ahead m, [1]=left m
} route_data_t;

// Extended telemetry data (optional, type 13)
typedef struct {
    uint32_t eta_seconds;           // Estimated time of arrival in seconds
    uint8_t brightness;             // Display brightness (0-100)
    nav_state_t nav_state;          // Navigation state
    uint8_t alert_mask;             // Alert flags (bitmask)
    uint8_t street_len;             // Current street length
    uint8_t next_street_len;        // Next street length
    uint8_t point_count;            // Number of geometry points
    char street[MAX_STREET_NAME_LEN + 1];
    char next_street[MAX_STREET_NAME_LEN + 1];
    // Geometry points omitted for display-only device
} telemetry_data_t;

// Battery data (type 2)
typedef struct {
    uint8_t phone_battery_pct;      // Phone battery percentage
    uint8_t navpod_battery_pct;     // NavPod battery percentage
    bool phone_charging;            // Phone charging status
    bool navpod_charging;           // NavPod charging status
} battery_data_t;

// Status data (type 3)
typedef struct {
    uint8_t battery_pct;            // Device battery percentage
    uint32_t storage_used_bytes;    // Storage used (bytes)
    uint32_t storage_total_bytes;   // Storage total (bytes)
} status_data_t;

// ACK data (type 5)
typedef struct {
    uint8_t status;                 // ACK_ACCEPTED or ACK_REJECTED
} ack_data_t;

// Configuration data (type 8)
typedef struct {
    uint8_t brightness;             // Display brightness (0-100)
    bool auto_brightness;           // Auto brightness enabled
} config_data_t;

// ============================================================================
// FRAME STRUCTURE
// ============================================================================

/**
 * @brief Parsed frame structure
 */
typedef struct {
    uint8_t version;                // Protocol version (1 or 2)
    uint8_t type;                   // Packet type ID
    uint8_t flags;                  // Flags (currently unused, must be 0)
    uint8_t sequence;               // Sequence number (wraps at 255)
    uint16_t length;                // Payload length
    const uint8_t *payload;         // Pointer to payload data
    uint16_t crc;                   // CRC16-CCITT value
} frame_t;

// ============================================================================
// CRC16-CCITT IMPLEMENTATION
// ============================================================================

/**
 * @brief Calculate CRC16-CCITT checksum
 *
 * Uses polynomial 0x1021 with initial value 0xFFFF.
 * Matches the Flutter app implementation in protocol.dart.
 *
 * @param data Pointer to data bytes
 * @param length Number of bytes
 * @return CRC16 checksum value
 */
uint16_t crc16_ccitt(const uint8_t *data, size_t length);

/**
 * @brief Calculate CRC16-CCITT with initial value
 *
 * @param data Pointer to data bytes
 * @param length Number of bytes
 * @param init Initial CRC value
 * @return CRC16 checksum value
 */
uint16_t crc16_ccitt_init(const uint8_t *data, size_t length, uint16_t init);

// ============================================================================
// FRAME ENCODING
// ============================================================================

/**
 * @brief Encode a protocol frame
 *
 * Builds a complete frame with sync bytes, header, payload, and CRC16.
 *
 * @param buffer Output buffer (must be at least PROTOCOL_MIN_FRAME_SIZE + payload_len bytes)
 * @param buffer_size Size of output buffer
 * @param type Packet type ID
 * @param sequence Sequence number (wraps at 255)
 * @param payload Payload data
 * @param payload_len Payload length
 * @param version Protocol version (default: 2)
 * @param frame_len Output: total frame length
 * @return ESP_OK on success, error code on failure
 */
int protocol_encode_frame(uint8_t *buffer, size_t buffer_size,
                          uint8_t type, uint8_t sequence,
                          const uint8_t *payload, uint16_t payload_len,
                          uint8_t version, uint16_t *frame_len);

/**
 * @brief Encode a navigation frame (v2)
 *
 * @param buffer Output buffer
 * @param buffer_size Size of output buffer
 * @param data Navigation data
 * @param sequence Sequence number
 * @param frame_len Output: total frame length
 * @return ESP_OK on success, error code on failure
 */
int protocol_encode_navigation(uint8_t *buffer, size_t buffer_size,
                               const nav_data_t *data, uint8_t sequence,
                               uint16_t *frame_len);

/**
 * @brief Encode an ACK frame
 *
 * @param buffer Output buffer
 * @param buffer_size Size of output buffer
 * @param sequence Sequence number to acknowledge
 * @param accepted true = accepted (0x01), false = rejected (0x00)
 * @param frame_len Output: total frame length
 * @return ESP_OK on success, error code on failure
 */
int protocol_encode_ack(uint8_t *buffer, size_t buffer_size,
                        uint8_t sequence, bool accepted, uint16_t *frame_len);

/**
 * @brief Encode a battery frame
 *
 * @param buffer Output buffer
 * @param buffer_size Size of output buffer
 * @param battery_pct Battery percentage (0-100)
 * @param sequence Sequence number
 * @param frame_len Output: total frame length
 * @return ESP_OK on success, error code on failure
 */
int protocol_encode_battery(uint8_t *buffer, size_t buffer_size,
                            uint8_t battery_pct, uint8_t sequence,
                            uint16_t *frame_len);

/**
 * @brief Encode a status frame
 *
 * @param buffer Output buffer
 * @param buffer_size Size of output buffer
 * @param status Status data
 * @param sequence Sequence number
 * @param frame_len Output: total frame length
 * @return ESP_OK on success, error code on failure
 */
int protocol_encode_status(uint8_t *buffer, size_t buffer_size,
                           const status_data_t *status, uint8_t sequence,
                           uint16_t *frame_len);

/**
 * @brief Encode a heartbeat frame
 *
 * @param buffer Output buffer
 * @param buffer_size Size of output buffer
 * @param sequence Sequence number
 * @param frame_len Output: total frame length
 * @return ESP_OK on success, error code on failure
 */
int protocol_encode_heartbeat(uint8_t *buffer, size_t buffer_size,
                              uint8_t sequence, uint16_t *frame_len);

/**
 * @brief Encode a firmware version frame
 *
 * @param buffer Output buffer
 * @param buffer_size Size of output buffer
 * @param version_str Version string (e.g., "1.0.0")
 * @param sequence Sequence number
 * @param frame_len Output: total frame length
 * @return ESP_OK on success, error code on failure
 */
int protocol_encode_firmware_version(uint8_t *buffer, size_t buffer_size,
                                     const char *version_str, uint8_t sequence,
                                     uint16_t *frame_len);

// ============================================================================
// FRAME DECODING
// ============================================================================

/**
 * @brief Decode a protocol frame
 *
 * Validates sync bytes, version, length, and CRC16.
 * Does not copy payload - points into input buffer.
 *
 * @param data Input buffer containing frame
 * @param data_len Length of input buffer
 * @param frame Output: parsed frame structure
 * @return ESP_OK on success, error code on failure
 */
int protocol_decode_frame(const uint8_t *data, size_t data_len, frame_t *frame);

/**
 * @brief Decode navigation data from frame payload
 *
 * Supports both v1 and v2 navigation formats.
 * Validates UTF-8 street names.
 *
 * @param frame Parsed frame
 * @param nav_data Output: navigation data
 * @return ESP_OK on success, error code on failure
 */
int protocol_decode_navigation(const frame_t *frame, nav_data_t *nav_data);

/**
 * @brief Decode a route-ahead frame (type 15) payload
 *
 * @param frame Parsed frame (type must be PKT_TYPE_ROUTE)
 * @param route_data Output route data
 * @return PROTO_ERR_NONE on success, error code otherwise
 */
int protocol_decode_route(const frame_t *frame, route_data_t *route_data);

/**
 * @brief Decode battery data from frame payload
 *
 * @param frame Parsed frame
 * @param battery_data Output: battery data
 * @return ESP_OK on success, error code on failure
 */
int protocol_decode_battery(const frame_t *frame, battery_data_t *battery_data);

/**
 * @brief Decode configuration data from frame payload
 *
 * @param frame Parsed frame
 * @param config_data Output: configuration data
 * @return ESP_OK on success, error code on failure
 */
int protocol_decode_configuration(const frame_t *frame, config_data_t *config_data);

// ============================================================================
// UTF-8 VALIDATION
// ============================================================================

/**
 * @brief Validate UTF-8 string and return byte length
 *
 * Checks for valid UTF-8 encoding, rejects overlong sequences,
 * surrogate pairs, and out-of-range codepoints.
 *
 * @param str UTF-8 string
 * @param max_len Maximum byte length to check
 * @param valid_len Output: valid byte length (may be less than input)
 * @return ESP_OK on success, error code on failure
 */
int protocol_validate_utf8(const char *str, size_t max_len, size_t *valid_len);

/**
 * @brief Safely copy and validate UTF-8 string
 *
 * @param dest Destination buffer
 * @param dest_size Size of destination buffer (including null terminator)
 * @param src Source UTF-8 string
 * @param src_len Source byte length
 * @return ESP_OK on success, error code on failure
 */
int protocol_safe_strcpy(char *dest, size_t dest_size,
                         const char *src, size_t src_len);

// ============================================================================
// SEQUENCE NUMBER HANDLING
// ============================================================================

/**
 * @brief Check if sequence number is expected
 *
 * Handles wraparound at 255.
 *
 * @param received Received sequence number
 * @param expected Expected sequence number
 * @return true if sequence matches expected
 */
bool protocol_sequence_matches(uint8_t received, uint8_t expected);

/**
 * @brief Check if sequence number is strictly newer than previous
 *
 * Handles wraparound at 255.
 *
 * @param received Received sequence number
 * @param previous Previous sequence number
 * @return true if received is newer (considering wraparound)
 */
bool protocol_sequence_newer(uint8_t received, uint8_t previous);

/**
 * @brief Increment sequence number with wraparound
 *
 * @param seq Current sequence number
 * @return Next sequence number (wraps at 255)
 */
static inline uint8_t protocol_sequence_next(uint8_t seq) {
    return (seq + 1) & 0xFF;
}

// ============================================================================
// ERROR STRING CONVERSION
// ============================================================================

/**
 * @brief Get human-readable error string
 *
 * @param err Protocol error code
 * @return Error string
 */
const char* protocol_error_str(protocol_error_t err);

#ifdef __cplusplus
}
#endif
