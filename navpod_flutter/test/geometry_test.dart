import 'package:flutter_test/flutter_test.dart';
import 'package:navpod/core/geo.dart';
import 'package:navpod/features/simulation/sample_route.dart';
void main() {
  test('segment projection measures off-route distance and progress', () { final route = createSimulationRoute(); final point = pointAlong(route, 700); final projection = projectOnRoute(route, point); expect(projection.distance, lessThan(.01)); expect(projection.progress, closeTo(700, .01)); });
  test('simulation destination is in supported Indian region', () { expect(createSimulationRoute().destination.point.isInIndia, isTrue); });
  test('routeAhead anchors at the device and respects the send window', () {
    final route = createSimulationRoute();
    final origin = pointAlong(route, 500);
    final points = routeAhead(route, origin, 500, 0);
    expect(points.first, (0, 0));
    expect(points.length, greaterThan(1));
    expect(points.length, lessThanOrEqualTo(kRouteMaxPoints));
    for (final (ahead, left) in points) {
      expect(left, inInclusiveRange(-200, 200));
      // Straight-line distance from the device never exceeds the window, but
      // points may sit behind it (route doubling back), so only -1000..1000.
      expect(ahead, inInclusiveRange(-1000, 1000));
    }
  });
  test('routeAhead rotates with heading so left/right stay device-relative', () {
    final route = createSimulationRoute();
    final origin = pointAlong(route, 300);
    final north = routeAhead(route, origin, 300, 0);
    final east = routeAhead(route, origin, 300, 90);
    expect(north, isNot(east));
  });
}
