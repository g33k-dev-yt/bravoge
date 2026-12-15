#pragma once

#include <QProcessEnvironment>
#include <QString>
#include <QStringList>

namespace bravoge {

/// Finds the Bravo runtime (bravo.exe) that BravoGE uses for preview.
///
/// BravoGE is not an interpreter: preview launches the same bravo.exe that
/// plays .brv packages. The search order is:
///
///  1. `BRAVO_RUNTIME`, then `BRAVO_EXE` - explicit overrides. When one of them
///     is set it is authoritative: if the path does not exist, the search stops
///     there and the caller reports the bad override instead of silently using
///     some other copy.
///  2. Next to BravoGE.exe: `bravo.exe`, `Bravo.exe`, `runtime/bravo.exe`,
///     `runtime/Bravo.exe`.
///  3. The standard Bravo install location: `%ProgramFiles%\Bravo\bravo.exe`
///     (also `%ProgramW6432%`, `%ProgramFiles(x86)%`, and
///     `%LOCALAPPDATA%\Programs\Bravo\bravo.exe`).
///  4. Any `bravo.exe` on `PATH`.
///
/// Returns an empty string when no runtime was found. `searched`, when given,
/// receives one human-readable line per place that was tried, for the error
/// message in the Log panel.
QString findBravoRuntime(const QString &appDir, const QProcessEnvironment &env,
                         QString *searched = nullptr);

/// Same search using the running application's folder and the real environment.
QString findBravoRuntime(QString *searched = nullptr);

/// One line Bravo wrote to its standard error, classified.
struct ParsedRuntimeLine {
    enum Kind {
        Info,         ///< Anything else Bravo wrote (no source location).
        Located,      ///< A syntax or load error: "Bravo: <file>:<line>:<col> - <message>".
        RuntimeError, ///< An error while running a function, with its name.
    };

    Kind kind = Info;
    int line = 0;        ///< 1-based, 0 when the line carries no location
    int column = 0;      ///< 1-based, 0 when unknown
    QString functionName; ///< set for RuntimeError ("draw", "update", ...)
    QString message;      ///< text without the "Bravo:" prefix and location
    QString raw;          ///< the trimmed original line
};

/// Understands what the Bravo runtime prints on stderr.
///
/// Real examples this must keep working with:
///   Bravo: C:\Games\space\src\main.es:3:9 - oczekiwano nazwy zmiennej po let
///   Bravo: blad wykonania w draw(): C:\Games\space\src\main.es:12:5 - nieznana funkcja "paly"
///   Bravo: gra "C:\Games\space\src\main.es"
///
/// (The runtime separates a location from its message with a hyphen or an em
/// dash depending on where the error comes from; both are accepted.)
ParsedRuntimeLine parseBravoStderrLine(const QString &line);

} // namespace bravoge
