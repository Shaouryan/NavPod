# QuNav ESP32-C6 Firmware

## Overview

This is the firmware for the QuNav ESP32-C6 navigation display device. It implements:

- NavPod BLE Protocol v2 with CRC16-CCITT framing
- Secure BLE GATT service with NimBLE
- Navigation data reception and display
- Battery monitoring via MAX17048 fuel gauge
- Vibration motor alerts
- Host-runnable unit tests

## Hardware

### Confirmed Components
- **Board**: ESP32-C6-DevKitC-1 (Espressif)
- **Battery Fuel Gauge**: MAX17048 (I2C address 0x36)
- **Power Bank Module**: IP5306 (I2C address 0x75)
- **Battery**: 3.7V 2000mAh Li-ion

### Pending Confirmation
- **TFT Display**: 1.8-inch LCD (controller TBD: ST7735, ST7789, ILI9163, etc.)
- **Vibration Motor**: Coin-type micro motor (driver TBD)
- **Buttons**: Not confirmed
- **GPS**: Not confirmed

## Project Structure

```
QuNav/
├── CMakeLists.txt              # ESP-IDF project configuration
├── sdkconfig.defaults          # Default SDK configuration
├── partitions.csv              # Partition table
├── main/
│   ├── CMakeLists.txt          # Component configuration
│   ├── main.c                  # Application entry point
│   ├── board_config.h          # Hardware pin assignments (UPDATE WHEN WIRING CONFIRMED)
│   ├── protocol.h              # Protocol v2 definitions
│   ├── protocol.c              # Protocol implementation
│   ├── ble_service.h           # BLE GATT service interface
│   ├── ble_service.c           # BLE implementation (NimBLE)
│   ├── display.h               # Display abstraction
│   ├── display.c               # Display implementation (stub - needs TFT driver)
│   ├── battery.h               # Battery management interface
│   ├── battery.c               # MAX17048 implementation
│   ├── vibration.h             # Vibration control interface
│   └── vibration.c             # PWM vibration implementation
├── test/
│   ├── CMakeLists.txt          # Test build configuration
│   └── test_protocol.c         # Host-runnable unit tests
├── BUILD_INSTRUCTIONS.md       # Build and flash instructions
├── HARDWARE_TEST_CHECKLIST.md  # Hardware verification checklist
└── FIRMWARE_README.md          # This file
```

## Protocol Compliance

### Frame Format (v2)
```
[0x4E 0x50] | version | type | flags | sequence | length u16 LE | payload | CRC16-CCITT u16 LE
```

### Packet Types
| ID | Type | Direction |
|----|------|-----------|
| 1 | Navigation | Phone → NavPod |
| 2 | Battery | NavPod → Phone |
| 3 | Status | NavPod → Phone |
| 4 | Heartbeat | Both |
| 5 | ACK | NavPod → Phone |
| 6 | Firmware Chunk | Phone → NavPod (DISABLED) |
| 7 | Sensor | Phone → NavPod |
| 8 | Configuration | Phone → NavPod |
| 9 | Ping | Both |
| 10 | KeepAlive | Both |
| 11 | Phone Battery | Phone → NavPod |
| 12 | Firmware Version | NavPod → Phone |
| 13 | Telemetry | Phone → NavPod |
| 14 | Alert | Phone → NavPod |

### ACK Semantics
- ACK sequence matches transmitted packet sequence
- ACK payload: `0x01` = accepted, `0x00` = rejected
- Writes are serialized (one at a time)
- ACK timeout: 900ms, retries: 3

### BLE UUIDs
- Service: `7a4e0001-6f70-4d31-9a52-4e6176506f64`
- Navigation: `7a4e0002-6f70-4d31-9a52-4e6176506f64`
- Status: `7a4e0003-6f70-4d31-9a52-4e6176506f64`
- ACK: `7a4e0004-6f70-4d31-9a52-4e6176506f64`
- Config: `7a4e0005-6f70-4d31-9a52-4e6176506f64`
- OTA: `7a4e0006-6f70-4d31-9a52-4e6176506f64` (DISABLED)

## Building

```bash
# Set up ESP-IDF
. ~/esp/esp-idf/export.sh

# Build
cd /Users/shaouryan/QuNav
idf.py set-target esp32c6
idf.py build

# Flash
idf.py -p /dev/ttyUSB0 flash monitor
```

See `BUILD_INSTRUCTIONS.md` for detailed instructions.

## Testing

### Host-Runnable Tests

```bash
cd test
cmake -B build && cmake --build build
./build/test_protocol
```

Tests cover:
- CRC16-CCITT calculation
- Frame encoding/decoding
- Sequence number handling (wraparound)
- Malformed frame rejection
- UTF-8 validation
- ACK behavior

### Hardware Tests

See `HARDWARE_TEST_CHECKLIST.md` for comprehensive hardware verification steps.

## Known Limitations

### Display
- TFT driver is a stub - actual driver must be implemented once controller is confirmed
- Pin assignments in `board_config.h` are placeholders
- Display shows stub output only

### OTA
- OTA is completely disabled as required
- OTA characteristic is registered but rejects all writes
- No firmware update path exists

### GPS
- No GPS support implemented (no module confirmed)

### Buttons
- No button support implemented (no buttons confirmed)

## Security

- BLE: Just Works pairing with bonding
- No MITM protection (appropriate for display-only device)
- No secure boot (to be implemented)
- No flash encryption (to be implemented)

## Contributing

When adding new features:
1. Update `board_config.h` for any new pins
2. Add unit tests for protocol changes
3. Update `HARDWARE_TEST_CHECKLIST.md`
4. Document in this README

## License

See repository root for license information.
