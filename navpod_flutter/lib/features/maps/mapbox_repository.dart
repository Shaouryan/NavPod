import 'dart:async';
import 'dart:convert';
import 'package:http/http.dart' as http;
import '../../core/geo.dart';
import '../../core/models.dart';

abstract interface class MapsRepository {
  Future<List<Place>> search(String query, GeoPoint proximity);
  Future<Place?> reverseGeocode(GeoPoint point);
  Future<NavRoute> route(Place origin, Place destination, NavSettings settings);
  Future<List<NavRoute>> routes(
      Place origin, Place destination, NavSettings settings);
}

class MapboxRepository implements MapsRepository {
  MapboxRepository(this._client, this._token);
  final http.Client _client;
  final String _token;
  static const indiaBounds = '68.0,6.0,97.5,37.5';

  void _requireToken() {
    if (_token.trim().isEmpty) {
      throw StateError(
          'Add a Mapbox public token in Settings before searching or routing.');
    }
  }

  @override
  Future<Place?> reverseGeocode(GeoPoint point) async {
    if (!_validPoint(point)) return null;
    _requireToken();
    final uri = Uri.https('api.mapbox.com', '/search/geocode/v6/reverse', {
      'longitude': '${point.longitude}',
      'latitude': '${point.latitude}',
      'country': 'in',
      'limit': '1',
      'access_token': _token,
    });
    final json = await _get(uri);
    final features = json['features'];
    if (features is! List || features.isEmpty) return null;
    if (features.first is! Map) throw const FormatException('Malformed geocoding feature');
    final feature = (features.first as Map).cast<String, dynamic>();
    final properties =
        (feature['properties'] as Map?)?.cast<String, dynamic>() ?? {};
    final geometry = feature['geometry'];
    final coordinates = geometry is Map ? geometry['coordinates'] : null;
    final resolvedPoint = coordinates == null ? point : _pointFromCoordinates(coordinates);
    return Place(
      id: _safeText(feature['id'],
          'location-${point.latitude}-${point.longitude}'),
      name: _safeText(properties['name'] ?? properties['place_formatted'], 'Current location'),
      address: _safeText(properties['full_address'] ?? properties['place_formatted'], 'India'),
      point: resolvedPoint,
    );
  }

  @override
  Future<List<Place>> search(String query, GeoPoint proximity) async {
    if (query.trim().length > 120) throw ArgumentError('Search text is too long.');
    final coordinate =
        RegExp(r'^\s*(-?\d+(?:\.\d+)?)\s*,\s*(-?\d+(?:\.\d+)?)\s*$')
            .firstMatch(query);
    if (coordinate != null) {
      final point = GeoPoint(double.parse(coordinate.group(1)!),
          double.parse(coordinate.group(2)!));
      if (!point.isInIndia) return const [];
      return [
        Place(
            id: 'coordinate-${point.latitude}-${point.longitude}',
            name: 'Dropped point',
            address:
                '${point.latitude.toStringAsFixed(5)}, ${point.longitude.toStringAsFixed(5)}',
            point: point)
      ];
    }
    if (query.trim().length < 2) return const [];
    if (query.trim().length > 120 || !_validPoint(proximity)) {
      throw ArgumentError('Search text or proximity is invalid.');
    }
    _requireToken();
    final uri = Uri.https('api.mapbox.com', '/search/geocode/v6/forward', {
      'q': query.trim(),
      'country': 'in',
      'bbox': indiaBounds,
      'proximity': '${proximity.longitude},${proximity.latitude}',
      'autocomplete': 'true',
      'limit': '10',
      'access_token': _token
    });
    final json = await _get(uri);
    final rawFeatures = json['features'];
    if (rawFeatures is! List || rawFeatures.length > 100) {
      throw const FormatException('Malformed geocoding feature list');
    }
    return rawFeatures
        .where((f) {
          if (f is! Map) return false;
          final properties = f['properties'];
          if (properties is! Map) return false;
          // Server-side country=in + bbox already restrict to India; only drop
          // features that explicitly declare a non-Indian country code.
          final context = properties['context'];
          if (context is! Map) return true;
          final country = context['country'];
          if (country is! Map) return true;
          final countryCode = country['country_code'];
          if (countryCode is! String) return true;
          return countryCode.toUpperCase() == 'IN';
        })
        .map((f) {
          final map = (f as Map).cast<String, dynamic>();
          final propertiesRaw = map['properties'];
          if (propertiesRaw is! Map) throw const FormatException('Malformed place properties');
          final properties = propertiesRaw.cast<String, dynamic>();
          final geometry = map['geometry'];
          if (geometry is! Map) throw const FormatException('Malformed place geometry');
          final point = _pointFromCoordinates(geometry['coordinates']);
          return Place(
              id: _safeText(map['id'] ?? properties['mapbox_id'],
                  'location-${point.latitude}-${point.longitude}'),
              name: _safeText(properties['name'], 'Destination'),
              address: _safeText(properties['full_address'] ?? properties['place_formatted'], 'India'),
              point: point);
        })
        .where((place) => _validPoint(place.point))
        .take(10)
        .toList();
  }

  @override
  Future<NavRoute> route(
      Place origin, Place destination, NavSettings settings) async {
    final options = await routes(origin, destination, settings);
    return options.first;
  }

  @override
  Future<List<NavRoute>> routes(
      Place origin, Place destination, NavSettings settings) async {
    _requireToken();
    if (!_validPoint(origin.point) || !_validPoint(destination.point)) {
      throw ArgumentError('Version 1 routes must start and finish in India.');
    }
    final excludes = [
      if (settings.avoidHighways) 'motorway',
      if (settings.avoidTolls) 'toll'
    ].join(',');
    final coordinates =
        '${origin.point.longitude},${origin.point.latitude};${destination.point.longitude},${destination.point.latitude}';
    final uri = Uri.https(
        'api.mapbox.com', '/directions/v5/mapbox/driving/$coordinates', {
      'steps': 'true',
      'geometries': 'geojson',
      'overview': 'full',
      'voice_instructions': 'true',
      'banner_instructions': 'true',
      'alternatives': 'true',
      'language': 'en',
      if (excludes.isNotEmpty) 'exclude': excludes,
      'access_token': _token
    });
    final json = await _get(uri);
    final routes = json['routes'];
    if (routes is! List || routes.length > 10) {
      throw const FormatException('Malformed route list');
    }
    if (routes.isEmpty) {
      throw StateError('No route found');
    }
    if (routes.any((route) => route is! Map)) {
      throw const FormatException('Malformed route candidate');
    }
    final candidates = routes.cast<Map<dynamic, dynamic>>().toList();
    if (settings.shortestRoute) {
      candidates.sort((a, b) => _finiteNumber(a['distance'], 'route distance')
          .compareTo(_finiteNumber(b['distance'], 'route distance')));
    }
    return candidates
        .map((routeMap) =>
            _parseRoute(routeMap.cast<String, dynamic>(), origin, destination))
        .toList();
  }

  NavRoute _parseRoute(
      Map<String, dynamic> routeMap, Place origin, Place destination) {
    final distance = _finiteNumber(routeMap['distance'], 'route distance');
    final duration = _finiteNumber(routeMap['duration'], 'route duration');
    if (distance < 0 || duration <= 0) {
      throw const FormatException('Invalid route distance or duration');
    }
    final geometry = routeMap['geometry'];
    if (geometry is! Map || geometry['coordinates'] is! List) {
      throw const FormatException('Malformed route geometry');
    }
    final rawPoints = geometry['coordinates'] as List;
    if (rawPoints.length < 2 || rawPoints.length > 20000) {
      throw const FormatException('Invalid route point count');
    }
    final points = rawPoints.map((raw) {
      if (raw is! List || raw.length < 2 || raw[0] is! num || raw[1] is! num) {
        throw const FormatException('Malformed route coordinate');
      }
      final point = GeoPoint((raw[1] as num).toDouble(), (raw[0] as num).toDouble());
      if (!_validPoint(point)) throw const FormatException('Route coordinate out of bounds');
      return point;
    }).toList();
    final cumulative = cumulativeDistances(points);
    final legs = routeMap['legs'];
    if (legs is! List || legs.isEmpty || legs.first is! Map ||
        (legs.first as Map)['steps'] is! List) {
      throw const FormatException('Malformed route legs');
    }
    final steps = (legs.first as Map)['steps'] as List;
    if (steps.length > 2000) throw const FormatException('Too many route steps');
    final maneuvers = <Maneuver>[];
    for (var index = 0; index < steps.length; index++) {
      final rawStep = steps[index];
      if (rawStep is! Map || rawStep['maneuver'] is! Map) {
        throw const FormatException('Malformed route step');
      }
      final step = rawStep.cast<String, dynamic>();
      final maneuver = (step['maneuver'] as Map).cast<String, dynamic>();
      final location = maneuver['location'];
      if (location is! List || location.length < 2 ||
          location[0] is! num || location[1] is! num) {
        throw const FormatException('Malformed maneuver coordinate');
      }
      final point = GeoPoint((location[1] as num).toDouble(), (location[0] as num).toDouble());
      if (!_validPoint(point)) throw const FormatException('Maneuver coordinate out of bounds');
      var nearestIndex = 0;
      var nearestDistance = double.infinity;
      for (var i = 0; i < points.length; i++) {
        final d = distanceMeters(point, points[i]);
        if (d < nearestDistance) {
          nearestDistance = d;
          nearestIndex = i;
        }
      }
      final rawIntersections = step['intersections'];
      if (rawIntersections != null && rawIntersections is! List) {
        throw const FormatException('Malformed route intersections');
      }
      final intersections = rawIntersections as List? ?? const [];
      final firstIntersection = intersections.isEmpty ? null : intersections.first;
      if (firstIntersection != null && firstIntersection is! Map) {
        throw const FormatException('Malformed route intersection');
      }
      final rawLanes = firstIntersection == null ? null : firstIntersection['lanes'];
      if (rawLanes != null && rawLanes is! List) {
        throw const FormatException('Malformed route lanes');
      }
      final lanes = (rawLanes as List? ?? const []).map((lane) {
        if (lane is! Map) throw const FormatException('Malformed route lane');
        final rawDirections = lane['directions'];
        if (rawDirections != null && rawDirections is! List) {
          throw const FormatException('Malformed lane directions');
        }
        return Lane(
          (rawDirections as List? ?? const [])
              .whereType<String>()
              .take(8)
              .toList(),
          lane['active'] == true,
        );
      }).take(16).toList();
      maneuvers.add(Maneuver(
          id: '${routeMap['distance']}-$index',
          type: _maneuverType(maneuver),
          instruction: _safeText(maneuver['instruction'], 'Continue'),
          point: point,
          atDistance: cumulative[nearestIndex],
          street: _safeText(step['name'], ''),
          lanes: lanes));
    }
    return NavRoute(
        id: 'route-${DateTime.now().millisecondsSinceEpoch}-${routeMap['distance']}',
        origin: origin,
        destination: destination,
        points: points,
        maneuvers: maneuvers,
        distanceMeters: distance,
        durationSeconds: duration);
  }

  Future<Map<String, dynamic>> _get(Uri uri) async {
    late final http.Response response;
    try {
      response = await _client.get(uri).timeout(const Duration(seconds: 15));
    } catch (_) {
      // Avoid bubbling transport exceptions that may stringify the token URL.
      throw StateError('Map service request failed. Check your connection.');
    }
    if (response.statusCode < 200 || response.statusCode >= 300) {
      // Never include the request URI: it contains the public access token.
      throw http.ClientException('Map service returned ${response.statusCode}');
    }
    if (response.bodyBytes.length > 2 * 1024 * 1024) {
      throw const FormatException('Map service response is too large');
    }
    final decoded = jsonDecode(response.body);
    if (decoded is! Map) throw const FormatException('Malformed map response');
    return decoded.cast<String, dynamic>();
  }


  static GeoPoint _pointFromCoordinates(Object? raw) {
    if (raw is! List || raw.length < 2 || raw[0] is! num || raw[1] is! num) {
      throw const FormatException('Malformed map coordinate');
    }
    final point = GeoPoint((raw[1] as num).toDouble(), (raw[0] as num).toDouble());
    if (!_validPoint(point)) throw const FormatException('Map coordinate out of bounds');
    return point;
  }

  static String _safeText(Object? raw, String fallback) {
    final value = raw is String ? raw : fallback;
    final normalized = value.replaceAll(RegExp(r'[\x00-\x1F\x7F]'), ' ').trim();
    return normalized.length > 160 ? normalized.substring(0, 160) : normalized;
  }

  static bool _validPoint(GeoPoint point) =>
      point.latitude.isFinite && point.longitude.isFinite && point.isInIndia;

  static double _finiteNumber(Object? value, String field) {
    if (value is! num || !value.toDouble().isFinite) {
      throw FormatException('Invalid $field');
    }
    return value.toDouble();
  }

  ManeuverType _maneuverType(Map<String, dynamic> maneuver) {
    final type = _safeText(maneuver['type'], ''),
        modifier = _safeText(maneuver['modifier'], '');
    if (type == 'arrive') return ManeuverType.arrive;
    if (type == 'depart') return ManeuverType.depart;
    if (type.contains('roundabout') || type.contains('rotary')) {
      return ManeuverType.roundabout;
    }
    if (type == 'fork') return ManeuverType.fork;
    if (type == 'merge') return ManeuverType.merge;
    if (modifier.contains('uturn')) return ManeuverType.uturn;
    if (modifier == 'left') return ManeuverType.left;
    if (modifier == 'right') return ManeuverType.right;
    if (modifier.contains('slight left')) return ManeuverType.slightLeft;
    if (modifier.contains('slight right')) return ManeuverType.slightRight;
    if (modifier.contains('sharp left')) return ManeuverType.sharpLeft;
    if (modifier.contains('sharp right')) return ManeuverType.sharpRight;
    return ManeuverType.straight;
  }
}
