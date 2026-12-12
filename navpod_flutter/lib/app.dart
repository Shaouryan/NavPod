import 'package:flutter/material.dart';
import 'package:flutter_riverpod/flutter_riverpod.dart';
import 'package:go_router/go_router.dart';
import 'core/app_controller.dart';
import 'core/models.dart';
import 'features/bluetooth/device_screen.dart';
import 'features/home/home_screen.dart';
import 'features/home/history_screen.dart';
import 'features/maps/search_screen.dart';
import 'features/maps/offline_maps_screen.dart';
import 'features/navigation/navigation_screen.dart';
import 'features/settings/settings_screen.dart';

final _router = GoRouter(initialLocation: '/', routes: [
  GoRoute(path: '/', builder: (_, __) => const HomeScreen()),
  GoRoute(path: '/history', builder: (_, __) => const HistoryScreen()),
  GoRoute(path: '/offline-maps', builder: (_, __) => const OfflineMapsScreen()),
  GoRoute(
      path: '/search',
      builder: (_, state) => SearchScreen(
          initialPlace: state.extra is Place ? state.extra as Place : null)),
  GoRoute(path: '/navigation', builder: (_, __) => const NavigationScreen()),
  GoRoute(path: '/device', builder: (_, __) => const DeviceScreen()),
  GoRoute(path: '/settings', builder: (_, __) => const SettingsScreen()),
]);

class NavPodApp extends ConsumerWidget {
  const NavPodApp({super.key});
  @override
  Widget build(BuildContext context, WidgetRef ref) {
    final theme =
        ref.watch(appControllerProvider.select((s) => s.settings.theme));
    return MaterialApp.router(
        title: 'NavPod',
        debugShowCheckedModeBanner: false,
        routerConfig: _router,
        themeMode: theme == 'light'
            ? ThemeMode.light
            : theme == 'system'
                ? ThemeMode.system
                : ThemeMode.dark,
        theme: ThemeData(
            useMaterial3: true,
            colorScheme:
                ColorScheme.fromSeed(seedColor: const Color(0xff3b82f6))),
        darkTheme: ThemeData(
            useMaterial3: true,
            brightness: Brightness.dark,
            scaffoldBackgroundColor: const Color(0xff090909),
            colorScheme: const ColorScheme.dark(
                primary: Color(0xff3b82f6),
                surface: Color(0xff141414),
                error: Color(0xffef4444)),
            cardTheme: const CardThemeData(
                color: Color(0xff141414),
                elevation: 0,
                margin: EdgeInsets.zero),
            appBarTheme: const AppBarTheme(
                backgroundColor: Color(0xff090909),
                elevation: 0,
                centerTitle: false),
            navigationBarTheme: const NavigationBarThemeData(
                backgroundColor: Color(0xff141414),
                indicatorColor: Color(0xff252525))));
  }
}
