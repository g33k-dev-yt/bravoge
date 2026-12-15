#include "ui/workspace.h"

#include "bravoge/project/easyscript_lint.h"
#include "bravoge/ui/theme.h"
#include "ui/log_panel.h"

#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSplitter>
#include <QTextBlock>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>

namespace bravoge {

// ----------------------------------------------------------------- code editor

/// A plain text editor with line numbers and a highlighted current line.
///
/// Stage 1 keeps it deliberately plain: the EasyScript highlighter is a separate
/// step and a fake one would hide real problems instead of showing them.
class CodeEditor : public QPlainTextEdit {
    Q_OBJECT

public:
    explicit CodeEditor(QWidget *parent = nullptr);

    int lineNumberAreaWidth() const;
    void paintLineNumbers(QPaintEvent *event);

protected:
    void resizeEvent(QResizeEvent *event) override;

private slots:
    void updateLineNumberAreaWidth();
    void updateLineNumberArea(const QRect &rect, int dy);
    void highlightCurrentLine();

private:
    QWidget *m_numbers = nullptr;
};

namespace {

class LineNumberArea : public QWidget {
public:
    explicit LineNumberArea(CodeEditor *editor) : QWidget(editor), m_editor(editor) {}

    QSize sizeHint() const override { return QSize(m_editor->lineNumberAreaWidth(), 0); }

protected:
    void paintEvent(QPaintEvent *event) override { m_editor->paintLineNumbers(event); }

private:
    CodeEditor *m_editor;
};

} // namespace

CodeEditor::CodeEditor(QWidget *parent) : QPlainTextEdit(parent) {
    setFont(Theme::monoFont());
    setTabStopDistance(fontMetrics().horizontalAdvance(QLatin1Char(' ')) * 4);
    setLineWrapMode(QPlainTextEdit::NoWrap);
    setFrameShape(QFrame::NoFrame);
    setProperty("role", "editor");
    setObjectName(QStringLiteral("codeEditor"));

    m_numbers = new LineNumberArea(this);

    connect(this, &QPlainTextEdit::blockCountChanged, this,
            &CodeEditor::updateLineNumberAreaWidth);
    connect(this, &QPlainTextEdit::updateRequest, this, &CodeEditor::updateLineNumberArea);
    connect(this, &QPlainTextEdit::cursorPositionChanged, this,
            &CodeEditor::highlightCurrentLine);

    updateLineNumberAreaWidth();
    highlightCurrentLine();
}

int CodeEditor::lineNumberAreaWidth() const {
    int digits = 2;
    int max = qMax(1, blockCount());
    while (max >= 100) {
        max /= 10;
        ++digits;
    }
    return 14 + fontMetrics().horizontalAdvance(QLatin1Char('9')) * digits;
}

void CodeEditor::updateLineNumberAreaWidth() {
    setViewportMargins(lineNumberAreaWidth(), 0, 0, 0);
}

void CodeEditor::updateLineNumberArea(const QRect &rect, int dy) {
    if (dy) {
        m_numbers->scroll(0, dy);
    } else {
        m_numbers->update(0, rect.y(), m_numbers->width(), rect.height());
    }
    if (rect.contains(viewport()->rect())) updateLineNumberAreaWidth();
}

void CodeEditor::resizeEvent(QResizeEvent *event) {
    QPlainTextEdit::resizeEvent(event);
    const QRect cr = contentsRect();
    m_numbers->setGeometry(QRect(cr.left(), cr.top(), lineNumberAreaWidth(), cr.height()));
}

void CodeEditor::highlightCurrentLine() {
    QList<QTextEdit::ExtraSelection> selections;
    if (!isReadOnly()) {
        QTextEdit::ExtraSelection sel;
        sel.format.setBackground(QColor(QStringLiteral("#20252F")));
        sel.format.setProperty(QTextFormat::FullWidthSelection, true);
        sel.cursor = textCursor();
        sel.cursor.clearSelection();
        selections.append(sel);
    }
    setExtraSelections(selections);
}

void CodeEditor::paintLineNumbers(QPaintEvent *event) {
    QPainter painter(m_numbers);
    painter.fillRect(event->rect(), QColor(QStringLiteral("#1B1F28")));

    QTextBlock block = firstVisibleBlock();
    int number = block.blockNumber();
    int top = qRound(blockBoundingGeometry(block).translated(contentOffset()).top());
    int bottom = top + qRound(blockBoundingRect(block).height());

    while (block.isValid() && top <= event->rect().bottom()) {
        if (block.isVisible() && bottom >= event->rect().top()) {
            painter.setPen(Theme::Muted());
            painter.drawText(0, top, m_numbers->width() - 6, fontMetrics().height(),
                             Qt::AlignRight, QString::number(number + 1));
        }
        block = block.next();
        top = bottom;
        bottom = top + qRound(blockBoundingRect(block).height());
        ++number;
    }
}

// -------------------------------------------------------------------- workspace

Workspace::Workspace(QWidget *parent) : QWidget(parent) { buildUi(); }

void Workspace::buildUi() {
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    // ------------------------------------------------------------- top bar
    auto *bar = new QFrame(this);
    bar->setProperty("role", "bar");
    bar->setFixedHeight(58);
    auto *barLayout = new QHBoxLayout(bar);
    barLayout->setContentsMargins(16, 8, 16, 8);
    barLayout->setSpacing(10);

    auto *titlePart = new QWidget(bar);
    auto *titleLayout = new QVBoxLayout(titlePart);
    titleLayout->setContentsMargins(0, 0, 0, 0);
    titleLayout->setSpacing(1);
    m_projectName = new QLabel(QStringLiteral("-"), titlePart);
    m_projectName->setProperty("role", "h2");
    m_projectName->setObjectName(QStringLiteral("projectName"));
    m_projectPath = new QLabel(QString(), titlePart);
    m_projectPath->setProperty("muted", true);
    titleLayout->addWidget(m_projectName);
    titleLayout->addWidget(m_projectPath);
    barLayout->addWidget(titlePart);
    barLayout->addStretch(1);

    // A visible sentence next to the disabled buttons: colour alone never
    // carries the "not available yet" meaning.
    auto *plannedNote = new QLabel(QStringLiteral("Preview and export: planned"), bar);
    plannedNote->setProperty("muted", true);
    plannedNote->setObjectName(QStringLiteral("plannedNote"));
    barLayout->addWidget(plannedNote);

    m_saveButton = new QPushButton(QStringLiteral("Save"), bar);
    m_saveButton->setProperty("role", "primary");
    m_saveButton->setObjectName(QStringLiteral("saveButton"));
    // Ctrl+S belongs to the window-wide QAction; putting the same shortcut on
    // the button too would make Qt treat it as an ambiguous shortcut.
    m_saveButton->setToolTip(QStringLiteral("Save the script and the project (Ctrl+S)"));
    m_saveButton->setAccessibleDescription(
        QStringLiteral("Writes src/main.es, assets/palette.json and bravo.project.json"));
    m_saveButton->setEnabled(false); // nothing to save until the user edits
    connect(m_saveButton, &QPushButton::clicked, this, &Workspace::saveRequested);
    barLayout->addWidget(m_saveButton);

    const QString plannedTip =
        QStringLiteral("Planned - preview will launch the same Bravo runtime that plays "
                       "exported .brv packages (Stage 3).");
    for (const QString &label : {QStringLiteral("Run"), QStringLiteral("Stop"),
                                 QStringLiteral("Export")}) {
        auto *b = new QPushButton(label, bar);
        b->setObjectName(label.toLower() + QStringLiteral("Button"));
        b->setEnabled(false);
        b->setToolTip(plannedTip);
        b->setAccessibleDescription(QStringLiteral("Planned feature, not available yet"));
        barLayout->addWidget(b);
    }

    root->addWidget(bar);

    // --------------------------------------------------------------- body
    auto *body = new QWidget(this);
    auto *bodyLayout = new QHBoxLayout(body);
    bodyLayout->setContentsMargins(0, 0, 0, 0);
    bodyLayout->setSpacing(0);

    auto *rail = new QFrame(body);
    rail->setProperty("role", "rail");
    rail->setFixedWidth(178);
    auto *railLayout = new QVBoxLayout(rail);
    railLayout->setContentsMargins(10, 14, 10, 14);
    railLayout->setSpacing(4);

    auto *railTitle = new QLabel(QStringLiteral("TOOLS"), rail);
    railTitle->setProperty("muted", true);
    railLayout->addWidget(railTitle);
    railLayout->addSpacing(6);

    m_codeTool = new QToolButton(rail);
    m_codeTool->setObjectName(QStringLiteral("codeTool"));
    m_codeTool->setText(QStringLiteral("Code"));
    m_codeTool->setProperty("role", "tool");
    m_codeTool->setCheckable(true);
    m_codeTool->setAutoExclusive(true); // a tool stays selected; clicking it again does not uncheck it
    m_codeTool->setChecked(true);
    m_codeTool->setToolButtonStyle(Qt::ToolButtonTextOnly);
    m_codeTool->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    m_codeTool->setToolTip(QStringLiteral("EasyScript editor: src/main.es"));
    m_codeTool->setAccessibleName(QStringLiteral("Code"));
    m_codeTool->setAccessibleDescription(QStringLiteral("The only active tool in Stage 1"));
    railLayout->addWidget(m_codeTool);

    auto *plannedLabel = new QLabel(QStringLiteral("PLANNED"), rail);
    plannedLabel->setProperty("muted", true);
    railLayout->addSpacing(14);
    railLayout->addWidget(plannedLabel);
    railLayout->addSpacing(2);

    struct PlannedTool {
        const char *name;
        const char *stage;
    };
    const PlannedTool planned[] = {
        {"Sprites", "stage 5 - sprite and palette editor"},
        {"Map", "stage 6 - 8x8 tile map editor"},
        {"Audio", "stage 6 - WAV import and sound slots"},
        {"Rooms", "later - multiple game screens"},
        {"UI", "later - menus and HUD"},
        {"3D", "later - the first version is 2D"},
    };
    for (const PlannedTool &t : planned) {
        auto *b = new QToolButton(rail);
        b->setText(QString::fromUtf8(t.name));
        b->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        b->setEnabled(false);
        b->setToolTip(QStringLiteral("Planned - %1").arg(QString::fromUtf8(t.stage)));
        b->setAccessibleDescription(QStringLiteral("Planned tool, not available yet"));
        railLayout->addWidget(b);
    }

    railLayout->addStretch(1);

    auto *stage = new QLabel(
        QStringLiteral("Stage 1: projects.\nCode editing and saving are live."), rail);
    stage->setProperty("muted", true);
    stage->setWordWrap(true);
    railLayout->addWidget(stage);

    bodyLayout->addWidget(rail);

    // ----------------------------------------------------------- centre
    auto *splitter = new QSplitter(Qt::Vertical, body);
    splitter->setChildrenCollapsible(false);

    auto *centre = new QWidget(splitter);
    auto *centreLayout = new QVBoxLayout(centre);
    centreLayout->setContentsMargins(0, 0, 0, 0);
    centreLayout->setSpacing(0);

    auto *fileBar = new QFrame(centre);
    fileBar->setProperty("role", "bar");
    fileBar->setFixedHeight(34);
    auto *fileBarLayout = new QHBoxLayout(fileBar);
    fileBarLayout->setContentsMargins(14, 2, 10, 2);
    m_fileLabel = new QLabel(QStringLiteral("src/main.es"), fileBar);
    m_fileLabel->setProperty("muted", true);
    m_fileLabel->setObjectName(QStringLiteral("fileLabel"));
    m_lintSummary = new QLabel(QString(), fileBar);
    m_lintSummary->setProperty("muted", true);
    m_lintSummary->setObjectName(QStringLiteral("lintSummary"));
    fileBarLayout->addWidget(m_fileLabel);
    fileBarLayout->addStretch(1);
    fileBarLayout->addWidget(m_lintSummary);
    centreLayout->addWidget(fileBar);

    m_editor = new CodeEditor(centre);
    m_editor->setAccessibleName(QStringLiteral("Game code"));
    m_editor->setAccessibleDescription(
        QStringLiteral("EasyScript source of the open project, file src/main.es"));
    m_editor->setPlaceholderText(QStringLiteral("This project has no code in src/main.es yet."));
    centreLayout->addWidget(m_editor, 1);

    connect(m_editor, &QPlainTextEdit::textChanged, this, [this] {
        if (!m_project.isOpen()) return;
        if (!m_dirty) {
            m_dirty = true;
            updateSaveButton();
            emit dirtyChanged(true);
        }
        // Lint a moment later so typing does not restart the check on every key.
        QTimer::singleShot(250, this, [this] { runLint(); });
    });

    // ------------------------------------------------------------- dock
    auto *dock = new QWidget(splitter);
    auto *dockLayout = new QVBoxLayout(dock);
    dockLayout->setContentsMargins(0, 0, 0, 0);
    dockLayout->setSpacing(0);

    auto *dockHeader = new QFrame(dock);
    dockHeader->setProperty("role", "bar");
    dockHeader->setFixedHeight(32);
    auto *dockHeaderLayout = new QHBoxLayout(dockHeader);
    dockHeaderLayout->setContentsMargins(14, 2, 10, 2);
    auto *dockTitle = new QLabel(QStringLiteral("ERRORS & LOG"), dockHeader);
    dockTitle->setProperty("muted", true);
    dockTitle->setAccessibleName(QStringLiteral("Errors & Log"));
    auto *dockNote = new QLabel(
        QStringLiteral("live syntax check - not a parser, the Bravo runtime stays the judge"),
        dockHeader);
    dockNote->setProperty("muted", true);
    dockHeaderLayout->addWidget(dockTitle);
    dockHeaderLayout->addStretch(1);
    dockHeaderLayout->addWidget(dockNote);
    dockLayout->addWidget(dockHeader);

    m_log = new LogPanel(dock);
    dockLayout->addWidget(m_log, 1);
    connect(m_log, &LogPanel::diagnosticActivated, this, &Workspace::goToLine);

    splitter->addWidget(centre);
    splitter->addWidget(dock);
    splitter->setStretchFactor(0, 3);
    splitter->setStretchFactor(1, 1);
    splitter->setSizes({560, 190});

    bodyLayout->addWidget(splitter, 1);
    root->addWidget(body, 1);
}

void Workspace::setProject(const Project &project) {
    m_project = project;
    updateHeader();
    loadScript();
    m_dirty = false;
    updateSaveButton();
    emit dirtyChanged(false);
}

void Workspace::clearProject() {
    m_project = Project();
    m_editor->clear();
    m_log->setDiagnostics({});
    m_lintSummary->clear();
    updateHeader();
    m_dirty = false;
    updateSaveButton();
    emit dirtyChanged(false);
}

void Workspace::updateSaveButton() {
    if (m_saveButton) m_saveButton->setEnabled(m_project.isOpen() && m_dirty);
}

void Workspace::updateHeader() {
    if (!m_project.isOpen()) {
        m_projectName->setText(QStringLiteral("-"));
        m_projectPath->setText(QString());
        m_fileLabel->setText(QStringLiteral("src/main.es"));
        return;
    }
    m_projectName->setText(m_project.name);
    m_projectPath->setText(m_project.rootPath);
    m_projectPath->setToolTip(m_project.rootPath);
    m_fileLabel->setText(m_project.entryPath);
}

bool Workspace::loadScript() {
    if (!m_project.isOpen()) return false;

    QString text;
    QString error;
    if (!ProjectStore::readScript(m_project, &text, &error)) {
        m_editor->setPlainText(QString());
        m_log->addError(error);
        return false;
    }
    m_editor->setPlainText(text);
    runLint();
    m_dirty = false;
    updateSaveButton();
    emit dirtyChanged(false);
    return true;
}

QString Workspace::scriptText() const { return m_editor->toPlainText(); }

void Workspace::markSaved() {
    m_dirty = false;
    updateSaveButton();
    emit dirtyChanged(false);
}

void Workspace::runLint() {
    if (!m_project.isOpen()) {
        m_log->setDiagnostics({});
        return;
    }
    const QVector<Diagnostic> diags = lintEasyScript(m_editor->toPlainText());
    m_log->setDiagnostics(diags);

    int errors = 0;
    for (const Diagnostic &d : diags)
        if (d.severity == Diagnostic::Error) ++errors;

    if (diags.isEmpty()) {
        m_lintSummary->setText(QStringLiteral("syntax: no issues"));
    } else {
        const int warnings = diags.size() - errors;
        const QString errorText =
            errors == 1 ? QStringLiteral("1 error") : QStringLiteral("%1 errors").arg(errors);
        const QString warningText = warnings == 1 ? QStringLiteral("1 warning")
                                                  : QStringLiteral("%1 warnings").arg(warnings);
        m_lintSummary->setText(QStringLiteral("%1, %2").arg(errorText, warningText));
    }
}

void Workspace::goToLine(int line) {
    if (line <= 0) return;
    const QTextBlock block = m_editor->document()->findBlockByLineNumber(line - 1);
    if (!block.isValid()) return;

    QTextCursor cursor(block);
    m_editor->setTextCursor(cursor);
    m_editor->centerCursor();
    m_editor->setFocus();
}

void Workspace::focusEditor() { m_editor->setFocus(); }

} // namespace bravoge

#include "workspace.moc"
