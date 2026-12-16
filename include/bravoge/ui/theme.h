#pragma once

#include <QColor>
#include <QFont>
#include <QString>

class QApplication;

namespace bravoge {

/// The BravoGE look: colours, fonts and the single application stylesheet.
///
/// Colours come from BravoGE_design_plan.md. Nothing here is decorative only:
/// every state (hover, focus, disabled, error, success) is also distinguishable
/// by shape or text, never by hue alone.
namespace Theme {

inline const QColor Bg() { return QColor(QStringLiteral("#171A21")); }
inline const QColor Panel() { return QColor(QStringLiteral("#222631")); }
inline const QColor Raised() { return QColor(QStringLiteral("#2B3040")); }
inline const QColor Text() { return QColor(QStringLiteral("#F1EBDD")); }
inline const QColor Muted() { return QColor(QStringLiteral("#A7ADBA")); }
/// Colour-blind-safe mode swaps the red/green state colours for blue, yellow
/// and orange hues. Off by default so the brand palette is unchanged.
bool colourBlindSafe();
void setColourBlindSafe(bool enabled);

inline const QColor Warm() {
    return colourBlindSafe() ? QColor(QStringLiteral("#F0E442")) : QColor(QStringLiteral("#F2B66D"));
}
inline const QColor Lime() {
    return colourBlindSafe() ? QColor(QStringLiteral("#56B4E9")) : QColor(QStringLiteral("#B7F34C"));
}
inline const QColor Pink() {
    return colourBlindSafe() ? QColor(QStringLiteral("#CC79A7")) : QColor(QStringLiteral("#FF5C8D"));
}
inline const QColor Success() {
    return colourBlindSafe() ? QColor(QStringLiteral("#6FD3C7")) : QColor(QStringLiteral("#83C995"));
}
inline const QColor Error() {
    return colourBlindSafe() ? QColor(QStringLiteral("#F5A623")) : QColor(QStringLiteral("#E57A72"));
}

/// Applies the palette and stylesheet to the whole application.
void apply(QApplication &app);

/// The stylesheet as a string, so tests can assert on token presence.
QString styleSheet();

/// Proportional UI font and the fixed-width font used by the code editor.
QFont uiFont();
QFont monoFont();

/// Absolute path of the branding folder, or empty when it is not on disk.
QString assetsDirectory();

} // namespace Theme
} // namespace bravoge
