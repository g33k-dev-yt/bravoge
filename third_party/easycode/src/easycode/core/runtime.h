#pragma once

#include <QProcessEnvironment>
#include <QString>

namespace easycode {

/// Finds the Bravo runtime (bravo.exe) that Easy-Code uses for Check and Run.
///
/// Easy-Code is not an interpreter: Check runs `bravo --check` and Run starts
/// `bravo --dev` on the script. Search order:
///
///  1. `BRAVO_RUNTIME`, then `BRAVO_EXE` - explicit overrides. When one of
///     them is set it is authoritative: if the path does not exist the search
///     stops there, so the editor never silently uses a runtime the user did
///     not choose.
///  2. The runtime path saved in Settings.
///  3. Next to EasyCode.exe: `bravo.exe`, `Bravo.exe`, `runtime/bravo.exe`,
///     `runtime/Bravo.exe`.
///  4. Standard Bravo install folders: `%ProgramFiles%\Bravo\bravo.exe`
///     (also ProgramW6432 / ProgramFiles(x86)) and
///     `%LOCALAPPDATA%\Programs\Bravo\bravo.exe`.
///  5. Any `bravo.exe` on PATH.
///
/// `searched` receives one line per place that was tried, for the Output
/// panel. Returns an empty string when no runtime was found.
QString findBravoRuntime(const QString &appDir, const QProcessEnvironment &env,
                         const QString &savedPath = QString(),
                         QString *searched = nullptr);

/// Same search using the running application's folder and the real
/// environment.
QString findBravoRuntime(const QString &savedPath = QString(),
                         QString *searched = nullptr);

} // namespace easycode
