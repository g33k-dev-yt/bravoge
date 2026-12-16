#include "bravoge/project/preview.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QRegularExpression>

namespace bravoge {

namespace {

bool isFile(const QString &path) {
    if (path.isEmpty()) return false;
    const QFileInfo info(path);
    return info.exists() && info.isFile();
}

QString absolute(const QString &path) { return QFileInfo(path).absoluteFilePath(); }

} // namespace

QString findBravoRuntime(const QString &appDir, const QProcessEnvironment &env,
                         QString *searched) {
    QStringList tried;

    // 1. Explicit overrides. If the user pointed at a path and it is wrong, say
    // so instead of quietly picking another copy: the preview would otherwise
    // run something the user did not choose.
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

    // 2. Beside BravoGE itself (portable layouts and a bundled runtime).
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

    // 3. The standard Bravo install locations (installer/bravo.nsi uses
    //    "$PROGRAMFILES64\Bravo").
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

    // 4. A runtime the user put on PATH.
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

QString findBravoRuntime(QString *searched) {
    return findBravoRuntime(QCoreApplication::applicationDirPath(),
                            QProcessEnvironment::systemEnvironment(), searched);
}

ParsedRuntimeLine parseBravoStderrLine(const QString &line) {
    ParsedRuntimeLine out;
    out.raw = line.trimmed();
    out.message = out.raw;
    if (out.raw.isEmpty()) return out;

    const QString prefix = QStringLiteral("Bravo:");
    if (!out.raw.startsWith(prefix)) return out;
    QString body = out.raw.mid(prefix.size()).trimmed();
    if (body.isEmpty()) return out;
    out.message = body;

    // Two shapes are accepted:
    //   0.1.1: "blad wykonania w draw(): <file>:<line>:<col> - <message>"
    //   0.1.2: "<file>:<line>:<col> - blad wykonania w draw(): <message>"
    static const QRegularExpression callWrapper(
        QStringLiteral("^blad wykonania w ([A-Za-z_][A-Za-z0-9_]*)\\(\\): (.*)$"));
    static const QRegularExpression callInner(
        QStringLiteral("^blad wykonania w ([A-Za-z_][A-Za-z0-9_]*)\\(\\): (.*)$"));
    bool inFunction = false;
    QString functionName;
    const QRegularExpressionMatch wrapper = callWrapper.match(body);
    if (wrapper.hasMatch()) {
        inFunction = true;
        functionName = wrapper.captured(1);
        body = wrapper.captured(2);
    }

    // "<file>:<line>:<col> - <message>" or with an em dash. The file part may
    // be a Windows path (drive colon, backslashes) and may contain spaces.
    static const QRegularExpression located(
        QStringLiteral("^(.*?):(\\d+):(\\d+)\\s*(?:-|\\x{2014}|\\x{2013})\\s*(.+)$"));
    const QRegularExpressionMatch match = located.match(body);
    if (!match.hasMatch()) {
        // No location: keep it as an Info line, with the wrapper unwrapped so
        // the Log tab does not repeat the "Bravo:" prefix twice.
        out.message = inFunction ? body : out.message;
        return out;
    }

    const int lineNumber = match.captured(2).toInt();
    const int columnNumber = match.captured(3).toInt();
    if (lineNumber <= 0) return out;

    QString message = match.captured(4).trimmed();
    if (!inFunction) {
        const QRegularExpressionMatch inner = callInner.match(message);
        if (inner.hasMatch()) {
            inFunction = true;
            functionName = inner.captured(1);
            message = inner.captured(2);
        }
    }

    out.kind = inFunction ? ParsedRuntimeLine::RuntimeError : ParsedRuntimeLine::Located;
    out.line = lineNumber;
    out.column = columnNumber;
    out.functionName = functionName;
    out.message = message;
    return out;
}

} // namespace bravoge
