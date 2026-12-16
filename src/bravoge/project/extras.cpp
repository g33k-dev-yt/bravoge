#include "bravoge/project/extras.h"

#include "bravoge/project/scene.h"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSet>

#include <cmath>

namespace bravoge {

namespace {

double clampD(double v, double lo, double hi) { return v < lo ? lo : (v > hi ? hi : v); }
int clampI(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }

QString numText(double v) {
    if (std::fabs(v - std::llround(v)) < 1e-9) return QString::number(std::llround(v));
    return QString::number(v, 'f', 4);
}

QString stringLiteralText(const QString &s) {
    QString out;
    for (QChar c : s) {
        if (c.unicode() < 32 || c.unicode() > 126) continue;
        if (c == QLatin1Char('\\') || c == QLatin1Char('"')) out += QLatin1Char('\\');
        out += c;
    }
    return out;
}

bool writeText(const QString &path, const QString &text, QString *error) {
    QSaveFile f(path);
    if (!f.open(QIODevice::WriteOnly)) {
        if (error) *error = QStringLiteral("Cannot write %1: %2").arg(path, f.errorString());
        return false;
    }
    const QByteArray bytes = text.toUtf8();
    if (f.write(bytes) != bytes.size() || !f.commit()) {
        if (error) *error = QStringLiteral("Cannot write %1: %2").arg(path, f.errorString());
        return false;
    }
    return true;
}

bool readText(const QString &path, QString *text, QString *error) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        if (error) *error = QStringLiteral("Cannot read %1.").arg(path);
        return false;
    }
    *text = QString::fromUtf8(f.readAll());
    return true;
}

bool isPlainAscii(const QString &s, int maxLen) {
    if (s.size() > maxLen) return false;
    for (QChar c : s)
        if (c.unicode() < 32 || c.unicode() > 126) return false;
    return true;
}

QString sanitizeAscii(const QString &s, int maxLen) {
    QString out;
    for (QChar c : s) {
        if (c.unicode() >= 32 && c.unicode() <= 126) out += c;
        if (out.size() >= maxLen) break;
    }
    return out;
}

bool validMapId(const QString &id) {
    if (id.isEmpty()) return true;
    static const QRegularExpression re(QStringLiteral("^[A-Za-z0-9_-]{1,64}$"));
    return re.match(id).hasMatch();
}

} // namespace

// ------------------------------------------------------------------- rooms

const Room *RoomsDoc::findRoom(int id) const {
    for (const Room &r : rooms)
        if (r.id == id) return &r;
    return nullptr;
}

Room *RoomsDoc::findRoom(int id) {
    for (Room &r : rooms)
        if (r.id == id) return &r;
    return nullptr;
}

Room *RoomsDoc::addRoom(const QString &name, const QString &mapId) {
    if (rooms.size() >= 64) return nullptr;
    Room r;
    r.id = nextId++;
    r.name = sanitizeAscii(name.trimmed(), 32);
    if (r.name.isEmpty()) r.name = QStringLiteral("Room %1").arg(r.id);
    r.mapId = validMapId(mapId) ? mapId : QString();
    rooms.append(r);
    return &rooms.last();
}

bool RoomsDoc::removeRoom(int id) {
    int index = -1;
    for (int i = 0; i < rooms.size(); ++i)
        if (rooms.at(i).id == id) index = i;
    if (index < 0) return false;
    rooms.removeAt(index);
    for (Room &r : rooms) {
        for (int i = r.exits.size() - 1; i >= 0; --i)
            if (r.exits.at(i).targetRoomId == id || r.exits.at(i).targetRoomId == r.id)
                r.exits.removeAt(i);
    }
    return true;
}

QString roomsFilePath(const Project &project) {
    return QDir(project.rootPath).filePath(QStringLiteral("rooms.json"));
}

QString roomsJsonText(const RoomsDoc &doc) {
    QJsonArray rooms;
    for (const Room &r : doc.rooms) {
        QJsonObject o;
        o.insert(QStringLiteral("id"), r.id);
        o.insert(QStringLiteral("name"), r.name);
        o.insert(QStringLiteral("map_id"), r.mapId);
        o.insert(QStringLiteral("spawn_x"), r.spawnX);
        o.insert(QStringLiteral("spawn_y"), r.spawnY);
        o.insert(QStringLiteral("bg_color"), r.bgColor);
        QJsonArray exits;
        for (const RoomExit &e : r.exits) {
            QJsonObject eo;
            eo.insert(QStringLiteral("target"), e.targetRoomId);
            eo.insert(QStringLiteral("x"), e.x);
            eo.insert(QStringLiteral("y"), e.y);
            eo.insert(QStringLiteral("w"), e.w);
            eo.insert(QStringLiteral("h"), e.h);
            exits.append(eo);
        }
        o.insert(QStringLiteral("exits"), exits);
        rooms.append(o);
    }
    QJsonObject root;
    root.insert(QStringLiteral("format"), QString::fromLatin1(RoomsDoc::kFormat));
    root.insert(QStringLiteral("format_version"), RoomsDoc::kFormatVersion);
    root.insert(QStringLiteral("next_id"), doc.nextId);
    root.insert(QStringLiteral("rooms"), rooms);
    return QString::fromUtf8(QJsonDocument(root).toJson(QJsonDocument::Indented));
}

bool parseRoomsJson(const QString &text, RoomsDoc *doc, QString *error) {
    auto fail = [&](const QString &m) {
        if (error) *error = QStringLiteral("rooms.json: ") + m;
        return false;
    };
    QJsonParseError pe;
    const QJsonDocument jd = QJsonDocument::fromJson(text.toUtf8(), &pe);
    if (pe.error != QJsonParseError::NoError || !jd.isObject())
        return fail(QStringLiteral("invalid JSON (%1)").arg(pe.errorString()));
    const QJsonObject root = jd.object();
    if (root.value(QStringLiteral("format")).toString() !=
        QString::fromLatin1(RoomsDoc::kFormat))
        return fail(QStringLiteral("not a BravoGE rooms file"));
    if (root.value(QStringLiteral("format_version")).toInt() != RoomsDoc::kFormatVersion)
        return fail(QStringLiteral("unsupported format_version"));
    RoomsDoc out;
    QSet<int> ids;
    QSet<QString> names;
    const QJsonArray rooms = root.value(QStringLiteral("rooms")).toArray();
    if (rooms.size() > 64) return fail(QStringLiteral("too many rooms (max 64)"));
    for (const QJsonValue &rv : rooms) {
        if (!rv.isObject()) return fail(QStringLiteral("room entry is not an object"));
        const QJsonObject ro = rv.toObject();
        Room r;
        r.id = ro.value(QStringLiteral("id")).toInt();
        if (r.id <= 0 || ids.contains(r.id))
            return fail(QStringLiteral("invalid or duplicate room id"));
        r.name = sanitizeAscii(ro.value(QStringLiteral("name")).toString(), 32).trimmed();
        if (r.name.isEmpty()) r.name = QStringLiteral("Room %1").arg(r.id);
        if (names.contains(r.name))
            return fail(QStringLiteral("duplicate room name \"%1\"").arg(r.name));
        r.mapId = ro.value(QStringLiteral("map_id")).toString();
        if (!validMapId(r.mapId))
            return fail(QStringLiteral("invalid map id \"%1\"").arg(r.mapId));
        r.spawnX = clampD(ro.value(QStringLiteral("spawn_x")).toDouble(16), 0, 159);
        r.spawnY = clampD(ro.value(QStringLiteral("spawn_y")).toDouble(16), 0, 119);
        r.bgColor = clampI(ro.value(QStringLiteral("bg_color")).toInt(0), 0, 15);
        const QJsonArray exits = ro.value(QStringLiteral("exits")).toArray();
        if (exits.size() > 16) return fail(QStringLiteral("too many exits in a room (max 16)"));
        for (const QJsonValue &ev : exits) {
            if (!ev.isObject()) return fail(QStringLiteral("exit entry is not an object"));
            const QJsonObject eo = ev.toObject();
            RoomExit e;
            e.targetRoomId = eo.value(QStringLiteral("target")).toInt();
            e.x = clampD(eo.value(QStringLiteral("x")).toDouble(0), 0, 160);
            e.y = clampD(eo.value(QStringLiteral("y")).toDouble(0), 0, 120);
            e.w = clampD(eo.value(QStringLiteral("w")).toDouble(16), 1, 160);
            e.h = clampD(eo.value(QStringLiteral("h")).toDouble(16), 1, 120);
            r.exits.append(e);
        }
        ids.insert(r.id);
        names.insert(r.name);
        out.rooms.append(r);
    }
    // Validate exits after all rooms are known.
    for (const Room &r : out.rooms) {
        for (const RoomExit &e : r.exits) {
            if (!ids.contains(e.targetRoomId))
                return fail(QStringLiteral("exit in \"%1\" points to a missing room").arg(r.name));
        }
    }
    out.nextId = root.value(QStringLiteral("next_id")).toInt(1);
    for (int id : ids)
        if (id >= out.nextId) out.nextId = id + 1;
    if (out.nextId < 1) out.nextId = 1;
    *doc = out;
    return true;
}

bool loadRooms(const Project &project, RoomsDoc *doc, QString *error) {
    const QString path = roomsFilePath(project);
    if (!QFile::exists(path)) {
        if (doc) *doc = RoomsDoc();
        return true;
    }
    QString text;
    if (!readText(path, &text, error)) return false;
    return parseRoomsJson(text, doc, error);
}

bool saveRooms(const Project &project, const RoomsDoc &doc, QString *error) {
    return writeText(roomsFilePath(project), roomsJsonText(doc), error);
}

// --------------------------------------------------------------------- UI

bool isValidUiType(const QString &type) {
    return type == QLatin1String("label") || type == QLatin1String("panel") ||
           type == QLatin1String("bar");
}

bool isValidVariableName(const QString &name) {
    static const QRegularExpression re(QStringLiteral("^[A-Za-z_][A-Za-z0-9_]{0,23}$"));
    return re.match(name).hasMatch();
}

const UiElement *UiDoc::findElement(int id) const {
    for (const UiElement &e : elements)
        if (e.id == id) return &e;
    return nullptr;
}

UiElement *UiDoc::findElement(int id) {
    for (UiElement &e : elements)
        if (e.id == id) return &e;
    return nullptr;
}

UiElement *UiDoc::addElement(const QString &type) {
    if (elements.size() >= 64 || !isValidUiType(type)) return nullptr;
    UiElement e;
    e.id = nextId++;
    e.type = type;
    if (type == QLatin1String("label")) {
        e.x = 4;
        e.y = 4;
        e.text = QStringLiteral("SCORE");
        e.color = 1;
        e.w = 0;
        e.h = 0;
    } else if (type == QLatin1String("panel")) {
        e.x = 4;
        e.y = 96;
        e.w = 40;
        e.h = 14;
        e.color = 3;
    } else {
        e.x = 50;
        e.y = 4;
        e.w = 60;
        e.h = 7;
        e.color = 4;
        e.variable = QStringLiteral("score");
        e.maxValue = 10;
    }
    elements.append(e);
    return &elements.last();
}

bool UiDoc::removeElement(int id) {
    for (int i = 0; i < elements.size(); ++i) {
        if (elements.at(i).id == id) {
            elements.removeAt(i);
            return true;
        }
    }
    return false;
}

QString uiFilePath(const Project &project) {
    return QDir(project.rootPath).filePath(QStringLiteral("ui.json"));
}

QString uiJsonText(const UiDoc &doc) {
    QJsonArray elements;
    for (const UiElement &e : doc.elements) {
        QJsonObject o;
        o.insert(QStringLiteral("id"), e.id);
        o.insert(QStringLiteral("type"), e.type);
        o.insert(QStringLiteral("x"), e.x);
        o.insert(QStringLiteral("y"), e.y);
        o.insert(QStringLiteral("w"), e.w);
        o.insert(QStringLiteral("h"), e.h);
        o.insert(QStringLiteral("text"), e.text);
        o.insert(QStringLiteral("color"), e.color);
        o.insert(QStringLiteral("variable"), e.variable);
        o.insert(QStringLiteral("max"), e.maxValue);
        elements.append(o);
    }
    QJsonObject root;
    root.insert(QStringLiteral("format"), QString::fromLatin1(UiDoc::kFormat));
    root.insert(QStringLiteral("format_version"), UiDoc::kFormatVersion);
    root.insert(QStringLiteral("next_id"), doc.nextId);
    root.insert(QStringLiteral("elements"), elements);
    return QString::fromUtf8(QJsonDocument(root).toJson(QJsonDocument::Indented));
}

bool parseUiJson(const QString &text, UiDoc *doc, QString *error) {
    auto fail = [&](const QString &m) {
        if (error) *error = QStringLiteral("ui.json: ") + m;
        return false;
    };
    QJsonParseError pe;
    const QJsonDocument jd = QJsonDocument::fromJson(text.toUtf8(), &pe);
    if (pe.error != QJsonParseError::NoError || !jd.isObject())
        return fail(QStringLiteral("invalid JSON (%1)").arg(pe.errorString()));
    const QJsonObject root = jd.object();
    if (root.value(QStringLiteral("format")).toString() != QString::fromLatin1(UiDoc::kFormat))
        return fail(QStringLiteral("not a BravoGE UI file"));
    if (root.value(QStringLiteral("format_version")).toInt() != UiDoc::kFormatVersion)
        return fail(QStringLiteral("unsupported format_version"));
    UiDoc out;
    QSet<int> ids;
    const QJsonArray elements = root.value(QStringLiteral("elements")).toArray();
    if (elements.size() > 64) return fail(QStringLiteral("too many UI elements (max 64)"));
    for (const QJsonValue &ev : elements) {
        if (!ev.isObject()) return fail(QStringLiteral("element entry is not an object"));
        const QJsonObject eo = ev.toObject();
        UiElement e;
        e.id = eo.value(QStringLiteral("id")).toInt();
        if (e.id <= 0 || ids.contains(e.id))
            return fail(QStringLiteral("invalid or duplicate element id"));
        e.type = eo.value(QStringLiteral("type")).toString();
        if (!isValidUiType(e.type))
            return fail(QStringLiteral("unknown element type \"%1\"").arg(e.type));
        e.x = clampI(eo.value(QStringLiteral("x")).toInt(0), 0, 160);
        e.y = clampI(eo.value(QStringLiteral("y")).toInt(0), 0, 120);
        e.w = clampI(eo.value(QStringLiteral("w")).toInt(24), 1, 160);
        e.h = clampI(eo.value(QStringLiteral("h")).toInt(6), 1, 120);
        e.text = sanitizeAscii(eo.value(QStringLiteral("text")).toString(), 32);
        e.color = clampI(eo.value(QStringLiteral("color")).toInt(1), 0, 15);
        e.variable = eo.value(QStringLiteral("variable")).toString();
        e.maxValue = clampD(eo.value(QStringLiteral("max")).toDouble(10), 0.001, 1000000);
        if (e.type == QLatin1String("bar")) {
            if (e.w < 3) e.w = 3;
            if (e.h < 3) e.h = 3;
            if (e.variable.isEmpty()) e.variable = QStringLiteral("score");
            if (!isValidVariableName(e.variable))
                return fail(QStringLiteral("invalid bar variable \"%1\"").arg(e.variable));
        } else if (e.type == QLatin1String("panel")) {
            if (e.w < 1) e.w = 1;
            if (e.h < 1) e.h = 1;
        }
        ids.insert(e.id);
        out.elements.append(e);
    }
    out.nextId = root.value(QStringLiteral("next_id")).toInt(1);
    for (int id : ids)
        if (id >= out.nextId) out.nextId = id + 1;
    if (out.nextId < 1) out.nextId = 1;
    *doc = out;
    return true;
}

bool loadUi(const Project &project, UiDoc *doc, QString *error) {
    const QString path = uiFilePath(project);
    if (!QFile::exists(path)) {
        if (doc) *doc = UiDoc();
        return true;
    }
    QString text;
    if (!readText(path, &text, error)) return false;
    return parseUiJson(text, doc, error);
}

bool saveUi(const Project &project, const UiDoc &doc, QString *error) {
    return writeText(uiFilePath(project), uiJsonText(doc), error);
}

// --------------------------------------------------------------------- 3D

bool isValidMeshShape(const QString &shape) {
    return shape == QLatin1String("cube") || shape == QLatin1String("pyramid") ||
           shape == QLatin1String("octa");
}

const Mesh3D *World3D::findMesh(int id) const {
    for (const Mesh3D &m : meshes)
        if (m.id == id) return &m;
    return nullptr;
}

Mesh3D *World3D::findMesh(int id) {
    for (Mesh3D &m : meshes)
        if (m.id == id) return &m;
    return nullptr;
}

Mesh3D *World3D::addMesh(const QString &shape) {
    if (meshes.size() >= 16 || !isValidMeshShape(shape)) return nullptr;
    Mesh3D m;
    m.id = nextId++;
    m.name = QStringLiteral("%1 %2")
                 .arg(shape.left(1).toUpper() + shape.mid(1))
                 .arg(m.id);
    m.shape = shape;
    const int n = meshes.size();
    m.x = (n % 2 == 0) ? -14.0 + n * 12.0 : 14.0 - n * 8.0;
    m.y = (n % 3 - 1) * 6.0;
    m.z = (n % 2) * 8.0;
    if (shape == QLatin1String("cube"))
        m.color = 7;
    else if (shape == QLatin1String("pyramid"))
        m.color = 6;
    else
        m.color = 4;
    meshes.append(m);
    return &meshes.last();
}

bool World3D::removeMesh(int id) {
    for (int i = 0; i < meshes.size(); ++i) {
        if (meshes.at(i).id == id) {
            meshes.removeAt(i);
            return true;
        }
    }
    return false;
}

QString world3dFilePath(const Project &project) {
    return QDir(project.rootPath).filePath(QStringLiteral("world3d.json"));
}

QString world3dJsonText(const World3D &world) {
    QJsonArray meshes;
    for (const Mesh3D &m : world.meshes) {
        QJsonObject o;
        o.insert(QStringLiteral("id"), m.id);
        o.insert(QStringLiteral("name"), m.name);
        o.insert(QStringLiteral("shape"), m.shape);
        o.insert(QStringLiteral("x"), m.x);
        o.insert(QStringLiteral("y"), m.y);
        o.insert(QStringLiteral("z"), m.z);
        o.insert(QStringLiteral("size"), m.size);
        o.insert(QStringLiteral("color"), m.color);
        meshes.append(o);
    }
    QJsonObject root;
    root.insert(QStringLiteral("format"), QString::fromLatin1(World3D::kFormat));
    root.insert(QStringLiteral("format_version"), World3D::kFormatVersion);
    root.insert(QStringLiteral("next_id"), world.nextId);
    root.insert(QStringLiteral("distance"), world.distance);
    root.insert(QStringLiteral("spin"), world.spin);
    root.insert(QStringLiteral("meshes"), meshes);
    return QString::fromUtf8(QJsonDocument(root).toJson(QJsonDocument::Indented));
}

bool parseWorld3dJson(const QString &text, World3D *world, QString *error) {
    auto fail = [&](const QString &m) {
        if (error) *error = QStringLiteral("world3d.json: ") + m;
        return false;
    };
    QJsonParseError pe;
    const QJsonDocument jd = QJsonDocument::fromJson(text.toUtf8(), &pe);
    if (pe.error != QJsonParseError::NoError || !jd.isObject())
        return fail(QStringLiteral("invalid JSON (%1)").arg(pe.errorString()));
    const QJsonObject root = jd.object();
    if (root.value(QStringLiteral("format")).toString() !=
        QString::fromLatin1(World3D::kFormat))
        return fail(QStringLiteral("not a BravoGE 3D file"));
    if (root.value(QStringLiteral("format_version")).toInt() != World3D::kFormatVersion)
        return fail(QStringLiteral("unsupported format_version"));
    World3D out;
    out.distance = clampD(root.value(QStringLiteral("distance")).toDouble(160), 80, 400);
    out.spin = root.value(QStringLiteral("spin")).toBool(true);
    QSet<int> ids;
    const QJsonArray meshes = root.value(QStringLiteral("meshes")).toArray();
    if (meshes.size() > 16) return fail(QStringLiteral("too many 3D meshes (max 16)"));
    for (const QJsonValue &mv : meshes) {
        if (!mv.isObject()) return fail(QStringLiteral("mesh entry is not an object"));
        const QJsonObject mo = mv.toObject();
        Mesh3D m;
        m.id = mo.value(QStringLiteral("id")).toInt();
        if (m.id <= 0 || ids.contains(m.id))
            return fail(QStringLiteral("invalid or duplicate mesh id"));
        m.shape = mo.value(QStringLiteral("shape")).toString();
        if (!isValidMeshShape(m.shape))
            return fail(QStringLiteral("unknown shape \"%1\"").arg(m.shape));
        m.name = sanitizeAscii(mo.value(QStringLiteral("name")).toString(), 32).trimmed();
        if (m.name.isEmpty()) m.name = QStringLiteral("Mesh %1").arg(m.id);
        m.x = clampD(mo.value(QStringLiteral("x")).toDouble(0), -60, 60);
        m.y = clampD(mo.value(QStringLiteral("y")).toDouble(0), -60, 60);
        m.z = clampD(mo.value(QStringLiteral("z")).toDouble(0), -30, 30);
        m.size = clampD(mo.value(QStringLiteral("size")).toDouble(18), 4, 36);
        m.color = clampI(mo.value(QStringLiteral("color")).toInt(7), 0, 15);
        ids.insert(m.id);
        out.meshes.append(m);
    }
    out.nextId = root.value(QStringLiteral("next_id")).toInt(1);
    for (int id : ids)
        if (id >= out.nextId) out.nextId = id + 1;
    if (out.nextId < 1) out.nextId = 1;
    *world = out;
    return true;
}

bool loadWorld3d(const Project &project, World3D *world, QString *error) {
    const QString path = world3dFilePath(project);
    if (!QFile::exists(path)) {
        if (world) *world = World3D();
        return true;
    }
    QString text;
    if (!readText(path, &text, error)) return false;
    return parseWorld3dJson(text, world, error);
}

bool saveWorld3d(const Project &project, const World3D &world, QString *error) {
    return writeText(world3dFilePath(project), world3dJsonText(world), error);
}

// --------------------------------------------------------------- all extras

bool extrasExist(const Project &project) {
    return QFile::exists(roomsFilePath(project)) || QFile::exists(uiFilePath(project)) ||
           QFile::exists(world3dFilePath(project));
}

bool loadExtras(const Project &project, Extras *extras, QString *error) {
    Extras out;
    if (QFile::exists(roomsFilePath(project)) && !loadRooms(project, &out.rooms, error))
        return false;
    if (QFile::exists(uiFilePath(project)) && !loadUi(project, &out.ui, error)) return false;
    if (QFile::exists(world3dFilePath(project)) && !loadWorld3d(project, &out.world3d, error))
        return false;
    if (extras) *extras = out;
    return true;
}

bool saveExtras(const Project &project, const Extras &extras, QString *error) {
    if (!saveRooms(project, extras.rooms, error)) return false;
    if (!saveUi(project, extras.ui, error)) return false;
    if (!saveWorld3d(project, extras.world3d, error)) return false;
    return true;
}

// ----------------------------------------------------------- code generation

namespace {

struct V3 {
    double x, y, z;
};

void shapeGeometry(const QString &shape, QVector<V3> *verts, QVector<QPair<int, int>> *edges) {
    verts->clear();
    edges->clear();
    if (shape == QLatin1String("pyramid")) {
        *verts = {{-0.8, 0.8, -0.8}, {0.8, 0.8, -0.8}, {0.8, 0.8, 0.8},
                  {-0.8, 0.8, 0.8},  {0, -0.9, 0}};
        *edges = {{0, 1}, {1, 2}, {2, 3}, {3, 0}, {0, 4}, {1, 4}, {2, 4}, {3, 4}};
    } else if (shape == QLatin1String("octa")) {
        *verts = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
        *edges = {{0, 2}, {0, 3}, {0, 4}, {0, 5}, {1, 2}, {1, 3},
                  {1, 4}, {1, 5}, {2, 4}, {2, 5}, {3, 4}, {3, 5}};
    } else { // cube
        *verts = {{-1, -1, -1}, {1, -1, -1}, {1, 1, -1}, {-1, 1, -1},
                  {-1, -1, 1},  {1, -1, 1},  {1, 1, 1},  {-1, 1, 1}};
        *edges = {{0, 1}, {1, 2}, {2, 3}, {3, 0}, {4, 5}, {5, 6},
                  {6, 7}, {7, 4}, {0, 4}, {1, 5}, {2, 6}, {3, 7}};
    }
}

// Bakes an initial tilt so the mesh reads as 3D before it starts spinning.
V3 initialTilt(const V3 &v) {
    const double ax = 0.35; // ~20 degrees around X
    const double ay = 0.44; // ~25 degrees around Y
    const double cx = std::cos(ax), sx = std::sin(ax);
    const double cy = std::cos(ay), sy = std::sin(ay);
    const double y1 = v.y * cx - v.z * sx;
    const double z1 = v.y * sx + v.z * cx;
    return {v.x * cy + z1 * sy, y1, z1 * cy - v.x * sy};
}

const SceneObject *playerForRooms(const Scene &scene) {
    for (const SceneObject &o : scene.objects)
        if (o.name.startsWith(QStringLiteral("player"), Qt::CaseInsensitive)) return &o;
    if (!scene.objects.isEmpty()) return &scene.objects.first();
    return nullptr;
}

} // namespace

QStringList uiValueVariables(const Extras &extras) {
    QStringList vars;
    for (const UiElement &e : extras.ui.elements) {
        if (e.type == QLatin1String("bar") && isValidVariableName(e.variable) &&
            !vars.contains(e.variable))
            vars << e.variable;
    }
    return vars;
}

QString extrasTopLevelDeclarations(const Extras &extras, const Scene &scene) {
    Q_UNUSED(scene);
    QString out;

    if (!extras.rooms.isEmpty()) {
        out += QStringLiteral("\n# --- Rooms (rooms.json)\n");
        const RoomsDoc &doc = extras.rooms;
        out += QStringLiteral("let room_current = 0\n");
        QStringList bgs, maps;
        for (const Room &r : doc.rooms) {
            bgs << QString::number(r.bgColor);
            maps << QStringLiteral("\"%1\"").arg(stringLiteralText(r.mapId));
        }
        out += QStringLiteral("let room_bgs = [%1]\n").arg(bgs.join(QStringLiteral(", ")));
        out += QStringLiteral("let room_maps = [%1]\n").arg(maps.join(QStringLiteral(", ")));
    }

    if (!extras.world3d.isEmpty()) {
        const World3D &world = extras.world3d;
        out += QStringLiteral("\n# --- 3D wireframe scene (world3d.json)\n");
        out += QStringLiteral("let w3d_tmp = 0\n");
        for (const Mesh3D &m : world.meshes) {
            QVector<V3> verts;
            QVector<QPair<int, int>> edges;
            shapeGeometry(m.shape, &verts, &edges);
            const double dist = world.distance;
            Q_UNUSED(dist);
            for (int i = 0; i < verts.size(); ++i) {
                const V3 v = initialTilt(verts.at(i));
                const QString base = QStringLiteral("w3d_%1_v%2").arg(m.id).arg(i);
                out += QStringLiteral("let %1x = %2\n").arg(base, numText(v.x * m.size));
                out += QStringLiteral("let %1y = %2\n").arg(base, numText(v.y * m.size));
                out += QStringLiteral("let %1z = %2\n").arg(base, numText(v.z * m.size));
                out += QStringLiteral("let w3d_%1_p%2x = 0\n").arg(m.id).arg(i);
                out += QStringLiteral("let w3d_%1_p%2y = 0\n").arg(m.id).arg(i);
            }
        }
    }
    return out;
}

QString extrasUpdateBody(const Extras &extras, const Scene &scene) {
    QString out;
    const SceneObject *player = playerForRooms(scene);
    if (!extras.rooms.isEmpty() && player) {
        const RoomsDoc &doc = extras.rooms;
        const QString px = QStringLiteral("o%1_x").arg(player->id);
        const QString py = QStringLiteral("o%1_y").arg(player->id);
        out += QStringLiteral("    # room exits: move into a doorway to change rooms\n");
        for (int i = 0; i < doc.rooms.size(); ++i) {
            const Room &room = doc.rooms.at(i);
            for (const RoomExit &e : room.exits) {
                int targetIndex = -1;
                for (int j = 0; j < doc.rooms.size(); ++j)
                    if (doc.rooms.at(j).id == e.targetRoomId) targetIndex = j;
                if (targetIndex < 0) continue;
                const Room &target = doc.rooms.at(targetIndex);
                out += QStringLiteral("    if room_current == %1 {\n").arg(i);
                out += QStringLiteral(
                           "        if %1 + 8 > %2 and %1 < %3 and %4 + 8 > %5 and %4 < %6 {\n")
                           .arg(px, numText(e.x), numText(e.x + e.w), py, numText(e.y),
                                numText(e.y + e.h));
                out += QStringLiteral("            room_current = %1\n").arg(targetIndex);
                out += QStringLiteral("            %1 = %2\n").arg(px, numText(target.spawnX));
                out += QStringLiteral("            %1 = %2\n").arg(py, numText(target.spawnY));
                out += QStringLiteral("        }\n    }\n");
            }
        }
    }

    if (!extras.world3d.isEmpty() && extras.world3d.spin) {
        const World3D &world = extras.world3d;
        out += QStringLiteral("    # spin the 3D wireframe meshes around the Y axis\n");
        const double c = 0.99619;
        const double s = 0.08716;
        for (const Mesh3D &m : world.meshes) {
            QVector<V3> verts;
            QVector<QPair<int, int>> edges;
            shapeGeometry(m.shape, &verts, &edges);
            for (int i = 0; i < verts.size(); ++i) {
                const QString base = QStringLiteral("w3d_%1_v%2").arg(m.id).arg(i);
                out += QStringLiteral("    w3d_tmp = %1x\n").arg(base);
                out += QStringLiteral("    %1x = w3d_tmp * %2 + %1z * %3\n")
                           .arg(base, numText(c), numText(s));
                out += QStringLiteral("    %1z = %1z * %2 - w3d_tmp * %3\n")
                           .arg(base, numText(c), numText(s));
            }
        }
    }
    return out;
}

QString extrasDrawStart(const Extras &extras, const Scene &scene) {
    Q_UNUSED(scene);
    QString out;
    if (!extras.rooms.isEmpty()) {
        out += QStringLiteral("    clear(room_bgs[room_current])\n");
        out += QStringLiteral("    if room_maps[room_current] != \"\" {\n");
        out += QStringLiteral("        map_draw(room_maps[room_current], 0, 0)\n");
        out += QStringLiteral("    }\n");
    } else {
        out += QStringLiteral("    clear(0)\n");
    }

    if (!extras.world3d.isEmpty()) {
        const World3D &world = extras.world3d;
        out += QStringLiteral("    # 3D wireframe projection and edges (world3d.json)\n");
        for (const Mesh3D &m : world.meshes) {
            QVector<V3> verts;
            QVector<QPair<int, int>> edges;
            shapeGeometry(m.shape, &verts, &edges);
            for (int i = 0; i < verts.size(); ++i) {
                const QString base = QStringLiteral("w3d_%1_v%2").arg(m.id).arg(i);
                const QString px = QStringLiteral("w3d_%1_p%2x").arg(m.id).arg(i);
                const QString py = QStringLiteral("w3d_%1_p%2y").arg(m.id).arg(i);
                const QString depth = QStringLiteral("w3d_%1_v%2z").arg(m.id).arg(i);
                out += QStringLiteral("    %1 = 80 + (%2 + %3x) * (%4 / (%4 + %5 + %6))\n")
                           .arg(px, numText(m.x), base, numText(world.distance), numText(m.z),
                                depth);
                out += QStringLiteral("    %1 = 60 + (%2 + %3y) * (%4 / (%4 + %5 + %6))\n")
                           .arg(py, numText(m.y), base, numText(world.distance), numText(m.z),
                                depth);
            }
            for (const QPair<int, int> &e : edges) {
                out += QStringLiteral("    line(w3d_%1_p%2x, w3d_%1_p%2y, w3d_%1_p%3x, "
                                      "w3d_%1_p%3y, %4)\n")
                           .arg(m.id)
                           .arg(e.first)
                           .arg(e.second)
                           .arg(m.color);
            }
        }
    }
    return out;
}

QString extrasDrawOverlay(const Extras &extras) {
    QString out;
    if (extras.ui.isEmpty()) return out;
    out += QStringLiteral("    # UI elements (ui.json)\n");
    for (const UiElement &e : extras.ui.elements) {
        const int x = clampI(e.x, 0, 160);
        const int y = clampI(e.y, 0, 120);
        const int w = clampI(e.w, 1, 160);
        const int h = clampI(e.h, 1, 120);
        const int color = clampI(e.color, 0, 15);
        if (e.type == QLatin1String("label")) {
            out += QStringLiteral("    text(%1, %2, \"%3\", %4)\n")
                       .arg(x)
                       .arg(y)
                       .arg(stringLiteralText(e.text))
                       .arg(color);
        } else if (e.type == QLatin1String("panel")) {
            out += QStringLiteral("    rect(%1, %2, %3, %4, %5)\n")
                       .arg(x)
                       .arg(y)
                       .arg(w)
                       .arg(h)
                       .arg(color);
        } else if (e.type == QLatin1String("bar") && isValidVariableName(e.variable)) {
            const int innerW = qMax(1, w - 2);
            const int innerH = qMax(1, h - 2);
            out += QStringLiteral("    outline(%1, %2, %3, %4, %5)\n")
                       .arg(x)
                       .arg(y)
                       .arg(w)
                       .arg(h)
                       .arg(color);
            out += QStringLiteral("    if %1 > 0 {\n").arg(e.variable);
            out += QStringLiteral("        if %1 >= %2 {\n").arg(e.variable, numText(e.maxValue));
            out += QStringLiteral("            rect(%1, %2, %3, %4, %5)\n")
                       .arg(x + 1)
                       .arg(y + 1)
                       .arg(innerW)
                       .arg(innerH)
                       .arg(color);
            out += QStringLiteral("        } else {\n");
            out += QStringLiteral("            rect(%1, %2, %3 * %4 / %5, %6, %7)\n")
                       .arg(x + 1)
                       .arg(y + 1)
                       .arg(e.variable)
                       .arg(innerW)
                       .arg(numText(e.maxValue))
                       .arg(innerH)
                       .arg(color);
            out += QStringLiteral("        }\n    }\n");
        }
    }
    return out;
}

} // namespace bravoge
