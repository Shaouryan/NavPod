Licensed under the PolyForm Noncommercial License 1.0.0. Commercial use is not permitted. See [LICENSE](LICENSE) for full terms.

# NavPod

This repository contains two deliberately separate implementations:

- **React web reference** (`src/`): interactive prototype, styling, browser-based routing, and BLE bench. Run with `npm run build`.
- **Native Flutter application** (`navpod_flutter/`): Android/iOS implementation with Riverpod, native BLE, Mapbox navigation, background navigation, secure storage, TTS, simulation, protocol v2, and the 128×160 CustomPainter display.

See [`navpod_flutter/README.md`](navpod_flutter/README.md) for setup and architecture details, and [`navpod_flutter/docs/PROTOCOL.md`](navpod_flutter/docs/PROTOCOL.md) for the ESP32-C6 wire contract.
