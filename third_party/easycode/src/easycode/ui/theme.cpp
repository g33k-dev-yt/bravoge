#include "ui/theme.h"

#include <QApplication>
#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QFontDatabase>
#include <QPalette>
#include <QStyleFactory>

namespace easycode {
namespace Theme {

namespace {

// Kept in one place so the generated QSS and the code that paints custom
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
QLabel[role="brand"] { font-size: 15px; font-weight: 700; letter-spacing: 1px; }
QLabel[role="product"] { color: #A7ADBA; font-size: 11px; }
QLabel[role="kicker"] { color: #F2B66D; font-size: 11px; font-weight: 700; letter-spacing: 1px; }
QLabel[role="dockTitle"] { color: #A7ADBA; font-size: 11px; font-weight: 700; letter-spacing: 1px; }
QLabel[tone="error"] { color: #E57A72; font-size: 11px; }
QLabel[tone="ok"] { color: #83C995; font-size: 11px; }

QFrame[role="bar"] { background: #222631; border-bottom: 1px solid #2E3542; }
QFrame[role="panel"] { background: #222631; border: 1px solid #2E3542; border-radius: 6px; }
QFrame[role="hline"] { background: #2E3542; max-height: 1px; border: 0; }

QPushButton {
    background: #2B3040; color: #F1EBDD; border: 1px solid #3C4356;
    border-radius: 4px; padding: 6px 12px;
}
QPushButton:hover { background: #343B4E; border-color: #4B5468; }
QPushButton:pressed { background: #222631; }
QPushButton:focus { border: 2px solid #F2B66D; padding: 5px 11px; }
QPushButton:disabled { background: #1B1F28; color: #6B7286; border-color: #2A2F3B; }
QPushButton[role="primary"] { background: #2A3A22; border: 1px solid #B7F34C; font-weight: 600; }
QPushButton[role="primary"]:hover { background: #33482A; }
QPushButton[role="primary"]:focus { border: 2px solid #F2B66D; padding: 5px 11px; }
QPushButton[role="primary"]:disabled { background: #1B1F28; color: #6B7286; border-color: #2A2F3B; }

QLineEdit, QPlainTextEdit, QTextEdit, QTextBrowser, QListView, QListWidget {
    background: #1B1F28; color: #F1EBDD; border: 1px solid #3C4356;
    border-radius: 4px; selection-background-color: #3A4A2A; selection-color: #F1EBDD;
}
QLineEdit { padding: 6px 8px; }
QLineEdit:focus { border: 2px solid #F2B66D; padding: 5px 7px; }
QTextBrowser { background: #1B1F28; border: 1px solid #3C4356; }

QPlainTextEdit#codeEditor {
    background: #1B1F28; border: 0; border-radius: 0; padding: 0;
    font-family: "Cascadia Mono", Consolas, "DejaVu Sans Mono", monospace;
    font-size: 11pt; color: #F1EBDD;
}
QPlainTextEdit#outputView {
    background: #12151B; border: 0; border-radius: 0; padding: 4px 6px;
    font-family: "Cascadia Mono", Consolas, "DejaVu Sans Mono", monospace;
    font-size: 10pt; color: #F1EBDD;
}

QTabWidget::pane { border: 1px solid #2E3542; background: #171A21; }
QTabBar::tab {
    background: #1B1F28; color: #A7ADBA; padding: 7px 14px;
    border: 1px solid #2E3542; border-bottom: 0; margin-right: 2px;
    border-top-left-radius: 4px; border-top-right-radius: 4px;
}
QTabBar::tab:selected { background: #222631; color: #F1EBDD; border-top: 2px solid #B7F34C; }
QTabBar::tab:hover { color: #F1EBDD; }
QTabBar::close-button { subcontrol-position: right; }

QListWidget { background: #1B1F28; border: 1px solid #3C4356; border-radius: 4px; }
QListWidget::item { padding: 5px 8px; border-bottom: 1px solid #262B36; }
QListWidget::item:hover { background: #242935; }
QListWidget::item:selected { background: #33402A; color: #F1EBDD; }

QScrollBar:vertical { background: #171A21; width: 11px; margin: 0; }
QScrollBar::handle:vertical { background: #3C4356; border-radius: 5px; min-height: 26px; }
QScrollBar::handle:vertical:hover { background: #59627A; }
QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0; }
QScrollBar:horizontal { background: #171A21; height: 11px; margin: 0; }
QScrollBar::handle:horizontal { background: #3C4356; border-radius: 5px; min-width: 26px; }
QScrollBar::handle:horizontal:hover { background: #59627A; }
QScrollBar::add-line:horizontal, QScrollBar::sub-line:horizontal { width: 0; }

QStatusBar { background: #222631; color: #A7ADBA; border-top: 1px solid #2E3542; }
QStatusBar::item { border: 0; }
QStatusBar QLabel { color: #A7ADBA; padding: 0 6px; }

QMenuBar { background: #171A21; color: #F1EBDD; border-bottom: 1px solid #2E3542; }
QMenuBar::item { padding: 6px 11px; background: transparent; }
QMenuBar::item:selected { background: #2B3040; }
QMenu { background: #222631; border: 1px solid #3C4356; padding: 4px; }
QMenu::item { padding: 7px 24px 7px 14px; }
QMenu::item:selected { background: #2B3040; }
QMenu::item:disabled { color: #5B6474; }
QMenu::separator { height: 1px; background: #2E3542; margin: 4px 6px; }

QToolTip { background: #2B3040; color: #F1EBDD; border: 1px solid #59627A; padding: 6px 8px; }
QSplitter::handle { background: #2E3542; }
QSplitter::handle:horizontal { width: 3px; }
QSplitter::handle:vertical { height: 3px; }
QSplitter::handle:hover { background: #4B5468; }

QDialog { background: #171A21; }
QCheckBox { spacing: 8px; }
QCheckBox::indicator { width: 15px; height: 15px; border: 1px solid #59627A; border-radius: 3px; background: #1B1F28; }
QCheckBox::indicator:checked { background: #B7F34C; border-color: #B7F34C; }
)QSS";

QFont makeUiFont() {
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

QString styleSheet() { return QString::fromUtf8(kStyleSheet); }

QString assetsDirectory() {
    const QStringList candidates = {
        QDir(QCoreApplication::applicationDirPath()).filePath(QStringLiteral("assets")),
        QDir(QCoreApplication::applicationDirPath()).filePath(QStringLiteral("../../assets")),
        QDir(QCoreApplication::applicationDirPath())
            .filePath(QStringLiteral("../../../assets")),
    };
    for (const QString &c : candidates) {
        if (QFileInfo::exists(QDir(c).filePath(QStringLiteral("easycode/logo.png"))))
            return QDir(c).absolutePath();
    }
    return QString();
}

QString iconPath() {
    const QString assets = assetsDirectory();
    if (assets.isEmpty()) return QString();
    const QString ico = QDir(assets).filePath(QStringLiteral("easycode/easycode.ico"));
    if (QFileInfo::exists(ico)) return ico;
    return QDir(assets).filePath(QStringLiteral("easycode/logo.png"));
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
} // namespace easycode
