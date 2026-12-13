# QuNav ESP32-C6 Firmware - Build Instructions

## Prerequisites

1. **Install ESP-IDF v5.1+** for ESP32-C6 support:
   ```bash
   git clone -b v5.1 --recursive https://github.com/espressif/esp-idf.git ~/esp/esp-idf
   cd ~/esp/esp-idf
   ./install.sh esp32c6
   source ./export.sh
   ```

2. **Verify installation**:
   ```bash
   idf.py --version
   ```

## Project Structure

```
QuNav/
├── CMakeLists.txt              # Main ESP-IDF project
├── sdkconfig.defaults          # Default configuration
├── partitions.csv              # Partition table
├── main/                       # Application source
│   ├── board_config.h          # Hardware pin assignments (PLACEHOLDERS)
│   ├── protocol.h/.c           # NavPod protocol v2 implementation
│   ├── ble_service.h/.c        # NimBLE GATT server
│   ├── display.h/.c            # TFT_eSPI/ST7735R driver
│   ├── battery.h/.c            # MAX17048 + IP5306
│   ├── vibration.h/.c          # PWM vibration patterns
│   ├── buttons.h/.c            # Debounced button handling
│   └── main.c                  # Application entry
├── components/
│   └── TFT_eSPI/               # TFT_eSPI driver (ST7735R)
│       ├── TFT_eSPI.h
│       ├── TFT_eSPI.cpp
│       └── CMakeLists.txt
└── test/
    └── test_protocol.c         # Host-runnable unit tests
```

## Building the Firmware

### 1. Set up environment
```bash
cd /Users/shaouryan/QuNav
source ~/esp/esp-idf/export.sh
```

### 2. Configure the project
```bash
idf.py set-target esp32c6
idf.py menuconfig  # Optional: customize settings
```

### 3. Build
```bash
idf.py build
```

### 4. Flash to device
```bash
idf.py -p /dev/ttyUSB0 flash monitor
```
*Replace `/dev/ttyUSB0` with your device's serial port.*

## Configuring Hardware Pins (REQUIRED)

**IMPORTANT**: Before building, update `main/board_config.h` with actual GPIO pin numbers for your hardware:

```c
// TFT Display ST7735R (SPI)
#define PIN_TFT_SCK     GPIO_NUM_XX  // SPI Clock
#define PIN_TFT_MOSI    GPIO_NUM_XX  // SPI MOSI
#define PIN_TFT_MISO    GPIO_NUM_XX  // SPI MISO (or GPIO_NUM_NC if not used)
#define PIN_TFT_CS      GPIO_NUM_XX  // Chip Select
#define PIN_TFT_DC      GPIO_NUM_XX  // Data/Command
#define PIN_TFT_RST     GPIO_NUM_XX  // Reset (or GPIO_NUM_NC if hardwired)
#define PIN_TFT_BL      GPIO_NUM_XX  // Backlight PWM

// I2C for MAX17048 + IP5306
#define PIN_I2C_SDA     GPIO_NUM_XX
#define PIN_I2C_SCL     GPIO_NUM_XX

// Vibration Motor (PWM to N-channel MOSFET gate)
#define PIN_VIBRATION   GPIO_NUM_XX

// Buttons (active LOW with pull-up)
#define PIN_BUTTON_PWR  GPIO_NUM_XX
#define PIN_BUTTON_PREV GPIO_NUM_XX
#define PIN_BUTTON_NEXT GPIO_NUM_XX
```

## Running Host Unit Tests

The protocol implementation includes 35 host-runnable unit tests:

```bash
cd /Users/shaouryan/QuNav/test
mkdir -p build && cd build
cmake ..
make
./test_protocol
```

Expected output:
```
QuNav Protocol Unit Tests
========================

Running crc16_empty... PASSED
Running crc16_single_byte... PASSED
Running crc16_known_vector... PASSED
...
Tests run: 35
Passed: 35
Failed: 0
========================
```

## Flash Partition Table

The project uses a simple partition table (`partitions.csv`):
- `nvs` - Non-volatile storage (16KB)
- `phy_init` - PHY init data (4KB)
- `factory` - Factory app (remaining space)

For OTA support (future), update to include `ota_0`, `ota_1`, `otadata`.

## Configuration Options

Key settings in `sdkconfig.defaults`:
- NimBLE enabled, Bluedroid disabled
- BLE security: Just Works pairing with bonding
- SPI max transfer size: 40KB
- Task stack sizes optimized

## Troubleshooting

### Build fails with "TFT_eSPI not found"
Ensure TFT_eSPI component is in `components/TFT_eSPI/` with `TFT_eSPI.cpp`, `TFT_eSPI.h`, and `CMakeLists.txt`.

### Display shows garbage/no output
1. Verify pin assignments in `board_config.h`
2. Check SPI wiring (SCK, MOSI, CS, DC, RST)
3. Verify ST7735R variant (green/red/black tab) - adjust `ST7735R_GREEN_TAB` etc.
4. Check `ST7735R_INVERT_COLORS` if colors inverted
5. Adjust `ST7735R_OFFSET_X/Y` if display has row/column offsets

### BLE connection fails
1. Verify Flutter app uses correct UUIDs (base: `7a4e0001-6f70-4d31-9a52-4e6176506f64`)
2. Check BLE device name: "NavPod"
3. Ensure phone supports BLE 5.0

### Battery readings incorrect
1. Verify MAX17048 at I2C address 0x36
2. Check I2C pull-up resistors (4.7kΩ typical)
3. Calibrate MAX17048 if needed (design capacity register)

## Documentation

- `FIRMWARE_README.md` - Firmware architecture overview
- `HARDWARE_TEST_CHECKLIST.md` - Production test checklist
- `board_config.h` - All hardware configuration

## OTA Status

**OTA is DISABLED** pending secure boot, flash encryption, signed manifests, anti-rollback, A/B partitions, and recovery implementation.