import 'dart:async';

import 'package:battery_plus/battery_plus.dart';
import 'package:flutter/material.dart';
import 'package:flutter_riverpod/flutter_riverpod.dart';
import 'package:go_router/go_router.dart';
import '../../core/app_controller.dart';
import '../../core/models.dart';

class HomeScreen extends ConsumerWidget {
  const HomeScreen({super.key});
  @override
  Widget build(BuildContext context, WidgetRef ref) {
    final state = ref.watch(appControllerProvider);
    final ble = ref.watch(bleRepositoryProvider);
    return Scaffold(
        body: SafeArea(
            child: ListView(
                padding: const EdgeInsets.fromLTRB(20, 16, 20, 100),
                children: [
              Row(children: [
                const Icon(Icons.navigation, color: Color(0xff60a5fa)),
                const SizedBox(width: 9),
                const Text('NAVPOD',
                    style: TextStyle(
                        fontWeight: FontWeight.w700, letterSpacing: 2)),
                const Spacer(),
                StreamBuilder<DeviceSnapshot>(
                    stream: ble.state,
                    initialData: ble.snapshot,
                    builder: (_, snapshot) => Text(
                        snapshot.data!.connection == DeviceConnection.connected
                            ? snapshot.data!.name
                            : 'Not connected',
                        style:
                            const TextStyle(color: Colors.grey, fontSize: 12)))
              ]),
              const SizedBox(height: 42),
              const Text('YOUR NAVPOD',
                  style: TextStyle(
                      color: Colors.grey, fontSize: 10, letterSpacing: 1.4)),
              const SizedBox(height: 8),
              const Text('Ready to ride?',
                  style: TextStyle(
                      fontSize: 32,
                      fontWeight: FontWeight.w600,
                      letterSpacing: -1)),
              const SizedBox(height: 24),
              if (state.cachedRoute != null)
                _Action(
                    icon: Icons.offline_bolt_outlined,
                    title: 'Resume saved route offline',
                    subtitle:
                        'Cached route to ${state.cachedRoute!.destination.name}',
                    onTap: () async {
                      try {
                        await ref
                            .read(navigationControllerProvider.notifier)
                            .start(state.cachedRoute!, simulate: false);
                        if (context.mounted) await context.push('/navigation');
                      } catch (error) {
                        if (context.mounted)
                          ScaffoldMessenger.of(context)
                              .showSnackBar(SnackBar(content: Text('$error')));
                      }
                    }),
              _Action(
                  icon: Icons.home_outlined,
                  title: 'Home',
                  subtitle:
                      state.home?.name ?? 'Choose a saved Home destination',
                  onTap: () => context.push('/search', extra: state.home)),
              _Action(
                  icon: Icons.work_outline,
                  title: 'Work',
                  subtitle:
                      state.work?.name ?? 'Choose a saved Work destination',
                  onTap: () => context.push('/search', extra: state.work)),
              StreamBuilder<DeviceSnapshot>(
                  stream: ble.state,
                  initialData: ble.snapshot,
                  builder: (_, snapshot) =>
                      _DeviceCard(snapshot: snapshot.data!)),
              const SizedBox(height: 12),
              const _PhoneBattery(),
              const SizedBox(height: 18),
              FilledButton.icon(
                  onPressed: () => context.push('/search'),
                  icon: const Icon(Icons.navigation),
                  label: const Text('Start Ride'),
                  style: FilledButton.styleFrom(
                      minimumSize: const Size.fromHeight(56),
                      shape: RoundedRectangleBorder(
                          borderRadius: BorderRadius.circular(18)))),
              const SizedBox(height: 18),
              _Action(
                  icon: Icons.search,
                  title: 'Search Destination',
                  subtitle: 'Find places across India',
                  onTap: () => context.push('/search')),
              _Action(
                  icon: Icons.history,
                  title: 'Recent Destinations',
                  subtitle: state.recent.isEmpty
                      ? 'No recent destinations'
                      : state.recent.take(2).map((p) => p.name).join(' · '),
                  onTap: () => context.push('/search')),
              _Action(
                  icon: Icons.favorite_border,
                  title: 'Favorites',
                  subtitle: state.favorites.isEmpty
                      ? 'No favorite places yet'
                      : state.favorites.take(2).map((p) => p.name).join(' · '),
                  onTap: () => context.push('/search')),
              _Action(
                  icon: Icons.route,
                  title: 'Ride history',
                  subtitle: state.rides.isEmpty
                      ? 'No completed rides yet'
                      : '${state.rides.length} saved rides',
                  onTap: () => context.push('/history')),
              _Action(
                  icon: Icons.map_outlined,
                  title: 'Offline maps',
                  subtitle: 'Download a map area for offline viewing',
                  onTap: () => context.push('/offline-maps')),
            ])),
        bottomNavigationBar: NavigationBar(
            selectedIndex: 0,
            onDestinationSelected: (index) {
              if (index == 1) context.push('/device');
              if (index == 2) context.push('/settings');
            },
            destinations: const [
              NavigationDestination(
                  icon: Icon(Icons.home_outlined), label: 'Home'),
              NavigationDestination(
                  icon: Icon(Icons.bluetooth), label: 'Device'),
              NavigationDestination(
                  icon: Icon(Icons.settings_outlined), label: 'Settings')
            ]));
  }
}

class _PhoneBattery extends StatefulWidget {
  const _PhoneBattery();

  @override
  State<_PhoneBattery> createState() => _PhoneBatteryState();
}

class _PhoneBatteryState extends State<_PhoneBattery> {
  final _battery = Battery();
  StreamSubscription<BatteryState>? _batteryState;
  Timer? _refresh;
  int? _level;

  @override
  void initState() {
    super.initState();
    _readLevel();
    _batteryState = _battery.onBatteryStateChanged.listen((_) => _readLevel());
    _refresh = Timer.periodic(const Duration(minutes: 1), (_) => _readLevel());
  }

  Future<void> _readLevel() async {
    try {
      final value = await _battery.batteryLevel;
      if (mounted && value != _level) setState(() => _level = value);
    } catch (_) {
      if (mounted && _level != null) setState(() => _level = null);
    }
  }

  @override
  void dispose() {
    _refresh?.cancel();
    unawaited(_batteryState?.cancel());
    super.dispose();
  }

  @override
  Widget build(BuildContext context) => Card(
        child: ListTile(
          leading: const Icon(Icons.battery_std, color: Color(0xff60a5fa)),
          title: const Text('Phone battery'),
          trailing: Text(_level == null ? 'Unavailable' : '$_level%'),
          dense: true,
        ),
      );
}

class _DeviceCard extends StatelessWidget {
  const _DeviceCard({required this.snapshot});
  final DeviceSnapshot snapshot;

  @override
  Widget build(BuildContext context) => Card(
        child: Padding(
          padding: const EdgeInsets.all(20),
          child: snapshot.connection == DeviceConnection.connected
              ? Column(children: [
                  Row(children: [
                    const Icon(Icons.navigation, color: Color(0xff60a5fa)),
                    const SizedBox(width: 12),
                    Expanded(
                        child: Text(snapshot.name,
                            style: const TextStyle(
                                fontSize: 17, fontWeight: FontWeight.w600))),
                    const Text('Connected',
                        style:
                            TextStyle(color: Color(0xff22c55e), fontSize: 11)),
                  ]),
                  const SizedBox(height: 22),
                  Row(
                      mainAxisAlignment: MainAxisAlignment.spaceAround,
                      children: [
                        _metric('${snapshot.battery ?? 0}%', 'Battery'),
                        _metric(
                            snapshot.rssi == null
                                ? '—'
                                : '${snapshot.rssi} dBm',
                            'BLE signal'),
                        _metric(snapshot.firmware, 'Firmware'),
                      ]),
                ])
              : Column(children: [
                  const Icon(Icons.bluetooth_searching,
                      size: 42, color: Color(0xff3b82f6)),
                  const SizedBox(height: 16),
                  const Text('No NavPod connected',
                      style:
                          TextStyle(fontSize: 17, fontWeight: FontWeight.w600)),
                  const SizedBox(height: 7),
                  const Text(
                      'Connect from the Device tab when your display is nearby.',
                      textAlign: TextAlign.center,
                      style: TextStyle(color: Colors.grey, fontSize: 12)),
                  const SizedBox(height: 16),
                  FilledButton(
                      onPressed: () => context.push('/device'),
                      child: const Text('Connect Device')),
                ]),
        ),
      );

  Widget _metric(String value, String label) => Column(children: [
        Text(value, style: const TextStyle(fontWeight: FontWeight.w600)),
        const SizedBox(height: 5),
        Text(label, style: const TextStyle(color: Colors.grey, fontSize: 10)),
      ]);
}

class _Action extends StatelessWidget {
  const _Action(
      {required this.icon,
      required this.title,
      required this.subtitle,
      required this.onTap});
  final IconData icon;
  final String title, subtitle;
  final VoidCallback onTap;
  @override
  Widget build(BuildContext context) => Padding(
      padding: const EdgeInsets.only(bottom: 10),
      child: Card(
          child: ListTile(
              onTap: onTap,
              leading: Icon(icon, color: const Color(0xff60a5fa)),
              title: Text(title, style: const TextStyle(fontSize: 13)),
              subtitle: Text(subtitle,
                  maxLines: 1,
                  overflow: TextOverflow.ellipsis,
                  style: const TextStyle(fontSize: 10)),
              trailing: const Icon(Icons.chevron_right, color: Colors.grey))));
}
