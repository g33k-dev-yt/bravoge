#pragma once

#include <QColor>
#include <QDateTime>
#include <QString>
#include <QStringList>
#include <QVector>

namespace bravoge {

// ---------------------------------------------------------------------- palette

/// The project palette. Bravo is an indexed-color console with 256 hardware
/// slots, but BravoGE never forces an artist to use all of them: a project
/// starts with 16 brand colours and can grow up to 256. The lower bound is 2
/// because the Bravo runtime rejects a palette with fewer than 2 colours.
class Palette {
public:
    static constexpr int kMinColors = 2;
    static constexpr int kMaxColors = 256;
    static constexpr int kDefaultColors = 16;

    QVector<QColor> colors;

    static Palette defaultPalette();
    static Palette load(const QString &path, QString *error);
    bool save(const QString &path, QString *error) const;

    bool isValid(QString *reason) const;
};

// --------------------------------------------------------------------- manifest

/// One game project: a folder with `bravo.project.json`, a script and assets.
///
/// Loading is strict on purpose. A half-understood project would let the user
/// edit files the editor does not know about, so anything unexpected is an
/// error and the currently open project stays open.
class Project {
public:
    static constexpr int kFormatVersion = 1;
    static constexpr const char *kFormatId = "bravoge-project";
    static constexpr const char *kManifestName = "bravo.project.json";

    QString name;
    QString slug;
    QDateTime created;
    QString rootPath;      // absolute project directory
    QString entryPath;     // relative, always with '/' separators: src/main.es
    QString palettePath;   // relative: assets/palette.json
    QString exportDir;     // relative folder for .brv packages: exports
    QString packageName;   // file name only, e.g. <slug>.brv
    int formatVersion = kFormatVersion;

    bool isOpen() const { return !rootPath.isEmpty(); }
    QString manifestPath() const;
    QString entryAbsolutePath() const;
    QString paletteAbsolutePath() const;
    QString exportDirectoryAbsolute() const;
    QString exportPackagePath() const;

    /// File name of a .brv package: no folder separators, ends with .brv.
    static bool validatePackageName(const QString &fileName, QString *reason = nullptr);

    /// Absolute path for a project-relative path, refusing escapes such as
    /// "../..". Returns an empty string when the path leaves the project.
    QString resolveInside(const QString &relative) const;

    bool load(const QString &manifestPath, QString *error);
    bool save(QString *error) const;

    /// Project and folder names that are safe on every platform.
    static bool validateName(const QString &name, QString *reason);
    static QString slugify(const QString &name);

private:
    friend class ProjectStore;
    void setPaths(const QString &root);
};

// ------------------------------------------------------------------ create/open

/// Creates, opens and saves projects. All file work happens here so the UI never
/// touches the disk directly.
class ProjectStore {
public:
    struct Result {
        bool ok = false;
        QString error;       // human readable, shown in a dialog
        QStringList details; // one line per concrete problem
        Project project;
    };

    /// Writes a new project into `folder`.
    ///
    /// Never overwrites: if any file the template needs already exists, creation
    /// fails and `details` names the files. `folder` must exist or be creatable.
    /// `templateId` picks one of TemplateWriter::templates(); empty means the
    /// default starter template.
    static Result create(const QString &folder, const QString &name,
                         const QString &templateId = QString());

    static Result open(const QString &folder);
    static Result openManifest(const QString &manifestPath);

    /// Saves the manifest and the palette file. The script is saved separately,
    /// because its content lives in the editor widget.
    static Result save(Project &project);

    static Result saveScript(Project &project, const QString &text);

    /// Reads the script for the editor.
    static bool readScript(const Project &project, QString *text, QString *error);

    /// True when the folder already holds anything that belongs to a project.
    static QStringList existingProjectFiles(const QString &folder);
};

} // namespace bravoge
