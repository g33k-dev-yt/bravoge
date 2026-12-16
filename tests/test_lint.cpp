#include <QtTest>

#include "bravoge/project/easyscript_lint.h"

#include <QDir>
#include <QFile>
#include <QRegularExpression>
#include <QSet>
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
    void unknownFunctionAgreesWithRuntimeWording();
    void suggestionThresholdMatchesRuntime();
    void tablesAgreeWithBravoRuntimeSource();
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
    QCOMPARE(d.first().message, QStringLiteral("nieznana funkcja \"cler\"."));
    QCOMPARE(d.first().suggestion, QStringLiteral("Czy chodzilo o \"clear\"?"));
}

// E3 (Bravo 0.1.2): the lint message is the runtime's unknown-function error
// without the location prefix. A drift test keeps the wording pinned.
void TestLint::unknownFunctionAgreesWithRuntimeWording() {
    const QVector<Diagnostic> d = lintEasyScript(QStringLiteral(
        "function draw() {\n"
        "    paly(\"hit\")\n"
        "}\n"));
    QCOMPARE(d.size(), 1);
    QCOMPARE(d.first().message, QStringLiteral("nieznana funkcja \"paly\"."));
    QCOMPARE(d.first().suggestion, QStringLiteral("Czy chodzilo o \"play\"?"));

    // No close name: no suggestion, no trailing dot.
    const QVector<Diagnostic> far = lintEasyScript(QStringLiteral(
        "function draw() {\n"
        "    zzqqxx(0)\n"
        "}\n"));
    QCOMPARE(far.size(), 1);
    QCOMPARE(far.first().message, QStringLiteral("nieznana funkcja \"zzqqxx\""));
    QVERIFY(far.first().suggestion.isEmpty());
}

// The runtime suggests names at edit distance <= 2 only (suggest.h). Keep the
// linter on the same threshold and tie-break.
void TestLint::suggestionThresholdMatchesRuntime() {
    auto guessFor = [](const QString &call) {
        const QVector<Diagnostic> d = lintEasyScript(QStringLiteral("function draw() {\n    ") +
                                                     call + QStringLiteral("(0)\n}\n"));
        if (d.isEmpty() || d.first().suggestion.isEmpty()) return QStringLiteral("<none>");
        return d.first().suggestion;
    };
    // Distance 2 from clear ("clor" -> clear: c-l-o-r vs c-l-e-a-r = 2 edits).
    QCOMPARE(guessFor(QStringLiteral("clor")), QStringLiteral("Czy chodzilo o \"clear\"?"));
    // Distance 3 from every builtin: no suggestion.
    QCOMPARE(guessFor(QStringLiteral("qqqqqq")), QStringLiteral("<none>"));
    QCOMPARE(guessFor(QStringLiteral("paly")), QStringLiteral("Czy chodzilo o \"play\"?"));

    // Pin the runtime threshold value in suggest.h (drift guard).
    const QString source = [] {
        const QString env = qEnvironmentVariable("BRAVO_SOURCE_DIR").trimmed();
        if (!env.isEmpty()) return env;
        const QDir appDir(QCoreApplication::applicationDirPath());
        for (const QString &relative : {QStringLiteral("../../../../Bravo/Source"),
                                        QStringLiteral("../../../Bravo/Source"),
                                        QStringLiteral("../../Bravo/Source")}) {
            const QString sibling = appDir.filePath(relative);
            if (QFile::exists(QDir(sibling).filePath(QStringLiteral("src/bravo_core/suggest.h"))))
                return QDir(sibling).absolutePath();
        }
        return QString();
    }();
    if (!source.isEmpty()) {
        QFile f(QDir(source).filePath(QStringLiteral("src/bravo_core/suggest.h")));
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QString header = QString::fromUtf8(f.readAll());
        QVERIFY(header.contains(QStringLiteral("kSuggestionMaxDistance = 2")));
    }
}

QString readBravoFile(const QString &source, const QString &relative) {
    QFile f(QDir(source).filePath(relative));
    if (!f.open(QIODevice::ReadOnly)) return QString();
    return QString::fromUtf8(f.readAll());
}

// Drift guard: the keyword and built-in lists copied here must match the Bravo
// runtime sources. Skipped when the sibling Bravo checkout is not there (the
// packaged repo stands alone).
void TestLint::tablesAgreeWithBravoRuntimeSource() {
    const QString source = [] {
        const QString env = qEnvironmentVariable("BRAVO_SOURCE_DIR").trimmed();
        if (!env.isEmpty()) return env;
        const QDir appDir(QCoreApplication::applicationDirPath());
        for (const QString &relative : {QStringLiteral("../../../../Bravo/Source"),
                                        QStringLiteral("../../../Bravo/Source"),
                                        QStringLiteral("../../Bravo/Source")}) {
            const QString sibling = appDir.filePath(relative);
            if (QFile::exists(QDir(sibling).filePath(QStringLiteral("src/bravo_core/lexer.cpp"))))
                return QDir(sibling).absolutePath();
        }
        return QString();
    }();
    if (source.isEmpty())
        QSKIP("Set BRAVO_SOURCE_DIR to the Bravo Source folder to compare against the runtime");

    const QString lexer = readBravoFile(source, QStringLiteral("src/bravo_core/lexer.cpp"));
    const QString api = readBravoFile(source, QStringLiteral("src/bravo_core/game_api.cpp"));
    QVERIFY2(!lexer.isEmpty() && !api.isEmpty(), "Bravo runtime sources were not readable");

    // Keywords: the rows of easyScriptKeywords().
    const int kwFn = lexer.indexOf(QStringLiteral("easyScriptKeywords"));
    const int kwOpen = lexer.indexOf(QStringLiteral("kw = {"), kwFn);
    const int kwEnd = lexer.indexOf(QStringLiteral("};"), kwOpen);
    QVERIFY(kwFn >= 0 && kwOpen > kwFn && kwEnd > kwOpen);
    QSet<QString> runtimeKeywords;
    {
        const QRegularExpression re(QStringLiteral("\\{\"([a-z_]+)\""));
        auto it = re.globalMatch(lexer.mid(kwOpen, kwEnd - kwOpen));
        while (it.hasNext()) runtimeKeywords.insert(it.next().captured(1));
    }
    QSet<QString> lintKeywords;
    for (const QString &k : easyScriptKeywords()) lintKeywords.insert(k);
    QCOMPARE(lintKeywords, runtimeKeywords);

    // Built-ins: the first string of each row of kBuiltins = { ... }.
    const int bOpen = api.indexOf(QStringLiteral("kBuiltins = {"));
    const int bEnd = api.indexOf(QStringLiteral("};"), bOpen);
    QVERIFY(bOpen >= 0 && bEnd > bOpen);
    QSet<QString> runtimeBuiltins;
    {
        const QRegularExpression re(QStringLiteral("\\{\"([a-z_]+)\""));
        auto it = re.globalMatch(api.mid(bOpen, bEnd - bOpen));
        while (it.hasNext()) runtimeBuiltins.insert(it.next().captured(1));
    }
    QSet<QString> lintBuiltins;
    for (const QString &b : easyScriptBuiltins()) lintBuiltins.insert(b);
    QCOMPARE(lintBuiltins, runtimeBuiltins);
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
