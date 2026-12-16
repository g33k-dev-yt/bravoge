#pragma once

#include <QPlainTextEdit>
#include <QVector>

#include "core/lint.h"

namespace easycode {

/// The code editing surface: monospace text, a line number gutter, a current
/// line highlight, 4-space indentation and wavy underlines for diagnostics.
class CodeEditor : public QPlainTextEdit {
    Q_OBJECT

public:
    explicit CodeEditor(QWidget *parent = nullptr);

    /// Shows lint results as wavy underlines (errors in the error colour,
    /// warnings in the warm colour) without touching the text.
    void setDiagnostics(const QVector<Diagnostic> &diagnostics);

    /// Moves the cursor to a 1-based line and column and focuses the editor.
    void goTo(int line, int column);

    /// Adds or removes four leading spaces on every selected line.
    void indentSelection(bool indent);

    int lineNumberAreaWidth() const;
    void lineNumberAreaPaintEvent(QPaintEvent *event);

protected:
    void keyPressEvent(QKeyEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;

private:
    void updateLineNumberAreaWidth(int newBlockCount);
    void updateLineNumberArea(const QRect &rect, int dy);
    void refreshExtraSelections();

    QWidget *m_lineNumberArea = nullptr;
    QVector<Diagnostic> m_diagnostics;
};

} // namespace easycode
