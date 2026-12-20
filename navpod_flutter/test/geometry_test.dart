import 'package:flutter_test/flutter_test.dart';
import 'package:navpod/core/geo.dart';
import 'package:navpod/features/simulation/sample_route.dart';
void main() {
  test('segment projection measures off-route distance and progress', () { final route = createSimulationRoute(); final point = pointAlong(route, 700); final projection = projectOnRoute(route, point); expect(projection.distance, lessThan(.01)); expect(projection.progress, closeTo(700, .01)); });
  test('simulation destination is in supported Indian region', () { expect(createSimulationRoute().destination.point.isInIndia, isTrue); });
}
