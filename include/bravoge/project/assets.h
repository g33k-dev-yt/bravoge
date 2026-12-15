#pragma once

#include <QByteArray>
#include <QColor>
#include <QString>
#include <QStringList>
#include <QVector>

#include "bravoge/project/project.h"

namespace bravoge {

// ------------------------------------------------------------------- checksums

/// CRC-32 (zlib polynomial), usable for PNG chunks and ZIP entries.
quint32 crc32Bytes(const QByteArray &data, quint32 seed = 0);

/// "512 B", "1.5 KB", "2.3 MB": always the same formatting in UI and logs.
QString bytesText(qint64 bytes);

/// Sprite names, map file names and sound ids: letters, digits, '_' and '-',
/// never starting with '-' and at most 48 characters.
bool isValidAssetName(const QString &name, QString *reason = nullptr);

// ------------------------------------------------------------ indexed PNG (8-bit)

/// Encodes an 8-bit indexed, non-interlaced PNG (colour type 3) exactly like the
/// one Bravo's decodeIndexedPng accepts: one byte per pixel, PLTE from `palette`.
QByteArray encodeIndexedPng(int width, int height, const QVector<quint8> &pixels,
                            const QVector<QColor> &palette);

/// Decodes an 8-bit indexed, non-interlaced PNG back to palette indices.
bool decodeIndexedPng(const QByteArray &bytes, int *width, int *height,
                      QVector<quint8> *pixels, QString *error);

// ------------------------------------------------------------------- sprites

struct SpriteRect {
    QString name;
    int x = 0, y = 0, w = 0, h = 0;
};

/// An editable sprite sheet: palette-index pixels plus named rectangles. The
/// on-disk pair is always assets/sprites.png + assets/sprites.json.
struct SpriteDocument {
    static constexpr int kMaxSide = 1024;

    int width = 0;
    int height = 0;
    int transparentIndex = 0;
    QVector<quint8> pixels; // row-major, width * height
    QVector<SpriteRect> sprites;
    QString sheet = QStringLiteral("assets/sprites.png");

    bool isValid(QString *reason = nullptr) const;
    quint8 pixel(int x, int y) const;
    void setPixel(int x, int y, quint8 index);
    int indexOfSprite(const QString &name) const;
    const SpriteRect *findSprite(const QString &name) const;
};

/// The sheet every new project starts with: 32x16 pixels and four 8x8 sprites
/// (hero, gem, tile, grass) drawn with the default 16-colour palette.
SpriteDocument starterSpriteDocument();

/// Loads assets/sprites.png + assets/sprites.json. When `palette` is given the
/// project palette is loaded too. Rectangles outside the sheet are an error.
bool loadSpriteDocument(const Project &project, SpriteDocument *doc, Palette *palette, QString *error);
bool saveSpriteDocument(const Project &project, const SpriteDocument &doc, const Palette &palette,
                        QString *error);
QString spriteJsonText(const SpriteDocument &doc);
bool parseSpriteJson(const QString &text, SpriteDocument *doc, QString *error);

// ---------------------------------------------------------------------- maps

/// One map from assets/maps/<file>.json; cells hold sprite names, "" is empty.
struct TileMapDocument {
    static constexpr int kDefaultTileSize = 8;
    static constexpr int kMaxDimension = 256;

    QString fileName; // stem: "garden" -> assets/maps/garden.json
    QString name;
    int tileSize = kDefaultTileSize;
    int width = 0, height = 0;
    QStringList cells; // width * height

    bool inBounds(int tx, int ty) const;
    QString cell(int tx, int ty) const;
    void setCell(int tx, int ty, const QString &spriteName);
    QStringList usedSprites() const;
};

QString mapJsonText(const TileMapDocument &map);
bool parseMapJson(const QString &text, TileMapDocument *map, QString *error);
/// Stems of the map files in assets/maps/*.json, sorted by name.
QStringList listMapFiles(const Project &project);
bool loadMapDocument(const Project &project, const QString &stem, TileMapDocument *map, QString *error);
bool saveMapDocument(const Project &project, const TileMapDocument &map, QString *error);
bool deleteMapFile(const Project &project, const QString &stem, QString *error);

// --------------------------------------------------------------------- audio

struct WavInfo {
    int formatTag = 0;
    int channels = 0;
    int rate = 0;
    int bits = 0;
    qint64 dataBytes = 0;
    double seconds = 0.0;
};

/// Mirrors what Bravo's WAV loader actually plays (sdl_audio.cpp): RIFF/WAVE,
/// fmt + data chunks, PCM, 8 or 16 bits, channels > 0, rate > 0, data in file.
bool inspectWav(const QByteArray &bytes, WavInfo *info, QString *error);
QString describeWav(const WavInfo &info); // "22050 Hz, mono, 16-bit PCM, 0.50 s"

struct SoundFile {
    QString id;       // play("id"): package path without ".wav", e.g. "assets/audio/win"
    QString relative; // "assets/audio/win.wav"
    QString absolute;
    qint64 size = 0;
    bool valid = false;
    WavInfo info;
    QString error;
};

/// Every .wav under assets/audio (recursively), sorted by id. Unreadable or
/// invalid files are returned with valid == false and the reason in `error`.
QVector<SoundFile> listSounds(const Project &project);
bool importSound(const Project &project, const QString &sourceWav, const QString &soundName,
                 SoundFile *imported, QString *error);
bool removeSound(const Project &project, const QString &soundId, QString *error);

} // namespace bravoge
