#pragma once

#include <QByteArray>
#include <QMap>
#include <QString>
#include <QStringList>
#include <QVector>

#include "bravoge/project/project.h"

namespace bravoge {

/// One problem found while checking a project for export. Errors stop the
/// export; warnings are shown but do not. `file` is the package member (or
/// project file) the problem belongs to, e.g. "assets/sprites.png".
struct ValidationIssue {
    enum Severity { Error, Warning };

    Severity severity = Error;
    QString file;
    QString message;
};

struct ValidationResult {
    QVector<ValidationIssue> issues;
    QStringList packageFiles; // members the export would write, in archive order

    int errorCount() const;
    int warningCount() const;
    bool ok() const { return errorCount() == 0; }

    /// "ERROR  assets/sprites.png: message" / "WARNING ..." - one line each.
    QStringList lines() const;
};

/// Limits Bravo's ZIP reader enforces (zip_reader.h ZipLimits). The exporter
/// refuses to build a package the runtime would reject.
struct PackageLimits {
    static constexpr qint64 kMaxArchiveBytes = 64ll * 1024 * 1024;
    static constexpr qint64 kMaxTotalUncompressed = 128ll * 1024 * 1024;
    static constexpr qint64 kMaxSingleFile = 32ll * 1024 * 1024;
    static constexpr int kMaxEntries = 4096;
};

struct ZipEntry {
    QString name;
    QByteArray bytes;
};

/// True when `path` is a safe package member path by Bravo's rules
/// (isSafePackagePath in src/bravo_core/package.cpp): not empty, not
/// absolute, no backslash, no "." or ".." components.
bool isSafePackagePath(const QString &path);

/// Validates the project exactly as the export would see it. `scriptText` is
/// the script content to ship - the editor's text, which may be newer than
/// what is on disk. Assets (palette, sprites, maps, sounds) are read from the
/// project folder.
ValidationResult validateProject(const Project &project, const QString &scriptText);

struct BrvBuild {
    bool ok = false;
    QByteArray archive;
    QVector<ValidationIssue> issues;
    QStringList files;
    qint64 uncompressedBytes = 0;
    QString error; // set when packaging itself failed
};

/// Validates and builds the .brv archive bytes in memory. Nothing is built
/// when validation reports an error.
BrvBuild buildBrv(const Project &project, const QString &scriptText);

struct ExportOutcome {
    bool ok = false;
    QString packagePath;
    qint64 archiveBytes = 0;
    qint64 uncompressedBytes = 0;
    QStringList files;
    QVector<ValidationIssue> issues; // always filled: errors explain a refusal
    QString error;                   // only when writing the file failed
};

/// Validates, builds and writes the package atomically (QSaveFile) to
/// `destinationPath`. When validation has errors nothing is written and the
/// result carries the issues.
ExportOutcome exportBrv(const Project &project, const QString &scriptText,
                        const QString &destinationPath);

// ------------------------------------------------------------ ZIP writer/reader

/// Writes a plain ZIP archive (no ZIP64, no encryption, no extra fields).
/// Entries are raw-deflated (method 8) when that makes them smaller and
/// stored (method 0) otherwise. Timestamps are fixed so exporting the same
/// project twice produces byte-identical archives.
QByteArray writeZip(const QVector<ZipEntry> &entries);

/// Reads a ZIP archive written by writeZip (stored and deflate entries),
/// enforcing Bravo's limits and path rules. Used by tests and by the
/// post-export self check.
bool readZip(const QByteArray &archive, QMap<QString, QByteArray> *entries, QString *error);

} // namespace bravoge
