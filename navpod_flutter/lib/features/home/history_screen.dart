import 'package:flutter_riverpod/flutter_riverpod.dart';
import 'package:go_router/go_router.dart';
import 'package:material_ui/material_ui.dart';

import '../../core/app_controller.dart';
import '../../core/geo.dart';

class HistoryScreen extends ConsumerWidget {
  const HistoryScreen({super.key});

  @override
  Widget build(BuildContext context, WidgetRef ref) {
    final rides =
        ref.watch(appControllerProvider.select((state) => state.rides));
    return Scaffold(
      appBar: AppBar(
          title: const Text('Ride history'),
          leading: BackButton(onPressed: context.pop)),
      body: rides.isEmpty
          ? const Center(child: Text('Completed rides will appear here.'))
          : ListView.separated(
              padding: const EdgeInsets.all(18),
              itemCount: rides.length,
              separatorBuilder: (_, __) => const SizedBox(height: 8),
              itemBuilder: (context, index) {
                final ride = rides[index];
                final duration = Duration(seconds: ride.durationSeconds);
                return Card(
                  child: ListTile(
                    leading: const Icon(Icons.route, color: Color(0xff60a5fa)),
                    title: Text(ride.destination),
                    subtitle: Text(
                        '${ride.startedAt.toLocal()}\n${formatDistance(ride.distanceMeters, true)} · ${duration.inHours > 0 ? '${duration.inHours}h ' : ''}${duration.inMinutes.remainder(60)}m · max ${ride.maxSpeedKph.round()} km/h'),
                    isThreeLine: true,
                  ),
                );
              },
            ),
    );
  }
}
