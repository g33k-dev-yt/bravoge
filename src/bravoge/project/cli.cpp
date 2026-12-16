#include "bravoge/project/cli.h"

#include "bravoge/project/package.h"
#include "bravoge/project/project.h"

#include <QFileInfo>

namespace bravoge {

namespace {

CliResult helpResult() {
    CliResult r;
    r.handled = true;
    r.out = QStringLiteral(
        "BravoGE %1 - a Moron Bytes Game Studio product\n"
        "\n"
        "Usage:\n"
        "  BravoGE                     open the editor\n"
        "  BravoGE <project folder>    open a project\n"
        "  BravoGE --validate <path>   check a project or bravo.project.json without a window\n"
        "  BravoGE --scale <100|125|150>  interface scale for this run\n"
        "  BravoGE --version           print the version\n"
        "  BravoGE --help              this text\n"
        "\n"
        "Exit codes for --validate: 0 = no errors, 1 = errors found, 2 = bad arguments.\n")
                .arg(QString::fromLatin1(BRAVOGE_VERSION));
    return r;
}

CliResult validateProjectPath(const QString &path) {
    CliResult r;
    r.handled = true;
    const QFileInfo info(path);
    if (path.trimmed().isEmpty() || !info.exists()) {
        r.exitCode = 2;
        r.err = QStringLiteral("BravoGE validate: \"%1\" does not exist.\n").arg(path);
        return r;
    }
    const ProjectStore::Result opened =
        info.suffix().compare(QStringLiteral("json"), Qt::CaseInsensitive) == 0
            ? ProjectStore::openManifest(info.absoluteFilePath())
            : ProjectStore::open(info.absoluteFilePath());
    if (!opened.ok) {
        r.exitCode = 1;
        r.err = QStringLiteral("BravoGE validate: %1\n").arg(opened.error);
        for (const QString &d : opened.details) r.err += d + QLatin1Char('\n');
        return r;
    }
    const Project &project = opened.project;
    QString script;
    QString scriptError;
    if (!ProjectStore::readScript(project, &script, &scriptError)) {
        r.exitCode = 1;
        r.err = QStringLiteral("BravoGE validate: %1\n").arg(scriptError);
        return r;
    }
    const ValidationResult result = validateProject(project, script);
    r.out = QStringLiteral("BravoGE validate: %1 (%2)\n")
                .arg(project.name, project.rootPath);
    const QStringList lines = result.lines();
    for (const QString &line : lines) r.out += line + QLatin1Char('\n');
    if (result.ok()) {
        r.out += QStringLiteral("OK: no errors, %1 warning(s), %2 file(s) would be packaged.\n")
                     .arg(result.warningCount())
                     .arg(result.packageFiles.size());
        r.exitCode = 0;
    } else {
        r.out += QStringLiteral("FAILED: %1 error(s), %2 warning(s).\n")
                     .arg(result.errorCount())
                     .arg(result.warningCount());
        r.exitCode = 1;
    }
    return r;
}

} // namespace

CliResult runCliCommand(const QStringList &args) {
    CliResult r;
    if (args.isEmpty()) return r;
    const QString first = args.first();
    if (first == QLatin1String("--version") || first == QLatin1String("-v")) {
        r.handled = true;
        r.out = QStringLiteral("BravoGE %1\n").arg(QString::fromLatin1(BRAVOGE_VERSION));
        return r;
    }
    if (first == QLatin1String("--help") || first == QLatin1String("-h") ||
        first == QLatin1String("/?")) {
        return helpResult();
    }
    if (first == QLatin1String("--validate")) {
        if (args.size() < 2) {
            r.handled = true;
            r.exitCode = 2;
            r.err = QStringLiteral("BravoGE validate: missing path. Usage: BravoGE --validate "
                                   "<project folder or bravo.project.json>\n");
            return r;
        }
        return validateProjectPath(args.at(1));
    }
    if (first == QLatin1String("--scale")) {
        // Handled by main.cpp before Qt starts; not a windowless command.
        return r;
    }
    return r;
}

} // namespace bravoge
