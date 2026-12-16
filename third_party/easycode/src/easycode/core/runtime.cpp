#include "core/runtime.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>

namespace easycode {

namespace {

bool isFile(const QString &path) {
    if (path.isEmpty()) return false;
    const QFileInfo info(path);
    return info.exists() && info.isFile();
}

QString absolute(const QString &path) { return QFileInfo(path).absoluteFilePath(); }

} // namespace

QString findBravoRuntime(const QString &appDir, const QProcessEnvironment &env,
                         const QString &savedPath, QString *searched) {
    QStringList tried;

    // 1. Explicit overrides are authoritative.
    for (const char *variable : {"BRAVO_RUNTIME", "BRAVO_EXE"}) {
        const QString key = QString::fromLatin1(variable);
        const QString value = env.value(key).trimmed();
        if (value.isEmpty()) continue;
        const QString candidate = QDir::cleanPath(value);
        if (isFile(candidate)) {
            if (searched) *searched = QStringLiteral("%1=%2").arg(key, value);
            return absolute(candidate);
        }
        tried << QStringLiteral("%1=%2 (not found)").arg(key, value);
        if (searched) *searched = tried.join(QLatin1Char('\n'));
        return QString();
    }

    // 2. The path chosen in Settings (only used when it still exists).
    if (!savedPath.trimmed().isEmpty()) {
        const QString candidate = QDir::cleanPath(savedPath.trimmed());
        tried << candidate;
        if (isFile(candidate)) {
            if (searched) *searched = tried.join(QLatin1Char('\n'));
            return absolute(candidate);
        }
    }

    // 3. Beside EasyCode.exe (portable layouts and a bundled runtime).
    if (!appDir.isEmpty()) {
        for (const QString &relative :
             {QStringLiteral("bravo.exe"), QStringLiteral("Bravo.exe"),
              QStringLiteral("runtime/bravo.exe"), QStringLiteral("runtime/Bravo.exe")}) {
            const QString candidate = QDir(appDir).filePath(relative);
            tried << candidate;
            if (isFile(candidate)) {
                if (searched) *searched = tried.join(QLatin1Char('\n'));
                return absolute(candidate);
            }
        }
    }

    // 4. The standard Bravo install locations.
    const QStringList installBases = {
        env.value(QStringLiteral("ProgramFiles")),
        env.value(QStringLiteral("ProgramW6432")),
        env.value(QStringLiteral("ProgramFiles(x86)")),
    };
    for (const QString &base : installBases) {
        if (base.isEmpty()) continue;
        for (const QString &name : {QStringLiteral("bravo.exe"), QStringLiteral("Bravo.exe")}) {
            const QString candidate = QDir(base).filePath(QStringLiteral("Bravo/") + name);
            tried << candidate;
            if (isFile(candidate)) {
                if (searched) *searched = tried.join(QLatin1Char('\n'));
                return absolute(candidate);
            }
        }
    }
    const QString localAppData = env.value(QStringLiteral("LOCALAPPDATA"));
    if (!localAppData.isEmpty()) {
        const QString candidate =
            QDir(localAppData).filePath(QStringLiteral("Programs/Bravo/bravo.exe"));
        tried << candidate;
        if (isFile(candidate)) {
            if (searched) *searched = tried.join(QLatin1Char('\n'));
            return absolute(candidate);
        }
    }

    // 5. A runtime the user put on PATH.
    const QString pathVar = env.value(QStringLiteral("PATH"));
    for (const QString &dir : pathVar.split(QLatin1Char(';'), Qt::SkipEmptyParts)) {
        const QString candidate = QDir(dir.trimmed()).filePath(QStringLiteral("bravo.exe"));
        if (candidate.isEmpty()) continue;
        if (isFile(candidate)) {
            if (searched) *searched = tried.join(QLatin1Char('\n'));
            return absolute(candidate);
        }
    }
    tried << QStringLiteral("bravo.exe on PATH");

    if (searched) *searched = tried.join(QLatin1Char('\n'));
    return QString();
}

QString findBravoRuntime(const QString &savedPath, QString *searched) {
    return findBravoRuntime(QCoreApplication::applicationDirPath(),
                            QProcessEnvironment::systemEnvironment(), savedPath, searched);
}

} // namespace easycode
