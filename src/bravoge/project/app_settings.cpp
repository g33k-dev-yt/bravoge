#include "bravoge/project/app_settings.h"

#include <QSettings>
#include <QtMath>

#include <utility>

namespace bravoge {

bool AppSettings::isValidScale(int percent) {
    return percent == 100 || percent == 125 || percent == 150;
}

AppSettings loadAppSettings() {
    QSettings s;
    AppSettings out;
    out.runtimePath = s.value(QStringLiteral("runtime/path")).toString().trimmed();
    const int scale = s.value(QStringLiteral("ui/scale"), 100).toInt();
    out.uiScalePercent = AppSettings::isValidScale(scale) ? scale : 100;
    out.colourBlindSafe = s.value(QStringLiteral("ui/colourBlindSafe"), false).toBool();
    return out;
}

void saveAppSettings(const AppSettings &settings) {
    QSettings s;
    s.setValue(QStringLiteral("runtime/path"), settings.runtimePath.trimmed());
    s.setValue(QStringLiteral("ui/scale"),
               AppSettings::isValidScale(settings.uiScalePercent) ? settings.uiScalePercent : 100);
    s.setValue(QStringLiteral("ui/colourBlindSafe"), settings.colourBlindSafe);
    s.sync();
}

QString scaleFactorEnvironment(int percent) {
    switch (percent) {
    case 150: return QStringLiteral("1.5");
    case 125: return QStringLiteral("1.25");
    default: return QStringLiteral("1");
    }
}

ColourPalette colourPalette(bool colourBlindSafe) {
    ColourPalette p;
    p.bg = QColor(QStringLiteral("#171A21"));
    p.panel = QColor(QStringLiteral("#222631"));
    p.raised = QColor(QStringLiteral("#2B3040"));
    p.text = QColor(QStringLiteral("#F1EBDD"));
    p.muted = QColor(QStringLiteral("#A7ADBA"));
    if (colourBlindSafe) {
        // Blue / yellow / orange / mauve: no red-green pair carries meaning.
        p.warm = QColor(QStringLiteral("#F0E442"));
        p.lime = QColor(QStringLiteral("#56B4E9"));
        p.pink = QColor(QStringLiteral("#CC79A7"));
        p.success = QColor(QStringLiteral("#6FD3C7"));
        p.error = QColor(QStringLiteral("#F5A623"));
    } else {
        p.warm = QColor(QStringLiteral("#F2B66D"));
        p.lime = QColor(QStringLiteral("#B7F34C"));
        p.pink = QColor(QStringLiteral("#FF5C8D"));
        p.success = QColor(QStringLiteral("#83C995"));
        p.error = QColor(QStringLiteral("#E57A72"));
    }
    return p;
}

namespace {

double channel(double c) {
    return c <= 0.03928 ? c / 12.92 : qPow((c + 0.055) / 1.055, 2.4);
}

double luminance(const QColor &c) {
    return 0.2126 * channel(c.redF()) + 0.7152 * channel(c.greenF()) +
           0.0722 * channel(c.blueF());
}

QString hexOf(const QColor &c) { return c.name(QColor::HexRgb).toUpper(); }

} // namespace

double contrastRatio(const QColor &a, const QColor &b) {
    double la = luminance(a);
    double lb = luminance(b);
    if (la < lb) std::swap(la, lb);
    return (la + 0.05) / (lb + 0.05);
}

QString contrastReport(bool colourBlindSafe) {
    const ColourPalette p = colourPalette(colourBlindSafe);
    struct Row {
        const char *name;
        QColor colour;
    };
    const Row rows[] = {
        {"text", p.text},     {"muted", p.muted},     {"warm", p.warm}, {"lime", p.lime},
        {"pink", p.pink},     {"success", p.success}, {"error", p.error},
    };
    QString out;
    out += QStringLiteral("Contrast report (%1 palette)\n")
               .arg(colourBlindSafe ? QStringLiteral("colour-blind-safe")
                                    : QStringLiteral("standard"));
    out += QStringLiteral("Role      Colour    on bg %1    on panel %2\n")
               .arg(hexOf(p.bg), hexOf(p.panel));
    bool ok = true;
    for (const Row &r : rows) {
        const double onBg = contrastRatio(r.colour, p.bg);
        const double onPanel = contrastRatio(r.colour, p.panel);
        const bool pass = onBg >= 4.5 && onPanel >= 4.5;
        if (!pass) ok = false;
        out += QStringLiteral("%1 %2  %3    %4  %5\n")
                   .arg(QString::fromLatin1(r.name).leftJustified(9),
                        hexOf(r.colour).leftJustified(9),
                        QString::number(onBg, 'f', 2).leftJustified(7),
                        QString::number(onPanel, 'f', 2).leftJustified(7),
                        pass ? QStringLiteral("PASS") : QStringLiteral("FAIL"));
    }
    out += ok ? QStringLiteral("Result: PASS - every role is at least 4.5:1 on both surfaces.")
              : QStringLiteral("Result: FAIL - a role is below 4.5:1.");
    return out;
}

bool contrastReportPasses(bool colourBlindSafe, QString *details) {
    const ColourPalette p = colourPalette(colourBlindSafe);
    struct Row {
        const char *name;
        QColor colour;
    };
    const Row rows[] = {
        {"text", p.text},     {"muted", p.muted},     {"warm", p.warm}, {"lime", p.lime},
        {"pink", p.pink},     {"success", p.success}, {"error", p.error},
    };
    QStringList bad;
    for (const Row &r : rows) {
        if (contrastRatio(r.colour, p.bg) < 4.5)
            bad << QStringLiteral("%1 on bg: %2")
                       .arg(QString::fromLatin1(r.name))
                       .arg(contrastRatio(r.colour, p.bg), 0, 'f', 2);
        if (contrastRatio(r.colour, p.panel) < 4.5)
            bad << QStringLiteral("%1 on panel: %2")
                       .arg(QString::fromLatin1(r.name))
                       .arg(contrastRatio(r.colour, p.panel), 0, 'f', 2);
    }
    if (details) *details = bad.join(QLatin1Char('\n'));
    return bad.isEmpty();
}

} // namespace bravoge
