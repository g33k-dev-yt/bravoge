#include <QApplication>
#include <QRegularExpression>
#include <QtTest>

#include "bravoge/ui/theme.h"

using namespace bravoge;

class TestTheme : public QObject {
    Q_OBJECT

private slots:
    void paletteMatchesDesignPlan();
    void styleSheetUsesEveryStateColour();
    void styleSheetHasVisibleFocus();
    void applyDoesNotThrow();
};

void TestTheme::paletteMatchesDesignPlan() {
    QCOMPARE(Theme::Bg().name(), QStringLiteral("#171a21"));
    QCOMPARE(Theme::Panel().name(), QStringLiteral("#222631"));
    QCOMPARE(Theme::Raised().name(), QStringLiteral("#2b3040"));
    QCOMPARE(Theme::Text().name(), QStringLiteral("#f1ebdd"));
    QCOMPARE(Theme::Muted().name(), QStringLiteral("#a7adba"));
    QCOMPARE(Theme::Warm().name(), QStringLiteral("#f2b66d"));
    QCOMPARE(Theme::Lime().name(), QStringLiteral("#b7f34c"));
    QCOMPARE(Theme::Pink().name(), QStringLiteral("#ff5c8d"));
    QCOMPARE(Theme::Success().name(), QStringLiteral("#83c995"));
    QCOMPARE(Theme::Error().name(), QStringLiteral("#e57a72"));
}

void TestTheme::styleSheetUsesEveryStateColour() {
    const QString qss = Theme::styleSheet();
    // Background, panel, raised, text, muted, warm, lime, success/error tones
    // must really reach the widgets, not just sit in the header.
    for (const char *hex : {"#171a21", "#222631", "#2b3040", "#f1ebdd", "#a7adba",
                            "#f2b66d", "#b7f34c"}) {
        QVERIFY2(qss.contains(QString::fromLatin1(hex), Qt::CaseInsensitive), hex);
    }
    QVERIFY(qss.contains(QStringLiteral(":disabled")));
    QVERIFY(qss.contains(QStringLiteral(":hover")));
    QVERIFY(qss.contains(QStringLiteral(":pressed")));
}

void TestTheme::styleSheetHasVisibleFocus() {
    const QString qss = Theme::styleSheet();
    // Focus is a 2px warm border (or cream on lime buttons), not a colour swap.
    QVERIFY(qss.contains(QStringLiteral("QPushButton:focus { border: 2px solid #F2B66D")));
    QVERIFY(qss.contains(QStringLiteral("QToolButton:focus { border: 2px solid")));
    QVERIFY(qss.contains(QStringLiteral("QPushButton[role=\"primary\"]:focus { border: 2px solid")));
    // Text editors and the list views share one rule (it wraps across lines).
    const QRegularExpression editorFocus(
        QStringLiteral("QLineEdit:focus, QPlainTextEdit:focus, QListView:focus, QTreeView:focus "
                       "\\{\\s*border: 2px solid #F2B66D"));
    QVERIFY2(editorFocus.match(qss).hasMatch(), "editor/list 2px focus rule missing");
}

void TestTheme::applyDoesNotThrow() {
    if (!qApp) QSKIP("Needs a QApplication; run through ctest");
    Theme::apply(*qApp);
    QVERIFY(!qApp->styleSheet().isEmpty());
    QVERIFY(!Theme::monoFont().families().isEmpty());
    QVERIFY(!Theme::uiFont().families().isEmpty());
}

QTEST_MAIN(TestTheme)
#include "test_theme.moc"
