import 'dart:convert';
import 'dart:typed_data';
import 'models.dart';

enum PacketType {
  navigation,
  battery,
  status,
  heartbeat,
  acknowledgement,
  firmwareChunk,
  sensor,
  configuration,
  ping,
  keepAlive,
  phoneBattery,
  firmwareVersion,
  route
}

const packetTypeIds = <PacketType, int>{
  PacketType.navigation: 1,
  PacketType.battery: 2,
  PacketType.status: 3,
  PacketType.heartbeat: 4,
  PacketType.acknowledgement: 5,
  PacketType.firmwareChunk: 6,
  PacketType.sensor: 7,
  PacketType.configuration: 8,
  PacketType.ping: 9,
  PacketType.keepAlive: 10,
  PacketType.phoneBattery: 11,
  PacketType.firmwareVersion: 12,
  // Route-ahead window (must match firmware PKT_TYPE_ROUTE).
  PacketType.route: 15
};

class NavPacket {
  const NavPacket(
      {required this.direction,
      required this.turnDistance,
      required this.heading,
      required this.speedKph,
      required this.remainingDistance,
      required this.arrived,
      required this.deviceBattery,
      required this.phoneBattery,
      this.street = ''});
  final ManeuverType direction;
  final int turnDistance;
  final double heading;
  final double speedKph;
  final int remainingDistance;
  final bool arrived;
  final int deviceBattery;
  final int phoneBattery;
  final String street;
}

class WireFrame {
  const WireFrame(this.version, this.type, this.sequence, this.payload);
  final int version;
  final int type;
  final int sequence;
  final Uint8List payload;
}

int crc16(List<int> bytes) {
  var crc = 0xffff;
  for (final byte in bytes) {
    crc ^= byte << 8;
    for (var bit = 0; bit < 8; bit++) {
      crc = crc & 0x8000 != 0 ? (crc << 1) ^ 0x1021 : crc << 1;
    }
  }
  return crc & 0xffff;
}

Uint8List frame(PacketType type, int sequence,
    [List<int> payload = const [], int version = 2]) {
  if (payload.any((byte) => byte < 0 || byte > 255)) {
    throw ArgumentError.value(payload, 'payload', 'Payload bytes must be unsigned octets');
  }
  if (payload.length > 237) {
    throw ArgumentError.value(payload.length, 'payload', 'Exceeds BLE frame limit');
  }
  if (sequence < 0 || sequence > 255) {
    throw RangeError.range(sequence, 0, 255, 'sequence');
  }
  if (version != 1 && version != 2) {
    throw ArgumentError.value(version, 'version', 'Unsupported protocol version');
  }
  final data = ByteData(10 + payload.length);
  final result = data.buffer.asUint8List();
  result
    ..[0] = 0x4e
    ..[1] = 0x50
    ..[2] = version
    ..[3] = packetTypeIds[type]!
    ..[4] = 0
    ..[5] = sequence & 0xff;
  data.setUint16(6, payload.length, Endian.little);
  result.setRange(8, 8 + payload.length, payload);
  data.setUint16(8 + payload.length,
      crc16(result.sublist(2, 8 + payload.length)), Endian.little);
  return result;
}

Uint8List encodeNavigation(NavPacket packet, int sequence) {
  final street = <int>[];
  for (final rune in packet.street.runes) {
    final encoded = utf8.encode(String.fromCharCode(rune));
    if (street.length + encoded.length > 31) break;
    street.addAll(encoded);
  }
  final data = ByteData(17 + street.length);
  data
    ..setUint8(0, packet.direction.index)
    ..setUint32(
        1, packet.turnDistance.clamp(0, 0xffffffff).toInt(), Endian.little)
    ..setUint16(5, (packet.heading.clamp(0, 359.9) * 10).round(), Endian.little)
    ..setUint16(
        7, (packet.speedKph.clamp(0, 6553.5) * 10).round(), Endian.little)
    ..setUint32(
        9, packet.remainingDistance.clamp(0, 0xffffffff).toInt(), Endian.little)
    ..setUint8(13, packet.arrived ? 1 : 0)
    ..setUint8(14, packet.deviceBattery.clamp(0, 100).toInt())
    ..setUint8(15, packet.phoneBattery.clamp(0, 100).toInt())
    ..setUint8(16, street.length);
  final result = data.buffer.asUint8List()
    ..setRange(17, 17 + street.length, street);
  return frame(PacketType.navigation, sequence, result);
}

/// Maximum route points per type-15 frame (mirrors firmware MAX_ROUTE_POINTS).
const kMaxRoutePoints = 40;

/// Encodes a heading-up route window (design doc: route packet).
///
/// Payload layout (little-endian):
/// `u8 point_count | u16 window_meters | point_count × {i16 ahead_m, i16 left_m}`
/// where ahead/left are metres relative to the device position, rotated by the
/// phone so that ahead is along the device heading.
Uint8List encodeRoute({
  required List<(int, int)> points,
  required int windowMeters,
  required int sequence,
}) {
  if (points.isEmpty || points.length > kMaxRoutePoints) {
    throw FormatException(
        'Route point count ${points.length} not in 1..$kMaxRoutePoints');
  }
  if (windowMeters < 0 || windowMeters > 0xffff) {
    throw RangeError.range(windowMeters, 0, 0xffff, 'windowMeters');
  }
  final data = ByteData(3 + 4 * points.length);
  data
    ..setUint8(0, points.length)
    ..setUint16(1, windowMeters, Endian.little);
  for (var i = 0; i < points.length; i++) {
    final (ahead, left) = points[i];
    if (ahead < -0x8000 || ahead > 0x7fff) {
      throw RangeError.range(ahead, -0x8000, 0x7fff, 'points[$i].ahead');
    }
    if (left < -0x8000 || left > 0x7fff) {
      throw RangeError.range(left, -0x8000, 0x7fff, 'points[$i].left');
    }
    data
      ..setInt16(3 + 4 * i, ahead, Endian.little)
      ..setInt16(5 + 4 * i, left, Endian.little);
  }
  return frame(PacketType.route, sequence, data.buffer.asUint8List());
}

WireFrame decodeFrame(List<int> bytes) {
  if (bytes.any((byte) => byte < 0 || byte > 255)) {
    throw const FormatException('Invalid byte value');
  }
  if (bytes.length < 10 || bytes.length > 247 || bytes[0] != 0x4e || bytes[1] != 0x50) {
    throw const FormatException('Invalid NavPod sync');
  }
  final version = bytes[2];
  if (bytes[4] != 0) throw const FormatException('Reserved flags must be zero');
  if (bytes[3] < 1 || bytes[3] > packetTypeIds[PacketType.route]!) {
    throw const FormatException('Unknown packet type');
  }
  if (version != 1 && version != 2) {
    throw FormatException('Unsupported protocol v$version');
  }
  final data = ByteData.sublistView(Uint8List.fromList(bytes));
  final length = data.getUint16(6, Endian.little);
  if (length > 237 || bytes.length != length + 10) {
    throw const FormatException('Truncated packet');
  }
  if (data.getUint16(8 + length, Endian.little) !=
      crc16(bytes.sublist(2, 8 + length))) {
    throw const FormatException('CRC mismatch');
  }
  final payload = Uint8List.fromList(bytes.sublist(8, 8 + length));
  switch (bytes[3]) {
    case 2: // Battery
      if (payload.length != 1 || payload.first > 100) {
        throw const FormatException('Malformed battery packet');
      }
      break;
    case 3: // Status
      if (payload.length != 9 || payload.first > 100) {
        throw const FormatException('Malformed status packet');
      }
      break;
    case 4: // Heartbeat
      if (payload.length != 1) {
        throw const FormatException('Malformed heartbeat');
      }
      break;
    case 5: // ACK
      if (payload.length != 1 || payload.first > 1) {
        throw const FormatException('Malformed acknowledgement');
      }
      break;
    case 8: // Configuration
      if (payload.length != 2 || payload[0] > 100 || payload[1] > 1) {
        throw const FormatException('Malformed configuration');
      }
      break;
    case 11: // Phone battery
      if (payload.length != 1 || payload.first > 100) {
        throw const FormatException('Malformed phone battery');
      }
      break;
  }
  return WireFrame(version, bytes[3], bytes[5], payload);
}

NavPacket decodeNavigation(List<int> bytes) {
  final f = decodeFrame(bytes);
  if (f.type != 1) throw const FormatException('Not navigation');
  final d = ByteData.sublistView(f.payload);
  if (f.version == 1) {
    if (f.payload.length < 5) {
      throw const FormatException('Malformed v1 packet');
    }
    final streetLength = d.getUint8(4);
    if (streetLength > 31 || f.payload.length != 5 + streetLength) {
      throw const FormatException('Malformed v1 packet');
    }
    const legacyDirections = [
      ManeuverType.straight,
      ManeuverType.left,
      ManeuverType.right,
      ManeuverType.slightLeft,
      ManeuverType.slightRight,
      ManeuverType.sharpLeft,
      ManeuverType.sharpRight,
      ManeuverType.uturn,
      ManeuverType.merge,
      ManeuverType.roundabout,
      ManeuverType.arrive,
      ManeuverType.depart
    ];
    final battery = d.getUint8(3);
    if (d.getUint8(0) >= legacyDirections.length || battery > 100) {
      throw const FormatException('Invalid v1 navigation field');
    }
    return NavPacket(
        direction: legacyDirections[d.getUint8(0)],
        turnDistance: d.getUint16(1, Endian.little),
        heading: 0,
        speedKph: 0,
        remainingDistance: d.getUint16(1, Endian.little),
        arrived: false,
        deviceBattery: battery,
        phoneBattery: 0,
        street: utf8.decode(f.payload.sublist(5, 5 + streetLength)));
  }
  if (f.payload.length < 17 || f.payload.length != 17 + d.getUint8(16)) {
    throw const FormatException('Malformed v2 packet');
  }
  final maneuver = d.getUint8(0);
  final heading = d.getUint16(5, Endian.little);
  final arrived = d.getUint8(13);
  final deviceBattery = d.getUint8(14), phoneBattery = d.getUint8(15);
  if (maneuver >= ManeuverType.values.length || heading > 3599 ||
      arrived > 1 || deviceBattery > 100 || phoneBattery > 100 ||
      d.getUint8(16) > 31) {
    throw const FormatException('Invalid navigation field');
  }
  return NavPacket(
      direction: ManeuverType.values[maneuver],
      turnDistance: d.getUint32(1, Endian.little),
      heading: heading / 10,
      speedKph: d.getUint16(7, Endian.little) / 10,
      remainingDistance: d.getUint32(9, Endian.little),
      arrived: arrived == 1,
      deviceBattery: deviceBattery,
      phoneBattery: phoneBattery,
      street: utf8.decode(f.payload.sublist(17, 17 + d.getUint8(16))));
}

Uint8List acknowledgement(int sequence, [bool accepted = true]) =>
    frame(PacketType.acknowledgement, sequence, [accepted ? 1 : 0]);
Uint8List heartbeat(int sequence) => frame(PacketType.heartbeat, sequence,
    [DateTime.now().millisecondsSinceEpoch ~/ 1000 & 0xff]);
