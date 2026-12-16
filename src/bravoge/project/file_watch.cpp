#include "bravoge/project/file_watch.h"

#include <QCryptographicHash>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>

namespace bravoge {

namespace {

void addFile(QMap<QString, QString> *map, const QString &root, const QString &relative) {
    if (relative.isEmpty()) return;
    const QString path = QDir(root).filePath(relative);
    QFileInfo info(path);
    if (!info.exists() || !info.isFile()) return;
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        map->insert(relative, QStringLiteral("unreadable"));
        return;
    }
    QCryptographicHash hash(QCryptographicHash::Sha1);
    hash.addData(&f);
    map->insert(relative, QStringLiteral("%1:%2")
                              .arg(QString::fromLatin1(hash.result().toHex()))
                              .arg(info.size()));
}

void addDirectory(QMap<QString, QString> *map, const QString &root, const QString &subdir,
                  const QString &suffix) {
    const QDir dir(QDir(root).filePath(subdir));
    if (!dir.exists()) return;
    QDirIterator it(dir.absolutePath(), QDir::Files | QDir::NoDotAndDotDot);
    while (it.hasNext()) {
        const QString path = it.next();
        if (!path.endsWith(suffix, Qt::CaseInsensitive)) continue;
        addFile(map, root, QDir(root).relativeFilePath(path));
    }
}

} // namespace

QMap<QString, QString> fingerprintProject(const Project &project) {
    QMap<QString, QString> map;
    if (!project.isOpen()) return map;
    const QString root = project.rootPath;
    addFile(&map, root, QString::fromLatin1(Project::kManifestName));
    addFile(&map, root, project.entryPath);
    addFile(&map, root, project.palettePath);
    addFile(&map, root, QStringLiteral("objects.json"));
    addFile(&map, root, QStringLiteral("rooms.json"));
    addFile(&map, root, QStringLiteral("ui.json"));
    addFile(&map, root, QStringLiteral("world3d.json"));
    addFile(&map, root, QStringLiteral("assets/sprites.png"));
    addFile(&map, root, QStringLiteral("assets/sprites.json"));
    addDirectory(&map, root, QStringLiteral("scripts"), QStringLiteral(".es"));
    addDirectory(&map, root, QStringLiteral("assets/maps"), QStringLiteral(".json"));
    addDirectory(&map, root, QStringLiteral("assets/audio"), QStringLiteral(".wav"));
    return map;
}

QStringList diffFingerprints(const QMap<QString, QString> &before,
                             const QMap<QString, QString> &after) {
    QStringList out;
    for (auto it = after.cbegin(); it != after.cend(); ++it) {
        const auto old = before.constFind(it.key());
        if (old == before.cend())
            out << QStringLiteral("added: %1").arg(it.key());
        else if (old.value() != it.value())
            out << QStringLiteral("changed: %1").arg(it.key());
    }
    for (auto it = before.cbegin(); it != before.cend(); ++it) {
        if (!after.contains(it.key()))
            out << QStringLiteral("removed: %1").arg(it.key());
    }
    out.sort();
    return out;
}

} // namespace bravoge
