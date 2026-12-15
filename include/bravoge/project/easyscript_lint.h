#pragma once

#include <QString>
#include <QVector>

namespace bravoge {

/// One problem found in a script, ready for the "Bledy i log" panel.
struct Diagnostic {
    enum Severity { Error, Warning };

    int line = 1;      // 1-based
    int column = 1;    // 1-based
    Severity severity = Error;
    QString message;
    QString suggestion; // optional "did you mean" hint, never presented as fact
};

/// Small, honest checks for EasyScript text.
///
/// This is deliberately not a parser: BravoGE must not grow a second
/// interpreter. It only reports things that are certainly wrong — text that is
/// not ASCII, unclosed brackets or strings, and calls to names that are neither
/// built in nor declared in the file.
QVector<Diagnostic> lintEasyScript(const QString &source);

} // namespace bravoge
