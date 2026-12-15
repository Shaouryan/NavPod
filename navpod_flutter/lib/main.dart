import 'package:flutter_riverpod/flutter_riverpod.dart';
import 'package:mapbox_maps_flutter/mapbox_maps_flutter.dart';
import 'package:material_ui/material_ui.dart';

import 'app.dart';
import 'core/app_controller.dart';
import 'core/storage.dart';

Future<void> main() async {
  WidgetsFlutterBinding.ensureInitialized();
  final store = await LocalStore.open();
  final container = ProviderContainer(
      overrides: [localStoreProvider.overrideWithValue(store)]);
  await container.read(appControllerProvider.notifier).initialize();
  final token = container.read(appControllerProvider).settings.mapboxToken;
  if (token.isNotEmpty) MapboxOptions.setAccessToken(token);
  runApp(UncontrolledProviderScope(
      container: container, child: const NavPodApp()));
}
