#pragma once

#include <QColor>
#include <QFont>
#include <QString>

class QApplication;

namespace easycode {

/// Easy-Code's look: the Bravo palette, shared fonts and one stylesheet.
namespace Theme {

inline QColor Bg() { return QColor(QStringLiteral("#171A21")); }
inline QColor Panel() { return QColor(QStringLiteral("#222631")); }
inline QColor Raised() { return QColor(QStringLiteral("#2B3040")); }
inline QColor Text() { return QColor(QStringLiteral("#F1EBDD")); }
inline QColor Muted() { return QColor(QStringLiteral("#A7ADBA")); }
inline QColor Warm() { return QColor(QStringLiteral("#F2B66D")); }
inline QColor Lime() { return QColor(QStringLiteral("#B7F34C")); }
inline QColor Pink() { return QColor(QStringLiteral("#FF5C8D")); }
inline QColor Success() { return QColor(QStringLiteral("#83C995")); }
inline QColor Error() { return QColor(QStringLiteral("#E57A72")); }

/// Applies the palette and stylesheet to the whole application.
void apply(QApplication &app);

/// The stylesheet as a string, so tests can assert on token presence.
QString styleSheet();

/// Proportional UI font and the fixed-width font used by the code editor.
QFont uiFont();
QFont monoFont();

/// Absolute path of the assets folder (containing easycode/), or empty.
QString assetsDirectory();

/// Full path of the application icon, or empty.
QString iconPath();

} // namespace Theme
} // namespace easycode
