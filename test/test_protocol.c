/**
 * @file test_protocol.c
 * @brief Host-runnable unit tests for QuNav protocol implementation
 *
 * Tests CRC16, framing, parsing, sequence handling, malformed frames,
 * UTF-8 validation, and ACK behavior.
 *
 * Build and run:
 *   mkdir -p build && cd build && cmake .. && make && ./test_protocol
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
#include <stdint.h>
#include <stdbool.h>

// Include protocol header with host-compatible defines
#define HOST_BUILD 1
#include "protocol.h"

// ============================================================================
// TEST FRAMEWORK
// ============================================================================

static int tests_run = 0;
static int tests_passed = 0;
static int tests_failed = 0;

#define TEST(name) static void test_##name(void)
#define RUN_TEST(name) do { \
    printf("Running %s... ", #name); \
    tests_run++; \
    int failures_before = tests_failed; \
    test_##name(); \
    if (tests_failed == failures_before) { \
        printf("PASSED\n"); \
        tests_passed++; \
    } else { \
        printf("FAILED\n"); \
    } \
} while(0)

#define ASSERT(cond) do { \
    if (!(cond)) { \
        printf("FAILED at line %d: %s\n", __LINE__, #cond); \
        tests_failed++; \
        return; \
    } \
} while(0)

#define ASSERT_EQ(a, b) ASSERT((a) == (b))
#define ASSERT_NE(a, b) ASSERT((a) != (b))
#define ASSERT_STR_EQ(a, b) ASSERT(strcmp((a), (b)) == 0)

// ============================================================================
// CRC16-CCITT TESTS
// ============================================================================

TEST(crc16_empty) {
    // CRC of empty data with init 0xFFFF should be 0xFFFF
    uint16_t crc = crc16_ccitt(NULL, 0);
    ASSERT_EQ(crc, 0xFFFF);
}

TEST(crc16_single_byte) {
    // Test with single byte
    uint8_t data[] = {0x00};
    uint16_t crc = crc16_ccitt(data, 1);
    ASSERT_EQ(crc, 0xE1F0);

    data[0] = 0x01;
    crc = crc16_ccitt(data, 1);
    ASSERT_EQ(crc, 0xF1D1);
}

TEST(crc16_known_vector) {
    // Known test vector: "123456789" should give CRC 0x29B1
    const char *str = "123456789";
    uint16_t crc = crc16_ccitt((const uint8_t*)str, strlen(str));
    ASSERT_EQ(crc, 0x29B1);
}

TEST(crc16_all_zeros) {
    uint8_t data[16] = {0};
    uint16_t crc = crc16_ccitt(data, sizeof(data));
    // All zeros with init 0xFFFF produces specific value
    ASSERT_NE(crc, 0x0000);  // Should not be zero
}

TEST(crc16_incremental) {
    // Test that incremental computation matches full computation
    uint8_t data[] = {0x01, 0x02, 0x03, 0x04, 0x05};
    uint16_t full_crc = crc16_ccitt(data, sizeof(data));

    // Compute incrementally
    uint16_t crc = CRC16_CCITT_INIT;
    for (size_t i = 0; i < sizeof(data); i++) {
        crc = crc16_ccitt_init(&data[i], 1, crc);
    }
    ASSERT_EQ(crc, full_crc);
}

// ============================================================================
// FRAME ENCODING TESTS
// ============================================================================

TEST(encode_frame_basic) {
    uint8_t buffer[256];
    uint16_t frame_len;
    uint8_t payload[] = {0x01, 0x02, 0x03};

    int err = protocol_encode_frame(buffer, sizeof(buffer), PKT_TYPE_NAVIGATION,
                                    42, payload, sizeof(payload), PROTOCOL_VERSION_2, &frame_len);
    ASSERT_EQ(err, PROTO_ERR_NONE);
    ASSERT_EQ(frame_len, PROTOCOL_HEADER_SIZE + sizeof(payload) + PROTOCOL_FOOTER_SIZE);

    // Verify sync bytes
    ASSERT_EQ(buffer[0], 0x4E);
    ASSERT_EQ(buffer[1], 0x50);

    // Verify version
    ASSERT_EQ(buffer[2], PROTOCOL_VERSION_2);

    // Verify type
    ASSERT_EQ(buffer[3], PKT_TYPE_NAVIGATION);

    // Verify flags
    ASSERT_EQ(buffer[4], 0);

    // Verify sequence
    ASSERT_EQ(buffer[5], 42);

    // Verify length (little-endian)
    ASSERT_EQ(buffer[6], sizeof(payload));
    ASSERT_EQ(buffer[7], 0);

    // Verify payload
    ASSERT_EQ(buffer[8], 0x01);
    ASSERT_EQ(buffer[9], 0x02);
    ASSERT_EQ(buffer[10], 0x03);
}

TEST(encode_frame_empty_payload) {
    uint8_t buffer[256];
    uint16_t frame_len;

    int err = protocol_encode_frame(buffer, sizeof(buffer), PKT_TYPE_PING,
                                    0, NULL, 0, PROTOCOL_VERSION_2, &frame_len);
    ASSERT_EQ(err, PROTO_ERR_NONE);
    ASSERT_EQ(frame_len, PROTOCOL_MIN_FRAME_SIZE);

    // Verify length is 0
    ASSERT_EQ(buffer[6], 0);
    ASSERT_EQ(buffer[7], 0);
}

TEST(encode_frame_sequence_wrap) {
    uint8_t buffer[256];
    uint16_t frame_len;

    // Test sequence wraparound at 255
    int err = protocol_encode_frame(buffer, sizeof(buffer), PKT_TYPE_PING,
                                    255, NULL, 0, PROTOCOL_VERSION_2, &frame_len);
    ASSERT_EQ(err, PROTO_ERR_NONE);
    ASSERT_EQ(buffer[5], 255);

    uint8_t wrapped_sequence = (uint8_t)(255u + 1u);
    err = protocol_encode_frame(buffer, sizeof(buffer), PKT_TYPE_PING,
                                wrapped_sequence, NULL, 0, PROTOCOL_VERSION_2, &frame_len);
    ASSERT_EQ(err, PROTO_ERR_NONE);
    ASSERT_EQ(buffer[5], 0);  // Caller-side 8-bit sequence wraps
}

TEST(encode_frame_buffer_overflow) {
    uint8_t buffer[5];  // Too small
    uint16_t frame_len;

    int err = protocol_encode_frame(buffer, sizeof(buffer), PKT_TYPE_PING,
                                    0, NULL, 0, PROTOCOL_VERSION_2, &frame_len);
    ASSERT_EQ(err, PROTO_ERR_BUFFER_OVERFLOW);
}

TEST(encode_navigation_v2) {
    uint8_t buffer[256];
    uint16_t frame_len;

    nav_data_t nav = {
        .direction = MANEUVER_RIGHT,
        .turn_distance = 200,
        .heading = 1800,  // 180.0 degrees
        .speed_kph = 600,  // 60.0 km/h
        .remaining_distance = 15420,
        .arrived = false,
        .device_battery = 85,
        .phone_battery = 78,
        .street_len = 5,
        .street = "NH-48",
    };

    int err = protocol_encode_navigation(buffer, sizeof(buffer), &nav, 10, &frame_len);
    ASSERT_EQ(err, PROTO_ERR_NONE);

    // Verify frame structure
    ASSERT_EQ(buffer[0], 0x4E);
    ASSERT_EQ(buffer[1], 0x50);
    ASSERT_EQ(buffer[2], PROTOCOL_VERSION_2);
    ASSERT_EQ(buffer[3], PKT_TYPE_NAVIGATION);
    ASSERT_EQ(buffer[5], 10);

    // Verify payload length (17 + 5 = 22)
    ASSERT_EQ(buffer[6], 22);
    ASSERT_EQ(buffer[7], 0);

    // Verify direction
    ASSERT_EQ(buffer[8], MANEUVER_RIGHT);

    // Verify turn distance (little-endian)
    ASSERT_EQ(buffer[9], 200);
    ASSERT_EQ(buffer[10], 0);
    ASSERT_EQ(buffer[11], 0);
    ASSERT_EQ(buffer[12], 0);

    // Verify heading (little-endian)
    ASSERT_EQ(buffer[13], 1800 & 0xFF);
    ASSERT_EQ(buffer[14], (1800 >> 8) & 0xFF);

    // Verify speed (little-endian)
    ASSERT_EQ(buffer[15], 600 & 0xFF);
    ASSERT_EQ(buffer[16], (600 >> 8) & 0xFF);

    // Verify remaining distance
    ASSERT_EQ(buffer[17], 15420 & 0xFF);
    ASSERT_EQ(buffer[18], (15420 >> 8) & 0xFF);
    ASSERT_EQ(buffer[19], (15420 >> 16) & 0xFF);
    ASSERT_EQ(buffer[20], (15420 >> 24) & 0xFF);

    // Verify arrived
    ASSERT_EQ(buffer[21], 0);

    // Verify batteries
    ASSERT_EQ(buffer[22], 85);
    ASSERT_EQ(buffer[23], 78);

    // Verify street length
    ASSERT_EQ(buffer[24], 5);

    // Verify street name
    ASSERT_EQ(memcmp(&buffer[25], "NH-48", 5), 0);
}

TEST(encode_ack_accepted) {
    uint8_t buffer[256];
    uint16_t frame_len;

    int err = protocol_encode_ack(buffer, sizeof(buffer), 42, true, &frame_len);
    ASSERT_EQ(err, PROTO_ERR_NONE);
    ASSERT_EQ(frame_len, PROTOCOL_MIN_FRAME_SIZE + 1);

    ASSERT_EQ(buffer[3], PKT_TYPE_ACKNOWLEDGEMENT);
    ASSERT_EQ(buffer[5], 42);
    ASSERT_EQ(buffer[6], 1);  // Payload length
    ASSERT_EQ(buffer[8], ACK_ACCEPTED);
}

TEST(encode_ack_rejected) {
    uint8_t buffer[256];
    uint16_t frame_len;

    int err = protocol_encode_ack(buffer, sizeof(buffer), 42, false, &frame_len);
    ASSERT_EQ(err, PROTO_ERR_NONE);
    ASSERT_EQ(buffer[8], ACK_REJECTED);
}

// ============================================================================
// FRAME DECODING TESTS
// ============================================================================

TEST(decode_frame_valid) {
    uint8_t buffer[256];
    uint16_t frame_len;
    uint8_t payload[] = {0x01, 0x02, 0x03};

    // Encode
    int err = protocol_encode_frame(buffer, sizeof(buffer), PKT_TYPE_NAVIGATION,
                                    42, payload, sizeof(payload), PROTOCOL_VERSION_2, &frame_len);
    ASSERT_EQ(err, PROTO_ERR_NONE);

    // Decode
    frame_t frame;
    err = protocol_decode_frame(buffer, frame_len, &frame);
    ASSERT_EQ(err, PROTO_ERR_NONE);

    ASSERT_EQ(frame.version, PROTOCOL_VERSION_2);
    ASSERT_EQ(frame.type, PKT_TYPE_NAVIGATION);
    ASSERT_EQ(frame.sequence, 42);
    ASSERT_EQ(frame.length, 3);
    ASSERT_EQ(frame.payload[0], 0x01);
    ASSERT_EQ(frame.payload[1], 0x02);
    ASSERT_EQ(frame.payload[2], 0x03);
}

TEST(decode_frame_invalid_sync) {
    uint8_t buffer[256];
    uint16_t frame_len;

    int err = protocol_encode_frame(buffer, sizeof(buffer), PKT_TYPE_PING,
                                    0, NULL, 0, PROTOCOL_VERSION_2, &frame_len);
    ASSERT_EQ(err, PROTO_ERR_NONE);

    // Corrupt sync bytes
    buffer[0] = 0x00;
    buffer[1] = 0x00;

    frame_t frame;
    err = protocol_decode_frame(buffer, frame_len, &frame);
    ASSERT_EQ(err, PROTO_ERR_INVALID_SYNC);
}

TEST(decode_frame_invalid_version) {
    uint8_t buffer[256];
    uint16_t frame_len;

    int err = protocol_encode_frame(buffer, sizeof(buffer), PKT_TYPE_PING,
                                    0, NULL, 0, PROTOCOL_VERSION_2, &frame_len);
    ASSERT_EQ(err, PROTO_ERR_NONE);

    // Set invalid version
    buffer[2] = 99;

    frame_t frame;
    err = protocol_decode_frame(buffer, frame_len, &frame);
    ASSERT_EQ(err, PROTO_ERR_UNSUPPORTED_VERSION);
}

TEST(decode_frame_crc_mismatch) {
    uint8_t buffer[256];
    uint16_t frame_len;

    int err = protocol_encode_frame(buffer, sizeof(buffer), PKT_TYPE_PING,
                                    0, NULL, 0, PROTOCOL_VERSION_2, &frame_len);
    ASSERT_EQ(err, PROTO_ERR_NONE);

    // Corrupt CRC
    buffer[frame_len - 1] ^= 0xFF;

    frame_t frame;
    err = protocol_decode_frame(buffer, frame_len, &frame);
    ASSERT_EQ(err, PROTO_ERR_CRC_MISMATCH);
}

TEST(decode_frame_truncated) {
    uint8_t buffer[256];
    uint16_t frame_len;

    int err = protocol_encode_frame(buffer, sizeof(buffer), PKT_TYPE_PING,
                                    0, NULL, 0, PROTOCOL_VERSION_2, &frame_len);
    ASSERT_EQ(err, PROTO_ERR_NONE);

    // Truncate frame
    frame_t frame;
    err = protocol_decode_frame(buffer, frame_len - 1, &frame);
    ASSERT_EQ(err, PROTO_ERR_INVALID_LENGTH);
}

TEST(decode_navigation_v2) {
    uint8_t buffer[256];
    uint16_t frame_len;

    nav_data_t original = {
        .direction = MANEUVER_LEFT,
        .turn_distance = 500,
        .heading = 900,  // 90.0 degrees
        .speed_kph = 450,  // 45.0 km/h
        .remaining_distance = 10000,
        .arrived = true,
        .device_battery = 75,
        .phone_battery = 60,
        .street_len = 7,
        .street = "Main St",
    };

    int err = protocol_encode_navigation(buffer, sizeof(buffer), &original, 5, &frame_len);
    ASSERT_EQ(err, PROTO_ERR_NONE);

    frame_t frame;
    err = protocol_decode_frame(buffer, frame_len, &frame);
    ASSERT_EQ(err, PROTO_ERR_NONE);

    nav_data_t decoded;
    err = protocol_decode_navigation(&frame, &decoded);
    ASSERT_EQ(err, PROTO_ERR_NONE);

    ASSERT_EQ(decoded.direction, original.direction);
    ASSERT_EQ(decoded.turn_distance, original.turn_distance);
    ASSERT_EQ(decoded.heading, original.heading);
    ASSERT_EQ(decoded.speed_kph, original.speed_kph);
    ASSERT_EQ(decoded.remaining_distance, original.remaining_distance);
    ASSERT_EQ(decoded.arrived, original.arrived);
    ASSERT_EQ(decoded.device_battery, original.device_battery);
    ASSERT_EQ(decoded.phone_battery, original.phone_battery);
    ASSERT_EQ(decoded.street_len, original.street_len);
    ASSERT_STR_EQ(decoded.street, original.street);
}

TEST(decode_navigation_v1) {
    // Build a v1 navigation frame manually
    uint8_t buffer[256];
    buffer[0] = 0x4E;
    buffer[1] = 0x50;
    buffer[2] = PROTOCOL_VERSION_1;
    buffer[3] = PKT_TYPE_NAVIGATION;
    buffer[4] = 0;
    buffer[5] = 1;
    buffer[6] = 5 + 5;  // Payload length: fixed header + street_len
    buffer[7] = 0;

    // v1 payload: direction(1) + turn_distance(2) + battery(1) + street_len(1) + street
    buffer[8] = 1;  // MANEUVER_LEFT in v1
    buffer[9] = 100;  // turn_distance low byte
    buffer[10] = 0;   // turn_distance high byte
    buffer[11] = 80;  // device battery
    buffer[12] = 5;   // street length
    memcpy(&buffer[13], "Test1", 5);

    // Calculate CRC
    uint16_t crc = crc16_ccitt(&buffer[2], 6 + 10);
    buffer[18] = crc & 0xFF;
    buffer[19] = (crc >> 8) & 0xFF;

    frame_t frame;
    int err = protocol_decode_frame(buffer, 20, &frame);
    ASSERT_EQ(err, PROTO_ERR_NONE);

    nav_data_t nav;
    err = protocol_decode_navigation(&frame, &nav);
    ASSERT_EQ(err, PROTO_ERR_NONE);

    ASSERT_EQ(nav.turn_distance, 100);
    ASSERT_EQ(nav.device_battery, 80);
    ASSERT_EQ(nav.street_len, 5);
    ASSERT_STR_EQ(nav.street, "Test1");
}

TEST(decode_navigation_invalid_utf8) {
    uint8_t buffer[256];
    uint16_t frame_len;

    nav_data_t nav = {
        .direction = MANEUVER_STRAIGHT,
        .turn_distance = 100,
        .heading = 0,
        .speed_kph = 0,
        .remaining_distance = 1000,
        .arrived = false,
        .device_battery = 100,
        .phone_battery = 100,
        .street_len = 3,
        .street = "\xFF\xFE\xFD",  // Invalid UTF-8
    };

    int err = protocol_encode_navigation(buffer, sizeof(buffer), &nav, 1, &frame_len);
    ASSERT_EQ(err, PROTO_ERR_NONE);

    frame_t frame;
    err = protocol_decode_frame(buffer, frame_len, &frame);
    ASSERT_EQ(err, PROTO_ERR_NONE);

    nav_data_t decoded;
    err = protocol_decode_navigation(&frame, &decoded);
    ASSERT_EQ(err, PROTO_ERR_INVALID_UTF8);
}

// ============================================================================
// SEQUENCE NUMBER TESTS
// ============================================================================

TEST(sequence_next) {
    ASSERT_EQ(protocol_sequence_next(0), 1);
    ASSERT_EQ(protocol_sequence_next(254), 255);
    ASSERT_EQ(protocol_sequence_next(255), 0);  // Wraps
}

TEST(sequence_matches) {
    ASSERT(protocol_sequence_matches(42, 42));
    ASSERT(!protocol_sequence_matches(42, 43));
}

TEST(sequence_newer) {
    ASSERT(protocol_sequence_newer(10, 5));    // Normal: 10 > 5
    ASSERT(!protocol_sequence_newer(10, 10));  // Equal is duplicate, not newer
    ASSERT(!protocol_sequence_newer(5, 10));   // Normal: 5 < 10
    ASSERT(protocol_sequence_newer(0, 255));   // Wrap: 0 > 255 (wrapped)
    ASSERT(!protocol_sequence_newer(255, 0));  // Wrap: 255 < 0 (wrapped)
    ASSERT(protocol_sequence_newer(128, 127)); // Boundary
    ASSERT(!protocol_sequence_newer(127, 128));
}

// ============================================================================
// UTF-8 VALIDATION TESTS
// ============================================================================

TEST(utf8_valid_ascii) {
    size_t len;
    int err = protocol_validate_utf8("Hello", 5, &len);
    ASSERT_EQ(err, PROTO_ERR_NONE);
    ASSERT_EQ(len, 5);
}

TEST(utf8_valid_2byte) {
    // 2-byte UTF-8: "é" (U+00E9)
    size_t len;
    const char *str = "\xC3\xA9";  // é
    int err = protocol_validate_utf8(str, 2, &len);
    ASSERT_EQ(err, PROTO_ERR_NONE);
    ASSERT_EQ(len, 2);
}

TEST(utf8_valid_3byte) {
    // 3-byte UTF-8: "€" (U+20AC)
    size_t len;
    const char *str = "\xE2\x82\xAC";  // €
    int err = protocol_validate_utf8(str, 3, &len);
    ASSERT_EQ(err, PROTO_ERR_NONE);
    ASSERT_EQ(len, 3);
}

TEST(utf8_valid_4byte) {
    // 4-byte UTF-8: "𝄞" (U+1D11E)
    size_t len;
    const char *str = "\xF0\x9D\x84\x9E";  // 𝄞
    int err = protocol_validate_utf8(str, 4, &len);
    ASSERT_EQ(err, PROTO_ERR_NONE);
    ASSERT_EQ(len, 4);
}

TEST(utf8_invalid_leading) {
    size_t len;
    const char *str = "\xFF";  // Invalid leading byte
    int err = protocol_validate_utf8(str, 1, &len);
    ASSERT_EQ(err, PROTO_ERR_INVALID_UTF8);
}

TEST(utf8_invalid_continuation) {
    size_t len;
    const char *str = "\xC3\x28";  // Invalid continuation (not 0x80-0xBF)
    int err = protocol_validate_utf8(str, 2, &len);
    ASSERT_EQ(err, PROTO_ERR_INVALID_UTF8);
}

TEST(utf8_truncated) {
    size_t len;
    const char *str = "\xC3";  // Truncated 2-byte sequence
    int err = protocol_validate_utf8(str, 1, &len);
    ASSERT_EQ(err, PROTO_ERR_INVALID_UTF8);
}

TEST(utf8_overlong_2byte) {
    size_t len;
    const char *str = "\xC0\x80";  // Overlong encoding of NUL
    int err = protocol_validate_utf8(str, 2, &len);
    ASSERT_EQ(err, PROTO_ERR_INVALID_UTF8);
}

TEST(utf8_safe_strcpy) {
    char dest[10];
    int err = protocol_safe_strcpy(dest, sizeof(dest), "Hello", 5);
    ASSERT_EQ(err, PROTO_ERR_NONE);
    ASSERT_STR_EQ(dest, "Hello");
}

TEST(utf8_safe_strcpy_truncation) {
    char dest[4];
    int err = protocol_safe_strcpy(dest, sizeof(dest), "Hello", 5);
    ASSERT_EQ(err, PROTO_ERR_NONE);
    ASSERT_STR_EQ(dest, "Hel");  // Truncated to fit
}

// ============================================================================
// ERROR STRING TESTS
// ============================================================================

TEST(error_strings) {
    ASSERT_STR_EQ(protocol_error_str(PROTO_ERR_NONE), "No error");
    ASSERT_STR_EQ(protocol_error_str(PROTO_ERR_INVALID_SYNC), "Invalid sync bytes");
    ASSERT_STR_EQ(protocol_error_str(PROTO_ERR_CRC_MISMATCH), "CRC mismatch");
    ASSERT_STR_EQ(protocol_error_str(PROTO_ERR_INVALID_UTF8), "Invalid UTF-8 encoding");
}

// ============================================================================
// MALFORMED FRAME TESTS
// ============================================================================

TEST(malformed_oversized_length) {
    uint8_t buffer[256];
    buffer[0] = 0x4E;
    buffer[1] = 0x50;
    buffer[2] = PROTOCOL_VERSION_2;
    buffer[3] = PKT_TYPE_PING;
    buffer[4] = 0;
    buffer[5] = 0;
    buffer[6] = 0xFF;  // Length = 255 (too large for buffer)
    buffer[7] = 0x00;

    frame_t frame;
    int err = protocol_decode_frame(buffer, PROTOCOL_MIN_FRAME_SIZE, &frame);
    ASSERT_EQ(err, PROTO_ERR_INVALID_LENGTH);
}

TEST(malformed_zero_length_with_data) {
    uint8_t buffer[256];
    buffer[0] = 0x4E;
    buffer[1] = 0x50;
    buffer[2] = PROTOCOL_VERSION_2;
    buffer[3] = PKT_TYPE_PING;
    buffer[4] = 0;
    buffer[5] = 0;
    buffer[6] = 0;  // Length = 0
    buffer[7] = 0;

    // Add extra data
    buffer[8] = 0xFF;
    buffer[9] = 0xFF;

    // Calculate CRC for zero-length payload
    uint16_t crc = crc16_ccitt(&buffer[2], 6);
    buffer[8] = crc & 0xFF;
    buffer[9] = (crc >> 8) & 0xFF;

    frame_t frame;
    int err = protocol_decode_frame(buffer, PROTOCOL_MIN_FRAME_SIZE + 2, &frame);
    ASSERT_EQ(err, PROTO_ERR_INVALID_LENGTH);
}

TEST(malformed_reserved_flags) {
    uint8_t buffer[256];
    uint16_t frame_len = 0;
    ASSERT_EQ(protocol_encode_frame(buffer, sizeof(buffer), PKT_TYPE_PING, 1,
                                    NULL, 0, PROTOCOL_VERSION_2, &frame_len),
              PROTO_ERR_NONE);
    buffer[4] = 0x01;
    frame_t frame;
    ASSERT_EQ(protocol_decode_frame(buffer, frame_len, &frame), PROTO_ERR_INVALID_PARAM);
}

TEST(malformed_unknown_type) {
    uint8_t buffer[256];
    uint16_t frame_len = 0;
    ASSERT_EQ(protocol_encode_frame(buffer, sizeof(buffer), PKT_TYPE_PING, 1,
                                    NULL, 0, PROTOCOL_VERSION_2, &frame_len),
              PROTO_ERR_NONE);
    buffer[3] = 0xFE;
    frame_t frame;
    ASSERT_EQ(protocol_decode_frame(buffer, frame_len, &frame), PROTO_ERR_INVALID_TYPE);
}

TEST(malformed_bad_crc_with_data) {
    uint8_t buffer[256];
    buffer[0] = 0x4E;
    buffer[1] = 0x50;
    buffer[2] = PROTOCOL_VERSION_2;
    buffer[3] = PKT_TYPE_PING;
    buffer[4] = 0;
    buffer[5] = 0;
    buffer[6] = 2;  // Length = 2
    buffer[7] = 0;
    buffer[8] = 0xAA;
    buffer[9] = 0xBB;
    buffer[10] = 0x00;  // Wrong CRC
    buffer[11] = 0x00;

    frame_t frame;
    int err = protocol_decode_frame(buffer, 12, &frame);
    ASSERT_EQ(err, PROTO_ERR_CRC_MISMATCH);
}

// ============================================================================
// ROUTE PACKET (TYPE 15) TESTS
// ============================================================================

TEST(encode_route_frame) {
    // 3 points: straight ahead, slight left, then right of centre
    uint8_t payload[3 + 4 * 3];
    payload[0] = 3;
    payload[1] = 0x2C;  // 300 m window (LE u16)
    payload[2] = 0x01;
    // point 0: (0, 0)
    memset(&payload[3], 0, 4);
    // point 1: ahead 50, left 0
    payload[7] = 50; payload[8] = 0; payload[9] = 0; payload[10] = 0;
    // point 2: ahead 120, left -25 (i.e. 25 m right)
    payload[11] = 120; payload[12] = 0; payload[13] = (uint8_t)(-25); payload[14] = 0xFF;

    uint8_t buffer[256];
    uint16_t frame_len = 0;
    ASSERT_EQ(protocol_encode_frame(buffer, sizeof(buffer), PKT_TYPE_ROUTE, 7,
                                    payload, sizeof(payload), PROTOCOL_VERSION_2,
                                    &frame_len),
              PROTO_ERR_NONE);

    frame_t frame;
    ASSERT_EQ(protocol_decode_frame(buffer, frame_len, &frame), PROTO_ERR_NONE);
    ASSERT_EQ(frame.type, PKT_TYPE_ROUTE);
    ASSERT_EQ(frame.sequence, 7);

    route_data_t route;
    ASSERT_EQ(protocol_decode_route(&frame, &route), PROTO_ERR_NONE);
    ASSERT_EQ(route.point_count, 3);
    ASSERT_EQ(route.window_meters, 300);
    ASSERT_EQ(route.points[0][0], 0);
    ASSERT_EQ(route.points[0][1], 0);
    ASSERT_EQ(route.points[1][0], 50);
    ASSERT_EQ(route.points[1][1], 0);
    ASSERT_EQ(route.points[2][0], 120);
    ASSERT_EQ(route.points[2][1], -25);
}

TEST(decode_route_single_point) {
    uint8_t payload[7] = {1, 0, 0, 0, 0, 0, 0};
    uint8_t buffer[256];
    uint16_t frame_len = 0;
    ASSERT_EQ(protocol_encode_frame(buffer, sizeof(buffer), PKT_TYPE_ROUTE, 1,
                                    payload, sizeof(payload), PROTOCOL_VERSION_2,
                                    &frame_len),
              PROTO_ERR_NONE);
    frame_t frame;
    ASSERT_EQ(protocol_decode_frame(buffer, frame_len, &frame), PROTO_ERR_NONE);
    route_data_t route;
    ASSERT_EQ(protocol_decode_route(&frame, &route), PROTO_ERR_NONE);
    ASSERT_EQ(route.point_count, 1);
    ASSERT_EQ(route.window_meters, 0);
}

TEST(decode_route_zero_points) {
    uint8_t payload[3] = {0, 10, 0};  // count = 0 is invalid
    uint8_t buffer[256];
    uint16_t frame_len = 0;
    ASSERT_EQ(protocol_encode_frame(buffer, sizeof(buffer), PKT_TYPE_ROUTE, 1,
                                    payload, sizeof(payload), PROTOCOL_VERSION_2,
                                    &frame_len),
              PROTO_ERR_NONE);
    frame_t frame;
    ASSERT_EQ(protocol_decode_frame(buffer, frame_len, &frame), PROTO_ERR_NONE);
    route_data_t route;
    ASSERT_EQ(protocol_decode_route(&frame, &route), PROTO_ERR_INVALID_LENGTH);
}

TEST(decode_route_too_many_points) {
    // count = 41 exceeds MAX_ROUTE_POINTS (40); payload length matches the
    // claimed count so only the count check can reject it.
    uint8_t payload[3 + 4 * 41];
    memset(payload, 0, sizeof(payload));
    payload[0] = 41;
    uint8_t buffer[256];
    uint16_t frame_len = 0;
    ASSERT_EQ(protocol_encode_frame(buffer, sizeof(buffer), PKT_TYPE_ROUTE, 1,
                                    payload, sizeof(payload), PROTOCOL_VERSION_2,
                                    &frame_len),
              PROTO_ERR_NONE);
    frame_t frame;
    ASSERT_EQ(protocol_decode_frame(buffer, frame_len, &frame), PROTO_ERR_NONE);
    route_data_t route;
    ASSERT_EQ(protocol_decode_route(&frame, &route), PROTO_ERR_INVALID_LENGTH);
}

TEST(decode_route_length_mismatch) {
    // Claims 2 points but carries only 1 (payload = 3 + 4 bytes)
    uint8_t payload[7] = {2, 0, 0, 0, 0, 0, 0};
    uint8_t buffer[256];
    uint16_t frame_len = 0;
    ASSERT_EQ(protocol_encode_frame(buffer, sizeof(buffer), PKT_TYPE_ROUTE, 1,
                                    payload, sizeof(payload), PROTOCOL_VERSION_2,
                                    &frame_len),
              PROTO_ERR_NONE);
    frame_t frame;
    ASSERT_EQ(protocol_decode_frame(buffer, frame_len, &frame), PROTO_ERR_NONE);
    route_data_t route;
    ASSERT_EQ(protocol_decode_route(&frame, &route), PROTO_ERR_INVALID_LENGTH);
}

TEST(decode_route_wrong_type) {
    uint8_t payload[7] = {1, 0, 0, 0, 0, 0, 0};
    uint8_t buffer[256];
    uint16_t frame_len = 0;
    ASSERT_EQ(protocol_encode_frame(buffer, sizeof(buffer), PKT_TYPE_NAVIGATION, 1,
                                    payload, sizeof(payload), PROTOCOL_VERSION_2,
                                    &frame_len),
              PROTO_ERR_NONE);
    frame_t frame;
    ASSERT_EQ(protocol_decode_frame(buffer, frame_len, &frame), PROTO_ERR_NONE);
    route_data_t route;
    ASSERT_EQ(protocol_decode_route(&frame, &route), PROTO_ERR_INVALID_TYPE);
}

TEST(decode_route_type_16_rejected) {
    // Frame layer must still reject types beyond PKT_TYPE_ROUTE.
    uint8_t buffer[256];
    uint16_t frame_len = 0;
    ASSERT_EQ(protocol_encode_frame(buffer, sizeof(buffer), PKT_TYPE_PING, 1,
                                    NULL, 0, PROTOCOL_VERSION_2, &frame_len),
              PROTO_ERR_NONE);
    buffer[3] = PKT_TYPE_ROUTE + 1;
    // Recompute CRC after mutating the type byte.
    uint16_t crc = crc16_ccitt(&buffer[2], frame_len - 4);
    buffer[frame_len - 2] = (uint8_t)(crc & 0xFF);
    buffer[frame_len - 1] = (uint8_t)(crc >> 8);
    frame_t frame;
    ASSERT_EQ(protocol_decode_frame(buffer, frame_len, &frame), PROTO_ERR_INVALID_TYPE);
}

// ============================================================================
// MAIN
// ============================================================================

int main(void) {
    printf("QuNav Protocol Unit Tests\n");
    printf("========================\n\n");

    // CRC16 tests
    RUN_TEST(crc16_empty);
    RUN_TEST(crc16_single_byte);
    RUN_TEST(crc16_known_vector);
    RUN_TEST(crc16_all_zeros);
    RUN_TEST(crc16_incremental);

    // Frame encoding tests
    RUN_TEST(encode_frame_basic);
    RUN_TEST(encode_frame_empty_payload);
    RUN_TEST(encode_frame_sequence_wrap);
    RUN_TEST(encode_frame_buffer_overflow);
    RUN_TEST(encode_navigation_v2);
    RUN_TEST(encode_ack_accepted);
    RUN_TEST(encode_ack_rejected);

    // Frame decoding tests
    RUN_TEST(decode_frame_valid);
    RUN_TEST(decode_frame_invalid_sync);
    RUN_TEST(decode_frame_invalid_version);
    RUN_TEST(decode_frame_crc_mismatch);
    RUN_TEST(decode_frame_truncated);
    RUN_TEST(decode_navigation_v2);
    RUN_TEST(decode_navigation_v1);
    RUN_TEST(decode_navigation_invalid_utf8);

    // Route packet (type 15) tests
    RUN_TEST(encode_route_frame);
    RUN_TEST(decode_route_single_point);
    RUN_TEST(decode_route_zero_points);
    RUN_TEST(decode_route_too_many_points);
    RUN_TEST(decode_route_length_mismatch);
    RUN_TEST(decode_route_wrong_type);
    RUN_TEST(decode_route_type_16_rejected);

    // Sequence tests
    RUN_TEST(sequence_next);
    RUN_TEST(sequence_matches);
    RUN_TEST(sequence_newer);

    // UTF-8 tests
    RUN_TEST(utf8_valid_ascii);
    RUN_TEST(utf8_valid_2byte);
    RUN_TEST(utf8_valid_3byte);
    RUN_TEST(utf8_valid_4byte);
    RUN_TEST(utf8_invalid_leading);
    RUN_TEST(utf8_invalid_continuation);
    RUN_TEST(utf8_truncated);
    RUN_TEST(utf8_overlong_2byte);
    RUN_TEST(utf8_safe_strcpy);
    RUN_TEST(utf8_safe_strcpy_truncation);

    // Error string tests
    RUN_TEST(error_strings);

    // Malformed frame tests
    RUN_TEST(malformed_oversized_length);
    RUN_TEST(malformed_zero_length_with_data);
    RUN_TEST(malformed_reserved_flags);
    RUN_TEST(malformed_unknown_type);
    RUN_TEST(malformed_bad_crc_with_data);

    printf("\n========================\n");
    printf("Tests run: %d\n", tests_run);
    printf("Passed: %d\n", tests_passed);
    printf("Failed: %d\n", tests_failed);
    printf("========================\n");

    return tests_failed > 0 ? 1 : 0;
}
