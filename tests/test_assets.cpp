#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QtTest>

#include "bravoge/project/assets.h"
#include "bravoge/project/project.h"

using namespace bravoge;

namespace {

void putLe16(QByteArray &b, quint16 v) {
    b.append(static_cast<char>(v & 0xFF));
    b.append(static_cast<char>((v >> 8) & 0xFF));
}

void putLe32(QByteArray &b, quint32 v) {
    b.append(static_cast<char>(v & 0xFF));
    b.append(static_cast<char>((v >> 8) & 0xFF));
    b.append(static_cast<char>((v >> 16) & 0xFF));
    b.append(static_cast<char>((v >> 24) & 0xFF));
}

QByteArray makeWav(int rate, int channels, int bits, int frames, quint16 formatTag = 1) {
    const int bytesPerSample = bits / 8;
    const int dataSize = frames * channels * bytesPerSample;
    QByteArray out;
    out.append("RIFF", 4);
    putLe32(out, static_cast<quint32>(36 + dataSize));
    out.append("WAVE", 4);
    out.append("fmt ", 4);
    putLe32(out, 16);
    putLe16(out, formatTag);
    putLe16(out, static_cast<quint16>(channels));
    putLe32(out, static_cast<quint32>(rate));
    putLe32(out, static_cast<quint32>(rate * channels * bytesPerSample));
    putLe16(out, static_cast<quint16>(channels * bytesPerSample));
    putLe16(out, static_cast<quint16>(bits));
    out.append("data", 4);
    putLe32(out, static_cast<quint32>(dataSize));
    out.append(QByteArray(dataSize, '\0'));
    return out;
}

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

} // namespace

class TestAssets : public QObject {
    Q_OBJECT

private slots:
    void assetNameRules_data();
    void assetNameRules();
    void bytesTextFormats();

    void indexedPngRoundTrip();
    void indexedPngRejectsBrokenData();

    void starterSheetIsValid();
    void spriteDocumentRoundTripThroughProject();
    void spriteSaveRejectsPixelOutsidePalette();
    void spriteJsonRejectsBadInput_data();
    void spriteJsonRejectsBadInput();

    void mapRoundTripThroughProject();
    void mapJsonRejectsBadInput_data();
    void mapJsonRejectsBadInput();

    void wavInspection();
    void wavInspectionRejectsBroken_data();
    void wavInspectionRejectsBroken();
    void importListAndRemoveSounds();
};

void TestAssets::assetNameRules_data() {
    QTest::addColumn<QString>("name");
    QTest::addColumn<bool>("ok");
    QTest::newRow("plain") << QStringLiteral("hero") << true;
    QTest::newRow("digits + dash") << QStringLiteral("tile-01") << true;
    QTest::newRow("underscore") << QStringLiteral("_secret") << true;
    QTest::newRow("empty") << QString() << false;
    QTest::newRow("starts with dash") << QStringLiteral("-hero") << false;
    QTest::newRow("space") << QStringLiteral("my hero") << false;
    QTest::newRow("slash") << QStringLiteral("a/b") << false;
    QTest::newRow("dot") << QStringLiteral("hero.png") << false;
    QTest::newRow("too long") << QString(49, QLatin1Char('a')) << false;
    QTest::newRow("48 is fine") << QString(48, QLatin1Char('a')) << true;
}

void TestAssets::assetNameRules() {
    QFETCH(QString, name);
    QFETCH(bool, ok);
    QString reason;
    QCOMPARE(isValidAssetName(name, &reason), ok);
    if (!ok) QVERIFY(!reason.isEmpty());
}

void TestAssets::bytesTextFormats() {
    QCOMPARE(bytesText(512), QStringLiteral("512 B"));
    QCOMPARE(bytesText(1536), QStringLiteral("1.5 KB"));
    QCOMPARE(bytesText(2 * 1024 * 1024), QStringLiteral("2.00 MB"));
}

void TestAssets::indexedPngRoundTrip() {
    const Palette pal = Palette::defaultPalette();
    const int w = 5, h = 3;
    QVector<quint8> pixels(w * h);
    for (int i = 0; i < pixels.size(); ++i) pixels[i] = static_cast<quint8>(i % 16);

    const QByteArray png = encodeIndexedPng(w, h, pixels, pal.colors);
    QVERIFY(!png.isEmpty());
    QCOMPARE(png.left(8), QByteArray("\x89PNG\r\n\x1a\n", 8));

    // IHDR sits right after the signature: width, height, depth 8, colour type 3, no interlace.
    auto be32 = [&](int o) {
        const auto *u = reinterpret_cast<const unsigned char *>(png.constData() + o);
        return (quint32(u[0]) << 24) | (quint32(u[1]) << 16) | (quint32(u[2]) << 8) | quint32(u[3]);
    };
    QCOMPARE(be32(8), 13u); // IHDR length
    QCOMPARE(png.mid(12, 4), QByteArray("IHDR"));
    QCOMPARE(be32(16), static_cast<quint32>(w));
    QCOMPARE(be32(20), static_cast<quint32>(h));
    QCOMPARE(int(png.at(24)), 8); // bit depth
    QCOMPARE(int(png.at(25)), 3); // indexed
    QCOMPARE(int(png.at(28)), 0); // no interlace

    int dw = 0, dh = 0;
    QVector<quint8> back;
    QString error;
    QVERIFY2(decodeIndexedPng(png, &dw, &dh, &back, &error), qPrintable(error));
    QCOMPARE(dw, w);
    QCOMPARE(dh, h);
    QCOMPARE(back, pixels);
}

void TestAssets::indexedPngRejectsBrokenData() {
    int w = 0, h = 0;
    QVector<quint8> px;
    QString error;
    QVERIFY(!decodeIndexedPng(QByteArray("not a png at all, just text"), &w, &h, &px, &error));
    QVERIFY(!error.isEmpty());

    const Palette pal = Palette::defaultPalette();
    QVector<quint8> pixels(16, 1);
    QByteArray png = encodeIndexedPng(4, 4, pixels, pal.colors);
    QVERIFY(!png.isEmpty());
    // Truncated file.
    QVERIFY(!decodeIndexedPng(png.left(png.size() - 10), &w, &h, &px, &error));
    // Flip a byte inside IDAT: decompression or the row size must fail.
    const int idat = png.indexOf("IDAT");
    QVERIFY(idat > 0);
    QByteArray damaged = png;
    damaged[idat + 6] = static_cast<char>(damaged.at(idat + 6) ^ 0xFF);
    QVERIFY(!decodeIndexedPng(damaged, &w, &h, &px, &error));
}

void TestAssets::starterSheetIsValid() {
    const SpriteDocument doc = starterSpriteDocument();
    QCOMPARE(doc.width, 32);
    QCOMPARE(doc.height, 16);
    QCOMPARE(doc.transparentIndex, 0);
    QCOMPARE(doc.sprites.size(), 4);
    QString reason;
    QVERIFY2(doc.isValid(&reason), qPrintable(reason));
    for (const char *name : {"hero", "gem", "tile", "grass"}) {
        const SpriteRect *r = doc.findSprite(QString::fromLatin1(name));
        QVERIFY2(r, name);
        QCOMPARE(r->w, 8);
        QCOMPARE(r->h, 8);
        // Every starter pixel must stay inside the default 16-colour palette.
        for (int y = r->y; y < r->y + r->h; ++y)
            for (int x = r->x; x < r->x + r->w; ++x)
                QVERIFY(doc.pixel(x, y) < Palette::kDefaultColors);
    }
    // The hero is actually drawn (not an empty rectangle).
    int painted = 0;
    const SpriteRect *hero = doc.findSprite(QStringLiteral("hero"));
    for (int y = 0; y < hero->h; ++y)
        for (int x = 0; x < hero->w; ++x)
            if (doc.pixel(hero->x + x, hero->y + y) != doc.transparentIndex) ++painted;
    QVERIFY(painted > 20);
}

void TestAssets::spriteDocumentRoundTripThroughProject() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const ProjectStore::Result created = ProjectStore::create(dir.filePath(QStringLiteral("game")),
                                                               QStringLiteral("Sprite Test"));
    QVERIFY2(created.ok, qPrintable(created.error));
    const Project &project = created.project;

    // A new project already has the starter sheet on disk.
    QVERIFY(QFileInfo::exists(project.rootPath + QStringLiteral("/assets/sprites.png")));
    QVERIFY(QFileInfo::exists(project.rootPath + QStringLiteral("/assets/sprites.json")));

    SpriteDocument doc;
    Palette palette;
    QString error;
    QVERIFY2(loadSpriteDocument(project, &doc, &palette, &error), qPrintable(error));
    QCOMPARE(doc.width, 32);
    QCOMPARE(doc.height, 16);
    QCOMPARE(doc.sprites.size(), 4);
    QCOMPARE(palette.colors.size(), 16);

    // Edit: paint a pixel, add a sprite rectangle, change a palette colour, save.
    doc.setPixel(3, 1, 3);
    SpriteRect extra;
    extra.name = QStringLiteral("star");
    extra.x = 8;
    extra.y = 8;
    extra.w = 8;
    extra.h = 8;
    doc.sprites.append(extra);
    palette.colors[1] = QColor(QStringLiteral("#123456"));
    QVERIFY2(saveSpriteDocument(project, doc, palette, &error), qPrintable(error));

    SpriteDocument reloaded;
    Palette palette2;
    QVERIFY2(loadSpriteDocument(project, &reloaded, &palette2, &error), qPrintable(error));
    QCOMPARE(reloaded.pixel(3, 1), quint8(3));
    QVERIFY(reloaded.findSprite(QStringLiteral("star")) != nullptr);
    QCOMPARE(palette2.colors.at(1), QColor(QStringLiteral("#123456")));

    // The JSON on disk is a readable object with the documented fields.
    const QJsonObject json = QJsonDocument::fromJson(
        readFile(project.rootPath + QStringLiteral("/assets/sprites.json"))).object();
    QCOMPARE(json.value(QStringLiteral("sheet")).toString(), QStringLiteral("assets/sprites.png"));
    QCOMPARE(json.value(QStringLiteral("transparent_index")).toInt(), 0);
    QVERIFY(json.value(QStringLiteral("sprites")).toObject().contains(QStringLiteral("hero")));
    QVERIFY(json.value(QStringLiteral("sprites")).toObject().contains(QStringLiteral("star")));
}

void TestAssets::spriteSaveRejectsPixelOutsidePalette() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const ProjectStore::Result created = ProjectStore::create(dir.filePath(QStringLiteral("game")),
                                                               QStringLiteral("Palette Check"));
    QVERIFY(created.ok);
    const Project &project = created.project;

    SpriteDocument doc = starterSpriteDocument();
    Palette palette = Palette::defaultPalette();
    doc.setPixel(0, 0, 20); // palette has 16 colours
    QString error;
    QVERIFY(!saveSpriteDocument(project, doc, palette, &error));
    QVERIFY(error.contains(QStringLiteral("20")));

    // Same idea when the palette is smaller than the indices in the sheet.
    Palette small;
    small.colors = {QColor(QStringLiteral("#000000")), QColor(QStringLiteral("#FFFFFF"))};
    QVERIFY(!saveSpriteDocument(project, starterSpriteDocument(), small, &error));
    QVERIFY(!error.isEmpty());
}

void TestAssets::spriteJsonRejectsBadInput_data() {
    QTest::addColumn<QByteArray>("json");
    QTest::newRow("not json") << QByteArray("{");
    QTest::newRow("no sprites object") << QByteArray("{\"sheet\":\"assets/sprites.png\"}");
    QTest::newRow("missing field") << QByteArray(
        "{\"sprites\":{\"hero\":{\"x\":0,\"y\":0,\"w\":8}}}");
    QTest::newRow("negative rect") << QByteArray(
        "{\"sprites\":{\"hero\":{\"x\":-1,\"y\":0,\"w\":8,\"h\":8}}}");
    QTest::newRow("bad name") << QByteArray(
        "{\"sprites\":{\"my hero\":{\"x\":0,\"y\":0,\"w\":8,\"h\":8}}}");
    QTest::newRow("bad transparent index") << QByteArray(
        "{\"transparent_index\":300,\"sprites\":{}}");
}

void TestAssets::spriteJsonRejectsBadInput() {
    QFETCH(QByteArray, json);
    SpriteDocument doc;
    QString error;
    QVERIFY(!parseSpriteJson(QString::fromUtf8(json), &doc, &error));
    QVERIFY(!error.isEmpty());
}

void TestAssets::mapRoundTripThroughProject() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const ProjectStore::Result created = ProjectStore::create(dir.filePath(QStringLiteral("game")),
                                                               QStringLiteral("Map Test"));
    QVERIFY(created.ok);
    const Project &project = created.project;
    QVERIFY(QFileInfo::exists(project.rootPath + QStringLiteral("/assets/maps")));
    QVERIFY(QFileInfo::exists(project.rootPath + QStringLiteral("/assets/audio")));
    QVERIFY(listMapFiles(project).isEmpty());

    TileMapDocument map;
    map.fileName = QStringLiteral("garden");
    map.name = QStringLiteral("Garden");
    map.tileSize = 8;
    map.width = 3;
    map.height = 2;
    map.cells = {QStringLiteral("grass"), QStringLiteral("tile"), QString(),
                 QStringLiteral("grass"), QString(),        QStringLiteral("hero")};
    QString error;
    QVERIFY2(saveMapDocument(project, map, &error), qPrintable(error));
    QCOMPARE(listMapFiles(project), QStringList{QStringLiteral("garden")});

    TileMapDocument back;
    QVERIFY2(loadMapDocument(project, QStringLiteral("garden"), &back, &error), qPrintable(error));
    QCOMPARE(back.name, QStringLiteral("Garden"));
    QCOMPARE(back.width, 3);
    QCOMPARE(back.height, 2);
    QCOMPARE(back.cells, map.cells);
    QCOMPARE(back.tileSize, 8);
    QCOMPARE(back.usedSprites(), (QStringList{QStringLiteral("grass"), QStringLiteral("hero"), QStringLiteral("tile")}));

    QVERIFY(back.cell(1, 1).isEmpty());
    QCOMPARE(back.cell(2, 1), QStringLiteral("hero"));
    back.setCell(1, 1, QStringLiteral("gem"));
    QCOMPARE(back.cell(1, 1), QStringLiteral("gem"));
    back.setCell(99, 99, QStringLiteral("gem")); // ignored, out of bounds
    QVERIFY(!back.inBounds(3, 0));

    QVERIFY(deleteMapFile(project, QStringLiteral("garden"), &error));
    QVERIFY(listMapFiles(project).isEmpty());
    QVERIFY(!deleteMapFile(project, QStringLiteral("garden"), &error));
}

void TestAssets::mapJsonRejectsBadInput_data() {
    QTest::addColumn<QByteArray>("json");
    QTest::newRow("not json") << QByteArray("nope");
    QTest::newRow("no name") << QByteArray("{\"width\":1,\"height\":1,\"cells\":[\"\"]}");
    QTest::newRow("zero size") << QByteArray("{\"name\":\"M\",\"width\":0,\"height\":1,\"cells\":[]}");
    QTest::newRow("wrong cell count") << QByteArray(
        "{\"name\":\"M\",\"width\":2,\"height\":2,\"cells\":[\"\",\"\"]}");
    QTest::newRow("cell not string") << QByteArray(
        "{\"name\":\"M\",\"width\":1,\"height\":1,\"cells\":[5]}");
    QTest::newRow("bad tile size") << QByteArray(
        "{\"name\":\"M\",\"tile_size\":0,\"width\":1,\"height\":1,\"cells\":[\"\"]}");
    QTest::newRow("bad sprite name") << QByteArray(
        "{\"name\":\"M\",\"width\":1,\"height\":1,\"cells\":[\"../hero\"]}");
}

void TestAssets::mapJsonRejectsBadInput() {
    QFETCH(QByteArray, json);
    TileMapDocument map;
    QString error;
    QVERIFY(!parseMapJson(QString::fromUtf8(json), &map, &error));
    QVERIFY(!error.isEmpty());
}

void TestAssets::wavInspection() {
    WavInfo info;
    QString error;
    const QByteArray wav16 = makeWav(22050, 1, 16, 11025);
    QVERIFY2(inspectWav(wav16, &info, &error), qPrintable(error));
    QCOMPARE(info.formatTag, 1);
    QCOMPARE(info.channels, 1);
    QCOMPARE(info.rate, 22050);
    QCOMPARE(info.bits, 16);
    QCOMPARE(info.dataBytes, 22050ll);
    QVERIFY(qAbs(info.seconds - 0.5) < 0.0001);
    QCOMPARE(describeWav(info), QStringLiteral("22050 Hz, mono, 16-bit PCM, 0.50 s"));

    const QByteArray wav8 = makeWav(11025, 2, 8, 11025);
    QVERIFY2(inspectWav(wav8, &info, &error), qPrintable(error));
    QCOMPARE(info.channels, 2);
    QCOMPARE(info.bits, 8);
    QVERIFY(describeWav(info).contains(QStringLiteral("stereo")));
}

void TestAssets::wavInspectionRejectsBroken_data() {
    QTest::addColumn<QByteArray>("bytes");
    QTest::newRow("empty") << QByteArray();
    QTest::newRow("text") << QByteArray("RIFF but not really a wave file at all, sorry....");
    QTest::newRow("non-PCM tag") << makeWav(22050, 1, 16, 100, 3);
    QTest::newRow("8-bit ok but 24-bit not") << makeWav(22050, 1, 24, 100);
    QTest::newRow("zero frames") << makeWav(22050, 1, 16, 0);

    QByteArray truncated = makeWav(22050, 1, 16, 100);
    truncated.chop(50);
    QTest::newRow("data cut off") << truncated;

    QByteArray noData = makeWav(22050, 1, 16, 100);
    noData.replace(36, 4, "junk");
    QTest::newRow("no data chunk") << noData;
}

void TestAssets::wavInspectionRejectsBroken() {
    QFETCH(QByteArray, bytes);
    WavInfo info;
    QString error;
    QVERIFY(!inspectWav(bytes, &info, &error));
    QVERIFY(!error.isEmpty());
}

void TestAssets::importListAndRemoveSounds() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const ProjectStore::Result created = ProjectStore::create(dir.filePath(QStringLiteral("game")),
                                                               QStringLiteral("Sound Test"));
    QVERIFY(created.ok);
    const Project &project = created.project;

    const QString win = dir.filePath(QStringLiteral("win.wav"));
    const QString hit = dir.filePath(QStringLiteral("hit.wav"));
    const QString bad = dir.filePath(QStringLiteral("bad.wav"));
    QVERIFY(writeFile(win, makeWav(22050, 1, 16, 5512)));
    QVERIFY(writeFile(hit, makeWav(44100, 2, 16, 4410)));
    QVERIFY(writeFile(bad, QByteArray("this is not audio")));

    SoundFile imported;
    QString error;
    QVERIFY2(importSound(project, win, QStringLiteral("win"), &imported, &error), qPrintable(error));
    // play() uses the package path without ".wav", exactly like in a .brv.
    QCOMPARE(imported.id, QStringLiteral("assets/audio/win"));
    QVERIFY(imported.valid);
    QVERIFY2(importSound(project, hit, QStringLiteral("hit"), nullptr, &error), qPrintable(error));
    QVERIFY(QFileInfo::exists(project.rootPath + QStringLiteral("/assets/audio/win.wav")));

    // Duplicate names, bad names and non-WAV sources are refused.
    QVERIFY(!importSound(project, win, QStringLiteral("win"), nullptr, &error));
    QVERIFY(!importSound(project, hit, QStringLiteral("bad name"), nullptr, &error));
    QVERIFY(!importSound(project, bad, QStringLiteral("broken"), nullptr, &error));
    QVERIFY(error.contains(QStringLiteral("bad.wav")));

    // A broken .wav placed in assets/audio by hand shows up as invalid, not hidden.
    QVERIFY(writeFile(project.rootPath + QStringLiteral("/assets/audio/broken.wav"), QByteArray("nope")));

    const QVector<SoundFile> sounds = listSounds(project);
    QCOMPARE(sounds.size(), 3);
    QCOMPARE(sounds.at(0).id, QStringLiteral("assets/audio/broken"));
    QVERIFY(!sounds.at(0).valid);
    QVERIFY(!sounds.at(0).error.isEmpty());
    QCOMPARE(sounds.at(1).id, QStringLiteral("assets/audio/hit"));
    QCOMPARE(sounds.at(1).relative, QStringLiteral("assets/audio/hit.wav"));
    QVERIFY(sounds.at(1).valid);
    QCOMPARE(sounds.at(2).id, QStringLiteral("assets/audio/win"));
    QVERIFY(sounds.at(2).valid);

    QVERIFY2(removeSound(project, QStringLiteral("assets/audio/broken"), &error), qPrintable(error));
    QCOMPARE(listSounds(project).size(), 2);
    QVERIFY(!removeSound(project, QStringLiteral("assets/audio/broken"), &error));
    QVERIFY(!removeSound(project, QStringLiteral("assets/audio/../win"), &error));
    QVERIFY(!removeSound(project, QStringLiteral("win"), &error));
    QVERIFY(QFileInfo::exists(project.rootPath + QStringLiteral("/assets/audio/win.wav")));
}

QTEST_GUILESS_MAIN(TestAssets)
#include "test_assets.moc"
