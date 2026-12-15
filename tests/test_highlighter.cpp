#include <QApplication>
#include <QTextBlock>
#include <QTextDocument>
#include <QTextLayout>
#include <QtTest>

#include "bravoge/project/easyscript_lint.h"
#include "bravoge/ui/theme.h"
#include "ui/easyscript_highlighter.h"

using namespace bravoge;

namespace {

// The colour the highlighter gave the character at `column` (0-based) of
// `block`, or an invalid QColor when the character kept the default colour.
QColor colorAt(const QTextBlock &block, int column) {
    for (const QTextLayout::FormatRange &range : block.layout()->formats()) {
        if (column >= range.start && column < range.start + range.length)
            return range.format.foreground().color();
    }
    return QColor();
}

bool isItalicAt(const QTextBlock &block, int column) {
    for (const QTextLayout::FormatRange &range : block.layout()->formats()) {
        if (column >= range.start && column < range.start + range.length)
            return range.format.fontItalic();
    }
    return false;
}

bool hasUnderlineAt(const QTextBlock &block, int column) {
    for (const QTextLayout::FormatRange &range : block.layout()->formats()) {
        if (column >= range.start && column < range.start + range.length)
            return range.format.underlineStyle() != QTextCharFormat::NoUnderline;
    }
    return false;
}

struct Highlighted {
    QTextDocument document;
    EasyScriptHighlighter highlighter{&document};

    explicit Highlighted(const QString &source) {
        document.setPlainText(source);
        highlighter.rehighlight();
    }
    QTextBlock block(int line) const { return document.findBlockByNumber(line); }
};

} // namespace

class TestHighlighter : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void tokenColoursFollowThePalette();
    void commentsAndStringsDoNotLeakIntoEachOther();
    void unterminatedStringIsMarkedAsError();
    void numbersAndLiterals();
    void functionNamesAndCalls();
    void sharedWordListsMatchBravo();
    void highlightingNeverChangesTheText();
};

void TestHighlighter::initTestCase() {
    // Colours must be the documented palette, not whatever a style sheet did.
    QVERIFY(EasyScriptHighlighter::keywordColor() == Theme::Pink());
    QVERIFY(EasyScriptHighlighter::literalColor() == Theme::Warm());
    QVERIFY(EasyScriptHighlighter::builtinColor() == Theme::Lime());
    QVERIFY(EasyScriptHighlighter::stringColor() == Theme::Success());
    QVERIFY(EasyScriptHighlighter::commentColor() == Theme::Muted());
    QVERIFY(EasyScriptHighlighter::errorColor() == Theme::Error());
}

void TestHighlighter::tokenColoursFollowThePalette() {
    Highlighted h(QStringLiteral("let score = 0 # start\n"
                                 "function draw() {\n"
                                 "    clear(1)\n"
                                 "    text(4, 4, \"SCORE\", 15)\n"
                                 "}\n"));

    // Line 0: "let" keyword, "score" plain, "0" number, "# start" comment.
    const QTextBlock l0 = h.block(0);
    QCOMPARE(colorAt(l0, 0), Theme::Pink());
    QCOMPARE(colorAt(l0, 2), Theme::Pink());
    QVERIFY(!colorAt(l0, 4).isValid());
    QCOMPARE(colorAt(l0, 12), Theme::Warm());
    QCOMPARE(colorAt(l0, 14), Theme::Muted());
    QCOMPARE(colorAt(l0, 17), Theme::Muted());
    QVERIFY(isItalicAt(l0, 14));

    // Line 1: "function" keyword, declared name "draw" in the builtin colour.
    const QTextBlock l1 = h.block(1);
    QCOMPARE(colorAt(l1, 0), Theme::Pink());
    QCOMPARE(colorAt(l1, 9), Theme::Lime());

    // Line 2: builtin call "clear" in lime, the number in warm.
    const QTextBlock l2 = h.block(2);
    QCOMPARE(colorAt(l2, 4), Theme::Lime());
    QCOMPARE(colorAt(l2, 10), Theme::Warm());

    // Line 3: "text" builtin, the quoted text green, numbers warm.
    const QTextBlock l3 = h.block(3);
    QCOMPARE(colorAt(l3, 4), Theme::Lime());
    QCOMPARE(colorAt(l3, 18), Theme::Success());
    QCOMPARE(colorAt(l3, 24), Theme::Warm());
}

void TestHighlighter::commentsAndStringsDoNotLeakIntoEachOther() {
    Highlighted h(QStringLiteral("text(0, 0, \"a # b\", 15) # clear(1)\n"
                                 "# \"not a string\" clear(1)\n"));

    const QTextBlock l0 = h.block(0);
    // The "#" inside the quotes is part of the string, so the colour is green.
    QCOMPARE(colorAt(l0, 13), Theme::Success());
    // After the closing quote the call is code again: the number is warm.
    QCOMPARE(colorAt(l0, 20), Theme::Warm());
    // After the comment '#' everything is comment, including "clear".
    const int hash = l0.text().lastIndexOf(QLatin1Char('#'));
    QVERIFY(hash > 0);
    QCOMPARE(colorAt(l0, hash + 2), Theme::Muted());

    // A whole-line comment is all comment, even where it looks like code.
    const QTextBlock l1 = h.block(1);
    QCOMPARE(colorAt(l1, 0), Theme::Muted());
    QCOMPARE(colorAt(l1, 11), Theme::Muted());
}

void TestHighlighter::unterminatedStringIsMarkedAsError() {
    Highlighted h(QStringLiteral("let a = 1\n"
                                 "text(0, 0, \"oops\n"
                                 "clear(1)\n"));

    const QTextBlock bad = h.block(1);
    const int quote = bad.text().indexOf(QLatin1Char('"'));
    QVERIFY(quote > 0);
    QCOMPARE(colorAt(bad, quote), Theme::Error());
    QCOMPARE(colorAt(bad, quote + 2), Theme::Error());
    // Shape as well as colour: the open string is underlined.
    QVERIFY(hasUnderlineAt(bad, quote));
    // "text" before it is still a normal builtin, and the next line is fine.
    QCOMPARE(colorAt(bad, 0), Theme::Lime());
    QCOMPARE(colorAt(h.block(2), 0), Theme::Lime());

    // Escaped quotes do not close a string early.
    Highlighted esc(QStringLiteral("text(0, 0, \"say \\\"hi\\\"\", 15)\n"));
    const QTextBlock l = esc.block(0);
    const int close = l.text().lastIndexOf(QStringLiteral("\","));
    QCOMPARE(colorAt(l, 11), Theme::Success()); // opening quote
    QCOMPARE(colorAt(l, close), Theme::Success());
    QCOMPARE(colorAt(l, 25), Theme::Warm()); // the 15 after the string
}

void TestHighlighter::numbersAndLiterals() {
    Highlighted h(QStringLiteral("if true and not false {\n"
                                 "    let x = 3.5\n"
                                 "    let y = nil\n"
                                 "}\n"));

    const QTextBlock l0 = h.block(0);
    QCOMPARE(colorAt(l0, 0), Theme::Pink());  // if
    QCOMPARE(colorAt(l0, 3), Theme::Warm());  // true is a literal
    QCOMPARE(colorAt(l0, 8), Theme::Pink());  // and
    QCOMPARE(colorAt(l0, 12), Theme::Pink()); // not
    QCOMPARE(colorAt(l0, 16), Theme::Warm()); // false

    const QTextBlock l1 = h.block(1);
    QCOMPARE(colorAt(l1, 4), Theme::Pink());   // let
    QVERIFY(!colorAt(l1, 8).isValid());        // x
    QCOMPARE(colorAt(l1, 12), Theme::Warm());  // 3.5 (both digits and the dot)
    QCOMPARE(colorAt(l1, 14), Theme::Warm());

    const QTextBlock l2 = h.block(2);
    QCOMPARE(colorAt(l2, 12), Theme::Warm()); // nil
}

void TestHighlighter::functionNamesAndCalls() {
    Highlighted h(QStringLiteral("function init() {\n"
                                 "    paly(0)\n"
                                 "    button_pressed(\"a\")\n"
                                 "}\n"
                                 "\n"
                                 "init()\n"));

    // Declared name gets the function colour...
    QCOMPARE(colorAt(h.block(0), 9), Theme::Lime());
    // ...an unknown call stays plain (the live checks report it, not colour)...
    QVERIFY(!colorAt(h.block(1), 4).isValid());
    // ...a builtin with an underscore is still recognised...
    QCOMPARE(colorAt(h.block(2), 4), Theme::Lime());
    // ...and a call to the user's own function is plain too: the highlighter
    // only colours what the language and the runtime define, so a typo like
    // "paly" can never look "half right".
    QVERIFY(!colorAt(h.block(5), 0).isValid());
    // "initial" is not the keyword "init" or a builtin.
    Highlighted other(QStringLiteral("let initial = 1\n"));
    QVERIFY(!colorAt(other.block(0), 4).isValid());
}

void TestHighlighter::sharedWordListsMatchBravo() {
    // The highlighter, the live checks and the docs all read these lists.
    const QStringList &kw = easyScriptKeywords();
    const QStringList &bi = easyScriptBuiltins();
    for (const QString &w : {QStringLiteral("let"), QStringLiteral("function"),
                             QStringLiteral("if"), QStringLiteral("else"),
                             QStringLiteral("while"), QStringLiteral("for"),
                             QStringLiteral("in"), QStringLiteral("return"),
                             QStringLiteral("true"), QStringLiteral("false"),
                             QStringLiteral("nil"), QStringLiteral("and"),
                             QStringLiteral("or"), QStringLiteral("not")}) {
        QVERIFY2(kw.contains(w), qPrintable(w + QStringLiteral(" missing from keywords")));
    }
    for (const QString &w : {QStringLiteral("clear"), QStringLiteral("pixel"),
                             QStringLiteral("rect"), QStringLiteral("outline"),
                             QStringLiteral("line"), QStringLiteral("text"),
                             QStringLiteral("camera"), QStringLiteral("button"),
                             QStringLiteral("button_pressed"),
                             QStringLiteral("button_released"), QStringLiteral("play"),
                             QStringLiteral("stop_audio"), QStringLiteral("random"),
                             QStringLiteral("random_seed"), QStringLiteral("save_get"),
                             QStringLiteral("save_set"), QStringLiteral("log"),
                             QStringLiteral("sprite"), QStringLiteral("map_draw"),
                             QStringLiteral("language")}) {
        QVERIFY2(bi.contains(w), qPrintable(w + QStringLiteral(" missing from builtins")));
    }
    QCOMPARE(kw.size(), 14);
    QCOMPARE(bi.size(), 20);
    // Keywords and builtins never overlap: one word, one colour.
    for (const QString &w : kw) QVERIFY2(!bi.contains(w), qPrintable(w));
}

void TestHighlighter::highlightingNeverChangesTheText() {
    const QString source = QStringLiteral("# demo\nfunction draw() {\n    clear(1)\n    "
                                         "text(0, 0, \"SCORE\", 15)\n}\n");
    Highlighted h(source);
    QCOMPARE(h.document.toPlainText(), source);
    // Everything is coloured from scratch after an edit, with no leftovers.
    h.document.setPlainText(QStringLiteral("let plain = 1"));
    h.highlighter.rehighlight();
    QVERIFY(!colorAt(h.block(0), 4).isValid()); // "plain" is not a keyword
    QCOMPARE(h.block(1).isValid(), false);      // nothing left of the old text
}

QTEST_MAIN(TestHighlighter)
#include "test_highlighter.moc"
