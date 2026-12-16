#pragma once

#include <QString>
#include <QStringList>

namespace easycode {

/// True when the first argument asks for a windowless command. Only the first
/// argument counts, so `EasyCode demo.es --lint` still opens the editor.
bool isCliInvocation(const QStringList &args);

/// Runs --version, --help or --lint. `out` receives what goes to stdout and
/// `err` what goes to stderr. Exit codes:
///   0  success / no issues
///   1  --lint found at least one issue
///   2  bad arguments or an unreadable file
int runCliCommand(const QStringList &args, QString *out, QString *err);

/// The usage text printed by --help.
QString cliHelpText();

} // namespace easycode
