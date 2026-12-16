#include <QApplication>
#include <QCoreApplication>
#include <QIcon>

#ifdef _WIN32
#include <windows.h>
#include <cstdio>
#endif

#include "core/cli.h"
#include "ui/main_window.h"
#include "ui/theme.h"

namespace {

void writeStream(FILE *stream, const QString &text) {
    if (text.isEmpty()) return;
    const QByteArray bytes = text.toUtf8();
    std::fwrite(bytes.constData(), 1, size_t(bytes.size()), stream);
    std::fflush(stream);
}

#ifdef _WIN32
// Easy-Code is a windowed (WIN32 subsystem) executable, so a console started
// with "EasyCode --version" is the parent process console. Attach to it for
// the lifetime of the command, but keep a redirected or piped stdout intact.
void attachParentConsole() {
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

} // namespace

int main(int argc, char **argv) {
    QCoreApplication::setOrganizationName(QStringLiteral("Moron Bytes"));
    QCoreApplication::setOrganizationDomain(QStringLiteral("moronbytes.dev"));
    QCoreApplication::setApplicationName(QStringLiteral("Easy-Code"));
    QCoreApplication::setApplicationVersion(QString::fromLatin1(EASYCODE_VERSION));

    const bool cli = argc > 1 &&
                     easycode::isCliInvocation(QStringList{QString::fromLatin1(argv[1])});
    if (cli) {
#ifdef _WIN32
        attachParentConsole();
#endif
        QCoreApplication app(argc, argv);
        QString out;
        QString err;
        const int code = easycode::runCliCommand(app.arguments().mid(1), &out, &err);
        writeStream(stdout, out);
        writeStream(stderr, err);
        return code;
    }

    QApplication app(argc, argv);
    easycode::Theme::apply(app);
    const QString icon = easycode::Theme::iconPath();
    if (!icon.isEmpty()) app.setWindowIcon(QIcon(icon));

    easycode::MainWindow window;
    const QStringList args = app.arguments().mid(1);
    for (int i = 1; i < args.size(); ++i) {
        if (args.at(i).startsWith(QLatin1Char('-'))) continue;
        window.openPath(args.at(i), true);
        break;
    }
    window.show();
    return app.exec();
}
