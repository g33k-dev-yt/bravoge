#pragma once

#include <QColor>
#include <QSyntaxHighlighter>
#include <QTextCharFormat>

namespace easycode {

/// Colours EasyScript with the Easy-Code palette.
///
/// This is a lexer-shaped helper, not a parser: it follows the same lexical
/// rules as the Bravo lexer (words, numbers, double-quoted strings, "#"
/// comments) and knows the runtime's built-in names. It never decides whether
/// a program is valid - that is the Bravo runtime's job.
class EasyScriptHighlighter : public QSyntaxHighlighter {
    Q_OBJECT

public:
    explicit EasyScriptHighlighter(QTextDocument *document = nullptr);

    static QColor keywordColor();  // Pink: keywords
    static QColor literalColor();  // Warm: numbers, true, false, nil
    static QColor builtinColor();  // Lime: Bravo API and user function names
    static QColor stringColor();   // Success: "text"
    static QColor commentColor();  // Muted: # comments
    static QColor errorColor();    // Error: an unterminated string

protected:
    void highlightBlock(const QString &text) override;

private:
    QTextCharFormat m_keyword;
    QTextCharFormat m_literal;
    QTextCharFormat m_builtin;
    QTextCharFormat m_string;
    QTextCharFormat m_comment;
    QTextCharFormat m_unterminated;
};

} // namespace easycode
