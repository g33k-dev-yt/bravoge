#pragma once

#include <QString>
#include <QStringList>
#include <QVector>

#include "bravoge/project/project.h"

namespace bravoge {

struct Extras;

// ------------------------------------------------------------------- the scene

/// One object placed on the 160x120 Bravo screen. Scripts are attached to it by
/// id: a built-in preset ("player", "enemy", "coin", "platform", "bouncer") or
/// a custom script from scripts/<id>.es.
struct SceneObject {
    int id = 0;             // unique number in the scene, 1-based
    QString name;           // ASCII identifier, unique in the scene
    QString sprite;         // sprite name from assets/sprites.json, "" = none
    double x = 0, y = 0;    // top-left corner on screen, in pixels
    bool drawSprite = true; // draw the sprite at x, y before script draw() handlers
    QStringList scripts;    // attached script ids, in attachment order
};

/// A built-in script that ships with BravoGE: always available on the Scripts
/// shelf and attachable to any object without creating a file first.
struct ScriptPreset {
    QString id;      // EasyScript identifier, e.g. "player"
    QString title;   // "Player"
    QString summary; // one line shown in the project tree tooltip
    QString source;  // EasyScript text
};

/// A user script stored in the project as scripts/<id>.es.
struct CustomScript {
    QString id;      // valid script id, never equal to a preset id
    QString text;
};

/// The scene: objects on the screen plus the ids they use. Saved as
/// objects.json in the project folder. A project without objects.json is in
/// plain script mode; once the file exists (even with zero objects) the game's
/// src/main.es is generated from the scene.
struct Scene {
    static constexpr int kScreenWidth = 160;
    static constexpr int kScreenHeight = 120;
    static constexpr int kFormatVersion = 1;
    static constexpr const char *kFormat = "bravoge-scene";

    QVector<SceneObject> objects;
    int nextId = 1;

    bool isEmpty() const { return objects.isEmpty(); }
    int indexOf(int id) const;
    const SceneObject *findObject(int id) const;
    SceneObject *findObject(int id);
    bool hasObjectNamed(const QString &name) const;

    /// "player_1", "player_2", ... - first free name for the given base.
    QString uniqueObjectName(const QString &base) const;

    /// Adds an object with a fresh id and returns it (nullptr when `name` is
    /// invalid or already taken).
    SceneObject *addObject(const QString &name, const QString &sprite, double x, double y);
    bool removeObject(int id);
    bool moveObject(int id, double x, double y);

    /// Attaches a script id. Fails when the object is missing, the id is not a
    /// valid script id or the script is already attached.
    bool attachScript(int objectId, const QString &scriptId);
    bool detachScript(int objectId, const QString &scriptId);
};

// ------------------------------------------------------------------ presets

/// Every built-in script, in the order shown in the project tree.
const QVector<ScriptPreset> &scriptPresets();
const ScriptPreset *findPreset(const QString &id);
bool isPresetScript(const QString &id);

/// Script ids: a-z, 0-9 and '_', starting with a letter, at most 24 characters,
/// never equal to a preset id (those are built in).
bool isValidScriptId(const QString &id, QString *reason = nullptr);

/// Anything that may be attached to an object: a preset id or a valid custom
/// script id. Presets are built in, so their files never live in scripts/.
bool isValidScriptRef(const QString &id);

/// Object names end up in generated EasyScript comments and logs, so they stay
/// plain: a letter or '_' first, then letters, digits or '_', at most 32 chars.
bool isValidObjectName(const QString &name, QString *reason = nullptr);

/// Starter text for a new custom script: documents x, y, sprite and the three
/// handler functions, and is valid EasyScript on its own.
QString customScriptTemplate(const QString &id);

/// "preset", "custom" or "" (unknown id).
QString scriptKind(const QString &id, const QVector<CustomScript> &custom);

/// Text used in lists and the Inspector: "Player (preset)" or "mover (custom)".
QString scriptLabel(const QString &id, const QVector<CustomScript> &custom);

// --------------------------------------------------------------- scene files

/// <root>/objects.json
QString sceneFilePath(const Project &project);
/// <root>/scripts
QString customScriptDir(const Project &project);
/// <root>/scripts/<id>.es, or empty when id is not a valid script id.
QString customScriptFilePath(const Project &project, const QString &id);

bool sceneExists(const Project &project);

/// Reads objects.json. A missing file is not an error: `scene` comes back empty
/// and false is returned. Invalid JSON, unknown format or duplicates are errors
/// and leave `scene` untouched.
bool loadScene(const Project &project, Scene *scene, QString *error);
/// Writes objects.json (atomically, via QSaveFile).
bool saveScene(const Project &project, const Scene &scene, QString *error);

QString sceneJsonText(const Scene &scene);
bool parseSceneJson(const QString &text, Scene *scene, QString *error);

/// Reads every scripts/<valid-id>.es, sorted by id. Unreadable files are
/// reported in `error` (when given) and skipped.
bool loadCustomScripts(const Project &project, QVector<CustomScript> *scripts, QString *error);

/// Writes all custom scripts and removes every scripts/*.es that is not in
/// `scripts` (deleted scripts and stray .es files alike; other files stay).
/// The folder is created only when there is something to write, and removed
/// again when it ends up empty.
bool saveCustomScripts(const Project &project, const QVector<CustomScript> &scripts,
                       QString *error);

// ----------------------------------------------------------- code generation

/// Rewrites one script so it can live inside src/main.es as its own instance:
/// every identifier gets `scriptPrefix` ("o3_enemy_speed"), except keywords,
/// built-ins called as functions and the object properties x, y and sprite,
/// which map to `objectPrefix` + name ("o3_x"). Function names are prefixed
/// too, so the hooks become <scriptPrefix>start, <scriptPrefix>update, ...
QString rewriteScriptForInstance(const QString &source, const QString &scriptPrefix,
                                 const QString &objectPrefix);

/// Builds the complete EasyScript program for Bravo from the scene: object
/// properties, every attached script rewritten per object, and the init /
/// update / draw hooks that dispatch to each instance. The result only uses
/// features the real Bravo runtime supports (no includes, no closures).
QString generateMainScript(const Scene &scene, const QVector<CustomScript> &custom);

/// Same, with the Rooms / UI / 3D documents (rooms.json, ui.json,
/// world3d.json) woven into the generated program.
QString generateMainScript(const Scene &scene, const QVector<CustomScript> &custom,
                           const Extras &extras);

} // namespace bravoge
