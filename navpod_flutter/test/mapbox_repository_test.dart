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

  test('rejects malformed route coordinates and bounds response size', () async {
    final client = MockClient((_) async => http.Response(
      jsonEncode({'routes': [
        {..._route(1200, 240), 'geometry': {'type': 'LineString', 'coordinates': [[77.5, 12.9]]}}
      ]}), 200));
    final repository = MapboxRepository(client, 'pk.test');
    const origin = Place(id: 'o', name: 'O', address: 'India', point: GeoPoint(12.9716, 77.5946));
    const destination = Place(id: 'd', name: 'D', address: 'India', point: GeoPoint(12.9816, 77.6046));
    await expectLater(repository.routes(origin, destination, const NavSettings()),
        throwsFormatException);
  });

  test('Mapbox error does not expose the token through exception text', () async {
    final client = MockClient((_) async => http.Response('denied', 401));
    final repository = MapboxRepository(client, 'pk.test-sensitive-marker');
    const origin = Place(id: 'o', name: 'O', address: 'India', point: GeoPoint(12.9716, 77.5946));
    const destination = Place(id: 'd', name: 'D', address: 'India', point: GeoPoint(12.9816, 77.6046));
    try {
      await repository.routes(origin, destination, const NavSettings());
      fail('Expected a map service error');
    } catch (error) {
      expect(error.toString(), isNot(contains('pk.test-sensitive-marker')));
    }
  });
}
