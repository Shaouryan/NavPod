import 'package:flutter/material.dart';
import 'package:flutter_blue_plus/flutter_blue_plus.dart';
import 'package:flutter_riverpod/flutter_riverpod.dart';
import 'package:go_router/go_router.dart';
import '../../core/app_controller.dart';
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
            decoration: const InputDecoration(labelText: 'Device name')),
        actions: [
          TextButton(
              onPressed: () => Navigator.pop(context),
              child: const Text('Cancel')),
          FilledButton(
              onPressed: () => Navigator.pop(context, controller.text.trim()),
              child: const Text('Save')),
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
            'NavPod will disconnect and remove its Bluetooth bond where the platform allows it.'),
        actions: [
          TextButton(
              onPressed: () => Navigator.pop(context, false),
              child: const Text('Cancel')),
          FilledButton(
              onPressed: () => Navigator.pop(context, true),
              child: const Text('Forget')),
        ],
      ),
    );
    if (confirmed != true) return;
    await ref.read(bleRepositoryProvider).forget();
    final settings = ref.read(appControllerProvider).settings;
    await ref
        .read(appControllerProvider.notifier)
        .updateSettings(settings.copyWith(deviceAlias: ''));
  }

  @override
  Widget build(BuildContext context, WidgetRef ref) {
    final ble = ref.watch(bleRepositoryProvider);
    final debugEnabled = ref.watch(appControllerProvider.select(
        (state) => state.settings.bleDebug || state.settings.developerMode));
    return Scaffold(
      appBar: AppBar(
          title: const Text('Device'),
          leading: BackButton(onPressed: context.pop)),
      body: ListView(padding: const EdgeInsets.all(18), children: [
        StreamBuilder<DeviceSnapshot>(
          stream: ble.state,
          initialData: ble.snapshot,
          builder: (context, snapshot) {
            final device = snapshot.data!;
            final connected = device.connection == DeviceConnection.connected;
            return Card(
              child: Padding(
                padding: const EdgeInsets.all(20),
                child: Column(
                    crossAxisAlignment: CrossAxisAlignment.start,
                    children: [
                      Text(device.name,
                          style: const TextStyle(
                              fontSize: 22, fontWeight: FontWeight.w600)),
                      const SizedBox(height: 6),
                      Text(device.connection.name.toUpperCase(),
                          style: TextStyle(
                              color: connected
                                  ? const Color(0xff22c55e)
                                  : Colors.grey,
                              fontSize: 10)),
                      if (device.error != null)
                        Padding(
                            padding: const EdgeInsets.only(top: 12),
                            child: Text(device.error!,
                                style: const TextStyle(
                                    color: Color(0xffef4444), fontSize: 11))),
                      const SizedBox(height: 20),
                      Row(
                          mainAxisAlignment: MainAxisAlignment.spaceBetween,
                          children: [
                            _info(
                                'Battery',
                                device.battery == null
                                    ? '—'
                                    : '${device.battery}%'),
                            _info(
                                'RSSI',
                                device.rssi == null
                                    ? '—'
                                    : '${device.rssi} dBm'),
                            _info('MTU', '${device.mtu}'),
                          ]),
                      const SizedBox(height: 16),
                      Text(
                          'Firmware ${device.firmware}\nSerial ${device.serial}',
                          style: const TextStyle(
                              color: Colors.grey, fontSize: 11, height: 1.7)),
                      if (connected) ...[
                        const SizedBox(height: 14),
                        Wrap(spacing: 8, children: [
                          OutlinedButton.icon(
                              onPressed: () =>
                                  _rename(context, ref, device.name),
                              icon: const Icon(Icons.edit),
                              label: const Text('Rename')),
                          OutlinedButton.icon(
                              onPressed: () => ble.disconnect(),
                              icon: const Icon(Icons.link_off),
                              label: const Text('Disconnect')),
                          TextButton.icon(
                              onPressed: () => _forget(context, ref),
                              icon: const Icon(Icons.delete_outline),
                              label: const Text('Forget')),
                        ]),
                      ],
                    ]),
              ),
            );
          },
        ),
        const SizedBox(height: 14),
        Row(children: [
          Expanded(
              child: FilledButton.icon(
                  onPressed: ble.scan,
                  icon: const Icon(Icons.bluetooth_searching),
                  label: const Text('Scan'))),
          const SizedBox(width: 10),
          Expanded(
              child: OutlinedButton.icon(
                  onPressed: ble.connectSimulation,
                  icon: const Icon(Icons.developer_board),
                  label: const Text('Simulator'))),
        ]),
        const SizedBox(height: 25),
        const Text('DISCOVERED',
            style:
                TextStyle(color: Colors.grey, fontSize: 9, letterSpacing: 1.2)),
        StreamBuilder<List<ScanResult>>(
          stream: ble.results,
          initialData: const [],
          builder: (_, snapshot) => Column(
              children: snapshot.data!
                  .map((result) => ListTile(
                        key: ValueKey(result.device.remoteId.str),
                        title: Text(result.device.platformName.isEmpty
                            ? 'NavPod'
                            : result.device.platformName),
                        subtitle: Text(
                            '${result.device.remoteId.str} · ${result.rssi} dBm'),
                        trailing: const Icon(Icons.link),
                        onTap: () => ble.connect(result.device),
                      ))
                  .toList()),
        ),
        if (debugEnabled)
          ExpansionTile(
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
                                      color: Colors.grey))))))
            ],
          ),
      ]),
    );
  }

  Widget _info(String label, String value) => Column(children: [
        Text(value, style: const TextStyle(fontSize: 17)),
        const SizedBox(height: 4),
        Text(label, style: const TextStyle(color: Colors.grey, fontSize: 9))
      ]);
}
