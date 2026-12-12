import 'dart:convert';

import 'package:flutter_test/flutter_test.dart';
import 'package:http/http.dart' as http;
import 'package:http/testing.dart';
import 'package:navpod/core/models.dart';
import 'package:navpod/features/maps/mapbox_repository.dart';

Map<String, dynamic> _route(double distance, double duration) => {
      'distance': distance,
      'duration': duration,
      'geometry': {
        'type': 'LineString',
        'coordinates': [
          [77.5946, 12.9716],
          [77.6046, 12.9816],
        ],
      },
      'legs': [
        {
          'steps': [
            {
              'name': 'MG Road',
              'maneuver': {
                'type': 'depart',
                'instruction': 'Head east',
                'location': [77.5946, 12.9716],
              },
            },
            {
              'name': 'Destination Road',
              'maneuver': {
                'type': 'arrive',
                'instruction': 'Arrive at destination',
                'location': [77.6046, 12.9816],
              },
            },
          ],
        },
      ],
    };

void main() {
  test('returns route alternatives and sorts by distance when requested',
      () async {
    final client = MockClient((request) async {
      expect(request.url.queryParameters['alternatives'], 'true');
      return http.Response(
        jsonEncode({
          'routes': [_route(1200, 240), _route(900, 300)]
        }),
        200,
      );
    });
    final repository = MapboxRepository(client, 'pk.test');
    const origin = Place(
      id: 'origin',
      name: 'Bengaluru',
      address: 'Bengaluru, India',
      point: GeoPoint(12.9716, 77.5946),
    );
    const destination = Place(
      id: 'destination',
      name: 'MG Road',
      address: 'Bengaluru, India',
      point: GeoPoint(12.9816, 77.6046),
    );

    final routes = await repository.routes(
      origin,
      destination,
      const NavSettings(shortestRoute: true),
    );

    expect(routes, hasLength(2));
    expect(routes.first.distanceMeters, 900);
    expect(routes.first.maneuvers.last.type, ManeuverType.arrive);
    expect(routes.first.maneuvers.last.street, 'Destination Road');
  });
}
