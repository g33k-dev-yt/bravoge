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

/// All files of the default 2D template, in write order.
QVector<File> defaultTemplate(const QString &name, const QString &slug);

/// Directories the template needs but that hold no file of their own.
QStringList defaultDirectories();

/// `src/main.es` for a brand new project: a small, correct EasyScript program
/// that moves a square with the d-pad.
QString starterScript();

} // namespace TemplateWriter
} // namespace bravoge
