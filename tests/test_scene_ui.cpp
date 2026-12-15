// 0.2.1-beta: the Scene mode wiring of the new workspace, driven through the
// real MainWindow offscreen. Adding an object or a script to a plain project
// switches it to Scene mode, src/main.es becomes generated and read-only, the
// Inspector and the Scene view edit the object, Save writes objects.json and
// scripts/*.es, and an autosave copy restores all of it.

#include <QtTest>

#include <QAction>
#include <QAbstractButton>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDir>
#include <QDoubleSpinBox>
#include <QFile>
#include <QFileInfo>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSettings>
#include <QSignalSpy>
#include <QStackedWidget>
#include <QTemporaryDir>
#include <QTimer>
#include <QToolButton>

#include "bravoge/project/project.h"
#include "bravoge/project/recovery.h"
#include "bravoge/project/scene.h"
#include "bravoge/ui/theme.h"
#include "ui/inspector_panel.h"
#include "ui/main_window.h"
#include "ui/project_panel.h"
#include "ui/scene_view.h"
#include "ui/workspace.h"

using namespace bravoge;

namespace {

QString readAll(const QString &path) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return QString();
    return QString::fromUtf8(f.readAll());
}

bool writeAll(const QString &path, const QString &text) {
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) return false;
    return f.write(text.toUtf8()) == text.toUtf8().size();
}

QStringList logLines(QWidget *root) {
    QStringList out;
    if (auto *log = root->findChild<QListWidget *>(QStringLiteral("logList"))) {
        for (int i = 0; i < log->count(); ++i) out << log->item(i)->text();
    }
    return out;
}

bool anyContains(const QStringList &lines, const QString &needle) {
    for (const QString &line : lines)
        if (line.contains(needle)) return true;
    return false;
}

QStringList problemLines(QWidget *root) {
    QStringList out;
    if (auto *list = root->findChild<QListWidget *>(QStringLiteral("problemList"))) {
        for (int i = 0; i < list->count(); ++i) out << list->item(i)->text();
    }
    return out;
}

// Clicks a button in the next modal QMessageBox that appears (the recovery
// prompt runs a nested event loop, so the click comes from a timer).
void answerModalBox(const QString &buttonText) {
    auto *timer = new QTimer(qApp);
    QObject::connect(timer, &QTimer::timeout, qApp, [timer, buttonText]() {
        auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
        if (!box) return;
        timer->stop();
        timer->deleteLater();
        for (QAbstractButton *b : box->buttons()) {
            QString text = b->text();
            text.remove(QLatin1Char('&'));
            if (text.compare(buttonText, Qt::CaseInsensitive) == 0) {
                b->click();
                return;
            }
        }
        box->reject();
    });
    timer->start(25);
}

QAction *actionWithShortcut(QWidget *root, const QKeySequence &shortcut) {
    for (QAction *a : root->findChildren<QAction *>()) {
        if (a->shortcut() == shortcut) return a;
    }
    return nullptr;
}

bool makeProject(const QString &folder, const QString &name) {
    return ProjectStore::create(folder, name).ok;
}

const CustomScript *findScript(const QVector<CustomScript> &scripts, const QString &id) {
    for (const CustomScript &cs : scripts)
        if (cs.id == id) return &cs;
    return nullptr;
}

} // namespace

class TestSceneUi : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void plainProjectStartsOnCodeWithEditableScript();
    void addObjectButtonSwitchesToSceneMode();
    void customScriptFirstAlsoSwitchesToSceneMode();
    void inspectorAndSceneViewEditTheObject();
    void customScriptsPresetsAndSaving();
    void corruptObjectsJsonFallsBackToPlainMode();
    void consoleCommandsDoTheRealThing();
    void sceneAutosaveRecoversAndSaveKeepsIt();
};

void TestSceneUi::initTestCase() {
    QApplication::setOrganizationName(QStringLiteral("Moron Bytes"));
    QApplication::setApplicationName(QStringLiteral("BravoGE"));
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, QDir::tempPath());
    Theme::apply(*qApp);
}

void TestSceneUi::plainProjectStartsOnCodeWithEditableScript() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString folder = dir.filePath(QStringLiteral("game"));
    QVERIFY(makeProject(folder, QStringLiteral("Plain Check")));

    MainWindow win;
    win.show();
    QVERIFY(win.openProjectAt(folder));

    auto *ws = win.findChild<Workspace *>();
    auto *editor = win.findChild<QPlainTextEdit *>(QStringLiteral("codeEditor"));
    auto *stack = win.findChild<QStackedWidget *>(QStringLiteral("toolStack"));
    auto *sceneTool = win.findChild<QToolButton *>(QStringLiteral("sceneTool"));
    auto *codeTool = win.findChild<QToolButton *>(QStringLiteral("codeTool"));
    auto *showMain = win.findChild<QPushButton *>(QStringLiteral("showMainScriptButton"));
    auto *label = win.findChild<QLabel *>(QStringLiteral("fileLabel"));
    auto *modeNote = win.findChild<QLabel *>(QStringLiteral("sceneModeNote"));
    QVERIFY(ws && editor && stack && sceneTool && codeTool && showMain && label && modeNote);

    // A project without objects.json stays a plain hand-written script.
    QVERIFY(!ws->isSceneMode());
    QCOMPARE(ws->currentTool(), Workspace::Tool::Code);
    QVERIFY(editor->isVisible());
    QVERIFY(!editor->isReadOnly());
    QCOMPARE(label->text(), QStringLiteral("src/main.es"));
    QVERIFY(!showMain->isVisible());
    QVERIFY(modeNote->text().contains(QStringLiteral("Plain script mode")));
    QCOMPARE(editor->toPlainText(), ws->scriptText());
    QVERIFY(!editor->toPlainText().contains(QStringLiteral("Generated by BravoGE")));
    QVERIFY(sceneTool->isEnabled());
    QVERIFY(!sceneTool->toolTip().contains(QStringLiteral("Planned")));
    QVERIFY(ws->sceneView()->sizeHint().width() >= 640);

    // The Scene tool can be opened even before there are objects; it just
    // shows the empty 160x120 stage.
    sceneTool->click();
    QCOMPARE(ws->currentTool(), Workspace::Tool::Scene);
    QVERIFY(sceneTool->isChecked());
    QVERIFY(stack->currentWidget() == win.findChild<QWidget *>(QStringLiteral("scenePage")));
    QVERIFY(ws->scene().objects.isEmpty());
    codeTool->click();
    QCOMPARE(ws->currentTool(), Workspace::Tool::Code);
    QVERIFY(!showMain->isVisible());
}

void TestSceneUi::addObjectButtonSwitchesToSceneMode() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString folder = dir.filePath(QStringLiteral("game"));
    QVERIFY(makeProject(folder, QStringLiteral("Scene Check")));

    MainWindow win;
    win.show();
    QVERIFY(win.openProjectAt(folder));

    auto *ws = win.findChild<Workspace *>();
    auto *editor = win.findChild<QPlainTextEdit *>(QStringLiteral("codeEditor"));
    auto *addButton = win.findChild<QPushButton *>(QStringLiteral("addObjectButton"));
    auto *removeButton = win.findChild<QPushButton *>(QStringLiteral("removeObjectButton"));
    auto *label = win.findChild<QLabel *>(QStringLiteral("fileLabel"));
    auto *save = win.findChild<QPushButton *>(QStringLiteral("saveButton"));
    auto *modeNote = win.findChild<QLabel *>(QStringLiteral("sceneModeNote"));
    auto *lintSummary = win.findChild<QLabel *>(QStringLiteral("lintSummary"));
    auto *objects = win.findChild<QListWidget *>(QStringLiteral("objectList"));
    QVERIFY(ws && editor && addButton && removeButton && label && save && modeNote && lintSummary &&
            objects);

    const QString starter = editor->toPlainText();
    QVERIFY(!starter.isEmpty());
    QVERIFY(!save->isEnabled());
    QVERIFY(objects->count() == 0);
    QVERIFY(!removeButton->isEnabled());

    addButton->click();

    // Scene mode is on, the object exists and src/main.es is generated.
    QVERIFY(ws->isSceneMode());
    QCOMPARE(ws->scene().objects.size(), 1);
    const SceneObject *o = ws->scene().findObject(1);
    QVERIFY(o);
    QCOMPARE(o->name, QStringLiteral("object_1"));
    QCOMPARE(o->sprite, QStringLiteral("hero"));
    QVERIFY(o->scripts.isEmpty());
    QVERIFY(o->drawSprite);
    QCOMPARE(ws->selectedObject(), 1);
    QCOMPARE(objects->count(), 1);
    QVERIFY(removeButton->isEnabled());
    QVERIFY(editor->isReadOnly());
    QVERIFY2(editor->toPlainText().contains(QStringLiteral("Generated by BravoGE")),
             qPrintable(editor->toPlainText().left(200)));
    QCOMPARE(editor->toPlainText(), ws->scriptText());
    QCOMPARE(label->text(),
             QStringLiteral("src/main.es (generated from the scene - read-only)"));
    QVERIFY(modeNote->text().contains(QStringLiteral("Scene mode")));
    QCOMPARE(ws->sceneView()->scene().objects.size(), 1);
    QVERIFY(ws->isDirty());
    QVERIFY(save->isEnabled());
    QVERIFY(win.windowTitle().startsWith(QStringLiteral("* Scene Check")));

    // What was hand-written is kept as a custom script, not thrown away.
    const CustomScript *backup = findScript(ws->customScripts(), QStringLiteral("main_backup"));
    QVERIFY(backup);
    QCOMPARE(backup->text, starter);
    const QStringList logs = logLines(&win);
    QVERIFY2(anyContains(logs, QStringLiteral("kept as scripts/main_backup.es")), qPrintable(logs.join('\n')));
    QVERIFY(anyContains(logs, QStringLiteral("Scene mode on: added the first object")));
    QVERIFY(anyContains(logs, QStringLiteral("Scene: added object object_1 (#1)")));

    // The generated program passes the live syntax check with no findings.
    QCOMPARE(lintSummary->text(), QStringLiteral("syntax: no issues"));
    QVERIFY2(problemLines(&win).size() == 1 &&
                 problemLines(&win).first().contains(QStringLiteral("No problems")),
             qPrintable(problemLines(&win).join('\n')));

    // A second click gets a fresh name instead of stacking on object_1.
    addButton->click();
    QCOMPARE(ws->scene().objects.size(), 2);
    QCOMPARE(ws->scene().objects.at(1).name, QStringLiteral("object_2"));
    QCOMPARE(ws->scene().objects.at(1).id, 2);
    QVERIFY(ws->scene().objects.at(1).x != ws->scene().objects.at(0).x ||
            ws->scene().objects.at(1).y != ws->scene().objects.at(0).y);
    QCOMPARE(objects->count(), 2);
    QVERIFY(editor->toPlainText().contains(QStringLiteral("object_2")));
}

void TestSceneUi::customScriptFirstAlsoSwitchesToSceneMode() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString folder = dir.filePath(QStringLiteral("game"));
    QVERIFY(makeProject(folder, QStringLiteral("Script First")));

    MainWindow win;
    win.show();
    QVERIFY(win.openProjectAt(folder));

    auto *ws = win.findChild<Workspace *>();
    auto *editor = win.findChild<QPlainTextEdit *>(QStringLiteral("codeEditor"));
    auto *label = win.findChild<QLabel *>(QStringLiteral("fileLabel"));
    auto *showMain = win.findChild<QPushButton *>(QStringLiteral("showMainScriptButton"));
    QVERIFY(ws && editor && label && showMain);
    const QString starter = editor->toPlainText();

    QString error;
    QVERIFY2(ws->addCustomScript(QStringLiteral("mover"), QString(), &error), qPrintable(error));
    QVERIFY(ws->isSceneMode());
    QVERIFY(ws->scene().objects.isEmpty());
    QCOMPARE(ws->customScripts().size(), 2); // main_backup + mover
    QVERIFY(findScript(ws->customScripts(), QStringLiteral("main_backup")));
    const CustomScript *mover = findScript(ws->customScripts(), QStringLiteral("mover"));
    QVERIFY(mover);
    QCOMPARE(mover->text, customScriptTemplate(QStringLiteral("mover")));
    QVERIFY(anyContains(logLines(&win), QStringLiteral("Scene mode on: added the script mover")));
    QVERIFY(anyContains(logLines(&win), QStringLiteral("Scene: the hand-written script was kept")));
    QCOMPARE(ws->scene().objects.size(), 0);
    Q_UNUSED(starter);

    // A new script opens straight in the Code tool, editable.
    QCOMPARE(ws->currentTool(), Workspace::Tool::Code);
    QVERIFY(!editor->isReadOnly());
    QCOMPARE(label->text(), QStringLiteral("scripts/mover.es"));
    QCOMPARE(editor->toPlainText(), customScriptTemplate(QStringLiteral("mover")));
    QVERIFY(showMain->isVisible());

    // Back to the generated main: there are no objects, but the header and the
    // hooks are still generated, valid EasyScript.
    showMain->click();
    QVERIFY(editor->isReadOnly());
    QVERIFY(editor->toPlainText().contains(QStringLiteral("Generated by BravoGE")));
    QVERIFY(!showMain->isVisible());
    QCOMPARE(label->text(),
             QStringLiteral("src/main.es (generated from the scene - read-only)"));
    QVERIFY(!editor->toPlainText().contains(QStringLiteral("mover")));

    // addCustomScript refuses bad ids, preset ids and duplicates.
    error.clear();
    QVERIFY(!ws->addCustomScript(QStringLiteral("player"), QString(), &error));
    QVERIFY(error.contains(QStringLiteral("built-in preset")));
    error.clear();
    QVERIFY(!ws->addCustomScript(QStringLiteral("mover"), QString(), &error));
    QVERIFY(error.contains(QStringLiteral("already exists")));
    error.clear();
    QVERIFY(!ws->addCustomScript(QStringLiteral("Bad-Id"), QString(), &error));
    QVERIFY(!error.isEmpty());
    QCOMPARE(ws->customScripts().size(), 2);
}

void TestSceneUi::inspectorAndSceneViewEditTheObject() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString folder = dir.filePath(QStringLiteral("game"));
    QVERIFY(makeProject(folder, QStringLiteral("Inspector Test")));

    MainWindow win;
    win.show();
    QVERIFY(win.openProjectAt(folder));

    auto *ws = win.findChild<Workspace *>();
    auto *editor = win.findChild<QPlainTextEdit *>(QStringLiteral("codeEditor"));
    auto *addButton = win.findChild<QPushButton *>(QStringLiteral("addObjectButton"));
    auto *removeButton = win.findChild<QPushButton *>(QStringLiteral("removeObjectButton"));
    auto *nameEdit = win.findChild<QLineEdit *>(QStringLiteral("objectNameEdit"));
    auto *nameError = win.findChild<QLabel *>(QStringLiteral("objectNameError"));
    auto *spriteCombo = win.findChild<QComboBox *>(QStringLiteral("objectSprite"));
    auto *xSpin = win.findChild<QDoubleSpinBox *>(QStringLiteral("objectX"));
    auto *ySpin = win.findChild<QDoubleSpinBox *>(QStringLiteral("objectY"));
    auto *drawCheck = win.findChild<QCheckBox *>(QStringLiteral("drawSpriteCheck"));
    auto *emptyNote = win.findChild<QLabel *>(QStringLiteral("inspectorEmptyNote"));
    QVERIFY(ws && editor && addButton && removeButton && nameEdit && nameError && spriteCombo &&
            xSpin && ySpin && drawCheck && emptyNote);

    addButton->click();
    addButton->click();
    QCOMPARE(ws->scene().objects.size(), 2);
    QCOMPARE(ws->selectedObject(), 2);
    ws->selectObject(1);
    QCOMPARE(ws->selectedObject(), 1);
    QVERIFY(nameEdit->isVisible());
    QCOMPARE(nameEdit->text(), QStringLiteral("object_1"));
    QVERIFY(!emptyNote->isVisible());

    // Rename through the Inspector (Enter commits the line edit).
    nameEdit->setText(QStringLiteral("hero_two"));
    QTest::keyClick(nameEdit, Qt::Key_Return);
    QCOMPARE(ws->scene().findObject(1)->name, QStringLiteral("hero_two"));
    QVERIFY(anyContains(logLines(&win), QStringLiteral("Scene: renamed object_1 (#1) to hero_two")));
    QVERIFY(editor->toPlainText().contains(QStringLiteral("hero_two")));

    // A taken name is refused with a log line, the old name stays.
    nameEdit->setText(QStringLiteral("object_2"));
    QTest::keyClick(nameEdit, Qt::Key_Return);
    QVERIFY(anyContains(logLines(&win), QStringLiteral("an object named \"object_2\" already exists")));
    QCOMPARE(ws->scene().findObject(1)->name, QStringLiteral("hero_two"));
    QCOMPARE(nameEdit->text(), QStringLiteral("hero_two")); // rebuilt from the scene

    // An invalid name is refused inline, in the Inspector, and never reaches
    // the scene.
    nameEdit->setText(QStringLiteral("not valid!"));
    QTest::keyClick(nameEdit, Qt::Key_Return);
    QVERIFY(nameError->isVisible());
    QVERIFY(!nameError->text().isEmpty());
    QCOMPARE(ws->scene().findObject(1)->name, QStringLiteral("hero_two"));

    // Sprite, position and the draw-sprite switch all edit the scene object.
    const int gem = spriteCombo->findData(QStringLiteral("gem"));
    QVERIFY(gem >= 0);
    spriteCombo->setCurrentIndex(gem);
    QCOMPARE(ws->scene().findObject(1)->sprite, QStringLiteral("gem"));
    xSpin->setValue(30.0);
    ySpin->setValue(20.0);
    QCOMPARE(ws->scene().findObject(1)->x, 30.0);
    QCOMPARE(ws->scene().findObject(1)->y, 20.0);
    drawCheck->setChecked(false);
    QVERIFY(!ws->scene().findObject(1)->drawSprite);
    QVERIFY(anyContains(logLines(&win), QStringLiteral("no longer draws its sprite")));
    QVERIFY(anyContains(logLines(&win), QStringLiteral("now uses sprite \"gem\"")));

    // Dragging in the Scene view moves the object.
    auto *view = ws->sceneView();
    QVERIFY(view);
    emit view->objectMoved(1, 64.0, 44.0);
    QCOMPARE(ws->scene().findObject(1)->x, 64.0);
    QCOMPARE(ws->scene().findObject(1)->y, 44.0);
    QCOMPARE(xSpin->value(), 64.0);

    // Selecting in the Scene view updates the Inspector and the panel list.
    emit view->objectSelected(2);
    QCOMPARE(ws->selectedObject(), 2);
    QCOMPARE(view->selectedObject(), 2);
    QCOMPARE(nameEdit->text(), QStringLiteral("object_2"));
    auto *objects = win.findChild<QListWidget *>(QStringLiteral("objectList"));
    QVERIFY(objects);
    QCOMPARE(objects->currentRow(), 1);

    // Dropping a script on empty stage asks for a new object carrying it.
    emit view->addObjectWithScriptRequested(100.0, 90.0, QStringLiteral("enemy"));
    QCOMPARE(ws->scene().objects.size(), 3);
    const SceneObject *enemy = ws->scene().findObject(3);
    QVERIFY(enemy);
    QCOMPARE(enemy->name, QStringLiteral("enemy_1"));
    QVERIFY(enemy->scripts.contains(QStringLiteral("enemy")));
    QCOMPARE(ws->selectedObject(), 3);

    // Dropping a script onto an object attaches it; a second drop is a no-op
    // that says so; an unknown script, an invalid id and a missing object are
    // reported and change nothing.
    emit view->scriptDropped(1, QStringLiteral("coin"));
    QVERIFY(ws->scene().findObject(1)->scripts.contains(QStringLiteral("coin")));
    QVERIFY(anyContains(logLines(&win), QStringLiteral("Scene: attached Coin (preset) to hero_two (#1)")));

    const int before = ws->scene().findObject(1)->scripts.size();
    emit view->scriptDropped(1, QStringLiteral("coin"));
    QCOMPARE(ws->scene().findObject(1)->scripts.size(), before);
    QVERIFY(anyContains(logLines(&win), QStringLiteral("already has Coin (preset) attached")));

    emit view->scriptDropped(1, QStringLiteral("nope"));
    QVERIFY(!ws->scene().findObject(1)->scripts.contains(QStringLiteral("nope")));
    QVERIFY(anyContains(logLines(&win), QStringLiteral("there is no preset or scripts/nope.es")));

    emit view->scriptDropped(1, QStringLiteral("Bad Id!"));
    QVERIFY(anyContains(logLines(&win), QStringLiteral("is not a script id that can be attached")));
    QCOMPARE(ws->scene().findObject(1)->scripts.size(), before);

    emit view->scriptDropped(99, QStringLiteral("coin"));
    QVERIFY(anyContains(logLines(&win), QStringLiteral("there is no object #99")));
    QCOMPARE(ws->scene().objects.size(), 3);

    // The generated script follows every edit: it names the object and calls
    // the attached presets.
    QVERIFY(editor->toPlainText().contains(QStringLiteral("hero_two")));
    QVERIFY(editor->toPlainText().contains(QStringLiteral("coin")));
    QCOMPARE(editor->toPlainText(), ws->scriptText());

    // Remove through the panel button: the selected object (3) goes away, the
    // selection clears and the Inspector shows its hint.
    QVERIFY(removeButton->isEnabled());
    removeButton->click();
    QCOMPARE(ws->scene().objects.size(), 2);
    QVERIFY(!ws->scene().findObject(3));
    QCOMPARE(ws->selectedObject(), 0);
    QCOMPARE(view->selectedObject(), 0);
    QVERIFY(emptyNote->isVisible());
    QVERIFY(!nameEdit->isVisible());
    QVERIFY(!editor->toPlainText().contains(QStringLiteral("enemy_1")));
    QVERIFY(anyContains(logLines(&win), QStringLiteral("Scene: removed object enemy_1 (#3)")));
}

void TestSceneUi::customScriptsPresetsAndSaving() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString folder = dir.filePath(QStringLiteral("game"));
    QVERIFY(makeProject(folder, QStringLiteral("Scripts Save")));

    MainWindow win;
    win.show();
    QVERIFY(win.openProjectAt(folder));

    auto *ws = win.findChild<Workspace *>();
    auto *editor = win.findChild<QPlainTextEdit *>(QStringLiteral("codeEditor"));
    auto *addButton = win.findChild<QPushButton *>(QStringLiteral("addObjectButton"));
    auto *save = win.findChild<QPushButton *>(QStringLiteral("saveButton"));
    auto *label = win.findChild<QLabel *>(QStringLiteral("fileLabel"));
    auto *showMain = win.findChild<QPushButton *>(QStringLiteral("showMainScriptButton"));
    auto *inspector = win.findChild<InspectorPanel *>();
    auto *panel = win.findChild<ProjectPanel *>();
    auto *scripts = win.findChild<QListWidget *>(QStringLiteral("scriptList"));
    auto *objectScripts = win.findChild<QListWidget *>(QStringLiteral("objectScripts"));
    QVERIFY(ws && editor && addButton && save && label && showMain && inspector && panel && scripts &&
            objectScripts);

    addButton->click();
    QCOMPARE(ws->scene().objects.size(), 1);

    // The shelf lists the five presets, followed by the hand-written script
    // that was kept as main_backup when the plain project became a scene.
    const QVector<ScriptPreset> &presets = scriptPresets();
    QCOMPARE(presets.size(), 5);
    const CustomScript *backup = findScript(ws->customScripts(), QStringLiteral("main_backup"));
    QVERIFY(backup);
    const QString backupText = backup->text; // copy: the vector reallocates later
    QCOMPARE(backupText, readAll(folder + QStringLiteral("/src/main.es")));
    const int shelfBase = presets.size() + 1;
    QCOMPARE(scripts->count(), shelfBase);
    for (int i = 0; i < presets.size(); ++i) {
        QCOMPARE(scripts->item(i)->text(), presets.at(i).title);
        QVERIFY(scripts->item(i)->toolTip().contains(QStringLiteral("(built-in preset)")));
    }
    QCOMPARE(scripts->item(presets.size())->text(), QStringLiteral("main_backup"));
    QVERIFY(scripts->item(presets.size())->toolTip().contains(
        QStringLiteral("scripts/main_backup.es")));

    // Create a custom script: it opens in the Code tool, editable.
    QString error;
    QVERIFY2(ws->addCustomScript(QStringLiteral("mover"), QString(), &error), qPrintable(error));
    QCOMPARE(ws->currentTool(), Workspace::Tool::Code);
    QVERIFY(!editor->isReadOnly());
    QCOMPARE(label->text(), QStringLiteral("scripts/mover.es"));
    QVERIFY(showMain->isVisible());
    QCOMPARE(editor->toPlainText(), customScriptTemplate(QStringLiteral("mover")));
    QCOMPARE(scripts->count(), shelfBase + 1);
    QCOMPARE(scripts->item(shelfBase)->text(), QStringLiteral("mover"));
    QVERIFY(scripts->item(shelfBase)->toolTip().contains(QStringLiteral("scripts/mover.es")));

    // Typing in the editor IS scripts/mover.es.
    const QString moverText = QStringLiteral(
        "# mover: slide right, wrap around\nlet speed = 20\n\nfunction update(dt) {\n"
        "    x += speed * dt\n    if x > 152 {\n        x = 0\n    }\n}\n");
    editor->setPlainText(moverText);
    const CustomScript *mover = findScript(ws->customScripts(), QStringLiteral("mover"));
    QVERIFY(mover);
    QCOMPARE(mover->text, moverText);
    QVERIFY(ws->isDirty());

    // Attach it to the object through the Inspector signal (the menu action
    // does exactly this).
    ws->selectObject(1);
    QCOMPARE(objectScripts->count(), 0);
    emit inspector->attachScriptRequested(1, QStringLiteral("mover"));
    QVERIFY(ws->scene().findObject(1)->scripts.contains(QStringLiteral("mover")));
    QVERIFY(anyContains(logLines(&win), QStringLiteral("Scene: attached mover (custom) to object_1 (#1)")));
    QCOMPARE(objectScripts->count(), 1);
    QVERIFY(objectScripts->item(0)->text().contains(QStringLiteral("mover")));
    QVERIFY(objectScripts->item(0)->text().contains(QStringLiteral("custom")));

    // Editing stays in scripts/mover.es; src/main.es is one click away and
    // carries the custom script rewritten for object #1.
    QCOMPARE(label->text(), QStringLiteral("scripts/mover.es"));
    QCOMPARE(editor->toPlainText(), moverText);
    QVERIFY(showMain->isVisible());
    showMain->click();
    QVERIFY(editor->isReadOnly());
    QVERIFY(editor->toPlainText().contains(QStringLiteral("let o1_mover_speed = 20")));
    QVERIFY(editor->toPlainText().contains(QStringLiteral("o1_x += o1_mover_speed * o1_mover_dt")));
    QVERIFY(editor->toPlainText().contains(QStringLiteral("    o1_mover_update(dt)")));
    QVERIFY(editor->toPlainText().contains(QStringLiteral("Generated by BravoGE")));

    // A preset opens read-only in the Code tool with a way back to src/main.es.
    emit panel->scriptActivated(QStringLiteral("player"));
    QCOMPARE(ws->currentTool(), Workspace::Tool::Code);
    QVERIFY(editor->isReadOnly());
    QCOMPARE(label->text(), QStringLiteral("Preset: Player (built-in - read-only)"));
    QVERIFY(editor->toPlainText().contains(QStringLiteral("function update(dt)")));
    QVERIFY(showMain->isVisible());
    QCOMPARE(editor->toPlainText(), findPreset(QStringLiteral("player"))->source);

    showMain->click();
    QVERIFY(editor->isReadOnly());
    QVERIFY(editor->toPlainText().contains(QStringLiteral("Generated by BravoGE")));
    QVERIFY(!showMain->isVisible());
    QCOMPARE(label->text(),
             QStringLiteral("src/main.es (generated from the scene - read-only)"));

    // Detach through the Inspector signal, attach again, then delete the
    // script: it leaves the shelf and every object.
    emit inspector->detachScriptRequested(1, QStringLiteral("mover"));
    QVERIFY(!ws->scene().findObject(1)->scripts.contains(QStringLiteral("mover")));
    QVERIFY(anyContains(logLines(&win), QStringLiteral("Scene: detached mover (custom) from object_1 (#1)")));
    emit inspector->attachScriptRequested(1, QStringLiteral("mover"));
    QVERIFY(ws->scene().findObject(1)->scripts.contains(QStringLiteral("mover")));

    emit panel->deleteScriptRequested(QStringLiteral("mover"));
    QVERIFY(!findScript(ws->customScripts(), QStringLiteral("mover")));
    QVERIFY(!ws->scene().findObject(1)->scripts.contains(QStringLiteral("mover")));
    QVERIFY(anyContains(logLines(&win),
                        QStringLiteral("Scene: deleted script mover and detached it from 1 object(s)")));
    QCOMPARE(scripts->count(), shelfBase);
    QVERIFY(!editor->toPlainText().contains(QStringLiteral("speed")));

    // A stray scripts/*.es file on disk is removed by the next save.
    QVERIFY(writeAll(folder + QStringLiteral("/scripts/stray.es"), QStringLiteral("stray\n")));

    // Another custom script, kept in the project this time.
    const QString patrolText = QStringLiteral(
        "# patrol\nlet dir = 1\n\nfunction update(dt) {\n    x += dir * 12 * dt\n}\n");
    QVERIFY2(ws->addCustomScript(QStringLiteral("patrol"), patrolText, &error), qPrintable(error));
    QCOMPARE(editor->toPlainText(), patrolText);
    emit inspector->attachScriptRequested(1, QStringLiteral("patrol"));
    QVERIFY(ws->scene().findObject(1)->scripts.contains(QStringLiteral("patrol")));
    showMain->click();
    QVERIFY(editor->toPlainText().contains(QStringLiteral("# --- script patrol on object_1")));
    QCOMPARE(editor->toPlainText(), ws->scriptText());

    // Save through the real button: src/main.es generated, objects.json,
    // scripts/patrol.es; the deleted and stray scripts are gone.
    QVERIFY(save->isEnabled());
    const QString expectedMain = ws->scriptText();
    save->click();
    QTest::qWait(50);

    QVERIFY(!ws->isDirty());
    QVERIFY(!win.windowTitle().startsWith(QStringLiteral("*")));
    QVERIFY(!save->isEnabled());
    QVERIFY(anyContains(logLines(&win), QStringLiteral("Saved src/main.es")));

    const QString objectsPath = folder + QStringLiteral("/objects.json");
    const QString mainPath = folder + QStringLiteral("/src/main.es");
    const QString patrolPath = folder + QStringLiteral("/scripts/patrol.es");
    QVERIFY(QFileInfo::exists(objectsPath));
    QVERIFY(QFileInfo::exists(mainPath));
    QVERIFY(QFileInfo::exists(patrolPath));
    QVERIFY(!QFileInfo::exists(folder + QStringLiteral("/scripts/mover.es")));
    QVERIFY(!QFileInfo::exists(folder + QStringLiteral("/scripts/stray.es")));
    QCOMPARE(readAll(mainPath), expectedMain);
    QVERIFY(readAll(mainPath).contains(QStringLiteral("Generated by BravoGE")));
    QVERIFY(readAll(mainPath).contains(QStringLiteral("patrol")));
    QCOMPARE(readAll(patrolPath), patrolText);

    // The scene on disk is exactly the scene in memory.
    const Project project = ProjectStore::open(folder).project;
    QVERIFY(project.isOpen());
    Scene savedScene;
    QString loadError;
    QVERIFY2(loadScene(project, &savedScene, &loadError), qPrintable(loadError));
    QCOMPARE(savedScene.objects.size(), 1);
    QCOMPARE(savedScene.objects.first().name, QStringLiteral("object_1"));
    QCOMPARE(savedScene.objects.first().scripts, QStringList{QStringLiteral("patrol")});
    QVector<CustomScript> savedScripts;
    QVERIFY2(loadCustomScripts(project, &savedScripts, &loadError), qPrintable(loadError));
    QCOMPARE(savedScripts.size(), 2);
    const CustomScript *savedBackup = findScript(savedScripts, QStringLiteral("main_backup"));
    const CustomScript *savedPatrol = findScript(savedScripts, QStringLiteral("patrol"));
    QVERIFY(savedBackup && savedPatrol);
    QCOMPARE(savedBackup->text, backupText);
    QCOMPARE(savedPatrol->text, patrolText);

    // Reopening a scene project: Scene tool first, generated code read-only,
    // custom scripts and attachments back.
    {
        MainWindow again;
        again.show();
        QVERIFY(again.openProjectAt(folder));
        auto *ws2 = again.findChild<Workspace *>();
        auto *editor2 = again.findChild<QPlainTextEdit *>(QStringLiteral("codeEditor"));
        auto *label2 = again.findChild<QLabel *>(QStringLiteral("fileLabel"));
        QVERIFY(ws2 && editor2 && label2);
        QVERIFY(ws2->isSceneMode());
        QCOMPARE(ws2->currentTool(), Workspace::Tool::Scene);
        QCOMPARE(ws2->scene().objects.size(), 1);
        QVERIFY(ws2->scene().findObject(1)->scripts.contains(QStringLiteral("patrol")));
        QCOMPARE(ws2->customScripts().size(), 2);
        const CustomScript *patrol2 = findScript(ws2->customScripts(), QStringLiteral("patrol"));
        QVERIFY(patrol2);
        QCOMPARE(patrol2->text, patrolText);
        QVERIFY(editor2->isReadOnly());
        QCOMPARE(editor2->toPlainText(), expectedMain);
        QVERIFY(label2->text().contains(QStringLiteral("generated from the scene - read-only")));
        QVERIFY(!ws2->isDirty());
        QVERIFY(anyContains(logLines(&again),
                            QStringLiteral("Scene mode: 1 object(s) from objects.json")));

        // The script shelf double-click opens the custom script for editing.
        auto *panel2 = again.findChild<ProjectPanel *>();
        QVERIFY(panel2);
        emit panel2->scriptActivated(QStringLiteral("patrol"));
        QCOMPARE(ws2->currentTool(), Workspace::Tool::Code);
        QVERIFY(!editor2->isReadOnly());
        QCOMPARE(label2->text(), QStringLiteral("scripts/patrol.es"));
        QCOMPARE(editor2->toPlainText(), patrolText);
        auto *showMain2 = again.findChild<QPushButton *>(QStringLiteral("showMainScriptButton"));
        QVERIFY(showMain2 && showMain2->isVisible());
    }
}

void TestSceneUi::corruptObjectsJsonFallsBackToPlainMode() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString folder = dir.filePath(QStringLiteral("game"));
    QVERIFY(makeProject(folder, QStringLiteral("Broken Scene")));
    QVERIFY(writeAll(folder + QStringLiteral("/objects.json"), QStringLiteral("{ not json")));

    MainWindow win;
    win.show();
    QVERIFY(win.openProjectAt(folder));

    auto *ws = win.findChild<Workspace *>();
    auto *editor = win.findChild<QPlainTextEdit *>(QStringLiteral("codeEditor"));
    QVERIFY(ws && editor);
    QVERIFY(!ws->isSceneMode());
    QCOMPARE(ws->currentTool(), Workspace::Tool::Code);
    QVERIFY(!editor->isReadOnly());
    QVERIFY(anyContains(logLines(&win), QStringLiteral("objects.json could not be read")));
    QVERIFY(anyContains(logLines(&win), QStringLiteral("opens in plain script mode")));
    QVERIFY(editor->toPlainText().contains(QStringLiteral("function update(dt)")));
}

void TestSceneUi::consoleCommandsDoTheRealThing() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString folder = dir.filePath(QStringLiteral("game"));
    QVERIFY(makeProject(folder, QStringLiteral("Console Test")));
    const Project project = ProjectStore::open(folder).project;
    QVERIFY(project.isOpen());

    // A standalone Workspace: the console only logs and emits requests, so no
    // MainWindow is involved (Run and Export would open their real dialogs).
    Workspace ws;
    ws.resize(1360, 830);
    ws.show();
    ws.setProject(project);

    auto *console = ws.findChild<QLineEdit *>(QStringLiteral("consoleInput"));
    QVERIFY(console);
    QVERIFY(!console->placeholderText().isEmpty());

    QCOMPARE(ws.runConsoleCommand(QString()), QString());
    QVERIFY(ws.runConsoleCommand(QStringLiteral("help")).contains(QStringLiteral("cat <file>")));
    QVERIFY(ws.runConsoleCommand(QStringLiteral("version")).contains(QStringLiteral("BravoGE")));
    QVERIFY(ws.runConsoleCommand(QStringLiteral("scene")).contains(QStringLiteral("Plain script mode")));

    // cat only reads files inside the project folder.
    const QString script = ws.runConsoleCommand(QStringLiteral("cat src/main.es"));
    QCOMPARE(script, readAll(folder + QStringLiteral("/src/main.es")));
    QVERIFY(ws.runConsoleCommand(QStringLiteral("cat")).contains(QStringLiteral("which file?")));
    QVERIFY(ws.runConsoleCommand(QStringLiteral("cat ../outside.txt"))
                .contains(QStringLiteral("not a file inside the project folder")));
    QVERIFY(ws.runConsoleCommand(QStringLiteral("cat src/nope.es"))
                .contains(QStringLiteral("cannot read src/nope.es")));

    // ls lists the project files, without the autosave folder.
    QVERIFY(writeAll(folder + QStringLiteral("/.bravoge/note.txt"), QStringLiteral("x")));
    const QString ls = ws.runConsoleCommand(QStringLiteral("ls"));
    QVERIFY(ls.contains(QStringLiteral("src/main.es")));
    QVERIFY(ls.contains(QStringLiteral("bravo.project.json")));
    QVERIFY(!ls.contains(QStringLiteral(".bravoge")));

    // Unknown commands are errors and say so.
    const QString unknown = ws.runConsoleCommand(QStringLiteral("frobnicate now"));
    QVERIFY(unknown.contains(QStringLiteral("Unknown command \"frobnicate\"")));
    QVERIFY(unknown.contains(QStringLiteral("help")));

    // run / play / stop / save / export request the real actions.
    QSignalSpy runSpy(&ws, &Workspace::runRequested);
    QSignalSpy stopSpy(&ws, &Workspace::stopRequested);
    QSignalSpy saveSpy(&ws, &Workspace::saveRequested);
    QSignalSpy exportSpy(&ws, &Workspace::exportRequested);
    QVERIFY(ws.runConsoleCommand(QStringLiteral("run")).contains(QStringLiteral("Run: requested")));
    ws.runConsoleCommand(QStringLiteral("play"));
    ws.runConsoleCommand(QStringLiteral("stop"));
    ws.runConsoleCommand(QStringLiteral("save"));
    ws.runConsoleCommand(QStringLiteral("export"));
    QCOMPARE(runSpy.count(), 2);
    QCOMPARE(stopSpy.count(), 1);
    QCOMPARE(saveSpy.count(), 1);
    QCOMPARE(exportSpy.count(), 1);

    // With a scene: scene, scripts and cat follow the real in-memory state.
    ws.selectTool(Workspace::Tool::Scene);
    auto *addButton = ws.findChild<QPushButton *>(QStringLiteral("addObjectButton"));
    QVERIFY(addButton);
    addButton->click();
    QString error;
    QVERIFY2(ws.addCustomScript(QStringLiteral("mover"), QString(), &error), qPrintable(error));
    const QString scene = ws.runConsoleCommand(QStringLiteral("scene"));
    QVERIFY(scene.contains(QStringLiteral("#1 object_1")));
    QVERIFY(scene.contains(QStringLiteral("sprite hero")));
    const QString scripts = ws.runConsoleCommand(QStringLiteral("scripts"));
    QVERIFY(scripts.contains(QStringLiteral("presets player, enemy, coin, platform, bouncer")));
    QVERIFY(scripts.contains(QStringLiteral("custom main_backup, mover")));

    // clear empties the Log and says so.
    ws.runConsoleCommand(QStringLiteral("clear"));
    const QStringList logs = logLines(&ws);
    QCOMPARE(logs.size(), 1);
    QVERIFY2(logs.first().endsWith(QStringLiteral("Log cleared.")), qPrintable(logs.first()));

    // Typing a line in the console prompt runs it and logs the prompt line.
    ws.selectTool(Workspace::Tool::Code);
    console->setFocus();
    console->setText(QStringLiteral("version"));
    QTest::keyClick(console, Qt::Key_Return);
    QVERIFY(console->text().isEmpty());
    const QStringList after = logLines(&ws);
    QVERIFY(anyContains(after, QStringLiteral("> version")));
    QVERIFY(anyContains(after, QStringLiteral("BravoGE ") + QString::fromLatin1(BRAVOGE_VERSION)));

    ws.clearProject(); // no project: every command explains instead of acting
    QSignalSpy runSpy2(&ws, &Workspace::runRequested);
    QVERIFY(ws.runConsoleCommand(QStringLiteral("run")).contains(QStringLiteral("No project is open")));
    QCOMPARE(runSpy2.count(), 0);
}
void TestSceneUi::sceneAutosaveRecoversAndSaveKeepsIt() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString folder = dir.filePath(QStringLiteral("game"));
    QVERIFY(makeProject(folder, QStringLiteral("Scene Recovery")));

    const QString recoveryPath = folder + QStringLiteral("/.bravoge/recovery.json");
    const QString starter = readAll(folder + QStringLiteral("/src/main.es"));
    QVERIFY(!starter.isEmpty());
    const QString patrolV2 = QStringLiteral(
        "# patrol, unsaved edit\nfunction update(dt) {\n    x += 16 * dt\n}\n");

    {
        MainWindow win;
        win.show();
        QVERIFY(win.openProjectAt(folder));
        auto *ws = win.findChild<Workspace *>();
        auto *editor = win.findChild<QPlainTextEdit *>(QStringLiteral("codeEditor"));
        auto *addButton = win.findChild<QPushButton *>(QStringLiteral("addObjectButton"));
        QVERIFY(ws && editor && addButton);

        // Nothing unsaved: autosave writes nothing.
        QVERIFY(!ws->autosaveNow());
        QVERIFY(!QFileInfo::exists(recoveryPath));

        addButton->click();
        emit ws->sceneView()->scriptDropped(1, QStringLiteral("coin"));
        QString error;
        QVERIFY2(ws->addCustomScript(QStringLiteral("patrol"), QString(), &error), qPrintable(error));
        editor->setPlainText(patrolV2);
        emit ws->sceneView()->scriptDropped(1, QStringLiteral("patrol"));
        QVERIFY(ws->scene().findObject(1)->scripts.contains(QStringLiteral("patrol")));
        QVERIFY(ws->isDirty());

        QVERIFY(ws->autosaveNow());
        QVERIFY(QFileInfo::exists(recoveryPath));

        // The autosave copy never replaces the real project files.
        QCOMPARE(readAll(folder + QStringLiteral("/src/main.es")), starter);
        QVERIFY(!QFileInfo::exists(folder + QStringLiteral("/objects.json")));
        QVERIFY(!QFileInfo::exists(folder + QStringLiteral("/scripts/patrol.es")));
        QVERIFY(anyContains(logLines(&win), QStringLiteral("Autosave: keeping a recovery copy")));

        const Project project = ProjectStore::open(folder).project;
        RecoveryState st;
        QString rerr;
        QVERIFY2(readRecovery(project, &st, &rerr), qPrintable(rerr));
        QVERIFY(st.hasScene);
        QCOMPARE(st.scripts.size(), 2);
        const CustomScript *recoveredPatrol = findScript(st.scripts, QStringLiteral("patrol"));
        QVERIFY(recoveredPatrol);
        QCOMPARE(recoveredPatrol->text, patrolV2);
        QString summary;
        QVERIFY2(recoveryDiffersFromProject(project, st, &summary, &rerr), qPrintable(rerr));
        QVERIFY2(summary.contains(QStringLiteral("objects.json")), qPrintable(summary));
        QVERIFY2(summary.contains(QStringLiteral("scripts/patrol")), qPrintable(summary));
        QVERIFY2(summary.contains(QStringLiteral("src/main.es")), qPrintable(summary));
    }
    // The window is gone without saving (as after a crash); the copy stays.

    {
        MainWindow win;
        win.show();
        answerModalBox(QStringLiteral("Recover"));
        QVERIFY(win.openProjectAt(folder));

        auto *ws = win.findChild<Workspace *>();
        auto *editor = win.findChild<QPlainTextEdit *>(QStringLiteral("codeEditor"));
        auto *label = win.findChild<QLabel *>(QStringLiteral("fileLabel"));
        QVERIFY(ws && editor && label);

        // The whole scene comes back, in memory only.
        QVERIFY(ws->isSceneMode());
        QCOMPARE(ws->scene().objects.size(), 1);
        QCOMPARE(ws->scene().objects.first().name, QStringLiteral("object_1"));
        QCOMPARE(ws->scene().objects.first().scripts,
                 QStringList({QStringLiteral("coin"), QStringLiteral("patrol")}));
        QCOMPARE(ws->customScripts().size(), 2);
        const CustomScript *restoredPatrol = findScript(ws->customScripts(), QStringLiteral("patrol"));
        QVERIFY(restoredPatrol);
        QCOMPARE(restoredPatrol->text, patrolV2);
        QCOMPARE(ws->selectedObject(), 0);
        QVERIFY(editor->isReadOnly());
        QCOMPARE(editor->toPlainText(), ws->scriptText());
        QVERIFY(editor->toPlainText().contains(QStringLiteral("Generated by BravoGE")));
        QVERIFY(editor->toPlainText().contains(QStringLiteral("o1_x += 16 * o1_patrol_dt")));
        QVERIFY(label->text().contains(QStringLiteral("generated from the scene - read-only")));
        QVERIFY(ws->isDirty());
        QVERIFY(win.windowTitle().startsWith(QStringLiteral("* Scene Recovery")));
        QVERIFY(anyContains(logLines(&win), QStringLiteral("Recovery: restored")));
        QVERIFY(anyContains(logLines(&win), QStringLiteral("objects.json")));
        QVERIFY(anyContains(logLines(&win), QStringLiteral("scripts/patrol")));
        QVERIFY(QFileInfo::exists(recoveryPath)); // removed only by a save or discard
        QCOMPARE(readAll(folder + QStringLiteral("/src/main.es")), starter);
        QVERIFY(!QFileInfo::exists(folder + QStringLiteral("/objects.json")));

        // Saving keeps the recovered scene in the real files and drops the copy.
        QAction *save = actionWithShortcut(&win, QKeySequence::Save);
        QVERIFY(save);
        QVERIFY(save->isEnabled());
        save->trigger();
        QVERIFY(!ws->isDirty());
        QVERIFY(!win.windowTitle().startsWith(QStringLiteral("*")));
        QVERIFY(!QFileInfo::exists(recoveryPath));
        QVERIFY(QFileInfo::exists(folder + QStringLiteral("/objects.json")));
        QCOMPARE(readAll(folder + QStringLiteral("/scripts/patrol.es")), patrolV2);
        const QString savedMain = readAll(folder + QStringLiteral("/src/main.es"));
        QVERIFY(savedMain.contains(QStringLiteral("Generated by BravoGE")));
        QVERIFY(savedMain.contains(QStringLiteral("o1_x += 16 * o1_patrol_dt")));
        QVERIFY(savedMain.contains(QStringLiteral("patrol")));
    }
}

QTEST_MAIN(TestSceneUi)
#include "test_scene_ui.moc"
