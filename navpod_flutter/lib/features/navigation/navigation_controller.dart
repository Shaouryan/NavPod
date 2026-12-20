import 'dart:async';
import 'dart:math' as math;
import 'package:battery_plus/battery_plus.dart';
import 'package:flutter_riverpod/flutter_riverpod.dart';
import 'package:flutter_tts/flutter_tts.dart';
import 'package:geolocator/geolocator.dart';
import '../../core/geo.dart';
import '../../core/models.dart';
import '../../core/permissions.dart';
import '../../core/protocol.dart';
import '../bluetooth/ble_repository.dart';
import '../maps/mapbox_repository.dart';
import 'location_repository.dart';

class NavigationController extends StateNotifier<NavigationSnapshot> {
  NavigationController(this._location, this._permissions, this._ble, this._maps,
      this._settings, this._saveRide, this._saveCachedRoute)
      : super(const NavigationSnapshot());
  final LocationRepository _location;
  final AppPermissions _permissions;
  final BleRepository _ble;
  final MapsRepository Function() _maps;
  final NavSettings Function() _settings;
  final Future<void> Function(RideRecord) _saveRide;
  final Future<void> Function(NavRoute) _saveCachedRoute;
  final _gpsFilter = GpsKalmanFilter();
  final _tts = FlutterTts();
  final _spoken = <String>{};
  StreamSubscription<Position>? _positionSubscription;
  Timer? _simulationTimer, _clockTimer;
  List<double> _distances = const [];
  int _offRouteFixes = 0, _lastPacketBucket = -1, _lastPacketManeuver = -1;
  DateTime _lastPacketAt = DateTime.fromMillisecondsSinceEpoch(0),
      _startedAt = DateTime.now();
  DateTime _lastRouteAt = DateTime.fromMillisecondsSinceEpoch(0);
  double _lastRouteProgress = -1e9;
  bool _rerouting = false;
  bool _rideRecorded = false;
  double _maxSpeedKph = 0;

  Future<void> start(NavRoute route, {required bool simulate}) async {
    await _stopSources();
    if (!route.cached) {
      await _saveCachedRoute(route);
    }
    _distances = cumulativeDistances(route.points);
    _spoken.clear();
    _offRouteFixes = 0;
    _lastPacketBucket = -1;
    _lastPacketManeuver = -1;
    _lastRouteAt = DateTime.fromMillisecondsSinceEpoch(0);
    _lastRouteProgress = -1e9;
    _startedAt = DateTime.now();
    _rideRecorded = false;
    _maxSpeedKph = 0;
    _gpsFilter.reset();
    final start = pointAlong(route, 0, _distances);
    state = NavigationSnapshot(
        route: route,
        position: start,
        remainingMeters: route.distanceMeters,
        distanceToTurn: route.maneuvers.length > 1
            ? route.maneuvers[1].atDistance
            : route.distanceMeters,
        simulating: simulate);
    _startClock();
    if (simulate) {
      _startSimulation();
      return;
    }
    try {
      await _permissions.ensureNavigation();
      final current = await _location.current();
      _ingest(GeoPoint(current.latitude, current.longitude),
          current.speed * 3.6, current.heading, current.accuracy);
      _positionSubscription = _location.positions().listen(
          (p) => _ingest(GeoPoint(p.latitude, p.longitude), p.speed * 3.6,
              p.heading, p.accuracy), onError: (Object error) {
        state = state.copyWith(offRoute: true);
      });
    } catch (_) {
      await _stopSources();
      state = const NavigationSnapshot();
      rethrow;
    }
  }

  void _startClock() {
    _clockTimer?.cancel();
    _clockTimer = Timer.periodic(const Duration(seconds: 1), (_) {
      if (!state.paused) {
        state = state.copyWith(
            elapsedSeconds: DateTime.now().difference(_startedAt).inSeconds);
      }
    });
  }

  void _startSimulation() {
    _simulationTimer = Timer.periodic(const Duration(milliseconds: 100), (_) {
      if (state.paused || state.route == null || state.arrived) return;
      final speed = 38 + 6 * (DateTime.now().millisecond / 1000 - .5);
      final progress = (state.progressMeters + speed / 3.6 * .1 * 6)
          .clamp(0, _distances.last)
          .toDouble();
      final point = pointAlong(state.route!, progress, _distances);
      final ahead = pointAlong(state.route!,
          (progress + 8).clamp(0, _distances.last).toDouble(), _distances);
      _ingest(point, speed, bearingDegrees(point, ahead), 5,
          simulatedProgress: progress);
    });
  }

  void _ingest(GeoPoint point, double speed, double heading, double? accuracy,
      {double? simulatedProgress}) {
    final route = state.route;
    if (route == null || state.paused || state.arrived) return;
    if (simulatedProgress == null && accuracy != null && accuracy > 100) return;
    if (simulatedProgress == null) {
      point = _gpsFilter.filter(point, accuracyMeters: accuracy ?? 25);
    }
    speed = speed.isFinite ? speed.clamp(0, 240).toDouble() : 0;
    _maxSpeedKph = math.max(_maxSpeedKph, speed);
    final previousHeading = state.heading;
    if (heading.isFinite && heading >= 0) {
      final delta = ((heading - previousHeading + 540) % 360) - 180;
      heading = (previousHeading + delta * .35 + 360) % 360;
    }
    final projection = projectOnRoute(route, point, _distances);
    final offRoute = simulatedProgress == null && projection.distance > 65;
    final progress = simulatedProgress ??
        (offRoute ? state.progressMeters : projection.progress);
    _offRouteFixes = offRoute ? _offRouteFixes + 1 : 0;
    var maneuverIndex =
        route.maneuvers.indexWhere((m) => m.atDistance > progress + 3);
    if (maneuverIndex <= 0) maneuverIndex = route.maneuvers.length - 1;
    final next = route.maneuvers[maneuverIndex];
    final arrived = distanceMeters(point, route.destination.point) < 25 ||
        progress >= _distances.last - 2;
    state = state.copyWith(
        position: point,
        heading: heading.isFinite && heading >= 0
            ? heading
            : bearingDegrees(
                point,
                pointAlong(
                    route,
                    (progress + 5).clamp(0, _distances.last).toDouble(),
                    _distances)),
        speedKph: speed,
        maxSpeedKph: _maxSpeedKph,
        progressMeters: progress,
        distanceToTurn: (next.atDistance - progress)
            .clamp(0, route.distanceMeters)
            .toDouble(),
        remainingMeters: (_distances.last - progress)
            .clamp(0, route.distanceMeters)
            .toDouble(),
        maneuverIndex: maneuverIndex,
        offRoute: offRoute,
        arrived: arrived,
        accuracy: accuracy);
    if (arrived) {
      _arrive();
      return;
    }
    _sendPacket();
    _maybeSendRoute();
    _speakIfNeeded();
    if (_offRouteFixes >= 3 && !_rerouting) _recalculate();
  }

  Future<void> _recalculate() async {
    final route = state.route;
    if (route == null || route.cached) return;
    _rerouting = true;
    state = state.copyWith(recalculating: true);
    try {
      final origin = Place(
          id: 'gps',
          name: 'Current location',
          address: 'Live GPS position',
          point: state.position);
      final updated =
          await _maps().route(origin, route.destination, _settings());
      await _saveCachedRoute(updated);
      _distances = cumulativeDistances(updated.points);
      _offRouteFixes = 0;
      state = state.copyWith(
          route: updated,
          progressMeters: 0,
          offRoute: false,
          recalculating: false);
      // New polyline after reroute: push it immediately, bypassing throttle.
      _maybeSendRoute(force: true);
    } catch (_) {
      state = state.copyWith(recalculating: false);
    } finally {
      _rerouting = false;
    }
  }

  Future<void> _sendPacket() async {
    if (_ble.snapshot.connection != DeviceConnection.connected ||
        state.route == null) {
      return;
    }
    final bucket = (state.distanceToTurn / 10).round();
    final now = DateTime.now();
    if (_lastPacketManeuver == state.maneuverIndex &&
        _lastPacketBucket == bucket &&
        now.difference(_lastPacketAt).inMilliseconds < 1000) {
      return;
    }
    _lastPacketManeuver = state.maneuverIndex;
    _lastPacketBucket = bucket;
    _lastPacketAt = now;
    final maneuver = state.route!.maneuvers[state.maneuverIndex];
    try {
      final phoneBattery = await Battery().batteryLevel;
      await _ble.sendNavigation(NavPacket(
          direction: state.direction,
          turnDistance: state.distanceToTurn.round(),
          heading: state.heading,
          speedKph: state.speedKph,
          remainingDistance: state.remainingMeters.round(),
          arrived: state.arrived,
          deviceBattery: _ble.snapshot.battery ?? 0,
          phoneBattery: phoneBattery,
          street: maneuver.street));
    } catch (_) {
      /* Packet log surfaces ACK/transport errors without interrupting guidance. */
    }
  }

  /// Sends the heading-up route window (type 15) at most every 2 s or every
  /// 15 m of progress, mirroring the nav-card throttle in [_sendPacket].
  /// [force] bypasses the throttle (used right after a reroute).
  void _maybeSendRoute({bool force = false}) {
    final route = state.route;
    if (route == null || state.paused || state.arrived) return;
    if (_ble.snapshot.connection != DeviceConnection.connected) return;
    final now = DateTime.now();
    final moved = state.progressMeters - _lastRouteProgress;
    if (!force &&
        now.difference(_lastRouteAt).inMilliseconds < 2000 &&
        moved < 15) {
      return;
    }
    final points = routeAhead(route, state.position, state.progressMeters,
        state.heading,
        distances: _distances);
    if (points.isEmpty) return;
    _lastRouteAt = now;
    _lastRouteProgress = state.progressMeters;
    unawaited(_trySendRoute(points));
  }

  Future<void> _trySendRoute(List<(int, int)> points) async {
    try {
      await _ble.sendRoute(
          points: points, windowMeters: kRouteWindowAheadMeters.round());
    } catch (_) {
      /* Packet log surfaces transport errors without interrupting guidance. */
    }
  }

  Future<void> _speakIfNeeded() async {
    final settings = _settings();
    if (!settings.voiceEnabled || state.route == null) return;
    final threshold = state.distanceToTurn <= 45
        ? 45
        : state.distanceToTurn <= 220
            ? 220
            : null;
    if (threshold == null) return;
    final key = '${state.route!.id}-${state.maneuverIndex}-$threshold';
    if (_spoken.contains(key)) return;
    _spoken.add(key);
    final hindi = settings.voiceLanguage.startsWith('hi');
    final prompt = switch (state.direction) {
      ManeuverType.left ||
      ManeuverType.slightLeft ||
      ManeuverType.sharpLeft =>
        hindi ? 'बाएँ मुड़ें' : 'Turn left',
      ManeuverType.right ||
      ManeuverType.slightRight ||
      ManeuverType.sharpRight =>
        hindi ? 'दाएँ मुड़ें' : 'Turn right',
      ManeuverType.uturn => hindi ? 'यू-टर्न लें' : 'Take U-turn',
      ManeuverType.arrive => hindi ? 'गंतव्य आगे है' : 'Destination ahead',
      _ => hindi ? 'सीधे चलें' : 'Continue straight',
    };
    await _tts.setLanguage(settings.voiceLanguage);
    await _tts.setVolume(settings.voiceVolume);
    await _tts.setSpeechRate(settings.speechRate);
    await _tts.speak(prompt);
  }

  Future<void> pause() async {
    await _stopSources();
    state = state.copyWith(paused: true);
    await _tts.stop();
  }

  Future<void> resume() async {
    if (state.route == null) return;
    state = state.copyWith(paused: false);
    _startClock();
    if (state.simulating) {
      _startSimulation();
      return;
    }
    _positionSubscription = _location.positions().listen((p) => _ingest(
        GeoPoint(p.latitude, p.longitude),
        p.speed * 3.6,
        p.heading,
        p.accuracy));
  }

  Future<void> stop() async {
    await _recordRide();
    await _stopSources();
    await _tts.stop();
    state = const NavigationSnapshot();
  }

  Future<void> _recordRide() async {
    final route = state.route;
    if (_rideRecorded ||
        route == null ||
        state.elapsedSeconds < 10 ||
        state.progressMeters < 20) {
      return;
    }
    _rideRecorded = true;
    await _saveRide(RideRecord(
        id: '${_startedAt.microsecondsSinceEpoch}',
        destination: route.destination.name,
        startedAt: _startedAt,
        distanceMeters: state.progressMeters,
        durationSeconds: DateTime.now().difference(_startedAt).inSeconds,
        maxSpeedKph: _maxSpeedKph));
  }

  Future<void> _arrive() async {
    await _recordRide();
    await _stopSources();
    _lastPacketManeuver = -1;
    await _sendPacket();
    if (_settings().voiceEnabled) {
      await _tts.speak(_settings().voiceLanguage.startsWith('hi')
          ? 'आप पहुँच गए'
          : 'You have arrived');
    }
  }

  Future<void> _stopSources() async {
    await _positionSubscription?.cancel();
    _positionSubscription = null;
    _simulationTimer?.cancel();
    _clockTimer?.cancel();
    _simulationTimer = null;
    _clockTimer = null;
  }

  @override
  void dispose() {
    unawaited(_stopSources());
    unawaited(_tts.stop());
    super.dispose();
  }
}
