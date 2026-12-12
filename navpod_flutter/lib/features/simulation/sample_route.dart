import '../../core/models.dart';

final simulationOrigin = const Place(
    id: 'sim-origin',
    name: 'Indiranagar',
    address: 'Bengaluru, Karnataka',
    point: GeoPoint(12.9719, 77.6412));
final simulationDestination = const Place(
    id: 'sim-destination',
    name: 'MG Road',
    address: 'Bengaluru, Karnataka',
    point: GeoPoint(12.9756, 77.6068));

NavRoute createSimulationRoute() {
  final points = const [
    GeoPoint(12.9719, 77.6412),
    GeoPoint(12.9708, 77.6385),
    GeoPoint(12.9695, 77.6350),
    GeoPoint(12.9688, 77.6312),
    GeoPoint(12.9691, 77.6270),
    GeoPoint(12.9702, 77.6235),
    GeoPoint(12.9700, 77.6192),
    GeoPoint(12.9685, 77.6154),
    GeoPoint(12.9681, 77.6110),
    GeoPoint(12.9700, 77.6082),
    GeoPoint(12.9726, 77.6070),
    GeoPoint(12.9756, 77.6068)
  ];
  final maneuvers = [
    Maneuver(
        id: '0',
        type: ManeuverType.depart,
        instruction: 'Continue straight',
        point: points[0],
        atDistance: 0,
        street: '100 Feet Road'),
    Maneuver(
        id: '1',
        type: ManeuverType.left,
        instruction: 'Turn left',
        point: points[2],
        atDistance: 690,
        street: 'Old Madras Road'),
    Maneuver(
        id: '2',
        type: ManeuverType.straight,
        instruction: 'Continue straight',
        point: points[4],
        atDistance: 1600,
        street: 'Old Madras Road'),
    Maneuver(
        id: '3',
        type: ManeuverType.slightRight,
        instruction: 'Keep right',
        point: points[7],
        atDistance: 2840,
        street: 'Swami Vivekananda Road'),
    Maneuver(
        id: '4',
        type: ManeuverType.right,
        instruction: 'Turn right',
        point: points[9],
        atDistance: 3520,
        street: 'MG Road'),
    Maneuver(
        id: '5',
        type: ManeuverType.arrive,
        instruction: 'Destination ahead',
        point: points.last,
        atDistance: 4380),
  ];
  return NavRoute(
      id: 'simulation-mg-road',
      origin: simulationOrigin,
      destination: simulationDestination,
      points: points,
      maneuvers: maneuvers,
      distanceMeters: 4380,
      durationSeconds: 744);
}
