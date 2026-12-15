import 'package:material_ui/material_ui.dart';

abstract final class NavPodColors {
  static const background = Color(0xff050606);
  static const surface = Color(0xff121414);
  static const surfaceTint = Color(0xff1a1d1b);
  static const primary = Color(0xffc8ff00);
  static const accent = primary;
  static const text = Color(0xfff5f3ef);
  static const muted = Color(0xffa09f9b);
  static const border = Color(0xff2d302e);
  static const deviceSurface = Color(0xfff5f3ef);
  static const deviceText = Color(0xff050606);
  static const deviceMuted = Color(0xff555853);
  static const deviceBorder = Color(0xffd6d3cc);
  static const deviceIconSurface = Color(0xffe8e6e1);

  // Brighter semantic tones remain legible on carbon; the deeper equivalents
  // are reserved for the ivory device card on Home.
  static const connected = Color(0xff4bd17d);
  static const attention = Color(0xffffc247);
  static const error = Color(0xffff625c);
  static const connectedOnLight = Color(0xff176637);
  static const attentionOnLight = Color(0xff805000);
  static const errorOnLight = Color(0xffa51d18);
}

abstract final class NavPodTheme {
  static ThemeData get dark {
    final scheme = ColorScheme.fromSeed(
      seedColor: NavPodColors.primary,
      brightness: Brightness.dark,
    ).copyWith(
      primary: NavPodColors.primary,
      onPrimary: NavPodColors.background,
      primaryContainer: NavPodColors.surfaceTint,
      onPrimaryContainer: NavPodColors.text,
      secondary: NavPodColors.primary,
      onSecondary: NavPodColors.background,
      secondaryContainer: NavPodColors.surfaceTint,
      onSecondaryContainer: NavPodColors.text,
      tertiary: NavPodColors.primary,
      onTertiary: NavPodColors.background,
      tertiaryContainer: NavPodColors.surfaceTint,
      onTertiaryContainer: NavPodColors.text,
      surface: NavPodColors.surface,
      surfaceTint: Colors.transparent,
      surfaceDim: NavPodColors.background,
      surfaceBright: NavPodColors.surfaceTint,
      surfaceContainerLowest: NavPodColors.background,
      surfaceContainerLow: NavPodColors.surface,
      surfaceContainer: NavPodColors.surface,
      surfaceContainerHigh: NavPodColors.surfaceTint,
      surfaceContainerHighest: NavPodColors.surfaceTint,
      onSurface: NavPodColors.text,
      onSurfaceVariant: NavPodColors.muted,
      outline: NavPodColors.border,
      outlineVariant: NavPodColors.border,
      error: NavPodColors.error,
      onError: NavPodColors.background,
      errorContainer: const Color(0xff3c1716),
      onErrorContainer: NavPodColors.text,
    );
    final base = ThemeData(useMaterial3: true, colorScheme: scheme);
    final outline = OutlineInputBorder(
      borderRadius: BorderRadius.circular(14),
      borderSide: const BorderSide(color: NavPodColors.border),
    );

    return base.copyWith(
      brightness: Brightness.dark,
      scaffoldBackgroundColor: NavPodColors.background,
      textTheme: base.textTheme.apply(
        bodyColor: NavPodColors.text,
        displayColor: NavPodColors.text,
      ),
      appBarTheme: const AppBarTheme(
        backgroundColor: NavPodColors.background,
        foregroundColor: NavPodColors.text,
        surfaceTintColor: Colors.transparent,
        elevation: 0,
        centerTitle: false,
      ),
      cardTheme: CardThemeData(
        color: NavPodColors.surface,
        surfaceTintColor: Colors.transparent,
        shadowColor: Colors.black.withValues(alpha: .28),
        elevation: 1,
        margin: EdgeInsets.zero,
        shape: RoundedRectangleBorder(
          side: const BorderSide(color: NavPodColors.border),
          borderRadius: BorderRadius.circular(18),
        ),
      ),
      dialogTheme: DialogThemeData(
        backgroundColor: NavPodColors.surface,
        surfaceTintColor: Colors.transparent,
        elevation: 5,
        shadowColor: Colors.black.withValues(alpha: .5),
        shape: RoundedRectangleBorder(
          side: const BorderSide(color: NavPodColors.border),
          borderRadius: BorderRadius.circular(22),
        ),
        titleTextStyle: const TextStyle(
          color: NavPodColors.text,
          fontSize: 20,
          fontWeight: FontWeight.w700,
        ),
        contentTextStyle: const TextStyle(color: NavPodColors.text),
      ),
      inputDecorationTheme: InputDecorationTheme(
        filled: true,
        fillColor: NavPodColors.surface,
        hintStyle: const TextStyle(color: NavPodColors.muted),
        labelStyle: const TextStyle(color: NavPodColors.muted),
        floatingLabelStyle: const TextStyle(color: NavPodColors.text),
        prefixIconColor: NavPodColors.muted,
        suffixIconColor: NavPodColors.muted,
        enabledBorder: outline,
        border: outline,
        focusedBorder: outline.copyWith(
          borderSide: const BorderSide(color: NavPodColors.primary, width: 1.7),
        ),
        errorBorder: outline.copyWith(
          borderSide: const BorderSide(color: NavPodColors.error),
        ),
        focusedErrorBorder: outline.copyWith(
          borderSide: const BorderSide(color: NavPodColors.error, width: 1.7),
        ),
      ),
      navigationBarTheme: NavigationBarThemeData(
        backgroundColor: NavPodColors.background,
        surfaceTintColor: Colors.transparent,
        elevation: 0,
        indicatorColor: NavPodColors.primary,
        iconTheme: WidgetStateProperty.resolveWith((states) => IconThemeData(
              color: states.contains(WidgetState.selected)
                  ? NavPodColors.background
                  : NavPodColors.muted,
            )),
        labelTextStyle: WidgetStateProperty.resolveWith((states) => TextStyle(
              color: states.contains(WidgetState.selected)
                  ? NavPodColors.text
                  : NavPodColors.muted,
              fontSize: 12,
              fontWeight: states.contains(WidgetState.selected)
                  ? FontWeight.w700
                  : FontWeight.w500,
            )),
      ),
      filledButtonTheme: FilledButtonThemeData(
        style: FilledButton.styleFrom(
          backgroundColor: NavPodColors.surfaceTint,
          foregroundColor: NavPodColors.text,
          disabledBackgroundColor: NavPodColors.surface,
          disabledForegroundColor: NavPodColors.muted,
          shape: RoundedRectangleBorder(borderRadius: BorderRadius.circular(15)),
          minimumSize: const Size(48, 48),
        ),
      ),
      elevatedButtonTheme: ElevatedButtonThemeData(
        style: ElevatedButton.styleFrom(
          backgroundColor: NavPodColors.surfaceTint,
          foregroundColor: NavPodColors.text,
          elevation: 1,
          shape: RoundedRectangleBorder(borderRadius: BorderRadius.circular(15)),
          minimumSize: const Size(48, 48),
        ),
      ),
      outlinedButtonTheme: OutlinedButtonThemeData(
        style: OutlinedButton.styleFrom(
          foregroundColor: NavPodColors.text,
          side: const BorderSide(color: NavPodColors.border),
          shape: RoundedRectangleBorder(borderRadius: BorderRadius.circular(14)),
          minimumSize: const Size(48, 48),
        ),
      ),
      textButtonTheme: TextButtonThemeData(
        style: TextButton.styleFrom(
          foregroundColor: NavPodColors.text,
          minimumSize: const Size(48, 48),
          shape: RoundedRectangleBorder(borderRadius: BorderRadius.circular(12)),
        ),
      ),
      floatingActionButtonTheme: const FloatingActionButtonThemeData(
        backgroundColor: NavPodColors.surfaceTint,
        foregroundColor: NavPodColors.text,
      ),
      bottomSheetTheme: const BottomSheetThemeData(
        backgroundColor: NavPodColors.surface,
        surfaceTintColor: Colors.transparent,
        modalBackgroundColor: NavPodColors.surface,
        showDragHandle: true,
      ),
      snackBarTheme: const SnackBarThemeData(
        backgroundColor: NavPodColors.surfaceTint,
        contentTextStyle: TextStyle(color: NavPodColors.text),
        actionTextColor: NavPodColors.primary,
        behavior: SnackBarBehavior.floating,
      ),
      popupMenuTheme: const PopupMenuThemeData(
        color: NavPodColors.surface,
        surfaceTintColor: Colors.transparent,
        textStyle: TextStyle(color: NavPodColors.text),
      ),
      iconButtonTheme: IconButtonThemeData(
        style: IconButton.styleFrom(foregroundColor: NavPodColors.text),
      ),
      listTileTheme: const ListTileThemeData(
        iconColor: NavPodColors.text,
        textColor: NavPodColors.text,
        subtitleTextStyle: TextStyle(color: NavPodColors.muted),
      ),
      chipTheme: ChipThemeData(
        backgroundColor: NavPodColors.surface,
        selectedColor: NavPodColors.primary,
        disabledColor: NavPodColors.surfaceTint,
        labelStyle: const TextStyle(color: NavPodColors.text),
        secondaryLabelStyle: const TextStyle(color: NavPodColors.text),
        side: const BorderSide(color: NavPodColors.border),
        shape: RoundedRectangleBorder(borderRadius: BorderRadius.circular(12)),
      ),
      checkboxTheme: CheckboxThemeData(
        fillColor: WidgetStateProperty.resolveWith((states) =>
            states.contains(WidgetState.selected)
                ? NavPodColors.primary
                : NavPodColors.surface),
        checkColor: const WidgetStatePropertyAll(NavPodColors.background),
        side: const BorderSide(color: NavPodColors.muted),
        shape: RoundedRectangleBorder(borderRadius: BorderRadius.circular(5)),
      ),
      radioTheme: RadioThemeData(
        fillColor: WidgetStateProperty.resolveWith((states) =>
            states.contains(WidgetState.selected)
                ? NavPodColors.primary
                : NavPodColors.muted),
      ),
      switchTheme: SwitchThemeData(
        thumbColor: WidgetStateProperty.resolveWith((states) =>
            states.contains(WidgetState.selected)
                ? NavPodColors.background
                : NavPodColors.text),
        trackColor: WidgetStateProperty.resolveWith((states) =>
            states.contains(WidgetState.selected)
                ? NavPodColors.primary
                : NavPodColors.surfaceTint),
      ),
      sliderTheme: const SliderThemeData(
        activeTrackColor: NavPodColors.primary,
        inactiveTrackColor: NavPodColors.border,
        thumbColor: NavPodColors.text,
        overlayColor: Color(0x33c8ff00),
      ),
      progressIndicatorTheme: const ProgressIndicatorThemeData(
        color: NavPodColors.primary,
        linearTrackColor: NavPodColors.border,
        circularTrackColor: NavPodColors.border,
      ),
      dividerTheme: const DividerThemeData(color: NavPodColors.border),
      textSelectionTheme: const TextSelectionThemeData(
        cursorColor: NavPodColors.primary,
        selectionColor: Color(0x66c8ff00),
        selectionHandleColor: NavPodColors.primary,
      ),
      tooltipTheme: const TooltipThemeData(
        decoration: BoxDecoration(
          color: NavPodColors.surfaceTint,
          borderRadius: BorderRadius.all(Radius.circular(8)),
        ),
        textStyle: TextStyle(color: NavPodColors.text),
      ),
    );
  }
}
