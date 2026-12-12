import 'package:flutter_riverpod/flutter_riverpod.dart';
import 'package:http/http.dart' as http;
import 'package:mapbox_maps_flutter/mapbox_maps_flutter.dart';
import '../features/bluetooth/ble_repository.dart';
import '../features/maps/mapbox_repository.dart';
import '../features/navigation/location_repository.dart';
import '../features/navigation/navigation_controller.dart';
import 'models.dart';
import 'permissions.dart';
import 'storage.dart';

class AppState {
  const AppState(
      {required this.settings,
      this.recent = const [],
      this.favorites = const [],
      this.home,
      this.work,
      this.rides = const [],
      this.cachedRoute,
      this.origin = const GeoPoint(12.9719, 77.6412),
      this.ready = false});
  final NavSettings settings;
  final List<Place> recent;
  final List<Place> favorites;
  final Place? home;
  final Place? work;
  final List<RideRecord> rides;
  final NavRoute? cachedRoute;
  final GeoPoint origin;
  final bool ready;
  AppState copyWith(
          {NavSettings? settings,
          List<Place>? recent,
          List<Place>? favorites,
          Place? home,
          Place? work,
          List<RideRecord>? rides,
          NavRoute? cachedRoute,
          bool clearCachedRoute = false,
          bool clearHome = false,
          bool clearWork = false,
          GeoPoint? origin,
          bool? ready}) =>
      AppState(
          settings: settings ?? this.settings,
          recent: recent ?? this.recent,
          favorites: favorites ?? this.favorites,
          home: clearHome ? null : home ?? this.home,
          work: clearWork ? null : work ?? this.work,
          rides: rides ?? this.rides,
          cachedRoute:
              clearCachedRoute ? null : cachedRoute ?? this.cachedRoute,
          origin: origin ?? this.origin,
          ready: ready ?? this.ready);
}

class AppController extends StateNotifier<AppState> {
  AppController(this._store) : super(const AppState(settings: NavSettings()));
  final LocalStore _store;
  Future<void> initialize() async {
    final settings = await _store.readSettings();
    state = state.copyWith(
        settings: settings,
        recent: _store.readPlaces('recent'),
        favorites: _store.readPlaces('favorites'),
        home: _store.readPlace('home'),
        work: _store.readPlace('work'),
        rides: _store.readRides(),
        cachedRoute: _store.readRoute(),
        ready: true);
  }

  Future<void> updateSettings(NavSettings settings) async {
    state = state.copyWith(settings: settings);
    await _store.saveSettings(settings);
    if (settings.mapboxToken.isNotEmpty) {
      MapboxOptions.setAccessToken(settings.mapboxToken);
    }
  }

  void updateOrigin(GeoPoint origin) {
    state = state.copyWith(origin: origin);
  }

  Future<void> addRecent(Place place) async {
    final items = [
      place.copyWith(kind: PlaceKind.recent),
      ...state.recent.where((p) => p.id != place.id)
    ].take(8).toList();
    state = state.copyWith(recent: items);
    await _store.savePlaces('recent', items);
  }

  Future<void> toggleFavorite(Place place) async {
    final exists = state.favorites.any((p) => p.id == place.id);
    final items = exists
        ? state.favorites.where((p) => p.id != place.id).toList()
        : [...state.favorites, place.copyWith(kind: PlaceKind.favorite)];
    state = state.copyWith(favorites: items);
    await _store.savePlaces('favorites', items);
  }

  Future<void> setHome(Place? place) async {
    state = state.copyWith(home: place, clearHome: place == null);
    await _store.savePlace('home', place);
  }

  Future<void> setWork(Place? place) async {
    state = state.copyWith(work: place, clearWork: place == null);
    await _store.savePlace('work', place);
  }

  Future<void> addRide(RideRecord ride) async {
    final rides = [ride, ...state.rides].take(100).toList();
    state = state.copyWith(rides: rides);
    await _store.saveRides(rides);
  }

  Future<void> cacheRoute(NavRoute route) async {
    final cached = route.copyWith(cached: true);
    state = state.copyWith(cachedRoute: cached);
    await _store.saveRoute(cached);
  }
}

final localStoreProvider = Provider<LocalStore>(
    (ref) => throw UnimplementedError('Initialized in main'));
final appControllerProvider = StateNotifierProvider<AppController, AppState>(
    (ref) => AppController(ref.watch(localStoreProvider)));
final permissionsProvider = Provider((ref) => AppPermissions());
final mapsRepositoryProvider = Provider<MapsRepository>((ref) =>
    MapboxRepository(
        http.Client(),
        ref.watch(
            appControllerProvider.select((s) => s.settings.mapboxToken))));
final bleRepositoryProvider = Provider<BleRepository>((ref) {
  final repository = BleRepository(ref.watch(permissionsProvider));
  ref.listen(appControllerProvider.select((s) => s.settings.autoReconnect),
      (_, value) => repository.setAutoReconnect(value));
  ref.listen(appControllerProvider.select((s) => s.settings.deviceAlias),
      (_, value) => repository.setDisplayName(value));
  repository
      .setDisplayName(ref.read(appControllerProvider).settings.deviceAlias);
  ref.onDispose(repository.dispose);
  return repository;
});
final navigationControllerProvider =
    StateNotifierProvider<NavigationController, NavigationSnapshot>((ref) =>
        NavigationController(
            LocationRepository(),
            ref.watch(permissionsProvider),
            ref.watch(bleRepositoryProvider),
            () => ref.read(mapsRepositoryProvider),
            () => ref.read(appControllerProvider).settings,
            (ride) => ref.read(appControllerProvider.notifier).addRide(ride),
            (route) =>
                ref.read(appControllerProvider.notifier).cacheRoute(route)));
