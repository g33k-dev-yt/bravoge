// Renders BravoGE's real screens into PNG files without needing a display.
// Run with QT_QPA_PLATFORM=offscreen (the build script sets it):
//   bravoge_screenshot <output-folder>
//
// This is a developer tool, not part of the shipped app. Every image comes from
// the actual widgets after the real project store created or opened a project.

#include <QApplication>
#include <QDir>
#include <QEventLoop>
#include <QFile>
#include <QIcon>
#include <QLineEdit>
#include <QSettings>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTimer>

#include <cmath>
#include <cstdio>

#include "bravoge/project/project.h"
#include "bravoge/project/recent_projects.h"
#include "bravoge/project/scene.h"
#include "bravoge/project/template_writer.h"
#include "bravoge/ui/theme.h"
#include "ui/about_dialog.h"
#include "ui/audio_panel.h"
#include "ui/extras_editors.h"
#include "ui/main_window.h"
#include "ui/map_editor.h"
#include "ui/sprite_editor.h"
#include "ui/workspace.h"

using namespace bravoge;

namespace {

void wait(int ms) {
    QEventLoop loop;
    QTimer::singleShot(ms, &loop, &QEventLoop::quit);
    loop.exec();
    QCoreApplication::processEvents();
}

QString writeProject(const QString &parent, const QString &name, const QString &script) {
    const QString folder = QDir(parent).filePath(Project::slugify(name));
    const ProjectStore::Result r = ProjectStore::create(folder, name);
    if (!r.ok) {
        std::fprintf(stderr, "create failed: %s\n", qPrintable(r.error));
        return QString();
    }
    if (!script.isEmpty()) {
        QFile f(folder + QStringLiteral("/src/main.es"));
        if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            f.write(script.toUtf8());
            f.close();
        }
    }
    return folder;
}

bool save(QWidget &w, const QString &path) {
    const QPixmap pix = w.grab();
    const bool ok = pix.save(path, "PNG");
    std::printf("%s %s (%dx%d)\n", ok ? "wrote" : "FAILED", qPrintable(path), pix.width(),
                pix.height());
    return ok;
}

// A short 22050 Hz mono 16-bit PCM tone, written next to the demo project so
// the Audio tool can import it like a file the user picked.
bool writeDemoWav(const QString &path) {
    QByteArray out;
    auto le16 = [&out](quint16 v) {
        out.append(static_cast<char>(v & 0xFF));
        out.append(static_cast<char>((v >> 8) & 0xFF));
    };
    auto le32 = [&out](quint32 v) {
        out.append(static_cast<char>(v & 0xFF));
        out.append(static_cast<char>((v >> 8) & 0xFF));
        out.append(static_cast<char>((v >> 16) & 0xFF));
        out.append(static_cast<char>((v >> 24) & 0xFF));
    };
    const int rate = 22050;
    const int frames = 4410; // 0.2 s
    out.append("RIFF", 4);
    le32(static_cast<quint32>(36 + frames * 2));
    out.append("WAVE", 4);
    out.append("fmt ", 4);
    le32(16);
    le16(1);
    le16(1);
    le32(static_cast<quint32>(rate));
    le32(static_cast<quint32>(rate * 2));
    le16(2);
    le16(16);
    out.append("data", 4);
    le32(static_cast<quint32>(frames * 2));
    for (int i = 0; i < frames; ++i) {
        const double t = static_cast<double>(i) / rate;
        const double env = 1.0 - static_cast<double>(i) / frames;
        const int sample = static_cast<int>(6000.0 * env * std::sin(2.0 * 3.14159265 * 440.0 * t));
        le16(static_cast<quint16>(static_cast<qint16>(sample)));
    }
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) return false;
    return f.write(out) == out.size();
}

} // namespace

int main(int argc, char **argv) {
    QApplication app(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("Moron Bytes"));
    QCoreApplication::setOrganizationDomain(QStringLiteral("moronbytes.dev"));
    QCoreApplication::setApplicationName(QStringLiteral("BravoGE"));
    QCoreApplication::setApplicationVersion(QString::fromLatin1(BRAVOGE_VERSION));

    QString outDir = argc > 1 ? QString::fromLocal8Bit(argv[1])
                              : QDir::current().filePath(QStringLiteral("screenshots"));
    QDir().mkpath(outDir);

    // Keep the user's real recent-projects list untouched.
    QTemporaryDir settingsDir;
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, settingsDir.path());

    Theme::apply(app);
    const QString assets = Theme::assetsDirectory();
    if (!assets.isEmpty())
        app.setWindowIcon(QIcon(assets + QStringLiteral("/branding/logo.png")));

    // Demo projects live in a temporary folder so the screenshots never show a
    // real user folder; BRAVOGE_SHOT_PROJECTS overrides where they are created
    // (for example a short, neutral drive letter).
    QTemporaryDir projectsDir;
    const QString projectsPath = qEnvironmentVariable("BRAVOGE_SHOT_PROJECTS").isEmpty()
                                     ? projectsDir.path()
                                     : qEnvironmentVariable("BRAVOGE_SHOT_PROJECTS");
    QDir().mkpath(projectsPath);
    const QString other = writeProject(projectsPath, QStringLiteral("Star Dodger"), QString());
    const QString main = writeProject(
        projectsPath, QStringLiteral("Tiny Garden"),
        QStringLiteral("# Tiny Garden - made in BravoGE\n"
                       "let score = 0\n"
                       "\n"
                       "function start() {\n"
                       "    clear(1)\n"
                       "    score = 0\n"
                       "}\n"
                       "\n"
                       "function draw() {\n"
                       "    clear(1)\n"
                       "    rect(12, 20, 136, 80, 3)\n"
                       "    text(14, 6, \"SCORE\", 15)\n"
                       "    if button(\"a\") {\n"
                       "        score += 1\n"
                       "        paly(0)\n"
                       "    }\n"
                       "}\n"));
    if (other.isEmpty() || main.isEmpty()) return 1;

    {
        // RecentProjects reads the default QSettings, which the block above
        // pointed at a throwaway ini file, so this never touches the registry.
        RecentProjects recent;
        recent.add(main);
        recent.add(other);
    }

    int failures = 0;

    MainWindow win;
    win.resize(1360, 830);
    win.show();
    wait(200);
    if (!save(win, QDir(outDir).filePath(QStringLiteral("start.png")))) ++failures;

    if (!win.openProjectAt(main)) {
        std::fprintf(stderr, "could not open demo project\n");
        return 1;
    }
    wait(600); // let the 250 ms lint debounce fire
    win.grab().save(QDir(outDir).filePath(QStringLiteral("workspace.png")), "PNG");
    std::printf("wrote workspace.png\n");

    // Stages 5-6: give the demo project a map, a new sprite and a sound through
    // the same editor commands the buttons use, then capture each tool.
    auto *workspace = win.findChild<Workspace *>();
    if (!workspace) return 1;
    auto *sprites = workspace->spriteEditor();
    auto *maps = workspace->mapEditor();
    auto *audio = workspace->audioPanel();
    if (!sprites || !maps || !audio) return 1;

    QString error;
    sprites->selectSprite(QStringLiteral("hero"));
    sprites->selectColor(4);
    sprites->setTool(SpriteEditor::Tool::Pencil);
    sprites->paintAt(1, 7);
    if (sprites->addSprite(QStringLiteral("flag"), 8, 8, &error)) {
        sprites->selectColor(3);
        const SpriteRect *flag = sprites->document().findSprite(QStringLiteral("flag"));
        if (flag) sprites->paintAt(flag->x, 0);
    }

    if (maps->createMap(QStringLiteral("Garden"), QStringLiteral("garden"), 8, 6, &error)) {
        maps->selectTile(QStringLiteral("grass"));
        for (int x = 0; x < 8; ++x) {
            maps->paintCell(x, 4);
            maps->paintCell(x, 5);
        }
        maps->selectTile(QStringLiteral("tile"));
        for (int x = 0; x < 8; ++x) maps->paintCell(x, 0);
        maps->paintCell(0, 1);
        maps->paintCell(7, 1);
        maps->selectTile(QStringLiteral("hero"));
        maps->paintCell(2, 2);
        maps->selectTile(QStringLiteral("flag"));
        maps->paintCell(5, 2);
        maps->selectTile(QStringLiteral("gem"));
        maps->paintCell(4, 3);
    }

    const QString wav = QDir(projectsPath).filePath(QStringLiteral("win.wav"));
    if (writeDemoWav(wav)) audio->importWav(wav, QStringLiteral("win"), &error);
    workspace->saveAssets(&error);

    workspace->selectTool(Workspace::Tool::Sprites);
    wait(200);
    if (!save(win, QDir(outDir).filePath(QStringLiteral("sprites.png")))) ++failures;

    workspace->selectTool(Workspace::Tool::Map);
    wait(200);
    if (!save(win, QDir(outDir).filePath(QStringLiteral("maps.png")))) ++failures;

    workspace->selectTool(Workspace::Tool::Audio);
    wait(200);
    if (!save(win, QDir(outDir).filePath(QStringLiteral("audio.png")))) ++failures;
    workspace->selectTool(Workspace::Tool::Code);
    wait(100);
    if (!save(win, QDir(outDir).filePath(QStringLiteral("code.png")))) ++failures;

    // 0.2.1: a scene project (objects.json + scripts/*.es) shown in the new
    // Unity + PICO-8 style workspace. Built through the scene store, then
    // opened through the normal open path.
    {
        const QString sceneFolder =
            QDir(projectsPath).filePath(Project::slugify(QStringLiteral("Tiny Garden Scene")));
        ProjectStore::Result r =
            ProjectStore::create(sceneFolder, QStringLiteral("Tiny Garden Scene"));
        if (r.ok) {
            Scene scene;
            scene.addObject(QStringLiteral("hero"), QStringLiteral("hero"), 24, 44);
            scene.attachScript(1, QStringLiteral("player"));
            scene.attachScript(1, QStringLiteral("mover"));
            scene.addObject(QStringLiteral("gem_1"), QStringLiteral("gem"), 72, 28);
            scene.attachScript(2, QStringLiteral("coin"));
            scene.addObject(QStringLiteral("enemy_1"), QStringLiteral("tile"), 108, 56);
            scene.attachScript(3, QStringLiteral("enemy"));
            scene.addObject(QStringLiteral("bouncer_1"), QStringLiteral("gem"), 120, 84);
            scene.attachScript(4, QStringLiteral("bouncer"));
            QString sErr;
            saveScene(r.project, scene, &sErr);
            saveCustomScripts(r.project,
                              {{QStringLiteral("mover"), customScriptTemplate(QStringLiteral("mover"))}},
                              &sErr);
            ProjectStore::saveScript(
                r.project,
                generateMainScript(scene,
                                   {{QStringLiteral("mover"),
                                     customScriptTemplate(QStringLiteral("mover"))}}));
            if (win.openProjectAt(sceneFolder)) {
                auto *ws = win.findChild<Workspace *>();
                if (ws) {
                    ws->selectTool(Workspace::Tool::Scene);
                    ws->selectObject(1);
                    wait(400);
                    if (!save(win, QDir(outDir).filePath(QStringLiteral("scene.png")))) ++failures;

                    // 0.3.0: real Rooms, UI and 3D tools driven through their
                    // editor methods, then captured on their own pages.
                    RoomsEditor *rooms = ws->roomsEditor();
                    UiEditor *ui = ws->uiEditor();
                    ThreeDEditor *threeD = ws->threeDEditor();
                    if (rooms && ui && threeD) {
                        rooms->addRoom(QStringLiteral("Hall"));
                        rooms->addRoom(QStringLiteral("Garden"));
                        rooms->selectRoom(1);
                        ws->selectTool(Workspace::Tool::Rooms);
                        wait(300);
                        if (!save(win, QDir(outDir).filePath(QStringLiteral("rooms.png")))) ++failures;

                        ui->addElement(QStringLiteral("label"));
                        if (auto *text = win.findChild<QLineEdit *>(QStringLiteral("uiTextEdit"))) {
                            text->setText(QStringLiteral("SCORE"));
                            QMetaObject::invokeMethod(text, "textEdited",
                                                      Q_ARG(QString, QStringLiteral("SCORE")));
                        }
                        ui->addElement(QStringLiteral("panel"));
                        ui->addElement(QStringLiteral("bar"));
                        ui->selectElement(3);
                        ws->selectTool(Workspace::Tool::Ui);
                        wait(300);
                        if (!save(win, QDir(outDir).filePath(QStringLiteral("ui.png")))) ++failures;

                        threeD->addMesh(QStringLiteral("cube"));
                        threeD->addMesh(QStringLiteral("pyramid"));
                        threeD->addMesh(QStringLiteral("octa"));
                        threeD->selectMesh(1);
                        ws->selectTool(Workspace::Tool::ThreeD);
                        wait(300);
                        if (!save(win, QDir(outDir).filePath(QStringLiteral("three_d.png")))) ++failures;
                    }
                }
            }
        }
    }

    AboutDialog about;
    about.show();
    wait(150);
    about.adjustSize();
    wait(50);
    if (!save(about, QDir(outDir).filePath(QStringLiteral("about.png")))) ++failures;

    return failures == 0 ? 0 : 1;
}
