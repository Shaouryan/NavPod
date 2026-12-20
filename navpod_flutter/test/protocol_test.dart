import 'package:flutter_test/flutter_test.dart';
import 'package:navpod/core/models.dart';
import 'package:navpod/core/protocol.dart';
void main() {
  test('v2 navigation round trip preserves rider telemetry', () {
    final packet = NavPacket(direction: ManeuverType.slightRight, turnDistance: 240, heading: 274.8, speedKph: 43.2, remainingDistance: 12840, arrived: false, deviceBattery: 84, phoneBattery: 67, street: 'MG Road');
    final decoded = decodeNavigation(encodeNavigation(packet, 42));
    expect(decoded.direction, packet.direction); expect(decoded.turnDistance, 240); expect(decoded.heading, closeTo(274.8, .01)); expect(decoded.speedKph, closeTo(43.2, .01)); expect(decoded.remainingDistance, 12840); expect(decoded.deviceBattery, 84); expect(decoded.phoneBattery, 67); expect(decoded.street, 'MG Road'); expect(decodeFrame(encodeNavigation(packet, 42)).sequence, 42);
  });
  test('rejects reserved flags, unknown types, and oversized frames', () {
    final bytes = heartbeat(1);
    bytes[4] = 1;
    expect(() => decodeFrame(bytes), throwsFormatException);
    final unknown = heartbeat(1)..[3] = 0xff;
    expect(() => decodeFrame(unknown), throwsFormatException);
    expect(() => decodeFrame(List<int>.filled(248, 0)), throwsFormatException);
  });
  test('rejects malformed navigation payload fields and preserves v1 layout', () {
    final payload = List<int>.filled(18, 0);
    payload[0] = ManeuverType.straight.index;
    payload[16] = 0;
    expect(() => decodeNavigation(frame(PacketType.navigation, 3, payload)),
        throwsFormatException);
    final legacy = frame(PacketType.navigation, 4,
        [1, 100, 0, 80, 5, ...'Test1'.codeUnits], 1);
    final decoded = decodeNavigation(legacy);
    expect(decoded.direction, ManeuverType.left);
    expect(decoded.turnDistance, 100);
    expect(decoded.deviceBattery, 80);
    expect(decoded.street, 'Test1');
  });
  test('rejects malformed ACK and out-of-range payload bytes', () {
    final malformedAck = frame(PacketType.acknowledgement, 2, [2]);
    expect(() => decodeFrame(malformedAck), throwsFormatException);
    expect(() => frame(PacketType.heartbeat, 1, [256]), throwsArgumentError);
  });
  test('CRC rejects a changed payload', () { final bytes = encodeNavigation(const NavPacket(direction: ManeuverType.left, turnDistance: 100, heading: 0, speedKph: 0, remainingDistance: 1000, arrived: false, deviceBattery: 80, phoneBattery: 60), 1); bytes[10] ^= 1; expect(() => decodeNavigation(bytes), throwsFormatException); });
  test('route packet encodes heading-up points and passes the type-15 decoder', () {
    final bytes = encodeRoute(
        points: const [(0, 0), (120, -30), (-5, 400)],
        windowMeters: 1000,
        sequence: 9);
    final decoded = decodeFrame(bytes);
    expect(decoded.type, 15);
    expect(decoded.sequence, 9);
    final payload = decoded.payload;
    expect(payload.length, 3 + 4 * 3);
    expect(payload[0], 3);
    expect(payload[1] | (payload[2] << 8), 1000);
    int i16(int lo, int hi) {
      final v = lo | (hi << 8);
      return v > 0x7fff ? v - 0x10000 : v;
    }
    expect(i16(payload[3], payload[4]), 0);
    expect(i16(payload[5], payload[6]), 0);
    expect(i16(payload[7], payload[8]), 120);
    expect(i16(payload[9], payload[10]), -30);
    expect(i16(payload[11], payload[12]), -5);
    expect(i16(payload[13], payload[14]), 400);
  });
  test('route encoder enforces the firmware point-count contract', () {
    expect(
        () => encodeRoute(
            points: const [], windowMeters: 1000, sequence: 1),
        throwsFormatException);
    expect(
        () => encodeRoute(
            points: List.filled(kMaxRoutePoints + 1, (0, 0)),
            windowMeters: 1000,
            sequence: 1),
        throwsFormatException);
    expect(
        () => encodeRoute(
            points: const [(0, 0)],
            windowMeters: 0x10000,
            sequence: 1),
        throwsRangeError);
  });
}
