import 'dart:convert';
import 'dart:io';

import 'package:flutter_test/flutter_test.dart';
import 'package:hive/hive.dart';
import 'package:navpod/core/models.dart';
import 'package:navpod/core/storage.dart';

class _MemorySecretStore implements SecretStore {
  final values = <String, String>{};
  @override
  Future<String?> read(String key) async => values[key];
  @override
  Future<void> write(String key, String value) async {
    values[key] = value;
  }
  @override
  Future<void> delete(String key) async {
    values.remove(key);
  }
}

void main() {
  late Directory directory;
  late _MemorySecretStore secrets;

  setUp(() async {
    directory = await Directory.systemTemp.createTemp('navpod-store-test-');
    Hive.init(directory.path);
    secrets = _MemorySecretStore();
  });

  tearDown(() async {
    await Hive.close();
    if (await directory.exists()) await directory.delete(recursive: true);
  });

  test('stores location data encrypted and keeps its key in the secret store',
      () async {
    final store = await LocalStore.open(
        secureStore: secrets, initializeHive: false);
    const home = Place(
      id: 'home-id',
      name: 'Sensitive Home Address',
      address: '123 private street',
      point: GeoPoint(18.5204, 73.8567),
      kind: PlaceKind.home,
    );
    await store.savePlace('home', home);
    await store.saveSettings(const NavSettings(mapboxToken: 'pk.user-public'));

    final key = base64Url.decode(secrets.values['navpod_hive_key_v1']!);
    expect(key, hasLength(32));
    expect(store.readPlace('home')?.address, home.address);
    expect(secrets.values['mapbox_token'], 'pk.user-public');
    final bytes = await File('${directory.path}/navpod_secure_v1.hive')
        .readAsBytes();
    final diskText = String.fromCharCodes(bytes);
    expect(diskText, isNot(contains('Sensitive Home Address')));
    expect(diskText, isNot(contains('123 private street')));
    expect(diskText, isNot(contains('pk.user-public')));
  });

  test('recovers a partially copied migration before deleting legacy data', () async {
    final key = List<int>.generate(32, (i) => i + 1);
    secrets.values['navpod_hive_key_v1'] = base64UrlEncode(key);
    final secureBox = await Hive.openBox<String>(
        'navpod_secure_v1', encryptionCipher: HiveAesCipher(key));
    await secureBox.put('home', 'partial, interrupted payload');
    await secureBox.close();

    final legacy = await Hive.openBox<String>('navpod');
    await legacy.put('home', jsonEncode(const Place(
      id: 'legacy-home',
      name: 'Legacy Home',
      address: 'legacy private address',
      point: GeoPoint(18.5204, 73.8567),
      kind: PlaceKind.home,
    ).toJson()));
    await legacy.put('favorites', jsonEncode([
      const Place(id: 'fav-1', name: 'Cafe', address: 'legacy favorite',
          point: GeoPoint(18.52, 73.85)).toJson()
    ]));
    await legacy.close();

    final store = await LocalStore.open(
        secureStore: secrets, initializeHive: false);
    expect(store.readPlace('home')?.id, 'legacy-home');
    expect(store.readPlaces('favorites'), hasLength(1));
    expect(await Hive.boxExists('navpod'), isFalse);
    expect(await Hive.boxExists('navpod_secure_v1'), isTrue);
    expect(secrets.values['navpod_legacy_migration_v1'], 'complete');
  });

  test('refuses to replace a missing key for an existing encrypted box', () async {
    final key = List<int>.generate(32, (i) => i + 3);
    final encrypted = await Hive.openBox<String>(
        'navpod_secure_v1', encryptionCipher: HiveAesCipher(key));
    await encrypted.put('settings', '{"private":true}');
    await encrypted.close();

    await expectLater(
        LocalStore.open(secureStore: secrets, initializeHive: false),
        throwsA(isA<StateError>()));
    expect(await Hive.boxExists('navpod_secure_v1'), isTrue);
  });

  test('retains legacy data when migration cannot decode an entry', () async {
    final dynamicLegacy = await Hive.openBox<dynamic>('navpod');
    await dynamicLegacy.put('legacy', 42);
    await dynamicLegacy.close();

    await expectLater(
        LocalStore.open(secureStore: secrets, initializeHive: false),
        throwsA(anything));
    expect(await Hive.boxExists('navpod'), isTrue);
  });
}
