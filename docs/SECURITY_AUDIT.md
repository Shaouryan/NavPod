# NavPod security audit and hardening report

**Assessment date:** 2026-12-15  
**Scope reviewed:** Flutter Android/iOS sources and manifests, BLE/protocol code, ESP-IDF firmware sources and configuration, OTA documentation, root-level browser client, dependency manifests/lockfiles, and storage/navigation code. Repository checkout was shallow; this is not a historical Git-secret audit.

## Executive conclusion

**Not production-ready for commercial consumer use yet.** The immediate implementation changes below reduce exposure and fix parser/protocol issues, but this repository still lacks authenticated device ownership, replay-resistant command integrity, ESP32-C6 secure boot/flash encryption, hardware validation, confirmed production signing/release provenance, and a security review of all Flutter dependencies. The root-level browser app is a separate prototype and must not be treated as equivalent to the Flutter app.

No OTA flow was enabled. OTA remains explicitly rejected by firmware and is not simulated as successful.

## Prioritized findings

| ID | Severity | Finding | Status |
|---|---|---|---|
| F-01 | **High — open / hardware gate** | The firmware now requests LE Secure Connections with MITM passkey pairing, gates new pairing behind a local button-triggered 60-second window, shows a random passkey on the device display, requires authenticated/encrypted/bonded links, and rejects peer-triggered repeat pairing without erasing the bond. However, the checked-in board profile defaults the display and all buttons to `GPIO_NUM_NC`, so the owner ceremony cannot be used or verified with that profile. Passkey pairing/bonding also does not replace per-device cryptographic identity, application-layer command authentication or replay protection. | Code path added; device/profile validation and product identity security remain release blockers |
| F-02 | **High — open** | Protocol v2 has no authenticated message integrity or cryptographic replay defense. CRC16 is forgeable and the 8-bit sequence is not a nonce/security counter. Firmware now suppresses duplicates and rejects stale writes within a connection, ACKing exact retries without reapplying commands; this state resets on reconnect and does not stop cross-session replay by a bonded/malicious central. | Partial reliability mitigation; requires a negotiated authenticated protocol revision and hardware tests |
| F-03 | **High — open** | No ESP32-C6 Secure Boot V2 or flash-encryption production configuration was found in `sdkconfig.defaults`; there is no device-side signed-image verification or anti-rollback. Physical access may permit firmware replacement or extraction of device state. | Open; secure OTA remains disabled |
| F-04 | **High — open** | No explicit production Android signing configuration or reproducible release-signing/key-management process is present in the checked-in Gradle config. A release artifact cannot be certified as publisher-authentic from this repository alone. | Open; configure in protected CI/release infrastructure |
| F-05 | **High — open (browser app)** | The separate root-level React app stores settings, places, routes/rides and the public Mapbox token in browser `localStorage`, which is readable by injected same-origin script and is not platform-backed secure storage. Its browser BLE path also has no application-level peer authentication. | Open; keep this prototype out of commercial release or redesign its data/security boundary |
| F-06 | **High — fixed** | Firmware C used a 10-byte fixed header although the published protocol and Flutter client use an 8-byte fixed header (payload starts at offset 8). This made firmware frame layout/CRC processing inconsistent with the published v2 wire format. | Corrected to the documented 8-byte header; C tests pass. Firmware binaries built from the old buggy implementation may not interoperate and require hardware/version migration validation |
| F-07 | **Medium — code updated; tests pending** | Saved places, routes, rides and settings were stored in a plaintext Hive box in Flutter. Mapbox token was separately stored in platform secure storage. | Encrypted Hive box uses a random 256-bit key held in platform secure storage. Migration replays safely, flushes and verifies copied entries, persists a completion marker, and deletes legacy plaintext only after verification; key loss/malformed keys fail closed. Flutter migration tests were added but could not be run here; validate upgrades, interruption and platform secure-storage behavior before rollout |
| F-08 | **Medium — fixed** | Several parsers accepted reserved flags, unknown packet IDs, excessive/trailing payload data or malformed field values; firmware configuration also accepted an unframed raw fallback. | Added strict framing/field checks and removed raw config fallback; legacy v1 navigation shape is retained and tested in C |
| F-09 | **Medium — fixed** | Mapbox response shapes, coordinate bounds, string lengths, route sizes and route geometry were insufficiently validated; request exceptions could expose tokenized URLs in error text. | Added bounded response parsing, typed/bounds checks, sanitized text and token-free errors; Flutter tests added, but not run locally because Flutter SDK is absent |
| F-10 | **Medium — fixed** | Device simulator and BLE debug controls/log panel were reachable in release UI. | Hidden behind `kDebugMode`; release is explicitly non-debuggable in Android build config |
| F-11 | **Medium — open** | Background location is declared for Android/iOS and the app requests “Always” access for navigation. This is operationally understandable but requires prominent in-app disclosure, an easy stop/revoke path, privacy policy/retention disclosures and store-review validation. Local-only ride data still requires privacy UX. | Needs product/legal review and device-level validation |
| F-12 | **Low — open** | Public Mapbox access tokens are expected to be extractable from a client. No private Mapbox secret or obvious credential was found in the checked-out files, but no token restriction/rotation policy can be verified from this repo. | Configure a public token with minimum scopes and appropriate provider-side restrictions; never use a secret token in the app |
| F-13 | **Medium — open** | Flutter dependency advisories were not checked locally because Flutter/Dart tooling is unavailable. | CI now includes a pinned OSV-Scanner recursive dependency scan (including recognized lockfiles) and fails on findings; the workflow itself was not executed in this environment |
| F-14 | **Medium — open** | The web demo protocol describes v1 and differs from the Flutter/firmware protocol v2. It is not an interoperable, secure substitute for the Flutter client. | Documented; do not ship browser BLE as a supported commercial client without a separate audit |
| F-15 | **High — hardware validation required** | The app's “Forget” action removes the phone-side bond where the OS permits it. Device-side recovery is implemented as a disconnected-state NEXT-button long press that clears stored BLE bonds, advertises for 60 seconds, and requires passkey entry using the device display. The checked-in board profile maps that button and display pins to `GPIO_NUM_NC`; therefore this cannot be used on the default profile. The recovery UI/OS pairing UX and NimBLE behavior have not been built or exercised on hardware. | Code-only recovery flow; product board wiring, usability and device validation are release blockers |

### Credential and secret scan

- Ran a heuristic current-tree scan for private-key/AWS/Mapbox-secret patterns. No credential-like values were found; two broad Mapbox-pattern matches were documentation text describing secrets, not credentials.
- `pk.*` Mapbox public tokens are not secrets, but must use minimum scopes and should be treated as public.
- The checkout was shallow, so prior commits and Git history were not audited for secrets. Run a history-wide Gitleaks scan on the full upstream repository and rotate any historical credentials found.

## Protections implemented in this pass

- Firmware now configures LE Secure Connections bonding with MITM passkey pairing and authenticated GATT attributes. New pairing is limited to an explicit local recovery window, displays a random passkey without logging it, requires encrypted/authenticated/bonded session state, and does not auto-delete a bond on peer-triggered repeat-pair requests. These changes are not firmware-build or hardware-verified; board defaults leave required display/button pins unconfigured.
- Firmware caps navigation/configuration writes at 20 per second, checks mbuf copy results, bounds frame queues, rejects unframed configuration, and filters stale/duplicate command sequences per connection while ACKing exact retries idempotently. This is not cross-session replay protection.
- Protocol C frame offsets now match the documented v2 format; C CRC-16 uses a canonical bitwise implementation; protocol flags/types, exact config lengths, navigation lengths, values and UTF-8 are validated.
- Dart frame parsing caps frames to the negotiated BLE-safe size, checks byte ranges/reserved flags/type and validates known payload layouts, ACK values, battery ranges, navigation values and v1/v2 navigation lengths.
- Flutter location data is stored in a Hive AES-encrypted box with its key in Android encrypted preferences/iOS Keychain. Android app backup is disabled to avoid copying encrypted local data without its device-bound key.
- Mapbox response sizes, route point counts and coordinates are constrained; user-visible text is bounded/sanitized; network errors do not echo tokenized URLs.
- Release UI and simulator entry point hide/deny the BLE device simulator in release builds; Android release is explicitly non-debuggable and cleartext traffic remains disabled.
- Added CI checks for Flutter analysis/tests, C host protocol tests, npm audit, recursive OSV dependency scanning and Gitleaks. Added protocol-security and OTA requirements documentation with hardware/product gates.

## Files changed

- `main/ble_service.c`, `main/ble_service.h`, `main/board_config.h`, `main/display.c`, `main/display.h`, `main/main.c`, `main/protocol.c`, `main/protocol.h`, `sdkconfig.defaults`
- `test/CMakeLists.txt`, `test/test_protocol.c`, `test/host_stubs/{driver/gpio.h,driver/i2c.h,driver/spi_master.h,esp_err.h,esp_timer.h}`
- `navpod_flutter/.gitignore`, `navpod_flutter/android/app/build.gradle.kts`, `navpod_flutter/android/app/src/main/AndroidManifest.xml`
- `navpod_flutter/lib/core/{protocol.dart,storage.dart}`
- `navpod_flutter/lib/features/bluetooth/{ble_repository.dart,device_screen.dart}`
- `navpod_flutter/lib/features/maps/mapbox_repository.dart`, `navpod_flutter/lib/features/settings/settings_screen.dart`
- `navpod_flutter/test/{protocol_test.dart,mapbox_repository_test.dart,storage_test.dart}`
- `navpod_flutter/docs/PROTOCOL_SECURITY.md`, `navpod_flutter/docs/OTA_REQUIREMENTS.md`
- `src/lib/navigation.ts` (root browser demo: suppress tokenized request error logging)
- `.gitignore`, `.github/workflows/security.yml`
- `docs/SECURITY_AUDIT.md`, `docs/CHANGED_FILES.md`

## Tests/scans performed

- **C firmware protocol host tests:** CMake configure/build and CTest pass; test binary reports **39/39**. Test-only ESP-IDF header stubs are used. These validate protocol code only, not BLE/NimBLE or firmware hardware behavior.
- **npm audit:** pass, **0 vulnerabilities** after `npm ci` for the root browser project.
- **Root Vite production build:** pass (`npm run build`) after installing locked dependencies with `npm ci`.
- **`git diff --check`:** pass.
- **XML manifests:** Android manifest and iOS Info.plist parsed successfully.
- **Heuristic secret scan:** no credential-like values; broad documentation-pattern false positives only.
- **Flutter `flutter analyze` / `flutter test`: not run** — Flutter/Dart SDK unavailable. Added Flutter migration tests and GitHub Actions workflow have not been executed in this environment.
- **OSV-Scanner CI workflow:** added with recursive scanning and fail-on-vulnerability; not executed locally or on GitHub during this task.
- **ESP-IDF firmware build and BLE security tests:** not run — ESP-IDF toolchain unavailable. No ESP32-C6 hardware tests were performed.
- **Android/iOS pairing and app device tests, Mapbox live tests, and secure-storage migration/upgrade tests:** not run — mobile devices and credentials unavailable.

## Required release gates / hardware-dependent work

1. Resolve the board profile: provide and validate actual display/button GPIO wiring and a physical owner recovery flow (current defaults are `GPIO_NUM_NC`), then test display-only MITM passkey pairing on target phone OS versions. Provision a unique device identity and cryptographically bind the owner; the passkey flow alone is not a complete application authorization design.
2. Specify and implement a version-negotiated authenticated protocol with fresh session challenges, AEAD/MAC, direction binding and replay-resistant counters. Keep protocol v2 backward compatibility explicit; do not silently add fields to v2.
3. Enable and verify Secure Boot V2, flash encryption in release mode, production key custody, protected NVS/bond storage and debug/JTAG policy on the exact ESP32-C6 production hardware.
4. Define a safe migration for existing Just Works bonds (the firmware now rejects them as authenticated sessions), then validate passkey pairing/bonding on supported Android/iOS versions. Test unauthorized centrals, MITM attempts, duplicate/stale packets, rate limits, malformed packets, reconnects, power loss and recovery with radio tooling.
5. Configure protected Android/iOS signing in release infrastructure; produce and verify signed release artifacts. Confirm Apple export-compliance classification for the cryptography in use.
6. Execute the Flutter CI job, dependency vulnerability scanning, secure-storage migration/restore tests and app-store permission/privacy review.
7. Keep OTA disabled until device-side signature verification, image integrity, anti-rollback, A/B recovery and interrupted-update hardware tests are complete, per `navpod_flutter/docs/OTA_REQUIREMENTS.md`.

**Final readiness:** suitable for further security development and CI integration, **not yet suitable for production consumer launch**. The remaining BLE owner-authentication and replay protections are material because navigation data can influence rider decisions. Do not represent this hardening pass as a completed product security certification.
