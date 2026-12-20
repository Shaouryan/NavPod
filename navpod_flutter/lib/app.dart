import 'package:go_router/go_router.dart';
import 'package:material_ui/material_ui.dart';

import 'core/app_theme.dart';
import 'core/models.dart';
import 'features/bluetooth/device_screen.dart';
import 'features/home/history_screen.dart';
import 'features/home/home_screen.dart';
import 'features/maps/offline_maps_screen.dart';
import 'features/maps/search_screen.dart';
import 'features/navigation/navigation_screen.dart';
import 'features/settings/settings_screen.dart';
import 'widgets/navpod_launch_splash.dart';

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

class NavPodApp extends StatelessWidget {
  const NavPodApp({super.key});

  @override
  Widget build(BuildContext context) => MaterialApp.router(
        title: 'NavPod',
        debugShowCheckedModeBanner: false,
        routerConfig: _router,
        builder: (context, child) => NavPodLaunchSplash(
          child: child ?? const SizedBox.shrink(),
        ),
        themeMode: ThemeMode.dark,
        theme: NavPodTheme.dark,
        darkTheme: NavPodTheme.dark,
      );
}
