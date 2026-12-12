import 'dart:convert';
import 'package:flutter_secure_storage/flutter_secure_storage.dart';
import 'package:hive_flutter/hive_flutter.dart';
import 'models.dart';

class LocalStore {
  LocalStore(this._box, this._secure);
  final Box<String> _box;
  final FlutterSecureStorage _secure;
  static Future<LocalStore> open() async {
    await Hive.initFlutter();
    return LocalStore(
        await Hive.openBox<String>('navpod'),
        const FlutterSecureStorage(
            aOptions: AndroidOptions(encryptedSharedPreferences: true),
            iOptions: IOSOptions(
                accessibility:
                    KeychainAccessibility.first_unlock_this_device)));
  }

  Future<NavSettings> readSettings() async =>
      NavSettings.fromJson(_readMap('settings'),
          token: await _secure.read(key: 'mapbox_token') ?? '');
  Future<void> saveSettings(NavSettings settings) async {
    await _box.put('settings', jsonEncode(settings.toJson()));
    await _secure.write(key: 'mapbox_token', value: settings.mapboxToken);
  }

  List<Place> readPlaces(String key) {
    try {
      return (jsonDecode(_box.get(key) ?? '[]') as List)
          .map((v) => Place.fromJson((v as Map).cast<String, dynamic>()))
          .toList();
    } on FormatException {
      return [];
    }
  }

  Future<void> savePlaces(String key, List<Place> places) =>
      _box.put(key, jsonEncode(places.map((p) => p.toJson()).toList()));
  Place? readPlace(String key) {
    try {
      final raw = _box.get(key);
      return raw == null
          ? null
          : Place.fromJson((jsonDecode(raw) as Map).cast<String, dynamic>());
    } on FormatException {
      return null;
    } on TypeError {
      return null;
    }
  }

  Future<void> savePlace(String key, Place? place) => place == null
      ? _box.delete(key)
      : _box.put(key, jsonEncode(place.toJson()));
  List<RideRecord> readRides() {
    try {
      return (jsonDecode(_box.get('rides') ?? '[]') as List)
          .map((v) => RideRecord.fromJson((v as Map).cast<String, dynamic>()))
          .toList();
    } on FormatException {
      return [];
    } on TypeError {
      return [];
    }
  }

  Future<void> saveRides(List<RideRecord> rides) => _box.put(
      'rides', jsonEncode(rides.map((ride) => ride.toJson()).toList()));
  NavRoute? readRoute() {
    try {
      final raw = _box.get('route');
      return raw == null
          ? null
          : NavRoute.fromJson((jsonDecode(raw) as Map).cast<String, dynamic>());
    } on FormatException {
      return null;
    }
  }

  Future<void> saveRoute(NavRoute? route) => route == null
      ? _box.delete('route')
      : _box.put('route', jsonEncode(route.toJson()));
  Map<String, dynamic> _readMap(String key) {
    try {
      return (jsonDecode(_box.get(key) ?? '{}') as Map).cast<String, dynamic>();
    } on FormatException {
      return {};
    }
  }
}
