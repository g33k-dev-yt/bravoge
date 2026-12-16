#pragma once

#include <QString>

namespace bravoge {

/// Crash bookkeeping for BravoGE. A small "session running" marker is written
/// at startup and removed on a clean exit. If it is still there on the next
/// launch, the previous session ended unexpectedly and the caller offers the
/// crash report dialog. Explicit problems (failed exports, caught exceptions)
/// can also leave a report file next to the marker.
void setCrashStateDir(const QString &dir); // tests only: isolate the crash folder
QString crashStateDir();
QString crashMarkerPath();

/// Records that a session is running (overwrites the marker).
void beginSession(const QString &appVersion);
/// Removes the marker: the session ended normally.
void endSessionClean();
/// True when the previous session did not exit cleanly or left a report.
/// Removes the marker so the dialog is shown only once; `report` receives the
/// text to show. Returns false when there is nothing to report.
bool takePendingCrash(QString *report);

/// Writes a crash/problem report into the crash state folder.
/// Returns false and fills `error` when the file cannot be written.
bool writeCrashReport(const QString &title, const QString &details, QString *pathOut = nullptr,
                      QString *error = nullptr);

/// Installs handlers for std::terminate and fatal signals (SIGSEGV, SIGABRT,
/// SIGFPE, SIGILL) that leave a marker naming the signal, so the next start
/// can tell the user the app closed unexpectedly.
void installCrashHandlers();

} // namespace bravoge
