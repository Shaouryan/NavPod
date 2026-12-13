# QuNav ESP32-C6 Hardware Test Checklist

## Pre-Test Setup

### Equipment Required
- [ ] ESP32-C6-DevKitC-1 development board
- [ ] USB-C cable (data-capable)
- [ ] Computer with ESP-IDF v5.1+ installed
- [ ] Multimeter
- [ ] Logic analyzer or oscilloscope (recommended for SPI debugging)
- [ ] Phone with NavPod Flutter app installed

### Hardware Assembly Verification
- [ ] ESP32-C6-DevKitC-1 board is genuine Espressif (not clone)
- [ ] All solder joints are clean and secure
- [ ] No short circuits between adjacent pins
- [ ] Battery polarity is correct (JST cable)
- [ ] IP5306 module is properly connected
- [ ] MAX17048 fuel gauge is properly connected
- [ ] TFT display is properly connected (when controller confirmed)

## Power System Tests

### IP5306 Power Bank Module
- [ ] Measure IP5306 output voltage: should be 5V ± 0.25V
- [ ] Verify USB-C charging input works
- [ ] Check battery charging LED indicator on IP5306
- [ ] Measure battery voltage at IP5306 output: 3.7V nominal, 4.2V full, 3.0V empty
- [ ] Verify IP5306 auto-shutdown when battery is low
- [ ] Test IP5306 boost converter efficiency (optional)

### ESP32-C6 Power
- [ ] Measure 3.3V rail on DevKitC-1: should be 3.3V ± 0.165V
- [ ] Verify board powers on from battery (not just USB)
- [ ] Check current draw: ~80mA active, ~20mA idle, <1mA deep sleep
- [ ] Verify brownout detection triggers at low voltage
- [ ] Test USB-C data connection (not just power)

## MAX17048 Fuel Gauge Tests

### I2C Communication
- [ ] Verify I2C pull-up resistors are present (4.7kΩ typical)
- [ ] Scan I2C bus: MAX17048 should respond at address 0x36
- [ ] Read MAX17048 version register (0x08): should be non-zero
- [ ] Read MAX17048 VCELL register: should match measured voltage
- [ ] Read MAX17048 SOC register: should be 0-100%
- [ ] Verify I2C communication is stable (no NACKs)

### Battery Accuracy
- [ ] Compare MAX17048 voltage reading with multimeter
- [ ] Compare MAX17048 SOC with actual battery state
- [ ] Test SOC accuracy at full charge (should read ~100%)
- [ ] Test SOC accuracy at low charge (should read <20%)
- [ ] Verify low battery alert triggers at configured threshold
- [ ] Verify critical battery alert triggers at configured threshold

### Charging Detection
- [ ] Verify charging status detected when USB-C connected
- [ ] Verify charging status cleared when USB-C disconnected
- [ ] Test battery percentage increases while charging
- [ ] Test battery percentage decreases while discharging

## TFT Display Tests

### Display Identification
- [ ] Identify TFT controller chip (read markings on flex cable or module)
- [ ] Confirm resolution (128x160, 128x128, etc.)
- [ ] Confirm color depth (RGB565, RGB666, etc.)
- [ ] Confirm interface (SPI, I2C, parallel)
- [ ] Document pinout in `board_config.h`

### SPI Communication (when controller confirmed)
- [ ] Verify SPI clock signal on oscilloscope/logic analyzer
- [ ] Verify MOSI data signal
- [ ] Verify CS (chip select) signal
- [ ] Verify DC (data/command) signal
- [ ] Verify RST (reset) signal
- [ ] Measure SPI clock frequency (should be ≤40MHz for most controllers)

### Display Functionality
- [ ] Display powers on and shows backlight
- [ ] Display shows test pattern (solid colors)
- [ ] Display shows text correctly (no mirroring/rotation issues)
- [ ] Display shows graphics correctly (arrows, icons)
- [ ] Verify color accuracy (RGB565 color mapping)
- [ ] Test all four rotations (0°, 90°, 180°, 270°)
- [ ] Test backlight brightness control (0%, 50%, 100%)
- [ ] Verify display doesn't flicker or show artifacts

### Display Content
- [ ] Navigation arrow displays correctly for all maneuver types
- [ ] Distance text is readable and correctly formatted
- [ ] Street name displays correctly (UTF-8 characters)
- [ ] Battery indicators display correctly
- [ ] Speed display updates correctly
- [ ] Heading display updates correctly
- [ ] Arrival overlay displays correctly
- [ ] Error messages display correctly

## BLE Tests

### Advertising and Discovery
- [ ] Device advertises with name "NavPod"
- [ ] Device is discoverable by Flutter app
- [ ] Advertising interval is appropriate (30-60ms)
- [ ] Service UUID is correct: 7a4e0001-6f70-4d31-9a52-4e6176506f64
- [ ] Device stops advertising when connected

### Connection
- [ ] Flutter app can connect to device
- [ ] Connection is stable (no random disconnects)
- [ ] MTU negotiation completes successfully
- [ ] Connection parameters are appropriate
- [ ] Device handles reconnection after disconnect

### GATT Services
- [ ] Custom service is discoverable
- [ ] Navigation characteristic is discoverable
- [ ] Status characteristic is discoverable
- [ ] ACK characteristic is discoverable
- [ ] Config characteristic is discoverable
- [ ] OTA characteristic is present but rejects writes
- [ ] Battery Service (0x180F) is discoverable
- [ ] Device Info Service (0x180A) is discoverable

### Protocol Compliance
- [ ] Navigation packets are received and parsed correctly
- [ ] ACK packets are sent with correct sequence number
- [ ] ACK payload is 0x01 for accepted packets
- [ ] ACK payload is 0x00 for rejected packets
- [ ] CRC16 validation works correctly
- [ ] Sequence number wraparound works (255 → 0)
- [ ] Malformed packets are rejected safely
- [ ] Oversized packets are rejected
- [ ] Invalid UTF-8 street names are rejected

### Data Flow
- [ ] Navigation data updates display correctly
- [ ] Battery notifications are sent periodically
- [ ] Status notifications are sent periodically
- [ ] Heartbeat packets maintain connection
- [ ] Configuration packets update brightness

### Security
- [ ] Just Works pairing works
- [ ] Bonding information is stored
- [ ] Reconnection uses stored bond
- [ ] Unpaired devices cannot connect (if required)

## Vibration Motor Tests

### Motor Driver
- [ ] Identify driver type (transistor/MOSFET/direct GPIO)
- [ ] Verify PWM signal on oscilloscope
- [ ] Measure motor current draw
- [ ] Verify motor doesn't draw excessive current

### Vibration Patterns
- [ ] Short pulse (100ms) works
- [ ] Medium pulse (250ms) works
- [ ] Long pulse (500ms) works
- [ ] Double pulse works
- [ ] Triple pulse works
- [ ] Success pattern works
- [ ] Error pattern works
- [ ] Navigation turn alert works
- [ ] Arrival alert works
- [ ] Custom patterns work

### Intensity Control
- [ ] 0% intensity = no vibration
- [ ] 50% intensity = reduced vibration
- [ ] 100% intensity = full vibration
- [ ] Intensity changes are smooth (no sudden jumps)

## Integration Tests

### Full Navigation Session
- [ ] Start navigation in Flutter app
- [ ] Verify navigation packets are received
- [ ] Verify display updates with maneuver data
- [ ] Verify vibration alerts trigger at appropriate times
- [ ] Verify battery level is displayed correctly
- [ ] End navigation and verify cleanup

### Error Handling
- [ ] Disconnect BLE during navigation → shows disconnected screen
- [ ] Send malformed packet → rejected safely, no crash
- [ ] Send oversized packet → rejected safely
- [ ] Send invalid UTF-8 → rejected safely
- [ ] Low battery during navigation → warning displayed
- [ ] Battery critical → appropriate warning

### Stress Tests
- [ ] Rapid navigation updates (1 per second for 60 seconds)
- [ ] Rapid connect/disconnect cycles (10 cycles)
- [ ] Long duration connection (1 hour)
- [ ] Low battery operation (discharge to shutdown)
- [ ] Temperature extremes (if applicable)

## Performance Tests

### Timing
- [ ] BLE packet to display update latency < 100ms
- [ ] ACK response time < 50ms
- [ ] Display refresh rate ≥ 10Hz
- [ ] Vibration response time < 50ms

### Memory
- [ ] No memory leaks during 1-hour session
- [ ] Heap usage stable during operation
- [ ] Stack usage within limits (check with debugger)

### Power
- [ ] Active current draw < 100mA
- [ ] Idle current draw < 30mA
- [ ] Deep sleep current draw < 1mA (if implemented)
- [ ] Battery life meets requirements (measure actual runtime)

## Regression Tests

After any firmware change:
- [ ] All unit tests pass
- [ ] BLE connection works
- [ ] Navigation display works
- [ ] Battery monitoring works
- [ ] Vibration works
- [ ] No new compiler warnings
- [ ] No new runtime errors

## Sign-Off

### Hardware Configuration Confirmed
- [ ] TFT controller: ________________
- [ ] TFT resolution: ________________
- [ ] TFT pins: SCK=___, MOSI=___, CS=___, DC=___, RST=___, BL=___
- [ ] MAX17048 pins: SDA=___, SCL=___
- [ ] Vibration pin: ___
- [ ] Button pins (if any): ________________
- [ ] GPS pins (if any): ________________

### Test Results
- [ ] All power tests passed
- [ ] All MAX17048 tests passed
- [ ] All display tests passed
- [ ] All BLE tests passed
- [ ] All vibration tests passed
- [ ] All integration tests passed
- [ ] All performance tests passed

### Tested By
- Name: ________________
- Date: ________________
- Firmware version: ________________
- Hardware revision: ________________

### Notes
```
_________________________________________________
_________________________________________________
_________________________________________________
_________________________________________________
```
