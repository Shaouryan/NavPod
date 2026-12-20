import 'dart:math' as math;
import 'models.dart';

class GpsKalmanFilter {
  double? _latitude;
  double? _longitude;
  double _latitudeVariance = 0;
  double _longitudeVariance = 0;
  DateTime? _lastUpdate;

  GeoPoint filter(
    GeoPoint measurement, {
    required double accuracyMeters,
    DateTime? timestamp,
  }) {
    final now = timestamp ?? DateTime.now();
    final accuracy = accuracyMeters.isFinite
        ? accuracyMeters.clamp(3.0, 100.0).toDouble()
        : 25.0;
    final seconds = _lastUpdate == null
        ? 1.0
        : now.difference(_lastUpdate!).inMilliseconds.clamp(100, 10000) /
            1000.0;
    final latitudeMeasurementVariance =
        math.pow(accuracy / 111320, 2).toDouble();
    final longitudeMetersPerDegree =
        111320 * math.cos(radians(measurement.latitude)).abs().clamp(.1, 1.0);
    final longitudeMeasurementVariance =
        math.pow(accuracy / longitudeMetersPerDegree, 2).toDouble();
    final processVariance = math.pow(3.0 / 111320, 2).toDouble() * seconds;

    if (_latitude == null || _longitude == null) {
      _latitude = measurement.latitude;
      _longitude = measurement.longitude;
      _latitudeVariance = latitudeMeasurementVariance;
      _longitudeVariance = longitudeMeasurementVariance;
    } else {
      _latitudeVariance += processVariance;
      _longitudeVariance += processVariance;
      final latitudeGain =
          _latitudeVariance / (_latitudeVariance + latitudeMeasurementVariance);
      final longitudeGain = _longitudeVariance /
          (_longitudeVariance + longitudeMeasurementVariance);
      _latitude =
          _latitude! + latitudeGain * (measurement.latitude - _latitude!);
      _longitude =
          _longitude! + longitudeGain * (measurement.longitude - _longitude!);
      _latitudeVariance *= 1 - latitudeGain;
      _longitudeVariance *= 1 - longitudeGain;
    }
    _lastUpdate = now;
    return GeoPoint(_latitude!, _longitude!);
  }

  void reset() {
    _latitude = null;
    _longitude = null;
    _latitudeVariance = 0;
    _longitudeVariance = 0;
    _lastUpdate = null;
  }
}

const earthRadius = 6371000.0;
double radians(double value) => value * math.pi / 180;
double distanceMeters(GeoPoint a, GeoPoint b) {
  final dLat = radians(b.latitude - a.latitude),
      dLng = radians(b.longitude - a.longitude);
  final h = math.pow(math.sin(dLat / 2), 2) +
      math.cos(radians(a.latitude)) *
          math.cos(radians(b.latitude)) *
          math.pow(math.sin(dLng / 2), 2);
  return earthRadius * 2 * math.atan2(math.sqrt(h), math.sqrt(1 - h));
}

double bearingDegrees(GeoPoint a, GeoPoint b) {
  final lat1 = radians(a.latitude),
      lat2 = radians(b.latitude),
      dLng = radians(b.longitude - a.longitude);
  return (math.atan2(
                  math.sin(dLng) * math.cos(lat2),
                  math.cos(lat1) * math.sin(lat2) -
                      math.sin(lat1) * math.cos(lat2) * math.cos(dLng)) *
              180 /
              math.pi +
          360) %
      360;
}

List<double> cumulativeDistances(List<GeoPoint> points) {
  if (points.isEmpty) return const [0];
  final result = <double>[0];
  for (var i = 1; i < points.length; i++) {
    result.add(result.last + distanceMeters(points[i - 1], points[i]));
  }
  return result;
}

GeoPoint pointAlong(NavRoute route, double progress,
    [List<double>? distances]) {
  if (route.points.length < 2) return route.destination.point;
  final d = distances ?? cumulativeDistances(route.points);
  final target = progress.clamp(0, d.last).toDouble();
  var low = 1, high = d.length - 1;
  while (low < high) {
    final mid = (low + high) >> 1;
    if (d[mid] < target) {
      low = mid + 1;
    } else {
      high = mid;
    }
  }
  final a = route.points[low - 1], b = route.points[low];
  final fraction = (target - d[low - 1]) / math.max(1, d[low] - d[low - 1]);
  return GeoPoint(a.latitude + (b.latitude - a.latitude) * fraction,
      a.longitude + (b.longitude - a.longitude) * fraction);
}

class RouteProjection {
  const RouteProjection(this.distance, this.progress);
  final double distance;
  final double progress;
}

RouteProjection projectOnRoute(NavRoute route, GeoPoint point,
    [List<double>? distances]) {
  final d = distances ?? cumulativeDistances(route.points);
  var bestDistance = double.infinity, bestProgress = 0.0;
  for (var i = 1; i < route.points.length; i++) {
    final a = route.points[i - 1], b = route.points[i];
    final lat = radians((a.latitude + b.latitude + point.latitude) / 3);
    final bx = radians(b.longitude - a.longitude) * math.cos(lat) * earthRadius,
        by = radians(b.latitude - a.latitude) * earthRadius;
    final px = radians(point.longitude - a.longitude) *
            math.cos(lat) *
            earthRadius,
        py = radians(point.latitude - a.latitude) * earthRadius;
    final t = ((px * bx + py * by) / math.max(.0001, bx * bx + by * by))
        .clamp(0.0, 1.0)
        .toDouble();
    final projected = GeoPoint(a.latitude + (b.latitude - a.latitude) * t,
        a.longitude + (b.longitude - a.longitude) * t);
    final distance = distanceMeters(point, projected);
    if (distance < bestDistance) {
      bestDistance = distance;
      bestProgress = d[i - 1] + math.sqrt(bx * bx + by * by) * t;
    }
  }
  return RouteProjection(bestDistance, bestProgress);
}

String formatDistance(double meters, bool metric) {
  if (!metric) {
    final feet = meters * 3.28084;
    return feet < 1000
        ? '${(math.max(10, feet) / 10).round() * 10} ft'
        : '${(meters / 1609.344).toStringAsFixed(1)} mi';
  }
  if (meters < 1000) {
    return meters < 100
        ? '${(math.max(10, meters) / 10).round() * 10} m'
        : '${meters.round()} m';
  }
  return '${(meters / 1000).toStringAsFixed(1)} km';
}

// ---------------------------------------------------------------------------
// Route-ahead window (phone → device type-15 packet)
// ---------------------------------------------------------------------------

/// Look-ahead window in metres sent to the device (design doc: route view).
const kRouteWindowAheadMeters = 1000.0;

/// Lateral half-window in metres; points further left/right are clamped.
const kRouteWindowLateralMeters = 200.0;

/// Maximum points in one route packet (mirrors firmware MAX_ROUTE_POINTS).
const kRouteMaxPoints = 40;

/// Heading-up (ahead, left) metre pairs for the stretch of [route] ahead of
/// the device.
///
/// [origin] is the current position (ideally projected onto the route),
/// [progress] its distance along the route, [headingDeg] the device heading.
/// The first point is the (0, 0) anchor at the device; points further than
/// [aheadWindow] ahead are dropped, lateral offsets are clamped to
/// ±[lateralWindow], and at most [maxPoints] points are returned — sampled
/// evenly across the window so the whole visible stretch is represented.
List<(int, int)> routeAhead(
  NavRoute route,
  GeoPoint origin,
  double progress,
  double headingDeg, {
  List<double>? distances,
  double aheadWindow = kRouteWindowAheadMeters,
  double lateralWindow = kRouteWindowLateralMeters,
  int maxPoints = kRouteMaxPoints,
}) {
  final pts = route.points;
  if (pts.length < 2) return const [];
  final d = distances ?? cumulativeDistances(pts);
  final sinH = math.sin(radians(headingDeg));
  final cosH = math.cos(radians(headingDeg));
  final cosLat = math.cos(radians(origin.latitude));

  // Collect indices inside the look-ahead window (d is monotonic).
  final window = <int>[];
  final limit = progress + aheadWindow;
  for (var i = 0; i < pts.length && d[i] <= limit; i++) {
    if (d[i] >= progress - 5) window.add(i); // 5 m grace behind the position
  }
  if (window.isEmpty) return const [];

  // Even stride across the window, always keeping the last point.
  final budget = maxPoints - 1; // room after the (0, 0) anchor
  var stride = 1;
  if (window.length > budget) {
    stride = (window.length / budget).ceil();
  }
  final picked = <int>[];
  for (var j = 0; j < window.length; j += stride) {
    picked.add(window[j]);
  }
  // Ensure the far end of the window is always represented.
  if (picked.last != window.last && picked.length < budget) {
    picked.add(window.last);
  }

  final out = <(int, int)>[(0, 0)];
  for (final i in picked) {
    out.add(_aheadLeft(pts[i], origin, sinH, cosH, cosLat,
        lateralWindow: lateralWindow));
  }
  return out;
}

(int, int) _aheadLeft(GeoPoint p, GeoPoint origin, double sinH, double cosH,
    double cosLat,
    {required double lateralWindow}) {
  final north = radians(p.latitude - origin.latitude) * earthRadius;
  final east = radians(p.longitude - origin.longitude) * cosLat * earthRadius;
  final ahead = north * cosH + east * sinH;
  final left = east * cosH - north * sinH;
  final a = ahead.round().clamp(-0x8000, 0x7fff).toInt();
  final l = left
      .round()
      .clamp(-lateralWindow.round(), lateralWindow.round())
      .clamp(-0x8000, 0x7fff)
      .toInt();
  return (a, l);
}
