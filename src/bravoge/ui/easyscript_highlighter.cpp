#include "ui/easyscript_highlighter.h"

#include "bravoge/project/easyscript_lint.h"
#include "bravoge/ui/theme.h"

#include <QSet>

namespace bravoge {

namespace {

bool isDigit(QChar c) { return c >= QLatin1Char('0') && c <= QLatin1Char('9'); }

bool isIdentStart(QChar c) {
    return (c >= QLatin1Char('a') && c <= QLatin1Char('z')) ||
           (c >= QLatin1Char('A') && c <= QLatin1Char('Z')) || c == QLatin1Char('_');
}

bool isIdentPart(QChar c) { return isIdentStart(c) || isDigit(c); }

const QSet<QString> &keywordSet() {
    static const QSet<QString> set = [] {
        QSet<QString> s;
        for (const QString &w : easyScriptKeywords()) s.insert(w);
        return s;
    }();
    return set;
}

const QSet<QString> &builtinSet() {
    static const QSet<QString> set = [] {
        QSet<QString> s;
        for (const QString &w : easyScriptBuiltins()) s.insert(w);
        return s;
    }();
    return set;
}

} // namespace

QColor EasyScriptHighlighter::keywordColor() { return Theme::Pink(); }
QColor EasyScriptHighlighter::literalColor() { return Theme::Warm(); }
QColor EasyScriptHighlighter::builtinColor() { return Theme::Lime(); }
QColor EasyScriptHighlighter::stringColor() { return Theme::Success(); }
QColor EasyScriptHighlighter::commentColor() { return Theme::Muted(); }
QColor EasyScriptHighlighter::errorColor() { return Theme::Error(); }

EasyScriptHighlighter::EasyScriptHighlighter(QTextDocument *document)
    : QSyntaxHighlighter(document) {
    m_keyword.setForeground(keywordColor());
    m_keyword.setFontWeight(QFont::DemiBold);
    m_literal.setForeground(literalColor());
    m_builtin.setForeground(builtinColor());
    m_string.setForeground(stringColor());
    m_comment.setForeground(commentColor());
    m_comment.setFontItalic(true);
    // An unterminated string is a real error (the Bravo lexer rejects it), so
    // it gets the error colour plus a wavy underline - never colour alone.
    m_unterminated.setForeground(errorColor());
    m_unterminated.setUnderlineStyle(QTextCharFormat::WaveUnderline);
    m_unterminated.setUnderlineColor(errorColor());
}

void EasyScriptHighlighter::highlightBlock(const QString &text) {
    const int n = text.size();
    int i = 0;
    while (i < n) {
        const QChar c = text.at(i);

        if (c == QLatin1Char('#')) {
            setFormat(i, n - i, m_comment);
            return;
        }

        if (c == QLatin1Char('"')) {
            // EasyScript strings cannot span lines: a newline ends the block,
            // so a string without its closing quote inside this line is open.
            int j = i + 1;
            bool closed = false;
            while (j < n) {
                const QChar d = text.at(j);
                if (d == QLatin1Char('\\') && j + 1 < n) {
                    j += 2;
                    continue;
                }
                if (d == QLatin1Char('"')) {
                    closed = true;
                    ++j;
                    break;
                }
                ++j;
            }
            if (closed)
                setFormat(i, j - i, m_string);
            else
                setFormat(i, n - i, m_unterminated);
            i = j;
            continue;
        }

        if (isDigit(c)) {
            int j = i + 1;
            while (j < n && isDigit(text.at(j))) ++j;
            if (j + 1 < n && text.at(j) == QLatin1Char('.') && isDigit(text.at(j + 1))) {
                ++j;
                while (j < n && isDigit(text.at(j))) ++j;
            }
            setFormat(i, j - i, m_literal);
            i = j;
            continue;
        }

        if (isIdentStart(c)) {
            int j = i + 1;
            while (j < n && isIdentPart(text.at(j))) ++j;
            const QString word = text.mid(i, j - i);

            if (keywordSet().contains(word)) {
                if (word == QLatin1String("true") || word == QLatin1String("false") ||
                    word == QLatin1String("nil")) {
                    setFormat(i, j - i, m_literal);
                } else {
                    setFormat(i, j - i, m_keyword);
                }

                // The name right after "function" is the function being
                // declared: colour it like a builtin so declarations stand out
                // from plain variable names.
                if (word == QLatin1String("function")) {
                    int k = j;
                    while (k < n && text.at(k) == QLatin1Char(' ')) ++k;
                    if (k < n && isIdentStart(text.at(k))) {
                        const int nameStart = k;
                        while (k < n && isIdentPart(text.at(k))) ++k;
                        setFormat(nameStart, k - nameStart, m_builtin);
                        j = k;
                    }
                }
            } else if (builtinSet().contains(word)) {
                setFormat(i, j - i, m_builtin);
            }
            i = j;
            continue;
        }

        ++i;
    }
}

} // namespace bravoge
