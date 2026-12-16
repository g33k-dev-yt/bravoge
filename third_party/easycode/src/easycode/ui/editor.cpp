#include "ui/editor.h"

#include "ui/theme.h"

#include <QKeyEvent>
#include <QPainter>
#include <QTextBlock>

namespace easycode {

namespace {

class LineNumberArea : public QWidget {
public:
    explicit LineNumberArea(CodeEditor *editor) : QWidget(editor), m_editor(editor) {}
    QSize sizeHint() const override { return QSize(m_editor->lineNumberAreaWidth(), 0); }

protected:
    void paintEvent(QPaintEvent *event) override { m_editor->lineNumberAreaPaintEvent(event); }

private:
    CodeEditor *m_editor = nullptr;
};

bool isIdentChar(QChar c) {
    return c.isLetterOrNumber() || c == QLatin1Char('_');
}

} // namespace

CodeEditor::CodeEditor(QWidget *parent) : QPlainTextEdit(parent) {
    setObjectName(QStringLiteral("codeEditor"));
    setAccessibleName(QStringLiteral("EasyScript editor"));
    setFrameShape(QFrame::NoFrame);
    setLineWrapMode(QPlainTextEdit::NoWrap);
    setFont(Theme::monoFont());
    setTabStopDistance(4.0 * QFontMetricsF(font()).horizontalAdvance(QLatin1Char(' ')));
    setCursorWidth(2);

    m_lineNumberArea = new LineNumberArea(this);
    connect(this, &QPlainTextEdit::blockCountChanged, this, &CodeEditor::updateLineNumberAreaWidth);
    connect(this, &QPlainTextEdit::updateRequest, this, &CodeEditor::updateLineNumberArea);
    connect(this, &QPlainTextEdit::cursorPositionChanged, this,
            [this]() { refreshExtraSelections(); });

    updateLineNumberAreaWidth(0);
    refreshExtraSelections();
}

int CodeEditor::lineNumberAreaWidth() const {
    int digits = 2;
    int max = qMax(1, blockCount());
    while (max >= 100) {
        max /= 10;
        ++digits;
    }
    const qreal space = QFontMetricsF(font()).horizontalAdvance(QLatin1Char(' '));
    return 14 + qRound(space * digits);
}

void CodeEditor::updateLineNumberAreaWidth(int) {
    setViewportMargins(lineNumberAreaWidth(), 0, 0, 0);
}

void CodeEditor::updateLineNumberArea(const QRect &rect, int dy) {
    if (!m_lineNumberArea) return;
    if (dy)
        m_lineNumberArea->scroll(0, dy);
    else
        m_lineNumberArea->update(0, rect.y(), m_lineNumberArea->width(), rect.height());
    if (rect.contains(viewport()->rect())) updateLineNumberAreaWidth(0);
}

void CodeEditor::resizeEvent(QResizeEvent *event) {
    QPlainTextEdit::resizeEvent(event);
    if (!m_lineNumberArea) return;
    const QRect cr = contentsRect();
    m_lineNumberArea->setGeometry(QRect(cr.left(), cr.top(), lineNumberAreaWidth(), cr.height()));
}

void CodeEditor::lineNumberAreaPaintEvent(QPaintEvent *event) {
    QPainter painter(m_lineNumberArea);
    painter.fillRect(event->rect(), QColor(QStringLiteral("#161A21")));

    QTextBlock block = firstVisibleBlock();
    int blockNumber = block.blockNumber();
    qreal top = blockBoundingGeometry(block).translated(contentOffset()).top();
    const qreal bottom = top + blockBoundingRect(block).height();
    const QFont editorFont = font();
    const QFontMetricsF fm(editorFont);
    painter.setFont(editorFont);

    while (block.isValid() && top <= event->rect().bottom()) {
        if (block.isVisible() && bottom >= event->rect().top()) {
            const bool current = block == textCursor().block();
            painter.setPen(current ? Theme::Lime() : Theme::Muted());
            painter.drawText(0, int(top), lineNumberAreaWidth() - 7, int(fm.height()),
                             Qt::AlignRight, QString::number(blockNumber + 1));
        }
        block = block.next();
        top = bottom;
        blockNumber++;
    }
}

void CodeEditor::refreshExtraSelections() {
    QList<QTextEdit::ExtraSelection> selections;

    // Current line highlight (full width, subtle surface shift, no shadow).
    QTextEdit::ExtraSelection current;
    current.format.setBackground(QColor(QStringLiteral("#212634")));
    current.format.setProperty(QTextFormat::FullWidthSelection, true);
    current.cursor = textCursor();
    current.cursor.clearSelection();
    selections.append(current);

    // Diagnostics: wavy underline on the offending token (or the rest of the
    // line for an unterminated string). Never colour alone - the gutter, the
    // Problems list and the status bar carry the same information as text.
    const int limit = qMin(int(m_diagnostics.size()), 200);
    for (int i = 0; i < limit; ++i) {
        const Diagnostic &d = m_diagnostics.at(i);
        QTextBlock block = document()->findBlockByNumber(d.line - 1);
        if (!block.isValid()) continue;
        const int lineLength = block.length() - 1;
        int startCol = qBound(0, d.column - 1, qMax(0, lineLength - 1));
        int endCol = startCol + 1;
        if (d.message.contains(QStringLiteral("not closed"))) {
            endCol = qMax(startCol + 1, lineLength);
        } else {
            while (endCol < lineLength) {
                const QChar c = block.text().at(endCol);
                if (!isIdentChar(c)) break;
                ++endCol;
            }
        }
        QTextEdit::ExtraSelection mark;
        mark.format.setUnderlineStyle(QTextCharFormat::WaveUnderline);
        mark.format.setUnderlineColor(d.severity == Diagnostic::Error ? Theme::Error() : Theme::Warm());
        mark.cursor = QTextCursor(block);
        mark.cursor.setPosition(block.position() + startCol);
        mark.cursor.setPosition(block.position() + qMin(endCol, lineLength), QTextCursor::KeepAnchor);
        selections.append(mark);
    }

    setExtraSelections(selections);
}

void CodeEditor::setDiagnostics(const QVector<Diagnostic> &diagnostics) {
    m_diagnostics = diagnostics;
    refreshExtraSelections();
}

void CodeEditor::goTo(int line, int column) {
    if (document()->isEmpty()) {
        setTextCursor(QTextCursor(document()));
        setFocus();
        return;
    }
    const int blockNo = qBound(0, line - 1, blockCount() - 1);
    const QTextBlock block = document()->findBlockByNumber(blockNo);
    const int maxCol = qMax(0, block.length() - 1);
    const int col = qBound(0, column - 1, maxCol);
    QTextCursor cursor(block);
    cursor.setPosition(block.position() + col);
    setTextCursor(cursor);
    centerCursor();
    setFocus();
}

void CodeEditor::indentSelection(bool indent) {
    QTextCursor cursor = textCursor();
    int start = cursor.selectionStart();
    int end = cursor.selectionEnd();
    QTextBlock first = document()->findBlock(start);
    QTextBlock last = document()->findBlock(end);
    // A selection ending exactly at the start of the next block does not
    // include that block.
    if (end > start && last.position() == end && last != first) last = last.previous();
    if (!first.isValid() || !last.isValid()) return;

    QTextCursor edit(document());
    edit.beginEditBlock();
    for (QTextBlock b = first; b.isValid() && b.blockNumber() <= last.blockNumber(); b = b.next()) {
        QTextCursor c(b);
        if (indent) {
            c.insertText(QStringLiteral("    "));
        } else if (b.text().startsWith(QStringLiteral("    "))) {
            c.movePosition(QTextCursor::NextCharacter, QTextCursor::KeepAnchor, 4);
            c.removeSelectedText();
        } else if (b.text().startsWith(QLatin1Char('\t'))) {
            c.movePosition(QTextCursor::NextCharacter, QTextCursor::KeepAnchor, 1);
            c.removeSelectedText();
        } else {
            const QString t = b.text();
            int spaces = 0;
            while (spaces < 4 && spaces < t.size() && t.at(spaces) == QLatin1Char(' ')) ++spaces;
            if (spaces > 0) {
                c.movePosition(QTextCursor::NextCharacter, QTextCursor::KeepAnchor, spaces);
                c.removeSelectedText();
            }
        }
    }
    edit.endEditBlock();
}

void CodeEditor::keyPressEvent(QKeyEvent *event) {
    const Qt::KeyboardModifiers mods = event->modifiers();

    if (event->key() == Qt::Key_Tab && (mods & ~Qt::ShiftModifier) == Qt::NoModifier) {
        QTextCursor cursor = textCursor();
        if (cursor.hasSelection()) {
            indentSelection(true);
        } else {
            // Keep column alignment by replacing a partial tab stop only when
            // the cursor is at the start of line; otherwise insert 4 spaces.
            cursor.insertText(QStringLiteral("    "));
            setTextCursor(cursor);
        }
        return;
    }
    if (event->key() == Qt::Key_Backtab ||
        (event->key() == Qt::Key_Tab && (mods & Qt::ShiftModifier))) {
        indentSelection(false);
        return;
    }
    if ((event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter) &&
        (mods & (Qt::ControlModifier | Qt::AltModifier)) == Qt::NoModifier) {
        QTextCursor cursor = textCursor();
        const QString lineText = cursor.block().text();
        const QString before = lineText.left(cursor.positionInBlock());
        QString indent;
        for (const QChar c : lineText) {
            if (c == QLatin1Char(' ') || c == QLatin1Char('\t'))
                indent += c;
            else
                break;
        }
        QString extra;
        if (before.trimmed().endsWith(QLatin1Char('{'))) extra = QStringLiteral("    ");
        cursor.insertText(QStringLiteral("\n") + indent + extra);
        setTextCursor(cursor);
        ensureCursorVisible();
        return;
    }

    QPlainTextEdit::keyPressEvent(event);
}

} // namespace easycode
