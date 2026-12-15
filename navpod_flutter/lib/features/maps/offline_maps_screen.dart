import 'dart:math' as math;

import 'package:flutter_riverpod/flutter_riverpod.dart';
import 'package:mapbox_maps_flutter/mapbox_maps_flutter.dart';
import 'package:material_ui/material_ui.dart';

import '../../core/app_controller.dart';

class OfflineMapsScreen extends ConsumerStatefulWidget {
  const OfflineMapsScreen({super.key});

  @override
  ConsumerState<OfflineMapsScreen> createState() => _OfflineMapsScreenState();
}

class _OfflineMapsScreenState extends ConsumerState<OfflineMapsScreen> {
  static const _style = MapboxStyles.MAPBOX_STREETS;
  static const _places = <_OfflinePlace>[
    _OfflinePlace('Pune', 'pune', 18.5204, 73.8567),
    _OfflinePlace('Mumbai', 'mumbai', 19.0760, 72.8777),
    _OfflinePlace('Delhi', 'delhi', 28.6139, 77.2090),
    _OfflinePlace('Bengaluru', 'bengaluru', 12.9716, 77.5946),
    _OfflinePlace('Hyderabad', 'hyderabad', 17.3850, 78.4867),
    _OfflinePlace('Chennai', 'chennai', 13.0827, 80.2707),
    _OfflinePlace('Kolkata', 'kolkata', 22.5726, 88.3639),
  ];

  final Future<TileStore> _tileStoreFuture = TileStore.createDefault();
  List<TileRegion> _regions = [];
  String? _busy;
  double _progress = 0;
  String? _error;
  bool _loading = true;

  @override
  void initState() {
    super.initState();
    _refresh();
  }

  Future<void> _refresh() async {
    try {
      final store = await _tileStoreFuture;
      final regions = await store.allTileRegions();
      if (mounted) {
        setState(() {
          _regions = regions;
          _loading = false;
        });
      }
    } catch (error) {
      if (mounted) {
        setState(() {
          _error = '$error';
          _loading = false;
        });
      }
    }
  }

  Future<void> _download(_OfflinePlace place) async {
    final token = ref.read(appControllerProvider).settings.mapboxToken;
    if (token.isEmpty) {
      setState(() => _error = 'Add a Mapbox public token in Settings first.');
      return;
    }
    MapboxOptions.setAccessToken(token);
    setState(() {
      _busy = place.id;
      _progress = 0;
      _error = null;
    });
    try {
      final offline = await OfflineManager.create();
      await offline.loadStylePack(
        _style,
        StylePackLoadOptions(acceptExpired: true),
        (_) {},
      );
      final descriptor = TilesetDescriptorOptions(
        styleURI: _style,
        minZoom: 6,
        maxZoom: 15,
        stylePackOptions: StylePackLoadOptions(acceptExpired: true),
      );
      await (await _tileStoreFuture).loadTileRegion(
        place.id,
        TileRegionLoadOptions(
          geometry: _circle(place.latitude, place.longitude, 12),
          descriptorsOptions: [descriptor],
          metadata: {'name': place.name, 'radiusKm': 12},
          acceptExpired: true,
          networkRestriction: NetworkRestriction.NONE,
          startLocation:
              Point(coordinates: Position(place.longitude, place.latitude)),
        ),
        (progress) {
          final total = progress.requiredResourceCount;
          if (mounted) {
            setState(() => _progress =
                total == 0 ? 0 : progress.completedResourceCount / total);
          }
        },
      );
      await _refresh();
    } catch (error) {
      if (mounted) setState(() => _error = '$error');
      await _refresh();
    } finally {
      if (mounted) setState(() => _busy = null);
    }
  }

  Map<String, Object?> _circle(double lat, double lon, double radiusKm) {
    const earthRadius = 6371.0;
    final coordinates = <List<double>>[];
    for (var i = 0; i <= 48; i++) {
      final bearing = 2 * math.pi * i / 48;
      final angular = radiusKm / earthRadius;
      final lat1 = lat * math.pi / 180;
      final lon1 = lon * math.pi / 180;
      final lat2 = math.asin(math.sin(lat1) * math.cos(angular) +
          math.cos(lat1) * math.sin(angular) * math.cos(bearing));
      final lon2 = lon1 +
          math.atan2(math.sin(bearing) * math.sin(angular) * math.cos(lat1),
              math.cos(angular) - math.sin(lat1) * math.sin(lat2));
      coordinates.add([lon2 * 180 / math.pi, lat2 * 180 / math.pi]);
    }
    return {
      'type': 'Polygon',
      'coordinates': [coordinates]
    };
  }

  Future<void> _delete(String id) async {
    try {
      await (await _tileStoreFuture).removeRegion(id);
      await _refresh();
    } catch (error) {
      if (mounted) setState(() => _error = '$error');
    }
  }

  @override
  Widget build(BuildContext context) {
    final savedIds = _regions.map((region) => region.id).toSet();
    return Scaffold(
      appBar: AppBar(title: const Text('Offline maps')),
      body: _loading
          ? const Center(child: CircularProgressIndicator())
          : ListView(
              padding: const EdgeInsets.all(18),
              children: [
                const Text(
                    'Download a 12 km map area for offline viewing. Downloads use Mapbox tile packs; the SDK limit is 750 packs across all regions.'),
                if (_busy != null) ...[
                  const SizedBox(height: 18),
                  LinearProgressIndicator(
                      value: _progress > 0 ? _progress.clamp(0, 1) : null),
                  const SizedBox(height: 6),
                  Text(
                      'Downloading ${_places.firstWhere((p) => p.id == _busy).name} · ${(_progress * 100).round()}%'),
                ],
                if (_error != null) ...[
                  const SizedBox(height: 12),
                  Text(_error!,
                      style: TextStyle(
                          color: Theme.of(context).colorScheme.error)),
                ],
                const SizedBox(height: 12),
                for (final place in _places)
                  Card(
                      child: ListTile(
                    title: Text(place.name),
                    subtitle: Text(savedIds.contains(place.id)
                        ? '${_formatBytes(_regions.firstWhere((r) => r.id == place.id).completedResourceSize)} · saved for offline use'
                        : '12 km radius · zoom 6–15'),
                    trailing: savedIds.contains(place.id)
                        ? IconButton(
                            tooltip: 'Remove download',
                            onPressed:
                                _busy == null ? () => _delete(place.id) : null,
                            icon: const Icon(Icons.delete_outline))
                        : FilledButton.tonal(
                            onPressed:
                                _busy == null ? () => _download(place) : null,
                            child: const Text('Download')),
                  )),
                const Padding(
                    padding: EdgeInsets.only(top: 14),
                    child: Text(
                        'Offline maps provide map rendering only. Offline route calculation and turn-by-turn routing are not available in the Mapbox Maps SDK used here.',
                        style: TextStyle(color: Colors.grey))),
              ],
            ),
    );
  }

  String _formatBytes(int bytes) => bytes >= 1024 * 1024
      ? '${(bytes / (1024 * 1024)).toStringAsFixed(1)} MB'
      : '${(bytes / 1024).toStringAsFixed(0)} KB';
}

class _OfflinePlace {
  const _OfflinePlace(this.name, this.id, this.latitude, this.longitude);
  final String name;
  final String id;
  final double latitude;
  final double longitude;
}
