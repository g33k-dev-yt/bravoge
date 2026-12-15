#include "bravoge/project/recent_projects.h"

#include "bravoge/project/project.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QSettings>

namespace bravoge {

namespace {
const char *kKey = "recentProjects";

// QSettings is created per call on purpose: the object is cheap, and this way a
// second BravoGE instance writing the file cannot leave us with stale values.
//
// The two-argument QSettings(org, app) constructor always uses the native
// format (the registry on Windows) and ignores QSettings::setDefaultFormat, so
// the format and scope are spelled out here. The app keeps using the native
// store; tests and developer tools can point the default format at an ini file
// and never touch the real recent-projects list.
QSettings openSettings(const QString &settingsFile) {
    if (!settingsFile.isEmpty())
        return QSettings(settingsFile, QSettings::IniFormat);

    QString org = QCoreApplication::organizationName();
    QString app = QCoreApplication::applicationName();
    if (org.isEmpty()) org = QStringLiteral("Moron Bytes");
    if (app.isEmpty()) app = QStringLiteral("BravoGE");
    return QSettings(QSettings::defaultFormat(), QSettings::UserScope, org, app);
}
} // namespace

RecentProjects::RecentProjects() = default;

RecentProjects::RecentProjects(const QString &settingsFile) : m_settingsFile(settingsFile) {}

QStringList RecentProjects::rawList() const {
    QSettings s = openSettings(m_settingsFile);
    return s.value(QString::fromLatin1(kKey)).toStringList();
}

void RecentProjects::write(const QStringList &folders) {
    QSettings s = openSettings(m_settingsFile);
    s.setValue(QString::fromLatin1(kKey), folders);
    s.sync();
}

QStringList RecentProjects::list() const {
    QStringList out;
    for (const QString &raw : rawList()) {
        if (raw.trimmed().isEmpty()) continue;
        const QDir dir(raw);
        if (!QFileInfo(dir.filePath(QString::fromLatin1(Project::kManifestName))).exists())
            continue; // deleted, moved or never a project: drop silently
        const QString clean = QDir::cleanPath(dir.absolutePath());
        if (!out.contains(clean)) out << clean;
        if (out.size() >= kMaxEntries) break;
    }

    // Persist the pruned list so a missing network drive does not get re-read on
    // every start.
    if (out != rawList()) const_cast<RecentProjects *>(this)->write(out);
    return out;
}

bool RecentProjects::add(const QString &folder) {
    const QDir dir(folder);
    if (!QFileInfo(dir.filePath(QString::fromLatin1(Project::kManifestName))).exists())
        return false;

    const QString clean = QDir::cleanPath(dir.absolutePath());
    QStringList out = list();
    out.removeAll(clean);
    out.prepend(clean);
    while (out.size() > kMaxEntries) out.removeLast();
    write(out);
    return true;
}

void RecentProjects::remove(const QString &folder) {
    const QString clean = QDir::cleanPath(QDir(folder).absolutePath());
    QStringList out = list();
    out.removeAll(clean);
    write(out);
}

void RecentProjects::clear() { write({}); }

} // namespace bravoge
