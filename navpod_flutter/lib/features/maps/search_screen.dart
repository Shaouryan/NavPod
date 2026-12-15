import 'dart:async';

import 'package:flutter_riverpod/flutter_riverpod.dart';
import 'package:go_router/go_router.dart';
import 'package:material_ui/material_ui.dart';

import '../../core/app_controller.dart';
import '../../core/geo.dart';
import '../../core/models.dart';
import '../navigation/location_repository.dart';
import '../simulation/sample_route.dart';

class SearchScreen extends ConsumerStatefulWidget {
  const SearchScreen({super.key, this.initialPlace});
  final Place? initialPlace;
  @override
  ConsumerState<SearchScreen> createState() => _SearchScreenState();
}

class _SearchScreenState extends ConsumerState<SearchScreen> {
  final _query = TextEditingController();
  Timer? _debounce;
  List<Place> _results = const [];
  bool _loading = false;
  String? _error;
  String? _locationLabel;
  int _requestId = 0;
  @override
  void initState() {
    super.initState();
    WidgetsBinding.instance
        .addPostFrameCallback((_) => _resolveCurrentLocation());
    if (widget.initialPlace != null) {
      WidgetsBinding.instance.addPostFrameCallback((_) {
        if (mounted) _select(widget.initialPlace!);
      });
    }
  }

  Future<void> _resolveCurrentLocation() async {
    try {
      await ref.read(permissionsProvider).ensureForegroundLocation();
      final fix = await LocationRepository().current();
      final point = GeoPoint(fix.latitude, fix.longitude);
      final place =
          await ref.read(mapsRepositoryProvider).reverseGeocode(point);
      if (mounted) {
        setState(() => _locationLabel = place?.address ?? 'Current location');
      }
    } catch (_) {
      // Current-location context is optional; destination search remains available.
    }
  }

  static final popular = [
    const Place(
        id: 'pune',
        name: 'Pune',
        address: 'Maharashtra, India',
        point: GeoPoint(18.5204, 73.8567)),
    const Place(
        id: 'mumbai',
        name: 'Mumbai',
        address: 'Maharashtra, India',
        point: GeoPoint(19.076, 72.8777)),
    const Place(
        id: 'delhi',
        name: 'Delhi',
        address: 'Delhi, India',
        point: GeoPoint(28.6139, 77.209)),
    const Place(
        id: 'bengaluru',
        name: 'Bengaluru',
        address: 'Karnataka, India',
        point: GeoPoint(12.9716, 77.5946)),
    const Place(
        id: 'hyderabad',
        name: 'Hyderabad',
        address: 'Telangana, India',
        point: GeoPoint(17.385, 78.4867))
  ];
  @override
  void dispose() {
    _requestId++;
    _debounce?.cancel();
    _query.dispose();
    super.dispose();
  }

  void _changed(String value) {
    _requestId++;
    _debounce?.cancel();
    if (mounted) {
      setState(() {
        _loading = false;
        _error = null;
      });
    }
    _debounce = Timer(const Duration(milliseconds: 350), () => _search(value));
  }

  Future<void> _search(String value) async {
    final requestId = ++_requestId;
    if (value.trim().length < 2) {
      setState(() {
        _results = [];
        _loading = false;
        _error = null;
      });
      return;
    }
    setState(() {
      _loading = true;
      _error = null;
    });
    try {
      final results = await ref
          .read(mapsRepositoryProvider)
          .search(value, ref.read(appControllerProvider).origin);
      if (mounted && requestId == _requestId) {
        setState(() => _results = results);
      }
    } catch (error) {
      if (mounted && requestId == _requestId) {
        setState(() {
          _error = '$error';
          _results = [];
        });
      }
    } finally {
      if (mounted && requestId == _requestId) setState(() => _loading = false);
    }
  }

  Future<void> _select(Place place) async {
    final app = ref.read(appControllerProvider.notifier);
    await app.addRecent(place);
    setState(() => _loading = true);
    try {
      await ref
          .read(permissionsProvider)
          .ensureForegroundLocation()
          .timeout(const Duration(seconds: 15));
      final fix = await LocationRepository().current();
      final originPoint = GeoPoint(fix.latitude, fix.longitude);
      if (!originPoint.isInIndia) {
        throw StateError('QuNav currently supports routes within India.');
      }
      ref.read(appControllerProvider.notifier).updateOrigin(originPoint);
      final origin = Place(
          id: 'origin',
          name: 'Current location',
          address: 'Your current position',
          point: originPoint);
      final routes = await ref
          .read(mapsRepositoryProvider)
          .routes(origin, place, ref.read(appControllerProvider).settings);
      if (mounted) _showRoutes(routes);
    } catch (error) {
      if (mounted) setState(() => _error = '$error');
    } finally {
      if (mounted) setState(() => _loading = false);
    }
  }

  void _showRoutes(List<NavRoute> routes) {
    if (routes.isEmpty) return;
    showModalBottomSheet<void>(
        context: context,
        backgroundColor: const Color(0xff141414),
        showDragHandle: true,
        isScrollControlled: true,
        builder: (sheetContext) => SafeArea(
            child: Padding(
                padding: const EdgeInsets.fromLTRB(22, 8, 22, 20),
                child: Column(
                    mainAxisSize: MainAxisSize.min,
                    crossAxisAlignment: CrossAxisAlignment.start,
                    children: [
                      Text(routes.first.destination.name,
                          style: const TextStyle(
                              fontSize: 24, fontWeight: FontWeight.w600)),
                      const SizedBox(height: 5),
                      Text(routes.first.destination.address,
                          style: const TextStyle(
                              color: Colors.grey, fontSize: 12)),
                      const SizedBox(height: 12),
                      ...routes.asMap().entries.map((entry) {
                        final index = entry.key;
                        final route = entry.value;
                        return Card(
                            child: ListTile(
                                title: Text(
                                    '${formatDistance(route.distanceMeters, ref.read(appControllerProvider).settings.metric)} · ${(route.durationSeconds / 60).round()} min'),
                                subtitle: Text(index == 0
                                    ? 'Recommended route'
                                    : 'Alternative ${index + 1}'),
                                trailing: const Icon(Icons.chevron_right),
                                onTap: () => _start(
                                    route,
                                    ref
                                        .read(appControllerProvider)
                                        .settings
                                        .simulation)));
                      }),
                      const SizedBox(height: 8),
                      OutlinedButton.icon(
                          onPressed: () => _start(routes.first, true),
                          icon: const Icon(Icons.play_arrow),
                          label: const Text('Simulate this route'),
                          style: OutlinedButton.styleFrom(
                              minimumSize: const Size.fromHeight(50))),
                    ]))));
  }

  Future<void> _start(NavRoute route, bool simulate) async {
    Navigator.pop(context);
    try {
      await ref
          .read(navigationControllerProvider.notifier)
          .start(route, simulate: simulate);
      if (mounted) context.go('/navigation');
    } catch (error) {
      if (mounted) {
        ScaffoldMessenger.of(context)
            .showSnackBar(SnackBar(content: Text('$error')));
      }
    }
  }

  Future<void> _savePlaceAction(Place place, String action) async {
    final controller = ref.read(appControllerProvider.notifier);
    if (action == 'home') await controller.setHome(place);
    if (action == 'work') await controller.setWork(place);
    if (action == 'favorite') await controller.toggleFavorite(place);
    if (mounted) {
      ScaffoldMessenger.of(context).showSnackBar(SnackBar(
          content: Text(
              '${place.name} saved as ${action == 'favorite' ? 'a favorite' : action}')));
    }
  }

  Widget _placeTile(Place place, IconData icon) => ListTile(
        leading: Icon(icon),
        title: Text(place.name),
        subtitle:
            Text(place.address, maxLines: 2, overflow: TextOverflow.ellipsis),
        onTap: () => _select(place),
        trailing: PopupMenuButton<String>(
          onSelected: (action) => _savePlaceAction(place, action),
          itemBuilder: (_) => const [
            PopupMenuItem(value: 'home', child: Text('Set as Home')),
            PopupMenuItem(value: 'work', child: Text('Set as Work')),
            PopupMenuItem(value: 'favorite', child: Text('Toggle favorite')),
          ],
        ),
      );

  @override
  Widget build(BuildContext context) {
    final app = ref.watch(appControllerProvider);
    return Scaffold(
        appBar: AppBar(
            title: const Text('Search'),
            leading: BackButton(onPressed: () => context.pop())),
        body: ListView(padding: const EdgeInsets.all(18), children: [
          TextField(
              controller: _query,
              onChanged: _changed,
              autofocus: true,
              style: const TextStyle(fontSize: 17),
              decoration: InputDecoration(
                  hintText: 'Search in India',
                  prefixIcon: const Icon(Icons.search),
                  suffixIcon: _loading
                      ? const Padding(
                          padding: EdgeInsets.all(14),
                          child: CircularProgressIndicator(strokeWidth: 2))
                      : null,
                  filled: true,
                  fillColor: const Color(0xff171717),
                  border: OutlineInputBorder(
                      borderRadius: BorderRadius.circular(18),
                      borderSide: BorderSide.none))),
          const SizedBox(height: 10),
          const Text(
              'INDIA ONLY · ADDRESSES, VILLAGES, PIN CODES & COORDINATES',
              style: TextStyle(
                  color: Colors.grey, fontSize: 8, letterSpacing: .7)),
          if (_locationLabel != null)
            Padding(
              padding: const EdgeInsets.only(top: 9),
              child: Row(children: [
                const Icon(Icons.my_location, size: 14, color: Colors.grey),
                const SizedBox(width: 6),
                Expanded(
                    child: Text('Near $_locationLabel',
                        maxLines: 1,
                        overflow: TextOverflow.ellipsis,
                        style:
                            const TextStyle(color: Colors.grey, fontSize: 11))),
              ]),
            ),
          if (_error != null)
            Padding(
                padding: const EdgeInsets.symmetric(vertical: 16),
                child: Text(_error!,
                    style: const TextStyle(
                        color: Color(0xfff59e0b), fontSize: 12))),
          ..._results.map((place) => _placeTile(place, Icons.place_outlined)),
          if (_results.isEmpty && _query.text.length < 2) ...[
            if (app.recent.isNotEmpty) ...[
              const _Label('RECENT SEARCHES'),
              ...app.recent.map((place) => _placeTile(place, Icons.history))
            ],
            const _Label('FAVORITES'),
            if (app.favorites.isEmpty)
              const Padding(
                  padding: EdgeInsets.all(20),
                  child: Center(
                      child: Text('No favorite places yet',
                          style: TextStyle(color: Colors.grey))))
            else
              ...app.favorites
                  .map((place) => _placeTile(place, Icons.favorite_border)),
            const _Label('POPULAR IN INDIA'),
            Wrap(
                spacing: 8,
                runSpacing: 8,
                children: popular
                    .map((place) => ActionChip(
                        label: Text(place.name),
                        onPressed: () => _select(place)))
                    .toList()),
            const SizedBox(height: 24),
            Card(
                child: ListTile(
                    leading: const Icon(Icons.route, color: Color(0xff60a5fa)),
                    title: const Text('Simulation ride'),
                    subtitle: const Text(
                        'Indiranagar to MG Road · no token or hardware'),
                    onTap: () => _showRoutes([createSimulationRoute()]))),
          ],
        ]));
  }
}

class _Label extends StatelessWidget {
  const _Label(this.value);
  final String value;
  @override
  Widget build(BuildContext context) => Padding(
      padding: const EdgeInsets.fromLTRB(4, 26, 4, 9),
      child: Text(value,
          style: const TextStyle(
              color: Colors.grey, fontSize: 9, letterSpacing: 1.1)));
}
