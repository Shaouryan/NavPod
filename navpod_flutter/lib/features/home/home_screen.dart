import 'dart:async';

import 'package:battery_plus/battery_plus.dart';
import 'package:flutter_riverpod/flutter_riverpod.dart';
import 'package:go_router/go_router.dart';
import 'package:material_ui/material_ui.dart';

import '../../core/app_controller.dart';
import '../../core/app_theme.dart';
import '../../core/models.dart';

const _primary = NavPodColors.primary;
const _accent = NavPodColors.accent;
const _background = NavPodColors.background;
const _surface = NavPodColors.surface;
const _surfaceTint = NavPodColors.surfaceTint;
const _deviceSurface = NavPodColors.deviceSurface;
const _deviceText = NavPodColors.deviceText;
const _deviceMuted = NavPodColors.deviceMuted;
const _muted = NavPodColors.muted;
const _text = NavPodColors.text;
const _border = NavPodColors.border;

bool _isAttentionState(DeviceConnection connection) =>
    connection == DeviceConnection.scanning ||
    connection == DeviceConnection.connecting ||
    connection == DeviceConnection.reconnecting;

Color _deviceStatusColor(DeviceSnapshot device) {
  if (device.error != null) return NavPodColors.error;
  if (device.connection == DeviceConnection.connected) {
    return NavPodColors.connected;
  }
  if (_isAttentionState(device.connection)) return NavPodColors.attention;
  return _muted;
}

String _connectionLabel(DeviceConnection connection) => switch (connection) {
      DeviceConnection.connected => 'CONNECTED',
      DeviceConnection.scanning => 'SCANNING',
      DeviceConnection.connecting => 'CONNECTING',
      DeviceConnection.reconnecting => 'RECONNECTING',
      DeviceConnection.disconnected => 'OFFLINE',
    };

String _connectionDescription(DeviceSnapshot device) {
  if (device.error != null) return device.error!;
  return switch (device.connection) {
    DeviceConnection.scanning => 'Searching for nearby NavPod displays.',
    DeviceConnection.connecting => 'Connecting to your display…',
    DeviceConnection.reconnecting => 'Trying to reconnect to your display…',
    DeviceConnection.connected => 'Your display is ready for the ride.',
    DeviceConnection.disconnected => 'Connect your display to see ride data.',
  };
}

class HomeScreen extends ConsumerWidget {
  const HomeScreen({super.key});

  @override
  Widget build(BuildContext context, WidgetRef ref) {
    final state = ref.watch(appControllerProvider);
    final ble = ref.watch(bleRepositoryProvider);

    return Scaffold(
      backgroundColor: _background,
      body: DefaultTextStyle(
        style: const TextStyle(color: _text),
        child: SafeArea(
          child: LayoutBuilder(
            builder: (context, constraints) {
              final horizontalPadding = constraints.maxWidth >= 700 ? 28.0 : 20.0;
              return Center(
                child: ConstrainedBox(
                  constraints: const BoxConstraints(maxWidth: 620),
                  child: ListView(
                    padding: EdgeInsets.fromLTRB(
                        horizontalPadding, 16, horizontalPadding, 32),
                    children: [
                      StreamBuilder<DeviceSnapshot>(
                        stream: ble.state,
                        initialData: ble.snapshot,
                        builder: (context, snapshot) => _HomeHeader(
                          device: snapshot.data ?? ble.snapshot,
                        ),
                      ),
                      const SizedBox(height: 30),
                      const Text(
                        'YOUR NEXT RIDE',
                        style: TextStyle(
                          color: _muted,
                          fontSize: 10,
                          fontWeight: FontWeight.w700,
                          letterSpacing: 1.5,
                        ),
                      ),
                      const SizedBox(height: 7),
                      const Text(
                        'Ready to ride?',
                        style: TextStyle(
                          color: _text,
                          fontSize: 32,
                          fontWeight: FontWeight.w700,
                          letterSpacing: -1,
                        ),
                      ),
                      const SizedBox(height: 10),
                      Container(
                        width: 26,
                        height: 3,
                        decoration: BoxDecoration(
                          color: _accent,
                          borderRadius: BorderRadius.circular(2),
                        ),
                      ),
                      const SizedBox(height: 18),
                      StreamBuilder<DeviceSnapshot>(
                        stream: ble.state,
                        initialData: ble.snapshot,
                        builder: (context, snapshot) => _DeviceCard(
                          snapshot: snapshot.data ?? ble.snapshot,
                        ),
                      ),
                      if (state.cachedRoute != null) ...[
                        const SizedBox(height: 12),
                        _ResumeRouteCard(
                          destination: state.cachedRoute!.destination.name,
                          onTap: () async {
                            try {
                              await ref
                                  .read(navigationControllerProvider.notifier)
                                  .start(state.cachedRoute!, simulate: false);
                              if (context.mounted) {
                                await context.push('/navigation');
                              }
                            } catch (error) {
                              if (context.mounted) {
                                ScaffoldMessenger.of(context).showSnackBar(
                                  SnackBar(content: Text('$error')),
                                );
                              }
                            }
                          },
                        ),
                      ],
                      const SizedBox(height: 18),
                      SizedBox(
                        height: 60,
                        child: FilledButton.icon(
                          onPressed: () => context.push('/search'),
                          icon: const Icon(Icons.navigation_rounded),
                          label: const Text(
                            'Start Ride',
                            style: TextStyle(
                                fontSize: 16, fontWeight: FontWeight.w700),
                          ),
                          style: FilledButton.styleFrom(
                            backgroundColor: _primary,
                            foregroundColor: _background,
                            shape: RoundedRectangleBorder(
                              borderRadius: BorderRadius.circular(18),
                            ),
                          ),
                        ),
                      ),
                      const SizedBox(height: 26),
                      Row(
                        children: [
                          const Expanded(
                            child: Text(
                              'Quick access',
                              style: TextStyle(
                                  fontSize: 17, fontWeight: FontWeight.w700),
                            ),
                          ),
                          const _PhoneBattery(),
                        ],
                      ),
                      const SizedBox(height: 12),
                      GridView.count(
                        crossAxisCount: 2,
                        crossAxisSpacing: 10,
                        mainAxisSpacing: 10,
                        childAspectRatio:
                            constraints.maxWidth < 360 ? 1.14 : 1.22,
                        shrinkWrap: true,
                        physics: const NeverScrollableScrollPhysics(),
                        children: [
                          _ShortcutCard(
                            icon: Icons.home_rounded,
                            title: 'Home',
                            detail: state.home?.name ?? 'Choose saved Home',
                            onTap: () =>
                                context.push('/search', extra: state.home),
                          ),
                          _ShortcutCard(
                            icon: Icons.work_rounded,
                            title: 'Work',
                            detail: state.work?.name ?? 'Choose saved Work',
                            onTap: () =>
                                context.push('/search', extra: state.work),
                          ),
                          _ShortcutCard(
                            icon: Icons.schedule_rounded,
                            title: 'Recent',
                            detail: state.recent.isEmpty
                                ? 'No recent places'
                                : state.recent
                                    .take(2)
                                    .map((place) => place.name)
                                    .join(' · '),
                            onTap: () => context.push('/search'),
                          ),
                          _ShortcutCard(
                            icon: Icons.favorite_rounded,
                            title: 'Favorites',
                            detail: state.favorites.isEmpty
                                ? 'Your saved places'
                                : state.favorites
                                    .take(2)
                                    .map((place) => place.name)
                                    .join(' · '),
                            onTap: () => context.push('/search'),
                          ),
                          _ShortcutCard(
                            icon: Icons.route_rounded,
                            title: 'Ride history',
                            detail: state.rides.isEmpty
                                ? 'Past rides'
                                : '${state.rides.length} ${state.rides.length == 1 ? 'ride' : 'rides'}',
                            onTap: () => context.push('/history'),
                          ),
                          _ShortcutCard(
                            icon: Icons.map_outlined,
                            title: 'Offline maps',
                            detail: 'Maps for the road',
                            onTap: () => context.push('/offline-maps'),
                          ),
                        ],
                      ),
                    ],
                  ),
                ),
              );
            },
          ),
        ),
      ),
      bottomNavigationBar: Container(
        decoration: BoxDecoration(
          color: _background,
          border: const Border(top: BorderSide(color: _border)),
          boxShadow: [
            BoxShadow(
              color: Colors.black.withValues(alpha: .05),
              blurRadius: 12,
              offset: const Offset(0, -3),
            ),
          ],
        ),
        child: NavigationBar(
          elevation: 0,
          backgroundColor: Colors.transparent,
          selectedIndex: 0,
          onDestinationSelected: (index) {
            if (index == 1) context.push('/device');
            if (index == 2) context.push('/settings');
          },
          destinations: const [
            NavigationDestination(
              icon: Icon(Icons.home_outlined),
              selectedIcon: Icon(Icons.home_rounded),
              label: 'Home',
            ),
            NavigationDestination(
              icon: Icon(Icons.bluetooth),
              label: 'Device',
            ),
            NavigationDestination(
              icon: Icon(Icons.settings_outlined),
              selectedIcon: Icon(Icons.settings_rounded),
              label: 'Settings',
            ),
          ],
        ),
      ),
    );
  }
}

class _HomeHeader extends StatelessWidget {
  const _HomeHeader({required this.device});
  final DeviceSnapshot device;

  @override
  Widget build(BuildContext context) {
    final connected = device.connection == DeviceConnection.connected;
    final status = device.error != null
        ? 'Device issue'
        : connected
            ? device.name
            : switch (device.connection) {
                DeviceConnection.scanning => 'Searching for device',
                DeviceConnection.connecting => 'Connecting',
                DeviceConnection.reconnecting => 'Reconnecting',
                DeviceConnection.disconnected => 'Device not connected',
                DeviceConnection.connected => device.name,
              };

    return Row(
      children: [
        Container(
          width: 38,
          height: 38,
          decoration: BoxDecoration(
            color: _surfaceTint,
            borderRadius: BorderRadius.circular(12),
          ),
          child: const Icon(Icons.navigation_rounded, color: _text, size: 21),
        ),
        const SizedBox(width: 10),
        const Text(
          'NAVPOD',
          style: TextStyle(
            color: _text,
            fontWeight: FontWeight.w800,
            letterSpacing: 2,
          ),
        ),
        const Spacer(),
        Container(
          constraints: const BoxConstraints(maxWidth: 145),
          padding: const EdgeInsets.symmetric(horizontal: 10, vertical: 7),
          decoration: BoxDecoration(
            color: _surface,
            borderRadius: BorderRadius.circular(20),
            border: Border.all(color: _border),
          ),
          child: Row(
            mainAxisSize: MainAxisSize.min,
            children: [
              Container(
                width: 7,
                height: 7,
                decoration: BoxDecoration(
                  shape: BoxShape.circle,
                  color: _deviceStatusColor(device),
                ),
              ),
              const SizedBox(width: 7),
              Flexible(
                child: Text(
                  status,
                  maxLines: 1,
                  overflow: TextOverflow.ellipsis,
                  style: TextStyle(
                    fontSize: 11,
                    color: _deviceStatusColor(device),
                    fontWeight: FontWeight.w600,
                  ),
                ),
              ),
            ],
          ),
        ),
      ],
    );
  }
}

class _DeviceCard extends StatelessWidget {
  const _DeviceCard({required this.snapshot});
  final DeviceSnapshot snapshot;

  @override
  Widget build(BuildContext context) {
    final connected = snapshot.connection == DeviceConnection.connected;
    return Container(
      width: double.infinity,
      padding: const EdgeInsets.all(18),
      decoration: BoxDecoration(
        color: _deviceSurface,
        borderRadius: BorderRadius.circular(22),
        border: Border.all(
          color: snapshot.error != null
              ? NavPodColors.errorOnLight.withValues(alpha: .35)
              : connected
                  ? NavPodColors.connectedOnLight.withValues(alpha: .35)
                  : NavPodColors.deviceBorder,
        ),
      ),
      child: connected
          ? _connectedContent()
          : _disconnectedContent(context),
    );
  }

  Widget _connectedContent() => Column(
        crossAxisAlignment: CrossAxisAlignment.start,
        children: [
          Row(
            children: [
              Container(
                width: 42,
                height: 42,
                decoration: BoxDecoration(
                  color: NavPodColors.deviceIconSurface,
                  borderRadius: BorderRadius.circular(14),
                ),
                child: const Icon(Icons.devices_rounded, color: _deviceText),
              ),
              const SizedBox(width: 12),
              Expanded(
                child: Column(
                  crossAxisAlignment: CrossAxisAlignment.start,
                  children: [
                    const Text(
                      'YOUR DEVICE',
                      style: TextStyle(
                        color: _deviceMuted,
                        fontSize: 9,
                        fontWeight: FontWeight.w700,
                        letterSpacing: 1.2,
                      ),
                    ),
                    const SizedBox(height: 3),
                    Text(
                      snapshot.name,
                      maxLines: 1,
                      overflow: TextOverflow.ellipsis,
                      style: const TextStyle(
                          color: _deviceText,
                          fontSize: 16,
                          fontWeight: FontWeight.w700),
                    ),
                  ],
                ),
              ),
              const SizedBox(width: 8),
              _StatusLabel(snapshot: snapshot, onLightSurface: true),
            ],
          ),
          const SizedBox(height: 20),
          Row(
            children: [
              Expanded(
                child: _DeviceMetric(
                  icon: Icons.battery_std_rounded,
                  label: 'BATTERY',
                  value: '${snapshot.battery ?? 0}%',
                ),
              ),
              Expanded(
                child: _DeviceMetric(
                  icon: Icons.network_cell_rounded,
                  label: 'BLE SIGNAL',
                  value: snapshot.rssi == null ? '—' : '${snapshot.rssi} dBm',
                ),
              ),
              Expanded(
                child: _DeviceMetric(
                  icon: Icons.system_update_alt_rounded,
                  label: 'FIRMWARE',
                  value: snapshot.firmware,
                ),
              ),
            ],
          ),
        ],
      );

  Widget _disconnectedContent(BuildContext context) => Column(
        crossAxisAlignment: CrossAxisAlignment.start,
        children: [
          Row(
            children: [
              Container(
                width: 44,
                height: 44,
                decoration: BoxDecoration(
                  color: NavPodColors.deviceIconSurface,
                  borderRadius: BorderRadius.circular(14),
                ),
                child: const Icon(Icons.bluetooth_searching, color: _deviceText),
              ),
              const SizedBox(width: 12),
              Expanded(
                child: Column(
                  crossAxisAlignment: CrossAxisAlignment.start,
                  children: [
                    Row(
                      children: [
                        const Expanded(
                          child: Text(
                            'NavPod display',
                            style: TextStyle(
                              color: _deviceText,
                              fontSize: 15,
                              fontWeight: FontWeight.w700,
                            ),
                          ),
                        ),
                        const SizedBox(width: 6),
                        _StatusLabel(snapshot: snapshot, onLightSurface: true),
                      ],
                    ),
                    const SizedBox(height: 5),
                    Text(
                      _connectionDescription(snapshot),
                      maxLines: 2,
                      overflow: TextOverflow.ellipsis,
                      style: TextStyle(
                        color: snapshot.error == null
                            ? _deviceMuted
                            : NavPodColors.errorOnLight,
                        fontSize: 11,
                        height: 1.3,
                      ),
                    ),
                  ],
                ),
              ),
            ],
          ),
          const SizedBox(height: 8),
          Align(
            alignment: Alignment.centerRight,
            child: TextButton.icon(
              onPressed: () => context.push('/device'),
              style: TextButton.styleFrom(
                foregroundColor: _deviceText,
                minimumSize: const Size(48, 44),
              ),
              icon: const Icon(Icons.bluetooth_searching, size: 17),
              label: const Text('Connect'),
            ),
          ),
        ],
      );
}

class _StatusLabel extends StatelessWidget {
  const _StatusLabel({required this.snapshot, this.onLightSurface = false});
  final DeviceSnapshot snapshot;
  final bool onLightSurface;

  @override
  Widget build(BuildContext context) {
    final baseColor = _deviceStatusColor(snapshot);
    final color = !onLightSurface
        ? baseColor
        : snapshot.error != null
            ? NavPodColors.errorOnLight
            : snapshot.connection == DeviceConnection.connected
                ? NavPodColors.connectedOnLight
                : _isAttentionState(snapshot.connection)
                    ? NavPodColors.attentionOnLight
                    : NavPodColors.deviceMuted;
    return Container(
      padding: const EdgeInsets.symmetric(horizontal: 8, vertical: 5),
      decoration: BoxDecoration(
        color: color.withValues(alpha: .12),
        borderRadius: BorderRadius.circular(20),
      ),
      child: Text(
        snapshot.error == null
            ? _connectionLabel(snapshot.connection)
            : 'ERROR',
        style: TextStyle(
          color: color,
          fontSize: 9,
          fontWeight: FontWeight.w800,
          letterSpacing: .5,
        ),
      ),
    );
  }
}

class _DeviceMetric extends StatelessWidget {
  const _DeviceMetric({
    required this.icon,
    required this.label,
    required this.value,
  });
  final IconData icon;
  final String label;
  final String value;

  @override
  Widget build(BuildContext context) => Column(
        crossAxisAlignment: CrossAxisAlignment.start,
        children: [
          Row(
            children: [
              Icon(icon, size: 13, color: _deviceMuted),
              const SizedBox(width: 4),
              Flexible(
                child: Text(
                  label,
                  maxLines: 1,
                  overflow: TextOverflow.ellipsis,
                  style: const TextStyle(
                    color: _deviceMuted,
                    fontSize: 8,
                    fontWeight: FontWeight.w700,
                    letterSpacing: .4,
                  ),
                ),
              ),
            ],
          ),
          const SizedBox(height: 6),
          Text(
            value,
            maxLines: 1,
            overflow: TextOverflow.ellipsis,
            style: const TextStyle(
                color: _deviceText, fontSize: 13, fontWeight: FontWeight.w700),
          ),
        ],
      );
}

class _ResumeRouteCard extends StatelessWidget {
  const _ResumeRouteCard({required this.destination, required this.onTap});
  final String destination;
  final VoidCallback onTap;

  @override
  Widget build(BuildContext context) => Material(
        color: _surface,
        elevation: 1,
        shadowColor: Colors.black.withValues(alpha: .04),
        shape: RoundedRectangleBorder(
          side: const BorderSide(color: _border),
          borderRadius: BorderRadius.circular(16),
        ),
        child: InkWell(
          onTap: onTap,
          borderRadius: BorderRadius.circular(16),
          child: Padding(
            padding: const EdgeInsets.symmetric(horizontal: 14, vertical: 13),
            child: Row(
              children: [
                const Icon(Icons.offline_bolt_rounded, color: _accent),
                const SizedBox(width: 12),
                Expanded(
                  child: Column(
                    crossAxisAlignment: CrossAxisAlignment.start,
                    children: [
                      const Text(
                        'Resume offline route',
                        style: TextStyle(
                            color: _text,
                            fontSize: 13,
                            fontWeight: FontWeight.w700),
                      ),
                      const SizedBox(height: 3),
                      Text(
                        'Continue to $destination',
                        maxLines: 1,
                        overflow: TextOverflow.ellipsis,
                        style: const TextStyle(color: _muted, fontSize: 11),
                      ),
                    ],
                  ),
                ),
                const Icon(Icons.arrow_forward_rounded,
                    size: 18, color: _accent),
              ],
            ),
          ),
        ),
      );
}

class _ShortcutCard extends StatelessWidget {
  const _ShortcutCard({
    required this.icon,
    required this.title,
    required this.detail,
    required this.onTap,
  });
  final IconData icon;
  final String title;
  final String detail;
  final VoidCallback onTap;

  @override
  Widget build(BuildContext context) => Material(
        color: _surface,
        shape: RoundedRectangleBorder(
          side: const BorderSide(color: _border),
          borderRadius: BorderRadius.circular(18),
        ),
        child: InkWell(
          onTap: onTap,
          borderRadius: BorderRadius.circular(18),
          child: Padding(
            padding: const EdgeInsets.all(12),
            child: Column(
              crossAxisAlignment: CrossAxisAlignment.start,
              mainAxisAlignment: MainAxisAlignment.spaceBetween,
              children: [
                Stack(
                  clipBehavior: Clip.none,
                  children: [
                    SizedBox(
                      width: 32,
                      height: 32,
                      child: Icon(icon, color: _text, size: 20),
                    ),
                    Positioned(
                      right: -1,
                      top: 0,
                      child: Container(
                        width: 6,
                        height: 6,
                        decoration: const BoxDecoration(
                          color: _accent,
                          shape: BoxShape.circle,
                        ),
                      ),
                    ),
                  ],
                ),
                const SizedBox(height: 8),
                Column(
                  crossAxisAlignment: CrossAxisAlignment.start,
                  children: [
                    Text(
                      title,
                      maxLines: 1,
                      overflow: TextOverflow.ellipsis,
                      style: const TextStyle(
                        color: _text,
                        fontSize: 13,
                        fontWeight: FontWeight.w700,
                      ),
                    ),
                    const SizedBox(height: 3),
                    Text(
                      detail,
                      maxLines: 2,
                      overflow: TextOverflow.ellipsis,
                      style: TextStyle(
                        color: _muted,
                        fontSize: 10,
                        height: 1.25,
                      ),
                    ),
                  ],
                ),
              ],
            ),
          ),
        ),
      );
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
  Widget build(BuildContext context) => Container(
        padding: const EdgeInsets.symmetric(horizontal: 9, vertical: 6),
        decoration: BoxDecoration(
          color: _surface,
          borderRadius: BorderRadius.circular(20),
          border: Border.all(color: _border),
        ),
        child: Row(
          mainAxisSize: MainAxisSize.min,
          children: [
            const Icon(Icons.battery_std_rounded, size: 15, color: _muted),
            const SizedBox(width: 5),
            Text(
              _level == null ? 'Phone —' : 'Phone $_level%',
              style: const TextStyle(color: _muted, fontSize: 10),
            ),
          ],
        ),
      );
}
