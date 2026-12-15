# NavPod OTA security requirements

**Status: disabled; not a release feature.** Do not expose or report update success
until all device-side requirements below are implemented and verified. A CRC,
transport encryption, client-side hash, or successful phone-side write does not
prove firmware authenticity.

OTA remains disabled in the Flutter app. The repository contains no ESP32-C6
firmware, bootloader configuration, partition table or current device-side OTA
protocol, so a phone-only transfer implementation cannot establish image
authenticity, rollback protection or recovery. Packet ID 6 remains reserved;
the app does not write firmware through it.

## Required device and release design

1. Enable ESP-IDF Secure Boot V2 and flash encryption in the production
   configuration. Keep signing keys outside the app and CI build artifacts.
2. Use an A/B OTA partition layout with a recovery-capable bootloader. The
   bootloader must mark a new image pending, require an explicit successful
   health confirmation, and roll back automatically if confirmation is absent.
3. Store a monotonic security version in protected device state and reject
   images below it. A firmware version string alone is not an anti-rollback
   mechanism.
4. Define a canonical, signed manifest containing board/hardware revision,
   firmware version, security version, image size, chunk size, SHA-256 digest,
   minimum bootloader version, release identifier and expiry. The device must
   verify the signature and every field before changing boot state. The app
   may verify the same signature for early rejection, but device verification
   is authoritative.
5. Specify transfer negotiation, chunk numbering, per-chunk integrity,
   acknowledgements, timeouts, resume offset, abort, reconnect and final image
   verification against the actual GATT characteristics and negotiated MTU.
   Persist resume state on the device and re-hash the complete image before
   marking it bootable.
6. Exercise power loss, disconnect, low battery, malformed manifest, replay,
   corrupted chunks, downgrade, full storage, failed boot confirmation and
   recovery on physical hardware before exposing an update action.

## Inputs needed before enabling the app flow

- ESP-IDF firmware source and exact target/board revisions.
- `sdkconfig`, secure boot and flash-encryption settings, partition CSV, and
  bootloader rollback behavior.
- Current BLE service/characteristic UUIDs, security requirements, MTU limits,
  ACK semantics and supported protocol versions.
- Public verification key provisioning and key-rotation/revocation plan.
- A signed test image plus device logs for success, interruption and rollback.

Once those inputs exist, implement and review the phone state machine against
the firmware behavior. Never report success based only on bytes written by the
phone; success requires a post-reboot device status confirming the expected
version and security version.
