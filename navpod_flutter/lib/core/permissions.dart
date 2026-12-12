import 'dart:io';
import 'package:permission_handler/permission_handler.dart';

class AppPermissions {
  Future<void> ensureBle() async {
    if (Platform.isAndroid) {
      final statuses = await [
        Permission.bluetoothScan,
        Permission.bluetoothConnect
      ].request();
      if (statuses.values.any((s) => s.isPermanentlyDenied))
        throw StateError(
            'Bluetooth permission is blocked. Enable Nearby devices in system settings.');
      if (statuses.values.any((s) => !s.isGranted))
        throw StateError(
            'Nearby devices permission is required to find NavPod.');
    }
  }

  Future<void> ensureNavigation() async {
    await ensureForegroundLocation();
    if (Platform.isAndroid) await Permission.notification.request();
    // Always Allow may require a separate trip to system settings on Android 11+
    // and iOS. Never silently start a foreground-only ride labelled as background.
    var background = await Permission.locationAlways.status;
    if (!background.isGranted)
      background = await Permission.locationAlways.request();
    if (!background.isGranted)
      throw StateError(
          'Allow location “All the time” so navigation can continue while the phone is locked.');
  }

  Future<void> ensureForegroundLocation() async {
    if (!await Permission.locationWhenInUse.request().isGranted) {
      throw StateError(
          'Location permission is required to find your current position.');
    }
  }
}
