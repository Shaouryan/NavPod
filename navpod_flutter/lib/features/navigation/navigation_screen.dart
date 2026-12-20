import 'dart:async';
import 'dart:convert';

import 'package:battery_plus/battery_plus.dart';
import 'package:flutter_riverpod/flutter_riverpod.dart';
import 'package:go_router/go_router.dart';
import 'package:mapbox_maps_flutter/mapbox_maps_flutter.dart' as mapbox;
import 'package:material_ui/material_ui.dart';

import '../../core/app_controller.dart';
import '../../core/geo.dart';
import '../../core/models.dart';
import '../../widgets/tft_display.dart';

const _carbon = Color(0xff050606);
const _ivory = Color(0xfff5f3ef);
const _lime = Color(0xffc8ff00);
const _panel = Color(0xff121414);
const _panelRaised = Color(0xff1a1d1b);
const _muted = Color(0xffa09f9b);
const _border = Color(0xff2d302e);
const _connected = Color(0xff4bd17d);
const _attention = Color(0xffffc247);
const _error = Color(0xffff625c);

class NavigationScreen extends ConsumerStatefulWidget {
  const NavigationScreen({super.key});

  @override
  ConsumerState<NavigationScreen> createState() => _NavigationScreenState();
}

class _NavigationScreenState extends ConsumerState<NavigationScreen> {
  late final PageController _pageController = PageController();

  @override
  void dispose() {
    _pageController.dispose();
    super.dispose();
  }

  @override
  Widget build(BuildContext context) {
    final snapshot = ref.watch(navigationControllerProvider);
    final metric =
        ref.watch(appControllerProvider.select((s) => s.settings.metric));
    final hasMapToken = ref.watch(
        appControllerProvider.select((s) => s.settings.mapboxToken.isNotEmpty));
    final ble = ref.watch(bleRepositoryProvider);

    ref.listen<NavigationSnapshot>(navigationControllerProvider,
        (previous, next) {
      if (next.arrived && previous?.arrived != true) {
        Timer(const Duration(seconds: 3), () async {
          await ref.read(navigationControllerProvider.notifier).stop();
          if (context.mounted) context.go('/');
        });
      }
    });

    if (snapshot.route == null) {
      return Scaffold(
        backgroundColor: _carbon,
        body: Center(
          child: FilledButton(
            onPressed: () => context.go('/'),
            child: const Text('No active route · Home'),
          ),
        ),
      );
    }

    final pages = <Widget>[
      _RouteMap(
        key: ValueKey(snapshot.route!.id),
        route: snapshot.route!,
        snapshot: snapshot,
        metric: metric,
        hasMapToken: hasMapToken,
        deviceStream: ble.state,
        initialDevice: ble.snapshot,
      ),
      // Keep the physical-display preview page unchanged.
      ColoredBox(
        color: const Color(0xff222222),
        child: Center(child: TftDisplay(snapshot: snapshot, metric: metric)),
      ),
      _StatsPage(snapshot: snapshot, metric: metric),
      const _RideControls(),
    ];

    return Scaffold(
      backgroundColor: _carbon,
      body: ClipRect(
        child: PageView.builder(
          controller: _pageController,
          clipBehavior: Clip.hardEdge,
          itemCount: pages.length,
          itemBuilder: (context, index) => _FadePage(
            controller: _pageController,
            index: index,
            pageCount: pages.length,
            child: pages[index],
          ),
        ),
      ),
    );
  }
}


/// Cross-fades full-screen ride pages instead of sliding the native map view
/// across adjacent pages. The content stays viewport-aligned while PageView
/// continues to provide the familiar horizontal swipe gesture.
class _FadePage extends StatelessWidget {
  const _FadePage({
    required this.controller,
    required this.index,
    required this.pageCount,
    required this.child,
  });

  final PageController controller;
  final int index;
  final int pageCount;
  final Widget child;

  @override
  Widget build(BuildContext context) => AnimatedBuilder(
        animation: controller,
        builder: (context, _) {
          final rawPage = controller.hasClients
              ? controller.page ?? controller.initialPage.toDouble()
              : controller.initialPage.toDouble();
          final page = rawPage
              .clamp(0.0, (pageCount - 1).toDouble())
              .toDouble();
          final delta = page - index;
          final opacity =
              (1.0 - delta.abs()).clamp(0.0, 1.0).toDouble();
          final width = MediaQuery.sizeOf(context).width;
          return Transform.translate(
            offset: Offset(delta * width, 0),
            child: IgnorePointer(
              ignoring: delta.abs() > .5,
              child: Opacity(opacity: opacity, child: child),
            ),
          );
        },
      );
}

class _RouteMap extends StatefulWidget {
  const _RouteMap({
    super.key,
    required this.route,
    required this.snapshot,
    required this.metric,
    required this.hasMapToken,
    required this.deviceStream,
    required this.initialDevice,
  });

  final NavRoute route;
  final NavigationSnapshot snapshot;
  final bool metric;
  final bool hasMapToken;
  final Stream<DeviceSnapshot> deviceStream;
  final DeviceSnapshot initialDevice;

  @override
  State<_RouteMap> createState() => _RouteMapState();
}

class _RouteMapState extends State<_RouteMap> {
  mapbox.MapboxMap? _map;
  bool _routeInstalled = false;
  bool _mapLoaded = false;
  String? _mapError;
  Timer? _mapLoadTimer;

  @override
  void initState() {
    super.initState();
    if (widget.hasMapToken) _startMapLoadTimer();
  }

  @override
  void didUpdateWidget(covariant _RouteMap oldWidget) {
    super.didUpdateWidget(oldWidget);
    if (!oldWidget.hasMapToken && widget.hasMapToken) {
      _mapLoaded = false;
      _mapError = null;
      _startMapLoadTimer();
    }
  }

  void _startMapLoadTimer() {
    _mapLoadTimer?.cancel();
    _mapLoadTimer = Timer(const Duration(seconds: 15), () {
      if (mounted && !_mapLoaded && _mapError == null) {
        setState(() => _mapError =
            'The route map is taking longer than expected. Check your connection and Mapbox token.');
      }
    });
  }

  @override
  void dispose() {
    _mapLoadTimer?.cancel();
    super.dispose();
  }

  Future<void> _recenterMap() async {
    final map = _map;
    if (map == null) return;

    final position = widget.snapshot.position;
    try {
      final camera = await map.getCameraState();
      await map.easeTo(
        mapbox.CameraOptions(
          center: mapbox.Point(
            coordinates: mapbox.Position(position.longitude, position.latitude),
          ),
          zoom: camera.zoom,
          bearing: camera.bearing,
          pitch: camera.pitch,
        ),
        mapbox.MapAnimationOptions(duration: 650, startDelay: 0),
      );
    } catch (_) {
      // Keep navigation usable if the map camera is temporarily unavailable.
    }
  }

  Future<void> _installRoute() async {
    final map = _map;
    if (map == null || _routeInstalled) return;
    _routeInstalled = true;
    final route = widget.route;
    final center = widget.snapshot.position;
    try {
      await map.addSource(mapbox.GeoJsonSource(
        id: 'qunav-route',
        data: jsonEncode({
          'type': 'Feature',
          'properties': <String, Object>{},
          'geometry': {
            'type': 'LineString',
            'coordinates':
                route.points.map((p) => [p.longitude, p.latitude]).toList(),
          },
        }),
      ));
      // A broad, translucent stroke under the route gives it a restrained glow.
      await map.addLayer(mapbox.LineLayer(
        id: 'qunav-route-glow',
        sourceId: 'qunav-route',
        lineColor: const Color(0x44c8ff00).toARGB32(),
        lineWidth: 14,
        lineCap: mapbox.LineCap.ROUND,
        lineJoin: mapbox.LineJoin.ROUND,
      ));
      await map.addLayer(mapbox.LineLayer(
        id: 'qunav-route-line',
        sourceId: 'qunav-route',
        lineColor: _lime.toARGB32(),
        lineWidth: 6,
        lineCap: mapbox.LineCap.ROUND,
        lineJoin: mapbox.LineJoin.ROUND,
      ));
      await map.setCamera(mapbox.CameraOptions(
        center: mapbox.Point(
            coordinates: mapbox.Position(center.longitude, center.latitude)),
        zoom: 13,
      ));
    } catch (_) {
      _routeInstalled = false;
      if (mounted) {
        setState(() => _mapError =
            'The route could not be drawn on the map. Navigation guidance is still available.');
      }
    }
  }

  @override
  Widget build(BuildContext context) {
    final center = widget.snapshot.position;
    final progress = _routeProgress(widget.snapshot);

    return Stack(
      fit: StackFit.expand,
      children: [
        if (widget.hasMapToken)
          mapbox.MapWidget(
            styleUri: mapbox.MapboxStyles.MAPBOX_STREETS,
            viewport: mapbox.CameraViewportState(
              center: mapbox.Point(
                coordinates: mapbox.Position(center.longitude, center.latitude),
              ),
              zoom: 13.0,
            ),
            onMapCreated: (map) => _map = map,
            onMapLoadedListener: (_) {
              if (!mounted) return;
              _mapLoadTimer?.cancel();
              setState(() => _mapLoaded = true);
            },
            onMapLoadErrorListener: (_) {
              if (!mounted) return;
              _mapLoadTimer?.cancel();
              setState(() => _mapError =
                  'The route map could not load. Check your internet connection or Mapbox token.');
            },
            onStyleLoadedListener: (_) => _installRoute(),
          )
        else
          const _MapUnavailable(),
        if (widget.hasMapToken && !_mapLoaded && _mapError == null)
          const Center(
            child: CircularProgressIndicator(color: _lime),
          ),
        if (_mapError != null)
          Center(
            child: Padding(
              padding: const EdgeInsets.symmetric(horizontal: 28),
              child: _MapNotice(message: _mapError!),
            ),
          ),
        if (widget.hasMapToken)
          const Positioned(
            left: 12,
            bottom: 224,
            child: Text(
              'Map data © Mapbox',
              style: TextStyle(color: _muted, fontSize: 10),
            ),
          ),
        if (widget.hasMapToken && _mapLoaded)
          Positioned(
            left: 14,
            bottom: 284,
            child: Material(
              color: _panel.withValues(alpha: .97),
              shape: const CircleBorder(
                side: BorderSide(color: _border),
              ),
              elevation: 5,
              child: IconButton(
                tooltip: 'Recenter on current position',
                onPressed: _recenterMap,
                icon: const Icon(
                  Icons.my_location_rounded,
                  color: _lime,
                  size: 21,
                ),
              ),
            ),
          ),
        Positioned(
          top: 0,
          left: 0,
          right: 0,
          height: 150,
          child: IgnorePointer(
            child: DecoratedBox(
              decoration: BoxDecoration(
                gradient: LinearGradient(
                  begin: Alignment.topCenter,
                  end: Alignment.bottomCenter,
                  colors: [
                    _carbon.withValues(alpha: .96),
                    _carbon.withValues(alpha: .78),
                    _carbon.withValues(alpha: 0),
                  ],
                  stops: const [0, .55, 1],
                ),
              ),
            ),
          ),
        ),
        Positioned(
          left: 0,
          right: 0,
          top: 0,
          child: SafeArea(
            bottom: false,
            child: Padding(
              padding: const EdgeInsets.fromLTRB(14, 10, 14, 0),
              child: StreamBuilder<DeviceSnapshot>(
                stream: widget.deviceStream,
                initialData: widget.initialDevice,
                builder: (context, deviceSnapshot) => _NavigationTopBar(
                  route: widget.route,
                  snapshot: widget.snapshot,
                  device: deviceSnapshot.data ?? widget.initialDevice,
                ),
              ),
            ),
          ),
        ),
        Positioned(
          left: 0,
          right: 0,
          bottom: 0,
          height: 310,
          child: IgnorePointer(
            child: DecoratedBox(
              decoration: BoxDecoration(
                gradient: LinearGradient(
                  begin: Alignment.topCenter,
                  end: Alignment.bottomCenter,
                  colors: [
                    _carbon.withValues(alpha: 0),
                    _carbon.withValues(alpha: .78),
                    _carbon.withValues(alpha: .98),
                  ],
                  stops: const [0, .48, 1],
                ),
              ),
            ),
          ),
        ),
        Positioned(
          left: 12,
          right: 12,
          bottom: 0,
          child: SafeArea(
            top: false,
            child: Padding(
              padding: const EdgeInsets.only(bottom: 12),
              child: _InstructionCard(
                route: widget.route,
                snapshot: widget.snapshot,
                metric: widget.metric,
                progress: progress,
              ),
            ),
          ),
        ),
      ],
    );
  }
}

class _MapUnavailable extends StatelessWidget {
  const _MapUnavailable();

  @override
  Widget build(BuildContext context) => const ColoredBox(
        color: _carbon,
        child: Center(
          child: Padding(
            padding: EdgeInsets.all(28),
            child: Column(
              mainAxisSize: MainAxisSize.min,
              children: [
                Icon(Icons.map_outlined, size: 46, color: _muted),
                SizedBox(height: 14),
                Text(
                  'Map preview unavailable',
                  style: TextStyle(
                    color: _ivory,
                    fontSize: 17,
                    fontWeight: FontWeight.w700,
                  ),
                ),
                SizedBox(height: 6),
                Text(
                  'Add a Mapbox public token in Settings to see the map. Route guidance remains available below.',
                  textAlign: TextAlign.center,
                  style: TextStyle(color: _muted, height: 1.4),
                ),
              ],
            ),
          ),
        ),
      );
}

class _MapNotice extends StatelessWidget {
  const _MapNotice({required this.message});
  final String message;

  @override
  Widget build(BuildContext context) => Container(
        padding: const EdgeInsets.all(16),
        decoration: BoxDecoration(
          color: _panel,
          borderRadius: BorderRadius.circular(18),
          border: Border.all(color: _border),
        ),
        child: Row(
          children: [
            const Icon(Icons.info_outline_rounded, color: _muted),
            const SizedBox(width: 12),
            Expanded(
              child: Text(
                message,
                textAlign: TextAlign.center,
                style: const TextStyle(color: _ivory, height: 1.4),
              ),
            ),
          ],
        ),
      );
}

class _NavigationTopBar extends StatelessWidget {
  const _NavigationTopBar({
    required this.route,
    required this.snapshot,
    required this.device,
  });

  final NavRoute route;
  final NavigationSnapshot snapshot;
  final DeviceSnapshot device;

  @override
  Widget build(BuildContext context) {
    final eta = snapshot.arrived ? 'Arrived' : _arrivalTime(context, snapshot);
    final mode = snapshot.paused
        ? 'PAUSED'
        : snapshot.recalculating
            ? 'REROUTING'
            : snapshot.offRoute
                ? 'OFF ROUTE'
                : snapshot.simulating
                    ? 'SIMULATION'
                    : 'LIVE GPS';
    return Container(
      padding: const EdgeInsets.symmetric(horizontal: 14, vertical: 12),
      decoration: BoxDecoration(
        color: _panel.withValues(alpha: .96),
        borderRadius: BorderRadius.circular(18),
        border: Border.all(color: _border),
        boxShadow: [
          BoxShadow(
            color: Colors.black.withValues(alpha: .16),
            blurRadius: 18,
            offset: const Offset(0, 6),
          ),
        ],
      ),
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.start,
        mainAxisSize: MainAxisSize.min,
        children: [
          Row(
            children: [
              Expanded(
                child: Text(
                  route.destination.name,
                  maxLines: 1,
                  overflow: TextOverflow.ellipsis,
                  style: const TextStyle(
                    color: _ivory,
                    fontSize: 16,
                    fontWeight: FontWeight.w700,
                    letterSpacing: -.2,
                  ),
                ),
              ),
              const SizedBox(width: 12),
              _EtaPill(label: eta),
            ],
          ),
          const SizedBox(height: 9),
          Row(
            children: [
              _ConnectionPill(device: device),
              const SizedBox(width: 9),
              Container(width: 3, height: 3, color: _border),
              const SizedBox(width: 9),
              Expanded(
                child: Text(
                  mode,
                  maxLines: 1,
                  overflow: TextOverflow.ellipsis,
                  style: const TextStyle(
                    color: _muted,
                    fontSize: 10,
                    fontWeight: FontWeight.w700,
                    letterSpacing: .8,
                  ),
                ),
              ),
            ],
          ),
        ],
      ),
    );
  }
}

class _ConnectionPill extends StatelessWidget {
  const _ConnectionPill({required this.device});
  final DeviceSnapshot device;

  @override
  Widget build(BuildContext context) {
    final color = device.error != null
        ? _error
        : device.connection == DeviceConnection.connected
            ? _connected
            : _attention;
    final label = device.error != null
        ? 'POD ERROR'
        : device.connection == DeviceConnection.connected
            ? 'POD CONNECTED'
            : switch (device.connection) {
                DeviceConnection.scanning => 'POD SEARCHING',
                DeviceConnection.connecting => 'POD CONNECTING',
                DeviceConnection.reconnecting => 'POD RECONNECTING',
                DeviceConnection.disconnected => 'POD OFFLINE',
                DeviceConnection.connected => 'POD CONNECTED',
              };

    return Container(
      padding: const EdgeInsets.symmetric(horizontal: 8, vertical: 5),
      decoration: BoxDecoration(
        color: color.withValues(alpha: .12),
        borderRadius: BorderRadius.circular(20),
      ),
      child: Row(
        mainAxisSize: MainAxisSize.min,
        children: [
          Container(
            width: 6,
            height: 6,
            decoration: BoxDecoration(color: color, shape: BoxShape.circle),
          ),
          const SizedBox(width: 6),
          Text(
            label,
            style: TextStyle(
              color: color,
              fontSize: 9,
              fontWeight: FontWeight.w800,
              letterSpacing: .35,
            ),
          ),
        ],
      ),
    );
  }
}

class _EtaPill extends StatelessWidget {
  const _EtaPill({required this.label});
  final String label;

  @override
  Widget build(BuildContext context) => Row(
        mainAxisSize: MainAxisSize.min,
        children: [
          const Icon(Icons.schedule_rounded, size: 14, color: _lime),
          const SizedBox(width: 5),
          Text(
            label,
            style: const TextStyle(
              color: _ivory,
              fontSize: 12,
              fontWeight: FontWeight.w700,
            ),
          ),
        ],
      );
}

class _InstructionCard extends StatelessWidget {
  const _InstructionCard({
    required this.route,
    required this.snapshot,
    required this.metric,
    required this.progress,
  });

  final NavRoute route;
  final NavigationSnapshot snapshot;
  final bool metric;
  final double progress;

  @override
  Widget build(BuildContext context) {
    final maneuver = route.maneuvers.isEmpty
        ? null
        : route.maneuvers[snapshot.maneuverIndex
            .clamp(0, route.maneuvers.length - 1)
            .toInt()];
    final instruction = snapshot.arrived
        ? 'You have arrived'
        : maneuver?.instruction.trim().isNotEmpty == true
            ? maneuver!.instruction.trim()
            : _fallbackInstruction(snapshot.direction);
    final street = maneuver?.street.trim().isNotEmpty == true
        ? maneuver!.street.trim()
        : 'Follow the route';
    final distance = snapshot.arrived
        ? 'Arrived'
        : formatDistance(snapshot.distanceToTurn, metric);
    final remaining = snapshot.arrived
        ? (metric ? '0 m' : '0 ft')
        : formatDistance(snapshot.remainingMeters, metric);
    final eta = snapshot.arrived ? 'Arrived' : _arrivalTime(context, snapshot);

    return Container(
      padding: const EdgeInsets.fromLTRB(16, 15, 16, 14),
      decoration: BoxDecoration(
        color: _panel.withValues(alpha: .98),
        borderRadius: BorderRadius.circular(22),
        border: Border.all(color: _border),
        boxShadow: [
          BoxShadow(
            color: Colors.black.withValues(alpha: .28),
            blurRadius: 24,
            offset: const Offset(0, 8),
          ),
        ],
      ),
      child: Column(
        mainAxisSize: MainAxisSize.min,
        crossAxisAlignment: CrossAxisAlignment.start,
        children: [
          ClipRRect(
            borderRadius: BorderRadius.circular(6),
            child: LinearProgressIndicator(
              value: progress,
              minHeight: 4,
              color: _lime,
              backgroundColor: _border,
            ),
          ),
          const SizedBox(height: 15),
          Row(
            children: [
              Container(
                width: 50,
                height: 50,
                decoration: BoxDecoration(
                  color: _panelRaised,
                  borderRadius: BorderRadius.circular(15),
                  border: Border.all(color: _border),
                ),
                child: Icon(
                  snapshot.arrived
                      ? Icons.flag_rounded
                      : _maneuverIcon(maneuver?.type ?? snapshot.direction),
                  color: _lime,
                  size: 27,
                ),
              ),
              const SizedBox(width: 12),
              Expanded(
                child: Column(
                  crossAxisAlignment: CrossAxisAlignment.start,
                  children: [
                    Text(
                      instruction,
                      maxLines: 2,
                      overflow: TextOverflow.ellipsis,
                      style: const TextStyle(
                        color: _ivory,
                        fontSize: 16,
                        fontWeight: FontWeight.w700,
                        height: 1.15,
                      ),
                    ),
                    const SizedBox(height: 5),
                    Text(
                      street,
                      maxLines: 1,
                      overflow: TextOverflow.ellipsis,
                      style: const TextStyle(
                        color: _muted,
                        fontSize: 12,
                      ),
                    ),
                  ],
                ),
              ),
              const SizedBox(width: 10),
              Text(
                distance,
                textAlign: TextAlign.end,
                style: const TextStyle(
                  color: _lime,
                  fontSize: 16,
                  fontWeight: FontWeight.w800,
                ),
              ),
            ],
          ),
          const SizedBox(height: 14),
          const Divider(height: 1),
          const SizedBox(height: 11),
          Row(
            children: [
              Expanded(child: _TripMetric(label: 'ETA', value: eta)),
              Container(width: 1, height: 28, color: _border),
              Expanded(
                child: _TripMetric(label: 'REMAINING', value: remaining),
              ),
            ],
          ),
        ],
      ),
    );
  }
}

class _TripMetric extends StatelessWidget {
  const _TripMetric({required this.label, required this.value});
  final String label;
  final String value;

  @override
  Widget build(BuildContext context) => Padding(
        padding: const EdgeInsets.symmetric(horizontal: 10),
        child: Column(
          crossAxisAlignment: CrossAxisAlignment.start,
          children: [
            Text(
              label,
              style: const TextStyle(
                color: _muted,
                fontSize: 9,
                fontWeight: FontWeight.w700,
                letterSpacing: .8,
              ),
            ),
            const SizedBox(height: 3),
            Text(
              value,
              maxLines: 1,
              overflow: TextOverflow.ellipsis,
              style: const TextStyle(
                color: _ivory,
                fontSize: 13,
                fontWeight: FontWeight.w700,
              ),
            ),
          ],
        ),
      );
}

IconData _maneuverIcon(ManeuverType type) => switch (type) {
      ManeuverType.left ||
      ManeuverType.slightLeft ||
      ManeuverType.sharpLeft =>
        Icons.turn_left_rounded,
      ManeuverType.right ||
      ManeuverType.slightRight ||
      ManeuverType.sharpRight =>
        Icons.turn_right_rounded,
      ManeuverType.uturn => Icons.u_turn_left_rounded,
      ManeuverType.roundabout ||
      ManeuverType.merge ||
      ManeuverType.fork =>
        Icons.alt_route_rounded,
      ManeuverType.arrive => Icons.flag_rounded,
      ManeuverType.straight || ManeuverType.depart => Icons.navigation_rounded,
    };

String _fallbackInstruction(ManeuverType type) => switch (type) {
      ManeuverType.left || ManeuverType.slightLeft || ManeuverType.sharpLeft =>
        'Turn left',
      ManeuverType.right ||
      ManeuverType.slightRight ||
      ManeuverType.sharpRight =>
        'Turn right',
      ManeuverType.uturn => 'Make a U-turn',
      ManeuverType.roundabout => 'Enter the roundabout',
      ManeuverType.merge => 'Merge onto the route',
      ManeuverType.fork => 'Follow the route at the fork',
      ManeuverType.arrive => 'Arrive at your destination',
      ManeuverType.depart || ManeuverType.straight => 'Continue straight',
    };

double _routeProgress(NavigationSnapshot snapshot) {
  final route = snapshot.route;
  if (route == null || route.distanceMeters <= 0) return 0;
  return (snapshot.progressMeters / route.distanceMeters)
      .clamp(0.0, 1.0)
      .toDouble();
}

Duration _remainingRouteDuration(NavigationSnapshot snapshot) {
  final route = snapshot.route;
  if (route == null ||
      route.distanceMeters <= 0 ||
      !route.durationSeconds.isFinite ||
      route.durationSeconds <= 0) {
    return Duration.zero;
  }
  final fraction =
      (snapshot.remainingMeters / route.distanceMeters).clamp(0.0, 1.0);
  return Duration(seconds: (route.durationSeconds * fraction).ceil());
}

String _arrivalTime(BuildContext context, NavigationSnapshot snapshot) {
  final arrival = DateTime.now().add(_remainingRouteDuration(snapshot));
  return TimeOfDay.fromDateTime(arrival).format(context);
}

class _StatsPage extends ConsumerWidget {
  const _StatsPage({required this.snapshot, required this.metric});
  final NavigationSnapshot snapshot;
  final bool metric;

  @override
  Widget build(BuildContext context, WidgetRef ref) {
    final etaMinutes =
        snapshot.route == null || snapshot.route!.distanceMeters <= 0
            ? 0
            : (snapshot.route!.durationSeconds *
                    snapshot.remainingMeters /
                    snapshot.route!.distanceMeters /
                    60)
                .ceil();
    return SafeArea(
      child: Padding(
        padding: const EdgeInsets.all(24),
        child: Column(crossAxisAlignment: CrossAxisAlignment.start, children: [
          const Text('Ride stats',
              style: TextStyle(fontSize: 25, fontWeight: FontWeight.w600)),
          const Spacer(),
          Center(
              child: Text(snapshot.speedKph.round().toString(),
                  style: const TextStyle(
                      fontSize: 82, fontWeight: FontWeight.w400))),
          Center(
              child: Text(metric ? 'km/h' : 'mph',
                  style: const TextStyle(color: Colors.grey))),
          const Spacer(),
          Wrap(
              alignment: WrapAlignment.spaceAround,
              runSpacing: 22,
              spacing: 18,
              children: [
                _stat('Distance',
                    formatDistance(snapshot.progressMeters, metric)),
                _stat('Remaining',
                    formatDistance(snapshot.remainingMeters, metric)),
                _stat('Ride time', '${snapshot.elapsedSeconds ~/ 60} min'),
                _stat('Average',
                    '${(snapshot.averageSpeedKph * (metric ? 1 : .621371)).round()} ${metric ? 'km/h' : 'mph'}'),
                _stat('Maximum',
                    '${(snapshot.maxSpeedKph * (metric ? 1 : .621371)).round()} ${metric ? 'km/h' : 'mph'}'),
                _stat(
                    'GPS accuracy',
                    snapshot.accuracy == null
                        ? '—'
                        : '±${snapshot.accuracy!.round()} m'),
                _stat('Route ETA', '$etaMinutes min'),
                StreamBuilder<DeviceSnapshot>(
                    stream: ref.watch(bleRepositoryProvider).state,
                    initialData: ref.read(bleRepositoryProvider).snapshot,
                    builder: (_, device) => _stat(
                        'Pod battery',
                        device.data?.battery == null
                            ? '—'
                            : '${device.data!.battery}%')),
                FutureBuilder<int>(
                    future: Battery().batteryLevel,
                    builder: (_, battery) => _stat('Phone battery',
                        battery.hasData ? '${battery.data}%' : '—')),
              ]),
          const SizedBox(height: 35),
          LinearProgressIndicator(
              value: snapshot.route == null ||
                      snapshot.route!.distanceMeters <= 0
                  ? 0.0
                  : (snapshot.progressMeters / snapshot.route!.distanceMeters)
                      .clamp(0.0, 1.0)),
          const SizedBox(height: 15),
          Text(
              snapshot.simulating
                  ? 'SIMULATION · 6×'
                  : snapshot.offRoute
                      ? snapshot.route?.cached == true
                          ? 'OFF ROUTE · CACHED ROUTE'
                          : 'OFF ROUTE · RECALCULATING'
                      : 'LIVE GPS',
              style: const TextStyle(color: Colors.grey, fontSize: 10)),
          const SizedBox(height: 20),
        ]),
      ),
    );
  }

  Widget _stat(String label, String value) => Column(children: [
        Text(value, style: const TextStyle(fontSize: 17)),
        const SizedBox(height: 6),
        Text(label, style: const TextStyle(color: Colors.grey, fontSize: 10)),
      ]);
}

class _RideControls extends ConsumerWidget {
  const _RideControls();

  @override
  Widget build(BuildContext context, WidgetRef ref) {
    final snapshot = ref.watch(navigationControllerProvider);
    return SafeArea(
      child: Padding(
        padding: const EdgeInsets.all(24),
        child: Column(
          crossAxisAlignment: CrossAxisAlignment.start,
          children: [
            const Text(
              'Navigation',
              style: TextStyle(fontSize: 25, fontWeight: FontWeight.w600),
            ),
            const Spacer(),
            const Text(
              'GPS guidance is experimental and is not a certified rider safety system. Keep attention on the road.',
              style: TextStyle(color: Colors.grey, fontSize: 12),
            ),
            const SizedBox(height: 12),
            FilledButton.icon(
              onPressed: () => snapshot.paused
                  ? ref.read(navigationControllerProvider.notifier).resume()
                  : ref.read(navigationControllerProvider.notifier).pause(),
              icon: Icon(snapshot.paused ? Icons.play_arrow : Icons.pause),
              label: Text(snapshot.paused
                  ? 'Resume navigation'
                  : 'Pause navigation'),
              style: FilledButton.styleFrom(
                minimumSize: const Size.fromHeight(54),
              ),
            ),
            const SizedBox(height: 12),
            OutlinedButton.icon(
              onPressed: () async {
                await ref.read(navigationControllerProvider.notifier).stop();
                if (context.mounted) context.go('/');
              },
              icon: const Icon(Icons.stop),
              label: const Text('End navigation'),
              style: OutlinedButton.styleFrom(
                minimumSize: const Size.fromHeight(54),
              ),
            ),
            const Spacer(),
            const Center(
              child: Text(
                'Swipe left or right to return to the road',
                style: TextStyle(color: Colors.grey, fontSize: 10),
              ),
            ),
            const SizedBox(height: 12),
          ],
        ),
      ),
    );
  }
}
