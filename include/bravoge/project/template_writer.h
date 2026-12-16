#pragma once

#include <QString>
#include <QStringList>

namespace bravoge {

/// The files `Nowa gra` writes. Kept apart from ProjectStore so the template can
/// be tested and reviewed on its own, and so future templates can be added
/// without touching the loading/saving code.
namespace TemplateWriter {

struct File {
    QString relativePath;
    QString content;
};

/// One choice in the New Game template list.
struct TemplateInfo {
    QString id;      // "starter", "empty" or "dodge"
    QString title;   // shown in the chooser
    QString summary; // one sentence
};

/// Every built-in template, in chooser order.
QVector<TemplateInfo> templates();

/// All files of the default 2D template, in write order.
QVector<File> defaultTemplate(const QString &name, const QString &slug);

/// Files of a named template. Unknown ids fall back to the starter template.
QVector<File> templateFiles(const QString &id, const QString &name, const QString &slug);

/// The EasyScript program a template starts with.
QString scriptForTemplate(const QString &id);

/// Directories the template needs but that hold no file of their own.
QStringList defaultDirectories();

/// `src/main.es` for a brand new project: a small, correct EasyScript program
/// that moves a square with the d-pad.
QString starterScript();

} // namespace TemplateWriter
} // namespace bravoge
