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
}
