#include <QtTest>

#include <QDir>
#include <QFile>
#include <QSettings>
#include <QTemporaryDir>

#include "bravoge/project/app_settings.h"
#include "bravoge/project/cli.h"
#include "bravoge/project/crash_log.h"
#include "bravoge/project/easyscript_lint.h"
#include "bravoge/project/extras.h"
#include "bravoge/project/file_watch.h"
#include "bravoge/project/project.h"
#include "bravoge/project/template_writer.h"
#include "bravoge/ui/theme.h"

using namespace bravoge;

namespace {

bool hasError(const QVector<Diagnostic> &d) {
    for (const Diagnostic &x : d)
        if (x.severity == Diagnostic::Error) return true;
    return false;
}

} // namespace

class TestFeatures : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup();

    void appSettingsRoundTrip();
    void appSettingsRejectsBadScale();
    void contrastReportPassesBothPalettes();
    void colourBlindPaletteSwitchesTheme();
    void crashMarkerLifecycle();
    void crashReportFile();
    void fingerprintDetectsExternalChanges();
    void cliVersionAndHelp();
    void cliValidate();
    void templatesAreDistinctAndValid();
    void createProjectWithTemplate();
};

void TestFeatures::initTestCase() {
    // Keep the test's QSettings separate from a real BravoGE install.
    QCoreApplication::setOrganizationName(QStringLiteral("Moron Bytes Test"));
    QCoreApplication::setOrganizationDomain(QStringLiteral("test.moronbytes.dev"));
    QCoreApplication::setApplicationName(QStringLiteral("BravoGE Test"));
}

void TestFeatures::init() { QSettings().clear(); }

void TestFeatures::cleanup() {
    Theme::setColourBlindSafe(false);
    setCrashStateDir(QString());
}

void TestFeatures::appSettingsRoundTrip() {
    AppSettings s;
    s.runtimePath = QStringLiteral("C:/Games/Bravo/bravo.exe");
    s.uiScalePercent = 150;
    s.colourBlindSafe = true;
    saveAppSettings(s);
    const AppSettings loaded = loadAppSettings();
    QCOMPARE(loaded.runtimePath, s.runtimePath);
    QCOMPARE(loaded.uiScalePercent, 150);
    QCOMPARE(loaded.colourBlindSafe, true);
    QCOMPARE(scaleFactorEnvironment(100), QStringLiteral("1"));
    QCOMPARE(scaleFactorEnvironment(125), QStringLiteral("1.25"));
    QCOMPARE(scaleFactorEnvironment(150), QStringLiteral("1.5"));
    QVERIFY(AppSettings::isValidScale(100));
    QVERIFY(AppSettings::isValidScale(125));
    QVERIFY(AppSettings::isValidScale(150));
    QVERIFY(!AppSettings::isValidScale(110));
    QVERIFY(!AppSettings::isValidScale(0));
}

void TestFeatures::appSettingsRejectsBadScale() {
    AppSettings s;
    s.uiScalePercent = 137;
    saveAppSettings(s);
    // An invalid stored scale falls back to 100 rather than breaking startup.
    const AppSettings loaded = loadAppSettings();
    QVERIFY(AppSettings::isValidScale(loaded.uiScalePercent));
}

void TestFeatures::contrastReportPassesBothPalettes() {
    for (bool cb : {false, true}) {
        QString details;
        QVERIFY2(contrastReportPasses(cb, &details), qPrintable(details));
        const QString report = contrastReport(cb);
        QVERIFY(report.contains(QStringLiteral("PASS")));
        QVERIFY(report.contains(QStringLiteral("4.5")));
        QVERIFY(!report.contains(QStringLiteral("FAIL")));
    }
    QVERIFY(contrastRatio(QColor(Qt::black), QColor(Qt::white)) > 20.9);
    QCOMPARE(contrastRatio(QColor(Qt::white), QColor(Qt::white)), 1.0);

    // The colour-blind-safe palette actually changes the state colours.
    const ColourPalette normal = colourPalette(false);
    const ColourPalette safe = colourPalette(true);
    QCOMPARE(normal.lime.name(), QStringLiteral("#b7f34c"));
    QVERIFY(safe.lime != normal.lime);
    QVERIFY(safe.pink != normal.pink);
    QVERIFY(safe.error != normal.error);
    QCOMPARE(safe.bg, normal.bg);
    QCOMPARE(safe.text, normal.text);
}

void TestFeatures::colourBlindPaletteSwitchesTheme() {
    Theme::setColourBlindSafe(false);
    const QColor normalLime = Theme::Lime();
    QCOMPARE(Theme::Lime().name(), QStringLiteral("#b7f34c"));
    const QString normalQss = Theme::styleSheet();
    Theme::setColourBlindSafe(true);
    QVERIFY(Theme::colourBlindSafe());
    QVERIFY(Theme::Lime() != normalLime);
    QVERIFY(Theme::styleSheet() != normalQss);
    Theme::setColourBlindSafe(false);
    QCOMPARE(Theme::Lime().name(), QStringLiteral("#b7f34c"));
    QCOMPARE(Theme::styleSheet(), normalQss);
}

void TestFeatures::crashMarkerLifecycle() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    setCrashStateDir(dir.filePath(QStringLiteral("crash")));
    QString report;
    QVERIFY(!takePendingCrash(&report));

    beginSession(QStringLiteral("0.3.0"));
    QVERIFY(QFileInfo::exists(crashMarkerPath()));
    // A clean shutdown leaves nothing to report.
    endSessionClean();
    QVERIFY(!QFileInfo::exists(crashMarkerPath()));
    QVERIFY(!takePendingCrash(&report));

    // Simulate a session that crashed: the marker still says CRASH.
    QVERIFY(QDir().mkpath(crashStateDir()));
    QFile marker(crashMarkerPath());
    QVERIFY(marker.open(QIODevice::WriteOnly));
    marker.write("CRASH\nsignal=11\n");
    marker.close();
    QVERIFY(takePendingCrash(&report));
    QVERIFY(report.contains(QStringLiteral("unexpectedly")));
    QVERIFY(report.contains(QStringLiteral("signal=11")));
    // Only shown once.
    QVERIFY(!takePendingCrash(&report));
}

void TestFeatures::crashReportFile() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    setCrashStateDir(dir.filePath(QStringLiteral("crash")));
    QString path;
    QString error;
    QVERIFY2(writeCrashReport(QStringLiteral("Test Problem"), QStringLiteral("details here"),
                              &path, &error),
             qPrintable(error));
    QVERIFY(QFileInfo::exists(path));
    QFile f(path);
    QVERIFY(f.open(QIODevice::ReadOnly));
    const QString text = QString::fromUtf8(f.readAll());
    QVERIFY(text.contains(QStringLiteral("Test Problem")));
    QVERIFY(text.contains(QStringLiteral("details here")));
}

void TestFeatures::fingerprintDetectsExternalChanges() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const ProjectStore::Result created = ProjectStore::create(dir.filePath(QStringLiteral("g")),
                                                              QStringLiteral("Watch Me"));
    QVERIFY2(created.ok, qPrintable(created.error));
    const Project &project = created.project;

    const QMap<QString, QString> before = fingerprintProject(project);
    QVERIFY(before.contains(QStringLiteral("src/main.es")));
    QVERIFY(before.contains(QStringLiteral("bravo.project.json")));
    QVERIFY(diffFingerprints(before, fingerprintProject(project)).isEmpty());

    // External editor changes the script.
    QString script;
    QString error;
    QVERIFY(ProjectStore::readScript(project, &script, &error));
    QFile scriptFile(project.entryAbsolutePath());
    QVERIFY(scriptFile.open(QIODevice::Append));
    scriptFile.write("\n# edited outside BravoGE\n");
    scriptFile.close();
    QStringList diff = diffFingerprints(before, fingerprintProject(project));
    QCOMPARE(diff, QStringList({QStringLiteral("changed: src/main.es")}));

    // External editor adds rooms.json.
    QFile rooms(roomsFilePath(project));
    QVERIFY(rooms.open(QIODevice::WriteOnly));
    rooms.write("{}");
    rooms.close();
    const QMap<QString, QString> mid = fingerprintProject(project);
    diff = diffFingerprints(before, mid);
    QVERIFY(diff.contains(QStringLiteral("changed: src/main.es")));
    QVERIFY(diff.contains(QStringLiteral("added: rooms.json")));

    // Removing the file shows up as "removed".
    QVERIFY(QFile::remove(roomsFilePath(project)));
    diff = diffFingerprints(mid, fingerprintProject(project));
    QCOMPARE(diff, QStringList({QStringLiteral("removed: rooms.json")}));
}

void TestFeatures::cliVersionAndHelp() {
    CliResult r = runCliCommand({QStringLiteral("--version")});
    QVERIFY(r.handled);
    QCOMPARE(r.exitCode, 0);
    QVERIFY(r.out.contains(QStringLiteral("BravoGE")));
    QVERIFY(r.out.contains(QString::fromLatin1(BRAVOGE_VERSION)));

    r = runCliCommand({QStringLiteral("--help")});
    QVERIFY(r.handled);
    QCOMPARE(r.exitCode, 0);
    QVERIFY(r.out.contains(QStringLiteral("--validate")));
    QVERIFY(r.out.contains(QStringLiteral("--scale")));

    r = runCliCommand({QStringLiteral("some/folder")});
    QVERIFY(!r.handled);
    r = runCliCommand({QStringLiteral("--scale"), QStringLiteral("150")});
    QVERIFY(!r.handled);
}

void TestFeatures::cliValidate() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const ProjectStore::Result created = ProjectStore::create(dir.filePath(QStringLiteral("g")),
                                                              QStringLiteral("Cli Check"));
    QVERIFY2(created.ok, qPrintable(created.error));

    CliResult r = runCliCommand({QStringLiteral("--validate"), created.project.rootPath});
    QVERIFY(r.handled);
    QVERIFY2(r.exitCode == 0, qPrintable(r.out + r.err));
    QVERIFY(r.out.contains(QStringLiteral("OK:")));
    QVERIFY(r.out.contains(QStringLiteral("Cli Check")));

    // The manifest path works as well.
    r = runCliCommand({QStringLiteral("--validate"), created.project.manifestPath()});
    QVERIFY(r.handled);
    QCOMPARE(r.exitCode, 0);

    // A missing path is a usage error (exit 2).
    r = runCliCommand({QStringLiteral("--validate"), dir.filePath(QStringLiteral("missing"))});
    QVERIFY(r.handled);
    QCOMPARE(r.exitCode, 2);
    QVERIFY(!r.err.isEmpty());
    r = runCliCommand({QStringLiteral("--validate")});
    QVERIFY(r.handled);
    QCOMPARE(r.exitCode, 2);

    // A broken script is reported with exit 1.
    Project editable = created.project;
    const ProjectStore::Result saved =
        ProjectStore::saveScript(editable, QStringLiteral("let x = (\n"));
    QVERIFY2(saved.ok, qPrintable(saved.error));
    r = runCliCommand({QStringLiteral("--validate"), created.project.rootPath});
    QVERIFY(r.handled);
    QCOMPARE(r.exitCode, 1);
    QVERIFY(r.out.contains(QStringLiteral("FAILED")));
    QVERIFY(r.out.contains(QStringLiteral("src/main.es")));
}

void TestFeatures::templatesAreDistinctAndValid() {
    const QVector<TemplateWriter::TemplateInfo> list = TemplateWriter::templates();
    QVERIFY(list.size() >= 3);
    QSet<QString> ids;
    QStringList titles;
    for (const TemplateWriter::TemplateInfo &info : list) {
        QVERIFY(!info.id.isEmpty());
        QVERIFY(!info.title.isEmpty());
        QVERIFY(!info.summary.isEmpty());
        QVERIFY2(!ids.contains(info.id), qPrintable(info.id));
        ids.insert(info.id);
        titles << info.title;
    }
    QVERIFY(ids.contains(QStringLiteral("starter")));
    QVERIFY(ids.contains(QStringLiteral("dodge")));
    QVERIFY(ids.contains(QStringLiteral("empty")));

    for (const QString &id : ids) {
        const QString script = TemplateWriter::scriptForTemplate(id);
        QVERIFY(!script.trimmed().isEmpty());
        const QVector<Diagnostic> diags = lintEasyScript(script);
        QVERIFY2(!hasError(diags), qPrintable(id + QStringLiteral(": ") +
                                              (diags.isEmpty() ? QString() : diags.first().message)));
        bool hasMain = false;
        for (const TemplateWriter::File &f : TemplateWriter::templateFiles(id, QStringLiteral("Demo"),
                                                                            QStringLiteral("demo"))) {
            if (f.relativePath == QLatin1String("src/main.es")) {
                hasMain = true;
                QCOMPARE(f.content, script);
            }
        }
        QVERIFY2(hasMain, qPrintable(id));
    }
    // The dodge template is a complete playable game, not a stub.
    const QString dodge = TemplateWriter::scriptForTemplate(QStringLiteral("dodge"));
    QVERIFY(dodge.contains(QStringLiteral("random(")));
    QVERIFY(dodge.contains(QStringLiteral("draw()")) || dodge.contains(QStringLiteral("function draw")));
    QVERIFY(dodge.contains(QStringLiteral("score")));
}

void TestFeatures::createProjectWithTemplate() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString base = dir.filePath(QStringLiteral("templates"));
    QVERIFY(QDir().mkpath(base));

    for (const QString &id : {QStringLiteral("starter"), QStringLiteral("dodge"),
                              QStringLiteral("empty")}) {
        const ProjectStore::Result r = ProjectStore::create(
            QDir(base).filePath(QStringLiteral("game_") + id), QStringLiteral("Game ") + id, id);
        QVERIFY2(r.ok, qPrintable(r.error));
        QString script;
        QString error;
        QVERIFY(ProjectStore::readScript(r.project, &script, &error));
        QCOMPARE(script, TemplateWriter::scriptForTemplate(id));
        // The created project opens again and validates.
        const ProjectStore::Result reopened = ProjectStore::open(r.project.rootPath);
        QVERIFY2(reopened.ok, qPrintable(reopened.error));
    }

    const ProjectStore::Result bad = ProjectStore::create(
        QDir(base).filePath(QStringLiteral("game_unknown")), QStringLiteral("Unknown"), QStringLiteral("nope"));
    QVERIFY(!bad.ok);
    QVERIFY2(bad.error.contains(QStringLiteral("Unknown game template")), qPrintable(bad.error));

    // Empty template id means the starter template (older 0.2.1 behaviour).
    const ProjectStore::Result def = ProjectStore::create(
        QDir(base).filePath(QStringLiteral("game_default")), QStringLiteral("Default"));
    QVERIFY2(def.ok, qPrintable(def.error));
    QString script;
    QString error;
    QVERIFY(ProjectStore::readScript(def.project, &script, &error));
    QCOMPARE(script, TemplateWriter::scriptForTemplate(QStringLiteral("starter")));
}

QTEST_MAIN(TestFeatures)
#include "test_features.moc"
