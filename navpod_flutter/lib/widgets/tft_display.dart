import 'dart:math' as math;
import 'dart:ui';
import 'package:material_ui/material_ui.dart';
import '../core/geo.dart';
import '../core/models.dart';

class TftDisplay extends StatefulWidget {
  const TftDisplay({super.key, required this.snapshot, required this.metric});
  final NavigationSnapshot snapshot;
  final bool metric;
  @override
  State<TftDisplay> createState() => _TftDisplayState();
}

class _TftDisplayState extends State<TftDisplay>
    with SingleTickerProviderStateMixin {
  late final AnimationController _controller = AnimationController(
    vsync: this,
    duration: const Duration(seconds: 1),
  )..repeat();
  late List<double> _distances;
  double _fromProgress = 0,
      _targetProgress = 0,
      _fromHeading = 0,
      _targetHeading = 0;
  DateTime _progressChanged = DateTime.now(), _headingChanged = DateTime.now();
  @override
  void initState() {
    super.initState();
    _distances = cumulativeDistances(widget.snapshot.route?.points ?? const []);
    _targetProgress = widget.snapshot.progressMeters;
    _targetHeading = widget.snapshot.heading;
  }

  @override
  void didUpdateWidget(covariant TftDisplay oldWidget) {
    super.didUpdateWidget(oldWidget);
    if (oldWidget.snapshot.route?.id != widget.snapshot.route?.id) {
      _distances =
          cumulativeDistances(widget.snapshot.route?.points ?? const []);
    }
    if (oldWidget.snapshot.progressMeters != widget.snapshot.progressMeters) {
      _fromProgress = _progress();
      _targetProgress = widget.snapshot.progressMeters;
      _progressChanged = DateTime.now();
    }
    if (oldWidget.snapshot.heading != widget.snapshot.heading) {
      _fromHeading = _heading();
      _targetHeading = widget.snapshot.heading;
      _headingChanged = DateTime.now();
    }
  }

  double _progress() {
    final t = (DateTime.now().difference(_progressChanged).inMilliseconds / 100)
        .clamp(0.0, 1.0)
        .toDouble();
    return lerpDouble(
        _fromProgress, _targetProgress, Curves.easeInOut.transform(t))!;
  }

  double _heading() {
    final t = (DateTime.now().difference(_headingChanged).inMilliseconds / 180)
        .clamp(0.0, 1.0)
        .toDouble();
    final delta = ((_targetHeading - _fromHeading + 540) % 360) - 180;
    return (_fromHeading + delta * Curves.easeInOut.transform(t) + 360) % 360;
  }

  @override
  void dispose() {
    _controller.dispose();
    super.dispose();
  }

  @override
  Widget build(BuildContext context) => AspectRatio(
      aspectRatio: 4 / 5,
      child: RepaintBoundary(
          child: CustomPaint(
              painter: _TftPainter(widget.snapshot, widget.metric, _distances,
                  _progress, _heading, _controller),
              size: Size.infinite)));
}

class _TftPainter extends CustomPainter {
  _TftPainter(this.snapshot, this.metric, this.distances, this.progress,
      this.heading, Listenable listenable)
      : super(repaint: listenable);
  final NavigationSnapshot snapshot;
  final bool metric;
  final List<double> distances;
  final double Function() progress;
  final double Function() heading;
  static const riderY = 91.0;
  static const trailColors = [
    Color(0xffc8c8c8),
    Color(0xff999999),
    Color(0xff707070),
    Color(0xff4a4a4a),
    Color(0xff292929),
    Color(0xff151515),
    Color(0xff070707),
    Color(0xff000000)
  ];
  static const trailOpacity = [.78, .65, .52, .4, .29, .18, .09, 0.0];

  @override
  void paint(Canvas canvas, Size size) {
    canvas.drawRect(
        Offset.zero & size, Paint()..color = const Color(0xff222222));
    canvas.save();
    canvas.scale(size.width / 128, size.height / 160);
    final route = snapshot.route;
    if (route != null && route.points.length > 1) {
      final currentProgress = progress(), viewHeading = heading();
      final center = pointAlong(route, currentProgress, distances);
      final perspective =
          (.0085 + snapshot.distanceToTurn.clamp(0, 500) / 50000)
              .clamp(.0085, .0185)
              .toDouble();
      final headingRadians = radians(viewHeading),
          cos = math.cos(headingRadians),
          sin = math.sin(headingRadians),
          latitude = radians(center.latitude);
      Offset project(double at) {
        final point = pointAlong(route, at, distances);
        final east = (point.longitude - center.longitude) *
                111320 *
                math.cos(latitude),
            north = (point.latitude - center.latitude) * 110540;
        final lateral = east * cos - north * sin,
            forward = east * sin + north * cos;
        final depth =
            forward >= 0 ? 1 + forward * perspective : 1 - forward * .0035;
        final scale = .94 / math.max(.45, depth);
        return Offset(64 + lateral * scale, riderY - forward * scale);
      }

      Path pathFor(List<Offset> points) {
        final path = Path()..moveTo(points.first.dx, points.first.dy);
        for (var i = 1; i < points.length - 1; i++) {
          final next = points[i + 1];
          path.quadraticBezierTo(points[i].dx, points[i].dy,
              (points[i].dx + next.dx) / 2, (points[i].dy + next.dy) / 2);
        }
        return path;
      }

      for (var band = 7; band >= 0; band--) {
        final near = math.max(0.0, currentProgress - band * 14),
            far = math.max(0.0, currentProgress - (band + 1) * 14);
        final points =
            List.generate(5, (i) => project(far + (near - far) * i / 4));
        canvas.drawPath(
            pathFor(points),
            Paint()
              ..style = PaintingStyle.stroke
              ..strokeWidth = 1.45
              ..strokeCap = StrokeCap.round
              ..color = trailColors[band].withValues(alpha: trailOpacity[band])
              ..maskFilter =
                  MaskFilter.blur(BlurStyle.normal, .12 + band * .22));
      }
      final ahead = [
        const Offset(64, riderY),
        ...List.generate(
            38,
            (i) => project(currentProgress +
                (math.min(distances.last, currentProgress + 520) -
                        currentProgress) *
                    (i + 1) /
                    38))
      ];
      canvas.drawPath(
          pathFor(ahead),
          Paint()
            ..style = PaintingStyle.stroke
            ..strokeWidth = 1.45
            ..strokeCap = StrokeCap.round
            ..strokeJoin = StrokeJoin.round
            ..color = Colors.white);
      final rider = Path()
        ..moveTo(64, riderY - 5)
        ..lineTo(60.2, riderY + 4.5)
        ..lineTo(67.8, riderY + 4.5)
        ..close();
      canvas.drawPath(rider, Paint()..color = const Color(0xff00d8ff));
      if (snapshot.distanceToTurn <= 600) {
        _drawManeuver(canvas, snapshot.direction);
      }
      _drawDistance(canvas, formatDistance(snapshot.distanceToTurn, metric));
    }
    if (snapshot.arrived) {
      canvas.drawRect(const Rect.fromLTWH(0, 0, 128, 160),
          Paint()..color = const Color(0xff222222));
      _text(canvas, '✓  Arrived', const Offset(35, 75), 12, FontWeight.w500);
    }
    canvas.restore();
  }

  void _drawDistance(Canvas canvas, String distance) {
    final parts = distance.split(' ');
    final number = TextPainter(
        text: TextSpan(
            text: parts.first,
            style: TextStyle(
                color: Colors.white,
                fontSize: parts.first.length > 4 ? 11.5 : 13,
                fontWeight: FontWeight.w600,
                fontFamily: 'Inter')),
        textDirection: TextDirection.ltr)
      ..layout();
    number.paint(canvas, const Offset(43, 127));
    _text(canvas, parts.length > 1 ? parts[1] : '',
        Offset(45 + number.width, 132), 8, FontWeight.w500);
  }

  void _text(
      Canvas canvas, String value, Offset at, double size, FontWeight weight) {
    final painter = TextPainter(
        text: TextSpan(
            text: value,
            style: TextStyle(
                color: Colors.white,
                fontSize: size,
                fontWeight: weight,
                fontFamily: 'Inter')),
        textDirection: TextDirection.ltr)
      ..layout();
    painter.paint(canvas, at);
  }

  void _drawManeuver(Canvas canvas, ManeuverType type) {
    final paint = Paint()
      ..style = PaintingStyle.stroke
      ..strokeWidth = 1.35
      ..strokeCap = StrokeCap.round
      ..strokeJoin = StrokeJoin.round
      ..color = Colors.white;
    final path = Path();
    switch (type) {
      case ManeuverType.left:
      case ManeuverType.sharpLeft:
        path
          ..moveTo(28, 143)
          ..lineTo(20, 143)
          ..quadraticBezierTo(16, 143, 16, 139)
          ..lineTo(16, 130)
          ..moveTo(16, 130)
          ..lineTo(13.5, 134)
          ..moveTo(16, 130)
          ..lineTo(18.5, 134);
      case ManeuverType.right:
      case ManeuverType.sharpRight:
        path
          ..moveTo(16, 143)
          ..lineTo(24, 143)
          ..quadraticBezierTo(28, 143, 28, 139)
          ..lineTo(28, 130)
          ..moveTo(28, 130)
          ..lineTo(25.5, 134)
          ..moveTo(28, 130)
          ..lineTo(30.5, 134);
      case ManeuverType.slightLeft:
        path
          ..moveTo(28, 143)
          ..lineTo(22, 143)
          ..quadraticBezierTo(17, 143, 18, 137)
          ..lineTo(20, 129)
          ..moveTo(20, 129)
          ..lineTo(17, 132)
          ..moveTo(20, 129)
          ..lineTo(21, 133);
      case ManeuverType.slightRight:
        path
          ..moveTo(16, 143)
          ..lineTo(22, 143)
          ..quadraticBezierTo(27, 143, 26, 137)
          ..lineTo(24, 129)
          ..moveTo(24, 129)
          ..lineTo(21, 132)
          ..moveTo(24, 129)
          ..lineTo(27, 132);
      case ManeuverType.uturn:
        path
          ..moveTo(27, 143)
          ..lineTo(27, 134)
          ..quadraticBezierTo(27, 128, 22, 128)
          ..quadraticBezierTo(17, 128, 17, 134)
          ..lineTo(17, 138)
          ..moveTo(17, 138)
          ..lineTo(14.5, 135)
          ..moveTo(17, 138)
          ..lineTo(19.5, 135);
      case ManeuverType.roundabout:
        path
          ..addOval(Rect.fromCircle(center: const Offset(22, 134), radius: 5.5))
          ..moveTo(22, 143)
          ..lineTo(22, 139)
          ..moveTo(22, 128.5)
          ..lineTo(19.5, 130.5)
          ..moveTo(22, 128.5)
          ..lineTo(24, 131);
      case ManeuverType.merge:
      case ManeuverType.fork:
        path
          ..moveTo(16, 143)
          ..lineTo(16, 136)
          ..quadraticBezierTo(16, 133, 22, 133)
          ..moveTo(28, 143)
          ..lineTo(28, 136)
          ..quadraticBezierTo(28, 133, 22, 133)
          ..moveTo(22, 140)
          ..lineTo(22, 128)
          ..moveTo(22, 128)
          ..lineTo(19.5, 131)
          ..moveTo(22, 128)
          ..lineTo(24.5, 131);
      case ManeuverType.arrive:
        path
          ..addOval(Rect.fromCircle(center: const Offset(22, 135), radius: 5))
          ..moveTo(22, 143)
          ..lineTo(22, 140);
      default:
        path
          ..moveTo(22, 143)
          ..lineTo(22, 129)
          ..moveTo(22, 129)
          ..lineTo(18.5, 133)
          ..moveTo(22, 129)
          ..lineTo(25.5, 133);
    }
    canvas.drawPath(path, paint);
  }

  @override
  bool shouldRepaint(covariant _TftPainter oldDelegate) => true;
}
