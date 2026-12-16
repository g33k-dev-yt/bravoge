#include "core/cli.h"

#include "core/lint.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>

namespace easycode {

bool isCliInvocation(const QStringList &args) {
    if (args.isEmpty()) return false;
    const QString first = args.first();
    return first == QLatin1String("--version") || first == QLatin1String("-v") ||
           first == QLatin1String("--help") || first == QLatin1String("-h") ||
           first == QLatin1String("/?") || first == QLatin1String("--lint");
}

QString cliHelpText() {
    return QStringLiteral(
        "Easy-Code %1 - EasyScript editor, a Moron Bytes Game Studio Product\n"
        "\n"
        "Usage:\n"
        "  EasyCode [file.es]          open the editor (optionally with a script)\n"
        "  EasyCode --lint <file.es>   check a script without opening a window\n"
        "  EasyCode --version          print the version and exit\n"
        "  EasyCode --help             print this text and exit\n"
        "\n"
        "--lint exit codes: 0 = no issues, 1 = issues found, 2 = bad arguments or unreadable file.\n"
        "Check and Run inside the editor use the real Bravo runtime (bravo.exe);\n"
        "set BRAVO_RUNTIME, BRAVO_EXE or the path in Settings if it is not found.\n")
        .arg(QString::fromLatin1(EASYCODE_VERSION));
}

int runCliCommand(const QStringList &args, QString *out, QString *err) {
    auto emitOut = [&](const QString &text) {
        if (out) *out += text;
    };
    auto emitErr = [&](const QString &text) {
        if (err) *err += text;
    };

    const QString first = args.isEmpty() ? QString() : args.first();

    if (first == QLatin1String("--version") || first == QLatin1String("-v")) {
        emitOut(QStringLiteral("Easy-Code %1\n").arg(QString::fromLatin1(EASYCODE_VERSION)));
        return 0;
    }
    if (first == QLatin1String("--help") || first == QLatin1String("-h") ||
        first == QLatin1String("/?")) {
        emitOut(cliHelpText());
        return 0;
    }
    if (first == QLatin1String("--lint")) {
        if (args.size() < 2) {
            emitErr(QStringLiteral(
                "Easy-Code lint: missing path. Usage: EasyCode --lint <file.es>\n"));
            return 2;
        }
        const QString path = args.at(1);
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly)) {
            emitErr(QStringLiteral("Easy-Code lint: cannot read \"%1\" (%2).\n")
                        .arg(QDir::toNativeSeparators(path), file.errorString()));
            return 2;
        }
        const QString source = QString::fromUtf8(file.readAll());
        const QVector<Diagnostic> diagnostics = lintEasyScript(source);
        const QString shown = QDir::toNativeSeparators(path);
        if (diagnostics.isEmpty()) {
            emitOut(QStringLiteral("OK: no issues in \"%1\".\n").arg(shown));
            return 0;
        }
        QString text;
        int errors = 0;
        int warnings = 0;
        for (const Diagnostic &d : diagnostics) {
            const QString severity = d.severity == Diagnostic::Error ? QStringLiteral("error")
                                                                     : QStringLiteral("warning");
            if (d.severity == Diagnostic::Error)
                ++errors;
            else
                ++warnings;
            text += QStringLiteral("%1:%2:%3: %4: %5").arg(shown).arg(d.line).arg(d.column).arg(severity, d.message);
            if (!d.suggestion.isEmpty()) text += QLatin1Char(' ') + d.suggestion;
            text += QLatin1Char('\n');
        }
        text += QStringLiteral("%1 issue(s) in \"%2\" (%3 error(s), %4 warning(s)).\n")
                    .arg(diagnostics.size())
                    .arg(shown)
                    .arg(errors)
                    .arg(warnings);
        emitOut(text);
        return 1;
    }

    emitErr(QStringLiteral("Easy-Code: unknown command. Run EasyCode --help.\n"));
    return 2;
}

} // namespace easycode
