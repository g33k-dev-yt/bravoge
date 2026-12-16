#include "bravoge/project/scene.h"

#include "bravoge/project/extras.h"

#include "bravoge/project/easyscript_lint.h"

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

#include <cmath>

namespace bravoge {

// -------------------------------------------------------------------- presets

namespace {

ScriptPreset makePreset(const char *id, const char *title, const char *summary,
                        const char *source) {
    ScriptPreset p;
    p.id = QString::fromLatin1(id);
    p.title = QString::fromLatin1(title);
    p.summary = QString::fromLatin1(summary);
    p.source = QString::fromLatin1(source);
    return p;
}

// The presets only use EasyScript the real Bravo runtime understands. x, y and
// sprite are the object's properties; every other top-level let is a field of
// this script instance. Scripts stay ASCII-only (the Bravo lexer rejects other
// characters).

const char *kPlayerSource = R"ES(# Preset: Player - moves with the arrow keys (or WASD) and stays on screen.
let speed = 60

function update(dt) {
    if button("left") {
        x -= speed * dt
    }
    if button("right") {
        x += speed * dt
    }
    if button("up") {
        y -= speed * dt
    }
    if button("down") {
        y += speed * dt
    }
    if x < 0 {
        x = 0
    }
    if x > 152 {
        x = 152
    }
    if y < 0 {
        y = 0
    }
    if y > 112 {
        y = 112
    }
}
)ES";

const char *kEnemySource = R"ES(# Preset: Enemy - patrols left and right and turns at the screen edges.
let speed = 30
let dir = 1

function start() {
    if dir == 0 {
        dir = 1
    }
}

function update(dt) {
    x += speed * dir * dt
    if x > 148 {
        x = 148
        dir = -1
    }
    if x < 4 {
        x = 4
        dir = 1
    }
}
)ES";

const char *kCoinSource = R"ES(# Preset: Coin - bobs up and down around the place where it was put.
let time = 0
let base_y = 0
let ready = false

function start() {
    base_y = y
    time = 0
    ready = true
}

function update(dt) {
    if ready == false {
        base_y = y
        ready = true
    }
    time += dt
    if time >= 1.2 {
        time = time - 1.2
    }
    if time < 0.6 {
        y = base_y - 6 * (time / 0.6)
    } else {
        y = base_y - 6 * ((1.2 - time) / 0.6)
    }
}
)ES";

const char *kPlatformSource = R"ES(# Preset: Platform - slides left and right around the place where it was put.
let speed = 20
let range = 20
let dir = 1
let base_x = 0
let ready = false

function start() {
    base_x = x
    ready = true
}

function update(dt) {
    if ready == false {
        base_x = x
        ready = true
    }
    x += speed * dir * dt
    if x > base_x + range {
        x = base_x + range
        dir = -1
    }
    if x < base_x - range {
        x = base_x - range
        dir = 1
    }
}
)ES";

const char *kBouncerSource = R"ES(# Preset: Bouncer - bounces diagonally off the screen edges.
let vx = 45
let vy = 35

function update(dt) {
    x += vx * dt
    y += vy * dt
    if x > 152 {
        x = 152
        vx = -vx
    }
    if x < 0 {
        x = 0
        vx = -vx
    }
    if y > 112 {
        y = 112
        vy = -vy
    }
    if y < 0 {
        y = 0
        vy = -vy
    }
}
)ES";

} // namespace

const QVector<ScriptPreset> &scriptPresets() {
    static const QVector<ScriptPreset> presets = {
        makePreset("player", "Player", "Moves with the arrow keys (or WASD) and stays on screen.",
                   kPlayerSource),
        makePreset("enemy", "Enemy", "Patrols left and right, turning at the screen edges.",
                   kEnemySource),
        makePreset("coin", "Coin", "Bobs up and down around the place where it was put.",
                   kCoinSource),
        makePreset("platform", "Platform", "Slides left and right around its start position.",
                   kPlatformSource),
        makePreset("bouncer", "Bouncer", "Bounces diagonally off the screen edges.",
                   kBouncerSource),
    };
    return presets;
}

const ScriptPreset *findPreset(const QString &id) {
    for (const ScriptPreset &p : scriptPresets())
        if (p.id == id) return &p;
    return nullptr;
}

bool isPresetScript(const QString &id) { return findPreset(id) != nullptr; }

bool isValidScriptId(const QString &id, QString *reason) {
    static const QRegularExpression re(QStringLiteral("^[a-z][a-z0-9_]{0,23}$"));
    if (!re.match(id).hasMatch()) {
        if (reason)
            *reason = QStringLiteral(
                "Script name \"%1\" must be 1-24 characters: lowercase a-z, digits and '_', "
                "starting with a letter.").arg(id);
        return false;
    }
    if (isPresetScript(id)) {
        if (reason)
            *reason = QStringLiteral(
                "\"%1\" is a built-in preset script. Choose another name for your own script.")
                .arg(id);
        return false;
    }
    return true;
}

bool isValidScriptRef(const QString &id) {
    static const QRegularExpression re(QStringLiteral("^[a-z][a-z0-9_]{0,23}$"));
    return isPresetScript(id) || re.match(id).hasMatch();
}

bool isValidObjectName(const QString &name, QString *reason) {
    static const QRegularExpression re(QStringLiteral("^[A-Za-z_][A-Za-z0-9_]{0,31}$"));
    if (!re.match(name).hasMatch()) {
        if (reason)
            *reason = QStringLiteral(
                "Object name \"%1\" must be 1-32 characters: letters, digits and '_', not starting "
                "with a digit.").arg(name);
        return false;
    }
    return true;
}

QString customScriptTemplate(const QString &id) {
    return QStringLiteral(
               "# scripts/%1.es - a script attached to objects in the scene.\n"
               "# Drag it from PROJECT / ASSETS onto an object (in the tree or the Scene view).\n"
               "#\n"
               "# Inside a script:\n"
               "#   x, y        the object's position in pixels (the screen is 160x120)\n"
               "#   sprite      the object's sprite name\n"
               "#   start()     runs once when the game starts\n"
               "#   update(dt)  runs every frame; dt is the frame time in seconds\n"
               "#   draw()      runs every frame after the object's sprite is drawn\n"
               "# Top-level \"let\" names are fields kept separately for every object.\n"
               "# Keep the code ASCII-only: the Bravo runtime rejects other characters.\n"
               "\n"
               "let speed = 40\n"
               "\n"
               "function start() {\n"
               "    # runs once when the game starts\n"
               "}\n"
               "\n"
               "function update(dt) {\n"
               "    # example: slide right and wrap around the screen\n"
               "    x += speed * dt\n"
               "    if x > 152 {\n"
               "        x = 0\n"
               "    }\n"
               "}\n"
               "\n"
               "function draw() {\n"
               "    # optional: draw extra pixels or text here\n"
               "}\n")
        .arg(id);
}

QString scriptKind(const QString &id, const QVector<CustomScript> &custom) {
    if (findPreset(id)) return QStringLiteral("preset");
    for (const CustomScript &c : custom)
        if (c.id == id) return QStringLiteral("custom");
    return QString();
}

QString scriptLabel(const QString &id, const QVector<CustomScript> &custom) {
    if (const ScriptPreset *p = findPreset(id))
        return QStringLiteral("%1 (preset)").arg(p->title);
    for (const CustomScript &c : custom)
        if (c.id == id) return QStringLiteral("%1 (custom)").arg(c.id);
    return QStringLiteral("%1 (missing)").arg(id);
}

// ---------------------------------------------------------------------- scene

int Scene::indexOf(int id) const {
    for (int i = 0; i < objects.size(); ++i)
        if (objects.at(i).id == id) return i;
    return -1;
}

const SceneObject *Scene::findObject(int id) const {
    const int i = indexOf(id);
    return i >= 0 ? &objects.at(i) : nullptr;
}

SceneObject *Scene::findObject(int id) {
    const int i = indexOf(id);
    return i >= 0 ? &objects[i] : nullptr;
}

bool Scene::hasObjectNamed(const QString &name) const {
    for (const SceneObject &o : objects)
        if (o.name == name) return true;
    return false;
}

QString Scene::uniqueObjectName(const QString &base) const {
    QString stem;
    for (const QChar c : base) {
        const ushort u = c.unicode();
        const bool ok = (u >= 'a' && u <= 'z') || (u >= 'A' && u <= 'Z') ||
                        (u >= '0' && u <= '9') || c == QLatin1Char('_');
        stem += ok ? c : QLatin1Char('_');
    }
    if (stem.isEmpty()) stem = QStringLiteral("object");
    const ushort first = stem.at(0).unicode();
    if (!((first >= 'a' && first <= 'z') || (first >= 'A' && first <= 'Z') ||
          first == '_'))
        stem.prepend(QStringLiteral("object_"));
    if (stem.size() > 28) stem.truncate(28);
    for (int n = 1;; ++n) {
        const QString candidate = QStringLiteral("%1_%2").arg(stem).arg(n);
        if (!hasObjectNamed(candidate)) return candidate;
    }
}

SceneObject *Scene::addObject(const QString &name, const QString &sprite, double x, double y) {
    if (!isValidObjectName(name) || hasObjectNamed(name)) return nullptr;
    SceneObject o;
    o.id = nextId > 0 ? nextId : 1;
    for (const SceneObject &existing : objects) o.id = qMax(o.id, existing.id + 1);
    nextId = o.id + 1;
    o.name = name;
    o.sprite = sprite;
    o.x = qBound(0.0, x, double(kScreenWidth - 1));
    o.y = qBound(0.0, y, double(kScreenHeight - 1));
    o.drawSprite = true;
    objects.append(o);
    return &objects.last();
}

bool Scene::removeObject(int id) {
    const int i = indexOf(id);
    if (i < 0) return false;
    objects.removeAt(i);
    return true;
}

bool Scene::moveObject(int id, double x, double y) {
    SceneObject *o = findObject(id);
    if (!o) return false;
    o->x = qBound(0.0, x, double(kScreenWidth - 1));
    o->y = qBound(0.0, y, double(kScreenHeight - 1));
    return true;
}

bool Scene::attachScript(int objectId, const QString &scriptId) {
    SceneObject *o = findObject(objectId);
    if (!o || !isValidScriptRef(scriptId)) return false;
    if (o->scripts.contains(scriptId)) return false;
    o->scripts.append(scriptId);
    return true;
}

bool Scene::detachScript(int objectId, const QString &scriptId) {
    SceneObject *o = findObject(objectId);
    if (!o) return false;
    return o->scripts.removeAll(scriptId) > 0;
}

// ----------------------------------------------------------------- scene files

QString sceneFilePath(const Project &project) {
    return project.resolveInside(QStringLiteral("objects.json"));
}

QString customScriptDir(const Project &project) {
    return project.resolveInside(QStringLiteral("scripts"));
}

QString customScriptFilePath(const Project &project, const QString &id) {
    QString reason;
    if (!isValidScriptId(id, &reason)) return QString();
    return project.resolveInside(QStringLiteral("scripts/%1.es").arg(id));
}

bool sceneExists(const Project &project) {
    const QString path = sceneFilePath(project);
    return !path.isEmpty() && QFileInfo::exists(path);
}

namespace {

bool writeTextFile(const QString &path, const QString &text, QString *error) {
    auto fail = [&](const QString &message) {
        if (error) *error = message;
        return false;
    };
    if (path.isEmpty()) return fail(QStringLiteral("The file path points outside the project."));
    if (!QDir().mkpath(QFileInfo(path).absolutePath()))
        return fail(QStringLiteral("Cannot create the folder %1.")
                        .arg(QDir::toNativeSeparators(QFileInfo(path).absolutePath())));
    QSaveFile f(path);
    const QByteArray bytes = text.toUtf8();
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return fail(QStringLiteral("Cannot write %1: %2")
                        .arg(QDir::toNativeSeparators(path), f.errorString()));
    if (f.write(bytes) != bytes.size()) {
        f.cancelWriting();
        return fail(QStringLiteral("Writing %1 was interrupted.").arg(QDir::toNativeSeparators(path)));
    }
    if (!f.commit())
        return fail(QStringLiteral("Cannot finish writing %1: %2")
                        .arg(QDir::toNativeSeparators(path), f.errorString()));
    return true;
}

} // namespace

QString sceneJsonText(const Scene &scene) {
    QJsonObject root;
    root.insert(QStringLiteral("format"), QString::fromLatin1(Scene::kFormat));
    root.insert(QStringLiteral("format_version"), Scene::kFormatVersion);
    root.insert(QStringLiteral("next_id"), scene.nextId);

    QJsonArray objects;
    for (const SceneObject &o : scene.objects) {
        QJsonObject jo;
        jo.insert(QStringLiteral("id"), o.id);
        jo.insert(QStringLiteral("name"), o.name);
        jo.insert(QStringLiteral("sprite"), o.sprite);
        jo.insert(QStringLiteral("x"), o.x);
        jo.insert(QStringLiteral("y"), o.y);
        jo.insert(QStringLiteral("draw_sprite"), o.drawSprite);
        QJsonArray scripts;
        for (const QString &s : o.scripts) scripts.append(s);
        jo.insert(QStringLiteral("scripts"), scripts);
        objects.append(jo);
    }
    root.insert(QStringLiteral("objects"), objects);
    return QString::fromUtf8(QJsonDocument(root).toJson(QJsonDocument::Indented));
}

bool parseSceneJson(const QString &text, Scene *scene, QString *error) {
    auto fail = [&](const QString &message) {
        if (error) *error = message;
        return false;
    };
    if (!scene) return fail(QStringLiteral("No scene to load into."));

    QJsonParseError perr{};
    const QJsonDocument doc = QJsonDocument::fromJson(text.toUtf8(), &perr);
    if (perr.error != QJsonParseError::NoError || !doc.isObject())
        return fail(QStringLiteral("objects.json is not valid JSON."));
    const QJsonObject root = doc.object();
    if (root.value(QStringLiteral("format")).toString() != QString::fromLatin1(Scene::kFormat))
        return fail(QStringLiteral("objects.json has an unknown format."));
    if (root.value(QStringLiteral("format_version")).toInt() != Scene::kFormatVersion)
        return fail(QStringLiteral("objects.json has an unsupported format_version (this BravoGE "
                                   "reads version %1).").arg(Scene::kFormatVersion));
    if (!root.value(QStringLiteral("objects")).isArray())
        return fail(QStringLiteral("objects.json has no \"objects\" list."));

    Scene out;
    out.objects.clear();
    int maxId = 0;
    const QJsonArray objects = root.value(QStringLiteral("objects")).toArray();
    for (const QJsonValue &v : objects) {
        if (!v.isObject())
            return fail(QStringLiteral("objects.json has an object entry that is not a JSON object."));
        const QJsonObject jo = v.toObject();
        SceneObject o;
        const QJsonValue idv = jo.value(QStringLiteral("id"));
        if (!idv.isDouble() || idv.toDouble() != std::floor(idv.toDouble()) ||
            idv.toDouble() < 1 || idv.toDouble() > 100000)
            return fail(QStringLiteral("objects.json has an object with an invalid id."));
        o.id = idv.toInt();
        if (out.findObject(o.id))
            return fail(QStringLiteral("objects.json uses id %1 twice.").arg(o.id));
        o.name = jo.value(QStringLiteral("name")).toString();
        QString reason;
        if (!isValidObjectName(o.name, &reason))
            return fail(QStringLiteral("objects.json: %1").arg(reason));
        if (out.hasObjectNamed(o.name))
            return fail(QStringLiteral("objects.json uses the object name \"%1\" twice.").arg(o.name));
        if (!jo.value(QStringLiteral("sprite")).isString())
            return fail(QStringLiteral("objects.json: object \"%1\" has no sprite name.").arg(o.name));
        o.sprite = jo.value(QStringLiteral("sprite")).toString();
        const QJsonValue xv = jo.value(QStringLiteral("x"));
        const QJsonValue yv = jo.value(QStringLiteral("y"));
        if (!xv.isDouble() || !yv.isDouble())
            return fail(QStringLiteral("objects.json: object \"%1\" needs numeric x and y.").arg(o.name));
        o.x = qBound(0.0, xv.toDouble(), double(Scene::kScreenWidth - 1));
        o.y = qBound(0.0, yv.toDouble(), double(Scene::kScreenHeight - 1));
        o.drawSprite = jo.value(QStringLiteral("draw_sprite")).toBool(true);
        const QJsonValue sv = jo.value(QStringLiteral("scripts"));
        if (!sv.isUndefined()) {
            if (!sv.isArray())
                return fail(QStringLiteral("objects.json: object \"%1\" has an invalid scripts list.")
                                .arg(o.name));
            for (const QJsonValue &s : sv.toArray()) {
                const QString sid = s.toString();
                if (!isValidScriptRef(sid))
                    return fail(QStringLiteral("objects.json: object \"%1\": \"%2\" is not a valid "
                                               "script id.").arg(o.name, sid));
                if (o.scripts.contains(sid))
                    return fail(QStringLiteral("objects.json: object \"%1\" lists script \"%2\" twice.")
                                    .arg(o.name, sid));
                o.scripts.append(sid);
            }
        }
        maxId = qMax(maxId, o.id);
        out.objects.append(o);
    }
    const int listedNext = root.value(QStringLiteral("next_id")).toInt(0);
    out.nextId = qMax(maxId + 1, listedNext);
    if (scene) *scene = out;
    return true;
}

bool loadScene(const Project &project, Scene *scene, QString *error) {
    auto fail = [&](const QString &message) {
        if (error) *error = message;
        return false;
    };
    const QString path = sceneFilePath(project);
    if (path.isEmpty()) return fail(QStringLiteral("The scene path points outside the project folder."));
    if (!QFileInfo::exists(path)) {
        if (scene) *scene = Scene();
        return false;
    }
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return fail(QStringLiteral("Cannot read objects.json: %1").arg(f.errorString()));
    const QString text = QString::fromUtf8(f.readAll());
    return parseSceneJson(text, scene, error);
}

bool saveScene(const Project &project, const Scene &scene, QString *error) {
    const QString path = sceneFilePath(project);
    if (path.isEmpty()) {
        if (error) *error = QStringLiteral("The scene path points outside the project folder.");
        return false;
    }
    return writeTextFile(path, sceneJsonText(scene), error);
}

bool loadCustomScripts(const Project &project, QVector<CustomScript> *scripts, QString *error) {
    if (scripts) scripts->clear();
    if (!project.isOpen()) return true;
    const QString dir = customScriptDir(project);
    if (dir.isEmpty()) return true;
    QDir d(dir);
    if (!d.exists()) return true;

    QStringList problems;
    const QFileInfoList files = d.entryInfoList({QStringLiteral("*.es")}, QDir::Files, QDir::Name);
    for (const QFileInfo &fi : files) {
        const QString id = fi.fileName().chopped(3); // remove ".es"
        QString reason;
        if (!isValidScriptId(id, &reason)) continue; // not a script this editor manages
        QFile f(fi.absoluteFilePath());
        if (!f.open(QIODevice::ReadOnly)) {
            problems << QStringLiteral("scripts/%1.es could not be read: %2").arg(id, f.errorString());
            continue;
        }
        CustomScript cs;
        cs.id = id;
        cs.text = QString::fromUtf8(f.readAll());
        if (scripts) scripts->append(cs);
    }
    if (!problems.isEmpty() && error) *error = problems.join(QStringLiteral("; "));
    return true;
}

bool saveCustomScripts(const Project &project, const QVector<CustomScript> &scripts,
                       QString *error) {
    auto fail = [&](const QString &message) {
        if (error) *error = message;
        return false;
    };
    if (!project.isOpen()) return fail(QStringLiteral("There is no open project."));
    const QString dir = customScriptDir(project);
    if (dir.isEmpty()) return fail(QStringLiteral("The scripts folder points outside the project."));

    QSet<QString> keep;
    if (!scripts.isEmpty()) {
        if (!QDir().mkpath(dir))
            return fail(QStringLiteral("Cannot create the folder %1.").arg(QDir::toNativeSeparators(dir)));
    }
    for (const CustomScript &cs : scripts) {
        QString reason;
        if (!isValidScriptId(cs.id, &reason)) return fail(reason);
        const QString path = customScriptFilePath(project, cs.id);
        if (path.isEmpty()) return fail(QStringLiteral("Script \"%1\" has an invalid path.").arg(cs.id));
        if (!writeTextFile(path, cs.text, error)) return false;
        keep.insert(cs.id);
    }

    // Remove every scripts/*.es that is not part of the project, so deleting a
    // custom script really deletes its file on save and no stray script lingers.
    QDir d(dir);
    if (d.exists()) {
        const QFileInfoList files = d.entryInfoList({QStringLiteral("*.es")}, QDir::Files, QDir::Name);
        for (const QFileInfo &fi : files) {
            const QString id = fi.fileName().chopped(3);
            if (keep.contains(id)) continue;
            if (!QFile::remove(fi.absoluteFilePath()))
                return fail(QStringLiteral("Cannot remove scripts/%1.es.").arg(id));
        }
        if (keep.isEmpty())
            QDir().rmdir(dir); // only removes the folder when it is empty
    }
    return true;
}

// ----------------------------------------------------------- code generation

namespace {

struct Seg {
    bool ident = false;
    QString text;
};

bool isIdentStart(QChar c) {
    const ushort u = c.unicode();
    return (u >= 'a' && u <= 'z') || (u >= 'A' && u <= 'Z') || c == QLatin1Char('_');
}

bool isIdentPart(QChar c) {
    const ushort u = c.unicode();
    return isIdentStart(c) || (u >= '0' && u <= '9');
}

// Mirrors the Bravo lexer closely enough to tell code from comments and
// strings: comments run from '#' to the end of the line, strings are "..." with
// backslash escapes and end at the closing quote or the end of the line.
QVector<Seg> splitSegments(const QString &src) {
    QVector<Seg> segs;
    auto addText = [&segs](const QString &t) {
        if (t.isEmpty()) return;
        if (!segs.isEmpty() && !segs.last().ident) segs.last().text += t;
        else segs.append({false, t});
    };
    int i = 0;
    const int n = src.size();
    while (i < n) {
        const QChar c = src.at(i);
        if (c == QLatin1Char('#')) {
            const int s = i;
            while (i < n && src.at(i) != QLatin1Char('\n')) ++i;
            addText(src.mid(s, i - s));
            continue;
        }
        if (c == QLatin1Char('"')) {
            const int s = i;
            ++i;
            while (i < n) {
                const QChar d = src.at(i);
                if (d == QLatin1Char('"')) {
                    ++i;
                    break;
                }
                if (d == QLatin1Char('\n')) break;
                if (d == QLatin1Char('\\') && i + 1 < n) {
                    i += 2;
                    continue;
                }
                ++i;
            }
            addText(src.mid(s, i - s));
            continue;
        }
        if (isIdentStart(c)) {
            const int s = i;
            while (i < n && isIdentPart(src.at(i))) ++i;
            segs.append({true, src.mid(s, i - s)});
            continue;
        }
        addText(QString(c));
        ++i;
    }
    return segs;
}

// Next segment that is not whitespace only: -1 when the next visible character
// is part of a text segment (an operator, a bracket, a comment...).
int nextIdentIndex(const QVector<Seg> &segs, int idx) {
    for (int k = idx + 1; k < segs.size(); ++k) {
        const Seg &s = segs.at(k);
        if (s.ident) return k;
        bool onlySpace = true;
        for (const QChar ch : s.text) {
            if (!ch.isSpace()) {
                onlySpace = false;
                break;
            }
        }
        if (!onlySpace) return -1;
    }
    return -1;
}

bool nextIsOpenParen(const QVector<Seg> &segs, int idx) {
    for (int k = idx + 1; k < segs.size(); ++k) {
        const Seg &s = segs.at(k);
        if (s.ident) return false;
        for (const QChar ch : s.text) {
            if (ch.isSpace()) continue;
            return ch == QLatin1Char('(');
        }
    }
    return false;
}

struct RewrittenScript {
    QString text;
    QStringList definedFunctions;
};

RewrittenScript rewriteCore(const QString &source, const QString &scriptPrefix,
                            const QString &objectPrefix) {
    QSet<QString> keywords;
    for (const QString &k : easyScriptKeywords()) keywords.insert(k);
    QSet<QString> builtins;
    for (const QString &b : easyScriptBuiltins()) builtins.insert(b);

    const QVector<Seg> segs = splitSegments(source);

    // Pass 1: functions this script defines (in source order).
    QSet<QString> defined;
    QStringList definedOrder;
    for (int i = 0; i < segs.size(); ++i) {
        if (!segs.at(i).ident || segs.at(i).text != QLatin1String("function")) continue;
        const int nameIdx = nextIdentIndex(segs, i);
        if (nameIdx < 0) continue;
        const QString &name = segs.at(nameIdx).text;
        if (!defined.contains(name)) {
            defined.insert(name);
            definedOrder << name;
        }
    }

    // Pass 2: prefix every identifier. Keywords stay; built-ins called as
    // functions stay; the object properties x, y and sprite map to the object.
    QString out;
    out.reserve(source.size() + 64);
    for (int i = 0; i < segs.size(); ++i) {
        const Seg &s = segs.at(i);
        if (!s.ident) {
            out += s.text;
            continue;
        }
        const QString &w = s.text;
        const bool call = nextIsOpenParen(segs, i);
        if (keywords.contains(w)) {
            out += w;
        } else if (builtins.contains(w) && call) {
            out += w;
        } else if (!call && !defined.contains(w) &&
                   (w == QLatin1String("x") || w == QLatin1String("y") ||
                    w == QLatin1String("sprite"))) {
            out += objectPrefix + w;
        } else {
            out += scriptPrefix + w;
        }
    }

    RewrittenScript r;
    r.text = out;
    r.definedFunctions = definedOrder;
    return r;
}

QString numberText(double v) {
    const double rounded = std::floor(v + 0.5);
    if (std::fabs(v - rounded) < 1e-9) return QString::number(static_cast<qlonglong>(rounded));
    return QString::number(v, 'f', 2);
}

// Text inside a double-quoted EasyScript string literal.
QString stringLiteralText(const QString &text) {
    QString out;
    out.reserve(text.size());
    for (const QChar c : text) {
        if (c == QLatin1Char('\\') || c == QLatin1Char('"')) out += QLatin1Char('\\');
        out += c;
    }
    return out;
}

} // namespace

QString rewriteScriptForInstance(const QString &source, const QString &scriptPrefix,
                                 const QString &objectPrefix) {
    return rewriteCore(source, scriptPrefix, objectPrefix).text;
}

QString generateMainScript(const Scene &scene, const QVector<CustomScript> &custom) {
    return generateMainScript(scene, custom, Extras());
}

QString generateMainScript(const Scene &scene, const QVector<CustomScript> &custom,
                           const Extras &extras) {
    struct Instance {
        QString scriptPrefix;
        QStringList hooks;
    };
    QVector<Instance> instances;
    QString body;

    for (const SceneObject &obj : scene.objects) {
        const QString op = QStringLiteral("o%1_").arg(obj.id);
        body += QStringLiteral("# --- object %1: %2 (scripts: %3)\n")
                    .arg(obj.id)
                    .arg(obj.name, obj.scripts.isEmpty() ? QStringLiteral("none")
                                                         : obj.scripts.join(QStringLiteral(", ")));
        body += QStringLiteral("let %1x = %2\n").arg(op, numberText(obj.x));
        body += QStringLiteral("let %1y = %2\n").arg(op, numberText(obj.y));
        body += QStringLiteral("let %1sprite = \"%2\"\n").arg(op, stringLiteralText(obj.sprite));
        body += QStringLiteral("let %1draw = %2\n").arg(op, obj.drawSprite ? QStringLiteral("true")
                                                                           : QStringLiteral("false"));
        QSet<QString> seen;
        for (const QString &sid : obj.scripts) {
            if (seen.contains(sid)) continue;
            seen.insert(sid);

            QString source;
            bool found = false;
            if (const ScriptPreset *preset = findPreset(sid)) {
                source = preset->source;
                found = true;
            } else {
                for (const CustomScript &c : custom) {
                    if (c.id == sid) {
                        source = c.text;
                        found = true;
                        break;
                    }
                }
            }
            if (!found) {
                body += QStringLiteral(
                            "# missing script \"%1\" (not a preset and scripts/%1.es does not "
                            "exist) - skipped\n").arg(sid);
                continue;
            }

            const QString sp = op + sid + QLatin1Char('_');
            const RewrittenScript rw = rewriteCore(source, sp, op);
            body += QStringLiteral("# --- script %1 on %2\n").arg(sid, obj.name);
            body += rw.text;
            if (!body.endsWith(QLatin1Char('\n'))) body += QLatin1Char('\n');
            body += QLatin1Char('\n');
            instances.append({sp, rw.definedFunctions});
        }
        body += QLatin1Char('\n');
    }

    QString extrasTop = extrasTopLevelDeclarations(extras, scene);
    // UI bars read a variable; if no script declares it, declare it as 0 so
    // the generated program still runs.
    for (const QString &var : uiValueVariables(extras)) {
        const QRegularExpression re(QStringLiteral("(^|\\n)\\s*let\\s+") +
                                    QRegularExpression::escape(var) + QStringLiteral("\\b"));
        if (!re.match(body).hasMatch() && !re.match(extrasTop).hasMatch())
            extrasTop.prepend(QStringLiteral("let %1 = 0\n").arg(var));
    }

    QString out;
    out += QStringLiteral(
        "# Generated by BravoGE from the scene (objects.json + scripts/*.es).\n"
        "# Do not edit by hand: change the objects or the scripts in BravoGE and save;\n"
        "# BravoGE rewrites src/main.es from them.\n\n");
    out += body;
    out += extrasTop;
    out += QLatin1Char('\n');

    QString initCalls;
    QString updateCalls;
    QString drawCalls;
    for (const Instance &in : instances) {
        if (in.hooks.contains(QStringLiteral("start")))
            initCalls += QStringLiteral("    %1start()\n").arg(in.scriptPrefix);
        if (in.hooks.contains(QStringLiteral("update")))
            updateCalls += QStringLiteral("    %1update(dt)\n").arg(in.scriptPrefix);
        if (in.hooks.contains(QStringLiteral("draw")))
            drawCalls += QStringLiteral("    %1draw()\n").arg(in.scriptPrefix);
    }

    out += QStringLiteral("function init() {\n") + initCalls + QStringLiteral("}\n\n");
    out += QStringLiteral("function update(dt) {\n");
    out += extrasUpdateBody(extras, scene);
    out += updateCalls;
    out += QStringLiteral("}\n\n");
    out += QStringLiteral("function draw() {\n");
    out += extrasDrawStart(extras, scene);
    for (const SceneObject &obj : scene.objects) {
        const QString op = QStringLiteral("o%1_").arg(obj.id);
        out += QStringLiteral(
                   "    if %1draw {\n"
                   "        if %1sprite != \"\" {\n"
                   "            sprite(%1sprite, %1x, %1y)\n"
                   "        }\n"
                   "    }\n")
                   .arg(op);
    }
    out += drawCalls;
    out += extrasDrawOverlay(extras);
    out += QStringLiteral("}\n");
    return out;
}

} // namespace bravoge
