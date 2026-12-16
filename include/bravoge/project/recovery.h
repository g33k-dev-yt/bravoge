#pragma once

#include <QByteArray>
#include <QColor>
#include <QDateTime>
#include <QString>
#include <QVector>

#include "bravoge/project/project.h"
#include "bravoge/project/scene.h"

namespace bravoge {

/// One dirty tile map kept in the recovery copy: the stem decides the file
/// (assets/maps/<stem>.json) and `json` is what the editor holds in memory.
struct RecoveryMap {
    QString stem;
    QString json;
};

/// Everything autosave keeps out of the project's real files. A recovery copy
/// never replaces src/main.es, the palette or the assets: the editor writes it
/// to .bravoge/recovery.json inside the project folder, and the files Bravo
/// reads stay exactly as the user last saved them.
struct RecoveryState {
    QDateTime savedAt;
    QString script;
    bool hasSprites = false;
    QByteArray spritePng;
    QString spriteJson;
    QVector<QColor> palette;
    QVector<RecoveryMap> maps;
    // Scene mode: the objects.json text plus every custom script, so unsaved
    // scene and script edits survive a crash too.
    bool hasScene = false;
    QString sceneJson;
    QVector<CustomScript> scripts;
    // Rooms / UI / 3D: the rooms.json, ui.json and world3d.json text when the
    // editor holds unsaved changes to them.
    bool hasExtras = false;
    QString roomsJson;
    QString uiJson;
    QString world3dJson;
};

/// Absolute path of .bravoge/recovery.json inside the project folder, or an
/// empty string when the project is closed.
QString recoveryFilePath(const Project &project);
bool recoveryExists(const Project &project);

bool writeRecovery(const Project &project, const RecoveryState &state, QString *error);
bool readRecovery(const Project &project, RecoveryState *state, QString *error);
bool removeRecovery(const Project &project);

/// True when the recovery copy holds something newer than the files on disk.
/// `summary` then names what differs ("src/main.es, sprites, maps/garden").
/// Differences in the palette alone count too.
bool recoveryDiffersFromProject(const Project &project, const RecoveryState &state,
                                QString *summary, QString *error);

} // namespace bravoge
