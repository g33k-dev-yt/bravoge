#include "bravoge/ui/theme.h"

#include <QApplication>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFont>
#include <QFontDatabase>
#include <QPalette>
#include <QStyleFactory>

namespace bravoge {
namespace Theme {

namespace {

bool g_colourBlindSafe = false;

// Kept in one place so the generated QSS below and the code that draws custom
// widgets cannot drift apart.
const char *kStyleSheet = R"QSS(
QWidget {
    background: #171A21;
    color: #F1EBDD;
    font-size: 13px;
}
QMainWindow::separator { background: #2B3040; width: 1px; height: 1px; }

QLabel { background: transparent; }
QLabel[muted="true"] { color: #A7ADBA; }
QLabel[role="h1"] { font-size: 26px; font-weight: 600; }
QLabel[role="h2"] { font-size: 17px; font-weight: 600; }
QLabel[role="kicker"] { color: #B7F34C; font-weight: 600; letter-spacing: 1px; }
QLabel[role="brand"] { font-size: 15px; font-weight: 700; letter-spacing: 1px; }
QLabel[role="product"] { color: #A7ADBA; font-size: 11px; }
QLabel[preview="running"] { color: #B7F34C; font-weight: 600; }
QLabel[preview="error"] { color: #E57A72; font-weight: 600; }
QLabel[preview="stale"] { color: #F2B66D; font-weight: 600; }

QPushButton {
    background: #2B3040;
    color: #F1EBDD;
    border: 1px solid #3C4356;
    border-radius: 4px;
    padding: 8px 14px;
    min-height: 18px;
}
QPushButton:hover { background: #343B4D; border-color: #59627A; }
QPushButton:pressed { background: #222631; }
QPushButton:focus { border: 2px solid #F2B66D; padding: 7px 13px; }
QPushButton:disabled { background: #1B1F28; color: #6B7286; border-color: #2A2F3B; }

/* Compact buttons sit three or four in a row inside the narrow tool side
   panels; they keep the same height and focus ring with tighter padding. */
QPushButton[compact="true"] { padding: 8px 6px; }
QPushButton[compact="true"]:focus { border: 2px solid #F2B66D; padding: 7px 5px; }

QPushButton[role="primary"] {
    background: #B7F34C; color: #171A21; border: 1px solid #B7F34C; font-weight: 600;
}
QPushButton[role="primary"]:hover { background: #C8FF62; }
QPushButton[role="primary"]:focus { border: 2px solid #F1EBDD; padding: 7px 13px; }
QPushButton[role="primary"]:disabled { background: #2A3320; color: #6E7A5C; border-color: #2A3320; }

QPushButton[role="big"] {
    background: #222631; border: 1px solid #3C4356; border-radius: 6px;
    padding: 16px 18px; text-align: left; font-size: 14px; font-weight: 600;
}
QPushButton[role="big"]:hover { background: #2B3040; border-color: #B7F34C; }
QPushButton[role="big"]:focus { border: 2px solid #F2B66D; padding: 15px 17px; }

QLineEdit, QPlainTextEdit, QTextEdit, QListView, QTreeView, QTableWidget {
    background: #1B1F28;
    color: #F1EBDD;
    border: 1px solid #3C4356;
    border-radius: 4px;
    selection-background-color: #3A4A2A;
    selection-color: #F1EBDD;
}
QLineEdit { padding: 7px 9px; }
QLineEdit:focus, QPlainTextEdit:focus, QListView:focus, QTreeView:focus {
    border: 2px solid #F2B66D;
}
QLineEdit[invalid="true"] { border: 2px solid #E57A72; }

QFrame[role="panel"], QWidget[role="panel"] {
    background: #222631; border: 1px solid #2E3542; border-radius: 6px;
}
QFrame[role="bar"] { background: #222631; border-bottom: 1px solid #2E3542; }
QFrame[role="rail"] { background: #1B1F28; border-right: 1px solid #2E3542; }
QFrame[role="hline"] { background: #2E3542; max-height: 1px; border: 0; }

QToolButton {
    background: transparent; color: #A7ADBA; border: 1px solid transparent;
    border-radius: 4px; padding: 8px 10px; text-align: left;
}
QToolButton:hover { background: #242935; color: #F1EBDD; }
QToolButton:checked { background: #2B3040; color: #F1EBDD; border-color: #4B5468; }
QToolButton:focus { border: 2px solid #F2B66D; }
QToolButton:disabled { color: #5B6474; }
QToolButton[role="tool"] { font-weight: 600; padding: 6px 2px; font-size: 11px; }
QToolButton[role="tool"]:checked { background: #2B3040; color: #F2B66D; border-color: #4B5468; }

/* Dock headers and small print, PICO-8 style: chunky, letter-spaced captions. */
QLabel[role="sectionTitle"] { color: #F2B66D; font-size: 11px; font-weight: 700; letter-spacing: 1px; }
QLabel[role="dockTitle"] { color: #A7ADBA; font-size: 11px; font-weight: 700; letter-spacing: 1px; }
QLabel[role="railTitle"] { color: #6B7286; font-size: 9px; font-weight: 700; letter-spacing: 1px; }
QLabel[small="true"] { font-size: 11px; }
QLabel[tone="error"] { color: #E57A72; font-size: 11px; }
QLabel[role="prompt"] {
    color: #B7F34C; font-family: "Cascadia Mono", Consolas, "DejaVu Sans Mono", monospace;
    font-weight: 700; font-size: 14px;
}
QFrame[role="console"] { background: #12151B; border-top: 1px solid #2E3542; }
QLineEdit#consoleInput {
    background: #12151B; border: 1px solid #2E3542; border-radius: 2px; color: #F1EBDD;
    padding: 5px 8px; font-family: "Cascadia Mono", Consolas, "DejaVu Sans Mono", monospace;
    font-size: 12px;
}
QLineEdit#consoleInput:focus { border: 2px solid #F2B66D; }

/* Play is the one accented action in the toolbar (Unity says Play, PICO-8 says run). */
QPushButton[role="play"] { background: #2A3A22; border: 1px solid #B7F34C; color: #F1EBDD; font-weight: 600; }
QPushButton[role="play"]:hover { background: #33482A; }
QPushButton[role="play"]:disabled { background: #1B1F28; color: #6B7286; border-color: #2A2F3B; }

QListWidget { background: #1B1F28; border: 1px solid #3C4356; border-radius: 4px; }
QListWidget::item { padding: 9px 10px; border-bottom: 1px solid #262B36; }
QListWidget#objectList::item, QListWidget#scriptList::item, QListWidget#objectScripts::item {
    padding: 4px 6px;
}
QListWidget::item:hover { background: #242935; }
QListWidget::item:selected { background: #33402A; color: #F1EBDD; }

QDockWidget { color: #A7ADBA; titlebar-close-icon: none; }
QDockWidget::title {
    background: #222631; padding: 6px 10px; border-bottom: 1px solid #2E3542;
    font-weight: 600; color: #F1EBDD;
}

QTreeWidget, QTreeView {
    background: #1B1F28; border: 1px solid #3C4356; border-radius: 4px;
    alternate-background-color: #1E222B;
}
QTreeWidget::item, QTreeView::item { padding: 5px 4px; }
QTreeWidget::item:selected, QTreeView::item:selected { background: #33402A; }
QHeaderView::section {
    background: #222631; color: #A7ADBA; border: 0; border-bottom: 1px solid #2E3542;
    padding: 5px 6px;
}

QScrollBar:vertical { background: #171A21; width: 11px; margin: 0; }
QScrollBar::handle:vertical { background: #3C4356; border-radius: 5px; min-height: 26px; }
QScrollBar::handle:vertical:hover { background: #59627A; }
QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0; }
QScrollBar:horizontal { background: #171A21; height: 11px; margin: 0; }
QScrollBar::handle:horizontal { background: #3C4356; border-radius: 5px; min-width: 26px; }
QScrollBar::add-line:horizontal, QScrollBar::sub-line:horizontal { width: 0; }

QStatusBar { background: #222631; color: #A7ADBA; border-top: 1px solid #2E3542; }
QStatusBar::item { border: 0; }

QMenuBar { background: #171A21; color: #F1EBDD; border-bottom: 1px solid #2E3542; }
QMenuBar::item { padding: 6px 11px; background: transparent; }
QMenuBar::item:selected { background: #2B3040; }
QMenu { background: #222631; border: 1px solid #3C4356; padding: 4px; }
QMenu::item { padding: 7px 24px 7px 14px; }
QMenu::item:selected { background: #2B3040; }
QMenu::item:disabled { color: #5B6474; }
QMenu::separator { height: 1px; background: #2E3542; margin: 4px 6px; }

QToolTip {
    background: #2B3040; color: #F1EBDD; border: 1px solid #59627A; padding: 6px 8px;
}

QSplitter::handle { background: #2E3542; }
QSplitter::handle:horizontal { width: 3px; }
QSplitter::handle:hover { background: #4B5468; }

QDialog { background: #171A21; }
QCheckBox { spacing: 8px; }
QCheckBox::indicator { width: 15px; height: 15px; border: 1px solid #59627A; border-radius: 3px; background: #1B1F28; }
QCheckBox::indicator:checked { background: #B7F34C; border-color: #B7F34C; }
)QSS";

QFont makeUiFont() {
    // Segoe UI reads well at 13px on Windows; the fallback list keeps the app
    // presentable on other systems.
    QFont f;
    f.setFamilies({QStringLiteral("Segoe UI"), QStringLiteral("Noto Sans"),
                   QStringLiteral("DejaVu Sans")});
    f.setPointSizeF(9.75);
    return f;
}

QFont makeMonoFont() {
    QFont f = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    f.setFamilies({QStringLiteral("Cascadia Mono"), QStringLiteral("Consolas"),
                   QStringLiteral("DejaVu Sans Mono")});
    f.setPointSizeF(10.0);
    f.setStyleHint(QFont::Monospace);
    return f;
}

} // namespace

QFont uiFont() { return makeUiFont(); }
QFont monoFont() { return makeMonoFont(); }

bool colourBlindSafe() { return g_colourBlindSafe; }
void setColourBlindSafe(bool enabled) { g_colourBlindSafe = enabled; }

QString styleSheet() {
    QString qss = QString::fromUtf8(kStyleSheet);
    if (g_colourBlindSafe) {
        // Same replacements as the Theme:: accessors above, including the
        // hover/disabled shades that belong to each state colour.
        qss.replace(QStringLiteral("#B7F34C"), QStringLiteral("#56B4E9"));
        qss.replace(QStringLiteral("#C8FF62"), QStringLiteral("#7FC9F2"));
        qss.replace(QStringLiteral("#2A3320"), QStringLiteral("#1E2D3A"));
        qss.replace(QStringLiteral("#6E7A5C"), QStringLiteral("#566677"));
        qss.replace(QStringLiteral("#33402A"), QStringLiteral("#253647"));
        qss.replace(QStringLiteral("#3A4A2A"), QStringLiteral("#29405A"));
        qss.replace(QStringLiteral("#F2B66D"), QStringLiteral("#F0E442"));
        qss.replace(QStringLiteral("#FF5C8D"), QStringLiteral("#CC79A7"));
        qss.replace(QStringLiteral("#83C995"), QStringLiteral("#6FD3C7"));
        qss.replace(QStringLiteral("#E57A72"), QStringLiteral("#F5A623"));
    }
    return qss;
}

QString assetsDirectory() {
    // Development: the build copies assets next to the exe. Fall back to the
    // source tree so running from an IDE works without a copy step.
    const QStringList candidates = {
        QDir(QCoreApplication::applicationDirPath()).filePath(QStringLiteral("assets")),
        QDir(QCoreApplication::applicationDirPath())
            .filePath(QStringLiteral("../../assets")),
    };
    for (const QString &c : candidates) {
        if (QFileInfo::exists(QDir(c).filePath(QStringLiteral("branding/logo.png"))))
            return QDir(c).absolutePath();
    }
    return QString();
}

void apply(QApplication &app) {
    app.setStyle(QStyleFactory::create(QStringLiteral("Fusion")));

    QPalette pal;
    pal.setColor(QPalette::Window, Bg());
    pal.setColor(QPalette::WindowText, Text());
    pal.setColor(QPalette::Base, QColor(QStringLiteral("#1B1F28")));
    pal.setColor(QPalette::AlternateBase, Panel());
    pal.setColor(QPalette::Text, Text());
    pal.setColor(QPalette::Button, Raised());
    pal.setColor(QPalette::ButtonText, Text());
    pal.setColor(QPalette::Highlight, QColor(QStringLiteral("#3A4A2A")));
    pal.setColor(QPalette::HighlightedText, Text());
    pal.setColor(QPalette::ToolTipBase, Raised());
    pal.setColor(QPalette::ToolTipText, Text());
    pal.setColor(QPalette::Disabled, QPalette::Text, QColor(QStringLiteral("#6B7286")));
    pal.setColor(QPalette::Disabled, QPalette::ButtonText, QColor(QStringLiteral("#6B7286")));
    pal.setColor(QPalette::Disabled, QPalette::WindowText, QColor(QStringLiteral("#6B7286")));
    app.setPalette(pal);

    app.setFont(uiFont());
    app.setStyleSheet(styleSheet());
}

} // namespace Theme
} // namespace bravoge
