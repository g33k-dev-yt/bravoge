#include <QDir>
#include <QFile>
#include <QProcess>
#include <QRegularExpression>
#include <QTemporaryDir>
#include <QtTest>

#include "bravoge/project/easyscript_lint.h"
#include "bravoge/project/project.h"
#include "bravoge/project/recovery.h"
#include "bravoge/project/scene.h"

using namespace bravoge;

namespace {

bool writeFile(const QString &path, const QByteArray &bytes) {
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) return false;
    return f.write(bytes) == bytes.size();
}

QStringList lintMessages(const QString &source) {
    QStringList out;
    for (const Diagnostic &d : lintEasyScript(source)) out << d.message;
    return out;
}

const CustomScript *findCustom(const QVector<CustomScript> &list, const QString &id) {
    for (const CustomScript &c : list)
        if (c.id == id) return &c;
    return nullptr;
}

} // namespace

class TestScene : public QObject {
    Q_OBJECT

private slots:
    void presetsAreValidEasyScript();
    void scriptIdsAndObjectNames();
    void customTemplateIsClean();
    void sceneEditingKeepsInvariants();
    void sceneJsonRoundTripAndErrors_data();
    void sceneJsonRoundTripAndErrors();
    void sceneFilesRoundTrip();
    void customScriptFilesAndOrphans();
    void rewritePrefixesIdentifiersOnly();
    void generatedScriptForScene();
    void generatedEmptyScene();
    void generatedScriptSkipsMissingScript();
    void recoveryKeepsSceneAndScripts();
    void realBravoRunsGeneratedScript();
};

void TestScene::presetsAreValidEasyScript() {
    const QVector<ScriptPreset> &presets = scriptPresets();
    QVERIFY(presets.size() >= 5);
    QSet<QString> seen;
    for (const ScriptPreset &p : presets) {
        QVERIFY2(!seen.contains(p.id), qPrintable(p.id));
        seen.insert(p.id);
        // Built-in names are valid references, but not valid names for custom files.
        QVERIFY2(isValidScriptRef(p.id), qPrintable(p.id));
        QVERIFY2(!isValidScriptId(p.id), qPrintable(p.id));
        QVERIFY2(isPresetScript(p.id), qPrintable(p.id));
        QVERIFY(findPreset(p.id) != nullptr);
        QVERIFY2(findPreset(p.id)->source == p.source, qPrintable(p.id));
        QVERIFY(!p.title.isEmpty());
        QVERIFY(!p.summary.isEmpty());
        QVERIFY2(p.source.contains(QStringLiteral("function update(dt)")), qPrintable(p.id));

        const QStringList msgs = lintMessages(p.source);
        QVERIFY2(msgs.isEmpty(), qPrintable(p.id + QStringLiteral(": ") + msgs.join(QStringLiteral("; "))));
    }
    QVERIFY(seen.contains(QStringLiteral("player")));
    QVERIFY(seen.contains(QStringLiteral("enemy")));
    QVERIFY(seen.contains(QStringLiteral("coin")));
    QVERIFY(seen.contains(QStringLiteral("platform")));
    QVERIFY(seen.contains(QStringLiteral("bouncer")));
    QVERIFY(!isPresetScript(QStringLiteral("mover")));
    QVERIFY(findPreset(QStringLiteral("mover")) == nullptr);
}

void TestScene::scriptIdsAndObjectNames() {
    QString reason;
    QVERIFY(isValidScriptId(QStringLiteral("mover")));
    QVERIFY(isValidScriptId(QStringLiteral("a")));
    QVERIFY(isValidScriptId(QStringLiteral("slide_2")));
    QVERIFY(isValidScriptId(QString(24, QLatin1Char('a'))));

    QVERIFY(!isValidScriptId(QString(25, QLatin1Char('a')), &reason));
    QVERIFY(!reason.isEmpty());
    reason.clear();
    QVERIFY(!isValidScriptId(QStringLiteral("player"), &reason));
    QVERIFY2(reason.contains(QStringLiteral("preset")), qPrintable(reason));
    QVERIFY(!isValidScriptId(QStringLiteral("Player")));
    QVERIFY(!isValidScriptId(QStringLiteral("2fast")));
    QVERIFY(!isValidScriptId(QStringLiteral("_hidden")));
    QVERIFY(!isValidScriptId(QStringLiteral("my-script")));
    QVERIFY(!isValidScriptId(QStringLiteral("")));
    QVERIFY(!isValidScriptId(QStringLiteral("mo ver")));

    QVERIFY(isValidScriptRef(QStringLiteral("player")));
    QVERIFY(isValidScriptRef(QStringLiteral("mover")));
    QVERIFY(!isValidScriptRef(QStringLiteral("Player")));
    QVERIFY(!isValidScriptRef(QStringLiteral("player ")));
    QVERIFY(!isValidScriptRef(QStringLiteral("")));

    QVERIFY(isValidObjectName(QStringLiteral("Player_1")));
    QVERIFY(isValidObjectName(QStringLiteral("_x")));
    QVERIFY(isValidObjectName(QString(32, QLatin1Char('a'))));
    QVERIFY(!isValidObjectName(QString(33, QLatin1Char('a'))));
    QVERIFY(!isValidObjectName(QStringLiteral("1player")));
    QVERIFY(!isValidObjectName(QStringLiteral("my player")));
    QVERIFY(!isValidObjectName(QStringLiteral("")));
}

void TestScene::customTemplateIsClean() {
    const QString text = customScriptTemplate(QStringLiteral("slide"));
    QVERIFY(text.contains(QStringLiteral("scripts/slide.es")));
    const QStringList msgs = lintMessages(text);
    QVERIFY2(msgs.isEmpty(), qPrintable(msgs.join(QStringLiteral("; "))));
    // The template is written for a human, but still valid ASCII EasyScript.
    for (const QChar c : text) QVERIFY(c.unicode() < 128);
}

void TestScene::sceneEditingKeepsInvariants() {
    Scene scene;
    QVERIFY(scene.isEmpty());
    QCOMPARE(scene.nextId, 1);

    SceneObject *a = scene.addObject(QStringLiteral("hero"), QStringLiteral("gem"), 10, 20);
    QVERIFY(a != nullptr);
    QCOMPARE(a->id, 1);
    QCOMPARE(scene.nextId, 2);
    a = nullptr;

    // Duplicate and invalid names are refused.
    QVERIFY(scene.addObject(QStringLiteral("hero"), QStringLiteral("gem"), 0, 0) == nullptr);
    QVERIFY(scene.addObject(QStringLiteral("bad name"), QStringLiteral("gem"), 0, 0) == nullptr);
    QVERIFY(scene.addObject(QStringLiteral("1up"), QStringLiteral("gem"), 0, 0) == nullptr);

    SceneObject *b = scene.addObject(QStringLiteral("gem_2"), QString(), 500, -40);
    QVERIFY(b != nullptr);
    QCOMPARE(b->id, 2);
    QCOMPARE(b->x, double(Scene::kScreenWidth - 1));
    QCOMPARE(b->y, 0.0);
    b = nullptr;

    QCOMPARE(scene.uniqueObjectName(QStringLiteral("hero")), QStringLiteral("hero_1"));
    QCOMPARE(scene.uniqueObjectName(QStringLiteral("block")), QStringLiteral("block_1"));
    QCOMPARE(scene.uniqueObjectName(QStringLiteral("9lives")), QStringLiteral("object_9lives_1"));
    QVERIFY(scene.hasObjectNamed(QStringLiteral("hero")));
    QVERIFY(!scene.hasObjectNamed(QStringLiteral("Hero")));

    // Attaching: presets and custom ids work, duplicates and junk do not.
    QVERIFY(scene.attachScript(1, QStringLiteral("player")));
    QVERIFY(scene.attachScript(1, QStringLiteral("mover")));
    QVERIFY(!scene.attachScript(1, QStringLiteral("mover")));
    QVERIFY(!scene.attachScript(1, QStringLiteral("Player")));
    QVERIFY(!scene.attachScript(1, QStringLiteral("")));
    QVERIFY(!scene.attachScript(99, QStringLiteral("player")));
    QCOMPARE(scene.findObject(1)->scripts, QStringList({QStringLiteral("player"), QStringLiteral("mover")}));

    QVERIFY(scene.detachScript(1, QStringLiteral("player")));
    QVERIFY(!scene.detachScript(1, QStringLiteral("player")));
    QVERIFY(!scene.detachScript(99, QStringLiteral("mover")));
    QCOMPARE(scene.findObject(1)->scripts, QStringList({QStringLiteral("mover")}));

    QVERIFY(scene.moveObject(1, 100, 50));
    QCOMPARE(scene.findObject(1)->x, 100.0);
    QCOMPARE(scene.findObject(1)->y, 50.0);
    QVERIFY(scene.moveObject(1, 999, 999));
    QCOMPARE(scene.findObject(1)->x, double(Scene::kScreenWidth - 1));
    QCOMPARE(scene.findObject(1)->y, double(Scene::kScreenHeight - 1));
    QVERIFY(!scene.moveObject(99, 0, 0));

    // Removing an object does not reuse its id for the next one.
    QVERIFY(scene.removeObject(1));
    QVERIFY(!scene.removeObject(1));
    QVERIFY(scene.findObject(1) == nullptr);
    QCOMPARE(scene.indexOf(2), 0);
    SceneObject *c = scene.addObject(QStringLiteral("hero"), QStringLiteral("gem"), 1, 2);
    QVERIFY(c != nullptr);
    QCOMPARE(c->id, 3);
    QCOMPARE(scene.nextId, 4);
}

void TestScene::sceneJsonRoundTripAndErrors_data() {
    QTest::addColumn<QString>("text");

    const QString good = sceneJsonText(Scene());
    QTest::newRow("not json") << QStringLiteral("{ objects: [] }");
    QTest::newRow("array root") << QStringLiteral("[]");
    QTest::newRow("wrong format") << QString(good).replace(QStringLiteral("bravoge-scene"), QStringLiteral("other"));
    QTest::newRow("wrong version")
        << QString(good).replace(QStringLiteral("\"format_version\": 1"), QStringLiteral("\"format_version\": 2"));
    QTest::newRow("no objects list")
        << QStringLiteral("{\"format\":\"bravoge-scene\",\"format_version\":1,\"next_id\":1}");

    const QString header = QStringLiteral("{\"format\":\"bravoge-scene\",\"format_version\":1,\"next_id\":5,"
                                          "\"objects\":[%1]}");
    QTest::newRow("not object entry") << header.arg(QStringLiteral("3"));
    QTest::newRow("id zero")
        << header.arg(QStringLiteral("{\"id\":0,\"name\":\"a\",\"sprite\":\"\",\"x\":0,\"y\":0}"));
    QTest::newRow("id fraction")
        << header.arg(QStringLiteral("{\"id\":1.5,\"name\":\"a\",\"sprite\":\"\",\"x\":0,\"y\":0}"));
    QTest::newRow("id string")
        << header.arg(QStringLiteral("{\"id\":\"1\",\"name\":\"a\",\"sprite\":\"\",\"x\":0,\"y\":0}"));
    QTest::newRow("duplicate id")
        << header.arg(QStringLiteral("{\"id\":1,\"name\":\"a\",\"sprite\":\"\",\"x\":0,\"y\":0},"
                                     "{\"id\":1,\"name\":\"b\",\"sprite\":\"\",\"x\":0,\"y\":0}"));
    QTest::newRow("duplicate name")
        << header.arg(QStringLiteral("{\"id\":1,\"name\":\"a\",\"sprite\":\"\",\"x\":0,\"y\":0},"
                                     "{\"id\":2,\"name\":\"a\",\"sprite\":\"\",\"x\":0,\"y\":0}"));
    QTest::newRow("bad name")
        << header.arg(QStringLiteral("{\"id\":1,\"name\":\"bad name\",\"sprite\":\"\",\"x\":0,\"y\":0}"));
    QTest::newRow("missing sprite")
        << header.arg(QStringLiteral("{\"id\":1,\"name\":\"a\",\"x\":0,\"y\":0}"));
    QTest::newRow("numeric sprite")
        << header.arg(QStringLiteral("{\"id\":1,\"name\":\"a\",\"sprite\":3,\"x\":0,\"y\":0}"));
    QTest::newRow("missing x")
        << header.arg(QStringLiteral("{\"id\":1,\"name\":\"a\",\"sprite\":\"\",\"y\":0}"));
    QTest::newRow("string y")
        << header.arg(QStringLiteral("{\"id\":1,\"name\":\"a\",\"sprite\":\"\",\"x\":0,\"y\":\"top\"}"));
    QTest::newRow("scripts not list")
        << header.arg(QStringLiteral("{\"id\":1,\"name\":\"a\",\"sprite\":\"\",\"x\":0,\"y\":0,\"scripts\":\"player\"}"));
    QTest::newRow("script bad id")
        << header.arg(QStringLiteral("{\"id\":1,\"name\":\"a\",\"sprite\":\"\",\"x\":0,\"y\":0,\"scripts\":[\"Player\"]}"));
    QTest::newRow("script twice")
        << header.arg(QStringLiteral("{\"id\":1,\"name\":\"a\",\"sprite\":\"\",\"x\":0,\"y\":0,"
                                     "\"scripts\":[\"player\",\"player\"]}"));
}

void TestScene::sceneJsonRoundTripAndErrors() {
    QFETCH(QString, text);
    Scene scene;
    scene.addObject(QStringLiteral("keep"), QStringLiteral("gem"), 5, 5);
    QString error;
    QVERIFY(!parseSceneJson(text, &scene, &error));
    QVERIFY(!error.isEmpty());
    // A failed parse leaves the scene untouched.
    QCOMPARE(scene.objects.size(), 1);
    QCOMPARE(scene.objects.first().name, QStringLiteral("keep"));

    Scene one;
    QVERIFY(one.addObject(QStringLiteral("hero"), QStringLiteral("gem"), 12.5, 30) != nullptr);
    QVERIFY(one.attachScript(1, QStringLiteral("player")));
    QVERIFY(one.attachScript(1, QStringLiteral("mover")));
    SceneObject *gem = one.addObject(QStringLiteral("coin_1"), QStringLiteral("coin"), 0, 0);
    QVERIFY(gem != nullptr);
    gem->drawSprite = false;
    QVERIFY(one.attachScript(2, QStringLiteral("coin")));
    one.nextId = 9;

    Scene back;
    QVERIFY2(parseSceneJson(sceneJsonText(one), &back, &error), qPrintable(error));
    QCOMPARE(back.nextId, 9);
    QCOMPARE(back.objects.size(), 2);
    QCOMPARE(back.objects.at(0).id, 1);
    QCOMPARE(back.objects.at(0).name, QStringLiteral("hero"));
    QCOMPARE(back.objects.at(0).sprite, QStringLiteral("gem"));
    QCOMPARE(back.objects.at(0).x, 12.5);
    QCOMPARE(back.objects.at(0).y, 30.0);
    QCOMPARE(back.objects.at(0).drawSprite, true);
    QCOMPARE(back.objects.at(0).scripts, QStringList({QStringLiteral("player"), QStringLiteral("mover")}));
    QCOMPARE(back.objects.at(1).drawSprite, false);
    QCOMPARE(back.objects.at(1).sprite, QStringLiteral("coin"));
    QCOMPARE(back.objects.at(1).scripts, QStringList({QStringLiteral("coin")}));

    // next_id in the file is never trusted below max(id) + 1.
    Scene low;
    QVERIFY(parseSceneJson(sceneJsonText(one).replace(QStringLiteral("\"next_id\": 9"),
                                                      QStringLiteral("\"next_id\": 1")),
                           &low, &error));
    QCOMPARE(low.nextId, 3);
}

void TestScene::sceneFilesRoundTrip() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const ProjectStore::Result r = ProjectStore::create(dir.filePath(QStringLiteral("game")),
                                                         QStringLiteral("Scene Test"));
    QVERIFY2(r.ok, qPrintable(r.error));
    const Project &project = r.project;

    QVERIFY(!sceneExists(project));
    Scene scene;
    scene.addObject(QStringLiteral("hero"), QStringLiteral("gem"), 8, 9);
    QString error;
    // Missing objects.json: false, empty scene, no error message.
    QVERIFY(!loadScene(project, &scene, &error));
    QVERIFY(error.isEmpty());
    QVERIFY(scene.isEmpty());

    QVERIFY(scene.addObject(QStringLiteral("hero"), QStringLiteral("gem"), 8, 9) != nullptr);
    QVERIFY2(scene.attachScript(1, QStringLiteral("player")), "preset must attach");
    QVERIFY2(saveScene(project, scene, &error), qPrintable(error));
    QVERIFY(sceneExists(project));
    QCOMPARE(sceneFilePath(project), project.resolveInside(QStringLiteral("objects.json")));

    Scene loaded;
    QVERIFY2(loadScene(project, &loaded, &error), qPrintable(error));
    QCOMPARE(loaded.objects.size(), 1);
    QCOMPARE(loaded.objects.first().name, QStringLiteral("hero"));
    QCOMPARE(loaded.objects.first().scripts, QStringList({QStringLiteral("player")}));
    QCOMPARE(loaded.nextId, 2);

    // A broken file is an error and keeps the previous scene.
    QVERIFY(writeFile(sceneFilePath(project), "{ broken"));
    QVERIFY(!loadScene(project, &loaded, &error));
    QVERIFY(error.contains(QStringLiteral("JSON")));
    QCOMPARE(loaded.objects.size(), 1);
}

void TestScene::customScriptFilesAndOrphans() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const ProjectStore::Result r = ProjectStore::create(dir.filePath(QStringLiteral("game")),
                                                         QStringLiteral("Scripts Test"));
    QVERIFY2(r.ok, qPrintable(r.error));
    const Project &project = r.project;

    QCOMPARE(customScriptFilePath(project, QStringLiteral("player")), QString());
    QCOMPARE(customScriptFilePath(project, QStringLiteral("Bad")), QString());
    QVERIFY(customScriptFilePath(project, QStringLiteral("mover"))
                .endsWith(QStringLiteral("/scripts/mover.es")));

    QVector<CustomScript> loaded;
    QString error;
    QVERIFY(loadCustomScripts(project, &loaded, &error));
    QVERIFY(loaded.isEmpty());
    QVERIFY(error.isEmpty());

    QVector<CustomScript> scripts;
    scripts.append({QStringLiteral("zeta"), QStringLiteral("let a = 1\n")});
    scripts.append({QStringLiteral("alpha"), customScriptTemplate(QStringLiteral("alpha"))});
    QVERIFY2(saveCustomScripts(project, scripts, &error), qPrintable(error));
    QVERIFY(QFileInfo::exists(project.resolveInside(QStringLiteral("scripts/zeta.es"))));
    QVERIFY(QFileInfo::exists(project.resolveInside(QStringLiteral("scripts/alpha.es"))));

    // Files the editor does not manage are ignored by load and untouched by save.
    const QString stray = project.resolveInside(QStringLiteral("scripts/player.es"));
    QVERIFY(writeFile(stray, "let stray = 1\n"));
    const QString notes = project.resolveInside(QStringLiteral("scripts/notes.txt"));
    QVERIFY(writeFile(notes, "hello\n"));

    QVERIFY2(loadCustomScripts(project, &loaded, &error), qPrintable(error));
    QCOMPARE(loaded.size(), 2);
    QCOMPARE(loaded.at(0).id, QStringLiteral("alpha"));
    QCOMPARE(loaded.at(1).id, QStringLiteral("zeta"));
    QCOMPARE(loaded.at(0).text, customScriptTemplate(QStringLiteral("alpha")));

    // Saving without "zeta" deletes its file. Any other .es in scripts/ that is
    // not a kept custom script goes too (it would otherwise linger unmanaged);
    // files that are not .es are never touched.
    scripts.removeAt(0/* zeta is first in the vector, alpha second */);
    QCOMPARE(scripts.size(), 1);
    QCOMPARE(scripts.first().id, QStringLiteral("alpha"));
    QVERIFY2(saveCustomScripts(project, scripts, &error), qPrintable(error));
    QVERIFY(!QFileInfo::exists(project.resolveInside(QStringLiteral("scripts/zeta.es"))));
    QVERIFY(QFileInfo::exists(project.resolveInside(QStringLiteral("scripts/alpha.es"))));
    QVERIFY(!QFileInfo::exists(stray));
    QVERIFY(QFileInfo::exists(notes));

    // Invalid custom ids are refused (presets cannot be files).
    QVector<CustomScript> bad;
    bad.append({QStringLiteral("player"), QStringLiteral("let a = 1\n")});
    QVERIFY(!saveCustomScripts(project, bad, &error));
    QVERIFY(!error.isEmpty());
    QVERIFY(QFileInfo::exists(project.resolveInside(QStringLiteral("scripts/alpha.es"))));

    // Removing every custom script removes the folder when nothing else is in it.
    QFile::remove(stray); // already gone with the save above
    QVERIFY(QFile::remove(notes));
    QVERIFY2(saveCustomScripts(project, {}, &error), qPrintable(error));
    QVERIFY(!QFileInfo::exists(project.resolveInside(QStringLiteral("scripts/alpha.es"))));
    QVERIFY(!QDir(project.resolveInside(QStringLiteral("scripts"))).exists());

    QCOMPARE(scriptKind(QStringLiteral("player"), {}), QStringLiteral("preset"));
    QCOMPARE(scriptKind(QStringLiteral("mover"), {}), QString());
    QCOMPARE(scriptKind(QStringLiteral("mover"), {{QStringLiteral("mover"), QString()}}),
             QStringLiteral("custom"));
}

void TestScene::rewritePrefixesIdentifiersOnly() {
    const QString src = QStringLiteral(
        "# mover moves x to the right; speed is a field. \"text\" stays.\n"
        "let speed = 10\n"
        "let target_x = 0\n"
        "function helper(v) {\n"
        "    return v + 1\n"
        "}\n"
        "function update(dt) {\n"
        "    x += helper(speed * dt)\n"
        "    y = y + 0\n"
        "    if sprite != \"\" {\n"
        "        sprite(sprite, x, y)\n"
        "    }\n"
        "    for step in [1, 2] {\n"
        "        target_x += step\n"
        "    }\n"
        "    log(\"x stays x\")\n"
        "}\n");
    const QString out = rewriteScriptForInstance(src, QStringLiteral("o4_mover_"), QStringLiteral("o4_"));

    // Comments and strings are untouched.
    QVERIFY(out.contains(QStringLiteral("# mover moves x to the right; speed is a field. \"text\" stays.\n")));
    QVERIFY(out.contains(QStringLiteral("log(\"x stays x\")")));
    // Fields and parameters are prefixed.
    QVERIFY(out.contains(QStringLiteral("let o4_mover_speed = 10\n")));
    QVERIFY(out.contains(QStringLiteral("let o4_mover_target_x = 0\n")));
    QVERIFY(out.contains(QStringLiteral("function o4_mover_helper(o4_mover_v) {\n")));
    QVERIFY(out.contains(QStringLiteral("    return o4_mover_v + 1\n")));
    QVERIFY(out.contains(QStringLiteral("function o4_mover_update(o4_mover_dt) {\n")));
    QVERIFY(out.contains(QStringLiteral("    o4_x += o4_mover_helper(o4_mover_speed * o4_mover_dt)\n")));
    QVERIFY(out.contains(QStringLiteral("    o4_mover_target_x += o4_mover_step\n")));
    // Object properties map to the object, the built-in keeps its name.
    QVERIFY(out.contains(QStringLiteral("    o4_y = o4_y + 0\n")));
    QVERIFY(out.contains(QStringLiteral("    if o4_sprite != \"\" {\n")));
    QVERIFY(out.contains(QStringLiteral("        sprite(o4_sprite, o4_x, o4_y)\n")));
    // No bare original names survive outside comments and strings.
    QString code = out;
    code.remove(QRegularExpression(QStringLiteral("#[^\n]*")));
    code.remove(QRegularExpression(QStringLiteral("\"[^\"]*\"")));
    code.remove(QStringLiteral("sprite(")); // the built-in call keeps its name
    QVERIFY(!code.contains(QRegularExpression(QStringLiteral("\\bspeed\\b"))));
    QVERIFY(!code.contains(QRegularExpression(QStringLiteral("\\btarget_x\\b"))));
    QVERIFY(!code.contains(QRegularExpression(QStringLiteral("\\bhelper\\b"))));
    QVERIFY(!code.contains(QRegularExpression(QStringLiteral("\\bx\\b"))));
    QVERIFY(!code.contains(QRegularExpression(QStringLiteral("\\by\\b"))));
    QVERIFY(!code.contains(QRegularExpression(QStringLiteral("\\bsprite\\b"))));

    // Keywords are never rewritten, even when they look like calls.
    const QString kw = rewriteScriptForInstance(
        QStringLiteral("let ok = not true\nif ok {\n    ok = false\n}\n"), QStringLiteral("o1_s_"),
        QStringLiteral("o1_"));
    QVERIFY(kw.contains(QStringLiteral("let o1_s_ok = not true\n")));
    QVERIFY(kw.contains(QStringLiteral("if o1_s_ok {\n")));
    QVERIFY(kw.contains(QStringLiteral("    o1_s_ok = false\n")));
}

void TestScene::generatedScriptForScene() {
    Scene scene;
    scene.addObject(QStringLiteral("hero"), QStringLiteral("gem"), 12, 30);
    QVERIFY(scene.attachScript(1, QStringLiteral("player")));
    QVERIFY(scene.attachScript(1, QStringLiteral("mover")));
    SceneObject *coin = scene.addObject(QStringLiteral("coin_1"), QStringLiteral("coin"), 40.5, 60);
    QVERIFY(coin != nullptr);
    QVERIFY(scene.attachScript(2, QStringLiteral("coin")));
    scene.addObject(QStringLiteral("plain"), QString(), 0, 0);

    QVector<CustomScript> custom;
    custom.append({QStringLiteral("mover"), QStringLiteral(
        "# Custom mover.\n"
        "let speed = 40\n"
        "function boost(n) {\n"
        "    return n * 2\n"
        "}\n"
        "function update(dt) {\n"
        "    x = x + boost(speed) * dt\n"
        "    if x > 150 {\n"
        "        x = 0\n"
        "    }\n"
        "}\n")});
    custom.append({QStringLiteral("unused"), QStringLiteral("let a = 1\n")});

    const QString code = generateMainScript(scene, custom);

    QVERIFY(code.startsWith(QStringLiteral("# Generated by BravoGE from the scene")));
    QVERIFY(code.contains(QStringLiteral("Do not edit by hand")));
    // Objects: properties and empty script list.
    QVERIFY(code.contains(QStringLiteral("let o1_x = 12\n")));
    QVERIFY(code.contains(QStringLiteral("let o1_y = 30\n")));
    QVERIFY(code.contains(QStringLiteral("let o1_sprite = \"gem\"\n")));
    QVERIFY(code.contains(QStringLiteral("let o1_draw = true\n")));
    QVERIFY(code.contains(QStringLiteral("let o2_x = 40.50\n")));
    QVERIFY(code.contains(QStringLiteral("let o3_sprite = \"\"\n")));
    QVERIFY(code.contains(QStringLiteral("object 3: plain (scripts: none)")));
    // Presets and custom scripts are rewritten per object.
    QVERIFY(code.contains(QStringLiteral("let o1_player_speed = 60\n")));
    QVERIFY(code.contains(QStringLiteral("let o1_mover_speed = 40\n")));
    QVERIFY(code.contains(QStringLiteral("o1_x = o1_x + o1_mover_boost(o1_mover_speed) * o1_mover_dt\n")));
    QVERIFY(code.contains(QStringLiteral("let o2_coin_base_y = 0\n")));
    QVERIFY(!code.contains(QStringLiteral("o1_unused")));
    // Hooks dispatch only what exists: no draw() in the presets or the custom script.
    QVERIFY(code.contains(QStringLiteral("function init() {\n    o2_coin_start()\n}\n")));
    QVERIFY(code.contains(QStringLiteral("    o1_player_update(dt)\n    o1_mover_update(dt)\n    o2_coin_update(dt)\n")));
    QVERIFY(code.contains(QStringLiteral("function draw() {\n    clear(0)\n")));
    QVERIFY(code.indexOf(QStringLiteral("o1_player_update(dt)")) <
            code.indexOf(QStringLiteral("o1_mover_update(dt)")));
    QVERIFY(code.indexOf(QStringLiteral("o1_mover_update(dt)")) <
            code.indexOf(QStringLiteral("o2_coin_update(dt)")));
    // Sprites are drawn before script draw() handlers (there are none here).
    QVERIFY(code.contains(QStringLiteral("            sprite(o1_sprite, o1_x, o1_y)\n")));

    // The output is plain ASCII EasyScript the linter accepts.
    for (const QChar c : code) QVERIFY(c.unicode() < 128);
    const QStringList msgs = lintMessages(code);
    QVERIFY2(msgs.isEmpty(), qPrintable(msgs.join(QStringLiteral("; "))));
}

void TestScene::generatedEmptyScene() {
    Scene scene;
    const QString code = generateMainScript(scene, {});
    QVERIFY(code.contains(QStringLiteral("function init() {\n}\n")));
    QVERIFY(code.contains(QStringLiteral("function update(dt) {\n}\n")));
    QVERIFY(code.contains(QStringLiteral("function draw() {\n    clear(0)\n}\n")));
    const QStringList msgs = lintMessages(code);
    QVERIFY2(msgs.isEmpty(), qPrintable(msgs.join(QStringLiteral("; "))));
}

void TestScene::generatedScriptSkipsMissingScript() {
    Scene scene;
    scene.addObject(QStringLiteral("hero"), QStringLiteral("gem"), 1, 2);
    QVERIFY(scene.attachScript(1, QStringLiteral("ghost")));
    const QString code = generateMainScript(scene, {});
    QVERIFY(code.contains(QStringLiteral("# missing script \"ghost\"")));
    QVERIFY(!code.contains(QStringLiteral("o1_ghost_")));
    const QStringList msgs = lintMessages(code);
    QVERIFY2(msgs.isEmpty(), qPrintable(msgs.join(QStringLiteral("; "))));
}

void TestScene::recoveryKeepsSceneAndScripts() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const ProjectStore::Result r = ProjectStore::create(dir.filePath(QStringLiteral("game")),
                                                         QStringLiteral("Scene Recovery"));
    QVERIFY2(r.ok, qPrintable(r.error));
    const Project &project = r.project;

    Scene saved;
    QVERIFY(saved.addObject(QStringLiteral("hero"), QStringLiteral("gem"), 10, 20) != nullptr);
    QVERIFY(saved.attachScript(1, QStringLiteral("player")));
    QString error;
    QVERIFY2(saveScene(project, saved, &error), qPrintable(error));
    QVERIFY2(saveCustomScripts(project, {{QStringLiteral("mover"), QStringLiteral("let speed = 10\n")}},
                               &error), qPrintable(error));

    // Unsaved scene edit, an edited script and a brand new script.
    Scene unsaved = saved;
    QVERIFY(unsaved.moveObject(1, 60, 70));
    const QString unsavedScene = sceneJsonText(unsaved);
    RecoveryState state;
    state.savedAt = QDateTime::currentDateTimeUtc();
    state.script = QStringLiteral("# generated\n");
    state.hasScene = true;
    state.sceneJson = unsavedScene;
    state.scripts = {{QStringLiteral("mover"), QStringLiteral("let speed = 99\n")},
                     {QStringLiteral("slide"), QStringLiteral("let a = 1\n")}};
    QVERIFY2(writeRecovery(project, state, &error), qPrintable(error));

    RecoveryState back;
    QVERIFY2(readRecovery(project, &back, &error), qPrintable(error));
    QVERIFY(back.hasScene);
    QCOMPARE(back.sceneJson, unsavedScene);
    QCOMPARE(back.scripts.size(), 2);
    QCOMPARE(back.scripts.at(0).id, QStringLiteral("mover"));
    QCOMPARE(back.scripts.at(0).text, QStringLiteral("let speed = 99\n"));
    QCOMPARE(back.scripts.at(1).id, QStringLiteral("slide"));

    QString summary;
    QVERIFY2(recoveryDiffersFromProject(project, back, &summary, &error), qPrintable(error));
    QVERIFY2(summary.contains(QStringLiteral("objects.json")), qPrintable(summary));
    QVERIFY2(summary.contains(QStringLiteral("scripts/mover")), qPrintable(summary));
    QVERIFY2(summary.contains(QStringLiteral("scripts/slide")), qPrintable(summary));

    // The files on disk still hold the saved version.
    Scene onDisk;
    QVERIFY(loadScene(project, &onDisk, &error));
    QCOMPARE(onDisk.objects.first().x, 10.0);
    QVector<CustomScript> scriptsOnDisk;
    QVERIFY(loadCustomScripts(project, &scriptsOnDisk, &error));
    QCOMPARE(scriptsOnDisk.size(), 1);
    QCOMPARE(scriptsOnDisk.first().text, QStringLiteral("let speed = 10\n"));

    // A copy that matches the disk exactly is not "newer".
    QString diskScript;
    QVERIFY(ProjectStore::readScript(project, &diskScript, &error));
    RecoveryState same;
    same.script = diskScript;
    same.hasScene = true;
    same.sceneJson = sceneJsonText(saved);
    same.scripts = scriptsOnDisk;
    summary.clear();
    QVERIFY2(!recoveryDiffersFromProject(project, same, &summary, &error), qPrintable(summary));

    // Missing scene/scripts in the copy are reported as missing on disk.
    RecoveryState emptied;
    emptied.hasScene = true;
    emptied.sceneJson = sceneJsonText(Scene());
    summary.clear();
    QVERIFY(recoveryDiffersFromProject(project, emptied, &summary, &error));
    QVERIFY2(summary.contains(QStringLiteral("scripts/mover")), qPrintable(summary));

    // A corrupt scene inside the recovery file is refused, not half-applied.
    QFile f(recoveryFilePath(project));
    QVERIFY(f.open(QIODevice::ReadOnly));
    QString text = QString::fromUtf8(f.readAll());
    f.close();
    text.replace(QStringLiteral("\\\"format\\\": \\\"bravoge-scene\\\""),
                 QStringLiteral("\\\"format\\\": \\\"broken\\\""));
    QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
    f.write(text.toUtf8());
    f.close();
    RecoveryState broken;
    QVERIFY(!readRecovery(project, &broken, &error));
    QVERIFY(error.contains(QStringLiteral("scene")));
}

void TestScene::realBravoRunsGeneratedScript() {
    // Opt-in end-to-end check against the real Bravo runtime (same rule as
    // test_export): it only runs when BRAVO_RUNTIME points at a bravo.exe that
    // understands --check/--shot. An unknown runtime is never started.
    const QString runtime = qEnvironmentVariable("BRAVO_RUNTIME").trimmed().isEmpty()
                                ? qEnvironmentVariable("BRAVO_EXE").trimmed()
                                : qEnvironmentVariable("BRAVO_RUNTIME").trimmed();
    if (runtime.isEmpty() || !QFileInfo::exists(runtime))
        QSKIP("Set BRAVO_RUNTIME to a Bravo 0.1.0+ runtime to run the generated scene in Bravo");

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    ProjectStore::Result r = ProjectStore::create(dir.filePath(QStringLiteral("scene_game")),
                                                   QStringLiteral("Scene Game"));
    QVERIFY2(r.ok, qPrintable(r.error));
    Project project = r.project;

    Scene scene;
    QVERIFY(scene.addObject(QStringLiteral("hero"), QStringLiteral("gem"), 20, 30) != nullptr);
    QVERIFY(scene.attachScript(1, QStringLiteral("player")));
    QVERIFY(scene.attachScript(1, QStringLiteral("mover")));
    // The starter project ships two sprites: "gem" and "hero".
    QVERIFY(scene.addObject(QStringLiteral("coin_1"), QStringLiteral("gem"), 80, 50) != nullptr);
    QVERIFY(scene.attachScript(2, QStringLiteral("coin")));
    QVERIFY(scene.addObject(QStringLiteral("runner"), QStringLiteral("hero"), 100, 90) != nullptr);
    QVERIFY(scene.attachScript(3, QStringLiteral("enemy")));

    QVector<CustomScript> custom;
    custom.append({QStringLiteral("mover"), QStringLiteral(
        "let speed = 24\n"
        "function helper(v) {\n"
        "    return v * 2\n"
        "}\n"
        "function update(dt) {\n"
        "    x = x + helper(speed) * dt\n"
        "    y = y + speed * dt\n"
        "    if x > 150 {\n"
        "        x = 20\n"
        "    }\n"
        "}\n")});

    QString error;
    QVERIFY2(saveScene(project, scene, &error), qPrintable(error));
    QVERIFY2(saveCustomScripts(project, custom, &error), qPrintable(error));
    const QString code = generateMainScript(scene, custom);
    const ProjectStore::Result saved = ProjectStore::saveScript(project, code);
    QVERIFY2(saved.ok, qPrintable(saved.error));

    struct RunResult {
        bool finished = false;
        int code = -1;
        QString err;
    };
    auto run = [&](const QStringList &args) {
        QProcess p;
        p.start(runtime, args);
        const bool finished = p.waitForFinished(30000);
        if (!finished) p.kill();
        RunResult res;
        res.finished = finished;
        res.code = p.exitCode();
        res.err = QString::fromUtf8(p.readAllStandardError()).trimmed();
        return res;
    };

    const RunResult check = run({QStringLiteral("--check"), project.rootPath});
    QVERIFY2(check.finished, "bravo --check did not finish");
    QVERIFY2(check.code == 0, qPrintable(QStringLiteral("bravo --check rejected the generated src/main.es: %1").arg(check.err)));

    const QString ppm = dir.filePath(QStringLiteral("scene.ppm"));
    const RunResult shot = run({QStringLiteral("--shot"), ppm, project.rootPath, QStringLiteral("--steps=40")});
    QVERIFY2(shot.finished, "bravo --shot did not finish");
    QVERIFY2(shot.code == 0, qPrintable(QStringLiteral("bravo --shot failed for the generated scene: %1").arg(shot.err)));
    QFile frameFile(ppm);
    QVERIFY(frameFile.open(QIODevice::ReadOnly));
    const QByteArray frame = frameFile.readAll();
    const QByteArray header("P6\n160 120\n255\n");
    QVERIFY(frame.startsWith(header));
    QCOMPARE(frame.size(), header.size() + 160 * 120 * 3);
    // Objects were drawn and moved: the frame is not one flat colour.
    const QByteArray pixels = frame.mid(header.size());
    int different = 0;
    const QByteArray first = pixels.left(3);
    for (int i = 0; i + 2 < pixels.size() && different < 10; i += 3)
        if (pixels.mid(i, 3) != first) ++different;
    QVERIFY2(different >= 10, "the generated scene rendered a flat frame");
}

QTEST_APPLESS_MAIN(TestScene)
#include "test_scene.moc"
