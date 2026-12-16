#pragma once

#include <QMap>
#include <QString>
#include <QStringList>

#include "bravoge/project/project.h"

namespace bravoge {

/// Fingerprints of every file BravoGE reads for a project: relative path ->
/// "sha1:size". A content hash is used instead of a timestamp so an external
/// editor that writes and renames within the same second is still noticed.
QMap<QString, QString> fingerprintProject(const Project &project);

/// Lists what changed between two fingerprints: "changed: <path>",
/// "added: <path>", "removed: <path>", sorted.
QStringList diffFingerprints(const QMap<QString, QString> &before,
                             const QMap<QString, QString> &after);

} // namespace bravoge
