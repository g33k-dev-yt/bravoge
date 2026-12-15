#pragma once

#include <QString>
#include <QStringList>

namespace bravoge {

/// Recently opened projects, stored in QSettings.
///
/// Reading never throws and never returns a folder that is gone or broken: a
/// deleted project simply disappears from the list.
class RecentProjects {
public:
    static constexpr int kMaxEntries = 8;

    /// Production: the normal per-user settings location.
    RecentProjects();

    /// Tests and portable builds: read and write exactly this .ini file.
    explicit RecentProjects(const QString &settingsFile);

    /// Project folders, newest first, only those still holding a manifest.
    QStringList list() const;

    /// Puts `folder` first. Returns false (and writes nothing) when the folder
    /// has no `bravo.project.json`.
    bool add(const QString &folder);

    void remove(const QString &folder);
    void clear();

private:
    QStringList rawList() const;
    void write(const QStringList &folders);

    QString m_settingsFile; // empty = default QSettings location
};

} // namespace bravoge
