#include "bravoge/project/package.h"

#include "bravoge/project/assets.h"
#include "bravoge/project/easyscript_lint.h"
#include "bravoge/project/extras.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSet>

#include <zlib.h>

namespace bravoge {

// -------------------------------------------------------------- ValidationResult

int ValidationResult::errorCount() const {
    int n = 0;
    for (const ValidationIssue &i : issues)
        if (i.severity == ValidationIssue::Error) ++n;
    return n;
}

int ValidationResult::warningCount() const {
    int n = 0;
    for (const ValidationIssue &i : issues)
        if (i.severity == ValidationIssue::Warning) ++n;
    return n;
}

QStringList ValidationResult::lines() const {
    QStringList out;
    for (const ValidationIssue &i : issues) {
        const QString tag = i.severity == ValidationIssue::Error ? QStringLiteral("ERROR  ")
                                                                 : QStringLiteral("WARNING");
        out << QStringLiteral("%1 %2: %3").arg(tag, i.file, i.message);
    }
    return out;
}

// --------------------------------------------------------------- path rules

bool isSafePackagePath(const QString &path) {
    if (path.isEmpty()) return false;
    if (path.startsWith(QLatin1Char('/')) || path.startsWith(QLatin1Char('\\'))) return false;
    if (path.size() >= 2 && path.at(1) == QLatin1Char(':')) return false;
    const QStringList parts = path.split(QLatin1Char('/'));
    for (const QString &part : parts) {
        if (part == QLatin1String("..") || part == QLatin1String(".")) return false;
        if (part.contains(QLatin1Char('\\'))) return false;
    }
    return true;
}

// ------------------------------------------------------------------ helpers

namespace {

bool hasErrors(const QVector<ValidationIssue> &issues) {
    for (const ValidationIssue &i : issues)
        if (i.severity == ValidationIssue::Error) return true;
    return false;
}

// Mirrors Bravo's loadPaletteJson: a bare array or {"colors": [...]}, 2..256
// entries, every entry a "#RRGGBB" string. Named colours such as "red" load in
// some JSON readers but Bravo rejects them, so the exporter must too.
bool parsePaletteStrict(const QByteArray &bytes, Palette *palette, QString *error) {
    auto fail = [&](const QString &message) {
        if (error) *error = message;
        return false;
    };
    QJsonParseError perr{};
    const QJsonDocument doc = QJsonDocument::fromJson(bytes, &perr);
    if (perr.error != QJsonParseError::NoError)
        return fail(QStringLiteral("is not valid JSON (offset %1): %2").arg(perr.offset).arg(perr.errorString()));
    QJsonArray arr;
    if (doc.isArray()) {
        arr = doc.array();
    } else if (doc.isObject() && doc.object().value(QStringLiteral("colors")).isArray()) {
        arr = doc.object().value(QStringLiteral("colors")).toArray();
    } else {
        return fail(QStringLiteral("expected an array of colours or an object with a \"colors\" array."));
    }
    if (arr.size() < Palette::kMinColors || arr.size() > Palette::kMaxColors)
        return fail(QStringLiteral("Bravo needs between %1 and %2 colours, this palette has %3.")
                        .arg(Palette::kMinColors)
                        .arg(Palette::kMaxColors)
                        .arg(arr.size()));
    static const QRegularExpression hexRe(QStringLiteral("^#[0-9A-Fa-f]{6}$"));
    Palette out;
    for (int i = 0; i < arr.size(); ++i) {
        if (!arr.at(i).isString() || !hexRe.match(arr.at(i).toString()).hasMatch())
            return fail(QStringLiteral("colour %1 is not written as \"#RRGGBB\" (Bravo rejects other spellings).").arg(i));
        out.colors.append(QColor(arr.at(i).toString()));
    }
    if (palette) *palette = out;
    return true;
}

QByteArray manifestJson(const Project &project, const QString &entryMember, const QString &paletteMember) {
    QJsonObject manifest;
    manifest.insert(QStringLiteral("format_version"), 1);
    manifest.insert(QStringLiteral("api_version"), 1);
    manifest.insert(QStringLiteral("id"), QStringLiteral("bravoge.") + project.slug);
    manifest.insert(QStringLiteral("title"), project.name);
    manifest.insert(QStringLiteral("entry"), entryMember);
    QJsonObject screen;
    screen.insert(QStringLiteral("width"), 160);
    screen.insert(QStringLiteral("height"), 120);
    manifest.insert(QStringLiteral("screen"), screen);
    manifest.insert(QStringLiteral("palette"), paletteMember);
    return QJsonDocument(manifest).toJson(QJsonDocument::Indented);
}

// ------------------------------------------------------------------ collect

void collectPackage(const Project &project, const QString &scriptText, QVector<ZipEntry> *entries,
                    QVector<ValidationIssue> *issues) {
    auto error = [&](const QString &file, const QString &message) {
        issues->append({ValidationIssue::Error, file, message});
    };
    auto warning = [&](const QString &file, const QString &message) {
        issues->append({ValidationIssue::Warning, file, message});
    };

    if (!project.isOpen()) {
        error(QStringLiteral("project"), QStringLiteral("No project is open."));
        return;
    }

    // ---- identity (becomes manifest.json)
    QString nameReason;
    if (!Project::validateName(project.name, &nameReason))
        error(QStringLiteral("manifest.json"), QStringLiteral("Project name: ") + nameReason);
    static const QRegularExpression slugRe(QStringLiteral("^[a-z0-9][a-z0-9-]*$"));
    if (project.slug.isEmpty() || project.slug.size() > 48 || !slugRe.match(project.slug).hasMatch())
        error(QStringLiteral("bravo.project.json"),
              QStringLiteral("slug \"%1\" must be 1-48 lowercase letters, digits or dashes; it becomes the "
                             "package id (\"bravoge.<slug>\").")
                  .arg(project.slug));

    const QString entryMember = QDir::fromNativeSeparators(project.entryPath);
    if (entryMember.isEmpty())
        error(QStringLiteral("manifest.json"), QStringLiteral("The project has no entry script."));
    else if (!isSafePackagePath(entryMember))
        error(QStringLiteral("manifest.json"),
              QStringLiteral("entry \"%1\" is not a safe package path.").arg(entryMember));

    // ---- palette
    Palette palette;
    bool havePalette = false;
    const QString paletteMember = QDir::fromNativeSeparators(project.palettePath);
    QByteArray paletteBytes;
    if (paletteMember.isEmpty() || !isSafePackagePath(paletteMember)) {
        error(QStringLiteral("manifest.json"),
              QStringLiteral("palette path \"%1\" is not a safe package path.").arg(paletteMember));
    } else {
        const QString abs = project.resolveInside(paletteMember);
        QFile f(abs);
        if (abs.isEmpty() || !f.open(QIODevice::ReadOnly)) {
            error(paletteMember, QStringLiteral("The palette file is missing from the project folder."));
        } else {
            paletteBytes = f.readAll();
            QString perr;
            if (!parsePaletteStrict(paletteBytes, &palette, &perr)) {
                error(paletteMember, perr);
            } else {
                havePalette = true;
            }
        }
    }

    // ---- limits bookkeeping
    qint64 totalBytes = 0;

    // ---- manifest (always first)
    // Even with an unsafe entry or palette path the manifest is built from the
    // project values; the errors above already stop the export.
    {
        QByteArray manifest = manifestJson(project, entryMember, paletteMember);
        entries->append({QStringLiteral("manifest.json"), manifest});
        totalBytes += manifest.size();
    }

    // ---- entry script
    if (!entryMember.isEmpty() && isSafePackagePath(entryMember)) {
        const QByteArray scriptBytes = scriptText.toUtf8();
        if (scriptText.trimmed().isEmpty()) {
            error(entryMember, QStringLiteral("The script is empty."));
        } else {
            const QVector<Diagnostic> diags = lintEasyScript(scriptText);
            for (const Diagnostic &d : diags) {
                const QString message = QStringLiteral("line %1, column %2: %3%4")
                                            .arg(d.line)
                                            .arg(d.column)
                                            .arg(d.message,
                                                 d.suggestion.isEmpty()
                                                     ? QString()
                                                     : QStringLiteral(" ") + d.suggestion);
                if (d.severity == Diagnostic::Error)
                    error(entryMember, message);
                else
                    warning(entryMember, message);
            }
        }
        if (scriptBytes.size() > PackageLimits::kMaxSingleFile) {
            error(entryMember, QStringLiteral("The script is %1; a single package file can be at most %2.")
                                   .arg(bytesText(scriptBytes.size()), bytesText(PackageLimits::kMaxSingleFile)));
        }
        entries->append({entryMember, scriptBytes});
        totalBytes += scriptBytes.size();
    }

    // ---- palette file
    if (havePalette) {
        if (paletteBytes.size() > PackageLimits::kMaxSingleFile) {
            error(paletteMember, QStringLiteral("The palette file is %1; a single package file can be at most %2.")
                                     .arg(bytesText(paletteBytes.size()), bytesText(PackageLimits::kMaxSingleFile)));
        }
        entries->append({paletteMember, paletteBytes});
        totalBytes += paletteBytes.size();
    }

    // ---- sprites (assets/sprites.png + assets/sprites.json)
    const QString pngMember = QStringLiteral("assets/sprites.png");
    const QString jsonMember = QStringLiteral("assets/sprites.json");
    const QString pngAbs = project.resolveInside(pngMember);
    const QString jsonAbs = project.resolveInside(jsonMember);
    const bool hasPng = !pngAbs.isEmpty() && QFileInfo::exists(pngAbs);
    const bool hasJson = !jsonAbs.isEmpty() && QFileInfo::exists(jsonAbs);
    SpriteDocument sprites;
    bool haveSprites = false;
    if (hasPng != hasJson) {
        error(hasPng ? jsonMember : pngMember,
              QStringLiteral("assets/sprites.png and assets/sprites.json must exist together - %1 is missing.")
                  .arg(hasPng ? jsonMember : pngMember));
    } else if (hasPng && hasJson) {
        QByteArray pngBytes;
        QByteArray jsonBytes;
        {
            QFile f(pngAbs);
            if (f.open(QIODevice::ReadOnly)) pngBytes = f.readAll();
        }
        {
            QFile f(jsonAbs);
            if (f.open(QIODevice::ReadOnly)) jsonBytes = f.readAll();
        }
        int w = 0, h = 0;
        QVector<quint8> pixels;
        QString derr;
        bool pngOk = !pngBytes.isEmpty() && decodeIndexedPng(pngBytes, &w, &h, &pixels, &derr);
        if (pngBytes.isEmpty())
            derr = QStringLiteral("the file could not be read.");
        if (!pngOk) {
            error(pngMember, derr);
        } else {
            if (pngBytes.size() > PackageLimits::kMaxSingleFile)
                error(pngMember, QStringLiteral("The sprite sheet is %1; a single package file can be at most %2.")
                                     .arg(bytesText(pngBytes.size()), bytesText(PackageLimits::kMaxSingleFile)));
            entries->append({pngMember, pngBytes});
            totalBytes += pngBytes.size();
        }

        SpriteDocument doc;
        QString jerr;
        if (!parseSpriteJson(QString::fromUtf8(jsonBytes), &doc, &jerr)) {
            error(jsonMember, jerr);
        } else {
            if (pngOk) {
                doc.width = w;
                doc.height = h;
                doc.pixels = pixels;
                QString reason;
                if (!doc.isValid(&reason)) {
                    error(jsonMember, reason);
                    error(pngMember, QStringLiteral("The sprite sheet does not match assets/sprites.json: %1").arg(reason));
                } else {
                    haveSprites = true;
                    sprites = doc;
                    if (havePalette) {
                        if (doc.transparentIndex >= palette.colors.size()) {
                            warning(jsonMember,
                                    QStringLiteral("transparent_index %1 is outside the palette (%2 colours).")
                                        .arg(doc.transparentIndex)
                                        .arg(palette.colors.size()));
                        }
                        // Report the first pixel that points past the palette: Bravo keeps
                        // a built-in default colour in those slots, so the art would not
                        // look the way the palette says.
                        int badPixel = -1;
                        for (int i = 0; i < doc.pixels.size(); ++i) {
                            if (doc.pixels.at(i) >= palette.colors.size()) {
                                badPixel = i;
                                break;
                            }
                        }
                        if (badPixel >= 0) {
                            warning(pngMember,
                                    QStringLiteral("Pixel (%1, %2) uses colour index %3, but the palette has only "
                                                   "%4 colours; Bravo would draw its built-in default colour there.")
                                        .arg(badPixel % doc.width)
                                        .arg(badPixel / doc.width)
                                        .arg(doc.pixels.at(badPixel))
                                        .arg(palette.colors.size()));
                        }
                    }
                }
            }
            if (jsonBytes.size() > PackageLimits::kMaxSingleFile)
                error(jsonMember, QStringLiteral("assets/sprites.json is %1; a single package file can be at most %2.")
                                      .arg(bytesText(jsonBytes.size()), bytesText(PackageLimits::kMaxSingleFile)));
            entries->append({jsonMember, jsonBytes});
            totalBytes += jsonBytes.size();
        }
    }

    // ---- maps: assets/maps/*.json
    const QString mapsDir = project.resolveInside(QStringLiteral("assets/maps"));
    if (!mapsDir.isEmpty() && QDir(mapsDir).exists()) {
        const QFileInfoList files =
            QDir(mapsDir).entryInfoList({QStringLiteral("*.json")}, QDir::Files, QDir::Name);
        for (const QFileInfo &fi : files) {
            const QString member = QStringLiteral("assets/maps/") + fi.fileName();
            if (!isSafePackagePath(member)) {
                error(member, QStringLiteral("The map file name is not a safe package path."));
                continue;
            }
            QFile f(fi.absoluteFilePath());
            if (!f.open(QIODevice::ReadOnly)) {
                error(member, QStringLiteral("Cannot read the map file: %1").arg(f.errorString()));
                continue;
            }
            const QByteArray bytes = f.readAll();
            if (bytes.size() > PackageLimits::kMaxSingleFile) {
                error(member, QStringLiteral("The map is %1; a single package file can be at most %2.")
                                 .arg(bytesText(bytes.size()), bytesText(PackageLimits::kMaxSingleFile)));
            }
            TileMapDocument map;
            QString merr;
            if (!parseMapJson(QString::fromUtf8(bytes), &map, &merr)) {
                error(member, merr);
            } else if (!haveSprites) {
                if (!map.usedSprites().isEmpty())
                    warning(member, QStringLiteral("The map places sprites, but the project has no valid sprite sheet."));
            } else {
                const QStringList used = map.usedSprites();
                QStringList unknown;
                for (const QString &name : used)
                    if (!sprites.findSprite(name)) unknown << name;
                for (int i = 0; i < unknown.size() && i < 5; ++i)
                    warning(member, QStringLiteral("The map uses sprite \"%1\", which is not in assets/sprites.json.")
                                        .arg(unknown.at(i)));
                if (unknown.size() > 5)
                    warning(member, QStringLiteral("%1 more sprite names in this map are not in assets/sprites.json.")
                                        .arg(unknown.size() - 5));
            }
            entries->append({member, bytes});
            totalBytes += bytes.size();
        }
    }

    // ---- Rooms / UI / 3D editor data (rooms.json, ui.json, world3d.json)
    // These files are authoring data: the generated src/main.es already carries
    // the drawing code, so they are not packaged into the .brv. They are still
    // validated so a broken file is reported before export.
    {
        // Extras parsers already prefix their message with the file name; the
        // issue list adds the file itself, so avoid printing it twice.
        auto stripFile = [](QString err, const QString &file) {
            const QString prefix = file + QStringLiteral(": ");
            if (err.startsWith(prefix)) err.remove(0, prefix.size());
            return err;
        };
        const QString roomsPath = roomsFilePath(project);
        if (!roomsPath.isEmpty() && QFileInfo::exists(roomsPath)) {
            RoomsDoc rooms;
            QString err;
            if (!loadRooms(project, &rooms, &err)) {
                error(QStringLiteral("rooms.json"), stripFile(err, QStringLiteral("rooms.json")));
            } else {
                QSet<int> ids;
                for (const Room &room : rooms.rooms) ids.insert(room.id);
                for (const Room &room : rooms.rooms) {
                    if (!room.mapId.isEmpty()) {
                        const QString mapp = QStringLiteral("assets/maps/%1.json").arg(room.mapId);
                        if (!QFileInfo::exists(project.resolveInside(mapp)))
                            warning(QStringLiteral("rooms.json"),
                                    QStringLiteral("Room \"%1\" uses map \"%2\", but %3 does not exist.")
                                        .arg(room.name, room.mapId, mapp));
                    }
                    for (const RoomExit &e : room.exits) {
                        if (!ids.contains(e.targetRoomId))
                            error(QStringLiteral("rooms.json"),
                                  QStringLiteral("Room \"%1\" has an exit to room %2, which does not exist.")
                                      .arg(room.name)
                                      .arg(e.targetRoomId));
                    }
                }
            }
        }
        const QString uiPath = uiFilePath(project);
        if (!uiPath.isEmpty() && QFileInfo::exists(uiPath)) {
            UiDoc ui;
            QString err;
            if (!loadUi(project, &ui, &err))
                error(QStringLiteral("ui.json"), stripFile(err, QStringLiteral("ui.json")));
        }
        const QString w3dPath = world3dFilePath(project);
        if (!w3dPath.isEmpty() && QFileInfo::exists(w3dPath)) {
            World3D world;
            QString err;
            if (!loadWorld3d(project, &world, &err))
                error(QStringLiteral("world3d.json"),
                      stripFile(err, QStringLiteral("world3d.json")));
        }
    }

    // ---- sounds: assets/audio/**/*.wav
    const QVector<SoundFile> sounds = listSounds(project);
    for (const SoundFile &s : sounds) {
        const QString member = s.relative;
        if (!isSafePackagePath(member)) {
            error(member, QStringLiteral("The sound file name is not a safe package path."));
            continue;
        }
        if (!s.valid) {
            error(member, s.error.isEmpty() ? QStringLiteral("Not a playable WAV file.") : s.error);
            continue;
        }
        if (s.size > PackageLimits::kMaxSingleFile) {
            error(member, QStringLiteral("The sound is %1; a single package file can be at most %2.")
                             .arg(bytesText(s.size), bytesText(PackageLimits::kMaxSingleFile)));
        }
        QFile f(s.absolute);
        if (!f.open(QIODevice::ReadOnly)) {
            error(member, QStringLiteral("Cannot read the sound file: %1").arg(f.errorString()));
            continue;
        }
        const QByteArray bytes = f.readAll();
        entries->append({member, bytes});
        totalBytes += bytes.size();
    }

    // ---- package-wide limits (same numbers as Bravo's ZIP reader)
    if (entries->size() > PackageLimits::kMaxEntries)
        error(QStringLiteral("manifest.json"),
              QStringLiteral("The package would have %1 files; Bravo accepts at most %2.")
                  .arg(entries->size())
                  .arg(PackageLimits::kMaxEntries));
    if (totalBytes > PackageLimits::kMaxTotalUncompressed)
        error(QStringLiteral("manifest.json"),
              QStringLiteral("The package contents add up to %1; Bravo accepts at most %2 unpacked.")
                  .arg(bytesText(totalBytes), bytesText(PackageLimits::kMaxTotalUncompressed)));
}

} // namespace

// ------------------------------------------------------------------ public API

ValidationResult validateProject(const Project &project, const QString &scriptText) {
    ValidationResult r;
    QVector<ZipEntry> entries;
    collectPackage(project, scriptText, &entries, &r.issues);
    for (const ZipEntry &e : entries) r.packageFiles << e.name;
    return r;
}

BrvBuild buildBrv(const Project &project, const QString &scriptText) {
    BrvBuild b;
    QVector<ZipEntry> entries;
    collectPackage(project, scriptText, &entries, &b.issues);
    for (const ZipEntry &e : entries) {
        b.files << e.name;
        b.uncompressedBytes += e.bytes.size();
    }
    if (hasErrors(b.issues)) {
        b.error = QStringLiteral("The project has validation errors, so no package was built.");
        return b;
    }
    b.archive = writeZip(entries);
    if (b.archive.isEmpty()) {
        b.issues.append({ValidationIssue::Error, QStringLiteral("package"),
                         QStringLiteral("The ZIP archive could not be built.")});
        b.error = b.issues.last().message;
        return b;
    }
    b.ok = true;
    return b;
}

ExportOutcome exportBrv(const Project &project, const QString &scriptText,
                        const QString &destinationPath) {
    ExportOutcome out;
    BrvBuild build = buildBrv(project, scriptText);
    out.issues = build.issues;
    out.files = build.files;
    out.uncompressedBytes = build.uncompressedBytes;
    if (!build.ok) return out;

    if (destinationPath.trimmed().isEmpty()) {
        out.error = QStringLiteral("No destination path for the package was chosen.");
        return out;
    }
    if (build.archive.size() > PackageLimits::kMaxArchiveBytes) {
        out.issues.append({ValidationIssue::Error, QFileInfo(destinationPath).fileName(),
                           QStringLiteral("The package is %1, above Bravo's %2 archive limit. Remove or shrink "
                                          "large assets such as WAV files.")
                               .arg(bytesText(build.archive.size()), bytesText(PackageLimits::kMaxArchiveBytes))});
        return out;
    }

    const QString target = QFileInfo(destinationPath).absoluteFilePath();
    QDir().mkpath(QFileInfo(target).absolutePath());
    QSaveFile f(target);
    if (!f.open(QIODevice::WriteOnly)) {
        out.error = QStringLiteral("Cannot write %1: %2").arg(QDir::toNativeSeparators(target), f.errorString());
        return out;
    }
    if (f.write(build.archive) != build.archive.size()) {
        out.error = QStringLiteral("Writing %1 was interrupted.").arg(QDir::toNativeSeparators(target));
        f.cancelWriting();
        return out;
    }
    if (!f.commit()) {
        out.error = QStringLiteral("Cannot finish writing %1: %2").arg(QDir::toNativeSeparators(target), f.errorString());
        return out;
    }
    out.ok = true;
    out.packagePath = target;
    out.archiveBytes = build.archive.size();
    return out;
}

// -------------------------------------------------------------------- ZIP

namespace {

// Fixed timestamp: 2020-01-01 00:00:00 in MS-DOS format. Deterministic output
// means exporting an unchanged project twice yields identical bytes.
constexpr quint16 kZipTime = 0;
constexpr quint16 kZipDate = 0x5021;
constexpr quint16 kZipUtf8Flag = 0x0800;

void put16(QByteArray &b, quint16 v) {
    b.append(static_cast<char>(v & 0xFF));
    b.append(static_cast<char>((v >> 8) & 0xFF));
}

void put32(QByteArray &b, quint32 v) {
    b.append(static_cast<char>(v & 0xFF));
    b.append(static_cast<char>((v >> 8) & 0xFF));
    b.append(static_cast<char>((v >> 16) & 0xFF));
    b.append(static_cast<char>((v >> 24) & 0xFF));
}

quint16 get16(const QByteArray &b, qsizetype o) {
    const auto *u = reinterpret_cast<const unsigned char *>(b.constData() + o);
    return static_cast<quint16>(u[0] | (u[1] << 8));
}

quint32 get32(const QByteArray &b, qsizetype o) {
    const auto *u = reinterpret_cast<const unsigned char *>(b.constData() + o);
    return static_cast<quint32>(u[0]) | (static_cast<quint32>(u[1]) << 8) |
           (static_cast<quint32>(u[2]) << 16) | (static_cast<quint32>(u[3]) << 24);
}

// Raw DEFLATE (no zlib header/trailer), as ZIP method 8 stores it.
QByteArray deflateRaw(const QByteArray &src) {
    z_stream zs{};
    if (deflateInit2(&zs, Z_BEST_COMPRESSION, Z_DEFLATED, -15, 8, Z_DEFAULT_STRATEGY) != Z_OK)
        return QByteArray();
    QByteArray out;
    out.resize(static_cast<qsizetype>(deflateBound(&zs, static_cast<uLong>(src.size()))));
    zs.next_in = reinterpret_cast<Bytef *>(const_cast<char *>(src.constData()));
    zs.avail_in = static_cast<uInt>(src.size());
    zs.next_out = reinterpret_cast<Bytef *>(out.data());
    zs.avail_out = static_cast<uInt>(out.size());
    const int rc = deflate(&zs, Z_FINISH);
    const uLong produced = zs.total_out;
    deflateEnd(&zs);
    if (rc != Z_STREAM_END) return QByteArray();
    out.resize(static_cast<qsizetype>(produced));
    return out;
}

bool inflateRaw(const QByteArray &src, qsizetype expectedSize, QByteArray *out) {
    QByteArray result;
    result.resize(expectedSize);
    QByteArray dummy;
    Bytef *dst = reinterpret_cast<Bytef *>(result.data());
    uInt dstLen = static_cast<uInt>(expectedSize);
    if (expectedSize == 0) {
        dummy.resize(1);
        dst = reinterpret_cast<Bytef *>(dummy.data());
        dstLen = 1;
    }
    z_stream zs{};
    if (inflateInit2(&zs, -15) != Z_OK) return false;
    zs.next_in = reinterpret_cast<Bytef *>(const_cast<char *>(src.constData()));
    zs.avail_in = static_cast<uInt>(src.size());
    zs.next_out = dst;
    zs.avail_out = dstLen;
    const int rc = inflate(&zs, Z_FINISH);
    const uLong produced = zs.total_out;
    inflateEnd(&zs);
    if (rc != Z_STREAM_END || produced != static_cast<uLong>(expectedSize)) return false;
    if (out) *out = result;
    return true;
}

} // namespace

QByteArray writeZip(const QVector<ZipEntry> &entries) {
    QByteArray out;
    struct Central {
        QByteArray name;
        quint16 method = 0;
        quint32 crc = 0;
        quint32 comp = 0;
        quint32 uncomp = 0;
        quint32 offset = 0;
    };
    QVector<Central> central;
    central.reserve(entries.size());

    for (const ZipEntry &e : entries) {
        const QByteArray name = e.name.toUtf8();
        if (e.bytes.size() > 0xFFFFFFFFll || out.size() + e.bytes.size() + 64 > 0xFFFFFFFFll)
            return QByteArray(); // ZIP64 would be needed; our limits make this unreachable
        QByteArray data = e.bytes;
        quint16 method = 0;
        const QByteArray packed = e.bytes.isEmpty() ? QByteArray() : deflateRaw(e.bytes);
        if (!packed.isEmpty() && packed.size() < e.bytes.size()) {
            data = packed;
            method = 8;
        }

        Central c;
        c.name = name;
        c.method = method;
        c.crc = crc32Bytes(e.bytes);
        c.comp = static_cast<quint32>(data.size());
        c.uncomp = static_cast<quint32>(e.bytes.size());
        c.offset = static_cast<quint32>(out.size());

        put32(out, 0x04034b50u); // local file header
        put16(out, 20);          // version needed to extract: 2.0
        put16(out, kZipUtf8Flag);// general purpose flags: names are UTF-8
        put16(out, method);
        put16(out, kZipTime);
        put16(out, kZipDate);
        put32(out, c.crc);
        put32(out, c.comp);
        put32(out, c.uncomp);
        put16(out, static_cast<quint16>(name.size()));
        put16(out, 0); // extra field length
        out.append(name);
        out.append(data);
        central.append(c);
    }

    const quint32 centralOffset = static_cast<quint32>(out.size());
    for (const Central &c : central) {
        put32(out, 0x02014b50u); // central directory header
        put16(out, 20);          // version made by: 2.0 / MS-DOS
        put16(out, 20);          // version needed
        put16(out, kZipUtf8Flag);
        put16(out, c.method);
        put16(out, kZipTime);
        put16(out, kZipDate);
        put32(out, c.crc);
        put32(out, c.comp);
        put32(out, c.uncomp);
        put16(out, static_cast<quint16>(c.name.size()));
        put16(out, 0); // extra field length
        put16(out, 0); // file comment length
        put16(out, 0); // disk number start
        put16(out, 0); // internal attributes
        put32(out, 0); // external attributes
        put32(out, c.offset);
        out.append(c.name);
    }
    const quint32 centralSize = static_cast<quint32>(out.size()) - centralOffset;

    put32(out, 0x06054b50u); // end of central directory
    put16(out, 0);           // this disk
    put16(out, 0);           // disk with central directory
    put16(out, static_cast<quint16>(central.size()));
    put16(out, static_cast<quint16>(central.size()));
    put32(out, centralSize);
    put32(out, centralOffset);
    put16(out, 0); // comment length
    return out;
}

bool readZip(const QByteArray &archive, QMap<QString, QByteArray> *entries, QString *error) {
    auto fail = [&](const QString &message) {
        if (error) *error = message;
        return false;
    };
    if (archive.size() > PackageLimits::kMaxArchiveBytes)
        return fail(QStringLiteral("ZIP: the archive is larger than the %1 limit.").arg(bytesText(PackageLimits::kMaxArchiveBytes)));
    if (archive.size() < 22) return fail(QStringLiteral("ZIP: the file is too short to be an archive."));

    // End of central directory: scan backwards over the (optional) comment.
    const qsizetype minPos = qMax<qsizetype>(0, archive.size() - 22 - 65535);
    qsizetype eocd = -1;
    for (qsizetype i = archive.size() - 22; i >= minPos; --i) {
        if (get32(archive, i) == 0x06054b50u) {
            eocd = i;
            break;
        }
    }
    if (eocd < 0) return fail(QStringLiteral("ZIP: end-of-central-directory record not found."));
    const quint16 totalEntries = get16(archive, eocd + 10);
    const quint32 centralSize = get32(archive, eocd + 12);
    const quint32 centralOffset = get32(archive, eocd + 16);
    if (totalEntries == 0xFFFF || centralOffset == 0xFFFFFFFFu || centralSize == 0xFFFFFFFFu)
        return fail(QStringLiteral("ZIP: ZIP64 archives are not supported."));
    if (totalEntries > PackageLimits::kMaxEntries)
        return fail(QStringLiteral("ZIP: too many entries in the archive (%1, limit %2).").arg(totalEntries).arg(PackageLimits::kMaxEntries));
    if (static_cast<quint64>(centralOffset) + centralSize > static_cast<quint64>(archive.size()))
        return fail(QStringLiteral("ZIP: central directory lies outside the file."));

    struct Found {
        QString name;
        quint16 method;
        quint16 flags;
        quint32 crc;
        quint32 comp;
        quint32 uncomp;
        quint32 localOffset;
    };
    QVector<Found> found;
    found.reserve(totalEntries);
    QSet<QString> seen;
    qint64 totalUncompressed = 0;
    qsizetype o = static_cast<qsizetype>(centralOffset);
    const qsizetype centralEnd = o + static_cast<qsizetype>(centralSize);
    for (quint16 i = 0; i < totalEntries; ++i) {
        if (o + 46 > centralEnd || get32(archive, o) != 0x02014b50u)
            return fail(QStringLiteral("ZIP: damaged central directory entry %1.").arg(i));
        Found f;
        f.flags = get16(archive, o + 8);
        f.method = get16(archive, o + 10);
        f.crc = get32(archive, o + 16);
        f.comp = get32(archive, o + 20);
        f.uncomp = get32(archive, o + 24);
        const quint16 nameLen = get16(archive, o + 28);
        const quint16 extraLen = get16(archive, o + 30);
        const quint16 commentLen = get16(archive, o + 32);
        f.localOffset = get32(archive, o + 42);
        if (o + 46 + nameLen + extraLen + commentLen > centralEnd)
            return fail(QStringLiteral("ZIP: central directory entry %1 runs past the directory.").arg(i));
        f.name = QString::fromUtf8(archive.constData() + o + 46, nameLen);
        o += 46 + nameLen + extraLen + commentLen;

        if (f.flags & 0x0001) return fail(QStringLiteral("ZIP: encrypted entry \"%1\" is not allowed.").arg(f.name));
        if (f.name.isEmpty()) return fail(QStringLiteral("ZIP: entry %1 has an empty name.").arg(i));
        if (f.name.endsWith(QLatin1Char('/'))) continue; // directory entry, nothing stored
        if (!isSafePackagePath(f.name))
            return fail(QStringLiteral("ZIP: unsafe path in archive: \"%1\".").arg(f.name));
        if (seen.contains(f.name))
            return fail(QStringLiteral("ZIP: duplicate entry \"%1\".").arg(f.name));
        seen.insert(f.name);
        if (f.method != 0 && f.method != 8)
            return fail(QStringLiteral("ZIP: entry \"%1\" uses unsupported compression method %2.").arg(f.name).arg(f.method));
        if (f.uncomp > static_cast<quint32>(PackageLimits::kMaxSingleFile))
            return fail(QStringLiteral("ZIP: entry \"%1\" is larger than the %2 single-file limit.").arg(f.name, bytesText(PackageLimits::kMaxSingleFile)));
        totalUncompressed += f.uncomp;
        if (totalUncompressed > PackageLimits::kMaxTotalUncompressed)
            return fail(QStringLiteral("ZIP: the archive contents exceed the %1 unpacked limit.").arg(bytesText(PackageLimits::kMaxTotalUncompressed)));
        found.append(f);
    }
    if (o != centralEnd) return fail(QStringLiteral("ZIP: central directory size does not match its entries."));

    QMap<QString, QByteArray> out;
    for (const Found &f : found) {
        const qsizetype lo = static_cast<qsizetype>(f.localOffset);
        if (lo + 30 > archive.size() || get32(archive, lo) != 0x04034b50u)
            return fail(QStringLiteral("ZIP: damaged local header for \"%1\".").arg(f.name));
        const quint16 nameLen = get16(archive, lo + 26);
        const quint16 extraLen = get16(archive, lo + 28);
        const qsizetype dataStart = lo + 30 + nameLen + extraLen;
        if (dataStart + static_cast<qsizetype>(f.comp) > archive.size())
            return fail(QStringLiteral("ZIP: data for \"%1\" runs past the end of the file.").arg(f.name));
        const QByteArray packed = archive.mid(dataStart, static_cast<qsizetype>(f.comp));
        QByteArray data;
        if (f.method == 0) {
            if (f.comp != f.uncomp)
                return fail(QStringLiteral("ZIP: stored entry \"%1\" has mismatched sizes.").arg(f.name));
            data = packed;
        } else if (!inflateRaw(packed, static_cast<qsizetype>(f.uncomp), &data)) {
            return fail(QStringLiteral("ZIP: cannot decompress \"%1\".").arg(f.name));
        }
        if (crc32Bytes(data) != f.crc)
            return fail(QStringLiteral("ZIP: CRC mismatch for \"%1\" (the data is damaged).").arg(f.name));
        out.insert(f.name, data);
    }
    if (entries) *entries = out;
    return true;
}

} // namespace bravoge
