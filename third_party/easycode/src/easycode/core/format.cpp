#include "core/format.h"

#include "core/lint.h"

#include <QStringList>
#include <QVector>

namespace easycode {

namespace {

enum class TokKind { Word, Number, String, Op, Punct, Comment };

struct Tok {
    TokKind kind = TokKind::Punct;
    QString text;
};

bool isDigit(QChar c) { return c >= QLatin1Char('0') && c <= QLatin1Char('9'); }

bool isIdentStart(QChar c) {
    return (c >= QLatin1Char('a') && c <= QLatin1Char('z')) ||
           (c >= QLatin1Char('A') && c <= QLatin1Char('Z')) || c == QLatin1Char('_');
}

bool isIdentPart(QChar c) { return isIdentStart(c) || isDigit(c); }

bool isKeywordWord(const QString &w) { return easyScriptKeywords().contains(w); }

bool isWordOperator(const Tok &t) {
    return t.kind == TokKind::Word &&
           (t.text == QLatin1String("and") || t.text == QLatin1String("or") ||
            t.text == QLatin1String("not"));
}

QVector<Tok> tokenizeLine(const QString &line) {
    QVector<Tok> out;
    const int n = line.size();
    int i = 0;
    while (i < n) {
        const QChar c = line.at(i);
        if (c == QLatin1Char(' ') || c == QLatin1Char('\t') || c == QLatin1Char('\r')) {
            ++i;
            continue;
        }
        if (c == QLatin1Char('#')) {
            out.append({TokKind::Comment, line.mid(i).trimmed()});
            break;
        }
        if (c == QLatin1Char('"')) {
            int j = i + 1;
            bool closed = false;
            while (j < n) {
                const QChar d = line.at(j);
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
            Q_UNUSED(closed);
            out.append({TokKind::String, line.mid(i, j - i)});
            i = j;
            continue;
        }
        if (isIdentStart(c)) {
            int j = i + 1;
            while (j < n && isIdentPart(line.at(j))) ++j;
            out.append({TokKind::Word, line.mid(i, j - i)});
            i = j;
            continue;
        }
        if (isDigit(c)) {
            int j = i + 1;
            while (j < n && isDigit(line.at(j))) ++j;
            if (j + 1 < n && line.at(j) == QLatin1Char('.') && isDigit(line.at(j + 1))) {
                ++j;
                while (j < n && isDigit(line.at(j))) ++j;
            }
            out.append({TokKind::Number, line.mid(i, j - i)});
            i = j;
            continue;
        }
        static const QStringList twoChar = {
            QStringLiteral("=="), QStringLiteral("!="), QStringLiteral("<="), QStringLiteral(">="),
            QStringLiteral("+="), QStringLiteral("-="), QStringLiteral("*="), QStringLiteral("/="),
            QStringLiteral("%="), QStringLiteral("&&"), QStringLiteral("||"),
        };
        if (i + 1 < n) {
            const QString pair = line.mid(i, 2);
            if (twoChar.contains(pair)) {
                out.append({TokKind::Op, pair});
                i += 2;
                continue;
            }
        }
        const QString single = QString(c);
        if (QStringLiteral("+-*/%=<>!").contains(c)) {
            out.append({TokKind::Op, single});
            ++i;
            continue;
        }
        if (QStringLiteral("()[]{},;:").contains(c)) {
            out.append({TokKind::Punct, single});
            ++i;
            continue;
        }
        // Anything else (non-ASCII, stray symbol) is kept as one punct token
        // so the formatter never drops or merges characters.
        out.append({TokKind::Punct, single});
        ++i;
    }
    return out;
}

bool isSignOp(const Tok &t) {
    return t.kind == TokKind::Op &&
           (t.text == QLatin1String("-") || t.text == QLatin1String("+") ||
            t.text == QLatin1String("!"));
}

bool unaryContext(const QVector<Tok> &toks, int idx) {
    if (idx == 0) return true;
    const Tok &prev = toks.at(idx - 1);
    if (prev.kind == TokKind::Op) return true;
    if (prev.kind == TokKind::Punct) {
        return prev.text == QLatin1String("(") || prev.text == QLatin1String("[") ||
               prev.text == QLatin1String(",") || prev.text == QLatin1String("{");
    }
    if (prev.kind == TokKind::Word) {
        const QString &w = prev.text;
        return w == QLatin1String("return") || w == QLatin1String("and") ||
               w == QLatin1String("or") || w == QLatin1String("not") ||
               w == QLatin1String("in") || w == QLatin1String("if") ||
               w == QLatin1String("while") || w == QLatin1String("let") ||
               w == QLatin1String("else");
    }
    return false;
}

QString joinTokens(const QVector<Tok> &toks) {
    if (toks.isEmpty()) return QString();
    if (toks.first().kind == TokKind::Comment) return toks.first().text;

    QString out;
    for (int i = 0; i < toks.size(); ++i) {
        const Tok &cur = toks.at(i);
        if (cur.kind == TokKind::Comment) {
            if (!out.isEmpty() && !out.endsWith(QLatin1Char(' '))) out += QLatin1Char(' ');
            out += cur.text;
            break;
        }
        if (i > 0) {
            const Tok &prev = toks.at(i - 1);
            const bool curUnary = isSignOp(cur) && unaryContext(toks, i);
            const bool prevUnary = isSignOp(prev) && unaryContext(toks, i - 1);

            bool space = true;

            // Closing brackets, commas and semicolons stick to what came before them.
            if (cur.kind == TokKind::Punct &&
                (cur.text == QLatin1String(")") || cur.text == QLatin1String("]") ||
                 cur.text == QLatin1String(",") || cur.text == QLatin1String(";")))
                space = false;

            // Opening brackets: calls stay "name(", keywords get "if (".
            if (cur.kind == TokKind::Punct &&
                (cur.text == QLatin1String("(") || cur.text == QLatin1String("["))) {
                if (prev.kind == TokKind::Word && !isKeywordWord(prev.text) &&
                    !isWordOperator(prev))
                    space = false;
                else if (prev.kind == TokKind::Punct &&
                         (prev.text == QLatin1String("(") || prev.text == QLatin1String("[") ||
                          prev.text == QLatin1String("{")))
                    space = false;
            }

            // Nothing directly inside an opening bracket.
            if (prev.kind == TokKind::Punct &&
                (prev.text == QLatin1String("(") || prev.text == QLatin1String("[")))
                space = false;

            // "{ }" stays tight, "{" is separated from the rest.
            if (prev.kind == TokKind::Punct && prev.text == QLatin1String("{"))
                space = !(cur.kind == TokKind::Punct && cur.text == QLatin1String("}"));
            if (cur.kind == TokKind::Punct && cur.text == QLatin1String("}") &&
                prev.kind == TokKind::Punct && prev.text == QLatin1String("{"))
                space = false;

            // Unary sign: one space before it (except after an opening
            // bracket), none after it.
            if (curUnary)
                space = !(prev.kind == TokKind::Punct &&
                          (prev.text == QLatin1String("(") || prev.text == QLatin1String("[")));
            if (prevUnary) space = false;

            if (prev.kind == TokKind::Punct && prev.text == QLatin1String(";")) space = true;
            if (space) out += QLatin1Char(' ');
        }
        out += cur.text;
    }
    return out;
}

} // namespace

QString formatEasyScript(const QString &source) {
    QString text = source;
    text.replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
    text.replace(QLatin1Char('\r'), QLatin1Char('\n'));

    const QStringList rawLines = text.split(QLatin1Char('\n'));
    QStringList outLines;
    int depth = 0;
    bool lastBlank = false;

    for (const QString &raw : rawLines) {
        const QVector<Tok> toks = tokenizeLine(raw);
        if (toks.isEmpty()) {
            if (!outLines.isEmpty() && !lastBlank) {
                outLines.append(QString());
                lastBlank = true;
            }
            continue;
        }
        lastBlank = false;

        int opens = 0;
        int closes = 0;
        // Only leading '}' tokens dedent this line ("} else {" counts once).
        int leadingClosers = 0;
        for (const Tok &t : toks) {
            if (t.kind == TokKind::Punct && t.text == QLatin1String("}"))
                ++leadingClosers;
            else
                break;
        }
        for (const Tok &t : toks) {
            if (t.kind != TokKind::Punct) continue;
            if (t.text == QLatin1String("{")) ++opens;
            else if (t.text == QLatin1String("}")) ++closes;
        }

        int lineDepth = depth - leadingClosers;
        if (lineDepth < 0) lineDepth = 0;
        outLines.append(QString(lineDepth * 4, QLatin1Char(' ')) + joinTokens(toks));

        depth = depth + opens - closes;
        if (depth < 0) depth = 0;
    }

    while (!outLines.isEmpty() && outLines.last().isEmpty()) outLines.removeLast();
    if (outLines.isEmpty()) return QString();
    return outLines.join(QLatin1Char('\n')) + QLatin1Char('\n');
}

} // namespace easycode
