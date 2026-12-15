#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QtTest>

#include "bravoge/project/project.h"
#include "bravoge/project/recent_projects.h"

using namespace bravoge;

namespace {

QString readAll(const QString &path) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return QString();
    return QString::fromUtf8(f.readAll());
}

} // namespace

class TestProject : public QObject {
    Q_OBJECT

private slots:
    void paletteDefaultsMatchRuntime();
    void paletteRoundTrip();
    void paletteRejectsInvalid();

    void slugify();
    void validateName_data();
    void validateName();

    void createWritesTemplate();
    void createNeverOverwrites();
    void createRejectsBadInput();

    void loadRejectsWrongFormat();
    void loadRejectsFutureVersion();
    void loadRejectsMissingEntry();
    void loadRejectsPathEscape();
    void loadKeepsPreviousProjectOnFailure();

    void saveScriptAndManifest();
    void resolveInside();

    void recentPrunesDeletedProjects();
    void recentRejectsNonProject();
    void recentCapsEntries();
};

void TestProject::paletteDefaultsMatchRuntime() {
    const Palette p = Palette::defaultPalette();
    QCOMPARE(p.colors.size(), 16);
    // Same first four entries as Bravo's runtime palette and brand guide.
    QCOMPARE(p.colors.at(0).name(), QStringLiteral("#171a21"));
    QCOMPARE(p.colors.at(1).name(), QStringLiteral("#f1ebdd"));
    QCOMPARE(p.colors.at(2).name(), QStringLiteral("#b7f34c"));
    QCOMPARE(p.colors.at(3).name(), QStringLiteral("#ff5c8d"));
    QCOMPARE(p.colors.at(15).name(), QStringLiteral("#000000"));
}

void TestProject::paletteRoundTrip() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("palette.json"));

    Palette p;
    p.colors = {QColor(QStringLiteral("#112233")), QColor(QStringLiteral("#aabbcc"))};
    QString error;
    QVERIFY2(p.save(path, &error), qPrintable(error));

    const Palette back = Palette::load(path, &error);
    QCOMPARE(back.colors.size(), 2);
    QCOMPARE(back.colors.at(0), QColor(QStringLiteral("#112233")));
    QCOMPARE(back.colors.at(1), QColor(QStringLiteral("#aabbcc")));
}

void TestProject::paletteRejectsInvalid() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    Palette tooMany;
    for (int i = 0; i < 257; ++i) tooMany.colors.append(Qt::white);
    QString reason;
    QVERIFY(!tooMany.isValid(&reason));
    QVERIFY(!reason.isEmpty());

    const QString bad = dir.filePath(QStringLiteral("bad.json"));
    QFile f(bad);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write("{\"colors\": [\"#zzzzzz\"]}");
    f.close();
    QString error;
    const Palette loaded = Palette::load(bad, &error);
    QVERIFY(loaded.colors.isEmpty());
    QVERIFY(!error.isEmpty());

    const QString notJson = dir.filePath(QStringLiteral("nope.json"));
    QFile g(notJson);
    QVERIFY(g.open(QIODevice::WriteOnly));
    g.write("{");
    g.close();
    QVERIFY(Palette::load(notJson, &error).colors.isEmpty());
    QVERIFY(!error.isEmpty());
}

void TestProject::slugify() {
    QCOMPARE(Project::slugify(QStringLiteral("My Game")), QStringLiteral("my-game"));
    QCOMPARE(Project::slugify(QStringLiteral("  Super--Gra!  ")), QStringLiteral("super-gra"));
    QCOMPARE(Project::slugify(QStringLiteral("!!!")), QStringLiteral("my-game"));
    QCOMPARE(Project::slugify(QStringLiteral("Rok 2077")), QStringLiteral("rok-2077"));
}

void TestProject::validateName_data() {
    QTest::addColumn<QString>("name");
    QTest::addColumn<bool>("ok");

    QTest::newRow("plain") << QStringLiteral("Moja gra") << true;
    QTest::newRow("empty") << QString() << false;
    QTest::newRow("spaces") << QStringLiteral("   ") << false;
    QTest::newRow("slash") << QStringLiteral("a/b") << false;
    QTest::newRow("colon") << QStringLiteral("a:b") << false;
    QTest::newRow("trailing dot") << QStringLiteral("gra.") << false;
    QTest::newRow("too long") << QString(65, QLatin1Char('a')) << false;
    QTest::newRow("pl letters ok") << QStringLiteral("Zolw i Lis") << true;
}

void TestProject::validateName() {
    QFETCH(QString, name);
    QFETCH(bool, ok);
    QString reason;
    QCOMPARE(Project::validateName(name, &reason), ok);
    if (!ok) QVERIFY(!reason.isEmpty());
}

void TestProject::createWritesTemplate() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString folder = dir.filePath(QStringLiteral("my-game"));

    const ProjectStore::Result r = ProjectStore::create(folder, QStringLiteral("My Game"));
    QVERIFY2(r.ok, qPrintable(r.error));
    QCOMPARE(r.project.name, QStringLiteral("My Game"));
    QCOMPARE(r.project.slug, QStringLiteral("my-game"));
    QCOMPARE(r.project.rootPath, QDir(folder).absolutePath());

    QVERIFY(QFileInfo::exists(folder + QStringLiteral("/bravo.project.json")));
    QVERIFY(QFileInfo::exists(folder + QStringLiteral("/src/main.es")));
    QVERIFY(QFileInfo::exists(folder + QStringLiteral("/assets/palette.json")));
    QVERIFY(QFileInfo::exists(folder + QStringLiteral("/assets/sprites")));
    QVERIFY(QFileInfo::exists(folder + QStringLiteral("/exports")));

    // Palette: 16 brand colours.
    const Palette pal = Palette::load(folder + QStringLiteral("/assets/palette.json"), nullptr);
    QCOMPARE(pal.colors.size(), 16);

    // Manifest is the documented format.
    const QJsonObject manifest = QJsonDocument::fromJson(
        readAll(folder + QStringLiteral("/bravo.project.json")).toUtf8()).object();
    QCOMPARE(manifest.value(QStringLiteral("format")).toString(),
             QStringLiteral("bravoge-project"));
    QCOMPARE(manifest.value(QStringLiteral("format_version")).toInt(), 1);
    QCOMPARE(manifest.value(QStringLiteral("entry")).toString(),
             QStringLiteral("src/main.es"));
    QCOMPARE(manifest.value(QStringLiteral("assets")).toObject()
                 .value(QStringLiteral("palette")).toString(),
             QStringLiteral("assets/palette.json"));

    // Starter script is non-empty ASCII EasyScript with the three hooks.
    const QString script = readAll(folder + QStringLiteral("/src/main.es"));
    for (const QChar c : script) QVERIFY(c.unicode() < 128);
    QVERIFY(script.contains(QStringLiteral("function init()")));
    QVERIFY(script.contains(QStringLiteral("function update(dt)")));
    QVERIFY(script.contains(QStringLiteral("function draw()")));

    // And the folder opens again as a project.
    const ProjectStore::Result reopened = ProjectStore::open(folder);
    QVERIFY2(reopened.ok, qPrintable(reopened.error));
    QCOMPARE(reopened.project.name, QStringLiteral("My Game"));
}

void TestProject::createNeverOverwrites() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString folder = dir.filePath(QStringLiteral("game"));

    QVERIFY(ProjectStore::create(folder, QStringLiteral("Game")).ok);

    // Change the script, then try to create again: the file must survive and
    // the error must say what is in the way.
    const QString scriptPath = folder + QStringLiteral("/src/main.es");
    QFile f(scriptPath);
    QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
    f.write("# my code\n");
    f.close();

    const ProjectStore::Result second = ProjectStore::create(folder, QStringLiteral("Game"));
    QVERIFY(!second.ok);
    QVERIFY(!second.details.isEmpty());
    QVERIFY(second.details.contains(QStringLiteral("bravo.project.json")));
    QCOMPARE(readAll(scriptPath), QStringLiteral("# my code\n"));
}

void TestProject::createRejectsBadInput() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    QString reason;
    QVERIFY(!Project::validateName(QStringLiteral("a/b"), &reason));
    QVERIFY(!ProjectStore::create(dir.filePath(QStringLiteral("x")), QStringLiteral("a/b")).ok);
    QVERIFY(!ProjectStore::create(QString(), QStringLiteral("Game")).ok);

    // A regular file where the project folder should be.
    const QString filePath = dir.filePath(QStringLiteral("file"));
    QFile f(filePath);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write("x");
    f.close();
    const ProjectStore::Result r = ProjectStore::create(filePath, QStringLiteral("Game"));
    QVERIFY(!r.ok);
    QVERIFY(!r.error.isEmpty());
}

void TestProject::loadRejectsWrongFormat() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString manifest = dir.filePath(QStringLiteral("bravo.project.json"));
    QFile f(manifest);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write("{\"format\": \"something-else\", \"format_version\": 1}");
    f.close();

    QString error;
    Project p;
    QVERIFY(!p.load(manifest, &error));
    QVERIFY(!error.isEmpty());
    QVERIFY(!p.isOpen());
}

void TestProject::loadRejectsFutureVersion() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString folder = dir.filePath(QStringLiteral("game"));
    QVERIFY(ProjectStore::create(folder, QStringLiteral("Game")).ok);

    const QString manifest = folder + QStringLiteral("/bravo.project.json");
    QFile f(manifest);
    QVERIFY(f.open(QIODevice::ReadOnly));
    QJsonObject o = QJsonDocument::fromJson(f.readAll()).object();
    f.close();
    o.insert(QStringLiteral("format_version"), 99);
    QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
    f.write(QJsonDocument(o).toJson());
    f.close();

    QString error;
    Project p;
    QVERIFY(!p.load(manifest, &error));
    QVERIFY(error.contains(QStringLiteral("99")));
}

void TestProject::loadRejectsMissingEntry() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString folder = dir.filePath(QStringLiteral("game"));
    QVERIFY(ProjectStore::create(folder, QStringLiteral("Game")).ok);

    QVERIFY(QFile::remove(folder + QStringLiteral("/src/main.es")));

    const ProjectStore::Result r = ProjectStore::open(folder);
    QVERIFY(!r.ok);
    QVERIFY(r.error.contains(QStringLiteral("src/main.es")));
}

void TestProject::loadRejectsPathEscape() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString folder = dir.filePath(QStringLiteral("game"));
    QVERIFY(ProjectStore::create(folder, QStringLiteral("Game")).ok);

    // Put a real file outside the project, then point entry at it.
    QTemporaryDir outside;
    QVERIFY(outside.isValid());
    QFile out(outside.filePath(QStringLiteral("main.es")));
    QVERIFY(out.open(QIODevice::WriteOnly));
    out.write("function draw() {}\n");
    out.close();

    const QString manifest = folder + QStringLiteral("/bravo.project.json");
    QFile f(manifest);
    QVERIFY(f.open(QIODevice::ReadOnly));
    QJsonObject o = QJsonDocument::fromJson(f.readAll()).object();
    f.close();
    o.insert(QStringLiteral("entry"), QStringLiteral("../") + QFileInfo(outside.path()).fileName() +
                                          QStringLiteral("/main.es"));
    QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
    f.write(QJsonDocument(o).toJson());
    f.close();

    Project p;
    QString error;
    QVERIFY(!p.load(manifest, &error));
    QVERIFY(error.contains(QStringLiteral("outside the project folder")));
}

void TestProject::loadKeepsPreviousProjectOnFailure() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString good = dir.filePath(QStringLiteral("good"));
    QVERIFY(ProjectStore::create(good, QStringLiteral("Good Game")).ok);

    const QString bad = dir.filePath(QStringLiteral("bad"));
    QVERIFY(QDir().mkpath(bad));
    QFile f(bad + QStringLiteral("/bravo.project.json"));
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write("{ nie json");
    f.close();

    Project current = ProjectStore::open(good).project;
    const Project snapshot = current;

    // The store returns a fresh project, so a failed open cannot touch the
    // caller's project - this is what MainWindow relies on.
    const ProjectStore::Result r = ProjectStore::open(bad);
    QVERIFY(!r.ok);
    QCOMPARE(current.name, snapshot.name);
    QCOMPARE(current.rootPath, snapshot.rootPath);
}

void TestProject::saveScriptAndManifest() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString folder = dir.filePath(QStringLiteral("game"));
    ProjectStore::Result r = ProjectStore::create(folder, QStringLiteral("Game"));
    QVERIFY2(r.ok, qPrintable(r.error));

    Project project = r.project;
    project.name = QStringLiteral("New Name");
    const QString newScript = QStringLiteral("function draw() {\n    clear(1)\n}\n");

    QVERIFY(ProjectStore::saveScript(project, newScript).ok);
    QVERIFY(ProjectStore::save(project).ok);

    QString text;
    QString error;
    QVERIFY(ProjectStore::readScript(project, &text, &error));
    QCOMPARE(text, newScript);

    const ProjectStore::Result reopened = ProjectStore::open(folder);
    QVERIFY2(reopened.ok, qPrintable(reopened.error));
    QCOMPARE(reopened.project.name, QStringLiteral("New Name"));
    QVERIFY(ProjectStore::readScript(reopened.project, &text, &error));
    QCOMPARE(text, newScript);
}

void TestProject::resolveInside() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    Project p;
    p.rootPath = dir.path();

    QVERIFY(!p.resolveInside(QStringLiteral("src/main.es")).isEmpty());
    QVERIFY(p.resolveInside(QStringLiteral("../main.es")).isEmpty());
    QVERIFY(p.resolveInside(QStringLiteral("../../x")).isEmpty());
    QVERIFY(p.resolveInside(QStringLiteral("src/../../x")).isEmpty());
}

void TestProject::recentPrunesDeletedProjects() {
    QTemporaryDir work;
    QTemporaryDir settingsDir;
    QVERIFY(work.isValid() && settingsDir.isValid());
    const QString ini = settingsDir.filePath(QStringLiteral("recent.ini"));

    const QString a = work.filePath(QStringLiteral("a"));
    const QString b = work.filePath(QStringLiteral("b"));
    QVERIFY(ProjectStore::create(a, QStringLiteral("A")).ok);
    QVERIFY(ProjectStore::create(b, QStringLiteral("B")).ok);

    RecentProjects recent(ini);
    QVERIFY(recent.add(a));
    QVERIFY(recent.add(b));
    QCOMPARE(recent.list(), QStringList({QDir(b).absolutePath(), QDir(a).absolutePath()}));

    // Delete one project on disk: the list must shrink, not crash.
    QVERIFY(QDir(a).removeRecursively());
    QCOMPARE(recent.list(), QStringList({QDir(b).absolutePath()}));

    QVERIFY(recent.add(b)); // re-adding moves to the top, no duplicates
    QCOMPARE(recent.list().size(), 1);
}

void TestProject::recentRejectsNonProject() {
    QTemporaryDir work;
    QTemporaryDir settingsDir;
    QVERIFY(work.isValid() && settingsDir.isValid());

    RecentProjects recent(settingsDir.filePath(QStringLiteral("recent.ini")));
    QVERIFY(!recent.add(work.path()));
    QVERIFY(!recent.add(QString()));
    QVERIFY(recent.list().isEmpty());
}

void TestProject::recentCapsEntries() {
    QTemporaryDir work;
    QTemporaryDir settingsDir;
    QVERIFY(work.isValid() && settingsDir.isValid());

    RecentProjects recent(settingsDir.filePath(QStringLiteral("recent.ini")));
    for (int i = 0; i < RecentProjects::kMaxEntries + 3; ++i) {
        const QString folder = work.filePath(QStringLiteral("p%1").arg(i));
        QVERIFY(ProjectStore::create(folder, QStringLiteral("Game %1").arg(i)).ok);
        QVERIFY(recent.add(folder));
    }
    const QStringList list = recent.list();
    QCOMPARE(list.size(), RecentProjects::kMaxEntries);
    // Newest first.
    QCOMPARE(list.first(),
             QDir(work.filePath(QStringLiteral("p%1").arg(RecentProjects::kMaxEntries + 2)))
                 .absolutePath());
}

QTEST_MAIN(TestProject)
#include "test_project.moc"
