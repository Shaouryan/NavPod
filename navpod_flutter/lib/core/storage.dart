import 'dart:convert';
import 'dart:math';
import 'package:flutter_secure_storage/flutter_secure_storage.dart';
import 'package:hive_flutter/hive_flutter.dart';
import 'package:hive/hive.dart';
import 'models.dart';

abstract interface class SecretStore {
  Future<String?> read(String key);
  Future<void> write(String key, String value);
  Future<void> delete(String key);
}

class _PlatformSecretStore implements SecretStore {
  _PlatformSecretStore(this._storage);
  final FlutterSecureStorage _storage;
  @override
  Future<String?> read(String key) => _storage.read(key: key);
  @override
  Future<void> write(String key, String value) =>
      _storage.write(key: key, value: value);
  @override
  Future<void> delete(String key) => _storage.delete(key: key);
}

class LocalStore {
  LocalStore(this._box, this._secure);
  final Box<String> _box;
  final SecretStore _secure;

  static const _boxName = 'navpod_secure_v1';
  static const _legacyBoxName = 'navpod';
  static const _keyName = 'navpod_hive_key_v1';
  static const _migrationMarker = 'navpod_legacy_migration_v1';

  static Future<LocalStore> open({
    SecretStore? secureStore,
    bool initializeHive = true,
  }) async {
    if (initializeHive) await Hive.initFlutter();
    final secure = secureStore ?? _PlatformSecretStore(
      const FlutterSecureStorage(
        aOptions: AndroidOptions(encryptedSharedPreferences: true),
        iOptions: IOSOptions(
          accessibility: KeychainAccessibility.first_unlock_this_device,
        ),
      ),
    );

    var encodedKey = await secure.read(_keyName);
    if (encodedKey == null) {
      // Never replace a lost key if encrypted user data already exists.
      if (await Hive.boxExists(_boxName)) {
        throw StateError(
            'Encrypted local data key is missing; refusing to overwrite it.');
      }
      final key = List<int>.generate(32, (_) => Random.secure().nextInt(256));
      encodedKey = base64UrlEncode(key);
      await secure.write(_keyName, encodedKey);
    }
    final List<int> key;
    try {
      key = base64Url.decode(encodedKey);
    } on FormatException {
      throw StateError(
          'Secure local data key is malformed; refusing plaintext fallback.');
    }
    if (key.length != 32) {
      throw StateError(
          'Secure local data key is invalid; refusing plaintext fallback.');
    }

    final box = await Hive.openBox<String>(
      _boxName,
      encryptionCipher: HiveAesCipher(key),
    );

    // The migration is replayable. Copy all legacy keys, flush, verify each
    // value in the encrypted box, then persist the marker. The plaintext box
    // is removed only after verification; an interrupted migration repeats.
    if (await Hive.boxExists(_legacyBoxName)) {
      final legacy = await Hive.openBox<String>(_legacyBoxName);
      try {
        final entries = legacy.toMap().entries.toList(growable: false);
        for (final entry in entries) {
          final value = entry.value;
          if (value is! String) {
            throw StateError('Legacy local data contains an unsupported value.');
          }
          await box.put(entry.key, value);
        }
        await box.flush();
        for (final entry in entries) {
          if (box.get(entry.key) != entry.value) {
            throw StateError('Encrypted local data migration verification failed.');
          }
        }
        await secure.write(_migrationMarker, 'complete');
        if (await secure.read(_migrationMarker) != 'complete') {
          throw StateError('Secure local data migration marker was not persisted.');
        }
      } finally {
        await legacy.close();
      }
      await Hive.deleteBoxFromDisk(_legacyBoxName);
    }
    return LocalStore(box, secure);
  }

  Future<NavSettings> readSettings() async => NavSettings.fromJson(
        _readMap('settings'),
        token: await _secure.read('mapbox_token') ?? '',
      );

  Future<void> saveSettings(NavSettings settings) async {
    await _box.put('settings', jsonEncode(settings.toJson()));
    if (settings.mapboxToken.isEmpty) {
      await _secure.delete('mapbox_token');
    } else {
      await _secure.write('mapbox_token', settings.mapboxToken);
    }
  }

  List<Place> readPlaces(String key) {
    try {
      return (jsonDecode(_box.get(key) ?? '[]') as List)
          .map((v) => Place.fromJson((v as Map).cast<String, dynamic>()))
          .toList();
    } on FormatException {
      return [];
    } on TypeError {
      return [];
    } on RangeError {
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
    } on RangeError {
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
    } on RangeError {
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
    } on TypeError {
      return null;
    } on RangeError {
      return null;
    }
  }

  Future<void> saveRoute(NavRoute? route) => route == null
      ? _box.delete('route')
      : _box.put('route', jsonEncode(route.toJson()));

  Map<String, dynamic> _readMap(String key) {
    try {
      return (jsonDecode(_box.get(key) ?? '{}') as Map)
          .cast<String, dynamic>();
    } on FormatException {
      return {};
    } on TypeError {
      return {};
    }
  }
}
