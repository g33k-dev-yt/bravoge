#include "bravoge/project/assets.h"

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSet>

#include <algorithm>

#include <zlib.h>

namespace bravoge {

namespace {

bool readBytesFile(const QString &path, QByteArray *out, QString *error) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        if (error) *error = QStringLiteral("Cannot open %1: %2").arg(QDir::toNativeSeparators(path), f.errorString());
        return false;
    }
    if (out) *out = f.readAll();
    return true;
}

bool writeBytesFile(const QString &path, const QByteArray &bytes, QString *error) {
    QDir().mkpath(QFileInfo(path).absolutePath());
    QSaveFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        if (error) *error = QStringLiteral("Cannot write %1: %2").arg(QDir::toNativeSeparators(path), f.errorString());
        return false;
    }
    if (f.write(bytes) != bytes.size()) {
        if (error) *error = QStringLiteral("Writing %1 was interrupted.").arg(QDir::toNativeSeparators(path));
        f.cancelWriting();
        return false;
    }
    if (!f.commit()) {
        if (error) *error = QStringLiteral("Cannot finish writing %1: %2").arg(QDir::toNativeSeparators(path), f.errorString());
        return false;
    }
    return true;
}

void appendBe32(QByteArray &out, quint32 v) {
    out.append(static_cast<char>((v >> 24) & 0xFF));
    out.append(static_cast<char>((v >> 16) & 0xFF));
    out.append(static_cast<char>((v >> 8) & 0xFF));
    out.append(static_cast<char>(v & 0xFF));
}

quint32 readBe32(const char *p) {
    const auto *u = reinterpret_cast<const unsigned char *>(p);
    return (static_cast<quint32>(u[0]) << 24) | (static_cast<quint32>(u[1]) << 16) |
           (static_cast<quint32>(u[2]) << 8) | static_cast<quint32>(u[3]);
}

void appendPngChunk(QByteArray &out, const char *type, const QByteArray &data) {
    appendBe32(out, static_cast<quint32>(data.size()));
    QByteArray body(type, 4);
    body.append(data);
    out.append(body);
    appendBe32(out, crc32Bytes(body));
}

} // namespace

// ------------------------------------------------------------------- checksums

quint32 crc32Bytes(const QByteArray &data, quint32 seed) {
    // zlib's crc32 is the same CRC-32 every PNG chunk and ZIP entry uses.
    const uLong start = static_cast<uLong>(seed);
    const uLong value = ::crc32(start, reinterpret_cast<const Bytef *>(data.constData()),
                                static_cast<uInt>(data.size()));
    return static_cast<quint32>(value);
}

QString bytesText(qint64 bytes) {
    if (bytes < 1024) return QStringLiteral("%1 B").arg(bytes);
    if (bytes < 1024 * 1024) return QStringLiteral("%1 KB").arg(QString::number(bytes / 1024.0, 'f', 1));
    return QStringLiteral("%1 MB").arg(QString::number(bytes / (1024.0 * 1024.0), 'f', 2));
}

bool isValidAssetName(const QString &name, QString *reason) {
    static const QRegularExpression pattern(QStringLiteral("^[A-Za-z0-9_][A-Za-z0-9_-]*$"));
    const QString trimmed = name;
    if (trimmed.isEmpty() || trimmed.size() > 48 || !pattern.match(trimmed).hasMatch()) {
        if (reason)
            *reason = QStringLiteral(
                "A name can use letters, digits, '_' and '-', cannot start with '-' and can have "
                "at most 48 characters (got \"%1\").")
                          .arg(name);
        return false;
    }
    return true;
}

// ------------------------------------------------------------ indexed PNG (8-bit)

QByteArray encodeIndexedPng(int width, int height, const QVector<quint8> &pixels,
                            const QVector<QColor> &palette) {
    if (width <= 0 || height <= 0 || pixels.size() != width * height) return QByteArray();

    QByteArray raw;
    raw.reserve((width + 1) * height);
    for (int y = 0; y < height; ++y) {
        raw.append('\0'); // filter type 0 (None) for every scanline
        raw.append(reinterpret_cast<const char *>(pixels.constData() + y * width), width);
    }
    // qCompress writes a zlib stream with a 4-byte big-endian size in front;
    // PNG IDAT wants the zlib stream alone.
    const QByteArray compressed = qCompress(raw, 9);
    if (compressed.size() <= 4) return QByteArray();
    const QByteArray idat = compressed.mid(4);

    QByteArray png;
    png.append("\x89PNG\r\n\x1a\n", 8);

    QByteArray ihdr;
    appendBe32(ihdr, static_cast<quint32>(width));
    appendBe32(ihdr, static_cast<quint32>(height));
    ihdr.append(static_cast<char>(8)); // bit depth
    ihdr.append(static_cast<char>(3)); // colour type 3 = indexed
    ihdr.append(static_cast<char>(0)); // compression
    ihdr.append(static_cast<char>(0)); // filter
    ihdr.append(static_cast<char>(0)); // no interlace
    appendPngChunk(png, "IHDR", ihdr);

    // PLTE always carries 256 entries (unused slots stay black), so any pixel
    // index up to 255 has a slot no matter which palette size the project has.
    QByteArray plte;
    plte.reserve(256 * 3);
    for (int i = 0; i < 256; ++i) {
        const QColor c = i < palette.size() ? palette.at(i) : QColor(Qt::black);
        plte.append(static_cast<char>(c.red()));
        plte.append(static_cast<char>(c.green()));
        plte.append(static_cast<char>(c.blue()));
    }
    appendPngChunk(png, "PLTE", plte);
    appendPngChunk(png, "IDAT", idat);
    appendPngChunk(png, "IEND", QByteArray());
    return png;
}

bool decodeIndexedPng(const QByteArray &bytes, int *width, int *height,
                      QVector<quint8> *pixels, QString *error) {
    auto fail = [&](const QString &message) {
        if (error) *error = message;
        return false;
    };
    static const unsigned char sig[8] = {137, 80, 78, 71, 13, 10, 26, 10};
    if (bytes.size() < 8 || memcmp(bytes.constData(), sig, 8) != 0)
        return fail(QStringLiteral("PNG: not a PNG file (bad signature)."));

    int w = 0, h = 0, bitDepth = 0, colorType = -1, interlace = 0;
    QByteArray idat;
    bool haveIhdr = false;
    bool sawIend = false;
    qsizetype o = 8;
    while (o + 8 <= bytes.size()) {
        const quint32 len = readBe32(bytes.constData() + o);
        const char *type = bytes.constData() + o + 4;
        if (static_cast<quint64>(o) + 8 + len + 4 > static_cast<quint64>(bytes.size()))
            return fail(QStringLiteral("PNG: truncated chunk."));
        const char *data = bytes.constData() + o + 8;
        if (memcmp(type, "IHDR", 4) == 0 && len >= 13) {
            w = static_cast<int>(readBe32(data));
            h = static_cast<int>(readBe32(data + 4));
            bitDepth = static_cast<unsigned char>(data[8]);
            colorType = static_cast<unsigned char>(data[9]);
            interlace = static_cast<unsigned char>(data[12]);
            haveIhdr = true;
        } else if (memcmp(type, "IDAT", 4) == 0) {
            idat.append(data, static_cast<qsizetype>(len));
        } else if (memcmp(type, "IEND", 4) == 0) {
            sawIend = true;
            break;
        }
        o += 8 + static_cast<qsizetype>(len) + 4;
    }
    if (!haveIhdr || w <= 0 || h <= 0 || w > 4096 || h > 4096)
        return fail(QStringLiteral("PNG: missing or invalid IHDR."));
    if (!sawIend)
        return fail(QStringLiteral("PNG: the file ends before the IEND chunk (truncated or incomplete)."));
    if (colorType != 3 || bitDepth != 8)
        return fail(QStringLiteral("PNG: only 8-bit indexed images are supported (export from Aseprite as "
                                   "Indexed, colour type 3)."));
    if (interlace != 0)
        return fail(QStringLiteral("PNG: interlaced images are not supported."));
    if (idat.isEmpty()) return fail(QStringLiteral("PNG: no image data (IDAT)."));

    const qint64 stride = static_cast<qint64>(w) + 1;
    const qint64 rawSize = stride * h;
    QByteArray raw;
    raw.resize(static_cast<qsizetype>(rawSize));
    // zlib stream (as PNG IDAT stores it) into a buffer of exactly the size the
    // header promises; anything else means the file is damaged or lying.
    uLongf rawLen = static_cast<uLongf>(rawSize);
    const int result = ::uncompress(reinterpret_cast<Bytef *>(raw.data()), &rawLen,
                                    reinterpret_cast<const Bytef *>(idat.constData()),
                                    static_cast<uLong>(idat.size()));
    if (result != Z_OK || rawLen != static_cast<uLongf>(rawSize))
        return fail(QStringLiteral("PNG: cannot decompress image data."));

    QVector<quint8> out(w * h, 0);
    QVector<int> prev(w, 0), cur(w, 0);
    for (int y = 0; y < h; ++y) {
        const unsigned char *row = reinterpret_cast<const unsigned char *>(raw.constData()) + y * stride;
        const int filter = row[0];
        const unsigned char *p = row + 1;
        for (int x = 0; x < w; ++x) {
            const int a = x > 0 ? cur[x - 1] : 0;
            const int b = prev[x];
            const int c = x > 0 ? prev[x - 1] : 0;
            int v = p[x];
            switch (filter) {
            case 0: break;
            case 1: v += a; break;
            case 2: v += b; break;
            case 3: v += (a + b) / 2; break;
            case 4: {
                const int pp = a + b - c;
                const int pa = qAbs(pp - a), pb = qAbs(pp - b), pc = qAbs(pp - c);
                v += (pa <= pb && pa <= pc) ? a : (pb <= pc ? b : c);
                break;
            }
            default: return fail(QStringLiteral("PNG: unknown scanline filter %1.").arg(filter));
            }
            cur[x] = v & 0xFF;
        }
        for (int x = 0; x < w; ++x) out[y * w + x] = static_cast<quint8>(cur[x]);
        prev = cur;
    }
    if (width) *width = w;
    if (height) *height = h;
    if (pixels) *pixels = out;
    return true;
}

// ------------------------------------------------------------------- sprites

bool SpriteDocument::isValid(QString *reason) const {
    auto fail = [&](const QString &message) {
        if (reason) *reason = message;
        return false;
    };
    if (width <= 0 || height <= 0 || width > kMaxSide || height > kMaxSide)
        return fail(QStringLiteral("The sprite sheet must be between 1x1 and %1x%1 pixels (got %2x%3).")
                        .arg(kMaxSide).arg(width).arg(height));
    if (pixels.size() != width * height)
        return fail(QStringLiteral("The sprite sheet pixel buffer does not match its %1x%2 size.").arg(width).arg(height));
    if (transparentIndex < 0 || transparentIndex > 255)
        return fail(QStringLiteral("transparent_index must be between 0 and 255."));
    QSet<QString> seen;
    for (const SpriteRect &r : sprites) {
        QString nameReason;
        if (!isValidAssetName(r.name, &nameReason))
            return fail(QStringLiteral("Sprite \"%1\": %2").arg(r.name, nameReason));
        if (seen.contains(r.name))
            return fail(QStringLiteral("Two sprites are named \"%1\".").arg(r.name));
        seen.insert(r.name);
        if (r.w <= 0 || r.h <= 0 || r.x < 0 || r.y < 0 ||
            r.x + r.w > width || r.y + r.h > height)
            return fail(QStringLiteral("Sprite \"%1\" (%2x%3 at %4,%5) does not fit inside the %6x%7 sheet.")
                            .arg(r.name).arg(r.w).arg(r.h).arg(r.x).arg(r.y).arg(width).arg(height));
    }
    return true;
}

quint8 SpriteDocument::pixel(int x, int y) const {
    if (x < 0 || y < 0 || x >= width || y >= height) return static_cast<quint8>(transparentIndex);
    return pixels.at(y * width + x);
}

void SpriteDocument::setPixel(int x, int y, quint8 index) {
    if (x < 0 || y < 0 || x >= width || y >= height) return;
    pixels[y * width + x] = index;
}

int SpriteDocument::indexOfSprite(const QString &name) const {
    for (int i = 0; i < sprites.size(); ++i)
        if (sprites.at(i).name == name) return i;
    return -1;
}

const SpriteRect *SpriteDocument::findSprite(const QString &name) const {
    const int i = indexOfSprite(name);
    return i >= 0 ? &sprites.at(i) : nullptr;
}

SpriteDocument starterSpriteDocument() {
    SpriteDocument doc;
    doc.width = 32;
    doc.height = 16;
    doc.transparentIndex = 0;
    doc.pixels.fill(0, doc.width * doc.height);

    // 8x8 pixel art using the default palette indices: 0 transparent,
    // 1 cream, 2 lime, 3 pink, 4 blue, 5 orange, 6 green, 13 dark blue, 14 white, 15 black.
    static const int kHero[64] = {
        0,0,0,2,2,0,0,0,
        0,0,2,2,2,2,0,0,
        0,2,1,1,1,1,2,0,
        0,2,1,15,15,1,2,0,
        0,2,1,1,1,1,2,0,
        0,0,2,6,6,2,0,0,
        0,0,2,6,6,2,0,0,
        0,0,6,0,0,6,0,0,
    };
    static const int kGem[64] = {
        0,0,0,3,3,0,0,0,
        0,0,3,3,3,3,0,0,
        0,3,3,14,14,3,3,0,
        3,3,14,14,3,3,3,3,
        0,3,3,3,3,3,3,0,
        0,0,3,3,3,3,0,0,
        0,0,0,3,3,0,0,0,
        0,0,0,14,0,0,0,0,
    };
    static const int kTile[64] = {
        4,4,4,4,4,4,4,4,
        4,1,1,4,4,1,1,4,
        4,1,1,4,4,1,1,4,
        4,4,4,4,4,4,4,4,
        4,4,1,1,4,4,1,1,
        4,4,1,1,4,4,1,1,
        4,4,4,4,4,4,4,4,
        13,13,13,13,13,13,13,13,
    };
    static const int kGrass[64] = {
        0,0,2,0,0,2,0,0,
        0,2,2,0,2,2,2,0,
        2,2,6,2,2,2,6,2,
        2,6,6,6,2,6,6,6,
        6,6,6,6,6,6,6,6,
        6,6,6,6,6,6,6,6,
        6,6,6,6,6,6,6,6,
        13,13,13,13,13,13,13,13,
    };
    struct SheetPart {
        const char *name;
        int x;
        const int *pixels;
    };
    const SheetPart parts[] = {{"hero", 0, kHero}, {"gem", 8, kGem}, {"tile", 16, kTile}, {"grass", 24, kGrass}};
    for (const SheetPart &part : parts) {
        for (int y = 0; y < 8; ++y)
            for (int x = 0; x < 8; ++x)
                doc.setPixel(part.x + x, y, static_cast<quint8>(part.pixels[y * 8 + x]));
        SpriteRect r;
        r.name = QString::fromLatin1(part.name);
        r.x = part.x;
        r.y = 0;
        r.w = 8;
        r.h = 8;
        doc.sprites.append(r);
    }
    return doc;
}

QString spriteJsonText(const SpriteDocument &doc) {
    QJsonObject root;
    root.insert(QStringLiteral("sheet"),
                doc.sheet.isEmpty() ? QStringLiteral("assets/sprites.png") : doc.sheet);
    root.insert(QStringLiteral("transparent_index"), doc.transparentIndex);
    QJsonObject sprites;
    for (const SpriteRect &r : doc.sprites) {
        QJsonObject o;
        o.insert(QStringLiteral("x"), r.x);
        o.insert(QStringLiteral("y"), r.y);
        o.insert(QStringLiteral("w"), r.w);
        o.insert(QStringLiteral("h"), r.h);
        sprites.insert(r.name, o);
    }
    root.insert(QStringLiteral("sprites"), sprites);
    return QString::fromUtf8(QJsonDocument(root).toJson(QJsonDocument::Indented));
}

bool parseSpriteJson(const QString &text, SpriteDocument *doc, QString *error) {
    auto fail = [&](const QString &message) {
        if (error) *error = QStringLiteral("assets/sprites.json: ") + message;
        return false;
    };
    QJsonParseError perr{};
    const QJsonDocument json = QJsonDocument::fromJson(text.toUtf8(), &perr);
    if (perr.error != QJsonParseError::NoError)
        return fail(QStringLiteral("not valid JSON (offset %1): %2").arg(perr.offset).arg(perr.errorString()));
    if (!json.isObject()) return fail(QStringLiteral("expected a JSON object."));
    const QJsonObject root = json.object();

    SpriteDocument out;
    if (root.contains(QStringLiteral("sheet"))) {
        if (!root.value(QStringLiteral("sheet")).isString())
            return fail(QStringLiteral("\"sheet\" must be text."));
        out.sheet = root.value(QStringLiteral("sheet")).toString();
    }
    if (root.contains(QStringLiteral("transparent_index"))) {
        const QJsonValue t = root.value(QStringLiteral("transparent_index"));
        if (!t.isDouble()) return fail(QStringLiteral("\"transparent_index\" must be a number."));
        const int idx = t.toInt(-1);
        if (idx < 0 || idx > 255)
            return fail(QStringLiteral("\"transparent_index\" must be between 0 and 255."));
        out.transparentIndex = idx;
    }
    if (!root.value(QStringLiteral("sprites")).isObject())
        return fail(QStringLiteral("missing the \"sprites\" object."));
    const QJsonObject sprites = root.value(QStringLiteral("sprites")).toObject();
    for (auto it = sprites.constBegin(); it != sprites.constEnd(); ++it) {
        QString nameReason;
        if (!isValidAssetName(it.key(), &nameReason))
            return fail(QStringLiteral("sprite name \"%1\": %2").arg(it.key(), nameReason));
        if (!it.value().isObject()) return fail(QStringLiteral("sprite \"%1\" must be an object.").arg(it.key()));
        const QJsonObject o = it.value().toObject();
        auto number = [&](const char *key, int *out) {
            const QJsonValue v = o.value(QString::fromLatin1(key));
            if (!v.isDouble()) {
                if (error)
                    *error = QStringLiteral("assets/sprites.json: sprite \"%1\" is missing the numeric field \"%2\".")
                                 .arg(it.key(), QString::fromLatin1(key));
                return false;
            }
            *out = v.toInt();
            return true;
        };
        SpriteRect r;
        r.name = it.key();
        if (!number("x", &r.x) || !number("y", &r.y) || !number("w", &r.w) || !number("h", &r.h))
            return false;
        if (r.w <= 0 || r.h <= 0 || r.x < 0 || r.y < 0)
            return fail(QStringLiteral("sprite \"%1\" has an invalid rectangle (x=%2, y=%3, w=%4, h=%5).")
                            .arg(r.name).arg(r.x).arg(r.y).arg(r.w).arg(r.h));
        out.sprites.append(r);
    }
    if (doc) *doc = out;
    return true;
}

bool loadSpriteDocument(const Project &project, SpriteDocument *doc, Palette *palette, QString *error) {
    if (!project.isOpen()) {
        if (error) *error = QStringLiteral("There is no open project.");
        return false;
    }
    if (palette) {
        QString perr;
        const Palette loaded = Palette::load(project.paletteAbsolutePath(), &perr);
        if (loaded.colors.isEmpty()) {
            if (error) *error = perr.isEmpty() ? QStringLiteral("Cannot read the palette.") : perr;
            return false;
        }
        *palette = loaded;
    }

    const QString pngPath = project.resolveInside(QStringLiteral("assets/sprites.png"));
    const QString jsonPath = project.resolveInside(QStringLiteral("assets/sprites.json"));
    if (pngPath.isEmpty() || jsonPath.isEmpty()) {
        if (error) *error = QStringLiteral("The sprite paths point outside the project folder.");
        return false;
    }
    const bool hasPng = QFileInfo::exists(pngPath);
    const bool hasJson = QFileInfo::exists(jsonPath);
    if (!hasPng && !hasJson) {
        if (error) *error = QStringLiteral("The project has no sprite sheet yet (assets/sprites.png and assets/sprites.json).");
        return false;
    }
    if (!hasPng) {
        if (error) *error = QStringLiteral("assets/sprites.json exists, but assets/sprites.png is missing.");
        return false;
    }
    if (!hasJson) {
        if (error) *error = QStringLiteral("assets/sprites.png exists, but assets/sprites.json is missing.");
        return false;
    }

    QByteArray png;
    if (!readBytesFile(pngPath, &png, error)) return false;
    SpriteDocument out;
    int w = 0, h = 0;
    QVector<quint8> pixels;
    QString derr;
    if (!decodeIndexedPng(png, &w, &h, &pixels, &derr)) {
        if (error) *error = QStringLiteral("assets/sprites.png: ") + derr;
        return false;
    }

    QString text;
    {
        QFile f(jsonPath);
        if (!f.open(QIODevice::ReadOnly)) {
            if (error) *error = QStringLiteral("Cannot open assets/sprites.json: %1").arg(f.errorString());
            return false;
        }
        text = QString::fromUtf8(f.readAll());
    }
    if (!parseSpriteJson(text, &out, error)) return false;
    out.width = w;
    out.height = h;
    out.pixels = pixels;

    QString reason;
    if (!out.isValid(&reason)) {
        if (error) *error = QStringLiteral("assets/sprites.json: ") + reason;
        return false;
    }
    if (doc) *doc = out;
    return true;
}

bool saveSpriteDocument(const Project &project, const SpriteDocument &doc, const Palette &palette,
                        QString *error) {
    if (!project.isOpen()) {
        if (error) *error = QStringLiteral("There is no open project.");
        return false;
    }
    QString reason;
    if (!doc.isValid(&reason)) {
        if (error) *error = reason;
        return false;
    }
    if (palette.colors.size() < 1 || palette.colors.size() > Palette::kMaxColors) {
        if (error) *error = QStringLiteral("The palette has an invalid number of colours.");
        return false;
    }
    // Every pixel and the transparent index must point at a real palette slot,
    // otherwise the PNG would show a colour the palette file does not define.
    if (doc.transparentIndex >= palette.colors.size()) {
        if (error)
            *error = QStringLiteral("transparent_index %1 is outside the palette (%2 colours).")
                         .arg(doc.transparentIndex).arg(palette.colors.size());
        return false;
    }
    for (int i = 0; i < doc.pixels.size(); ++i) {
        if (doc.pixels.at(i) >= palette.colors.size()) {
            if (error)
                *error = QStringLiteral("Pixel (%1, %2) uses colour index %3, but the palette has %4 colours.")
                             .arg(i % doc.width).arg(i / doc.width).arg(doc.pixels.at(i)).arg(palette.colors.size());
            return false;
        }
    }

    const QString pngPath = project.resolveInside(QStringLiteral("assets/sprites.png"));
    const QString jsonPath = project.resolveInside(QStringLiteral("assets/sprites.json"));
    if (pngPath.isEmpty() || jsonPath.isEmpty()) {
        if (error) *error = QStringLiteral("The sprite paths point outside the project folder.");
        return false;
    }

    // Palette first (the PNG's PLTE is built from it), PNG second, sprites.json
    // last: the JSON is the commit marker for the pair.
    if (!palette.save(project.paletteAbsolutePath(), error)) return false;
    const QByteArray png = encodeIndexedPng(doc.width, doc.height, doc.pixels, palette.colors);
    if (png.isEmpty()) {
        if (error) *error = QStringLiteral("Could not encode assets/sprites.png.");
        return false;
    }
    if (!writeBytesFile(pngPath, png, error)) return false;
    if (!writeBytesFile(jsonPath, spriteJsonText(doc).toUtf8(), error)) return false;
    return true;
}

// ---------------------------------------------------------------------- maps

bool TileMapDocument::inBounds(int tx, int ty) const {
    return tx >= 0 && ty >= 0 && tx < width && ty < height;
}

QString TileMapDocument::cell(int tx, int ty) const {
    if (!inBounds(tx, ty)) return QString();
    const int i = ty * width + tx;
    return i < cells.size() ? cells.at(i) : QString();
}

void TileMapDocument::setCell(int tx, int ty, const QString &spriteName) {
    if (!inBounds(tx, ty)) return;
    const int i = ty * width + tx;
    if (i >= 0 && i < cells.size()) cells[i] = spriteName;
}

QStringList TileMapDocument::usedSprites() const {
    QStringList out;
    for (const QString &c : cells)
        if (!c.isEmpty() && !out.contains(c)) out << c;
    out.sort();
    return out;
}

QString mapJsonText(const TileMapDocument &map) {
    QJsonObject root;
    root.insert(QStringLiteral("name"), map.name);
    root.insert(QStringLiteral("tile_size"), map.tileSize);
    root.insert(QStringLiteral("width"), map.width);
    root.insert(QStringLiteral("height"), map.height);
    QJsonArray cells;
    for (const QString &c : map.cells) cells.append(c);
    root.insert(QStringLiteral("cells"), cells);
    return QString::fromUtf8(QJsonDocument(root).toJson(QJsonDocument::Indented));
}

bool parseMapJson(const QString &text, TileMapDocument *map, QString *error) {
    auto fail = [&](const QString &message) {
        if (error) *error = message;
        return false;
    };
    QJsonParseError perr{};
    const QJsonDocument json = QJsonDocument::fromJson(text.toUtf8(), &perr);
    if (perr.error != QJsonParseError::NoError)
        return fail(QStringLiteral("Map is not valid JSON (offset %1): %2").arg(perr.offset).arg(perr.errorString()));
    if (!json.isObject()) return fail(QStringLiteral("Map must be a JSON object."));
    const QJsonObject root = json.object();

    TileMapDocument out;
    if (!root.value(QStringLiteral("name")).isString() ||
        root.value(QStringLiteral("name")).toString().trimmed().isEmpty())
        return fail(QStringLiteral("Map needs a non-empty \"name\"."));
    out.name = root.value(QStringLiteral("name")).toString().trimmed();
    if (out.name.size() > 48) return fail(QStringLiteral("Map \"name\" can have at most 48 characters."));

    if (root.contains(QStringLiteral("tile_size"))) {
        const QJsonValue t = root.value(QStringLiteral("tile_size"));
        if (!t.isDouble()) return fail(QStringLiteral("Map field \"tile_size\" must be a number."));
        out.tileSize = t.toInt(-1);
    }
    if (out.tileSize < 1 || out.tileSize > 64)
        return fail(QStringLiteral("Map \"tile_size\" must be between 1 and 64 (got %1).").arg(out.tileSize));

    const QJsonValue wv = root.value(QStringLiteral("width"));
    const QJsonValue hv = root.value(QStringLiteral("height"));
    if (!wv.isDouble() || !hv.isDouble())
        return fail(QStringLiteral("Map needs numeric \"width\" and \"height\"."));
    out.width = wv.toInt(0);
    out.height = hv.toInt(0);
    if (out.width < 1 || out.height < 1 || out.width > TileMapDocument::kMaxDimension ||
        out.height > TileMapDocument::kMaxDimension)
        return fail(QStringLiteral("Map size %1x%2 is outside 1..%3 tiles per side.")
                        .arg(out.width).arg(out.height).arg(TileMapDocument::kMaxDimension));

    const QJsonValue cv = root.value(QStringLiteral("cells"));
    if (!cv.isArray()) return fail(QStringLiteral("Map needs a \"cells\" array."));
    const QJsonArray cells = cv.toArray();
    if (cells.size() != out.width * out.height)
        return fail(QStringLiteral("Map has %1 cells, but width x height is %2 x %3 = %4.")
                        .arg(cells.size()).arg(out.width).arg(out.height).arg(out.width * out.height));
    out.cells.reserve(cells.size());
    for (int i = 0; i < cells.size(); ++i) {
        const QJsonValue c = cells.at(i);
        if (!c.isString())
            return fail(QStringLiteral("cells[%1] must be a sprite name or an empty string.").arg(i));
        const QString name = c.toString();
        QString nameReason;
        if (!name.isEmpty() && !isValidAssetName(name, &nameReason))
            return fail(QStringLiteral("cells[%1]: %2").arg(i).arg(nameReason));
        out.cells.append(name);
    }
    if (map) *map = out;
    return true;
}

QStringList listMapFiles(const Project &project) {
    QStringList out;
    if (!project.isOpen()) return out;
    const QString dir = project.resolveInside(QStringLiteral("assets/maps"));
    if (dir.isEmpty()) return out;
    QDir d(dir);
    if (!d.exists()) return out;
    const QStringList files = d.entryList({QStringLiteral("*.json")}, QDir::Files, QDir::Name);
    for (const QString &file : files) out << QFileInfo(file).completeBaseName();
    out.removeDuplicates();
    out.sort();
    return out;
}

bool loadMapDocument(const Project &project, const QString &stem, TileMapDocument *map, QString *error) {
    const QString path = project.resolveInside(QStringLiteral("assets/maps/%1.json").arg(stem));
    if (path.isEmpty()) {
        if (error) *error = QStringLiteral("The map path points outside the project folder.");
        return false;
    }
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        if (error) *error = QStringLiteral("Cannot open assets/maps/%1.json: %2").arg(stem, f.errorString());
        return false;
    }
    TileMapDocument doc;
    if (!parseMapJson(QString::fromUtf8(f.readAll()), &doc, error)) return false;
    doc.fileName = stem;
    if (map) *map = doc;
    return true;
}

bool saveMapDocument(const Project &project, const TileMapDocument &map, QString *error) {
    QString reason;
    if (!isValidAssetName(map.fileName, &reason)) {
        if (error) *error = QStringLiteral("Map file name: ") + reason;
        return false;
    }
    if (map.name.trimmed().isEmpty() || map.name.size() > 48) {
        if (error) *error = QStringLiteral("A map needs a name of 1 to 48 characters.");
        return false;
    }
    if (map.width < 1 || map.height < 1 || map.width > TileMapDocument::kMaxDimension ||
        map.height > TileMapDocument::kMaxDimension || map.cells.size() != map.width * map.height) {
        if (error) *error = QStringLiteral("Map \"%1\" has an invalid size or cell count.").arg(map.name);
        return false;
    }
    if (map.tileSize < 1 || map.tileSize > 64) {
        if (error) *error = QStringLiteral("Map \"%1\" has an invalid tile_size.").arg(map.name);
        return false;
    }
    for (int i = 0; i < map.cells.size(); ++i) {
        QString nameReason;
        if (!map.cells.at(i).isEmpty() && !isValidAssetName(map.cells.at(i), &nameReason)) {
            if (error) *error = QStringLiteral("Map \"%1\" cell %2: %3").arg(map.name).arg(i).arg(nameReason);
            return false;
        }
    }
    const QString path = project.resolveInside(QStringLiteral("assets/maps/%1.json").arg(map.fileName));
    if (path.isEmpty()) {
        if (error) *error = QStringLiteral("The map path points outside the project folder.");
        return false;
    }
    return writeBytesFile(path, mapJsonText(map).toUtf8(), error);
}

bool deleteMapFile(const Project &project, const QString &stem, QString *error) {
    const QString path = project.resolveInside(QStringLiteral("assets/maps/%1.json").arg(stem));
    if (path.isEmpty() || !QFileInfo::exists(path)) {
        if (error) *error = QStringLiteral("assets/maps/%1.json does not exist.").arg(stem);
        return false;
    }
    if (!QFile::remove(path)) {
        if (error) *error = QStringLiteral("Cannot delete assets/maps/%1.json.").arg(stem);
        return false;
    }
    return true;
}

// --------------------------------------------------------------------- audio

namespace {

quint32 le32(const QByteArray &b, qsizetype o) {
    const auto *u = reinterpret_cast<const unsigned char *>(b.constData() + o);
    return static_cast<quint32>(u[0]) | (static_cast<quint32>(u[1]) << 8) |
           (static_cast<quint32>(u[2]) << 16) | (static_cast<quint32>(u[3]) << 24);
}

quint16 le16(const QByteArray &b, qsizetype o) {
    const auto *u = reinterpret_cast<const unsigned char *>(b.constData() + o);
    return static_cast<quint16>(u[0] | (u[1] << 8));
}

} // namespace

bool inspectWav(const QByteArray &bytes, WavInfo *info, QString *error) {
    auto fail = [&](const QString &message) {
        if (error) *error = message;
        return false;
    };
    if (bytes.size() < 44)
        return fail(QStringLiteral("WAV file is too short for a RIFF/WAVE header (at least 44 bytes)."));
    if (memcmp(bytes.constData(), "RIFF", 4) != 0 || memcmp(bytes.constData() + 8, "WAVE", 4) != 0)
        return fail(QStringLiteral("Not a RIFF/WAVE file."));

    WavInfo out;
    bool haveFmt = false, haveData = false;
    qint64 dataOffset = 0, dataLength = 0;
    qint64 o = 12;
    while (o + 8 <= bytes.size()) {
        const char *id = bytes.constData() + o;
        const quint32 chunk = le32(bytes, o + 4);
        if (memcmp(id, "fmt ", 4) == 0 && o + 24 <= bytes.size()) {
            out.formatTag = le16(bytes, o + 8);
            out.channels = le16(bytes, o + 10);
            out.rate = static_cast<int>(le32(bytes, o + 12));
            out.bits = le16(bytes, o + 22);
            haveFmt = true;
        } else if (memcmp(id, "data", 4) == 0) {
            dataOffset = o + 8;
            dataLength = static_cast<qint64>(chunk);
            haveData = true;
            break;
        }
        o += 8 + static_cast<qint64>(chunk) + (chunk & 1u ? 1 : 0);
    }
    if (!haveFmt) return fail(QStringLiteral("WAV is missing the \"fmt \" chunk."));
    if (!haveData) return fail(QStringLiteral("WAV is missing the \"data\" chunk."));
    if (out.formatTag != 1)
        return fail(QStringLiteral("WAV format tag %1 is not PCM (only uncompressed PCM, tag 1, is supported).")
                        .arg(out.formatTag));
    if (out.channels < 1 || out.channels > 8)
        return fail(QStringLiteral("WAV has an invalid channel count (%1).").arg(out.channels));
    if (out.rate < 1)
        return fail(QStringLiteral("WAV has an invalid sample rate (%1 Hz).").arg(out.rate));
    if (out.bits != 8 && out.bits != 16)
        return fail(QStringLiteral("WAV uses %1-bit samples; Bravo plays 8-bit or 16-bit PCM only.").arg(out.bits));
    if (dataLength <= 0)
        return fail(QStringLiteral("WAV has an empty \"data\" chunk."));
    if (dataOffset + dataLength > bytes.size())
        return fail(QStringLiteral("WAV \"data\" chunk is cut off (header says %1 bytes, file has %2).")
                        .arg(dataLength).arg(bytes.size() - dataOffset));

    out.dataBytes = dataLength;
    const qint64 frameBytes = (out.bits / 8) * out.channels;
    const qint64 frames = dataLength / frameBytes;
    out.seconds = out.rate > 0 ? static_cast<double>(frames) / static_cast<double>(out.rate) : 0.0;
    if (info) *info = out;
    return true;
}

QString describeWav(const WavInfo &info) {
    const QString channels = info.channels == 1 ? QStringLiteral("mono")
                            : info.channels == 2 ? QStringLiteral("stereo")
                                                 : QStringLiteral("%1 channels").arg(info.channels);
    return QStringLiteral("%1 Hz, %2, %3-bit PCM, %4 s")
        .arg(info.rate)
        .arg(channels)
        .arg(info.bits)
        .arg(QString::number(info.seconds, 'f', 2));
}

QVector<SoundFile> listSounds(const Project &project) {
    QVector<SoundFile> out;
    if (!project.isOpen()) return out;
    const QString dir = project.resolveInside(QStringLiteral("assets/audio"));
    if (dir.isEmpty() || !QDir(dir).exists()) return out;

    QDirIterator it(dir, QDir::Files, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QString abs = QFileInfo(it.next()).absoluteFilePath();
        if (!abs.endsWith(QStringLiteral(".wav"), Qt::CaseInsensitive)) continue;
        SoundFile s;
        s.absolute = abs;
        const QString rel = QDir(dir).relativeFilePath(abs);
        s.relative = QStringLiteral("assets/audio/") + QDir::fromNativeSeparators(rel);
        // Bravo registers a sound under the package path minus ".wav", so
        // the game calls play("assets/audio/win") and not play("win").
        QString id = s.relative;
        id.chop(4); // ".wav"
        s.id = id;
        QFile f(abs);
        if (!f.open(QIODevice::ReadOnly)) {
            s.error = QStringLiteral("Cannot read the file: %1").arg(f.errorString());
        } else {
            const QByteArray bytes = f.readAll();
            s.size = bytes.size();
            s.valid = inspectWav(bytes, &s.info, &s.error);
        }
        out.append(s);
    }
    std::sort(out.begin(), out.end(), [](const SoundFile &a, const SoundFile &b) { return a.id < b.id; });
    return out;
}

bool importSound(const Project &project, const QString &sourceWav, const QString &soundName,
                 SoundFile *imported, QString *error) {
    auto fail = [&](const QString &message) {
        if (error) *error = message;
        return false;
    };
    if (!project.isOpen()) return fail(QStringLiteral("There is no open project."));
    QString nameReason;
    if (!isValidAssetName(soundName, &nameReason))
        return fail(QStringLiteral("Sound name: ") + nameReason);

    QByteArray bytes;
    if (!readBytesFile(sourceWav, &bytes, error)) return false;
    WavInfo info;
    QString wavError;
    if (!inspectWav(bytes, &info, &wavError))
        return fail(QStringLiteral("%1: %2").arg(QFileInfo(sourceWav).fileName(), wavError));

    const QString dir = project.resolveInside(QStringLiteral("assets/audio"));
    if (dir.isEmpty()) return fail(QStringLiteral("The audio folder points outside the project folder."));
    const QString target = QDir(dir).filePath(soundName + QStringLiteral(".wav"));
    if (QFileInfo::exists(target))
        return fail(QStringLiteral("A sound named \"%1\" already exists in assets/audio.").arg(soundName));
    if (!QDir().mkpath(dir)) return fail(QStringLiteral("Cannot create the assets/audio folder."));
    if (!writeBytesFile(target, bytes, error)) return false;

    if (imported) {
        SoundFile s;
        s.id = QStringLiteral("assets/audio/") + soundName;
        s.relative = QStringLiteral("assets/audio/%1.wav").arg(soundName);
        s.absolute = QFileInfo(target).absoluteFilePath();
        s.size = bytes.size();
        s.valid = true;
        s.info = info;
        *imported = s;
    }
    return true;
}

bool removeSound(const Project &project, const QString &soundId, QString *error) {
    auto fail = [&](const QString &message) {
        if (error) *error = message;
        return false;
    };
    if (!project.isOpen()) return fail(QStringLiteral("There is no open project."));
    if (soundId.isEmpty() || soundId.contains(QLatin1String("..")) || soundId.contains(QLatin1Char('\\')) ||
        soundId.contains(QLatin1Char(':')))
        return fail(QStringLiteral("Invalid sound id \"%1\".").arg(soundId));
    const QString relative = soundId + QStringLiteral(".wav");
    if (!relative.startsWith(QStringLiteral("assets/audio/"), Qt::CaseInsensitive))
        return fail(QStringLiteral("Sound \"%1\" is not inside assets/audio.").arg(soundId));
    const QString path = project.resolveInside(relative);
    if (path.isEmpty() || !QFileInfo::exists(path))
        return fail(QStringLiteral("Sound \"%1\" does not exist in assets/audio.").arg(soundId));
    if (!QFile::remove(path)) return fail(QStringLiteral("Cannot delete %1.").arg(QDir::toNativeSeparators(path)));
    return true;
}

} // namespace bravoge
