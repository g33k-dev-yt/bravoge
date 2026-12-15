#pragma once

#include <QByteArray>
#include <QMimeData>
#include <QString>

namespace bravoge {

// Drag payload shared by the Scripts shelf, the Inspector's script list, the
// Scene view and the object tree: the id of a preset or custom script.
inline QString scriptMimeType() { return QStringLiteral("application/x-bravoge-script"); }

inline QMimeData *makeScriptMime(const QString &scriptId) {
    auto *mime = new QMimeData;
    mime->setData(scriptMimeType(), scriptId.toUtf8());
    mime->setText(scriptId);
    return mime;
}

inline QString scriptIdFromMime(const QMimeData *mime) {
    if (!mime || !mime->hasFormat(scriptMimeType())) return QString();
    return QString::fromUtf8(mime->data(scriptMimeType())).trimmed();
}

} // namespace bravoge
