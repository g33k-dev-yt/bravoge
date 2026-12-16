#include <QApplication>
#include <QCoreApplication>
#include <QIcon>
#include <QSettings>
#include <QTimer>

#ifdef _WIN32
#include <windows.h>
#include <cstdio>
#endif

#include "bravoge/project/app_settings.h"
#include "bravoge/project/cli.h"
#include "bravoge/project/crash_log.h"
#include "bravoge/ui/theme.h"
#include "ui/main_window.h"

namespace {

void writeStream(FILE *stream, const QString &text) {
    if (text.isEmpty()) return;
    const QByteArray bytes = text.toUtf8();
    std::fwrite(bytes.constData(), 1, size_t(bytes.size()), stream);
    std::fflush(stream);
}

#ifdef _WIN32
// BravoGE is a windowed (WIN32 subsystem) executable, so a console started
// with "bravoge --validate folder" is the parent process console. Attach to
// it for the lifetime of the command.
void attachParentConsole() {
    // When the caller redirected stdout (for example
    // "bravoge --validate game > report.txt" or a pipe) the redirected handle
    // is already inherited, so keep writing to it. Only attach to the parent
    // console when no usable stdout handle was passed in.
    const HANDLE existing = GetStdHandle(STD_OUTPUT_HANDLE);
    if (existing != nullptr && existing != INVALID_HANDLE_VALUE &&
        GetFileType(existing) != FILE_TYPE_UNKNOWN)
        return;
    if (AttachConsole(ATTACH_PARENT_PROCESS)) {
        FILE *out = nullptr;
        FILE *err = nullptr;
        freopen_s(&out, "CONOUT$", "w", stdout);
        freopen_s(&err, "CONOUT$", "w", stderr);
    }
}
#endif

bool isCliInvocation(const QStringList &args) {
    if (args.isEmpty()) return false;
    const QString first = args.first();
    if (first == QLatin1String("--validate") || first == QLatin1String("--version") ||
        first == QLatin1String("-v") || first == QLatin1String("--help") ||
        first == QLatin1String("-h") || first == QLatin1String("/?"))
        return true;
    return false;
}

int scaleFromArgs(const QStringList &args) {
    for (int i = 0; i + 1 < args.size(); ++i) {
        if (args.at(i) == QLatin1String("--scale")) {
            bool ok = false;
            const int value = args.at(i + 1).toInt(&ok);
            if (ok && bravoge::AppSettings::isValidScale(value)) return value;
        }
    }
    return 0;
}

} // namespace

int main(int argc, char **argv) {
    // Organization and application names must be set before QSettings is used
    // for the saved interface scale (which has to be known before QApplication
    // starts so Qt can apply QT_SCALE_FACTOR).
    QCoreApplication::setOrganizationName(QStringLiteral("Moron Bytes"));
    QCoreApplication::setOrganizationDomain(QStringLiteral("moronbytes.dev"));
    QCoreApplication::setApplicationName(QStringLiteral("BravoGE"));
    QCoreApplication::setApplicationVersion(QString::fromLatin1(BRAVOGE_VERSION));

    // Collect the raw arguments before any Qt application object exists.
    QStringList rawArgs;
    rawArgs.reserve(argc);
    for (int i = 1; i < argc; ++i) rawArgs << QString::fromLocal8Bit(argv[i]);

    if (isCliInvocation(rawArgs)) {
#ifdef _WIN32
        attachParentConsole();
#endif
        QCoreApplication app(argc, argv);
        const bravoge::CliResult result = bravoge::runCliCommand(rawArgs);
        writeStream(stdout, result.out);
        writeStream(stderr, result.err);
        return result.exitCode;
    }

    int scale = scaleFromArgs(rawArgs);
    if (scale == 0) {
        QSettings settings;
        const int saved = settings.value(QStringLiteral("ui/scale"), 100).toInt();
        scale = bravoge::AppSettings::isValidScale(saved) ? saved : 100;
    }
    if (scale != 100)
        qputenv("QT_SCALE_FACTOR", bravoge::scaleFactorEnvironment(scale).toLocal8Bit());

    bravoge::installCrashHandlers();
    bravoge::beginSession(QString::fromLatin1(BRAVOGE_VERSION));

    QApplication app(argc, argv);

    bravoge::Theme::apply(app);
    bravoge::Theme::setColourBlindSafe(bravoge::loadAppSettings().colourBlindSafe);
    bravoge::Theme::apply(app);

    // The logo lives next to the exe after the build copies assets; a missing
    // file only costs the icon, so failure is silent on purpose.
    const QString assets = bravoge::Theme::assetsDirectory();
    if (!assets.isEmpty())
        app.setWindowIcon(QIcon(assets + QStringLiteral("/branding/logo.png")));

    bravoge::MainWindow window;
    window.show();

    QTimer::singleShot(0, &window, [&window] { window.showPendingCrashReport(); });

    // Opening a project from the shell is handy for shortcuts and for testing
    // the start screen's "open" path without clicking.
    QString target;
    for (int i = 0; i < rawArgs.size(); ++i) {
        if (rawArgs.at(i) == QLatin1String("--scale")) {
            ++i;
            continue;
        }
        if (!rawArgs.at(i).startsWith(QLatin1Char('-'))) {
            target = rawArgs.at(i);
            break;
        }
    }
    if (!target.isEmpty()) {
        QTimer::singleShot(0, &window, [&window, target] { window.openProjectAt(target); });
    }

    const int code = app.exec();
    bravoge::endSessionClean();
    return code;
}
