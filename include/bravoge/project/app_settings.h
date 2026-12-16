#pragma once

#include <QColor>
#include <QString>
#include <QStringList>

namespace bravoge {

/// User preferences stored in QSettings (organisation "Moron Bytes",
/// application "BravoGE"). Kept in the core library so both the dialogs and
/// the headless command line see the same values.
struct AppSettings {
    QString runtimePath;       // extra bravo.exe chosen by the user (may be empty)
    int uiScalePercent = 100;  // 100, 125 or 150
    bool colourBlindSafe = false;

    static bool isValidScale(int percent);
};

AppSettings loadAppSettings();
void saveAppSettings(const AppSettings &settings);

/// QT_SCALE_FACTOR value for a UI scale ("1", "1.25", "1.5").
QString scaleFactorEnvironment(int percent);

/// The colours the theme uses. The default palette is the brand palette;
/// the colour-blind-safe palette replaces the red/green state colours with
/// blue/orange/yellow hues (Okabe-Ito inspired) that stay distinguishable
/// with deuteranopia, protanopia and tritanopia.
struct ColourPalette {
    QColor bg;
    QColor panel;
    QColor raised;
    QColor text;
    QColor muted;
    QColor warm;
    QColor lime;
    QColor pink;
    QColor success;
    QColor error;
};

ColourPalette colourPalette(bool colourBlindSafe);

/// WCAG 2.1 contrast ratio between two opaque colours (1.0 .. 21.0).
double contrastRatio(const QColor &a, const QColor &b);

/// Human-readable contrast report: one line per colour role against the
/// background and panel surfaces, ending with PASS/FAIL at 4.5:1.
QString contrastReport(bool colourBlindSafe);

/// True when every text/state colour reaches at least 4.5:1 on both the
/// background and the panel surface. `details` receives the failing lines.
bool contrastReportPasses(bool colourBlindSafe, QString *details = nullptr);

} // namespace bravoge
