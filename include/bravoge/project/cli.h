#pragma once

#include <QString>
#include <QStringList>

namespace bravoge {

/// Result of a windowless command line request (--validate, --version,
/// --help). `handled` is false for a normal GUI start or unknown arguments.
struct CliResult {
    bool handled = false;
    int exitCode = 0;
    QString out; // written to stdout
    QString err; // written to stderr
};

/// `args` excludes the program name (QCoreApplication::arguments().mid(1)).
CliResult runCliCommand(const QStringList &args);

} // namespace bravoge
