#include <QApplication>
#include <QIcon>
#include <QTimer>

#include "bravoge/ui/theme.h"
#include "ui/main_window.h"

int main(int argc, char **argv) {
    QApplication app(argc, argv);

    QCoreApplication::setOrganizationName(QStringLiteral("Moron Bytes"));
    QCoreApplication::setOrganizationDomain(QStringLiteral("moronbytes.dev"));
    QCoreApplication::setApplicationName(QStringLiteral("BravoGE"));
    QCoreApplication::setApplicationVersion(QString::fromLatin1(BRAVOGE_VERSION));

    bravoge::Theme::apply(app);

    // The logo lives next to the exe after the build copies assets; a missing
    // file only costs the icon, so failure is silent on purpose.
    const QString assets = bravoge::Theme::assetsDirectory();
    if (!assets.isEmpty())
        app.setWindowIcon(QIcon(assets + QStringLiteral("/branding/logo.png")));

    bravoge::MainWindow window;
    window.show();

    // Opening a project from the shell is handy for shortcuts and for testing
    // the start screen's "open" path without clicking.
    const QStringList args = QCoreApplication::arguments();
    if (args.size() > 1) {
        const QString target = args.at(1);
        QTimer::singleShot(0, &window, [&window, target] { window.openProjectAt(target); });
    }

    return app.exec();
}
