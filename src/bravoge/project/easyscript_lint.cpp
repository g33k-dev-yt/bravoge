#include "bravoge/project/easyscript_lint.h"

#include <QHash>
#include <QSet>
#include <QStringList>

#include <algorithm>

namespace bravoge {

namespace {

int editDistance(const QString &a, const QString &b) {
    const int n = a.size();
    const int m = b.size();
    if (n == 0) return m;
    if (m == 0) return n;
    QVector<int> prev(m + 1);
    QVector<int> cur(m + 1);
    for (int j = 0; j <= m; ++j) prev[j] = j;
    for (int i = 1; i <= n; ++i) {
        cur[0] = i;
        for (int j = 1; j <= m; ++j) {
            const int cost = a.at(i - 1) == b.at(j - 1) ? 0 : 1;
            cur[j] = qMin(qMin(cur[j - 1] + 1, prev[j] + 1), prev[j - 1] + cost);
        }
        prev = cur;
    }
    return prev[m];
}

QString closestName(const QString &name, const QSet<QString> &known) {
    QString best;
    int bestDistance = 3; // only suggest a genuinely close name
    for (const QString &candidate : known) {
        const int d = editDistance(name, candidate);
        if (d < bestDistance || (d == bestDistance && candidate < best)) {
            best = candidate;
            bestDistance = d;
        }
    }
    return best;
}

bool isIdentChar(QChar c) {
    return c.isLetterOrNumber() || c == QLatin1Char('_');
}

} // namespace

const QStringList &easyScriptKeywords() {
    // Keyword-shaped names that must never be reported as unknown calls, plus
    // every word the Bravo lexer turns into its own token.
    static const QStringList words = {
        QStringLiteral("if"),       QStringLiteral("else"),   QStringLiteral("while"),
        QStringLiteral("for"),      QStringLiteral("in"),     QStringLiteral("return"),
        QStringLiteral("function"), QStringLiteral("let"),    QStringLiteral("and"),
        QStringLiteral("or"),       QStringLiteral("not"),    QStringLiteral("true"),
        QStringLiteral("false"),    QStringLiteral("nil"),
    };
    return words;
}

const QStringList &easyScriptBuiltins() {
    // Names the Bravo runtime provides (src/bravo_core/game_api.cpp). Keeping
    // the list here means a typo is caught while typing instead of at run time.
    static const QStringList names = {
        QStringLiteral("clear"),       QStringLiteral("pixel"),      QStringLiteral("rect"),
        QStringLiteral("outline"),     QStringLiteral("line"),       QStringLiteral("text"),
        QStringLiteral("camera"),      QStringLiteral("button"),     QStringLiteral("button_pressed"),
        QStringLiteral("button_released"), QStringLiteral("play"),   QStringLiteral("stop_audio"),
        QStringLiteral("random"),      QStringLiteral("random_seed"), QStringLiteral("save_get"),
        QStringLiteral("save_set"),    QStringLiteral("log"),        QStringLiteral("sprite"),
        QStringLiteral("map_draw"),    QStringLiteral("language"),
    };
    return names;
}

QVector<Diagnostic> lintEasyScript(const QString &source) {
    QVector<Diagnostic> out;
    const QStringList lines = source.split(QLatin1Char('\n'));

    QSet<QString> builtins;
    for (const QString &b : easyScriptBuiltins()) builtins.insert(b);
    QSet<QString> keywords;
    for (const QString &k : easyScriptKeywords()) keywords.insert(k);

    // Pass 1: user functions, so calls to them are not flagged.
    QSet<QString> userFunctions;
    for (const QString &raw : lines) {
        const QString line = raw.trimmed();
        if (!line.startsWith(QStringLiteral("function "))) continue;
        int i = 9; // after "function "
        QString name;
        while (i < line.size() && isIdentChar(line.at(i))) name.append(line.at(i++));
        if (!name.isEmpty()) userFunctions.insert(name);
    }

    // Pass 2: per-line scanning. Comments inside strings are not special-cased;
    // the loop below tracks strings, then drops everything after a '#'.
    struct Open {
        QChar ch;
        int line;
        int column;
    };
    QVector<Open> stack;

    for (int ln = 0; ln < lines.size(); ++ln) {
        const QString &line = lines.at(ln);
        const int lineNo = ln + 1;
        bool inString = false;
        int stringStart = 0;

        for (int i = 0; i < line.size(); ++i) {
            const QChar ch = line.at(i);
            const int col = i + 1;

            if (!inString && ch == QLatin1Char('#')) break; // comment

            if (ch == QLatin1Char('"')) {
                inString = !inString;
                if (inString) stringStart = col;
                continue;
            }
            if (inString) continue;

            if (ch == QLatin1Char('{') || ch == QLatin1Char('(') || ch == QLatin1Char('[')) {
                stack.append({ch, lineNo, col});
            } else if (ch == QLatin1Char('}') || ch == QLatin1Char(')') || ch == QLatin1Char(']')) {
                const QChar want = ch == QLatin1Char('}') ? QLatin1Char('{')
                                   : ch == QLatin1Char(')') ? QLatin1Char('(')
                                                            : QLatin1Char('[');
                if (stack.isEmpty() || stack.last().ch != want) {
                    Diagnostic d;
                    d.line = lineNo;
                    d.column = col;
                    d.message = QStringLiteral("Unexpected \"%1\" - there is nothing for it to close.")
                                    .arg(ch);
                    out.append(d);
                } else {
                    stack.removeLast();
                }
            }
        }

        if (inString) {
            Diagnostic d;
            d.line = lineNo;
            d.column = stringStart;
            d.severity = Diagnostic::Error;
            d.message = QStringLiteral("This text in double quotes is not closed.");
            out.append(d);
        }

        // Non-ASCII breaks the Bravo lexer, so it is an error here too.
        for (int i = 0; i < line.size(); ++i) {
            if (line.at(i).unicode() > 127) {
                Diagnostic d;
                d.line = lineNo;
                d.column = i + 1;
                d.message = QStringLiteral(
                    "Non-ASCII character (\"%1\") is not supported by EasyScript.")
                                .arg(QString(line.at(i)));
                d.suggestion = QStringLiteral(
                    "Use a plain ASCII letter, for example \"a\" instead of a letter with a diacritic.");
                out.append(d);
                break; // one message per line is enough
            }
        }
    }

    for (const Open &o : stack) {
        Diagnostic d;
        d.line = o.line;
        d.column = o.column;
        d.message = QStringLiteral("Unclosed \"%1\".").arg(o.ch);
        out.append(d);
    }

    // Pass 3: calls. A name followed by '(' that is not a known function,
    // keyword or built-in is a typo with very high probability.
    QSet<QString> known = builtins;
    known.unite(userFunctions);
    known.unite(keywords);

    for (int ln = 0; ln < lines.size(); ++ln) {
        const QString &line = lines.at(ln);
        bool inString = false;
        for (int i = 0; i < line.size(); ++i) {
            const QChar ch = line.at(i);
            if (ch == QLatin1Char('"')) {
                inString = !inString;
                continue;
            }
            if (inString) continue;
            if (ch == QLatin1Char('#')) break;
            if (!ch.isLetter() && ch != QLatin1Char('_')) continue;

            const int start = i;
            while (i < line.size() && isIdentChar(line.at(i))) ++i;

            const QString name = line.mid(start, i - start);
            // Only a call: next non-space character is '(' and the word before
            // is not "function".
            int j = i;
            while (j < line.size() && line.at(j) == QLatin1Char(' ')) ++j;
            if (j >= line.size() || line.at(j) != QLatin1Char('(')) continue;

            const QString before = line.left(start).trimmed();
            if (before.endsWith(QStringLiteral("function"))) continue;
            if (known.contains(name)) continue;

            // E3 (Bravo 0.1.2): same wording and same suggestion as the Bravo
            // runtime's unknown-function error (src/bravo_core/vm.cpp +
            // suggest.cpp), so the Problems panel and the game agree:
            //   nieznana funkcja "paly". Czy chodzilo o "play"?
            Diagnostic d;
            d.line = ln + 1;
            d.column = start + 1;
            d.severity = Diagnostic::Warning;
            const QString guess = closestName(name, known);
            if (guess.isEmpty()) {
                d.message = QStringLiteral("nieznana funkcja \"%1\"").arg(name);
            } else {
                d.message = QStringLiteral("nieznana funkcja \"%1\".").arg(name);
                d.suggestion = QStringLiteral("Czy chodzilo o \"%1\"?").arg(guess);
            }
            out.append(d);
        }
    }

    std::sort(out.begin(), out.end(), [](const Diagnostic &a, const Diagnostic &b) {
        if (a.line != b.line) return a.line < b.line;
        return a.column < b.column;
    });
    return out;
}

} // namespace bravoge
