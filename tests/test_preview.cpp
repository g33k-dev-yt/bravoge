#include <QtTest>

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcessEnvironment>
#include <QTemporaryDir>

#include "bravoge/project/preview.h"

using namespace bravoge;

namespace {

QString touch(const QString &path) {
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile f(path);
    if (f.open(QIODevice::WriteOnly)) {
        f.write("stub");
        f.close();
    }
    return path;
}

QString canonical(const QString &path) { return QFileInfo(path).canonicalFilePath(); }

} // namespace

class TestPreview : public QObject {
    Q_OBJECT

private slots:
    void runtimeOverrideFromEnvironment();
    void badOverrideIsAuthoritative();
    void runtimeBesideApplication();
    void runtimeInAppSubfolder();
    void runtimeFromInstallFolder();
    void runtimeFromLocalPrograms();
    void runtimeFromPath();
    void missingRuntimeListsWhereItLooked();
    void parsesSyntaxErrorWithWindowsPath();
    void parsesRuntimeErrorWithFunctionName();
    void parsesLocationFirstRuntimeError();
    void parsesDashesAndPathsWithHyphens();
    void otherLinesStayInfo();
};

void TestPreview::runtimeOverrideFromEnvironment() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString runtime = touch(dir.filePath(QStringLiteral("my runtime/bravo.exe")));
    // The install folder also has a copy; the override must win.
    touch(dir.filePath(QStringLiteral("pf/Bravo/bravo.exe")));

    QProcessEnvironment env;
    env.insert(QStringLiteral("BRAVO_RUNTIME"), runtime);
    env.insert(QStringLiteral("ProgramFiles"), dir.filePath(QStringLiteral("pf")));
    QString searched;
    const QString found = findBravoRuntime(dir.filePath(QStringLiteral("app")), env, &searched);
    QVERIFY(!found.isEmpty());
    QCOMPARE(canonical(found), canonical(runtime));
    QVERIFY(searched.contains(QStringLiteral("BRAVO_RUNTIME")));
}

void TestPreview::badOverrideIsAuthoritative() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    // A working install exists, but the user explicitly pointed somewhere else.
    // Silently falling back would run a runtime the user did not choose.
    touch(dir.filePath(QStringLiteral("pf/Bravo/bravo.exe")));

    QProcessEnvironment env;
    const QString bad = dir.filePath(QStringLiteral("missing/bravo.exe"));
    env.insert(QStringLiteral("BRAVO_RUNTIME"), bad);
    env.insert(QStringLiteral("ProgramFiles"), dir.filePath(QStringLiteral("pf")));
    QString searched;
    const QString found = findBravoRuntime(dir.filePath(QStringLiteral("app")), env, &searched);
    QVERIFY(found.isEmpty());
    QVERIFY(searched.contains(QStringLiteral("BRAVO_RUNTIME")));
    QVERIFY(searched.contains(QStringLiteral("not found")));
    QVERIFY(searched.contains(bad));

    // BRAVO_EXE behaves the same way.
    QProcessEnvironment env2;
    env2.insert(QStringLiteral("BRAVO_EXE"), bad);
    QString searched2;
    QVERIFY(findBravoRuntime(dir.filePath(QStringLiteral("app")), env2, &searched2).isEmpty());
    QVERIFY(searched2.contains(QStringLiteral("BRAVO_EXE")));
}

void TestPreview::runtimeBesideApplication() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString app = dir.filePath(QStringLiteral("portable"));
    // Windows paths are case-insensitive, so the first candidate finds this
    // file whatever case it was created with; keep the name exact for the
    // canonical-path comparison.
    const QString runtime = touch(app + QStringLiteral("/bravo.exe"));
    // An install folder copy also exists; the portable folder is preferred.
    touch(dir.filePath(QStringLiteral("pf/Bravo/bravo.exe")));
    QProcessEnvironment env;
    env.insert(QStringLiteral("ProgramFiles"), dir.filePath(QStringLiteral("pf")));

    const QString found = findBravoRuntime(app, env);
    QCOMPARE(canonical(found), canonical(runtime));
}

void TestPreview::runtimeInAppSubfolder() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString app = dir.filePath(QStringLiteral("portable"));
    QDir().mkpath(app);
    const QString runtime = touch(app + QStringLiteral("/runtime/bravo.exe"));
    const QString found = findBravoRuntime(app, QProcessEnvironment());
    QCOMPARE(canonical(found), canonical(runtime));
}

void TestPreview::runtimeFromInstallFolder() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString runtime = touch(dir.filePath(QStringLiteral("pf/Bravo/bravo.exe")));
    QProcessEnvironment env;
    env.insert(QStringLiteral("ProgramFiles"), dir.filePath(QStringLiteral("pf")));

    const QString found = findBravoRuntime(dir.filePath(QStringLiteral("app")), env);
    QCOMPARE(canonical(found), canonical(runtime));
}

void TestPreview::runtimeFromLocalPrograms() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString runtime = touch(dir.filePath(QStringLiteral("local/Programs/Bravo/bravo.exe")));
    QProcessEnvironment env;
    env.insert(QStringLiteral("LOCALAPPDATA"), dir.filePath(QStringLiteral("local")));

    const QString found = findBravoRuntime(dir.filePath(QStringLiteral("app")), env);
    QCOMPARE(canonical(found), canonical(runtime));
}

void TestPreview::runtimeFromPath() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString runtime = touch(dir.filePath(QStringLiteral("tools/bravo.exe")));
    QProcessEnvironment env;
    env.insert(QStringLiteral("PATH"),
               dir.filePath(QStringLiteral("nothing")) + QLatin1Char(';') +
                   dir.filePath(QStringLiteral("tools")));

    const QString found = findBravoRuntime(dir.filePath(QStringLiteral("app")), env);
    QCOMPARE(canonical(found), canonical(runtime));
}

void TestPreview::missingRuntimeListsWhereItLooked() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString app = dir.filePath(QStringLiteral("app"));
    QProcessEnvironment env;
    env.insert(QStringLiteral("ProgramFiles"), dir.filePath(QStringLiteral("pf")));

    QString searched;
    const QString found = findBravoRuntime(app, env, &searched);
    QVERIFY(found.isEmpty());
    QVERIFY2(searched.contains(app + QStringLiteral("/bravo.exe")),
             qPrintable(QStringLiteral("searched list: ") + searched));
    QVERIFY(searched.contains(QStringLiteral("Bravo")));
    QVERIFY(searched.contains(QStringLiteral("PATH")));
}

void TestPreview::parsesSyntaxErrorWithWindowsPath() {
    const QString line =
        QStringLiteral("Bravo: C:\\Games\\space game\\src\\main.es:3:9 - "
                       "oczekiwano nazwy zmiennej po let");
    const ParsedRuntimeLine parsed = parseBravoStderrLine(line);
    QCOMPARE(static_cast<int>(parsed.kind), static_cast<int>(ParsedRuntimeLine::Located));
    QCOMPARE(parsed.line, 3);
    QCOMPARE(parsed.column, 9);
    QCOMPARE(parsed.message, QStringLiteral("oczekiwano nazwy zmiennej po let"));
    QVERIFY(parsed.functionName.isEmpty());
    QCOMPARE(parsed.raw, line);
}

void TestPreview::parsesRuntimeErrorWithFunctionName() {
    const QString line =
        QStringLiteral("Bravo: blad wykonania w draw(): C:\\Games\\space game\\src\\main.es:12:5 "
                       "\u2014 nieznana funkcja \"paly\"");
    const ParsedRuntimeLine parsed = parseBravoStderrLine(line);
    QCOMPARE(static_cast<int>(parsed.kind), static_cast<int>(ParsedRuntimeLine::RuntimeError));
    QCOMPARE(parsed.line, 12);
    QCOMPARE(parsed.column, 5);
    QCOMPARE(parsed.functionName, QStringLiteral("draw"));
    QCOMPARE(parsed.message, QStringLiteral("nieznana funkcja \"paly\""));
}

void TestPreview::parsesLocationFirstRuntimeError() {
    // E2/E3 (Bravo 0.1.2): the runtime puts the location first and the frame
    // callback name inside the message, with the same suggestion text as the
    // Problems panel.
    const QString line =
        QStringLiteral("Bravo: C:\\Games\\space game\\src\\main.es:12:5 "
                       "\u2014 blad wykonania w draw(): nieznana funkcja \"paly\". "
                       "Czy chodzilo o \"play\"?");
    const ParsedRuntimeLine parsed = parseBravoStderrLine(line);
    QCOMPARE(static_cast<int>(parsed.kind), static_cast<int>(ParsedRuntimeLine::RuntimeError));
    QCOMPARE(parsed.line, 12);
    QCOMPARE(parsed.column, 5);
    QCOMPARE(parsed.functionName, QStringLiteral("draw"));
    QCOMPARE(parsed.message,
             QStringLiteral("nieznana funkcja \"paly\". Czy chodzilo o \"play\"?"));
}

void TestPreview::parsesDashesAndPathsWithHyphens() {
    // A Windows path with a hyphen in a folder name is not a message separator.
    const ParsedRuntimeLine hyphen = parseBravoStderrLine(
        QStringLiteral("Bravo: C:\\My-Games\\space\\main.es:4:2 - blad skladni"));
    QCOMPARE(static_cast<int>(hyphen.kind), static_cast<int>(ParsedRuntimeLine::Located));
    QCOMPARE(hyphen.line, 4);
    QCOMPARE(hyphen.column, 2);
    QCOMPARE(hyphen.message, QStringLiteral("blad skladni"));

    // A runtime error reported with an ASCII hyphen (the shot/headless path uses
    // "Bravo: init: ..." style too, here with the wrapper and a hyphen).
    const ParsedRuntimeLine wrapped = parseBravoStderrLine(
        QStringLiteral("Bravo: blad wykonania w update(): /home/pi/game/src/main.es:8:1 - "
                       "dzielenie przez zero"));
    QCOMPARE(static_cast<int>(wrapped.kind),
             static_cast<int>(ParsedRuntimeLine::RuntimeError));
    QCOMPARE(wrapped.functionName, QStringLiteral("update"));
    QCOMPARE(wrapped.line, 8);
    QCOMPARE(wrapped.message, QStringLiteral("dzielenie przez zero"));

    // Top-level runtime error without the function wrapper, em dash.
    const ParsedRuntimeLine plain = parseBravoStderrLine(
        QStringLiteral("Bravo: C:\\x\\main.es:7:1 \u2014 nieznana funkcja \"foo\""));
    QCOMPARE(static_cast<int>(plain.kind), static_cast<int>(ParsedRuntimeLine::Located));
    QCOMPARE(plain.line, 7);
    QCOMPARE(plain.message, QStringLiteral("nieznana funkcja \"foo\""));
}

void TestPreview::otherLinesStayInfo() {
    const ParsedRuntimeLine game = parseBravoStderrLine(
        QStringLiteral("Bravo: gra \"C:\\Games\\space game\\src\\main.es\""));
    QCOMPARE(static_cast<int>(game.kind), static_cast<int>(ParsedRuntimeLine::Info));
    QCOMPARE(game.line, 0);
    QCOMPARE(game.message, QStringLiteral("gra \"C:\\Games\\space game\\src\\main.es\""));

    const ParsedRuntimeLine missing = parseBravoStderrLine(
        QStringLiteral("Bravo: nie udalo sie wczytac pliku: C:\\x\\y.es"));
    QCOMPARE(static_cast<int>(missing.kind), static_cast<int>(ParsedRuntimeLine::Info));
    QCOMPARE(missing.line, 0);

    const ParsedRuntimeLine plain = parseBravoStderrLine(QStringLiteral("some other output"));
    QCOMPARE(static_cast<int>(plain.kind), static_cast<int>(ParsedRuntimeLine::Info));
    QCOMPARE(plain.raw, QStringLiteral("some other output"));

    const ParsedRuntimeLine empty = parseBravoStderrLine(QStringLiteral("   "));
    QCOMPARE(static_cast<int>(empty.kind), static_cast<int>(ParsedRuntimeLine::Info));
    QVERIFY(empty.raw.isEmpty());

    const ParsedRuntimeLine bare = parseBravoStderrLine(QStringLiteral("Bravo:"));
    QCOMPARE(static_cast<int>(bare.kind), static_cast<int>(ParsedRuntimeLine::Info));
}

QTEST_MAIN(TestPreview)
#include "test_preview.moc"
