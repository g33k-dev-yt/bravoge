#include "ui/workspace.h"

#include "bravoge/project/assets.h"
#include "bravoge/project/easyscript_lint.h"
#include "bravoge/project/preview.h"
#include "bravoge/project/recovery.h"
#include "bravoge/ui/theme.h"
#include "ui/audio_panel.h"
#include "ui/easyscript_highlighter.h"
#include "ui/log_panel.h"
#include "ui/map_editor.h"
#include "ui/sprite_editor.h"

#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QFrame>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QPainter>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSplitter>
#include <QStackedWidget>
#include <QStyle>
#include <QTextBlock>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>

namespace bravoge {

// ----------------------------------------------------------------- code editor

/// A plain text editor with line numbers, a highlighted current line,
/// EasyScript syntax colouring and small conveniences: Enter keeps (and grows)
/// indentation, a closing brace outdents its line, Tab inserts four spaces and
/// Ctrl+/ toggles a "#" comment.
class CodeEditor : public QPlainTextEdit {
    Q_OBJECT

public:
    explicit CodeEditor(QWidget *parent = nullptr);

    int lineNumberAreaWidth() const;
    void paintLineNumbers(QPaintEvent *event);

protected:
    void resizeEvent(QResizeEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;

private slots:
    void updateLineNumberAreaWidth();
    void updateLineNumberArea(const QRect &rect, int dy);
    void highlightCurrentLine();

private:
    void toggleComment();

    QWidget *m_numbers = nullptr;
    EasyScriptHighlighter *m_highlighter = nullptr;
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
    m_highlighter = new EasyScriptHighlighter(document());

    connect(this, &QPlainTextEdit::blockCountChanged, this,
            &CodeEditor::updateLineNumberAreaWidth);
    connect(this, &QPlainTextEdit::updateRequest, this, &CodeEditor::updateLineNumberArea);
    connect(this, &QPlainTextEdit::cursorPositionChanged, this,
            &CodeEditor::highlightCurrentLine);

    updateLineNumberAreaWidth();
    highlightCurrentLine();
}

namespace {
const QString kIndentUnit = QStringLiteral("    ");

QString leadingWhitespace(const QString &line) {
    int i = 0;
    while (i < line.size() && (line.at(i) == QLatin1Char(' ') || line.at(i) == QLatin1Char('\t')))
        ++i;
    return line.left(i);
}
} // namespace

void CodeEditor::keyPressEvent(QKeyEvent *event) {
    // ---- Enter: keep the line's indentation, add one step after "{" and put
    // a closing "}" that sat after the cursor back on its own, outdented line.
    if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter) {
        if (event->modifiers() & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier)) {
            QPlainTextEdit::keyPressEvent(event);
            return;
        }
        QTextCursor cursor = textCursor();
        const QString line = cursor.block().text();
        const int col = cursor.positionInBlock();
        const QString before = line.left(col);
        const QString after = line.mid(col);
        const QString base = leadingWhitespace(line);
        const bool opensBlock = before.trimmed().endsWith(QLatin1Char('{'));
        const bool closesNext = after.trimmed().startsWith(QLatin1Char('}'));
        const QString insideIndent = base + (opensBlock ? kIndentUnit : QString());

        if (closesNext) {
            // Pressing Enter between "{" and "}": the brace keeps the outer
            // indentation, the cursor lands on the fresh inner line.
            QString closeIndent = base;
            if (!opensBlock && base.endsWith(kIndentUnit)) closeIndent.chop(kIndentUnit.size());
            cursor.beginEditBlock();
            cursor.insertText(QStringLiteral("\n") + insideIndent + QStringLiteral("\n") + closeIndent);
            cursor.movePosition(QTextCursor::Up, QTextCursor::MoveAnchor);
            cursor.movePosition(QTextCursor::EndOfBlock, QTextCursor::MoveAnchor);
            cursor.endEditBlock();
            setTextCursor(cursor);
            ensureCursorVisible();
            return;
        }

        cursor.beginEditBlock();
        cursor.insertText(QStringLiteral("\n") + insideIndent);
        cursor.endEditBlock();
        setTextCursor(cursor);
        ensureCursorVisible();
        return;
    }

    // ---- Tab: four spaces, the width the tab stop already shows.
    if (event->key() == Qt::Key_Tab && event->modifiers() == Qt::NoModifier) {
        textCursor().insertText(kIndentUnit);
        return;
    }

    // ---- "}": when the line so far is only indentation, step back one level.
    if (event->text() == QLatin1String("}") &&
        !(event->modifiers() & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier))) {
        QTextCursor cursor = textCursor();
        const QString lineBefore = cursor.block().text().left(cursor.positionInBlock());
        if (!cursor.hasSelection() && !lineBefore.isEmpty() && lineBefore.trimmed().isEmpty() &&
            lineBefore.endsWith(kIndentUnit)) {
            cursor.beginEditBlock();
            cursor.setPosition(cursor.position() - kIndentUnit.size(), QTextCursor::KeepAnchor);
            cursor.removeSelectedText();
            cursor.insertText(QStringLiteral("}"));
            cursor.endEditBlock();
            setTextCursor(cursor);
            return;
        }
    }

    // ---- Ctrl+/: comment or uncomment the current line / selected lines.
    if (event->key() == Qt::Key_Slash && (event->modifiers() & Qt::ControlModifier) &&
        !(event->modifiers() & (Qt::AltModifier | Qt::ShiftModifier))) {
        toggleComment();
        return;
    }

    QPlainTextEdit::keyPressEvent(event);
}

void CodeEditor::toggleComment() {
    QTextCursor cursor = textCursor();
    const int selectionStart = cursor.selectionStart();
    const int selectionEnd = cursor.selectionEnd();
    QTextBlock first = document()->findBlock(selectionStart);
    QTextBlock last = document()->findBlock(selectionEnd);
    if (!first.isValid()) return;
    if (cursor.hasSelection() && last.isValid() && selectionEnd == last.position() &&
        last != first) {
        // The selection ends right before `last` (at the start of its line):
        // that line is not really selected.
        last = last.previous();
    }
    if (!last.isValid()) last = first;

    // Commenting adds "# " in front of the indentation; uncommenting happens
    // only when every line in the range is already commented.
    bool allCommented = true;
    for (QTextBlock b = first; b.isValid(); b = b.next()) {
        const QString t = b.text().trimmed();
        if (!t.isEmpty() && !t.startsWith(QLatin1Char('#'))) allCommented = false;
        if (b == last) break;
    }

    cursor.beginEditBlock();
    for (QTextBlock b = first; b.isValid(); b = b.next()) {
        const QString text = b.text();
        const bool blank = text.trimmed().isEmpty();
        if (!(allCommented && blank)) {
            const int indent = leadingWhitespace(text).size();
            QTextCursor edit(b);
            if (allCommented) {
                // Remove "# " or "#" right after the indentation.
                const int hash = text.indexOf(QLatin1Char('#'), indent);
                if (hash >= 0) {
                    int count = 1;
                    if (hash + 1 < text.size() && text.at(hash + 1) == QLatin1Char(' ')) count = 2;
                    edit.setPosition(b.position() + hash);
                    edit.setPosition(b.position() + hash + count, QTextCursor::KeepAnchor);
                    edit.removeSelectedText();
                }
            } else {
                // Comment in place, keeping the line's indentation.
                edit.setPosition(b.position() + indent);
                edit.insertText(QStringLiteral("# "));
            }
        }
        if (b == last) break;
    }
    cursor.endEditBlock();
    // Leave the cursor (or selection) on the edited lines.
    setTextCursor(cursor);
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

Workspace::Workspace(QWidget *parent) : QWidget(parent) {
    m_preview = new QProcess(this);
    m_autosaveTimer = new QTimer(this);
    m_autosaveTimer->setInterval(20000); // periodic while there is unsaved work
    buildUi();

    auto logLine = [this](const QString &text, bool error) {
        if (error)
            m_log->addError(text);
        else
            m_log->addInfo(text);
    };
    connect(m_autosaveTimer, &QTimer::timeout, this, [this] { autosaveNow(); });

    // Sprites, palette, maps and audio report through the same Log as the
    // script, and every unsaved change funnels into one dirty state.
    connect(m_spriteEditor, &SpriteEditor::dirtyChanged, this, [this](bool) { refreshDirty(); });
    connect(m_mapEditor, &MapEditor::dirtyChanged, this, [this](bool) { refreshDirty(); });
    connect(m_spriteEditor, &SpriteEditor::documentChanged, this, [this] {
        m_mapEditor->syncSprites(m_spriteEditor->document(), m_spriteEditor->palette());
    });
    connect(m_spriteEditor, &SpriteEditor::saveRequested, this, &Workspace::saveRequested);
    connect(m_mapEditor, &MapEditor::saveRequested, this, &Workspace::saveRequested);
    connect(m_spriteEditor, &SpriteEditor::logMessage, this, logLine);
    connect(m_mapEditor, &MapEditor::logMessage, this, logLine);
    connect(m_audioPanel, &AudioPanel::logMessage, this, logLine);

    connect(m_preview, &QProcess::started, this, &Workspace::onPreviewStarted);
    connect(m_preview, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this,
            &Workspace::onPreviewFinished);
    connect(m_preview, &QProcess::errorOccurred, this, &Workspace::onPreviewError);
    connect(m_preview, &QProcess::readyReadStandardError, this, &Workspace::onPreviewStderr);
    connect(m_preview, &QProcess::readyReadStandardOutput, this, &Workspace::onPreviewStdout);
}

Workspace::~Workspace() { shutdownPreview(); }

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

    // Preview and export are live (Stages 3-4): these labels say what the
    // Bravo runtime and the exporter did last, in words. No state is carried
    // by a tooltip or a colour alone.
    m_previewStatus = new QLabel(QStringLiteral("Preview: not started (F5)"), bar);
    m_previewStatus->setProperty("muted", true);
    m_previewStatus->setObjectName(QStringLiteral("previewStatus"));
    barLayout->addWidget(m_previewStatus);

    m_exportStatus = new QLabel(QStringLiteral("Export: not built yet"), bar);
    m_exportStatus->setProperty("muted", true);
    m_exportStatus->setObjectName(QStringLiteral("exportStatus"));
    m_exportStatus->setToolTip(
        QStringLiteral("No .brv package has been built for this project yet."));
    barLayout->addWidget(m_exportStatus);

    m_saveButton = new QPushButton(QStringLiteral("Save"), bar);
    m_saveButton->setProperty("role", "primary");
    m_saveButton->setObjectName(QStringLiteral("saveButton"));
    // Ctrl+S belongs to the window-wide QAction; putting the same shortcut on
    // the button too would make Qt treat it as an ambiguous shortcut.
    m_saveButton->setToolTip(
        QStringLiteral("Save the script, sprites, maps and the project (Ctrl+S)"));
    m_saveButton->setAccessibleDescription(
        QStringLiteral("Writes src/main.es, assets/palette.json, assets/sprites.png, "
                       "assets/sprites.json, assets/maps/*.json and bravo.project.json"));
    m_saveButton->setEnabled(false); // nothing to save until the user edits
    connect(m_saveButton, &QPushButton::clicked, this, &Workspace::saveRequested);
    barLayout->addWidget(m_saveButton);

    m_runButton = new QPushButton(QStringLiteral("Run"), bar);
    m_runButton->setObjectName(QStringLiteral("runButton"));
    m_runButton->setToolTip(
        QStringLiteral("Save and run the game in the Bravo runtime (F5)"));
    m_runButton->setAccessibleDescription(
        QStringLiteral("Runs src/main.es with the Bravo runtime installed on this PC"));
    m_runButton->setEnabled(false); // no project open yet
    connect(m_runButton, &QPushButton::clicked, this, &Workspace::runRequested);
    barLayout->addWidget(m_runButton);

    m_stopButton = new QPushButton(QStringLiteral("Stop"), bar);
    m_stopButton->setObjectName(QStringLiteral("stopButton"));
    m_stopButton->setToolTip(QStringLiteral("Stop the running preview (Shift+F5)"));
    m_stopButton->setAccessibleDescription(
        QStringLiteral("Closes the Bravo runtime window started by Run"));
    m_stopButton->setEnabled(false);
    connect(m_stopButton, &QPushButton::clicked, this, &Workspace::stopRequested);
    barLayout->addWidget(m_stopButton);

    m_exportButton = new QPushButton(QStringLiteral("Export"), bar);
    m_exportButton->setObjectName(QStringLiteral("exportButton"));
    m_exportButton->setEnabled(false); // no project open yet
    m_exportButton->setToolTip(
        QStringLiteral("Check the project and build the .brv package (Ctrl+E)"));
    m_exportButton->setAccessibleDescription(
        QStringLiteral("Validates the script, assets and limits, then writes the .brv game "
                       "package into the project's exports folder"));
    connect(m_exportButton, &QPushButton::clicked, this, &Workspace::exportRequested);
    barLayout->addWidget(m_exportButton);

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

    // Every tool is a checkable button that stays selected; clicking the active
    // one again does not uncheck it. Only the tools on this rail switch pages.
    auto makeTool = [rail, railLayout](const QString &text, const QString &name,
                                       const QString &tip, const QString &description) {
        auto *b = new QToolButton(rail);
        b->setObjectName(name);
        b->setText(text);
        b->setProperty("role", "tool");
        b->setCheckable(true);
        b->setAutoExclusive(true);
        b->setToolButtonStyle(Qt::ToolButtonTextOnly);
        b->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        b->setToolTip(tip);
        b->setAccessibleName(text);
        b->setAccessibleDescription(description);
        railLayout->addWidget(b);
        return b;
    };
    m_codeTool = makeTool(QStringLiteral("Code"), QStringLiteral("codeTool"),
                          QStringLiteral("EasyScript editor: src/main.es"),
                          QStringLiteral("Edit the game script and read live checks and runtime errors"));
    m_codeTool->setChecked(true);
    connect(m_codeTool, &QToolButton::clicked, this, [this] { selectTool(Tool::Code); });
    m_spriteTool = makeTool(
        QStringLiteral("Sprites"), QStringLiteral("spriteTool"),
        QStringLiteral("Sprite and palette editor: assets/sprites.png + assets/sprites.json"),
        QStringLiteral("Draw sprites on the sheet and edit the project palette"));
    connect(m_spriteTool, &QToolButton::clicked, this, [this] { selectTool(Tool::Sprites); });
    m_mapTool = makeTool(QStringLiteral("Map"), QStringLiteral("mapTool"),
                         QStringLiteral("Tile map editor: assets/maps/*.json"),
                         QStringLiteral("Paint tile maps, preview the whole map and pick tiles from the sheet"));
    connect(m_mapTool, &QToolButton::clicked, this, [this] { selectTool(Tool::Map); });
    m_audioTool = makeTool(QStringLiteral("Audio"), QStringLiteral("audioTool"),
                           QStringLiteral("WAV import and sound ids: assets/audio/*.wav"),
                           QStringLiteral("Import WAV files and see the play() id of every sound"));
    connect(m_audioTool, &QToolButton::clicked, this, [this] { selectTool(Tool::Audio); });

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
        QStringLiteral("Stage 6: code, preview (F5), sprites, maps, audio and .brv export are "
                       "live.\nAutosave keeps a recovery copy of unsaved work.\nRooms, UI and "
                       "3D are planned."),
        rail);
    stage->setProperty("muted", true);
    stage->setWordWrap(true);
    railLayout->addWidget(stage);

    bodyLayout->addWidget(rail);

    // ----------------------------------------------------------- centre
    auto *splitter = new QSplitter(Qt::Vertical, body);
    splitter->setChildrenCollapsible(false);

    m_toolStack = new QStackedWidget(splitter);
    m_toolStack->setObjectName(QStringLiteral("toolStack"));

    auto *centre = new QWidget(m_toolStack);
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
    m_cursorLabel = new QLabel(QStringLiteral("Ln 1, Col 1"), fileBar);
    m_cursorLabel->setProperty("muted", true);
    m_cursorLabel->setObjectName(QStringLiteral("cursorPosition"));
    m_lintSummary = new QLabel(QString(), fileBar);
    m_lintSummary->setProperty("muted", true);
    m_lintSummary->setObjectName(QStringLiteral("lintSummary"));
    fileBarLayout->addWidget(m_fileLabel);
    fileBarLayout->addStretch(1);
    fileBarLayout->addWidget(m_cursorLabel);
    fileBarLayout->addSpacing(14);
    fileBarLayout->addWidget(m_lintSummary);
    centreLayout->addWidget(fileBar);

    m_editor = new CodeEditor(centre);
    m_editor->setAccessibleName(QStringLiteral("Game code"));
    m_editor->setAccessibleDescription(
        QStringLiteral("EasyScript source of the open project, file src/main.es"));
    m_editor->setPlaceholderText(QStringLiteral("This project has no code in src/main.es yet."));
    centreLayout->addWidget(m_editor, 1);

    auto updateCursorLabel = [this] {
        const QTextCursor cursor = m_editor->textCursor();
        m_cursorLabel->setText(QStringLiteral("Ln %1, Col %2")
                                   .arg(cursor.blockNumber() + 1)
                                   .arg(cursor.positionInBlock() + 1));
    };
    connect(m_editor, &QPlainTextEdit::cursorPositionChanged, this, updateCursorLabel);
    updateCursorLabel();

    connect(m_editor, &QPlainTextEdit::textChanged, this, [this] {
        if (!m_project.isOpen() || m_loading) return;
        if (!m_scriptDirty) {
            m_scriptDirty = true;
            refreshDirty();
        }
        // Findings from the Bravo runtime describe the text that ran; once the
        // text changes they are out of date, so drop them and let the live
        // checks fill the Problems list again.
        if (!m_runtimeDiagnostics.isEmpty()) {
            m_runtimeDiagnostics.clear();
            refreshProblems();
        }
        // The last preview no longer matches the editor: say so until Run is
        // pressed again.
        if (m_phase != PreviewPhase::Idle) {
            m_previewStale = true;
            updatePreviewStatus();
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

    // The stacked pages above the dock: Code, Sprites, Map and Audio. Only the
    // active page is visible; the dock stays in place for every tool.
    m_toolStack->addWidget(centre);
    m_spriteEditor = new SpriteEditor(m_toolStack);
    m_spriteEditor->setObjectName(QStringLiteral("spriteEditorPage"));
    m_toolStack->addWidget(m_spriteEditor);
    m_mapEditor = new MapEditor(m_toolStack);
    m_mapEditor->setObjectName(QStringLiteral("mapEditorPage"));
    m_toolStack->addWidget(m_mapEditor);
    m_audioPanel = new AudioPanel(m_toolStack);
    m_audioPanel->setObjectName(QStringLiteral("audioPanelPage"));
    m_toolStack->addWidget(m_audioPanel);
    m_toolStack->setCurrentIndex(0);

    splitter->addWidget(m_toolStack);
    splitter->addWidget(dock);
    splitter->setStretchFactor(0, 3);
    splitter->setStretchFactor(1, 1);
    splitter->setSizes({560, 190});

    bodyLayout->addWidget(splitter, 1);
    root->addWidget(body, 1);
}

void Workspace::setProject(const Project &project) {
    shutdownPreview();
    resetPreviewState();
    m_settingProject = true;
    m_project = project;
    m_tool = Tool::Code;
    m_exportedOnce = false;
    if (m_autosaveTimer) m_autosaveTimer->stop();
    updateHeader();

    loadScript(); // sets m_scriptDirty = false and lints the script

    // Sprites and palette first: the map editor's tile picker is built from
    // them. m_loading keeps the panel signals from arming autosave too early.
    m_loading = true;
    QString error;
    if (!m_spriteEditor->setProject(project, &error) && !error.isEmpty())
        m_log->addError(QStringLiteral("Sprites: ") + error);
    if (!m_mapEditor->setProject(project, m_spriteEditor->document(),
                                 m_spriteEditor->palette(), &error) &&
        !error.isEmpty())
        m_log->addError(QStringLiteral("Maps: ") + error);
    m_audioPanel->setProject(project);
    m_loading = false;

    selectTool(Tool::Code);
    m_exportStatus->setText(QStringLiteral("Export: not built yet"));
    m_exportStatus->setToolTip(
        QStringLiteral("No .brv package has been built for this project yet."));
    m_exportStatus->setProperty("muted", true);
    m_exportStatus->setProperty("preview", QString());
    m_exportStatus->style()->unpolish(m_exportStatus);
    m_exportStatus->style()->polish(m_exportStatus);

    m_dirty = false;
    // refreshDirty() must still see m_settingProject: with nothing unsaved it
    // removes a stale recovery copy, but the copy of a project that is only
    // being opened has to survive until MainWindow has offered it to the user.
    refreshDirty();
    m_settingProject = false;
    updateRunButtons();
    updatePreviewStatus();
    emit dirtyChanged(m_dirty);
}

void Workspace::clearProject() {
    shutdownPreview();
    resetPreviewState();
    m_settingProject = true;
    if (m_autosaveTimer) m_autosaveTimer->stop();
    m_project = Project();
    m_loading = true;
    m_editor->clear();
    m_loading = false;
    m_scriptDirty = false;
    m_exportedOnce = false;
    m_lintDiagnostics.clear();
    m_log->setDiagnostics({});
    m_lintSummary->clear();
    m_spriteEditor->clear();
    m_mapEditor->clear();
    m_audioPanel->clear();
    updateHeader();
    selectTool(Tool::Code);
    m_exportStatus->setText(QStringLiteral("Export: not built yet"));
    m_exportStatus->setToolTip(
        QStringLiteral("No .brv package has been built for this project yet."));
    m_exportStatus->setProperty("muted", true);
    m_exportStatus->setProperty("preview", QString());
    m_exportStatus->style()->unpolish(m_exportStatus);
    m_exportStatus->style()->polish(m_exportStatus);
    m_dirty = false;
    m_settingProject = false;
    updateSaveButton();
    updateRunButtons();
    updatePreviewStatus();
    emit dirtyChanged(false);
}

void Workspace::updateSaveButton() {
    if (m_saveButton) m_saveButton->setEnabled(m_project.isOpen() && m_dirty);
    if (m_exportButton) m_exportButton->setEnabled(m_project.isOpen());
}

void Workspace::refreshDirty() {
    bool now = false;
    if (m_project.isOpen())
        now = m_scriptDirty || m_spriteEditor->isDirty() || m_mapEditor->isDirty();
    const bool changed = now != m_dirty;
    m_dirty = now;
    updateSaveButton();

    if (m_dirty) {
        if (!m_loading && !m_settingProject && m_autosaveTimer && !m_autosaveTimer->isActive())
            m_autosaveTimer->start();
        if (changed && m_exportedOnce && !m_loading && !m_settingProject) {
            m_exportedOnce = false;
            setExportStatus(QStringLiteral("Export out of date - export again (Ctrl+E)"),
                            QStringLiteral("The project changed after the last export. Export "
                                           "again to update the .brv package."),
                            false, false);
        }
    } else {
        if (m_autosaveTimer) m_autosaveTimer->stop();
        // Nothing unsaved any more: the recovery copy is stale and is removed.
        if (m_project.isOpen() && !m_settingProject && !m_loading) removeRecovery(m_project);
    }

    if (changed) emit dirtyChanged(m_dirty);
}

void Workspace::selectTool(Tool tool) {
    m_tool = tool;
    if (m_toolStack) {
        int index = 0;
        switch (tool) {
        case Tool::Code: index = 0; break;
        case Tool::Sprites: index = 1; break;
        case Tool::Map: index = 2; break;
        case Tool::Audio: index = 3; break;
        }
        m_toolStack->setCurrentIndex(index);
    }
    updateToolButtons();
}

void Workspace::updateToolButtons() {
    if (m_codeTool) m_codeTool->setChecked(m_tool == Tool::Code);
    if (m_spriteTool) m_spriteTool->setChecked(m_tool == Tool::Sprites);
    if (m_mapTool) m_mapTool->setChecked(m_tool == Tool::Map);
    if (m_audioTool) m_audioTool->setChecked(m_tool == Tool::Audio);
}

void Workspace::setExportStatus(const QString &text, const QString &toolTip, bool error,
                                bool exported) {
    if (!m_exportStatus) return;
    // Only a successful export makes the package on disk current; a refusal,
    // a failure or the "out of date" note all leave nothing current to keep.
    m_exportedOnce = exported;
    m_exportStatus->setText(text);
    m_exportStatus->setToolTip(toolTip);
    m_exportStatus->setProperty("muted", !error);
    m_exportStatus->setProperty("preview", error ? QStringLiteral("error") : QString());
    m_exportStatus->style()->unpolish(m_exportStatus);
    m_exportStatus->style()->polish(m_exportStatus);
}

bool Workspace::saveAssets(QString *error) {
    auto fail = [&](const QString &message) {
        if (error) *error = message;
        return false;
    };
    if (!m_project.isOpen()) return fail(QStringLiteral("There is no open project."));

    if (m_spriteEditor->hasDocument() && m_spriteEditor->isDirty()) {
        QString err;
        if (!m_spriteEditor->save(&err))
            return fail(err.isEmpty() ? QStringLiteral("The sprite sheet could not be saved.")
                                      : err);
    }
    if (m_mapEditor->hasMap() && m_mapEditor->isDirty()) {
        QString err;
        if (!m_mapEditor->save(&err))
            return fail(err.isEmpty() ? QStringLiteral("The map could not be saved.") : err);
    }
    refreshDirty();
    return true;
}

bool Workspace::autosaveNow() {
    if (!m_project.isOpen() || !m_dirty) return false;

    RecoveryState state;
    state.savedAt = QDateTime::currentDateTimeUtc();
    state.script = m_editor->toPlainText();
    if (m_spriteEditor->hasDocument()) {
        state.palette = m_spriteEditor->palette().colors;
        if (m_spriteEditor->isDirty()) {
            state.hasSprites = true;
            state.spritePng = m_spriteEditor->pngBytes();
            state.spriteJson = m_spriteEditor->jsonText();
        }
    }
    if (m_mapEditor->hasMap() && m_mapEditor->isDirty()) {
        QString stem;
        const QString json = m_mapEditor->mapJsonForRecovery(&stem);
        if (!json.isEmpty()) state.maps.append({stem, json});
    }

    const bool first = !recoveryExists(m_project);
    QString error;
    if (!writeRecovery(m_project, state, &error)) {
        m_log->addError(QStringLiteral("Autosave: ") + error);
        return false;
    }
    if (first)
        m_log->addInfo(QStringLiteral("Autosave: keeping a recovery copy of unsaved work in "
                                      ".bravoge/recovery.json (updated automatically, never "
                                      "replaces project files)"));
    return true;
}

void Workspace::applyRecoveryState(const RecoveryState &state) {
    if (!m_project.isOpen()) return;

    m_loading = true;
    m_editor->setPlainText(state.script);
    m_loading = false;
    m_scriptDirty = true;

    QStringList restored;
    restored << QStringLiteral("src/main.es");
    if (state.hasSprites) {
        QString err;
        if (m_spriteEditor->applyRecovery(state.spritePng, state.spriteJson, state.palette,
                                          &err)) {
            restored << QStringLiteral("sprites and palette");
        } else {
            m_log->addError(QStringLiteral("Recovery: ") + err);
        }
    }
    for (const RecoveryMap &m : state.maps) {
        QString err;
        if (m_mapEditor->applyRecoveryMap(m.stem, m.json, &err))
            restored << QStringLiteral("maps/%1").arg(m.stem);
        else
            m_log->addError(QStringLiteral("Recovery: ") + err);
    }

    // Runtime findings described the old text; re-check the restored script.
    m_runtimeDiagnostics.clear();
    runLint();
    if (m_phase != PreviewPhase::Idle) {
        m_previewStale = true;
        updatePreviewStatus();
    }
    refreshDirty();
    m_log->addInfo(QStringLiteral("Recovery: restored %1 from the autosave copy. Save to keep it.")
                       .arg(restored.join(QStringLiteral(", "))));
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
        // Never leave the previous project's text in the editor.
        m_loading = true;
        m_editor->setPlainText(QString());
        m_loading = false;
        m_scriptDirty = false;
        m_lintDiagnostics.clear();
        m_log->setDiagnostics({});
        m_lintSummary->clear();
        refreshDirty();
        m_log->addError(error);
        return false;
    }
    m_loading = true;
    m_editor->setPlainText(text);
    m_loading = false;
    m_runtimeDiagnostics.clear();
    runLint();
    m_scriptDirty = false;
    refreshDirty();
    return true;
}

QString Workspace::scriptText() const { return m_editor->toPlainText(); }

void Workspace::markSaved() {
    m_scriptDirty = false;
    m_spriteEditor->markSaved();
    m_mapEditor->markSaved();
    if (m_autosaveTimer) m_autosaveTimer->stop();
    refreshDirty(); // removes the recovery copy once nothing is unsaved
    updateSaveButton();
}

void Workspace::refreshProblems() {
    QVector<Diagnostic> all = m_lintDiagnostics;
    all += m_runtimeDiagnostics;
    m_log->setDiagnostics(all);

    int errors = 0;
    for (const Diagnostic &d : all)
        if (d.severity == Diagnostic::Error) ++errors;

    if (all.isEmpty()) {
        m_lintSummary->setText(QStringLiteral("syntax: no issues"));
    } else {
        const int warnings = all.size() - errors;
        const QString errorText =
            errors == 1 ? QStringLiteral("1 error") : QStringLiteral("%1 errors").arg(errors);
        const QString warningText = warnings == 1 ? QStringLiteral("1 warning")
                                                  : QStringLiteral("%1 warnings").arg(warnings);
        m_lintSummary->setText(QStringLiteral("%1, %2").arg(errorText, warningText));
    }
}

void Workspace::runLint() {
    if (!m_project.isOpen()) {
        m_lintDiagnostics.clear();
        m_log->setDiagnostics({});
        return;
    }
    m_lintDiagnostics = lintEasyScript(m_editor->toPlainText());
    refreshProblems();
}

void Workspace::goToLine(int line) {
    if (line <= 0) return;
    const QTextBlock block = m_editor->document()->findBlockByLineNumber(line - 1);
    if (!block.isValid()) return;
    selectTool(Tool::Code);

    QTextCursor cursor(block);
    m_editor->setTextCursor(cursor);
    m_editor->centerCursor();
    m_editor->setFocus();
}

void Workspace::focusEditor() {
    selectTool(Tool::Code);
    m_editor->setFocus();
}

// --------------------------------------------------------------------- preview

bool Workspace::isPreviewRunning() const {
    return m_preview && m_preview->state() != QProcess::NotRunning;
}

QString Workspace::previewStatusText() const {
    return m_previewStatus ? m_previewStatus->text() : QString();
}

void Workspace::shutdownPreview() {
    if (!m_preview || m_preview->state() == QProcess::NotRunning) return;
    m_previewReset = true;
    m_preview->kill();
    m_preview->waitForFinished(3000);
    m_previewReset = false;
    m_stopRequested = false;
}

void Workspace::resetPreviewState() {
    m_stderrBuffer.clear();
    m_stdoutBuffer.clear();
    m_runtimeDiagnostics.clear();
    m_previewSearched.clear();
    m_previewDetail.clear();
    m_previewRuntime.clear();
    m_phase = PreviewPhase::Idle;
    m_previewStale = false;
    m_stopRequested = false;
    m_runtimeErrorSeen = false;
}

bool Workspace::startPreview() {
    if (!m_project.isOpen() || isPreviewRunning()) return false;

    const QString scriptPath = QDir(m_project.rootPath).filePath(m_project.entryPath);
    m_runtimeDiagnostics.clear();
    m_stderrBuffer.clear();
    m_stdoutBuffer.clear();
    m_stopRequested = false;
    m_runtimeErrorSeen = false;
    m_previewStale = false;
    m_previewDetail.clear();

    if (!QFileInfo::exists(scriptPath)) {
        m_phase = PreviewPhase::Unavailable;
        m_previewDetail =
            QStringLiteral("%1 does not exist. Save the project before running it.")
                .arg(QDir::toNativeSeparators(scriptPath));
        m_log->addError(QStringLiteral("Preview: ") + m_previewDetail);
        refreshProblems();
        updatePreviewStatus();
        updateRunButtons();
        emit previewStateChanged();
        return false;
    }

    QString searched;
    const QString runtime = findBravoRuntime(&searched);
    m_previewSearched = searched;
    if (runtime.isEmpty()) {
        m_phase = PreviewPhase::Unavailable;
        m_previewDetail =
            QStringLiteral("No Bravo runtime was found. Install Bravo (bravo.exe in "
                           "%ProgramFiles%\\Bravo) or set BRAVO_RUNTIME to the full path of "
                           "bravo.exe. Tried: %1")
                .arg(searched.split(QLatin1Char('\n')).join(QStringLiteral("; ")));
        m_log->addError(QStringLiteral("Bravo runtime not found. Install Bravo (bravo.exe in "
                                       "%ProgramFiles%\\Bravo) or set BRAVO_RUNTIME to the full "
                                       "path of bravo.exe. Tried: %1")
                            .arg(searched.split(QLatin1Char('\n')).join(QStringLiteral("; "))));
        refreshProblems();
        updatePreviewStatus();
        updateRunButtons();
        emit previewStateChanged();
        return false;
    }

    m_phase = PreviewPhase::Starting;
    m_previewRuntime = runtime;
    // The Problems list shows the live checks again until Bravo reports.
    refreshProblems();
    m_log->addInfo(QStringLiteral("Preview: starting Bravo runtime (%1) on %2")
                       .arg(QDir::toNativeSeparators(runtime),
                            QDir::toNativeSeparators(scriptPath)));
    m_preview->setWorkingDirectory(m_project.rootPath);
    m_preview->start(runtime, {scriptPath});

    updatePreviewStatus();
    updateRunButtons();
    emit previewStateChanged();
    return true;
}

void Workspace::stopPreview() {
    if (!isPreviewRunning() || m_stopRequested) return;
    m_stopRequested = true;
    m_phase = PreviewPhase::Stopping;
    m_preview->terminate();
    // A console process or a stuck game may ignore terminate(); make sure Stop
    // always ends the preview.
    QTimer::singleShot(1000, this, [this] {
        if (m_preview && m_preview->state() != QProcess::NotRunning && m_stopRequested)
            m_preview->kill();
    });
    updatePreviewStatus();
    updateRunButtons();
    emit previewStateChanged();
}

void Workspace::updateRunButtons() {
    const bool open = m_project.isOpen();
    const bool active = isPreviewRunning();
    const bool stopping = m_phase == PreviewPhase::Stopping;
    if (m_runButton) m_runButton->setEnabled(open && !active && !stopping);
    if (m_stopButton) m_stopButton->setEnabled(open && active && !stopping && !m_stopRequested);
}

void Workspace::updatePreviewStatus() {
    if (!m_previewStatus) return;

    QString text;
    QString look; // "", "running", "error" or "stale" - text always says it too
    bool muted = true;

    switch (m_phase) {
    case PreviewPhase::Idle:
        text = QStringLiteral("Preview: not started (F5)");
        break;
    case PreviewPhase::Starting:
        text = QStringLiteral("Preview: starting...");
        break;
    case PreviewPhase::Running:
        text = QStringLiteral("Preview: running");
        look = QStringLiteral("running");
        muted = false;
        break;
    case PreviewPhase::Stopping:
        text = QStringLiteral("Preview: stopping...");
        break;
    case PreviewPhase::Stopped:
        text = QStringLiteral("Preview: stopped");
        break;
    case PreviewPhase::StoppedWithErrors:
        text = QStringLiteral("Preview: stopped with errors");
        look = QStringLiteral("error");
        muted = false;
        break;
    case PreviewPhase::Unavailable:
        text = QStringLiteral("Preview: unavailable - see Log");
        look = QStringLiteral("error");
        muted = false;
        break;
    }

    // After an error (or any finished preview) an edit makes the last result
    // out of date; say so in words until Run is pressed again.
    if (m_previewStale && m_project.isOpen() && m_phase != PreviewPhase::Running &&
        m_phase != PreviewPhase::Starting && m_phase != PreviewPhase::Stopping &&
        m_phase != PreviewPhase::Idle) {
        text = QStringLiteral("Preview out of date - run again (F5)");
        look = QStringLiteral("stale");
        muted = false;
    }

    QString tip;
    if (m_phase == PreviewPhase::Unavailable && !m_previewDetail.isEmpty()) {
        tip = m_previewDetail;
    } else if (m_previewStale && look == QLatin1String("stale")) {
        tip = QStringLiteral("The script changed after the last preview. Run again (F5) to "
                             "see the current version.");
    } else if (!m_previewRuntime.isEmpty() &&
               (m_phase == PreviewPhase::Running || m_phase == PreviewPhase::Starting)) {
        tip = QStringLiteral("Bravo runtime: %1").arg(QDir::toNativeSeparators(m_previewRuntime));
    }

    m_previewStatus->setText(text);
    m_previewStatus->setProperty("muted", muted);
    m_previewStatus->setProperty("preview", look);
    m_previewStatus->setToolTip(tip);
    m_previewStatus->style()->unpolish(m_previewStatus);
    m_previewStatus->style()->polish(m_previewStatus);
}

void Workspace::onPreviewStarted() {
    if (m_previewReset) return;
    m_phase = PreviewPhase::Running;
    updatePreviewStatus();
    updateRunButtons();
    emit previewStateChanged();
}

void Workspace::onPreviewFinished(int exitCode, QProcess::ExitStatus status) {
    if (m_previewReset) return;

    consumeStderr();
    consumeStdout();
    // Flush last lines that had no trailing newline before the process exited.
    if (!m_stderrBuffer.isEmpty()) {
        const QString rest = QString::fromUtf8(m_stderrBuffer).trimmed();
        m_stderrBuffer.clear();
        if (!rest.isEmpty()) handleStderrLine(rest);
    }
    if (!m_stdoutBuffer.isEmpty()) {
        const QString rest = QString::fromUtf8(m_stdoutBuffer).trimmed();
        m_stdoutBuffer.clear();
        if (!rest.isEmpty()) handleStdoutLine(rest);
    }

    const bool stopRequested = m_stopRequested;
    m_stopRequested = false;

    if (stopRequested) {
        m_log->addInfo(QStringLiteral("Preview: stopped by user"));
        m_phase = m_runtimeErrorSeen ? PreviewPhase::StoppedWithErrors : PreviewPhase::Stopped;
    } else if (status == QProcess::CrashExit) {
        m_log->addError(QStringLiteral("Preview: the Bravo runtime crashed"));
        m_phase = PreviewPhase::StoppedWithErrors;
    } else if (m_runtimeErrorSeen) {
        // The error rows are already in the Log and the Problems list.
        m_log->addInfo(QStringLiteral("Preview: stopped with errors"));
        m_phase = PreviewPhase::StoppedWithErrors;
    } else if (exitCode != 0) {
        m_log->addError(
            QStringLiteral("Preview: the Bravo runtime stopped with exit code %1").arg(exitCode));
        m_phase = PreviewPhase::StoppedWithErrors;
    } else {
        m_log->addInfo(QStringLiteral("Preview: stopped"));
        m_phase = PreviewPhase::Stopped;
    }

    updatePreviewStatus();
    updateRunButtons();
    emit previewStateChanged();
}

void Workspace::onPreviewError(QProcess::ProcessError error) {
    if (m_previewReset) return;
    // Crashes also end with finished(CrashExit), which reports them; only a
    // process that never started needs its own message.
    if (error != QProcess::FailedToStart) return;

    m_stopRequested = false;
    m_phase = PreviewPhase::Unavailable;
    m_previewDetail = QStringLiteral("Could not start the Bravo runtime (%1): %2")
                          .arg(QDir::toNativeSeparators(m_previewRuntime),
                               m_preview->errorString());
    m_log->addError(QStringLiteral("Preview: ") + m_previewDetail);
    updatePreviewStatus();
    updateRunButtons();
    emit previewStateChanged();
}

void Workspace::onPreviewStderr() {
    if (m_previewReset) return;
    consumeStderr();
}

void Workspace::onPreviewStdout() {
    if (m_previewReset) return;
    consumeStdout();
}

void Workspace::consumeStderr() {
    if (!m_preview) return;
    m_stderrBuffer += m_preview->readAllStandardError();
    int newline = -1;
    while ((newline = m_stderrBuffer.indexOf('\n')) >= 0) {
        QByteArray raw = m_stderrBuffer.left(newline);
        m_stderrBuffer.remove(0, newline + 1);
        if (raw.endsWith('\r')) raw.chop(1);
        const QString line = QString::fromUtf8(raw).trimmed();
        if (!line.isEmpty()) handleStderrLine(line);
    }
}

void Workspace::consumeStdout() {
    if (!m_preview) return;
    m_stdoutBuffer += m_preview->readAllStandardOutput();
    int newline = -1;
    while ((newline = m_stdoutBuffer.indexOf('\n')) >= 0) {
        QByteArray raw = m_stdoutBuffer.left(newline);
        m_stdoutBuffer.remove(0, newline + 1);
        if (raw.endsWith('\r')) raw.chop(1);
        const QString line = QString::fromUtf8(raw).trimmed();
        if (!line.isEmpty()) handleStdoutLine(line);
    }
}

void Workspace::handleStderrLine(const QString &line) {
    const ParsedRuntimeLine parsed = parseBravoStderrLine(line);
    m_runtimeErrorSeen = true;

    if (parsed.kind == ParsedRuntimeLine::Located ||
        parsed.kind == ParsedRuntimeLine::RuntimeError) {
        const int column = parsed.column > 0 ? parsed.column : 1;
        Diagnostic d;
        d.line = parsed.line;
        d.column = column;
        d.severity = Diagnostic::Error;
        if (parsed.kind == ParsedRuntimeLine::RuntimeError && !parsed.functionName.isEmpty())
            d.message = QStringLiteral("Bravo runtime in %1(): %2")
                            .arg(parsed.functionName, parsed.message);
        else
            d.message = QStringLiteral("Bravo runtime: %1").arg(parsed.message);
        d.suggestion = line; // full runtime line in the problem's tooltip
        m_runtimeDiagnostics.append(d);

        // Log the raw problem first (that selects the Log tab), then refresh
        // the Problems list, which selects the clickable Problems tab.
        m_log->addError(QStringLiteral("Bravo runtime: %1 (main.es:%2:%3)")
                            .arg(parsed.message)
                            .arg(parsed.line)
                            .arg(column));
        refreshProblems();
        updatePreviewStatus();
        return;
    }

    // stderr without a source location is still the runtime reporting a problem.
    m_log->addError(line.startsWith(QStringLiteral("Bravo:"))
                        ? line
                        : QStringLiteral("Bravo: %1").arg(line));
    updatePreviewStatus();
}

void Workspace::handleStdoutLine(const QString &line) { m_log->addInfo(line); }

} // namespace bravoge

#include "workspace.moc"
