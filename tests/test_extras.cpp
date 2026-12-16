#include <QtTest>

#include <QDir>
#include <QFile>
#include <QProcess>
#include <QTemporaryDir>

#include "bravoge/project/easyscript_lint.h"
#include "bravoge/project/extras.h"
#include "bravoge/project/package.h"
#include "bravoge/project/project.h"
#include "bravoge/project/scene.h"

using namespace bravoge;

namespace {

bool hasError(const QVector<Diagnostic> &d) {
    for (const Diagnostic &x : d)
        if (x.severity == Diagnostic::Error) return true;
    return false;
}

Extras sampleExtras() {
    Extras e;
    Room *r1 = e.rooms.addRoom(QStringLiteral("Hall"));
    r1->bgColor = 2;
    r1->spawnX = 20;
    r1->spawnY = 30;
    const int id1 = r1->id;
    Room *r2 = e.rooms.addRoom(QStringLiteral("Garden"));
    r2->bgColor = 3;
    r2->spawnX = 120;
    r2->spawnY = 80;
    RoomExit exit;
    exit.targetRoomId = r2->id;
    exit.x = 140;
    exit.y = 48;
    exit.w = 16;
    exit.h = 24;
    e.rooms.findRoom(id1)->exits.append(exit);

    UiElement *label = e.ui.addElement(QStringLiteral("label"));
    label->text = QStringLiteral("SCORE");
    label->x = 4;
    label->y = 4;
    label->w = 1;
    label->h = 1;
    UiElement *panel = e.ui.addElement(QStringLiteral("panel"));
    panel->x = 2;
    panel->y = 2;
    panel->w = 40;
    panel->h = 10;
    panel->color = 1;
    UiElement *bar = e.ui.addElement(QStringLiteral("bar"));
    bar->x = 100;
    bar->y = 6;
    bar->w = 40;
    bar->h = 8;
    bar->variable = QStringLiteral("score");
    bar->maxValue = 10;

    Mesh3D *cube = e.world3d.addMesh(QStringLiteral("cube"));
    cube->x = 10;
    cube->y = -4;
    cube->z = 20;
    cube->size = 12;
    cube->color = 9;
    e.world3d.addMesh(QStringLiteral("pyramid"));
    e.world3d.addMesh(QStringLiteral("octa"));
    e.world3d.spin = true;
    e.world3d.distance = 180;
    return e;
}

} // namespace

class TestExtras : public QObject {
    Q_OBJECT

private slots:
    void roomsRoundTrip();
    void roomsRejectsBrokenJson();
    void uiRoundTrip();
    void world3dRoundTrip();
    void extrasFilesOnDisk();
    void codegenLintsClean();
    void codegenContainsExpectedCalls();
    void generatedProjectValidates();
    void realRuntimeDrawsExtras();
};

void TestExtras::roomsRoundTrip() {
    Extras src = sampleExtras();
    RoomsDoc parsed;
    QString error;
    QVERIFY2(parseRoomsJson(roomsJsonText(src.rooms), &parsed, &error), qPrintable(error));
    QCOMPARE(roomsJsonText(parsed), roomsJsonText(src.rooms));
    QCOMPARE(parsed.rooms.size(), 2);
    QCOMPARE(parsed.rooms.first().name, QStringLiteral("Hall"));
    QCOMPARE(parsed.rooms.first().exits.size(), 1);
    QCOMPARE(parsed.rooms.first().exits.first().targetRoomId, parsed.rooms.last().id);

    // Removing a room strips exits that pointed at it.
    QVERIFY(parsed.removeRoom(parsed.rooms.last().id));
    QCOMPARE(parsed.rooms.size(), 1);
    QCOMPARE(parsed.rooms.first().exits.size(), 0);

    // Limits: at most 64 rooms.
    RoomsDoc many;
    for (int i = 0; i < 64; ++i) QVERIFY(many.addRoom(QStringLiteral("Room %1").arg(i + 1)));
    QVERIFY(!many.addRoom(QStringLiteral("One too many")));
    // Duplicate names are refused when the JSON is read back.
    RoomsDoc dup;
    QVERIFY(dup.addRoom(QStringLiteral("Hall")));
    QVERIFY(dup.addRoom(QStringLiteral("Hall")));
    QString dupError;
    QVERIFY(!parseRoomsJson(roomsJsonText(dup), &parsed, &dupError));
}

void TestExtras::roomsRejectsBrokenJson() {
    RoomsDoc doc;
    QString error;
    QVERIFY(!parseRoomsJson(QStringLiteral("{not json"), &doc, &error));
    QVERIFY(!error.isEmpty());
    QVERIFY(!parseRoomsJson(QStringLiteral("{\"format\":\"something-else\"}"), &doc, &error));
}

void TestExtras::uiRoundTrip() {
    Extras src = sampleExtras();
    UiDoc parsed;
    QString error;
    QVERIFY2(parseUiJson(uiJsonText(src.ui), &parsed, &error), qPrintable(error));
    QCOMPARE(uiJsonText(parsed), uiJsonText(src.ui));
    QCOMPARE(parsed.elements.size(), 3);
    QVERIFY(isValidVariableName(QStringLiteral("score")));
    QVERIFY(isValidVariableName(QStringLiteral("_hp1")));
    QVERIFY(!isValidVariableName(QStringLiteral("1score")));
    QVERIFY(!isValidVariableName(QString()));
    QVERIFY(!isValidVariableName(QStringLiteral("has space")));
    QCOMPARE(uiValueVariables(src).size(), 1);
    QCOMPARE(uiValueVariables(src).first(), QStringLiteral("score"));

    UiDoc many;
    for (int i = 0; i < 64; ++i) QVERIFY(many.addElement(QStringLiteral("panel")));
    QVERIFY(!many.addElement(QStringLiteral("label")));
    QVERIFY(!many.addElement(QStringLiteral("unknown")));
}

void TestExtras::world3dRoundTrip() {
    Extras src = sampleExtras();
    World3D parsed;
    QString error;
    QVERIFY2(parseWorld3dJson(world3dJsonText(src.world3d), &parsed, &error), qPrintable(error));
    QCOMPARE(world3dJsonText(parsed), world3dJsonText(src.world3d));
    QCOMPARE(parsed.meshes.size(), 3);
    QCOMPARE(parsed.meshes.first().shape, QStringLiteral("cube"));
    QCOMPARE(parsed.spin, true);
    QCOMPARE(parsed.distance, 180.0);
    QVERIFY(isValidMeshShape(QStringLiteral("cube")));
    QVERIFY(!isValidMeshShape(QStringLiteral("sphere")));
    while (parsed.meshes.size() < 16) QVERIFY(parsed.addMesh(QStringLiteral("cube")));
    QVERIFY(!parsed.addMesh(QStringLiteral("cube")));
    QVERIFY(!parseWorld3dJson(QStringLiteral("{}"), &parsed, &error));
}

void TestExtras::extrasFilesOnDisk() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const ProjectStore::Result created = ProjectStore::create(dir.filePath(QStringLiteral("g")),
                                                              QStringLiteral("Extras Test"));
    QVERIFY2(created.ok, qPrintable(created.error));
    const Project &project = created.project;
    QVERIFY(!extrasExist(project));
    Extras src = sampleExtras();
    QString error;
    QVERIFY2(saveExtras(project, src, &error), qPrintable(error));
    QVERIFY(extrasExist(project));
    QVERIFY(QFileInfo::exists(roomsFilePath(project)));
    QVERIFY(QFileInfo::exists(uiFilePath(project)));
    QVERIFY(QFileInfo::exists(world3dFilePath(project)));
    Extras loaded;
    QVERIFY2(loadExtras(project, &loaded, &error), qPrintable(error));
    QCOMPARE(roomsJsonText(loaded.rooms), roomsJsonText(src.rooms));
    QCOMPARE(uiJsonText(loaded.ui), uiJsonText(src.ui));
    QCOMPARE(world3dJsonText(loaded.world3d), world3dJsonText(src.world3d));
}

void TestExtras::codegenLintsClean() {
    Extras e = sampleExtras();
    Scene scene;
    SceneObject obj;
    obj.id = 1;
    obj.name = QStringLiteral("player");
    obj.x = 20;
    obj.y = 30;
    obj.sprite = QStringLiteral("hero");
    scene.objects.append(obj);
    const QString script = generateMainScript(scene, {}, e);
    QVERIFY(script.size() > 200);
    const QVector<Diagnostic> diags = lintEasyScript(script);
    QVERIFY2(!hasError(diags), qPrintable(script + QStringLiteral("\n---\n") +
                                          (diags.isEmpty() ? QString() : diags.first().message)));
}

void TestExtras::codegenContainsExpectedCalls() {
    Extras e = sampleExtras();
    Scene scene;
    SceneObject obj;
    obj.id = 1;
    obj.name = QStringLiteral("player");
    obj.x = 20;
    obj.y = 30;
    scene.objects.append(obj);
    const QString script = generateMainScript(scene, {}, e);
    QVERIFY(script.contains(QStringLiteral("let room_current = 0")));
    QVERIFY(script.contains(QStringLiteral("room_bgs")));
    QVERIFY(script.contains(QStringLiteral("clear(room_bgs[room_current])")));
    QVERIFY(script.contains(QStringLiteral("room_current = 1")));
    QVERIFY(script.contains(QStringLiteral("o1_x = 120")));
    QVERIFY(script.contains(QStringLiteral("text(4, 4, \"SCORE\", ")));
    QVERIFY(script.contains(QStringLiteral("rect(2, 2, 40, 10, 1)")));
    QVERIFY(script.contains(QStringLiteral("outline(100, 6, 40, 8,")));
    QVERIFY(script.contains(QStringLiteral("if score >= 10")));
    QVERIFY(script.contains(QStringLiteral("w3d_1_v0x")));
    QVERIFY(script.contains(QStringLiteral("line(w3d_1_p0x, w3d_1_p0y,")));
    QVERIFY(script.contains(QStringLiteral("let score = 0")));

    // Without extras the generated script is the plain 0.2.1 program.
    const QString plain = generateMainScript(scene, {});
    QVERIFY(!plain.contains(QStringLiteral("room_current")));
    QVERIFY(!plain.contains(QStringLiteral("w3d_")));
}

void TestExtras::generatedProjectValidates() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const ProjectStore::Result created = ProjectStore::create(dir.filePath(QStringLiteral("g")),
                                                              QStringLiteral("Extras Valid"));
    QVERIFY2(created.ok, qPrintable(created.error));
    Extras e = sampleExtras();
    QString error;
    QVERIFY2(saveExtras(created.project, e, &error), qPrintable(error));
    Scene scene;
    SceneObject obj;
    obj.id = 1;
    obj.name = QStringLiteral("player");
    obj.sprite = QStringLiteral("hero");
    scene.objects.append(obj);
    QVERIFY2(saveScene(created.project, scene, &error), qPrintable(error));
    const QString script = generateMainScript(scene, {}, e);
    const ValidationResult result = validateProject(created.project, script);
    QVERIFY2(result.ok(), qPrintable(result.lines().join(QStringLiteral("\n"))));

    // Broken rooms.json is reported as an error by validateProject.
    QFile f(roomsFilePath(created.project));
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write("{\"format\":\"bravoge-rooms\",\"format_version\":1,\"next_id\":2,\"rooms\":["
            "{\"id\":1,\"name\":\"Hall\",\"map_id\":\"\",\"spawn_x\":16,\"spawn_y\":16,"
            "\"bg_color\":0,\"exits\":[{\"target\":99,\"x\":0,\"y\":0,\"w\":8,\"h\":8}]}]}");
    f.close();
    const ValidationResult broken = validateProject(created.project, script);
    QVERIFY(!broken.ok());
}

void TestExtras::realRuntimeDrawsExtras() {
    const QString runtime = qEnvironmentVariable("BRAVO_RUNTIME").trimmed().isEmpty()
                                ? qEnvironmentVariable("BRAVO_EXE").trimmed()
                                : qEnvironmentVariable("BRAVO_RUNTIME").trimmed();
    if (runtime.isEmpty())
        QSKIP("Set BRAVO_RUNTIME to a Bravo runtime to draw the generated Rooms/UI/3D program");

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const ProjectStore::Result created = ProjectStore::create(dir.filePath(QStringLiteral("g")),
                                                              QStringLiteral("Extras Run"));
    QVERIFY2(created.ok, qPrintable(created.error));
    Extras e = sampleExtras();
    QString error;
    QVERIFY2(saveExtras(created.project, e, &error), qPrintable(error));
    Scene scene;
    SceneObject obj;
    obj.id = 1;
    obj.name = QStringLiteral("player");
    obj.x = 20;
    obj.y = 30;
    obj.sprite = QStringLiteral("hero");
    scene.objects.append(obj);
    QVERIFY2(saveScene(created.project, scene, &error), qPrintable(error));
    const QString script = generateMainScript(scene, {}, e);
    const ExportOutcome out =
        exportBrv(created.project, script, dir.filePath(QStringLiteral("extras.brv")));
    QVERIFY2(out.ok, qPrintable(out.error + QStringLiteral(" ") + out.issues.value(0).message));

    QProcess check;
    check.start(runtime, {QStringLiteral("--check"), out.packagePath});
    QVERIFY(check.waitForFinished(15000));
    QCOMPARE(check.exitCode(), 0);

    const QString ppm = dir.filePath(QStringLiteral("shot.ppm"));
    QProcess shot;
    shot.start(runtime, {QStringLiteral("--shot"), ppm, out.packagePath, QStringLiteral("--steps=3")});
    QVERIFY(shot.waitForFinished(20000));
    QCOMPARE(shot.exitCode(), 0);
    QFile f(ppm);
    QVERIFY(f.open(QIODevice::ReadOnly));
    QVERIFY(f.size() > 1000);
}

QTEST_MAIN(TestExtras)
#include "test_extras.moc"
