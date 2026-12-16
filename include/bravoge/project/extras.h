#pragma once

#include <QString>
#include <QStringList>
#include <QVector>

#include "bravoge/project/project.h"

namespace bravoge {

struct Scene; // scene.h

// ------------------------------------------------------------------- rooms

/// One doorway from a room to another room. The rectangle is in screen pixels
/// on the 160x120 screen; when the player object overlaps it, the game moves
/// the player to the target room's spawn point and switches the room.
struct RoomExit {
    int targetRoomId = 0;
    double x = 0, y = 0, w = 16, h = 16;
};

struct Room {
    int id = 0;            // 1-based, unique
    QString name;          // display name, ASCII
    QString mapId;         // tile map stem from assets/maps ("" = none)
    double spawnX = 16, spawnY = 16;
    int bgColor = 0;       // background palette index 0..15
    QVector<RoomExit> exits;
};

/// A project's rooms, saved as rooms.json in the project folder.
struct RoomsDoc {
    static constexpr int kFormatVersion = 1;
    static constexpr const char *kFormat = "bravoge-rooms";
    QVector<Room> rooms;
    int nextId = 1;

    bool isEmpty() const { return rooms.isEmpty(); }
    const Room *findRoom(int id) const;
    Room *findRoom(int id);
    Room *addRoom(const QString &name, const QString &mapId = QString());
    bool removeRoom(int id);
};

QString roomsFilePath(const Project &project);
QString roomsJsonText(const RoomsDoc &doc);
bool parseRoomsJson(const QString &text, RoomsDoc *doc, QString *error);
bool loadRooms(const Project &project, RoomsDoc *doc, QString *error);
bool saveRooms(const Project &project, const RoomsDoc &doc, QString *error);

// --------------------------------------------------------------------- UI

/// HUD widgets drawn by the generated draw() after everything else:
///   label  - text(x, y, text, color)
///   panel  - rect(x, y, w, h, color)
///   bar    - outlined meter filled from the variable `variable` (0..maxValue)
struct UiElement {
    int id = 0;
    QString type;      // "label", "panel" or "bar"
    int x = 0, y = 0, w = 24, h = 6;
    QString text;      // label text (ASCII)
    int color = 1;     // palette index 0..15
    QString variable;  // bar value variable (identifier)
    double maxValue = 10;
};

struct UiDoc {
    static constexpr int kFormatVersion = 1;
    static constexpr const char *kFormat = "bravoge-ui";
    QVector<UiElement> elements;
    int nextId = 1;

    bool isEmpty() const { return elements.isEmpty(); }
    const UiElement *findElement(int id) const;
    UiElement *findElement(int id);
    UiElement *addElement(const QString &type);
    bool removeElement(int id);
};

bool isValidUiType(const QString &type);
bool isValidVariableName(const QString &name);

QString uiFilePath(const Project &project);
QString uiJsonText(const UiDoc &doc);
bool parseUiJson(const QString &text, UiDoc *doc, QString *error);
bool loadUi(const Project &project, UiDoc *doc, QString *error);
bool saveUi(const Project &project, const UiDoc &doc, QString *error);

// --------------------------------------------------------------------- 3D

struct Mesh3D {
    int id = 0;
    QString name;
    QString shape; // "cube", "pyramid" or "octa"
    double x = 0, y = 0, z = 0; // position in world units
    double size = 18;           // half extent
    int color = 7;              // palette index 0..15
};

/// A wireframe 3D scene rendered by generated EasyScript with line(): the
/// Bravo runtime has no 3D API, so BravoGE generates the projection and edge
/// drawing itself. It is a real renderer in the runtime, not a preview stub.
struct World3D {
    static constexpr int kFormatVersion = 1;
    static constexpr const char *kFormat = "bravoge-3d";
    QVector<Mesh3D> meshes;
    int nextId = 1;
    double distance = 160; // camera distance (80..400)
    bool spin = true;      // rotate the meshes in update()

    bool isEmpty() const { return meshes.isEmpty(); }
    const Mesh3D *findMesh(int id) const;
    Mesh3D *findMesh(int id);
    Mesh3D *addMesh(const QString &shape);
    bool removeMesh(int id);
};

bool isValidMeshShape(const QString &shape);

QString world3dFilePath(const Project &project);
QString world3dJsonText(const World3D &world);
bool parseWorld3dJson(const QString &text, World3D *world, QString *error);
bool loadWorld3d(const Project &project, World3D *world, QString *error);
bool saveWorld3d(const Project &project, const World3D &world, QString *error);

// --------------------------------------------------------------- all extras

struct Extras {
    RoomsDoc rooms;
    UiDoc ui;
    World3D world3d;

    bool any() const { return !rooms.isEmpty() || !ui.isEmpty() || !world3d.isEmpty(); }
};

bool extrasExist(const Project &project);
bool loadExtras(const Project &project, Extras *extras, QString *error);
bool saveExtras(const Project &project, const Extras &extras, QString *error);

// ----------------------------------------------------------- code generation

/// EasyScript declarations appended to the generated src/main.es (arrays and
/// variables for rooms, UI bars and the 3D vertices). Empty when no extras.
QString extrasTopLevelDeclarations(const Extras &extras, const Scene &scene);

/// Variable names used by UI bar elements, so the scene generator can
/// declare any that the scripts do not define.
QStringList uiValueVariables(const Extras &extras);

/// Lines for update(dt): room exits and the 3D spin, already 4-space indented.
QString extrasUpdateBody(const Extras &extras, const Scene &scene);

/// Replaces the `clear(0)` at the start of draw(): clears with the current
/// room colour, draws the room map and the wireframe 3D scene. 4-space
/// indented, newline-terminated.
QString extrasDrawStart(const Extras &extras, const Scene &scene);

/// Lines appended at the end of draw(): the UI elements.
QString extrasDrawOverlay(const Extras &extras);

} // namespace bravoge
