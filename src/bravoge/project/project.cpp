#include "bravoge/project/project.h"

#include "bravoge/project/assets.h"
#include "bravoge/project/template_writer.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSet>

namespace bravoge {

namespace {

QString readText(const QString &path, QString *error) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        if (error) *error = QStringLiteral("Cannot open %1: %2")
                                .arg(path, f.errorString());
        return QString();
    }
    return QString::fromUtf8(f.readAll());
}

// QSaveFile writes to a temporary file and renames on commit, so a crash or a
// full disk never leaves a truncated `bravo.project.json` behind.
bool writeText(const QString &path, const QString &text, QString *error) {
    QDir().mkpath(QFileInfo(path).absolutePath());
    QSaveFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        if (error) *error = QStringLiteral("Cannot write %1: %2")
                                .arg(path, f.errorString());
        return false;
    }
    const QByteArray bytes = text.toUtf8();
    if (f.write(bytes) != bytes.size()) {
        if (error) *error = QStringLiteral("Writing %1 was interrupted.").arg(path);
        f.cancelWriting();
        return false;
    }
    if (!f.commit()) {
        if (error) *error = QStringLiteral("Cannot finish writing %1: %2")
                                .arg(path, f.errorString());
        return false;
    }
    return true;
}

} // namespace

// ---------------------------------------------------------------------- palette

Palette Palette::defaultPalette() {
    // Index order matters: the first 16 entries are the Bravo brand colours and
    // match runtime palette indices 0..15.
    static const char *kHex[] = {
        "#171A21", // 0  background
        "#F1EBDD", // 1  cream
        "#B7F34C", // 2  lime
        "#FF5C8D", // 3  pink
        "#3B82F6", // 4  blue
        "#F59E0B", // 5  orange
        "#22C55E", // 6  green
        "#A855F7", // 7  purple
        "#EF4444", // 8  red
        "#14B8A6", // 9  teal
        "#E8B41C", // 10 yellow
        "#EC4899", // 11 magenta
        "#6B7280", // 12 grey
        "#0F172A", // 13 near-black blue
        "#FFFFFF", // 14 white
        "#000000", // 15 black
    };
    Palette p;
    for (const char *hex : kHex) p.colors.append(QColor(QString::fromLatin1(hex)));
    return p;
}

Palette Palette::load(const QString &path, QString *error) {
    const QString text = readText(path, error);
    if (text.isEmpty() && error && !error->isEmpty()) return Palette();

    QJsonParseError perr{};
    const QJsonDocument doc = QJsonDocument::fromJson(text.toUtf8(), &perr);
    if (perr.error != QJsonParseError::NoError) {
        if (error)
            *error = QStringLiteral("Palette %1 is not valid JSON (offset %2): %3")
                         .arg(path)
                         .arg(perr.offset)
                         .arg(perr.errorString());
        return Palette();
    }

    // Accept both a bare array and {"colors": [...]} so hand-written palettes
    // keep working.
    QJsonArray arr;
    if (doc.isArray()) {
        arr = doc.array();
    } else if (doc.isObject() && doc.object().value(QStringLiteral("colors")).isArray()) {
        arr = doc.object().value(QStringLiteral("colors")).toArray();
    } else {
        if (error)
            *error = QStringLiteral("Palette %1 must be an array of colours or an object with a \"colors\" array.")
                         .arg(path);
        return Palette();
    }

    Palette p;
    for (int i = 0; i < arr.size(); ++i) {
        const QString hex = arr.at(i).toString().trimmed();
        const QColor c(hex);
        if (!c.isValid()) {
            if (error)
                *error = QStringLiteral("Palette %1: colour %2 (\"%3\") is not valid.")
                             .arg(path)
                             .arg(i)
                             .arg(hex);
            return Palette();
        }
        p.colors.append(c);
    }

    QString reason;
    if (!p.isValid(&reason)) {
        if (error) *error = QStringLiteral("Palette %1: %2").arg(path, reason);
        return Palette();
    }
    return p;
}

bool Palette::save(const QString &path, QString *error) const {
    QString reason;
    if (!isValid(&reason)) {
        if (error) *error = reason;
        return false;
    }
    QJsonArray arr;
    for (const QColor &c : colors) arr.append(c.name(QColor::HexRgb).toUpper());
    return writeText(path,
                     QString::fromUtf8(QJsonDocument(arr).toJson(QJsonDocument::Indented)),
                     error);
}

bool Palette::isValid(QString *reason) const {
    if (colors.size() < kMinColors || colors.size() > kMaxColors) {
        if (reason)
            *reason = QStringLiteral("A palette needs between %1 and %2 colours (this one has %3).")
                          .arg(kMinColors)
                          .arg(kMaxColors)
                          .arg(colors.size());
        return false;
    }
    for (int i = 0; i < colors.size(); ++i) {
        if (!colors.at(i).isValid()) {
            if (reason) *reason = QStringLiteral("Colour %1 in the palette is not valid.").arg(i);
            return false;
        }
    }
    return true;
}

// --------------------------------------------------------------------- manifest

QString Project::manifestPath() const {
    if (rootPath.isEmpty()) return QString();
    return QDir(rootPath).filePath(QString::fromLatin1(kManifestName));
}

QString Project::entryAbsolutePath() const { return resolveInside(entryPath); }

QString Project::paletteAbsolutePath() const { return resolveInside(palettePath); }

QString Project::exportDirectoryAbsolute() const {
    return resolveInside(exportDir.isEmpty() ? QStringLiteral("exports") : exportDir);
}

QString Project::exportPackagePath() const {
    const QString dir = exportDirectoryAbsolute();
    if (dir.isEmpty()) return QString();
    const QString file = packageName.isEmpty() ? slug + QStringLiteral(".brv") : packageName;
    return QDir(dir).filePath(file);
}

bool Project::validatePackageName(const QString &fileName, QString *reason) {
    auto fail = [&](const QString &message) {
        if (reason) *reason = message;
        return false;
    };
    if (fileName.isEmpty()) return fail(QStringLiteral("The package file name cannot be empty."));
    if (fileName.size() > 96) return fail(QStringLiteral("The package file name can have at most 96 characters."));
    if (fileName.contains(QLatin1Char('/')) || fileName.contains(QLatin1Char('\\')) ||
        fileName.contains(QLatin1Char(':')) || fileName.contains(QLatin1String("..")))
        return fail(QStringLiteral("\"%1\" must be a plain file name without folders (for example \"my-game.brv\").")
                        .arg(fileName));
    static const QRegularExpression bad(QStringLiteral("[*?\"<>|\\x00-\\x1F]"));
    if (fileName.contains(bad))
        return fail(QStringLiteral("\"%1\" contains characters that are not allowed in file names.").arg(fileName));
    if (!fileName.endsWith(QStringLiteral(".brv"), Qt::CaseInsensitive))
        return fail(QStringLiteral("\"%1\" must end with \".brv\".").arg(fileName));
    if (fileName.size() <= 4) return fail(QStringLiteral("The package needs a name before \".brv\"."));
    return true;
}

QString Project::resolveInside(const QString &relative) const {
    if (rootPath.isEmpty() || relative.isEmpty()) return QString();
    const QDir root(rootPath);
    const QString absolute = QDir::cleanPath(root.absoluteFilePath(relative));
    const QString rootAbs = QDir::cleanPath(root.absolutePath());
    // Reject "../../etc/passwd" and absolute paths: a manifest must not reach
    // outside its own folder.
    if (absolute != rootAbs &&
        !absolute.startsWith(rootAbs + QLatin1Char('/'))) {
        return QString();
    }
    return absolute;
}

void Project::setPaths(const QString &root) {
    rootPath = QDir::cleanPath(QDir(root).absolutePath());
}

bool Project::validateName(const QString &name, QString *reason) {
    const QString trimmed = name.trimmed();
    if (trimmed.isEmpty()) {
        if (reason) *reason = QStringLiteral("The game name cannot be empty.");
        return false;
    }
    if (trimmed.size() > 64) {
        if (reason) *reason = QStringLiteral("The game name can have at most 64 characters.");
        return false;
    }
    static const QRegularExpression bad(QStringLiteral("[\\\\/:*?\"<>|\\x00-\\x1F]"));
    if (trimmed.contains(bad)) {
        if (reason)
            *reason = QStringLiteral("The name cannot contain any of \\ / : * ? \" < > |.");
        return false;
    }
    if (trimmed.endsWith(QLatin1Char('.')) || trimmed.endsWith(QLatin1Char(' '))) {
        if (reason) *reason = QStringLiteral("The name cannot end with a dot or a space.");
        return false;
    }
    return true;
}

QString Project::slugify(const QString &name) {
    QString out;
    out.reserve(name.size());
    bool lastDash = false;
    for (const QChar ch : name.toLower().trimmed()) {
        const bool alnum = (ch >= QLatin1Char('a') && ch <= QLatin1Char('z')) ||
                           (ch >= QLatin1Char('0') && ch <= QLatin1Char('9'));
        if (alnum) {
            out.append(ch);
            lastDash = false;
        } else if (!lastDash) {
            out.append(QLatin1Char('-'));
            lastDash = true;
        }
    }
    while (out.endsWith(QLatin1Char('-'))) out.chop(1);
    while (out.startsWith(QLatin1Char('-'))) out.remove(0, 1);
    if (out.isEmpty()) out = QStringLiteral("my-game");
    if (out.size() > 48) {
        out.truncate(48);
        while (out.endsWith(QLatin1Char('-'))) out.chop(1);
    }
    return out;
}

bool Project::load(const QString &path, QString *error) {
    const QString text = readText(path, error);
    if (text.isEmpty() && error && !error->isEmpty()) return false;

    QJsonParseError perr{};
    const QJsonDocument doc = QJsonDocument::fromJson(text.toUtf8(), &perr);
    if (perr.error != QJsonParseError::NoError) {
        if (error)
            *error = QStringLiteral("%1 is not valid JSON (offset %2): %3")
                         .arg(QFileInfo(path).fileName())
                         .arg(perr.offset)
                         .arg(perr.errorString());
        return false;
    }
    if (!doc.isObject()) {
        if (error)
            *error = QStringLiteral("%1 does not contain a project object.")
                         .arg(QFileInfo(path).fileName());
        return false;
    }

    const QJsonObject o = doc.object();
    const QString format = o.value(QStringLiteral("format")).toString();
    if (format != QString::fromLatin1(kFormatId)) {
        if (error)
            *error = QStringLiteral("\"%1\" is not a BravoGE project file (field format = \"%2\").")
                         .arg(QFileInfo(path).fileName(), format);
        return false;
    }

    const int version = o.value(QStringLiteral("format_version")).toInt(-1);
    if (version <= 0) {
        if (error) *error = QStringLiteral("Missing or invalid format_version field.");
        return false;
    }
    if (version > kFormatVersion) {
        if (error)
            *error = QStringLiteral(
                         "The project uses format version %1, but this BravoGE understands %2. "
                         "Update BravoGE.")
                         .arg(version)
                         .arg(kFormatVersion);
        return false;
    }

    const QString projectName = o.value(QStringLiteral("name")).toString().trimmed();
    QString nameReason;
    if (!validateName(projectName, &nameReason)) {
        if (error) *error = QStringLiteral("Field name: %1").arg(nameReason);
        return false;
    }

    const QString entry = o.value(QStringLiteral("entry")).toString();
    if (entry.isEmpty()) {
        if (error) *error = QStringLiteral("Missing entry field (path to the game script).");
        return false;
    }

    const QJsonObject assetsObj = o.value(QStringLiteral("assets")).toObject();
    QString palette = assetsObj.value(QStringLiteral("palette")).toString();
    if (palette.isEmpty()) palette = QStringLiteral("assets/palette.json");

    const QJsonObject exportObj = o.value(QStringLiteral("export")).toObject();
    QString exportDirText = exportObj.value(QStringLiteral("dir")).toString().trimmed();
    if (exportDirText.isEmpty()) exportDirText = QStringLiteral("exports");
    QString packageText = exportObj.value(QStringLiteral("package")).toString().trimmed();

    Project loaded;
    loaded.setPaths(QFileInfo(path).absolutePath());
    loaded.name = projectName;
    QString projectSlug = o.value(QStringLiteral("slug")).toString().trimmed();
    if (projectSlug.isEmpty()) projectSlug = slugify(projectName);
    loaded.slug = projectSlug;
    loaded.created = QDateTime::fromString(o.value(QStringLiteral("created")).toString(),
                                           Qt::ISODate);
    loaded.entryPath = QDir::fromNativeSeparators(entry);
    loaded.palettePath = QDir::fromNativeSeparators(palette);
    loaded.exportDir = QDir::fromNativeSeparators(exportDirText);
    if (packageText.isEmpty()) packageText = loaded.slug + QStringLiteral(".brv");
    loaded.packageName = packageText;
    loaded.formatVersion = version;

    // The manifest must point at real files inside the project; otherwise the
    // editor would open a project it cannot save or edit.
    if (loaded.resolveInside(loaded.entryPath).isEmpty()) {
        if (error)
            *error = QStringLiteral("Field entry (\"%1\") points outside the project folder.")
                         .arg(entry);
        return false;
    }
    if (!QFileInfo::exists(loaded.entryAbsolutePath())) {
        if (error)
            *error = QStringLiteral("Script file %1 is missing from the project folder.").arg(entry);
        return false;
    }
    if (loaded.resolveInside(loaded.palettePath).isEmpty()) {
        if (error)
            *error = QStringLiteral("Field assets.palette (\"%1\") points outside the project folder.")
                         .arg(palette);
        return false;
    }
    if (!QFileInfo::exists(loaded.paletteAbsolutePath())) {
        if (error)
            *error = QStringLiteral("Palette file %1 is missing from the project folder.").arg(palette);
        return false;
    }
    if (loaded.resolveInside(loaded.exportDir).isEmpty()) {
        if (error)
            *error = QStringLiteral("Field export.dir (\"%1\") points outside the project folder.")
                         .arg(exportDirText);
        return false;
    }
    QString packageReason;
    if (!validatePackageName(loaded.packageName, &packageReason)) {
        if (error) *error = QStringLiteral("Field export.package: %1").arg(packageReason);
        return false;
    }

    *this = loaded;
    return true;
}

bool Project::save(QString *error) const {
    if (!isOpen()) {
        if (error) *error = QStringLiteral("There is no open project.");
        return false;
    }

    QJsonObject engine;
    engine.insert(QStringLiteral("target"), QStringLiteral("bravo"));
    engine.insert(QStringLiteral("easy_script"), 1);
    QJsonObject screen;
    screen.insert(QStringLiteral("width"), 160);
    screen.insert(QStringLiteral("height"), 120);
    engine.insert(QStringLiteral("screen"), screen);

    QJsonObject assets;
    assets.insert(QStringLiteral("palette"), palettePath);
    assets.insert(QStringLiteral("sprites_dir"), QStringLiteral("assets/sprites"));

    const QString exportFolder = exportDir.isEmpty() ? QStringLiteral("exports") : exportDir;
    const QString packageFile = packageName.isEmpty() ? slug + QStringLiteral(".brv") : packageName;
    QJsonObject exportCfg;
    exportCfg.insert(QStringLiteral("dir"), exportFolder);
    exportCfg.insert(QStringLiteral("package"), packageFile);

    QJsonObject root;
    root.insert(QStringLiteral("format"), QString::fromLatin1(kFormatId));
    root.insert(QStringLiteral("format_version"), kFormatVersion);
    root.insert(QStringLiteral("name"), name);
    root.insert(QStringLiteral("slug"), slug);
    root.insert(QStringLiteral("created"),
                (created.isValid() ? created : QDateTime::currentDateTimeUtc())
                    .toString(Qt::ISODate));
    root.insert(QStringLiteral("engine"), engine);
    root.insert(QStringLiteral("entry"), entryPath);
    root.insert(QStringLiteral("assets"), assets);
    root.insert(QStringLiteral("export"), exportCfg);

    return writeText(manifestPath(),
                     QString::fromUtf8(QJsonDocument(root).toJson(QJsonDocument::Indented)),
                     error);
}

// ------------------------------------------------------------------ create/open

namespace {

ProjectStore::Result failure(const QString &errorText) {
    ProjectStore::Result r;
    r.ok = false;
    r.error = errorText;
    return r;
}

} // namespace

QStringList ProjectStore::existingProjectFiles(const QString &folder) {
    QStringList found;
    const QDir dir(folder);
    static const char *kNames[] = {"bravo.project.json", "src/main.es", "assets/palette.json"};
    for (const char *n : kNames) {
        if (QFileInfo::exists(dir.filePath(QString::fromLatin1(n))))
            found << QString::fromLatin1(n);
    }
    return found;
}

ProjectStore::Result ProjectStore::create(const QString &folder, const QString &name,
                                          const QString &templateId) {
    QString reason;
    if (!Project::validateName(name, &reason)) return failure(reason);
    if (folder.trimmed().isEmpty()) return failure(QStringLiteral("No project folder was chosen."));

    const QDir dir(folder);
    if (QFileInfo::exists(folder) && !QFileInfo(folder).isDir())
        return failure(QStringLiteral("\"%1\" is not a folder.").arg(folder));

    // Never overwrite: if a project already lives here, stop and say which files
    // are in the way instead of silently replacing them.
    const QStringList clash = existingProjectFiles(folder);
    if (!clash.isEmpty()) {
        Result r = failure(QStringLiteral(
            "A project already exists in this folder. Choose a different folder or name."));
        r.details = clash;
        return r;
    }

    if (!dir.mkpath(QStringLiteral(".")))
        return failure(QStringLiteral("Cannot create the folder \"%1\".").arg(folder));

    for (const QString &sub : TemplateWriter::defaultDirectories()) {
        if (!dir.mkpath(sub))
            return failure(QStringLiteral("Cannot create the folder %1.").arg(sub));
    }

    Project project;
    project.setPaths(folder);
    project.name = name.trimmed();
    project.slug = Project::slugify(project.name);
    project.created = QDateTime::currentDateTimeUtc();
    project.entryPath = QStringLiteral("src/main.es");
    project.palettePath = QStringLiteral("assets/palette.json");
    project.exportDir = QStringLiteral("exports");
    project.packageName = project.slug + QStringLiteral(".brv");
    project.formatVersion = Project::kFormatVersion;

    QString error;
    const QString templateKey = templateId.isEmpty() ? QStringLiteral("starter") : templateId;
    bool knownTemplate = false;
    for (const TemplateWriter::TemplateInfo &info : TemplateWriter::templates())
        if (info.id == templateKey) knownTemplate = true;
    if (!knownTemplate)
        return failure(QStringLiteral("Unknown game template \"%1\".").arg(templateKey));
    for (const TemplateWriter::File &f :
         TemplateWriter::templateFiles(templateKey, project.name, project.slug)) {
        const QString target = project.resolveInside(f.relativePath);
        if (target.isEmpty())
            return failure(QStringLiteral("The template contains a disallowed path %1.")
                               .arg(f.relativePath));
        if (QFileInfo::exists(target)) {
            Result r = failure(QStringLiteral("File %1 already exists - nothing was overwritten.")
                                   .arg(f.relativePath));
            r.details << f.relativePath;
            return r;
        }
        if (!writeText(target, f.content, &error)) return failure(error);
    }

    Palette palette = Palette::defaultPalette();
    if (!palette.save(project.paletteAbsolutePath(), &error)) return failure(error);
    // Starter art: a 32x16 sheet with four 8x8 sprites (hero, gem, tile, grass)
    // that the starter script already draws with sprite().
    if (!saveSpriteDocument(project, starterSpriteDocument(), palette, &error))
        return failure(error);
    if (!project.save(&error)) return failure(error);

    Result r;
    r.ok = true;
    r.project = project;
    return r;
}

ProjectStore::Result ProjectStore::open(const QString &folder) {
    const QDir dir(folder);
    const QString manifest = dir.filePath(QString::fromLatin1(Project::kManifestName));
    if (!QFileInfo::exists(manifest)) {
        Result r = failure(QStringLiteral(
            "Folder \"%1\" has no bravo.project.json file.").arg(folder));
        return r;
    }
    return openManifest(manifest);
}

ProjectStore::Result ProjectStore::openManifest(const QString &manifestPath) {
    Project p;
    QString error;
    if (!p.load(manifestPath, &error)) return failure(error);

    Result r;
    r.ok = true;
    r.project = p;
    return r;
}

ProjectStore::Result ProjectStore::save(Project &project) {
    QString error;
    if (!project.save(&error)) return failure(error);

    // The palette must stay valid too, otherwise a later open would fail.
    const Palette pal = Palette::load(project.paletteAbsolutePath(), &error);
    if (pal.colors.isEmpty()) return failure(error);
    if (!pal.save(project.paletteAbsolutePath(), &error)) return failure(error);

    Result r;
    r.ok = true;
    r.project = project;
    return r;
}

ProjectStore::Result ProjectStore::saveScript(Project &project, const QString &text) {
    QString error;
    const QString target = project.entryAbsolutePath();
    if (target.isEmpty())
        return failure(QStringLiteral("The script path points outside the project folder."));
    if (!writeText(target, text, &error)) return failure(error);

    Result r;
    r.ok = true;
    r.project = project;
    return r;
}

bool ProjectStore::readScript(const Project &project, QString *text, QString *error) {
    const QString target = project.entryAbsolutePath();
    if (target.isEmpty()) {
        if (error) *error = QStringLiteral("The script path points outside the project folder.");
        return false;
    }
    const QString content = readText(target, error);
    if (content.isEmpty() && error && !error->isEmpty()) return false;
    if (text) *text = content;
    return true;
}

} // namespace bravoge
