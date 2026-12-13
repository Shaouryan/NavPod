import 'dart:async';
import 'dart:convert';
import 'package:battery_plus/battery_plus.dart';
import 'package:flutter/material.dart';
import 'package:flutter_riverpod/flutter_riverpod.dart';
import 'package:go_router/go_router.dart';
import 'package:mapbox_maps_flutter/mapbox_maps_flutter.dart' as mapbox;
import '../../core/app_controller.dart';
import '../../core/geo.dart';
import '../../core/models.dart';
import '../../widgets/tft_display.dart';

class NavigationScreen extends ConsumerWidget {
  const NavigationScreen({super.key});
  @override
  Widget build(BuildContext context, WidgetRef ref) {
    final snapshot = ref.watch(navigationControllerProvider);
    final metric =
        ref.watch(appControllerProvider.select((s) => s.settings.metric));
    final hasMapToken = ref.watch(
        appControllerProvider.select((s) => s.settings.mapboxToken.isNotEmpty));
    ref.listen<NavigationSnapshot>(navigationControllerProvider,
        (previous, next) {
      if (next.arrived && previous?.arrived != true)
        Timer(const Duration(seconds: 3), () async {
          await ref.read(navigationControllerProvider.notifier).stop();
          if (context.mounted) context.go('/');
        });
    });
    if (snapshot.route == null)
      return Scaffold(
          backgroundColor: const Color(0xff222222),
          body: Center(
              child: FilledButton(
                  onPressed: () => context.go('/'),
                  child: const Text('No active route · Home'))));
    return Scaffold(
        backgroundColor: const Color(0xff222222),
        body: PageView(children: [
          if (hasMapToken)
            _RouteMap(
                key: ValueKey(snapshot.route!.id),
                route: snapshot.route!,
                position: snapshot.position)
          else
            const Center(
                child: Padding(
                    padding: EdgeInsets.all(28),
                    child: Text(
                        'Add a Mapbox public token in Settings to show the route map. Swipe to see the route schematic.'))),
          ColoredBox(
              color: const Color(0xff222222),
              child: Center(
                  child: TftDisplay(snapshot: snapshot, metric: metric))),
          _StatsPage(snapshot: snapshot, metric: metric),
          const _RideControls(),
        ]));
  }
}

class _RouteMap extends StatefulWidget {
  const _RouteMap({super.key, required this.route, required this.position});
  final NavRoute route;
  final GeoPoint? position;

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
    _mapLoadTimer = Timer(const Duration(seconds: 15), () {
      if (mounted && !_mapLoaded && _mapError == null) {
        setState(() => _mapError =
            'Mapbox is taking too long to load. Check the public token and internet connection.');
      }
    });
  }

  @override
  void dispose() {
    _mapLoadTimer?.cancel();
    super.dispose();
  }

  Future<void> _installRoute() async {
    final map = _map;
    if (map == null || _routeInstalled) return;
    _routeInstalled = true;
    final route = widget.route;
    final center = widget.position ?? route.origin.point;
    try {
      await map.style.addSource(mapbox.GeoJsonSource(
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
      await map.style.addLayer(mapbox.LineLayer(
        id: 'qunav-route-line',
        sourceId: 'qunav-route',
        lineColor: const Color(0xff3b82f6).value,
        lineWidth: 5,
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
    }
  }

  @override
  Widget build(BuildContext context) {
    final center = widget.position ?? widget.route.origin.point;
    return Stack(children: [
      mapbox.MapWidget(
        styleUri: mapbox.MapboxStyles.MAPBOX_STREETS,
        viewport: mapbox.CameraViewportState(
          center: mapbox.Point(
              coordinates: mapbox.Position(center.longitude, center.latitude)),
          zoom: 13.0,
        ),
        onMapCreated: (map) {
          _map = map;
        },
        onMapLoadedListener: (_) {
          if (!mounted) return;
          _mapLoadTimer?.cancel();
          setState(() => _mapLoaded = true);
        },
        onMapLoadErrorListener: (event) {
          if (!mounted) return;
          _mapLoadTimer?.cancel();
          setState(() => _mapError =
              'Mapbox could not load ${event.type.name.toLowerCase()} data: ${event.message}');
        },
        onStyleLoadedListener: (_) => _installRoute(),
      ),
      if (!_mapLoaded && _mapError == null)
        const Center(child: CircularProgressIndicator()),
      if (_mapError != null)
        Positioned.fill(
            child: Center(
                child: Padding(
                    padding: const EdgeInsets.all(24),
                    child: DecoratedBox(
                        decoration: BoxDecoration(
                            color: const Color(0xee171717),
                            borderRadius:
                                BorderRadius.all(Radius.circular(12))),
                        child: Padding(
                            padding: const EdgeInsets.all(16),
                            child: Text(_mapError!,
                                textAlign: TextAlign.center,
                                style:
                                    const TextStyle(color: Colors.white))))))),
      SafeArea(
          child: Padding(
        padding: const EdgeInsets.all(14),
        child: DecoratedBox(
          decoration: BoxDecoration(
              color: const Color(0xdd101010),
              borderRadius: BorderRadius.circular(12)),
          child: Padding(
              padding: const EdgeInsets.all(10),
              child: Text(
                  '${widget.route.destination.name} · ${formatDistance(widget.route.distanceMeters, true)}',
                  style: const TextStyle(color: Colors.white))),
        ),
      )),
      const Positioned(
          left: 12,
          bottom: 22,
          child: Text('Map data © Mapbox',
              style: TextStyle(color: Colors.white70, fontSize: 10))),
    ]);
  }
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
            child:
                Column(crossAxisAlignment: CrossAxisAlignment.start, children: [
              const Text('Navigation',
                  style: TextStyle(fontSize: 25, fontWeight: FontWeight.w600)),
              const Spacer(),
              const Text(
                  'GPS guidance is experimental and is not a certified rider safety system. Keep attention on the road.',
                  style: TextStyle(color: Colors.grey, fontSize: 12)),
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
                      minimumSize: const Size.fromHeight(54))),
              const SizedBox(height: 12),
              OutlinedButton.icon(
                  onPressed: () async {
                    await ref
                        .read(navigationControllerProvider.notifier)
                        .stop();
                    if (context.mounted) context.go('/');
                  },
                  icon: const Icon(Icons.stop),
                  label: const Text('End navigation'),
                  style: OutlinedButton.styleFrom(
                      minimumSize: const Size.fromHeight(54))),
              const Spacer(),
              const Center(
                  child: Text('Swipe left or right to return to the road',
                      style: TextStyle(color: Colors.grey, fontSize: 10))),
              const SizedBox(height: 12)
            ])));
  }
}
