import 'package:flutter_test/flutter_test.dart';
import 'package:material_ui/material_ui.dart';
import 'package:navpod/core/models.dart';
import 'package:navpod/features/simulation/sample_route.dart';
import 'package:navpod/widgets/tft_display.dart';
void main() {
  testWidgets('TFT page contains only the custom navigation canvas', (tester) async {
    final route = createSimulationRoute();
    await tester.pumpWidget(MaterialApp(home: SizedBox(width: 128, height: 160, child: TftDisplay(snapshot: NavigationSnapshot(route: route, distanceToTurn: 300, remainingMeters: 4000), metric: true))));
    await tester.pump(const Duration(milliseconds: 200));
    expect(
      find.descendant(
        of: find.byType(TftDisplay),
        matching: find.byType(CustomPaint),
      ),
      findsOneWidget,
    );
    expect(find.text('Ride stats'), findsNothing);
    expect(find.byIcon(Icons.settings), findsNothing);
  });
}
