import 'package:flutter/foundation.dart';
import 'package:flutter_riverpod/flutter_riverpod.dart';
import 'package:go_router/go_router.dart';
import 'package:material_ui/material_ui.dart';

import '../../core/app_controller.dart';
import '../../core/app_theme.dart';
import '../../core/models.dart';

class SettingsScreen extends ConsumerWidget {
  const SettingsScreen({super.key});

  @override
  Widget build(BuildContext context, WidgetRef ref) {
    final settings = ref.watch(appControllerProvider.select((s) => s.settings));
    final controller = ref.read(appControllerProvider.notifier);
    void update(NavSettings value) => controller.updateSettings(value);
    var pendingMapboxToken = settings.mapboxToken;
    void saveMapboxToken() =>
        update(settings.copyWith(mapboxToken: pendingMapboxToken.trim()));

    return Scaffold(
      appBar: AppBar(
        title: const Text('Settings'),
        leading: BackButton(onPressed: () => context.pop()),
      ),
      body: ListView(
        padding: const EdgeInsets.fromLTRB(18, 8, 18, 32),
        children: [
          const _Label('NAVIGATION'),
          _SettingsGroup(children: [
            SwitchListTile(
              title: const Text('Enable Voice Guidance'),
              subtitle: Text(settings.voiceEnabled
                  ? 'English or Hindi prompts'
                  : 'Display and vibration only'),
              value: settings.voiceEnabled,
              onChanged: (v) => update(settings.copyWith(voiceEnabled: v)),
            ),
            if (settings.voiceEnabled) ...[
              const Divider(height: 1, indent: 16, endIndent: 16),
              ListTile(
                title: const Text('Voice language'),
                trailing: DropdownButton<String>(
                  value: settings.voiceLanguage,
                  items: const [
                    DropdownMenuItem(value: 'en-IN', child: Text('English')),
                    DropdownMenuItem(value: 'hi-IN', child: Text('हिन्दी')),
                  ],
                  onChanged: (v) =>
                      update(settings.copyWith(voiceLanguage: v)),
                ),
              ),
              ListTile(
                title: const Text('Voice volume'),
                subtitle: Slider(
                  value: settings.voiceVolume,
                  onChanged: (v) => update(settings.copyWith(voiceVolume: v)),
                ),
              ),
              ListTile(
                title: const Text('Speech rate'),
                subtitle: Slider(
                  value: settings.speechRate,
                  min: .35,
                  max: .8,
                  onChanged: (v) => update(settings.copyWith(speechRate: v)),
                ),
              ),
            ],
            const Divider(height: 1, indent: 16, endIndent: 16),
            const ListTile(
              title: Text('Theme'),
              subtitle: Text('Dark · Carbon / Ivory / Acid'),
              trailing: Icon(Icons.dark_mode_outlined),
            ),
            SwitchListTile(
              title: const Text('Metric units'),
              value: settings.metric,
              onChanged: (v) => update(settings.copyWith(metric: v)),
            ),
            SwitchListTile(
              title: const Text('Avoid highways'),
              value: settings.avoidHighways,
              onChanged: (v) => update(settings.copyWith(avoidHighways: v)),
            ),
            SwitchListTile(
              title: const Text('Avoid tolls'),
              value: settings.avoidTolls,
              onChanged: (v) => update(settings.copyWith(avoidTolls: v)),
            ),
            SwitchListTile(
              title: const Text('Auto Reconnect'),
              value: settings.autoReconnect,
              onChanged: (v) => update(settings.copyWith(autoReconnect: v)),
            ),
          ]),
          if (kDebugMode) ...[
            const _Label('DEVELOPMENT'),
            _SettingsGroup(children: [
              SwitchListTile(
                title: const Text('Navigation Simulation'),
                subtitle: const Text('Test GPS routes without riding'),
                value: settings.simulation,
                onChanged: (v) => update(settings.copyWith(simulation: v)),
              ),
              SwitchListTile(
                title: const Text('Developer Mode'),
                value: settings.developerMode,
                onChanged: (v) => update(settings.copyWith(developerMode: v)),
              ),
              SwitchListTile(
                title: const Text('BLE Debug'),
                value: settings.bleDebug,
                onChanged: (v) => update(settings.copyWith(bleDebug: v)),
              ),
            ]),
          ],
          const _Label('MAPBOX · INDIA'),
          _SettingsGroup(children: [
            Padding(
              padding: const EdgeInsets.fromLTRB(16, 16, 16, 8),
              child: TextFormField(
                initialValue: settings.mapboxToken,
                obscureText: true,
                decoration: const InputDecoration(
                  labelText: 'Public access token',
                  border: OutlineInputBorder(),
                ),
                onChanged: (v) => pendingMapboxToken = v,
                onEditingComplete: saveMapboxToken,
                onTapOutside: (_) => saveMapboxToken(),
                onFieldSubmitted: (_) => saveMapboxToken(),
              ),
            ),
            const Padding(
              padding: EdgeInsets.fromLTRB(16, 6, 16, 16),
              child: Text(
                'Stored in Android EncryptedSharedPreferences or the iOS Keychain. Search and routing are restricted to India.',
                style: TextStyle(color: NavPodColors.muted, fontSize: 11),
              ),
            ),
          ]),
          const _Label('ABOUT'),
          _SettingsGroup(children: const [
            ListTile(
              title: Text('NavPod'),
              subtitle: Text('Version 1.0.0 · Protocol v2 · ESP32-C6 ready'),
            ),
            Divider(height: 1, indent: 16, endIndent: 16),
            ListTile(
              title: Text('Privacy'),
              subtitle: Text(
                  'Location is processed on this phone. Rides and settings remain on-device unless you export them.'),
              trailing: Icon(Icons.privacy_tip_outlined),
            ),
          ]),
        ],
      ),
    );
  }
}

class _SettingsGroup extends StatelessWidget {
  const _SettingsGroup({required this.children});
  final List<Widget> children;

  @override
  Widget build(BuildContext context) => Card(
        clipBehavior: Clip.antiAlias,
        child: Column(mainAxisSize: MainAxisSize.min, children: children),
      );
}

class _Label extends StatelessWidget {
  const _Label(this.value);
  final String value;

  @override
  Widget build(BuildContext context) => Padding(
        padding: const EdgeInsets.fromLTRB(4, 22, 4, 9),
        child: Text(
          value,
          style: const TextStyle(
            color: NavPodColors.muted,
            fontSize: 10,
            fontWeight: FontWeight.w700,
            letterSpacing: 1.2,
          ),
        ),
      );
}
