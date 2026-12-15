# NavPod security hardening — changed files

This list covers the files modified or added during the security audit/hardening pass. Changes are in the workspace; they have not been committed or pushed.

## Firmware and protocol

- `main/ble_service.c` — authenticated Secure Connections passkey flow, local recovery window, bond-reset policy, authenticated GATT access, receive rate limiting, bounded writes and safer packet handling.
- `main/ble_service.h` — local-only recovery-window API.
- `main/protocol.c` — canonical CRC16 implementation, frame validation and strict navigation/configuration checks.
- `main/protocol.h` — corrected fixed-header size to match the documented wire format.
- `main/board_config.h` — pairing IO capability set to display-only; default pins still require product board wiring.
- `main/display.c`, `main/display.h` — display pairing/recovery prompts and one-time passkey view.
- `main/main.c` — NEXT-button long press opens local recovery while disconnected; physical button requires a valid board pin.
- `sdkconfig.defaults` — Secure Connections-only pairing defaults and legacy-pairing configuration.
- `navpod_flutter/docs/PROTOCOL_SECURITY.md` — protocol security status, compatibility warning and required hardware/product work.
- `navpod_flutter/docs/OTA_REQUIREMENTS.md` — signed-image, anti-rollback, interrupted-update and recovery requirements; OTA remains disabled.

## Flutter app and platform configuration

- `navpod_flutter/lib/core/protocol.dart` — stricter frame and payload validation; retained v1 navigation decoding.
- `navpod_flutter/lib/core/storage.dart` — encrypted Hive storage and secure key management; restart-safe legacy migration with flush/readback verification before plaintext deletion.
- `navpod_flutter/lib/features/bluetooth/ble_repository.dart` — bounded command queue, disconnect cleanup and stricter BLE packet handling.
- `navpod_flutter/lib/features/bluetooth/device_screen.dart` — debug log and simulator controls hidden in release builds; Forget dialog describes device-side local recovery.
- `navpod_flutter/lib/features/maps/mapbox_repository.dart` — bounded, validated navigation/geocoding responses and token-safe errors.
- `navpod_flutter/lib/features/settings/settings_screen.dart` — development-only controls hidden in release builds.
- `navpod_flutter/android/app/src/main/AndroidManifest.xml` — disabled app data backup; cleartext traffic remains disabled.
- `navpod_flutter/android/app/build.gradle.kts` — release build explicitly non-debuggable.
- `navpod_flutter/.gitignore` — ignores environment and key material.

## Tests and CI

- `test/CMakeLists.txt` — host-only include path for ESP-IDF test stubs.
- `test/test_protocol.c` — corrected protocol assertions and added malformed-frame tests.
- `test/host_stubs/driver/gpio.h` — host-test GPIO stub.
- `test/host_stubs/driver/i2c.h` — host-test I2C stub.
- `test/host_stubs/driver/spi_master.h` — host-test SPI stub.
- `test/host_stubs/esp_err.h` — host-test ESP error type stub.
- `test/host_stubs/esp_timer.h` — host-test timer stub.
- `navpod_flutter/test/protocol_test.dart` — invalid frame, ACK and navigation payload tests.
- `navpod_flutter/test/mapbox_repository_test.dart` — malformed route and token-safe error tests.
- `navpod_flutter/test/storage_test.dart` — encrypted local storage and legacy migration tests.
- `.github/workflows/security.yml` — Flutter checks, C protocol tests, pinned OSV dependency vulnerability scan, npm audit and Gitleaks workflow.

## Repository and browser demo

- `.gitignore` — ignores generated build output, environment files and key material.
- `src/lib/navigation.ts` — avoids logging tokenized Mapbox request errors in the browser demo.

## Audit report

- `docs/SECURITY_AUDIT.md` — prioritized findings, implementation summary, test results and remaining release gates.
- `docs/CHANGED_FILES.md` — this downloadable inventory.
