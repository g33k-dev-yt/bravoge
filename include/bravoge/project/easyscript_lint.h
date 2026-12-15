#pragma once

#include <QString>
#include <QStringList>
#include <QVector>

namespace bravoge {

/// The words EasyScript reserves, matching the Bravo lexer (src/bravo_core/lexer.cpp).
/// Shared by the live checks and the editor's syntax highlighter so the two
/// can never disagree about what a keyword is.
const QStringList &easyScriptKeywords();

/// Function names the Bravo runtime provides (src/bravo_core/game_api.cpp),
/// in the same order as the runtime's table.
const QStringList &easyScriptBuiltins();

/// One problem found in a script, ready for the "Errors & Log" panel.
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
