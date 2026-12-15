#include <QtTest>

#include "bravoge/project/easyscript_lint.h"
#include "bravoge/project/template_writer.h"

using namespace bravoge;

class TestLint : public QObject {
    Q_OBJECT

private slots:
    void starterScriptIsClean();
    void cleanProgramHasNoDiagnostics();
    void unclosedBraceIsReported();
    void extraBraceIsReported();
    void unclosedStringIsReported();
    void nonAsciiIsReported();
    void unknownFunctionGetsSuggestion();
    void userFunctionIsNotFlagged();
    void commentIsIgnored();
};

void TestLint::starterScriptIsClean() {
    const QVector<Diagnostic> d = lintEasyScript(TemplateWriter::starterScript());
    QVERIFY2(d.isEmpty(), d.isEmpty() ? "" : qPrintable(d.first().message));
}

void TestLint::cleanProgramHasNoDiagnostics() {
    const QString src = QStringLiteral(
        "let x = 1\n"
        "function helper(a) {\n"
        "    return a + 1\n"
        "}\n"
        "function draw() {\n"
        "    clear(0)\n"
        "    rect(helper(x), 2, 8, 8, 15)\n"
        "    if button(\"left\") {\n"
        "        x -= 1\n"
        "    }\n"
        "}\n");
    const QVector<Diagnostic> d = lintEasyScript(src);
    QVERIFY2(d.isEmpty(), d.isEmpty() ? "" : qPrintable(d.first().message));
}

void TestLint::unclosedBraceIsReported() {
    const QVector<Diagnostic> d = lintEasyScript(QStringLiteral(
        "function draw() {\n"
        "    clear(0)\n"));
    QVERIFY(!d.isEmpty());
    QCOMPARE(d.first().line, 1);
    QCOMPARE(d.first().severity, Diagnostic::Error);
    QVERIFY(d.first().message.contains(QLatin1Char('{')));
}

void TestLint::extraBraceIsReported() {
    const QVector<Diagnostic> d = lintEasyScript(QStringLiteral(
        "function draw() {\n"
        "    clear(0)\n"
        "}\n"
        "}\n"));
    QVERIFY(!d.isEmpty());
    QCOMPARE(d.first().line, 4);
    QCOMPARE(d.first().severity, Diagnostic::Error);
}

void TestLint::unclosedStringIsReported() {
    const QVector<Diagnostic> d = lintEasyScript(QStringLiteral(
        "function draw() {\n"
        "    text(2, 2, \"hej, 1)\n"
        "}\n"));
    QVERIFY(!d.isEmpty());
    // The unclosed brace on line 1 and the bracket swallowed by the string can
    // cascade too; the string itself must be singled out on line 2.
    bool found = false;
    for (const Diagnostic &diag : d) {
        if (diag.message.contains(QStringLiteral("not closed"))) {
            found = true;
            QCOMPARE(diag.line, 2);
            QCOMPARE(diag.severity, Diagnostic::Error);
            QCOMPARE(diag.column, 16);
        }
    }
    QVERIFY2(found, "unclosed string diagnostic missing");
}

void TestLint::nonAsciiIsReported() {
    // "zolw" with a Polish o-slash is exactly what the Bravo lexer rejects.
    const QString src = QStringLiteral(
        "function draw() {\n"
        "    text(2, 2, \"\u017c\u00f3\u0142w\", 1)\n"
        "}\n");
    const QVector<Diagnostic> d = lintEasyScript(src);
    QVERIFY(!d.isEmpty());
    QCOMPARE(d.first().line, 2);
    QVERIFY(d.first().message.contains(QStringLiteral("ASCII")));
    QVERIFY(!d.first().suggestion.isEmpty());
}

void TestLint::unknownFunctionGetsSuggestion() {
    const QVector<Diagnostic> d = lintEasyScript(QStringLiteral(
        "function draw() {\n"
        "    cler(0)\n"
        "}\n"));
    QVERIFY(!d.isEmpty());
    QCOMPARE(d.first().severity, Diagnostic::Warning);
    QCOMPARE(d.first().line, 2);
    QVERIFY(d.first().message.contains(QStringLiteral("cler")));
    QVERIFY(d.first().suggestion.contains(QStringLiteral("clear")));
}

void TestLint::userFunctionIsNotFlagged() {
    const QVector<Diagnostic> d = lintEasyScript(QStringLiteral(
        "function jump() {\n"
        "}\n"
        "function draw() {\n"
        "    jump()\n"
        "}\n"));
    QVERIFY(d.isEmpty());
}

void TestLint::commentIsIgnored() {
    const QVector<Diagnostic> d = lintEasyScript(QStringLiteral(
        "# cler(0) and {\n"
        "function draw() {\n"
        "    clear(0) # also { ignored\n"
        "}\n"));
    QVERIFY2(d.isEmpty(), d.isEmpty() ? "" : qPrintable(d.first().message));
}

QTEST_MAIN(TestLint)
#include "test_lint.moc"
