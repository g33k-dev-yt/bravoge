#include "bravoge/project/crash_log.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStandardPaths>
#include <QTextStream>

#include <csignal>
#include <cstdio>
#include <string>
#include <cstdlib>
#include <exception>

namespace bravoge {

namespace {

QString markerPathOverride;

QString defaultStateDir() {
    QString base = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if (base.isEmpty()) base = QDir::tempPath();
    return QDir(base).filePath(QStringLiteral("crash"));
}

void writeMarker(const QByteArray &bytes) {
    QDir().mkpath(crashStateDir());
    QFile f(crashMarkerPath());
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        f.write(bytes);
        f.flush();
    }
}

void fatalSignalHandler(int sig) {
    // Async-signal-friendly: QString/QFile are not safe here, use stdio.
    const QString dir = crashStateDir();
    const QByteArray path = QDir(dir).filePath(QStringLiteral("session.marker")).toLocal8Bit();
    FILE *f = std::fopen(path.constData(), "wb");
    if (f) {
        std::fputs("CRASH\nsignal=", f);
        std::fputs(std::to_string(sig).c_str(), f);
        std::fputs("\n", f);
        std::fclose(f);
    }
    std::_Exit(3);
}

void onTerminate() {
    writeMarker("CRASH\nreason=std::terminate\n");
    std::abort();
}

} // namespace

void setCrashStateDir(const QString &dir) { markerPathOverride = dir; }

QString crashStateDir() {
    if (!markerPathOverride.isEmpty()) return markerPathOverride;
    return defaultStateDir();
}

QString crashMarkerPath() { return QDir(crashStateDir()).filePath(QStringLiteral("session.marker")); }

void beginSession(const QString &appVersion) {
    QDir().mkpath(crashStateDir());
    const QString text =
        QStringLiteral("RUNNING\nversion=%1\nstarted=%2\npid=%3\n")
            .arg(appVersion, QDateTime::currentDateTimeUtc().toString(Qt::ISODate))
            .arg(QCoreApplication::applicationPid());
    QFile f(crashMarkerPath());
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        f.write(text.toUtf8());
        f.flush();
    }
}

void endSessionClean() {
    if (QFileInfo::exists(crashMarkerPath())) QFile::remove(crashMarkerPath());
    const QString report = QDir(crashStateDir()).filePath(QStringLiteral("last-report.txt"));
    if (QFileInfo::exists(report)) QFile::remove(report);
}

bool takePendingCrash(QString *report) {
    const QString marker = crashMarkerPath();
    if (!QFileInfo::exists(marker)) return false;
    QFile mf(marker);
    QString markerText;
    if (mf.open(QIODevice::ReadOnly)) markerText = QString::fromUtf8(mf.readAll());
    mf.close();
    QFile::remove(marker);

    QString text;
    const QString reportFile = QDir(crashStateDir()).filePath(QStringLiteral("last-report.txt"));
    QFile rf(reportFile);
    if (rf.open(QIODevice::ReadOnly)) {
        text = QString::fromUtf8(rf.readAll());
        rf.close();
        QFile::remove(reportFile);
    }
    if (text.trimmed().isEmpty() && markerText.contains(QStringLiteral("CRASH"))) {
        text = QStringLiteral("BravoGE closed unexpectedly during its last run.\n") + markerText;
    }
    if (text.trimmed().isEmpty()) return false;
    if (report) *report = text;
    return true;
}

bool writeCrashReport(const QString &title, const QString &details, QString *pathOut,
                      QString *error) {
    QDir().mkpath(crashStateDir());
    const QString stamp = QDateTime::currentDateTimeUtc().toString(QStringLiteral("yyyyMMdd-HHmmss"));
    const QString path = QDir(crashStateDir()).filePath(QStringLiteral("report-%1.txt").arg(stamp));
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        if (error) *error = QStringLiteral("Cannot write the crash report to %1.").arg(path);
        return false;
    }
    QTextStream out(&f);
    out << "BravoGE crash report\n";
    out << "Time: " << QDateTime::currentDateTimeUtc().toString(Qt::ISODate) << "\n";
    out << "Version: " << QCoreApplication::applicationVersion() << "\n";
    out << "Title: " << title << "\n\n";
    out << details << "\n";
    f.close();
    if (pathOut) *pathOut = path;
    return true;
}

void installCrashHandlers() {
    std::set_terminate(onTerminate);
    std::signal(SIGSEGV, fatalSignalHandler);
    std::signal(SIGABRT, fatalSignalHandler);
    std::signal(SIGFPE, fatalSignalHandler);
    std::signal(SIGILL, fatalSignalHandler);
}

} // namespace bravoge
