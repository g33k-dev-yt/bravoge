#include "bravoge/project/recovery.h"

#include "bravoge/project/extras.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QSaveFile>
#include <QSet>
#include <QStringList>

namespace bravoge {

namespace {

const char *kFormat = "bravoge-recovery";
constexpr int kVersion = 1;
const char *kFolder = ".bravoge";
const char *kFileName = "recovery.json";

QString paletteKey(const QVector<QColor> &colors) {
    QStringList out;
    for (const QColor &c : colors) out << c.name(QColor::HexRgb).toUpper();
    return out.join(QLatin1Char(','));
}

bool readTextFile(const QString &path, QString *out) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return false;
    *out = QString::fromUtf8(f.readAll());
    return true;
}

bool readBytesFile(const QString &path, QByteArray *out) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return false;
    *out = f.readAll();
    return true;
}

} // namespace

QString recoveryFilePath(const Project &project) {
    if (!project.isOpen()) return QString();
    return project.resolveInside(QStringLiteral("%1/%2").arg(QString::fromLatin1(kFolder),
                                                             QString::fromLatin1(kFileName)));
}

bool recoveryExists(const Project &project) {
    const QString path = recoveryFilePath(project);
    return !path.isEmpty() && QFileInfo::exists(path);
}

bool writeRecovery(const Project &project, const RecoveryState &state, QString *error) {
    auto fail = [&](const QString &message) {
        if (error) *error = message;
        return false;
    };
    const QString path = recoveryFilePath(project);
    if (path.isEmpty()) return fail(QStringLiteral("There is no open project."));

    QJsonObject root;
    root.insert(QStringLiteral("format"), QString::fromLatin1(kFormat));
    root.insert(QStringLiteral("version"), kVersion);
    root.insert(QStringLiteral("project"), project.slug);
    root.insert(QStringLiteral("saved_at"),
                (state.savedAt.isValid() ? state.savedAt : QDateTime::currentDateTimeUtc())
                    .toString(Qt::ISODate));
    root.insert(QStringLiteral("script"), state.script);

    QJsonArray palette;
    for (const QColor &c : state.palette) palette.append(c.name(QColor::HexRgb).toUpper());
    if (!palette.isEmpty()) root.insert(QStringLiteral("palette"), palette);

    if (state.hasSprites) {
        QJsonObject sprites;
        sprites.insert(QStringLiteral("png"),
                       QString::fromLatin1(state.spritePng.toBase64()));
        sprites.insert(QStringLiteral("json"), state.spriteJson);
        root.insert(QStringLiteral("sprites"), sprites);
    }

    QJsonArray maps;
    for (const RecoveryMap &m : state.maps) {
        QJsonObject o;
        o.insert(QStringLiteral("stem"), m.stem);
        o.insert(QStringLiteral("json"), m.json);
        maps.append(o);
    }
    if (!maps.isEmpty()) root.insert(QStringLiteral("maps"), maps);

    if (state.hasScene) root.insert(QStringLiteral("scene"), state.sceneJson);
    if (state.hasScene || !state.scripts.isEmpty()) {
        QJsonArray scripts;
        for (const CustomScript &cs : state.scripts) {
            QJsonObject o;
            o.insert(QStringLiteral("id"), cs.id);
            o.insert(QStringLiteral("text"), cs.text);
            scripts.append(o);
        }
        root.insert(QStringLiteral("scripts"), scripts);
    }

    if (state.hasExtras) {
        QJsonObject extras;
        extras.insert(QStringLiteral("rooms"), state.roomsJson);
        extras.insert(QStringLiteral("ui"), state.uiJson);
        extras.insert(QStringLiteral("world3d"), state.world3dJson);
        root.insert(QStringLiteral("extras"), extras);
    }

    const QByteArray bytes = QJsonDocument(root).toJson(QJsonDocument::Indented);
    if (!QDir().mkpath(QFileInfo(path).absolutePath()))
        return fail(QStringLiteral("Cannot create the autosave folder %1.")
                        .arg(QDir::toNativeSeparators(QFileInfo(path).absolutePath())));
    QSaveFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return fail(QStringLiteral("Cannot write the autosave copy: %1").arg(f.errorString()));
    if (f.write(bytes) != bytes.size()) {
        f.cancelWriting();
        return fail(QStringLiteral("Writing the autosave copy was interrupted."));
    }
    if (!f.commit())
        return fail(QStringLiteral("Cannot finish writing the autosave copy: %1").arg(f.errorString()));
    return true;
}

bool readRecovery(const Project &project, RecoveryState *state, QString *error) {
    auto fail = [&](const QString &message) {
        if (error) *error = message;
        return false;
    };
    const QString path = recoveryFilePath(project);
    if (path.isEmpty()) return fail(QStringLiteral("There is no open project."));
    QString text;
    if (!readTextFile(path, &text))
        return fail(QStringLiteral("There is no autosave copy for this project."));

    QJsonParseError perr{};
    const QJsonDocument doc = QJsonDocument::fromJson(text.toUtf8(), &perr);
    if (perr.error != QJsonParseError::NoError || !doc.isObject())
        return fail(QStringLiteral("The autosave copy is not valid JSON."));
    const QJsonObject root = doc.object();
    if (root.value(QStringLiteral("format")).toString() != QString::fromLatin1(kFormat))
        return fail(QStringLiteral("The autosave copy has an unknown format."));
    if (root.value(QStringLiteral("version")).toInt() != kVersion)
        return fail(QStringLiteral("The autosave copy has an unsupported version."));

    RecoveryState out;
    out.savedAt = QDateTime::fromString(root.value(QStringLiteral("saved_at")).toString(),
                                        Qt::ISODate);
    if (!root.value(QStringLiteral("script")).isString())
        return fail(QStringLiteral("The autosave copy has no script text."));
    out.script = root.value(QStringLiteral("script")).toString();

    const QJsonArray palette = root.value(QStringLiteral("palette")).toArray();
    for (const QJsonValue &v : palette) {
        const QColor c(v.toString());
        if (!c.isValid())
            return fail(QStringLiteral("The autosave copy has an invalid palette colour."));
        out.palette.append(c);
    }

    if (root.contains(QStringLiteral("sprites"))) {
        if (!root.value(QStringLiteral("sprites")).isObject())
            return fail(QStringLiteral("The autosave copy has an invalid sprites entry."));
        const QJsonObject sprites = root.value(QStringLiteral("sprites")).toObject();
        const QByteArray png = QByteArray::fromBase64(
            sprites.value(QStringLiteral("png")).toString().toLatin1());
        if (png.isEmpty() || !sprites.value(QStringLiteral("json")).isString())
            return fail(QStringLiteral("The autosave copy has an incomplete sprite sheet."));
        out.hasSprites = true;
        out.spritePng = png;
        out.spriteJson = sprites.value(QStringLiteral("json")).toString();
    }

    const QJsonArray maps = root.value(QStringLiteral("maps")).toArray();
    for (const QJsonValue &v : maps) {
        if (!v.isObject()) return fail(QStringLiteral("The autosave copy has an invalid map entry."));
        const QJsonObject o = v.toObject();
        const QString stem = o.value(QStringLiteral("stem")).toString();
        const QString json = o.value(QStringLiteral("json")).toString();
        if (stem.isEmpty() || json.isEmpty())
            return fail(QStringLiteral("The autosave copy has an incomplete map entry."));
        out.maps.append({stem, json});
    }

    if (root.contains(QStringLiteral("scene"))) {
        if (!root.value(QStringLiteral("scene")).isString())
            return fail(QStringLiteral("The autosave copy has an invalid scene entry."));
        const QString sceneJson = root.value(QStringLiteral("scene")).toString();
        Scene probe;
        QString sceneError;
        if (!parseSceneJson(sceneJson, &probe, &sceneError))
            return fail(QStringLiteral("The autosave copy has a broken scene: %1").arg(sceneError));
        out.hasScene = true;
        out.sceneJson = sceneJson;
    }

    const QJsonArray scripts = root.value(QStringLiteral("scripts")).toArray();
    for (const QJsonValue &v : scripts) {
        if (!v.isObject()) return fail(QStringLiteral("The autosave copy has an invalid script entry."));
        const QJsonObject o = v.toObject();
        CustomScript cs;
        cs.id = o.value(QStringLiteral("id")).toString();
        cs.text = o.value(QStringLiteral("text")).toString();
        QString reason;
        if (!isValidScriptId(cs.id, &reason) || !o.value(QStringLiteral("text")).isString())
            return fail(QStringLiteral("The autosave copy has an invalid script entry: %1").arg(reason));
        bool duplicate = false;
        for (const CustomScript &existing : out.scripts)
            if (existing.id == cs.id) duplicate = true;
        if (duplicate)
            return fail(QStringLiteral("The autosave copy lists script \"%1\" twice.").arg(cs.id));
        out.scripts.append(cs);
    }

    if (root.contains(QStringLiteral("extras"))) {
        if (!root.value(QStringLiteral("extras")).isObject())
            return fail(QStringLiteral("The autosave copy has an invalid extras entry."));
        const QJsonObject extras = root.value(QStringLiteral("extras")).toObject();
        const QString roomsJson = extras.value(QStringLiteral("rooms")).toString();
        const QString uiJson = extras.value(QStringLiteral("ui")).toString();
        const QString world3dJson = extras.value(QStringLiteral("world3d")).toString();
        RoomsDoc rooms;
        UiDoc ui;
        World3D world;
        QString extrasError;
        if (!parseRoomsJson(roomsJson, &rooms, &extrasError) ||
            !parseUiJson(uiJson, &ui, &extrasError) ||
            !parseWorld3dJson(world3dJson, &world, &extrasError))
            return fail(QStringLiteral("The autosave copy has broken Rooms / UI / 3D data: %1")
                            .arg(extrasError));
        out.hasExtras = true;
        out.roomsJson = roomsJson;
        out.uiJson = uiJson;
        out.world3dJson = world3dJson;
    }

    if (state) *state = out;
    return true;
}

bool removeRecovery(const Project &project) {
    const QString path = recoveryFilePath(project);
    if (path.isEmpty() || !QFileInfo::exists(path)) return true;
    bool ok = QFile::remove(path);
    // Leave no empty .bravoge folder behind once the recovery copy is gone.
    const QDir folder = QFileInfo(path).absoluteDir();
    if (ok && folder.exists() && folder.entryList(QDir::Files | QDir::Hidden | QDir::NoDotAndDotDot).isEmpty())
        QDir().rmdir(folder.absolutePath());
    return ok;
}

bool recoveryDiffersFromProject(const Project &project, const RecoveryState &state,
                                QString *summary, QString *error) {
    auto fail = [&](const QString &message) {
        if (error) *error = message;
        return false;
    };
    if (!project.isOpen()) return fail(QStringLiteral("There is no open project."));

    QStringList changed;

    QString script;
    if (!readTextFile(project.entryAbsolutePath(), &script)) script.clear();
    if (script != state.script) changed << QStringLiteral("src/main.es");

    if (!state.palette.isEmpty()) {
        QString paletteError;
        const Palette disk = Palette::load(project.paletteAbsolutePath(), &paletteError);
        if (disk.colors.isEmpty() || paletteKey(disk.colors) != paletteKey(state.palette))
            changed << QStringLiteral("palette");
    }

    if (state.hasSprites) {
        const QString pngPath = project.resolveInside(QStringLiteral("assets/sprites.png"));
        const QString jsonPath = project.resolveInside(QStringLiteral("assets/sprites.json"));
        QByteArray diskPng;
        QString diskJson;
        const bool pngRead = !pngPath.isEmpty() && readBytesFile(pngPath, &diskPng);
        const bool jsonRead = !jsonPath.isEmpty() && readTextFile(jsonPath, &diskJson);
        if (!pngRead || diskPng != state.spritePng || !jsonRead || diskJson != state.spriteJson)
            changed << QStringLiteral("sprites");
    }

    for (const RecoveryMap &m : state.maps) {
        const QString path = project.resolveInside(QStringLiteral("assets/maps/%1.json").arg(m.stem));
        QString disk;
        const bool read = !path.isEmpty() && readTextFile(path, &disk);
        if (!read || disk != m.json) changed << QStringLiteral("maps/%1").arg(m.stem);
    }

    if (state.hasScene) {
        const QString path = sceneFilePath(project);
        QString disk;
        const bool read = !path.isEmpty() && readTextFile(path, &disk);
        if (!read || disk != state.sceneJson) changed << QStringLiteral("objects.json");
    }
    if (state.hasScene || !state.scripts.isEmpty()) {
        QSet<QString> kept;
        for (const CustomScript &cs : state.scripts) {
            kept.insert(cs.id);
            const QString path = customScriptFilePath(project, cs.id);
            QString disk;
            const bool read = !path.isEmpty() && readTextFile(path, &disk);
            if (!read || disk != cs.text) changed << QStringLiteral("scripts/%1").arg(cs.id);
        }
        // Scripts on disk that the unsaved state no longer has (deleted scripts).
        const QString dir = customScriptDir(project);
        if (!dir.isEmpty()) {
            const QFileInfoList files =
                QDir(dir).entryInfoList({QStringLiteral("*.es")}, QDir::Files, QDir::Name);
            for (const QFileInfo &fi : files) {
                const QString id = fi.fileName().chopped(3);
                if (!isValidScriptId(id)) continue;
                if (!kept.contains(id)) changed << QStringLiteral("scripts/%1").arg(id);
            }
        }
    }

    if (state.hasExtras) {
        const struct {
            const QString &text;
            const QString file;
            const QString label;
        } extrasRows[] = {
            {state.roomsJson, roomsFilePath(project), QStringLiteral("rooms.json")},
            {state.uiJson, uiFilePath(project), QStringLiteral("ui.json")},
            {state.world3dJson, world3dFilePath(project), QStringLiteral("world3d.json")},
        };
        for (const auto &row : extrasRows) {
            QString disk;
            const bool read = !row.file.isEmpty() && readTextFile(row.file, &disk);
            if (!read || disk != row.text) changed << row.label;
        }
    }

    if (summary) *summary = changed.join(QStringLiteral(", "));
    return !changed.isEmpty();
}

} // namespace bravoge
