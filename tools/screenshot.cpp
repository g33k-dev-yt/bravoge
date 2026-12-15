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
#include <QSettings>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTimer>

#include <cstdio>

#include "bravoge/project/project.h"
#include "bravoge/project/recent_projects.h"
#include "bravoge/project/template_writer.h"
#include "bravoge/ui/theme.h"
#include "ui/about_dialog.h"
#include "ui/main_window.h"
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

    QTemporaryDir projectsDir;
    const QString other = writeProject(projectsDir.path(), QStringLiteral("Star Dodger"), QString());
    const QString main = writeProject(
        projectsDir.path(), QStringLiteral("Tiny Garden"),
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
    win.resize(1180, 760);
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

    AboutDialog about;
    about.show();
    wait(150);
    about.adjustSize();
    wait(50);
    if (!save(about, QDir(outDir).filePath(QStringLiteral("about.png")))) ++failures;

    return failures == 0 ? 0 : 1;
}
