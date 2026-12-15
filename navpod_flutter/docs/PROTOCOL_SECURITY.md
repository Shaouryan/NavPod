# NavPod protocol and BLE security status

## Wire framing correction

Protocol v2 is documented as `sync[2] | version | type | flags | sequence |
length[2] | payload | CRC16[2]`. Its fixed header is **8 bytes**, with the
payload beginning at byte 8 and total framing overhead of 10 bytes. The C
implementation incorrectly treated the header as 10 bytes while the Flutter
and web clients used 8. The C framing constant and CRC implementation were
corrected to match the already-published layout and cross-platform client.
This is a wire-format correction to the published protocol, not a new protocol
version. However, firmware binaries built from the old C implementation may
emit/expect its noncanonical offset/CRC layout; compatibility with those
binaries cannot be assumed. Validate the actual shipped firmware on hardware
and provide a negotiated migration/adapter before any field update. Do not
silently mass-deploy this firmware change to devices with unknown versions.
Reserved flags must be zero; unknown packet types and malformed known payloads
are rejected.
Protocol v1 navigation decoding remains covered by C tests.

## Protections currently implemented

- Firmware now requests LE Secure Connections bonding with MITM authentication,
  uses display-only passkey entry, and marks GATT attributes for authenticated
  access. A six-digit random passkey is shown on the NavPod display only after a
  local recovery/pairing window is opened. Pairing is refused outside that
  window; peer-triggered repeat pairing does not erase a bond. A successful
  authenticated, encrypted and bonded link is required before application
  callbacks report the device connected.
- The local recovery window is currently mapped to a long press of the NEXT
  button while disconnected. It clears stored BLE bonds, advertises for 60
  seconds, and displays a one-time passkey when a central starts pairing. The
  actual board configuration defaults the display and button pins to
  `GPIO_NUM_NC`, so this path is **not usable on the default board profile**
  until real pin wiring and display operation are confirmed. It is code-only,
  not validated pairing UX or hardware security evidence. Existing Just Works
  bonds are not accepted as authenticated sessions; upgrading existing devices
  will require a verified local recovery/re-pair procedure and could otherwise
  break reconnect compatibility.
- BLE passkey MITM pairing verifies the device's displayed code was entered by
  the central, and a persisted bond provides continuity for later reconnects;
  it is not by itself a complete cryptographic authorization model for all
  firmware commands. Unique device provisioning, app-to-device identity
  binding, authenticated application messages, replay protection and
  revocation/recovery assurance remain product release requirements.
- Firmware applies a 20-write/second limit to navigation/configuration writes,
  bounds writes to its BLE frame buffer, checks `os_mbuf_copydata`, validates
  framing/CRC/version/flags/type and exact configuration payload shape, and
  rejects raw unframed configuration writes. It also suppresses duplicate
  navigation/configuration/heartbeat/ping writes and rejects stale sequence
  numbers within a connection. Exact duplicates are ACKed without reapplying
  commands so lost-ACK retries remain idempotent. Sequence state resets on
  disconnect/reconnect; the 8-bit field is not cryptographic replay protection
  across sessions.
- CRC16 remains error detection only. It is not a MAC, signature, peer identity,
  authorization mechanism, or replay defense.
- Firmware packet type 6 and the OTA GATT endpoint remain disabled/rejected.

## Required before a commercial release

1. Add manufacturing-time unique device identity and authenticated enrollment
   (for example, a per-device secret/public key plus an explicit physical
   enrollment action or QR/NFC OOB provisioning). Do not ship a fleet-wide key.
2. Add a reviewed authenticated session protocol with fresh nonces, key
   derivation, per-message AEAD/MAC, direction binding and a monotonic or
   replay-resistant counter. Define reconnect/rekey and lost-ACK behavior.
   This requires a new negotiated protocol/security capability; do not reuse
   CRC16 or silently retrofit a wire change.
3. Add firmware-side authorization bound to the enrolled central, rate limits
   for connection attempts and commands, and physical recovery/revocation.
   Test on each supported iOS and Android version with BLE sniffing and hostile
   central/peripheral test fixtures.
4. Validate encryption, bonding persistence, repeat-pairing behavior, replay
   rejection, malformed GATT writes and brownout behavior on actual ESP32-C6
   hardware and the production ESP-IDF/NimBLE version. This workspace has no
   ESP-IDF toolchain or hardware, so the firmware GATT changes have not been
   compiled or exercised against a device here.

No interoperability promise is made for the separate root-level browser demo:
its TypeScript client describes protocol v1 and localStorage; it is not the
Flutter client and must not be treated as the production phone application.
