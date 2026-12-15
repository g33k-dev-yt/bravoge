#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QtTest>

#include "bravoge/project/assets.h"
#include "bravoge/project/project.h"
#include "bravoge/project/recovery.h"

using namespace bravoge;

namespace {

bool writeFile(const QString &path, const QByteArray &bytes) {
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) return false;
    return f.write(bytes) == bytes.size();
}

RecoveryState stateFromProject(const Project &project) {
    RecoveryState s;
    s.savedAt = QDateTime::currentDateTimeUtc();
    QString error;
    ProjectStore::readScript(project, &s.script, &error);
    s.script += QStringLiteral("# autosaved edit\n");
    SpriteDocument doc;
    Palette palette;
    if (loadSpriteDocument(project, &doc, &palette, &error)) {
        s.hasSprites = true;
        s.spritePng = encodeIndexedPng(doc.width, doc.height, doc.pixels, palette.colors);
        s.spriteJson = spriteJsonText(doc);
        s.palette = palette.colors;
    }
    return s;
}

} // namespace

class TestRecovery : public QObject {
    Q_OBJECT

private slots:
    void roundTripAndLocation();
    void differsFromProjectAndDetectsChanges();
    void detectsSpritePaletteAndMapChanges();
    void rejectsBrokenRecoveryFiles_data();
    void rejectsBrokenRecoveryFiles();
    void removeCleansUp();
};

void TestRecovery::roundTripAndLocation() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const ProjectStore::Result r = ProjectStore::create(dir.filePath(QStringLiteral("game")),
                                                         QStringLiteral("Recovery Test"));
    QVERIFY2(r.ok, qPrintable(r.error));
    const Project &project = r.project;

    QVERIFY(!recoveryExists(project));
    QVERIFY(recoveryFilePath(project).endsWith(QStringLiteral("/.bravoge/recovery.json")));

    RecoveryState state = stateFromProject(project);
    RecoveryMap map;
    map.stem = QStringLiteral("garden");
    map.json = QStringLiteral("{\"name\":\"Garden\"}");
    state.maps.append(map);

    QString error;
    QVERIFY2(writeRecovery(project, state, &error), qPrintable(error));
    QVERIFY(recoveryExists(project));
    // The script on disk was not touched by the autosave copy.
    QVERIFY(!recoveryDiffersFromProject(project, state, nullptr, nullptr) == false);

    RecoveryState loaded;
    QVERIFY2(readRecovery(project, &loaded, &error), qPrintable(error));
    QCOMPARE(loaded.script, state.script);
    QCOMPARE(loaded.hasSprites, true);
    QCOMPARE(loaded.spritePng, state.spritePng);
    QCOMPARE(loaded.spriteJson, state.spriteJson);
    QCOMPARE(loaded.palette.size(), state.palette.size());
    QCOMPARE(loaded.palette.at(2).name(), state.palette.at(2).name());
    QCOMPARE(loaded.maps.size(), 1);
    QCOMPARE(loaded.maps.at(0).stem, QStringLiteral("garden"));
    QCOMPARE(loaded.maps.at(0).json, map.json);
    QVERIFY(loaded.savedAt.isValid());
}

void TestRecovery::differsFromProjectAndDetectsChanges() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const ProjectStore::Result r = ProjectStore::create(dir.filePath(QStringLiteral("game")),
                                                         QStringLiteral("Diff Test"));
    QVERIFY2(r.ok, qPrintable(r.error));
    const Project &project = r.project;

    QString error;
    RecoveryState state = stateFromProject(project);
    QVERIFY2(writeRecovery(project, state, &error), qPrintable(error));

    QString summary;
    QVERIFY(recoveryDiffersFromProject(project, state, &summary, &error));
    QCOMPARE(summary, QStringLiteral("src/main.es"));

    // Once the script is saved, the recovery copy matches the disk and is stale.
    Project copy = project;
    const ProjectStore::Result saved = ProjectStore::saveScript(copy, state.script);
    QVERIFY2(saved.ok, qPrintable(saved.error));
    QVERIFY(!recoveryDiffersFromProject(project, state, &summary, &error));
    QVERIFY(summary.isEmpty());
}

void TestRecovery::detectsSpritePaletteAndMapChanges() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const ProjectStore::Result r = ProjectStore::create(dir.filePath(QStringLiteral("game")),
                                                         QStringLiteral("Asset Diff"));
    QVERIFY2(r.ok, qPrintable(r.error));
    const Project &project = r.project;

    RecoveryState state = stateFromProject(project);
    // Make the script match, so only asset differences remain.
    Project copy = project;
    QVERIFY(ProjectStore::saveScript(copy, state.script).ok);
    ProjectStore::Result fresh = ProjectStore::open(project.rootPath);
    QVERIFY(fresh.ok);
    const Project &reopened = fresh.project;

    QString error, summary;
    QVERIFY(!recoveryDiffersFromProject(reopened, state, &summary, &error));

    // A changed sprite PNG is noticed.
    RecoveryState spriteChanged = state;
    spriteChanged.spritePng.append('\0');
    QVERIFY(recoveryDiffersFromProject(reopened, spriteChanged, &summary, &error));
    QVERIFY2(summary.contains(QStringLiteral("sprites")), qPrintable(summary));

    // A changed palette slot is noticed.
    RecoveryState paletteChanged = state;
    paletteChanged.palette[3] = QColor(QStringLiteral("#123456"));
    QVERIFY(recoveryDiffersFromProject(reopened, paletteChanged, &summary, &error));
    QVERIFY2(summary.contains(QStringLiteral("palette")), qPrintable(summary));

    // A dirty map that is not on disk yet is noticed.
    RecoveryState mapChanged = state;
    RecoveryMap m;
    m.stem = QStringLiteral("cave");
    m.json = QStringLiteral("{\"name\":\"Cave\"}");
    mapChanged.maps.append(m);
    QVERIFY(recoveryDiffersFromProject(reopened, mapChanged, &summary, &error));
    QVERIFY2(summary.contains(QStringLiteral("maps/cave")), qPrintable(summary));

    // When the map exists with the very same text, it is no longer a difference.
    QVERIFY(writeFile(reopened.resolveInside(QStringLiteral("assets/maps/cave.json")), m.json.toUtf8()));
    QVERIFY(!recoveryDiffersFromProject(reopened, mapChanged, &summary, &error));
}

void TestRecovery::rejectsBrokenRecoveryFiles_data() {
    QTest::addColumn<QByteArray>("content");
    QTest::newRow("not-json") << QByteArray("{ nope");
    QTest::newRow("wrong-format")
        << QByteArray("{\"format\":\"other\",\"version\":1,\"script\":\"x\"}");
    QTest::newRow("wrong-version")
        << QByteArray("{\"format\":\"bravoge-recovery\",\"version\":9,\"script\":\"x\"}");
    QTest::newRow("no-script") << QByteArray("{\"format\":\"bravoge-recovery\",\"version\":1}");
    QTest::newRow("bad-palette") << QByteArray(
        "{\"format\":\"bravoge-recovery\",\"version\":1,\"script\":\"x\",\"palette\":[\"nope\"]}");
    QTest::newRow("incomplete-sprites") << QByteArray(
        "{\"format\":\"bravoge-recovery\",\"version\":1,\"script\":\"x\",\"sprites\":{\"png\":\"\"}}");
    QTest::newRow("incomplete-map") << QByteArray(
        "{\"format\":\"bravoge-recovery\",\"version\":1,\"script\":\"x\",\"maps\":[{\"stem\":\"a\"}]}");
}

void TestRecovery::rejectsBrokenRecoveryFiles() {
    QFETCH(QByteArray, content);
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const ProjectStore::Result r = ProjectStore::create(dir.filePath(QStringLiteral("game")),
                                                         QStringLiteral("Broken Recovery"));
    QVERIFY(r.ok);
    QVERIFY(writeFile(recoveryFilePath(r.project), content));

    RecoveryState state;
    QString error;
    QVERIFY(!readRecovery(r.project, &state, &error));
    QVERIFY(!error.isEmpty());
}

void TestRecovery::removeCleansUp() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const ProjectStore::Result r = ProjectStore::create(dir.filePath(QStringLiteral("game")),
                                                         QStringLiteral("Cleanup"));
    QVERIFY(r.ok);
    const Project &project = r.project;

    // Removing when nothing exists is fine.
    QVERIFY(removeRecovery(project));

    RecoveryState state = stateFromProject(project);
    QString error;
    QVERIFY(writeRecovery(project, state, &error));
    QVERIFY(recoveryExists(project));
    QVERIFY(removeRecovery(project));
    QVERIFY(!recoveryExists(project));
    QVERIFY(!QDir(project.rootPath + QStringLiteral("/.bravoge")).exists());
    // The project's own files are untouched.
    QVERIFY(QFileInfo::exists(project.manifestPath()));
    QVERIFY(QFileInfo::exists(project.entryAbsolutePath()));
}

QTEST_MAIN(TestRecovery)
#include "test_recovery.moc"
