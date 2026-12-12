# NavPod Flutter

Native Android/iOS companion for the NavPod ESP32-C6. The existing React prototype remains unchanged in the repository root; this directory is an independent Flutter shell that preserves its routing, protocol and TFT design.

## Architecture

- `lib/core`: immutable domain models, segment projection, CRC16 protocol, secure/local persistence, permissions and Riverpod composition.
- `lib/features/maps`: Mapbox Maps SDK renderer, India-only Geocoding v6 + Directions v5 adapter, route alternatives, reverse geocoding, and offline tile-region downloads for seven metro areas.
- `lib/features/navigation`: GPS/background location, turn engine, pause/resume, arrival, wrong-turn recovery and TTS.
- `lib/features/bluetooth`: Flutter Blue Plus transport, ACK queue/retries, MTU, RSSI, battery, recovery and debug logs.
- `lib/features/simulation`: no-token/no-hardware route and 100 ms simulated movement.
- `lib/widgets/tft_display.dart`: allocation-conscious CustomPainter for the 128×160 display, shown alongside the Mapbox route map.

State flows one way: GPS/simulation → NavigationController → immutable NavigationSnapshot → map, TFT and BLE packet queue. The app stores Home/Work places, recent places, ride history and the last fetched route locally.

## Bootstrap and run

On a Flutter development machine:

```sh
cd navpod_flutter
flutter pub get
flutter analyze
flutter test
flutter run
```

Add a Mapbox **public** token in Settings. Search and routing will not pretend to work without it; the bundled MG Road simulation works without a token. Do not put Mapbox secret tokens in the app. Restrict the public token by bundle/application ID where supported and implement a backend token exchange if required by your provider plan.

The Android project currently pins Android Gradle Plugin 8.13 and Kotlin 2.2 for compatibility with Flutter Blue Plus 1.36.8. Use a Flutter release that supports this Gradle line, JDK 17–23, Android SDK Platform 36 and NDK 27.1.12297006. Flutter 3.50 requires AGP 9.1.1 or newer, which currently conflicts with Android build scripts in the pinned Flutter Blue Plus 1.36 and Battery Plus 6.2 dependencies. Migrate or upgrade compatible plugins before moving this project to Flutter 3.50+.

Release commands after configuring signing:

```sh
flutter build appbundle --release
flutter build ipa --release
```

## Background behavior

Android uses Geolocator's real foreground location service with a persistent notification, high-accuracy 100 ms stream, wake lock, background-location permission and Android 14 foreground-service declaration. iOS enables `location` and `bluetooth-central` background modes with Always/When In Use descriptions and visible background location indication.

No mobile platform guarantees execution after the user force-quits the app or the OS kills the process. Battery saver/OEM policies can further restrict execution. These are platform constraints, not silent fallbacks. Background BLE keeps its native connection while the process is alive; bonded LE Secure Connections should be required by ESP32 firmware for sensitive operations.

## Protocol

Protocol v2 retains the v1 sync/CRC framing and decodes v1 navigation packets. Navigation v2 carries direction, uint32 turn distance, heading, speed, uint32 remaining distance, arrival, device battery, phone battery and bounded UTF-8 street text. Ping, keepalive, status, phone battery, firmware and OTA packet IDs are reserved/available. Every physical write is serialized and acknowledged with 900 ms timeout and three attempts. OTA is an interface only; no update success is simulated.

## Current limits

- Offline map tiles are available for 12 km radius regions around Pune, Mumbai, Delhi, Bengaluru, Hyderabad, Chennai and Kolkata. Mapbox offline tile packs are subject to account terms, usage charges and the SDK's 750-pack limit. Offline route calculation is not provided by this Mapbox Maps SDK. QuNav stores the last fetched route and can continue guiding along that route offline; it cannot calculate an alternate route without network access.
- OTA transfer remains disabled. This checkout contains no ESP32-C6 firmware, bootloader configuration or partition table to target. The mobile side must not send firmware chunks until the device verifies signed manifests and image hashes, enforces anti-rollback, supports resumable writes, and can recover by rolling back a failed image. See [docs/OTA_REQUIREMENTS.md](docs/OTA_REQUIREMENTS.md).
- Navigation uses an adaptive scalar Kalman position filter, heading smoothing, route projection and a three-fix off-route threshold. These have not been road-tested and do not make QuNav a certified rider safety system.

## Release gates still requiring real infrastructure/hardware

This source is a native implementation foundation, not a claim that store binaries have been signed or road-certified. Before commercial release:

1. Run `flutter analyze` and tests on the selected stable Flutter SDK and resolve any SDK-generated wrapper differences.
2. Configure Mapbox production credentials, usage limits, attribution/privacy terms and provider SLA.
3. Validate GATT UUIDs, ACK semantics, pairing/encryption and protocol v2 on actual ESP32-C6 firmware.
4. Test locked-screen/multi-hour rides on representative Android OEMs and iPhones, including BLE headset routing and low-power behavior.
5. Add Play/App Store signing, icons, screenshots, privacy labels/data-safety forms and location/background-service declarations.
6. Validate offline map downloads, cache eviction, attribution, memory and battery on target phones; implement a routing engine or licensed offline routing provider if full offline rerouting is required.
7. Keep OTA disabled until the ESP32-C6 firmware and app satisfy the end-to-end requirements in `docs/OTA_REQUIREMENTS.md`.

Flutter Blue Plus is pinned to **1.36.8**, the final BSD-licensed line, rather than declaring an unpurchased commercial license on the 2.x line. Reassess licensing before upgrading it.
