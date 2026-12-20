import 'dart:async';
import 'package:material_ui/material_ui.dart';

/// One-shot, ~1.3 second branded intro shown over the already-built app.
/// It traces the logo's raster-derived outer contour and briefly lights the map lines.
class NavPodLaunchSplash extends StatefulWidget {
  const NavPodLaunchSplash({super.key, required this.child});
  final Widget child;

  @override
  State<NavPodLaunchSplash> createState() => _NavPodLaunchSplashState();
}

class _NavPodLaunchSplashState extends State<NavPodLaunchSplash>
    with SingleTickerProviderStateMixin {
  late final AnimationController _controller = AnimationController(
    vsync: this,
    duration: const Duration(milliseconds: 1080),
  )..forward();
  bool _visible = true;
  Timer? _dismissTimer;

  @override
  void initState() {
    super.initState();
    _dismissTimer = Timer(const Duration(milliseconds: 1320), () {
      if (mounted) setState(() => _visible = false);
    });
  }

  @override
  void dispose() {
    _dismissTimer?.cancel();
    _controller.dispose();
    super.dispose();
  }

  @override
  Widget build(BuildContext context) => Stack(
        fit: StackFit.expand,
        children: [
          widget.child,
          if (_visible)
            Positioned.fill(
              child: Material(
                color: const Color(0xFF050606),
                child: Center(
                  child: LayoutBuilder(builder: (context, constraints) {
                    final side = (constraints.maxWidth * .64)
                        .clamp(220.0, 360.0)
                        .toDouble();
                    return SizedBox.square(
                      dimension: side,
                      child: AnimatedBuilder(
                        animation: _controller,
                        builder: (context, _) => Stack(
                          fit: StackFit.expand,
                          children: [
                            Image.asset(
                              'assets/brand/navpod-app-icon-1024.png',
                              fit: BoxFit.contain,
                              filterQuality: FilterQuality.high,
                            ),
                            CustomPaint(
                              painter: _LogoTracePainter(_controller.value),
                            ),
                          ],
                        ),
                      ),
                    );
                  }),
                ),
              ),
            ),
        ],
      );
}

class _LogoTracePainter extends CustomPainter {
  _LogoTracePainter(this.progress);
  final double progress;

  // Outer contour detected from the cream mark in navpod-app-icon-1024.png.
  static const List<Offset> _outline = [
    Offset(608.0, 674.0),
    Offset(613.0, 665.0),
    Offset(618.0, 659.0),
    Offset(627.0, 644.0),
    Offset(631.0, 640.0),
    Offset(634.0, 634.0),
    Offset(641.0, 625.0),
    Offset(642.0, 622.0),
    Offset(649.0, 613.0),
    Offset(654.0, 604.0),
    Offset(656.0, 603.0),
    Offset(666.0, 586.0),
    Offset(672.0, 579.0),
    Offset(673.0, 576.0),
    Offset(694.0, 545.0),
    Offset(697.0, 542.0),
    Offset(698.0, 539.0),
    Offset(705.0, 530.0),
    Offset(712.0, 518.0),
    Offset(715.0, 515.0),
    Offset(716.0, 512.0),
    Offset(722.0, 505.0),
    Offset(728.0, 495.0),
    Offset(737.0, 476.0),
    Offset(737.0, 473.0),
    Offset(739.0, 469.0),
    Offset(740.0, 461.0),
    Offset(741.0, 460.0),
    Offset(741.0, 453.0),
    Offset(742.0, 452.0),
    Offset(742.0, 429.0),
    Offset(741.0, 428.0),
    Offset(740.0, 418.0),
    Offset(736.0, 404.0),
    Offset(733.0, 399.0),
    Offset(732.0, 395.0),
    Offset(721.0, 377.0),
    Offset(704.0, 359.0),
    Offset(690.0, 349.0),
    Offset(675.0, 341.0),
    Offset(652.0, 334.0),
    Offset(626.0, 332.0),
    Offset(625.0, 333.0),
    Offset(615.0, 333.0),
    Offset(614.0, 334.0),
    Offset(601.0, 336.0),
    Offset(598.0, 338.0),
    Offset(595.0, 338.0),
    Offset(589.0, 341.0),
    Offset(587.0, 341.0),
    Offset(571.0, 349.0),
    Offset(560.0, 357.0),
    Offset(550.0, 366.0),
    Offset(537.0, 382.0),
    Offset(531.0, 392.0),
    Offset(531.0, 394.0),
    Offset(524.0, 409.0),
    Offset(523.0, 416.0),
    Offset(521.0, 420.0),
    Offset(520.0, 435.0),
    Offset(519.0, 436.0),
    Offset(519.0, 453.0),
    Offset(520.0, 454.0),
    Offset(520.0, 458.0),
    Offset(524.0, 467.0),
    Offset(527.0, 471.0),
    Offset(563.0, 502.0),
    Offset(564.0, 501.0),
    Offset(564.0, 440.0),
    Offset(565.0, 439.0),
    Offset(566.0, 430.0),
    Offset(569.0, 421.0),
    Offset(578.0, 406.0),
    Offset(585.0, 398.0),
    Offset(594.0, 391.0),
    Offset(603.0, 386.0),
    Offset(618.0, 381.0),
    Offset(635.0, 380.0),
    Offset(636.0, 381.0),
    Offset(648.0, 382.0),
    Offset(654.0, 385.0),
    Offset(659.0, 386.0),
    Offset(673.0, 395.0),
    Offset(686.0, 409.0),
    Offset(692.0, 420.0),
    Offset(696.0, 434.0),
    Offset(697.0, 447.0),
    Offset(696.0, 448.0),
    Offset(696.0, 456.0),
    Offset(695.0, 457.0),
    Offset(694.0, 464.0),
    Offset(689.0, 476.0),
    Offset(674.0, 497.0),
    Offset(669.0, 502.0),
    Offset(667.0, 506.0),
    Offset(642.0, 537.0),
    Offset(636.0, 546.0),
    Offset(631.0, 551.0),
    Offset(613.0, 575.0),
    Offset(608.0, 579.0),
    Offset(603.0, 577.0),
    Offset(596.0, 571.0),
    Offset(595.0, 569.0),
    Offset(587.0, 563.0),
    Offset(544.0, 524.0),
    Offset(537.0, 519.0),
    Offset(536.0, 517.0),
    Offset(526.0, 508.0),
    Offset(519.0, 503.0),
    Offset(459.0, 449.0),
    Offset(390.0, 391.0),
    Offset(384.0, 387.0),
    Offset(372.0, 383.0),
    Offset(361.0, 383.0),
    Offset(360.0, 384.0),
    Offset(357.0, 384.0),
    Offset(351.0, 387.0),
    Offset(349.0, 387.0),
    Offset(343.0, 391.0),
    Offset(331.0, 404.0),
    Offset(331.0, 406.0),
    Offset(327.0, 413.0),
    Offset(326.0, 421.0),
    Offset(325.0, 422.0),
    Offset(325.0, 650.0),
    Offset(327.0, 653.0),
    Offset(332.0, 652.0),
    Offset(350.0, 636.0),
    Offset(352.0, 636.0),
    Offset(358.0, 630.0),
    Offset(379.0, 614.0),
    Offset(382.0, 610.0),
    Offset(385.0, 608.0),
    Offset(389.0, 602.0),
    Offset(394.0, 589.0),
    Offset(394.0, 502.0),
    Offset(398.0, 497.0),
    Offset(404.0, 497.0),
    Offset(420.0, 509.0),
    Offset(439.0, 526.0),
    Offset(440.0, 528.0),
    Offset(446.0, 532.0),
    Offset(487.0, 569.0),
    Offset(512.0, 590.0),
    Offset(513.0, 592.0),
    Offset(528.0, 604.0),
    Offset(538.0, 614.0),
    Offset(546.0, 620.0),
    Offset(568.0, 641.0),
    Offset(600.0, 669.0),
    Offset(602.0, 672.0)
  ];

  Path _polyline(List<Offset> points, {bool close = false}) {
    final path = Path()..moveTo(points.first.dx, points.first.dy);
    for (final point in points.skip(1)) {
      path.lineTo(point.dx, point.dy);
    }
    if (close) path.close();
    return path;
  }

  static final List<Path> _topoLines = [
    Path()..moveTo(390,150)..cubicTo(350,205,260,224,134,326),
    Path()..moveTo(552,150)..cubicTo(536,223,486,246,363,270)..cubicTo(235,295,212,347,187,475)..cubicTo(177,514,159,527,134,533),
    Path()..moveTo(665,150)..cubicTo(623,220,594,262,511,285)..cubicTo(421,311,328,299,273,359)..cubicTo(230,406,242,526,194,576)..cubicTo(178,592,157,605,134,614),
    Path()..moveTo(837,196)..cubicTo(756,199,722,221,725,275)..cubicTo(728,324,788,347,813,386)..cubicTo(845,435,825,478,779,516)..cubicTo(739,548,704,570,692,626)..cubicTo(678,695,658,817,613,818)..cubicTo(557,819,536,782,474,754)..cubicTo(352,699,235,650,134,671),
    Path()..moveTo(891,474)..cubicTo(841,520,781,567,752,625)..cubicTo(718,691,729,766,700,863),
    Path()..moveTo(891,584)..cubicTo(810,613,787,647,768,697)..cubicTo(746,756,776,800,798,858),
  ];

  @override
  void paint(Canvas canvas, Size size) {
    final scale = size.width / 1024.0;
    canvas.save();
    canvas.scale(scale);

    final contour = _polyline(_outline, close: true);
    final metric = contour.computeMetrics().first;
    final eased = Curves.easeInOutCubic.transform(
      progress.clamp(0.0, 1.0).toDouble(),
    );
    final traced = metric.extractPath(0, metric.length * eased);
    final glow = Paint()
      ..style = PaintingStyle.stroke
      ..strokeWidth = 3.4
      ..strokeCap = StrokeCap.round
      ..strokeJoin = StrokeJoin.round
      ..color = const Color(0xFFE9FAFF)
      ..maskFilter = const MaskFilter.blur(BlurStyle.normal, 3.2);
    canvas.drawPath(traced, glow);
    final core = Paint()
      ..style = PaintingStyle.stroke
      ..strokeWidth = 1.55
      ..strokeCap = StrokeCap.round
      ..strokeJoin = StrokeJoin.round
      ..color = const Color(0xFFF8FFFF);
    canvas.drawPath(traced, core);

    // A quick, restrained flash on the backdrop's existing contour lines at finish.
    final flash = (1 - ((progress - .88).abs() / .09))
        .clamp(0.0, 1.0)
        .toDouble();
    if (flash > 0) {
      final linePaint = Paint()
        ..style = PaintingStyle.stroke
        ..strokeWidth = 3.0
        ..strokeCap = StrokeCap.round
        ..color = Color.fromRGBO(226, 247, 255, flash * .92)
        ..maskFilter = const MaskFilter.blur(BlurStyle.normal, 4.5);
      for (final line in _topoLines) {
        canvas.drawPath(line, linePaint);
      }
    }
    canvas.restore();
  }

  @override
  bool shouldRepaint(covariant _LogoTracePainter oldDelegate) =>
      oldDelegate.progress != progress;
}
