#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QProcessEnvironment>
#include <QTemporaryDir>
#include <QtTest>

#include "bravoge/project/assets.h"
#include "bravoge/project/package.h"
#include "bravoge/project/project.h"
#include "bravoge/project/template_writer.h"

using namespace bravoge;

namespace {

bool writeFile(const QString &path, const QByteArray &bytes) {
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) return false;
    return f.write(bytes) == bytes.size();
}

QByteArray readFile(const QString &path) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return QByteArray();
    return f.readAll();
}

QByteArray tinyWav() {
    // 22050 Hz, mono, 16-bit PCM, 100 frames of silence.
    const int frames = 100;
    const int dataSize = frames * 2;
    QByteArray b;
    auto le16 = [&](quint16 v) {
        b.append(static_cast<char>(v & 0xFF));
        b.append(static_cast<char>((v >> 8) & 0xFF));
    };
    auto le32 = [&](quint32 v) {
        b.append(static_cast<char>(v & 0xFF));
        b.append(static_cast<char>((v >> 8) & 0xFF));
        b.append(static_cast<char>((v >> 16) & 0xFF));
        b.append(static_cast<char>((v >> 24) & 0xFF));
    };
    b.append("RIFF", 4);
    le32(static_cast<quint32>(36 + dataSize));
    b.append("WAVEfmt ", 8);
    le32(16);
    le16(1);
    le16(1);
    le32(22050);
    le32(44100);
    le16(2);
    le16(16);
    b.append("data", 4);
    le32(static_cast<quint32>(dataSize));
    b.append(QByteArray(dataSize, '\0'));
    return b;
}

QString uniqueProject(QTemporaryDir &dir, const QString &name, Project *project) {
    const ProjectStore::Result r = ProjectStore::create(dir.filePath(name), name);
    if (!r.ok) return QStringLiteral("create failed: ") + r.error;
    *project = r.project;
    return QString();
}

QStringList issueText(const QVector<ValidationIssue> &issues) {
    QStringList out;
    for (const ValidationIssue &i : issues) out << i.file + QStringLiteral(": ") + i.message;
    return out;
}

bool hasIssue(const QVector<ValidationIssue> &issues, ValidationIssue::Severity severity,
              const QString &fileContains, const QString &messageContains) {
    for (const ValidationIssue &i : issues) {
        if (i.severity != severity) continue;
        if (!fileContains.isEmpty() && !i.file.contains(fileContains)) continue;
        if (!messageContains.isEmpty() && !i.message.contains(messageContains)) continue;
        return true;
    }
    return false;
}

} // namespace

class TestExport : public QObject {
    Q_OBJECT

private slots:
    void safePackagePath_data();
    void safePackagePath();
    void packageNameValidation_data();
    void packageNameValidation();

    void starterProjectValidatesAndExports();
    void exportIsDeterministic();
    void exportWithMapAndSound();
    void exportRefusesToWriteWhenInvalid();

    void validationCatchesScriptProblems();
    void validationCatchesPaletteProblems();
    void validationCatchesSpriteProblems();
    void validationCatchesMapAndSoundProblems();

    void zipReaderRejectsHostileOrBrokenArchives();

    void realBravoAcceptsExportedPackages();
};

void TestExport::safePackagePath_data() {
    QTest::addColumn<QString>("path");
    QTest::addColumn<bool>("ok");
    QTest::newRow("plain") << QStringLiteral("manifest.json") << true;
    QTest::newRow("nested") << QStringLiteral("assets/maps/garden.json") << true;
    QTest::newRow("empty") << QString() << false;
    QTest::newRow("absolute") << QStringLiteral("/etc/passwd") << false;
    QTest::newRow("drive") << QStringLiteral("C:/game/main.es") << false;
    QTest::newRow("parent") << QStringLiteral("../secret") << false;
    QTest::newRow("inner parent") << QStringLiteral("assets/../manifest.json") << false;
    QTest::newRow("dot") << QStringLiteral("./manifest.json") << false;
    QTest::newRow("backslash") << QStringLiteral("assets\\main.es") << false;
}

void TestExport::safePackagePath() {
    QFETCH(QString, path);
    QFETCH(bool, ok);
    QCOMPARE(isSafePackagePath(path), ok);
}

void TestExport::packageNameValidation_data() {
    QTest::addColumn<QString>("name");
    QTest::addColumn<bool>("ok");
    QTest::newRow("typical") << QStringLiteral("my-game.brv") << true;
    QTest::newRow("upper extension") << QStringLiteral("Game.BRV") << true;
    QTest::newRow("empty") << QString() << false;
    QTest::newRow("wrong extension") << QStringLiteral("my-game.zip") << false;
    QTest::newRow("no stem") << QStringLiteral(".brv") << false;
    QTest::newRow("folder") << QStringLiteral("exports/my-game.brv") << false;
    QTest::newRow("backslash") << QStringLiteral("exports\\my-game.brv") << false;
    QTest::newRow("parent") << QStringLiteral("../my-game.brv") << false;
    QTest::newRow("wildcard") << QStringLiteral("my*.brv") << false;
}

void TestExport::packageNameValidation() {
    QFETCH(QString, name);
    QFETCH(bool, ok);
    QString reason;
    QCOMPARE(Project::validatePackageName(name, &reason), ok);
    if (!ok) QVERIFY(!reason.isEmpty());
}

void TestExport::starterProjectValidatesAndExports() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    Project project;
    const QString err = uniqueProject(dir, QStringLiteral("Starter"), &project);
    QVERIFY2(err.isEmpty(), qPrintable(err));
    QCOMPARE(project.exportDir, QStringLiteral("exports"));
    QCOMPARE(project.packageName, QStringLiteral("starter.brv"));
    QCOMPARE(project.exportPackagePath(), QDir(project.rootPath).filePath(QStringLiteral("exports/starter.brv")));

    const QString script = TemplateWriter::starterScript();
    const ValidationResult check = validateProject(project, script);
    QVERIFY2(check.ok(), qPrintable(check.lines().join(QLatin1Char('\n'))));
    QCOMPARE(check.errorCount(), 0);
    QCOMPARE(check.warningCount(), 0);
    QCOMPARE(check.packageFiles,
             (QStringList{QStringLiteral("manifest.json"), QStringLiteral("src/main.es"),
                          QStringLiteral("assets/palette.json"), QStringLiteral("assets/sprites.png"),
                          QStringLiteral("assets/sprites.json")}));

    const ExportOutcome out = exportBrv(project, script, project.exportPackagePath());
    QVERIFY2(out.ok, qPrintable(out.error.isEmpty() ? out.issues.isEmpty() ? QStringLiteral("unknown") : out.issues.last().message : out.error));
    QVERIFY(out.issues.isEmpty());
    QVERIFY(QFileInfo::exists(out.packagePath));
    QCOMPARE(QFileInfo(out.packagePath).size(), out.archiveBytes);
    QVERIFY(out.archiveBytes > 0);
    QVERIFY(out.uncompressedBytes > out.archiveBytes / 4); // sanity, mostly-text package

    // The file on disk really is the archive we meant to write.
    QMap<QString, QByteArray> members;
    QString error;
    QVERIFY2(readZip(readFile(out.packagePath), &members, &error), qPrintable(error));
    QCOMPARE(members.keys(),
             (QStringList{QStringLiteral("assets/palette.json"), QStringLiteral("assets/sprites.json"),
                          QStringLiteral("assets/sprites.png"), QStringLiteral("manifest.json"),
                          QStringLiteral("src/main.es")}));
    QCOMPARE(QString::fromUtf8(members.value(QStringLiteral("src/main.es"))), script);

    // Manifest matches docs/04_FORMAT_GRY_BRV.md and what Bravo's validateManifest reads.
    const QJsonObject manifest =
        QJsonDocument::fromJson(members.value(QStringLiteral("manifest.json"))).object();
    QCOMPARE(manifest.value(QStringLiteral("format_version")).toInt(), 1);
    QCOMPARE(manifest.value(QStringLiteral("api_version")).toInt(), 1);
    QCOMPARE(manifest.value(QStringLiteral("id")).toString(), QStringLiteral("bravoge.starter"));
    QCOMPARE(manifest.value(QStringLiteral("title")).toString(), QStringLiteral("Starter"));
    QCOMPARE(manifest.value(QStringLiteral("entry")).toString(), QStringLiteral("src/main.es"));
    QCOMPARE(manifest.value(QStringLiteral("screen")).toObject().value(QStringLiteral("width")).toInt(), 160);
    QCOMPARE(manifest.value(QStringLiteral("screen")).toObject().value(QStringLiteral("height")).toInt(), 120);
    QCOMPARE(manifest.value(QStringLiteral("palette")).toString(), QStringLiteral("assets/palette.json"));

    // The palette inside the package is the project palette (16 #RRGGBB strings).
    const QJsonArray palette =
        QJsonDocument::fromJson(members.value(QStringLiteral("assets/palette.json"))).array();
    QCOMPARE(palette.size(), 16);

    // The sprite pair survives the trip byte for byte.
    QCOMPARE(members.value(QStringLiteral("assets/sprites.png")),
             readFile(project.rootPath + QStringLiteral("/assets/sprites.png")));
    QCOMPARE(members.value(QStringLiteral("assets/sprites.json")),
             readFile(project.rootPath + QStringLiteral("/assets/sprites.json")));
}

void TestExport::exportIsDeterministic() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    Project project;
    QVERIFY(uniqueProject(dir, QStringLiteral("Stable"), &project).isEmpty());
    const QString script = TemplateWriter::starterScript();

    const QString a = dir.filePath(QStringLiteral("a.brv"));
    const QString b = dir.filePath(QStringLiteral("b.brv"));
    const ExportOutcome first = exportBrv(project, script, a);
    QVERIFY(first.ok);
    // Give the clock a moment so a timestamp-based writer would differ.
    QTest::qWait(20);
    const ExportOutcome second = exportBrv(project, script, b);
    QVERIFY(second.ok);
    QCOMPARE(readFile(a), readFile(b));
}

void TestExport::exportWithMapAndSound() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    Project project;
    QVERIFY(uniqueProject(dir, QStringLiteral("Full Game"), &project).isEmpty());
    QCOMPARE(project.slug, QStringLiteral("full-game"));

    TileMapDocument map;
    map.fileName = QStringLiteral("garden");
    map.name = QStringLiteral("Garden");
    map.width = 4;
    map.height = 3;
    map.cells = QStringList(12, QString());
    for (int x = 0; x < 4; ++x) map.setCell(x, 2, QStringLiteral("grass"));
    map.setCell(1, 1, QStringLiteral("hero"));
    map.setCell(2, 1, QStringLiteral("gem"));
    QString error;
    QVERIFY2(saveMapDocument(project, map, &error), qPrintable(error));

    const QString sourceWav = dir.filePath(QStringLiteral("win.wav"));
    QVERIFY(writeFile(sourceWav, tinyWav()));
    SoundFile imported;
    QVERIFY2(importSound(project, sourceWav, QStringLiteral("win"), &imported, &error), qPrintable(error));

    // The script uses all three asset kinds: sprites, a map and a sound.
    const QString script = QStringLiteral(
        "let t = 0\n"
        "function init() {\n"
        "    play(\"assets/audio/win\")\n"
        "}\n"
        "function update(dt) {\n"
        "    t += dt\n"
        "}\n"
        "function draw() {\n"
        "    clear(0)\n"
        "    map_draw(\"garden\", 8, 8)\n"
        "    sprite(\"hero\", 40, 20)\n"
        "    text(4, 4, \"FULL GAME\", 1)\n"
        "}\n");

    const ValidationResult check = validateProject(project, script);
    QVERIFY2(check.ok(), qPrintable(check.lines().join(QLatin1Char('\n'))));
    QCOMPARE(check.warningCount(), 0);

    const ExportOutcome out = exportBrv(project, script, project.exportPackagePath());
    QVERIFY2(out.ok, qPrintable(out.error));
    QMap<QString, QByteArray> members;
    QVERIFY2(readZip(readFile(out.packagePath), &members, &error), qPrintable(error));
    QVERIFY(members.contains(QStringLiteral("assets/maps/garden.json")));
    QVERIFY(members.contains(QStringLiteral("assets/audio/win.wav")));
    QCOMPARE(members.value(QStringLiteral("assets/audio/win.wav")), tinyWav());

    TileMapDocument parsedMap;
    QVERIFY(parseMapJson(QString::fromUtf8(members.value(QStringLiteral("assets/maps/garden.json"))), &parsedMap, &error));
    QCOMPARE(parsedMap.width, 4);
    QCOMPARE(parsedMap.height, 3);
    QCOMPARE(parsedMap.cell(1, 1), QStringLiteral("hero"));
}

void TestExport::exportRefusesToWriteWhenInvalid() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    Project project;
    QVERIFY(uniqueProject(dir, QStringLiteral("Broken"), &project).isEmpty());
    const QString destination = dir.filePath(QStringLiteral("should-not-exist.brv"));

    // Non-ASCII text is an error in EasyScript.
    const ExportOutcome out = exportBrv(project, QStringLiteral("function draw() {\n    clear(0)\n}\n# zażółć\n"),
                                        destination);
    QVERIFY(!out.ok);
    QVERIFY(!QFileInfo::exists(destination));
    QVERIFY(out.error.isEmpty()); // not a write failure: validation said no
    QVERIFY(hasIssue(out.issues, ValidationIssue::Error, QStringLiteral("src/main.es"), QStringLiteral("Non-ASCII")));
    QVERIFY(out.files.contains(QStringLiteral("assets/sprites.png"))); // still reports what was checked
}

void TestExport::validationCatchesScriptProblems() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    Project project;
    QVERIFY(uniqueProject(dir, QStringLiteral("Script Checks"), &project).isEmpty());

    // Empty script.
    {
        const ValidationResult r = validateProject(project, QStringLiteral("   \n"));
        QVERIFY(!r.ok());
        QVERIFY(hasIssue(r.issues, ValidationIssue::Error, QStringLiteral("src/main.es"), QStringLiteral("empty")));
    }

    // Unclosed brace is a certain error.
    {
        const ValidationResult r = validateProject(project,
                                                   QStringLiteral("function draw() {\n    clear(0)\n"));
        QVERIFY(!r.ok());
        QVERIFY(hasIssue(r.issues, ValidationIssue::Error, QStringLiteral("src/main.es"), QStringLiteral("Unclosed")));
    }

    // Unknown function call is a warning and does not block the export.
    {
        const QString script = QStringLiteral("function draw() {\n    cleer(0)\n}\n");
        const ValidationResult r = validateProject(project, script);
        QVERIFY(r.ok());
        QVERIFY(hasIssue(r.issues, ValidationIssue::Warning, QStringLiteral("src/main.es"), QStringLiteral("cleer")));
        QVERIFY(!hasIssue(r.issues, ValidationIssue::Error, QString(), QString()));
        const ExportOutcome out = exportBrv(project, script, dir.filePath(QStringLiteral("warning.brv")));
        QVERIFY(out.ok);
        QCOMPARE(int(out.issues.size()), 1);
    }

    // Non-ASCII even inside a comment breaks Bravo's lexer.
    {
        const ValidationResult r = validateProject(project, QStringLiteral("# ünïcode\nfunction draw() {\n    clear(0)\n}\n"));
        QVERIFY(!r.ok());
        QVERIFY(hasIssue(r.issues, ValidationIssue::Error, QStringLiteral("src/main.es"), QStringLiteral("Non-ASCII")));
    }
}

void TestExport::validationCatchesPaletteProblems() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    Project project;
    QVERIFY(uniqueProject(dir, QStringLiteral("Palette Checks"), &project).isEmpty());
    const QString palettePath = project.paletteAbsolutePath();
    const QString script = TemplateWriter::starterScript();

    // One colour: Bravo needs 2..256.
    QVERIFY(writeFile(palettePath, QByteArray("[\"#112233\"]\n")));
    {
        const ValidationResult r = validateProject(project, script);
        QVERIFY(!r.ok());
        QVERIFY(hasIssue(r.issues, ValidationIssue::Error, QStringLiteral("assets/palette.json"),
                         QStringLiteral("between 2 and 256")));
    }

    // Named colour: fine for QColor, rejected by Bravo's parseHexColor.
    QVERIFY(writeFile(palettePath,
                      QByteArray("[\"#112233\", \"red\"]\n")));
    {
        const ValidationResult r = validateProject(project, script);
        QVERIFY(!r.ok());
        QVERIFY(hasIssue(r.issues, ValidationIssue::Error, QStringLiteral("assets/palette.json"),
                         QStringLiteral("#RRGGBB")));
    }

    // Wrong root type.
    QVERIFY(writeFile(palettePath, QByteArray("{\"colours\": []}\n")));
    {
        const ValidationResult r = validateProject(project, script);
        QVERIFY(!r.ok());
        QVERIFY(hasIssue(r.issues, ValidationIssue::Error, QStringLiteral("assets/palette.json"), QString()));
    }

    // 257 colours.
    QByteArray many("{\"colors\":[");
    for (int i = 0; i < 257; ++i) {
        if (i) many.append(',');
        many.append("\"#FFFFFF\"");
    }
    many.append("]}");
    QVERIFY(writeFile(palettePath, many));
    QVERIFY(!validateProject(project, script).ok());

    // Restore something valid: {"colors": [...]} is accepted just like a bare array.
    QVERIFY(writeFile(palettePath, QByteArray("{\"colors\":[\"#000000\",\"#FFFFFF\"]}\n")));
    const ValidationResult fixed = validateProject(project, script);
    QVERIFY2(fixed.ok(), qPrintable(fixed.lines().join(QLatin1Char('\n'))));
    // The starter sheet uses indices up to 15; with 2 colours that is a warning.
    QVERIFY(hasIssue(fixed.issues, ValidationIssue::Warning, QStringLiteral("assets/sprites.png"),
                     QStringLiteral("colour index")));
}

void TestExport::validationCatchesSpriteProblems() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    Project project;
    QVERIFY(uniqueProject(dir, QStringLiteral("Sprite Checks"), &project).isEmpty());
    const QString script = TemplateWriter::starterScript();
    const QString pngPath = project.rootPath + QStringLiteral("/assets/sprites.png");
    const QString jsonPath = project.rootPath + QStringLiteral("/assets/sprites.json");
    const QByteArray goodPng = readFile(pngPath);
    const QByteArray goodJson = readFile(jsonPath);

    // Missing PNG.
    QVERIFY(QFile::remove(pngPath));
    {
        const ValidationResult r = validateProject(project, script);
        QVERIFY(!r.ok());
        QVERIFY(hasIssue(r.issues, ValidationIssue::Error, QStringLiteral("assets/sprites.png"),
                         QStringLiteral("must exist together")));
    }

    // PNG with no JSON.
    QVERIFY(writeFile(pngPath, goodPng));
    QVERIFY(QFile::remove(jsonPath));
    {
        const ValidationResult r = validateProject(project, script);
        QVERIFY(!r.ok());
        QVERIFY(hasIssue(r.issues, ValidationIssue::Error, QStringLiteral("assets/sprites.json"),
                         QStringLiteral("must exist together")));
    }

    // Not a PNG at all.
    QVERIFY(writeFile(pngPath, QByteArray("definitely not a png")));
    QVERIFY(writeFile(jsonPath, goodJson));
    {
        const ValidationResult r = validateProject(project, script);
        QVERIFY(!r.ok());
        QVERIFY(hasIssue(r.issues, ValidationIssue::Error, QStringLiteral("assets/sprites.png"), QString()));
    }

    // Valid PNG, rectangle outside the 32x16 sheet.
    QVERIFY(writeFile(pngPath, goodPng));
    QVERIFY(writeFile(jsonPath, QByteArray(
        "{\"sheet\":\"assets/sprites.png\",\"transparent_index\":0,"
        "\"sprites\":{\"hero\":{\"x\":28,\"y\":0,\"w\":8,\"h\":8}}}")));
    {
        const ValidationResult r = validateProject(project, script);
        QVERIFY(!r.ok());
        QVERIFY(hasIssue(r.issues, ValidationIssue::Error, QStringLiteral("assets/sprites.json"),
                         QStringLiteral("does not fit")));
    }

    // Both files gone is fine: sprites are optional.
    QVERIFY(QFile::remove(pngPath));
    QVERIFY(QFile::remove(jsonPath));
    {
        const ValidationResult r = validateProject(project, script);
        QVERIFY2(r.ok(), qPrintable(r.lines().join(QLatin1Char('\n'))));
        QVERIFY(!r.packageFiles.contains(QStringLiteral("assets/sprites.png")));
    }
}

void TestExport::validationCatchesMapAndSoundProblems() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    Project project;
    QVERIFY(uniqueProject(dir, QStringLiteral("Map Sound Checks"), &project).isEmpty());
    const QString script = TemplateWriter::starterScript();
    const QString mapsDir = project.rootPath + QStringLiteral("/assets/maps");
    const QString audioDir = project.rootPath + QStringLiteral("/assets/audio");
    QVERIFY(QDir().mkpath(mapsDir));
    QVERIFY(QDir().mkpath(audioDir));

    // A map that names a sprite which does not exist only warns: Bravo skips
    // unknown cells, so the game still runs.
    const QString ghostMap = mapsDir + QStringLiteral("/ghost.json");
    QVERIFY(writeFile(ghostMap, QByteArray(
        "{\"name\":\"Ghost\",\"tile_size\":8,\"width\":2,\"height\":1,\"cells\":[\"grass\",\"phantom\"]}")));
    {
        const ValidationResult r = validateProject(project, script);
        QVERIFY2(r.ok(), qPrintable(r.lines().join(QLatin1Char('\n'))));
        QVERIFY(hasIssue(r.issues, ValidationIssue::Warning, QStringLiteral("assets/maps/ghost.json"),
                         QStringLiteral("phantom")));
    }

    // A structurally broken map is an error.
    const QString brokenMap = mapsDir + QStringLiteral("/broken.json");
    QVERIFY(writeFile(brokenMap, QByteArray(
        "{\"name\":\"Broken\",\"width\":2,\"height\":2,\"cells\":[\"grass\"]}")));
    {
        const ValidationResult r = validateProject(project, script);
        QVERIFY(!r.ok());
        QVERIFY(hasIssue(r.issues, ValidationIssue::Error, QStringLiteral("assets/maps/broken.json"),
                         QStringLiteral("cells")));
        const ExportOutcome out = exportBrv(project, script, dir.filePath(QStringLiteral("out.brv")));
        QVERIFY(!out.ok);
        QVERIFY(!QFileInfo::exists(dir.filePath(QStringLiteral("out.brv"))));
    }
    QVERIFY(QFile::remove(brokenMap));

    // A WAV that Bravo could not play is an error.
    const QString badWav = audioDir + QStringLiteral("/bad.wav");
    QVERIFY(writeFile(badWav, QByteArray("RIFF....WAVE not really")));
    {
        const ValidationResult r = validateProject(project, script);
        QVERIFY(!r.ok());
        QVERIFY(hasIssue(r.issues, ValidationIssue::Error, QStringLiteral("assets/audio/bad.wav"), QString()));
    }
    QVERIFY(QFile::remove(badWav));

    // A real WAV passes and lands in the package.
    QVERIFY(writeFile(audioDir + QStringLiteral("/beep.wav"), tinyWav()));
    const ExportOutcome out = exportBrv(project, script, dir.filePath(QStringLiteral("ok.brv")));
    QVERIFY2(out.ok, qPrintable(out.error));
    QVERIFY(out.files.contains(QStringLiteral("assets/audio/beep.wav")));
    QVERIFY(out.files.contains(QStringLiteral("assets/maps/ghost.json")));
    QVERIFY(hasIssue(out.issues, ValidationIssue::Warning, QStringLiteral("assets/maps/ghost.json"),
                     QStringLiteral("phantom")));
}

void TestExport::zipReaderRejectsHostileOrBrokenArchives() {
    QMap<QString, QByteArray> entries;
    QString error;

    // Unsafe member names are never accepted, even if they are packed as-is.
    {
        QVector<ZipEntry> bad{{QStringLiteral("manifest.json"), QByteArray("{}")},
                              {QStringLiteral("../evil.txt"), QByteArray("x")}};
        QVERIFY(!readZip(writeZip(bad), &entries, &error));
        QVERIFY(error.contains(QStringLiteral("unsafe")));
    }
    // Duplicate names.
    {
        QVector<ZipEntry> bad{{QStringLiteral("a.txt"), QByteArray("1")},
                              {QStringLiteral("a.txt"), QByteArray("2")}};
        QVERIFY(!readZip(writeZip(bad), &entries, &error));
        QVERIFY(error.contains(QStringLiteral("duplicate")));
    }
    // Truncated archive.
    {
        QByteArray good = writeZip({{QStringLiteral("a.txt"), QByteArray(5000, 'a')}});
        QVERIFY(!readZip(good.left(good.size() - 30), &entries, &error));
        // Flipped byte in the compressed data -> CRC mismatch or inflate error.
        const int namePos = good.indexOf("a.txt");
        QByteArray damaged = good;
        damaged[namePos + 5 + 10] = static_cast<char>(damaged.at(namePos + 5 + 10) ^ 0xFF);
        QVERIFY(!readZip(damaged, &entries, &error));
        QVERIFY(!error.isEmpty());
    }
    // Random bytes are not an archive.
    QVERIFY(!readZip(QByteArray(200, 'x'), &entries, &error));

    // A normal archive round-trips: empty, tiny, repetitive and binary payloads.
    {
        QByteArray randomish;
        for (int i = 0; i < 4096; ++i) randomish.append(static_cast<char>((i * 131 + (i >> 3) * 17) & 0xFF));
        const QVector<ZipEntry> good{
            {QStringLiteral("empty.bin"), QByteArray()},
            {QStringLiteral("text.txt"), QByteArray("hello hello hello hello hello\n").repeated(50)},
            {QStringLiteral("assets/random.bin"), randomish},
            {QStringLiteral("assets/unicode-\xc3\xa9.txt"), QByteArray("utf-8 name")},
        };
        QMap<QString, QByteArray> back;
        QVERIFY2(readZip(writeZip(good), &back, &error), qPrintable(error));
        QCOMPARE(back.size(), good.size());
        for (const ZipEntry &e : good) QCOMPARE(back.value(e.name), e.bytes);
    }
}

void TestExport::realBravoAcceptsExportedPackages() {
    // Opt-in end-to-end check against the real Bravo 0.1.0+ runtime: set
    // BRAVO_RUNTIME (or BRAVO_EXE) to a bravo.exe that supports --check/--shot.
    // The old beta runtime ignores those flags and opens a window, so the test
    // never runs an unknown runtime on its own.
    const QString runtime = qEnvironmentVariable("BRAVO_RUNTIME").trimmed().isEmpty()
                                ? qEnvironmentVariable("BRAVO_EXE").trimmed()
                                : qEnvironmentVariable("BRAVO_RUNTIME").trimmed();
    if (runtime.isEmpty() || !QFileInfo::exists(runtime))
        QSKIP("Set BRAVO_RUNTIME to a Bravo 0.1.0+ runtime to run the end-to-end export check");

    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    // Two packages: the starter project, and one that draws sprites, a map and plays a sound.
    Project starter;
    QVERIFY(uniqueProject(dir, QStringLiteral("Starter"), &starter).isEmpty());
    const QString starterBrv = starter.exportPackagePath();
    QVERIFY(exportBrv(starter, TemplateWriter::starterScript(), starterBrv).ok);

    Project full;
    QVERIFY(uniqueProject(dir, QStringLiteral("Full"), &full).isEmpty());
    TileMapDocument map;
    map.fileName = QStringLiteral("garden");
    map.name = QStringLiteral("Garden");
    map.width = 4;
    map.height = 3;
    map.cells = QStringList(12, QString());
    for (int x = 0; x < 4; ++x) map.setCell(x, 2, QStringLiteral("grass"));
    map.setCell(1, 1, QStringLiteral("hero"));
    map.setCell(2, 1, QStringLiteral("gem"));
    QVERIFY(saveMapDocument(full, map, nullptr));
    const QString wav = dir.filePath(QStringLiteral("win.wav"));
    QVERIFY(writeFile(wav, tinyWav()));
    QVERIFY(importSound(full, wav, QStringLiteral("win"), nullptr, nullptr));
    const QString fullScript = QStringLiteral(
        "function init() {\n"
        "    play(\"assets/audio/win\")\n"
        "}\n"
        "function draw() {\n"
        "    clear(0)\n"
        "    map_draw(\"garden\", 8, 8)\n"
        "    sprite(\"hero\", 40, 20)\n"
        "    sprite(\"gem\", 56, 20)\n"
        "    text(4, 4, \"PACKAGE\", 1)\n"
        "}\n");
    const QString fullBrv = full.exportPackagePath();
    QVERIFY(exportBrv(full, fullScript, fullBrv).ok);

    auto run = [&](const QStringList &args) {
        QProcess p;
        p.start(runtime, args);
        const bool finished = p.waitForFinished(30000);
        if (!finished) p.kill();
        return qMakePair(finished, p.exitCode());
    };

    for (const QString &brv : {starterBrv, fullBrv}) {
        const auto check = run({QStringLiteral("--check"), brv});
        QVERIFY2(check.first, "bravo --check did not finish");
        QVERIFY2(check.second == 0, qPrintable(QStringLiteral("bravo --check failed for %1").arg(brv)));

        const QString ppm = dir.filePath(QFileInfo(brv).completeBaseName() + QStringLiteral(".ppm"));
        const auto shot = run({QStringLiteral("--shot"), ppm, brv, QStringLiteral("--steps=6")});
        QVERIFY2(shot.first, "bravo --shot did not finish");
        QVERIFY2(shot.second == 0, qPrintable(QStringLiteral("bravo --shot failed for %1").arg(brv)));
        const QByteArray frame = readFile(ppm);
        const QByteArray header("P6\n160 120\n255\n");
        QVERIFY(frame.startsWith(header));
        QCOMPARE(frame.size(), header.size() + 160 * 120 * 3);
        // The drawn frame is not one flat colour: the game really rendered.
        const QByteArray pixels = frame.mid(header.size());
        int different = 0;
        const QByteArray first = pixels.left(3);
        for (int i = 0; i + 2 < pixels.size() && different < 10; i += 3)
            if (pixels.mid(i, 3) != first) ++different;
        QVERIFY(different >= 10);
    }
}

QTEST_GUILESS_MAIN(TestExport)
#include "test_export.moc"
