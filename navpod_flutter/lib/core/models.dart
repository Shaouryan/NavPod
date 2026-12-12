import 'dart:math' as math;
import 'package:flutter/foundation.dart';

@immutable
class GeoPoint {
  const GeoPoint(this.latitude, this.longitude);
  final double latitude;
  final double longitude;
  bool get isInIndia =>
      latitude >= 6 && latitude <= 37.5 && longitude >= 68 && longitude <= 97.6;
  Map<String, dynamic> toJson() => {'lat': latitude, 'lng': longitude};
  factory GeoPoint.fromJson(Map<String, dynamic> json) => GeoPoint(
      (json['lat'] as num).toDouble(), (json['lng'] as num).toDouble());
}

@immutable
class Place {
  const Place(
      {required this.id,
      required this.name,
      required this.address,
      required this.point,
      this.kind = PlaceKind.search});
  final String id;
  final String name;
  final String address;
  final GeoPoint point;
  final PlaceKind kind;
  Place copyWith({PlaceKind? kind}) => Place(
      id: id,
      name: name,
      address: address,
      point: point,
      kind: kind ?? this.kind);
  Map<String, dynamic> toJson() => {
        'id': id,
        'name': name,
        'address': address,
        'point': point.toJson(),
        'kind': kind.name
      };
  factory Place.fromJson(Map<String, dynamic> json) => Place(
      id: json['id'] as String,
      name: json['name'] as String,
      address: json['address'] as String,
      point: GeoPoint.fromJson(json['point'] as Map<String, dynamic>),
      kind: PlaceKind.values.asNameMap()[json['kind']] ?? PlaceKind.search);
}

enum PlaceKind { home, work, favorite, recent, search }

enum ManeuverType {
  straight,
  left,
  right,
  slightLeft,
  slightRight,
  sharpLeft,
  sharpRight,
  uturn,
  merge,
  fork,
  roundabout,
  arrive,
  depart
}

@immutable
class Lane {
  const Lane(this.indications, this.active);
  final List<String> indications;
  final bool active;
}

@immutable
class Maneuver {
  const Maneuver(
      {required this.id,
      required this.type,
      required this.instruction,
      required this.point,
      required this.atDistance,
      this.street = '',
      this.lanes = const []});
  final String id;
  final ManeuverType type;
  final String instruction;
  final GeoPoint point;
  final double atDistance;
  final String street;
  final List<Lane> lanes;
  Map<String, dynamic> toJson() => {
        'id': id,
        'type': type.index,
        'instruction': instruction,
        'point': point.toJson(),
        'atDistance': atDistance,
        'street': street
      };
  factory Maneuver.fromJson(Map<String, dynamic> json) => Maneuver(
      id: json['id'] as String,
      type: ManeuverType.values[(json['type'] as num).toInt()],
      instruction: json['instruction'] as String,
      point: GeoPoint.fromJson(json['point'] as Map<String, dynamic>),
      atDistance: (json['atDistance'] as num).toDouble(),
      street: json['street'] as String? ?? '');
}

@immutable
class NavRoute {
  const NavRoute(
      {required this.id,
      required this.origin,
      required this.destination,
      required this.points,
      required this.maneuvers,
      required this.distanceMeters,
      required this.durationSeconds,
      this.cached = false});
  final String id;
  final Place origin;
  final Place destination;
  final List<GeoPoint> points;
  final List<Maneuver> maneuvers;
  final double distanceMeters;
  final double durationSeconds;
  final bool cached;
  NavRoute copyWith({bool? cached}) => NavRoute(
        id: id,
        origin: origin,
        destination: destination,
        points: points,
        maneuvers: maneuvers,
        distanceMeters: distanceMeters,
        durationSeconds: durationSeconds,
        cached: cached ?? this.cached,
      );
  Map<String, dynamic> toJson() => {
        'id': id,
        'origin': origin.toJson(),
        'destination': destination.toJson(),
        'points': points.map((p) => p.toJson()).toList(),
        'maneuvers': maneuvers.map((m) => m.toJson()).toList(),
        'distance': distanceMeters,
        'duration': durationSeconds,
        'cached': cached
      };
  factory NavRoute.fromJson(Map<String, dynamic> json) => NavRoute(
      id: json['id'] as String,
      origin: Place.fromJson(json['origin'] as Map<String, dynamic>),
      destination: Place.fromJson(json['destination'] as Map<String, dynamic>),
      points: (json['points'] as List)
          .map((p) => GeoPoint.fromJson((p as Map).cast<String, dynamic>()))
          .toList(),
      maneuvers: (json['maneuvers'] as List)
          .map((m) => Maneuver.fromJson((m as Map).cast<String, dynamic>()))
          .toList(),
      distanceMeters: (json['distance'] as num).toDouble(),
      durationSeconds: (json['duration'] as num).toDouble(),
      cached: json['cached'] as bool? ?? false);
}

@immutable
class RideRecord {
  const RideRecord({
    required this.id,
    required this.destination,
    required this.startedAt,
    required this.distanceMeters,
    required this.durationSeconds,
    required this.maxSpeedKph,
  });

  final String id;
  final String destination;
  final DateTime startedAt;
  final double distanceMeters;
  final int durationSeconds;
  final double maxSpeedKph;

  Map<String, dynamic> toJson() => {
        'id': id,
        'destination': destination,
        'startedAt': startedAt.toIso8601String(),
        'distanceMeters': distanceMeters,
        'durationSeconds': durationSeconds,
        'maxSpeedKph': maxSpeedKph,
      };

  factory RideRecord.fromJson(Map<String, dynamic> json) => RideRecord(
        id: json['id'] as String,
        destination: json['destination'] as String,
        startedAt: DateTime.parse(json['startedAt'] as String),
        distanceMeters: (json['distanceMeters'] as num).toDouble(),
        durationSeconds: (json['durationSeconds'] as num).toInt(),
        maxSpeedKph: (json['maxSpeedKph'] as num).toDouble(),
      );
}

@immutable
class NavSettings {
  const NavSettings(
      {this.voiceEnabled = false,
      this.voiceLanguage = 'en-IN',
      this.voiceVolume = .7,
      this.speechRate = .5,
      this.metric = true,
      this.simulation = false,
      this.developerMode = false,
      this.bleDebug = false,
      this.autoReconnect = true,
      this.avoidHighways = false,
      this.avoidTolls = true,
      this.shortestRoute = false,
      this.mapboxToken = '',
      this.deviceAlias = '',
      this.theme = 'dark'});
  final bool voiceEnabled;
  final String voiceLanguage;
  final double voiceVolume;
  final double speechRate;
  final bool metric;
  final bool simulation;
  final bool developerMode;
  final bool bleDebug;
  final bool autoReconnect;
  final bool avoidHighways;
  final bool avoidTolls;
  final bool shortestRoute;
  final String mapboxToken;
  final String deviceAlias;
  final String theme;
  NavSettings copyWith(
          {bool? voiceEnabled,
          String? voiceLanguage,
          double? voiceVolume,
          double? speechRate,
          bool? metric,
          bool? simulation,
          bool? developerMode,
          bool? bleDebug,
          bool? autoReconnect,
          bool? avoidHighways,
          bool? avoidTolls,
          bool? shortestRoute,
          String? mapboxToken,
          String? deviceAlias,
          String? theme}) =>
      NavSettings(
          voiceEnabled: voiceEnabled ?? this.voiceEnabled,
          voiceLanguage: voiceLanguage ?? this.voiceLanguage,
          voiceVolume: voiceVolume ?? this.voiceVolume,
          speechRate: speechRate ?? this.speechRate,
          metric: metric ?? this.metric,
          simulation: simulation ?? this.simulation,
          developerMode: developerMode ?? this.developerMode,
          bleDebug: bleDebug ?? this.bleDebug,
          autoReconnect: autoReconnect ?? this.autoReconnect,
          avoidHighways: avoidHighways ?? this.avoidHighways,
          avoidTolls: avoidTolls ?? this.avoidTolls,
          shortestRoute: shortestRoute ?? this.shortestRoute,
          mapboxToken: mapboxToken ?? this.mapboxToken,
          deviceAlias: deviceAlias ?? this.deviceAlias,
          theme: theme ?? this.theme);
  Map<String, dynamic> toJson() => {
        'voiceEnabled': voiceEnabled,
        'voiceLanguage': voiceLanguage,
        'voiceVolume': voiceVolume,
        'speechRate': speechRate,
        'metric': metric,
        'simulation': simulation,
        'developerMode': developerMode,
        'bleDebug': bleDebug,
        'autoReconnect': autoReconnect,
        'avoidHighways': avoidHighways,
        'avoidTolls': avoidTolls,
        'shortestRoute': shortestRoute,
        'deviceAlias': deviceAlias,
        'theme': theme
      };
  factory NavSettings.fromJson(Map<String, dynamic> json,
          {String token = ''}) =>
      NavSettings(
          voiceEnabled: json['voiceEnabled'] as bool? ?? false,
          voiceLanguage: json['voiceLanguage'] as String? ?? 'en-IN',
          voiceVolume: (json['voiceVolume'] as num? ?? .7).toDouble(),
          speechRate: (json['speechRate'] as num? ?? .5).toDouble(),
          metric: json['metric'] as bool? ?? true,
          simulation: json['simulation'] as bool? ?? false,
          developerMode: json['developerMode'] as bool? ?? false,
          bleDebug: json['bleDebug'] as bool? ?? false,
          autoReconnect: json['autoReconnect'] as bool? ?? true,
          avoidHighways: json['avoidHighways'] as bool? ?? false,
          avoidTolls: json['avoidTolls'] as bool? ?? true,
          shortestRoute: json['shortestRoute'] as bool? ?? false,
          mapboxToken: token,
          deviceAlias: json['deviceAlias'] as String? ?? '',
          theme: json['theme'] as String? ?? 'dark');
}

enum DeviceConnection {
  disconnected,
  scanning,
  connecting,
  connected,
  reconnecting
}

@immutable
class DeviceSnapshot {
  const DeviceSnapshot(
      {this.connection = DeviceConnection.disconnected,
      this.name = 'NavPod',
      this.id,
      this.rssi,
      this.battery,
      this.firmware = '—',
      this.serial = '—',
      this.mtu = 23,
      this.simulated = false,
      this.error});
  final DeviceConnection connection;
  final String name;
  final String? id;
  final int? rssi;
  final int? battery;
  final String firmware;
  final String serial;
  final int mtu;
  final bool simulated;
  final String? error;
  DeviceSnapshot copyWith(
          {DeviceConnection? connection,
          String? name,
          String? id,
          int? rssi,
          int? battery,
          String? firmware,
          String? serial,
          int? mtu,
          bool? simulated,
          String? error,
          bool clearError = false}) =>
      DeviceSnapshot(
          connection: connection ?? this.connection,
          name: name ?? this.name,
          id: id ?? this.id,
          rssi: rssi ?? this.rssi,
          battery: battery ?? this.battery,
          firmware: firmware ?? this.firmware,
          serial: serial ?? this.serial,
          mtu: mtu ?? this.mtu,
          simulated: simulated ?? this.simulated,
          error: clearError ? null : error ?? this.error);
}

@immutable
class NavigationSnapshot {
  const NavigationSnapshot(
      {this.route,
      this.position = const GeoPoint(12.9719, 77.6412),
      this.heading = 0,
      this.speedKph = 0,
      this.maxSpeedKph = 0,
      this.progressMeters = 0,
      this.distanceToTurn = 0,
      this.remainingMeters = 0,
      this.maneuverIndex = 0,
      this.offRoute = false,
      this.recalculating = false,
      this.arrived = false,
      this.paused = false,
      this.simulating = false,
      this.accuracy,
      this.elapsedSeconds = 0});
  final NavRoute? route;
  final GeoPoint position;
  final double heading;
  final double speedKph;
  final double maxSpeedKph;
  final double progressMeters;
  final double distanceToTurn;
  final double remainingMeters;
  final int maneuverIndex;
  final bool offRoute;
  final bool recalculating;
  final bool arrived;
  final bool paused;
  final bool simulating;
  final double? accuracy;
  final int elapsedSeconds;
  ManeuverType get direction => route == null || route!.maneuvers.isEmpty
      ? ManeuverType.straight
      : route!
          .maneuvers[math.min(maneuverIndex, route!.maneuvers.length - 1)].type;
  double get averageSpeedKph =>
      elapsedSeconds <= 0 ? 0 : progressMeters / elapsedSeconds * 3.6;
  NavigationSnapshot copyWith(
          {NavRoute? route,
          GeoPoint? position,
          double? heading,
          double? speedKph,
          double? maxSpeedKph,
          double? progressMeters,
          double? distanceToTurn,
          double? remainingMeters,
          int? maneuverIndex,
          bool? offRoute,
          bool? recalculating,
          bool? arrived,
          bool? paused,
          bool? simulating,
          double? accuracy,
          int? elapsedSeconds}) =>
      NavigationSnapshot(
          route: route ?? this.route,
          position: position ?? this.position,
          heading: heading ?? this.heading,
          speedKph: speedKph ?? this.speedKph,
          maxSpeedKph: maxSpeedKph ?? this.maxSpeedKph,
          progressMeters: progressMeters ?? this.progressMeters,
          distanceToTurn: distanceToTurn ?? this.distanceToTurn,
          remainingMeters: remainingMeters ?? this.remainingMeters,
          maneuverIndex: maneuverIndex ?? this.maneuverIndex,
          offRoute: offRoute ?? this.offRoute,
          recalculating: recalculating ?? this.recalculating,
          arrived: arrived ?? this.arrived,
          paused: paused ?? this.paused,
          simulating: simulating ?? this.simulating,
          accuracy: accuracy ?? this.accuracy,
          elapsedSeconds: elapsedSeconds ?? this.elapsedSeconds);
}
