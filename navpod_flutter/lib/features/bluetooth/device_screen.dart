import 'package:flutter/foundation.dart';
import 'package:flutter_blue_plus/flutter_blue_plus.dart';
import 'package:flutter_riverpod/flutter_riverpod.dart';
import 'package:go_router/go_router.dart';
import 'package:material_ui/material_ui.dart';

import '../../core/app_controller.dart';
import '../../core/app_theme.dart';
import '../../core/models.dart';

class DeviceScreen extends ConsumerWidget {
  const DeviceScreen({super.key});

  Future<void> _rename(
      BuildContext context, WidgetRef ref, String current) async {
    final controller = TextEditingController(text: current);
    final name = await showDialog<String>(
      context: context,
      builder: (context) => AlertDialog(
        title: const Text('Rename NavPod'),
        content: TextField(
          controller: controller,
          autofocus: true,
          maxLength: 32,
          decoration: const InputDecoration(labelText: 'Device name'),
        ),
        actions: [
          TextButton(
            onPressed: () => Navigator.pop(context),
            child: const Text('Cancel'),
          ),
          FilledButton(
            style: FilledButton.styleFrom(
              backgroundColor: NavPodColors.primary,
              foregroundColor: NavPodColors.background,
            ),
            onPressed: () => Navigator.pop(context, controller.text.trim()),
            child: const Text('Save'),
          ),
        ],
      ),
    );
    controller.dispose();
    if (name == null) return;
    await ref.read(appControllerProvider.notifier).updateSettings(
          ref.read(appControllerProvider).settings.copyWith(deviceAlias: name),
        );
    ref.read(bleRepositoryProvider).setDisplayName(name);
  }

  Future<void> _forget(BuildContext context, WidgetRef ref) async {
    final confirmed = await showDialog<bool>(
      context: context,
      builder: (context) => AlertDialog(
        title: const Text('Forget this device?'),
        content: const Text(
            'NavPod will disconnect and remove this phone’s Bluetooth bond where supported. To pair again after forgetting, open NavPod’s local recovery window using the device button; pairing requires the code shown on its display.'),
        actions: [
          TextButton(
            onPressed: () => Navigator.pop(context, false),
            child: const Text('Cancel'),
          ),
          TextButton(
            onPressed: () => Navigator.pop(context, true),
            child: const Text('Forget'),
          ),
        ],
      ),
    );
    if (confirmed != true) return;
    final phoneBondRemoved =
        await ref.read(bleRepositoryProvider).forget();
    final settings = ref.read(appControllerProvider).settings;
    await ref
        .read(appControllerProvider.notifier)
        .updateSettings(settings.copyWith(deviceAlias: ''));
    if (!phoneBondRemoved && context.mounted) {
      ScaffoldMessenger.of(context).showSnackBar(const SnackBar(
        content: Text(
          'Phone Bluetooth bond removal was not confirmed by the app. Remove NavPod in Bluetooth settings if it remains paired, then use the device recovery button to pair again.',
        ),
      ));
    }
  }

  Color _statusColor(DeviceSnapshot device) {
    if (device.error != null) return NavPodColors.error;
    if (device.connection == DeviceConnection.connected) {
      return NavPodColors.connected;
    }
    return NavPodColors.attention;
  }

  @override
  Widget build(BuildContext context, WidgetRef ref) {
    final ble = ref.watch(bleRepositoryProvider);
    final debugEnabled = kDebugMode && ref.watch(appControllerProvider.select(
        (state) => state.settings.bleDebug || state.settings.developerMode));

    return Scaffold(
      appBar: AppBar(
        title: const Text('Device'),
        leading: BackButton(onPressed: context.pop),
      ),
      body: ListView(
        padding: const EdgeInsets.fromLTRB(18, 12, 18, 32),
        children: [
          StreamBuilder<DeviceSnapshot>(
            stream: ble.state,
            initialData: ble.snapshot,
            builder: (context, snapshot) {
              final device = snapshot.data!;
              final connected = device.connection == DeviceConnection.connected;
              return Card(
                child: Padding(
                  padding: const EdgeInsets.all(18),
                  child: Column(
                    crossAxisAlignment: CrossAxisAlignment.start,
                    children: [
                      Row(
                        children: [
                          Container(
                            width: 44,
                            height: 44,
                            decoration: BoxDecoration(
                              color: NavPodColors.surfaceTint,
                              borderRadius: BorderRadius.circular(14),
                            ),
                            child: Icon(
                              Icons.devices_rounded,
                              color: connected
                                  ? NavPodColors.primary
                                  : NavPodColors.text,
                            ),
                          ),
                          const SizedBox(width: 12),
                          Expanded(
                            child: Column(
                              crossAxisAlignment: CrossAxisAlignment.start,
                              children: [
                                Text(
                                  device.name,
                                  maxLines: 1,
                                  overflow: TextOverflow.ellipsis,
                                  style: const TextStyle(
                                    color: NavPodColors.text,
                                    fontSize: 18,
                                    fontWeight: FontWeight.w700,
                                  ),
                                ),
                                const SizedBox(height: 4),
                                Text(
                                  device.error == null
                                      ? 'NavPod display'
                                      : 'Connection issue',
                                  style: const TextStyle(
                                    color: NavPodColors.muted,
                                    fontSize: 11,
                                  ),
                                ),
                              ],
                            ),
                          ),
                          const SizedBox(width: 8),
                          _StatusBadge(
                            label: device.error == null
                                ? device.connection.name.toUpperCase()
                                : 'ERROR',
                            color: _statusColor(device),
                          ),
                        ],
                      ),
                      if (device.error != null) ...[
                        const SizedBox(height: 14),
                        Text(
                          device.error!,
                          style: const TextStyle(
                            color: NavPodColors.error,
                            fontSize: 12,
                            height: 1.4,
                          ),
                        ),
                      ],
                      const SizedBox(height: 18),
                      Row(
                        children: [
                          Expanded(
                            child: _MetricCard(
                              icon: Icons.battery_std_rounded,
                              label: 'BATTERY',
                              value: device.battery == null
                                  ? '—'
                                  : '${device.battery}%',
                            ),
                          ),
                          const SizedBox(width: 8),
                          Expanded(
                            child: _MetricCard(
                              icon: Icons.network_cell_rounded,
                              label: 'BLE SIGNAL',
                              value: device.rssi == null
                                  ? '—'
                                  : '${device.rssi} dBm',
                            ),
                          ),
                          const SizedBox(width: 8),
                          Expanded(
                            child: _MetricCard(
                              icon: Icons.settings_ethernet_rounded,
                              label: 'MTU',
                              value: '${device.mtu}',
                            ),
                          ),
                        ],
                      ),
                      const SizedBox(height: 16),
                      const Divider(height: 1),
                      const SizedBox(height: 12),
                      _DeviceDetail(label: 'Firmware', value: device.firmware),
                      const SizedBox(height: 8),
                      _DeviceDetail(label: 'Serial', value: device.serial),
                      if (connected) ...[
                        const SizedBox(height: 14),
                        Wrap(
                          spacing: 8,
                          runSpacing: 8,
                          children: [
                            OutlinedButton.icon(
                              onPressed: () =>
                                  _rename(context, ref, device.name),
                              icon: const Icon(Icons.edit),
                              label: const Text('Rename'),
                            ),
                            OutlinedButton.icon(
                              onPressed: () => ble.disconnect(),
                              icon: const Icon(Icons.link_off),
                              label: const Text('Disconnect'),
                            ),
                            TextButton.icon(
                              onPressed: () => _forget(context, ref),
                              icon: const Icon(Icons.delete_outline),
                              label: const Text('Forget'),
                            ),
                          ],
                        ),
                      ],
                    ],
                  ),
                ),
              );
            },
          ),
          const SizedBox(height: 12),
          Row(
            children: [
              Expanded(
                child: FilledButton.icon(
                  style: FilledButton.styleFrom(
                    backgroundColor: NavPodColors.primary,
                    foregroundColor: NavPodColors.background,
                    minimumSize: const Size(48, 48),
                  ),
                  onPressed: ble.scan,
                  icon: const Icon(Icons.bluetooth_searching),
                  label: const Text('Scan'),
                ),
              ),
              const SizedBox(width: 10),
              if (kDebugMode) ...[
                const SizedBox(width: 10),
                Expanded(
                  child: OutlinedButton.icon(
                    onPressed: ble.connectSimulation,
                    icon: const Icon(Icons.developer_board),
                    label: const Text('Simulator'),
                  ),
                ),
              ],
            ],
          ),
          const SizedBox(height: 22),
          const _SectionLabel('DISCOVERED DEVICES'),
          StreamBuilder<List<ScanResult>>(
            stream: ble.results,
            initialData: const [],
            builder: (_, snapshot) {
              final results = snapshot.data ?? const <ScanResult>[];
              if (results.isEmpty) return const SizedBox.shrink();
              return Card(
                clipBehavior: Clip.antiAlias,
                child: Column(
                  children: [
                    for (var index = 0; index < results.length; index++) ...[
                      if (index > 0)
                        const Divider(height: 1, indent: 16, endIndent: 16),
                      ListTile(
                        key: ValueKey(results[index].device.remoteId.str),
                        minVerticalPadding: 8,
                        leading: const Icon(Icons.bluetooth_rounded),
                        title: Text(
                          results[index].device.platformName.isEmpty
                              ? 'NavPod'
                              : results[index].device.platformName,
                        ),
                        subtitle: Text(
                          '${results[index].device.remoteId.str} · ${results[index].rssi} dBm',
                        ),
                        trailing: const Icon(Icons.link_rounded),
                        onTap: () => ble.connect(results[index].device),
                      ),
                    ],
                  ],
                ),
              );
            },
          ),
          if (debugEnabled) ...[
            const SizedBox(height: 14),
            Card(
              clipBehavior: Clip.antiAlias,
              child: ExpansionTile(
                title: const Text('BLE debug log'),
                children: [
                  SizedBox(
                    height: 220,
                    child: StreamBuilder<String>(
                      stream: ble.logs,
                      builder: (_, snapshot) => SingleChildScrollView(
                        reverse: true,
                        child: Padding(
                          padding: const EdgeInsets.all(12),
                          child: Text(
                            snapshot.data ?? 'Waiting for packets…',
                            style: const TextStyle(
                              fontFamily: 'monospace',
                              fontSize: 10,
                              color: NavPodColors.muted,
                            ),
                          ),
                        ),
                      ),
                    ),
                  ),
                ],
              ),
            ),
          ],
        ],
      ),
    );
  }
}

class _StatusBadge extends StatelessWidget {
  const _StatusBadge({required this.label, required this.color});
  final String label;
  final Color color;

  @override
  Widget build(BuildContext context) => Container(
        padding: const EdgeInsets.symmetric(horizontal: 10, vertical: 7),
        decoration: BoxDecoration(
          color: color.withValues(alpha: .13),
          borderRadius: BorderRadius.circular(30),
          border: Border.all(color: color.withValues(alpha: .35)),
        ),
        child: Text(
          label,
          style: TextStyle(
            color: color,
            fontSize: 10,
            fontWeight: FontWeight.w800,
            letterSpacing: .5,
          ),
        ),
      );
}

class _MetricCard extends StatelessWidget {
  const _MetricCard({
    required this.icon,
    required this.label,
    required this.value,
  });
  final IconData icon;
  final String label;
  final String value;

  @override
  Widget build(BuildContext context) => Container(
        constraints: const BoxConstraints(minHeight: 82),
        padding: const EdgeInsets.symmetric(horizontal: 10, vertical: 11),
        decoration: BoxDecoration(
          color: NavPodColors.surfaceTint,
          borderRadius: BorderRadius.circular(14),
          border: Border.all(color: NavPodColors.border),
        ),
        child: Column(
          crossAxisAlignment: CrossAxisAlignment.start,
          mainAxisAlignment: MainAxisAlignment.center,
          children: [
            Row(
              children: [
                Icon(icon, size: 13, color: NavPodColors.primary),
                const SizedBox(width: 5),
                Expanded(
                  child: Text(
                    label,
                    maxLines: 1,
                    overflow: TextOverflow.ellipsis,
                    style: const TextStyle(
                      color: NavPodColors.muted,
                      fontSize: 9,
                      fontWeight: FontWeight.w700,
                      letterSpacing: .35,
                    ),
                  ),
                ),
              ],
            ),
            const SizedBox(height: 8),
            Text(
              value,
              maxLines: 1,
              overflow: TextOverflow.ellipsis,
              style: const TextStyle(
                color: NavPodColors.text,
                fontSize: 16,
                fontWeight: FontWeight.w700,
              ),
            ),
          ],
        ),
      );
}

class _DeviceDetail extends StatelessWidget {
  const _DeviceDetail({required this.label, required this.value});
  final String label;
  final String value;

  @override
  Widget build(BuildContext context) => Row(
        children: [
          SizedBox(
            width: 80,
            child: Text(
              label,
              style: const TextStyle(color: NavPodColors.muted, fontSize: 11),
            ),
          ),
          Expanded(
            child: Text(
              value,
              maxLines: 1,
              overflow: TextOverflow.ellipsis,
              style: const TextStyle(
                color: NavPodColors.text,
                fontSize: 12,
                fontWeight: FontWeight.w600,
              ),
            ),
          ),
        ],
      );
}

class _SectionLabel extends StatelessWidget {
  const _SectionLabel(this.text);
  final String text;

  @override
  Widget build(BuildContext context) => Padding(
        padding: const EdgeInsets.fromLTRB(2, 0, 2, 8),
        child: Text(
          text,
          style: const TextStyle(
            color: NavPodColors.muted,
            fontSize: 10,
            fontWeight: FontWeight.w700,
            letterSpacing: 1.2,
          ),
        ),
      );
}
