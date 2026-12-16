#pragma once

#include <QString>
#include <QStringList>
#include <QVector>

namespace easycode {

/// Words the Bravo lexer turns into their own token (src/bravo_core/lexer.cpp).
/// The same list is used by Easy-Code's highlighter, linter and reference
/// panel, and matches BravoGE's project/easyscript_lint.cpp.
const QStringList &easyScriptKeywords();

/// Function names the Bravo runtime provides (src/bravo_core/game_api.cpp),
/// in the runtime's own order.
const QStringList &easyScriptBuiltins();

/// Button names accepted by button(), button_pressed() and button_released()
/// (src/bravo_core/input.h).
const QStringList &easyScriptButtons();

/// One problem found in a script.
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
/// This is deliberately not a parser and not an interpreter: the real Bravo
/// runtime decides whether a program runs. It reports things that are certainly
/// wrong - non-ASCII characters, unclosed brackets or strings - and calls to
/// names that are neither a built-in, a keyword nor declared in the file.
QVector<Diagnostic> lintEasyScript(const QString &source);

} // namespace easycode
