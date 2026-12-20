import 'dart:async';
import 'dart:collection';
import 'dart:convert';
import 'dart:io';
import 'package:flutter/foundation.dart';
import 'package:flutter_blue_plus/flutter_blue_plus.dart';
import '../../core/models.dart';
import '../../core/permissions.dart';
import '../../core/protocol.dart';

const navPodService = '7a4e0001-6f70-4d31-9a52-4e6176506f64';
const navigationCharacteristic = '7a4e0002-6f70-4d31-9a52-4e6176506f64';
const statusCharacteristic = '7a4e0003-6f70-4d31-9a52-4e6176506f64';
const ackCharacteristic = '7a4e0004-6f70-4d31-9a52-4e6176506f64';
const configCharacteristic = '7a4e0005-6f70-4d31-9a52-4e6176506f64';
const otaCharacteristic = '7a4e0006-6f70-4d31-9a52-4e6176506f64';

class BleRepository {
  BleRepository(this._permissions);
  final AppPermissions _permissions;
  final _state = StreamController<DeviceSnapshot>.broadcast();
  final _results = StreamController<List<ScanResult>>.broadcast();
  final _logs = StreamController<String>.broadcast();
  final _pendingAck = <int, Completer<void>>{};
  final _queue = ListQueue<_QueuedWrite>();
  final _characteristicSubscriptions = <StreamSubscription<dynamic>>[];
  StreamSubscription<List<ScanResult>>? _scanSubscription;
  StreamSubscription<BluetoothConnectionState>? _connectionSubscription;
  BluetoothDevice? _device;
  BluetoothCharacteristic? _navigation;
  DeviceSnapshot _snapshot = const DeviceSnapshot();
  Timer? _telemetryTimer, _keepAliveTimer, _reconnectTimer;
  bool _manualDisconnect = false, _pumping = false, _autoReconnect = true;
  String? _displayName;
  int _sequence = 0, _reconnectAttempts = 0;
  static const _maxQueuedWrites = 32;

  Stream<DeviceSnapshot> get state => _state.stream;
  Stream<List<ScanResult>> get results => _results.stream;
  Stream<String> get logs => _logs.stream;
  DeviceSnapshot get snapshot => _snapshot;
  void setAutoReconnect(bool value) => _autoReconnect = value;
  void setDisplayName(String value) {
    _displayName = value.trim().isEmpty ? null : value.trim();
    if (_snapshot.connection == DeviceConnection.connected &&
        _displayName != null) {
      _emit(_snapshot.copyWith(name: _displayName));
    }
  }

  void _emit(DeviceSnapshot value) {
    _snapshot = value;
    _state.add(value);
  }

  void _log(String value) {
    _logs.add('${DateTime.now().toIso8601String()}  $value');
  }

  Future<void> scan() async {
    await _permissions.ensureBle();
    _emit(_snapshot.copyWith(
        connection: DeviceConnection.scanning, clearError: true));
    await _scanSubscription?.cancel();
    _scanSubscription = FlutterBluePlus.onScanResults.listen(_results.add);
    FlutterBluePlus.cancelWhenScanComplete(_scanSubscription!);
    try {
      await FlutterBluePlus.adapterState
          .where((s) => s == BluetoothAdapterState.on)
          .first
          .timeout(const Duration(seconds: 8));
      await FlutterBluePlus.startScan(
          withServices: [Guid(navPodService)],
          withNames: const ['NavPod', 'NavPod One'],
          timeout: const Duration(seconds: 12),
          androidUsesFineLocation: false);
    } catch (error) {
      _emit(_snapshot.copyWith(
          connection: DeviceConnection.disconnected, error: '$error'));
      rethrow;
    }
  }

  Future<void> stopScan() async {
    await FlutterBluePlus.stopScan();
    if (_snapshot.connection == DeviceConnection.scanning) {
      _emit(_snapshot.copyWith(connection: DeviceConnection.disconnected));
    }
  }

  Future<void> connect(BluetoothDevice device) async {
    await stopScan();
    _manualDisconnect = true;
    await _connectionSubscription?.cancel();
    if (_device != null && _device!.remoteId.str != device.remoteId.str) {
      await _device!.disconnect();
    }
    _manualDisconnect = false;
    _reconnectTimer?.cancel();
    _device = device;
    _emit(DeviceSnapshot(
        connection: DeviceConnection.connecting,
        name: _displayName ??
            (device.platformName.isEmpty ? 'NavPod' : device.platformName),
        id: device.remoteId.str));
    _connectionSubscription = device.connectionState.listen(_connectionChanged);
    await device.connect(timeout: const Duration(seconds: 15), mtu: null);
  }

  Future<void> _connectionChanged(BluetoothConnectionState connection) async {
    if (connection == BluetoothConnectionState.connected) {
      try {
        await _configure();
      } catch (error) {
        _emit(_snapshot.copyWith(
            connection: DeviceConnection.disconnected,
            error: 'Device setup failed: $error'));
      }
      return;
    }
    _navigation = null;
    _failPendingAndQueued(StateError('BLE connection closed'));
    await _cancelCharacteristicSubscriptions();
    _telemetryTimer?.cancel();
    _keepAliveTimer?.cancel();
    _emit(_snapshot.copyWith(
        connection: DeviceConnection.disconnected, rssi: null));
    if (!_manualDisconnect &&
        _autoReconnect &&
        _device != null &&
        _reconnectAttempts < 5) {
      _reconnectAttempts++;
      final attempt = _reconnectAttempts;
      _emit(_snapshot.copyWith(connection: DeviceConnection.reconnecting));
      _reconnectTimer = Timer(
          Duration(
              milliseconds: (700 * (1 << attempt)).clamp(0, 12000).toInt()),
          () async {
        try {
          await _device!
              .connect(timeout: const Duration(seconds: 12), mtu: null);
        } catch (error) {
          if (attempt == 5) {
            _emit(_snapshot.copyWith(
                connection: DeviceConnection.disconnected,
                error: 'Reconnect failed: $error'));
          }
        }
      });
    }
  }

  Future<void> _configure() async {
    await _cancelCharacteristicSubscriptions();
    final device = _device!;
    if (Platform.isAndroid) {
      final mtu = await device.requestMtu(247);
      await device.requestConnectionPriority(
          connectionPriorityRequest: ConnectionPriority.high);
      _emit(_snapshot.copyWith(mtu: mtu));
    }
    final services = await device.discoverServices();
    BluetoothService? service;
    for (final candidate in services) {
      if (candidate.uuid == Guid(navPodService)) service = candidate;
    }
    if (service == null) throw StateError('NavPod service was not found');
    for (final characteristic in service.characteristics) {
      if (characteristic.uuid == Guid(navigationCharacteristic)) {
        _navigation = characteristic;
      }
      if (characteristic.uuid == Guid(ackCharacteristic) ||
          characteristic.uuid == Guid(statusCharacteristic)) {
        await characteristic.setNotifyValue(true);
        _characteristicSubscriptions
            .add(characteristic.lastValueStream.listen(_receive));
      }
    }
    if (_navigation == null) {
      throw StateError('Navigation characteristic is unavailable');
    }
    var battery = _snapshot.battery, firmware = '—', serial = '—';
    try {
      final batteryService = services.firstWhere((s) => s.uuid == Guid('180F'));
      final characteristic = batteryService.characteristics
          .firstWhere((c) => c.uuid == Guid('2A19'));
      final value = await characteristic.read();
      if (value.isNotEmpty) battery = value.first;
      await characteristic.setNotifyValue(true);
      _characteristicSubscriptions
          .add(characteristic.lastValueStream.listen((v) {
        if (v.isNotEmpty) _emit(_snapshot.copyWith(battery: v.first));
      }));
    } on StateError {/* Custom battery packets remain supported. */}
    try {
      final info = services.firstWhere((s) => s.uuid == Guid('180A'));
      for (final c in info.characteristics) {
        if (c.uuid == Guid('2A26')) {
          firmware = utf8.decode(await c.read()).replaceAll('\u0000', '');
        }
        if (c.uuid == Guid('2A25')) {
          serial = utf8.decode(await c.read()).replaceAll('\u0000', '');
        }
      }
    } on StateError {/* Optional standard Device Information Service. */}
    _reconnectAttempts = 0;
    _emit(_snapshot.copyWith(
        connection: DeviceConnection.connected,
        name: _displayName ??
            (device.platformName.isEmpty ? 'NavPod' : device.platformName),
        battery: battery,
        firmware: firmware,
        serial: serial,
        clearError: true));
    _startTelemetry();
  }

  Future<void> _cancelCharacteristicSubscriptions() async {
    for (final subscription in _characteristicSubscriptions) {
      await subscription.cancel();
    }
    _characteristicSubscriptions.clear();
  }

  void _startTelemetry() {
    _telemetryTimer?.cancel();
    _keepAliveTimer?.cancel();
    _telemetryTimer = Timer.periodic(const Duration(seconds: 4), (_) async {
      if (_device?.isConnected ?? false) {
        try {
          _emit(_snapshot.copyWith(rssi: await _device!.readRssi()));
        } catch (_) {/* Link state stream handles loss. */}
      }
    });
    _keepAliveTimer = Timer.periodic(
        const Duration(seconds: 15), (_) => enqueue(PacketType.keepAlive));
  }

  void _receive(List<int> bytes) {
    if (bytes.isEmpty) return;
    try {
      final packet = decodeFrame(bytes);
      _log(
          'RX type=${packet.type} seq=${packet.sequence} bytes=${bytes.length}');
      if (packet.type == packetTypeIds[PacketType.acknowledgement]) {
        final pending = _pendingAck.remove(packet.sequence);
        if (packet.payload.length != 1) {
          pending?.completeError(
              const FormatException('Malformed acknowledgement'));
        } else if (packet.payload.first == 1) {
          pending?.complete();
        } else {
          pending?.completeError(
              StateError('NavPod rejected packet ${packet.sequence}'));
        }
      } else if (packet.type == packetTypeIds[PacketType.battery]) {
        if (packet.payload.length != 1 || packet.payload.first > 100) {
          throw const FormatException('Malformed battery packet');
        }
        _emit(_snapshot.copyWith(battery: packet.payload.first));
      }
    } on FormatException catch (error) {
      _log('RX rejected: ${error.message}');
    }
  }

  Future<void> sendNavigation(NavPacket packet) async {
    final sequence = _sequence++ & 0xff;
    await _enqueueBytes(encodeNavigation(packet, sequence), sequence);
  }

  /// Sends a heading-up route window (packet type 15).
  Future<void> sendRoute(
      {required List<(int, int)> points, required int windowMeters}) async {
    final sequence = _sequence++ & 0xff;
    await _enqueueBytes(
        encodeRoute(points: points, windowMeters: windowMeters, sequence: sequence),
        sequence);
  }

  Future<void> enqueue(PacketType type, [List<int> payload = const []]) async {
    final sequence = _sequence++ & 0xff;
    await _enqueueBytes(frame(type, sequence, payload), sequence);
  }

  Future<void> _enqueueBytes(List<int> bytes, int sequence) {
    if (_queue.length >= _maxQueuedWrites) {
      throw StateError('BLE command queue is full');
    }
    final completer = Completer<void>();
    _queue.add(_QueuedWrite(Uint8List.fromList(bytes), sequence, completer));
    _pump();
    return completer.future;
  }

  Future<void> _pump() async {
    if (_pumping) return;
    _pumping = true;
    while (_queue.isNotEmpty) {
      final item = _queue.removeFirst();
      try {
        if (_snapshot.simulated) {
          await Future<void>.delayed(const Duration(milliseconds: 8));
          _log('SIM TX seq=${item.sequence} bytes=${item.bytes.length}');
        } else {
          final characteristic = _navigation;
          if (characteristic == null || !(_device?.isConnected ?? false)) {
            throw StateError('NavPod is not connected');
          }
          for (var attempt = 0; attempt < 3; attempt++) {
            if (!(_device?.isConnected ?? false)) {
              throw StateError('NavPod disconnected during command delivery');
            }
            final ack = Completer<void>();
            _pendingAck[item.sequence] = ack;
            await characteristic.write(item.bytes,
                withoutResponse: false, timeout: 2);
            try {
              await ack.future.timeout(const Duration(milliseconds: 900));
              break;
            } on TimeoutException {
              _pendingAck.remove(item.sequence);
              if (attempt == 2) rethrow;
            }
          }
          _log('TX ACK seq=${item.sequence} bytes=${item.bytes.length}');
        }
        item.completer.complete();
      } catch (error) {
        item.completer.completeError(error);
        _log('TX failed seq=${item.sequence}: $error');
      }
    }
    _pumping = false;
  }


  void _failPendingAndQueued(Object error) {
    for (final pending in _pendingAck.values) {
      if (!pending.isCompleted) pending.completeError(error);
    }
    _pendingAck.clear();
    while (_queue.isNotEmpty) {
      final queued = _queue.removeFirst();
      if (!queued.completer.isCompleted) queued.completer.completeError(error);
    }
  }

  Future<void> connectSimulation() async {
    if (!kDebugMode) {
      throw StateError('The BLE simulator is available only in debug builds.');
    }
    _manualDisconnect = false;
    _emit(const DeviceSnapshot(
        connection: DeviceConnection.connected,
        name: 'NavPod Simulator',
        id: 'SIM-C6-001',
        rssi: -48,
        battery: 84,
        firmware: '2.0.0-sim',
        serial: 'SIM-C6-001',
        simulated: true));
    _keepAliveTimer?.cancel();
    _keepAliveTimer = Timer.periodic(const Duration(seconds: 15),
        (_) => _log('SIM heartbeat ${heartbeat(_sequence++).length} bytes'));
  }

  void setSimulatedBattery(int battery) {
    if (_snapshot.simulated) {
      _emit(_snapshot.copyWith(battery: battery.clamp(0, 100).toInt()));
    }
  }

  Future<void> pair() async {
    if (Platform.isAndroid && _device != null) await _device!.createBond();
  }

  Future<void> disconnect() async {
    _manualDisconnect = true;
    _reconnectTimer?.cancel();
    _telemetryTimer?.cancel();
    _keepAliveTimer?.cancel();
    if (_device != null) await _device!.disconnect();
    _emit(_snapshot.copyWith(
        connection: DeviceConnection.disconnected,
        simulated: false,
        rssi: null));
  }

  Future<bool> forget() async {
    final device = _device;
    await disconnect();
    var phoneBondRemovalRequested = false;
    if (Platform.isAndroid && device != null && device.isConnected == false) {
      try {
        await device.removeBond();
        phoneBondRemovalRequested = true;
      } catch (_) {
        // Keep cleanup local, but let the UI explain that OS unpairing needs care.
      }
    }
    _device = null;
    _displayName = null;
    _emit(const DeviceSnapshot());
    return phoneBondRemovalRequested;
  }

  Future<void> dispose() async {
    await disconnect();
    await _scanSubscription?.cancel();
    await _connectionSubscription?.cancel();
    await _cancelCharacteristicSubscriptions();
    _failPendingAndQueued(StateError('BLE repository disposed'));
    await _state.close();
    await _results.close();
    await _logs.close();
  }
}

class _QueuedWrite {
  const _QueuedWrite(this.bytes, this.sequence, this.completer);
  final Uint8List bytes;
  final int sequence;
  final Completer<void> completer;
}

abstract interface class OtaTransport {
  Future<void> sendChunk(int offset, List<int> bytes);
}
