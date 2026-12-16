#include "ui/workspace.h"

#include "bravoge/project/assets.h"
#include "bravoge/project/easyscript_lint.h"
#include "bravoge/project/preview.h"
#include "bravoge/project/recovery.h"
#include "bravoge/ui/theme.h"
#include "ui/audio_panel.h"
#include "ui/easyscript_highlighter.h"
#include "ui/inspector_panel.h"
#include "ui/log_panel.h"

#include "bravoge/project/file_watch.h"
#include "bravoge/project/package.h"
#include "ui/extras_editors.h"
#include "ui/map_editor.h"
#include "ui/pixel_icons.h"
#include "ui/project_panel.h"
#include "ui/scene_view.h"
#include "ui/sprite_editor.h"

#include <QDateTime>
#include <QDir>
#include <QFileDialog>
#include <QCheckBox>
#include <QDialog>
#include <QSaveFile>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QFrame>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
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
        // The Scene view, the object thumbnails and the Inspector's sprite
        // list follow sprite and palette edits at once.
        syncSceneSprites();
    });
    connect(m_spriteEditor, &SpriteEditor::saveRequested, this, &Workspace::saveRequested);
    connect(m_mapEditor, &MapEditor::saveRequested, this, &Workspace::saveRequested);
    connect(m_spriteEditor, &SpriteEditor::logMessage, this, logLine);
    connect(m_mapEditor, &MapEditor::logMessage, this, logLine);
    connect(m_audioPanel, &AudioPanel::logMessage, this, logLine);

    auto extrasEdited = [this] {
        if (!m_project.isOpen() || m_loading) return;
        if (!m_sceneMode) enterSceneMode(QStringLiteral("edited the Rooms / UI / 3D data"));
        m_extras = Extras();
        m_extras.rooms = m_roomsEditor->document();
        m_extras.ui = m_uiEditor->document();
        m_extras.world3d = m_threeDEditor->document();
        m_extrasDirty = true;
        if (m_editingCustom.isEmpty() && m_editingPreset.isEmpty()) syncEditorToContext();
        if (!m_runtimeDiagnostics.isEmpty()) m_runtimeDiagnostics.clear();
        if (m_phase != PreviewPhase::Idle) {
            m_previewStale = true;
            updatePreviewStatus();
        }
        refreshDirty();
        runLint();
    };
    connect(m_roomsEditor, &RoomsEditor::edited, this, extrasEdited);
    connect(m_uiEditor, &UiEditor::edited, this, extrasEdited);
    connect(m_threeDEditor, &ThreeDEditor::edited, this, extrasEdited);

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

    auto makeBarButton = [bar, barLayout](const QString &text, const QString &name, PixelIcon icon,
                                          const QString &tip, const QString &description) {
        auto *b = new QPushButton(text, bar);
        b->setObjectName(name);
        b->setIcon(pixelIcon(icon));
        b->setIconSize(QSize(18, 18));
        b->setToolTip(tip);
        b->setAccessibleDescription(description);
        barLayout->addWidget(b);
        return b;
    };

    m_saveButton = makeBarButton(
        QStringLiteral("Save"), QStringLiteral("saveButton"), PixelIcon::Save,
        QStringLiteral("Save the script, scene, scripts, sprites, maps and the project (Ctrl+S)"),
        QStringLiteral("Writes src/main.es, objects.json, scripts/*.es, assets/palette.json, "
                       "assets/sprites.png, assets/sprites.json, assets/maps/*.json and "
                       "bravo.project.json"));
    m_saveButton->setProperty("role", "primary");
    // Ctrl+S belongs to the window-wide QAction; putting the same shortcut on
    // the button too would make Qt treat it as an ambiguous shortcut.
    m_saveButton->setEnabled(false); // nothing to save until the user edits
    connect(m_saveButton, &QPushButton::clicked, this, &Workspace::saveRequested);

    m_runButton = makeBarButton(
        QStringLiteral("Run"), QStringLiteral("runButton"), PixelIcon::Play,
        QStringLiteral("Save and run the game in the Bravo runtime (F5)"),
        QStringLiteral("Runs src/main.es with the Bravo runtime installed on this PC"));
    m_runButton->setProperty("role", "play");
    m_runButton->setEnabled(false); // no project open yet
    connect(m_runButton, &QPushButton::clicked, this, &Workspace::runRequested);

    m_stopButton = makeBarButton(
        QStringLiteral("Stop"), QStringLiteral("stopButton"), PixelIcon::Stop,
        QStringLiteral("Stop the running preview (Shift+F5)"),
        QStringLiteral("Closes the Bravo runtime window started by Run"));
    m_stopButton->setEnabled(false);
    connect(m_stopButton, &QPushButton::clicked, this, &Workspace::stopRequested);

    m_exportButton = makeBarButton(
        QStringLiteral("Export"), QStringLiteral("exportButton"), PixelIcon::Export,
        QStringLiteral("Check the project and build the .brv package (Ctrl+E)"),
        QStringLiteral("Validates the script, assets and limits, then writes the .brv game "
                       "package into the project's exports folder"));
    m_exportButton->setEnabled(false); // no project open yet
    connect(m_exportButton, &QPushButton::clicked, this, &Workspace::exportRequested);

    root->addWidget(bar);

    // --------------------------------------------------------------- body
    auto *body = new QWidget(this);
    auto *bodyLayout = new QHBoxLayout(body);
    bodyLayout->setContentsMargins(0, 0, 0, 0);
    bodyLayout->setSpacing(0);

    // Icon tool rail on the far left, like a pixel game maker's tool column.
    auto *rail = new QFrame(body);
    rail->setProperty("role", "rail");
    rail->setFixedWidth(76);
    auto *railLayout = new QVBoxLayout(rail);
    railLayout->setContentsMargins(5, 10, 5, 10);
    railLayout->setSpacing(4);

    auto makeTool = [rail, railLayout](const QString &text, const QString &name, PixelIcon icon,
                                       const QString &tip, const QString &description) {
        auto *b = new QToolButton(rail);
        b->setObjectName(name);
        b->setText(text);
        b->setIcon(pixelIcon(icon));
        b->setIconSize(QSize(24, 24));
        b->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
        b->setProperty("role", "tool");
        b->setCheckable(true);
        b->setAutoExclusive(true);
        b->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        b->setToolTip(tip);
        b->setAccessibleName(text);
        b->setAccessibleDescription(description);
        railLayout->addWidget(b);
        return b;
    };
    m_sceneTool = makeTool(
        QStringLiteral("Scene"), QStringLiteral("sceneTool"), PixelIcon::Scene,
        QStringLiteral("Scene view: objects on the 160x120 screen at 4x (640x480), "
                       "objects.json + scripts/*.es"),
        QStringLiteral("Place objects on the game screen and drag scripts onto them; BravoGE "
                       "generates src/main.es from the scene"));
    m_sceneTool->setChecked(true);
    connect(m_sceneTool, &QToolButton::clicked, this, [this] { selectTool(Tool::Scene); });
    m_codeTool = makeTool(
        QStringLiteral("Code"), QStringLiteral("codeTool"), PixelIcon::Code,
        QStringLiteral("EasyScript editor: src/main.es in plain mode, scripts/<id>.es in "
                       "Scene mode"),
        QStringLiteral("Edit the game script and read live checks and runtime errors"));
    connect(m_codeTool, &QToolButton::clicked, this, [this] { selectTool(Tool::Code); });
    m_spriteTool = makeTool(
        QStringLiteral("Sprites"), QStringLiteral("spriteTool"), PixelIcon::Sprites,
        QStringLiteral("Sprite and palette editor: assets/sprites.png + assets/sprites.json"),
        QStringLiteral("Draw sprites on the sheet and edit the project palette"));
    connect(m_spriteTool, &QToolButton::clicked, this, [this] { selectTool(Tool::Sprites); });
    m_mapTool = makeTool(QStringLiteral("Maps"), QStringLiteral("mapTool"), PixelIcon::Map,
                         QStringLiteral("Tile map editor: assets/maps/*.json"),
                         QStringLiteral("Paint tile maps, preview the whole map and pick tiles "
                                        "from the sheet"));
    connect(m_mapTool, &QToolButton::clicked, this, [this] { selectTool(Tool::Map); });
    m_audioTool = makeTool(
        QStringLiteral("Audio"), QStringLiteral("audioTool"), PixelIcon::Audio,
        QStringLiteral("WAV import and sound ids: assets/audio/*.wav"),
        QStringLiteral("Import WAV files and see the play() id of every sound"));
    connect(m_audioTool, &QToolButton::clicked, this, [this] { selectTool(Tool::Audio); });

    m_roomsTool = makeTool(
        QStringLiteral("Rooms"), QStringLiteral("roomsTool"), PixelIcon::Rooms,
        QStringLiteral("Rooms tool: multiple screens, spawn points and exits (rooms.json)"),
        QStringLiteral("Define rooms with their background, tile map, spawn point and exits "
                       "to other rooms; the generated game switches rooms when the player "
                       "reaches a doorway"));
    connect(m_roomsTool, &QToolButton::clicked, this, [this] { selectTool(Tool::Rooms); });
    m_uiTool = makeTool(
        QStringLiteral("UI"), QStringLiteral("uiTool"), PixelIcon::Ui,
        QStringLiteral("UI / HUD tool: labels, panels and bars on the 160x120 screen (ui.json)"),
        QStringLiteral("Place HUD labels, panels and meters that the generated game draws on "
                       "top of the scene"));
    connect(m_uiTool, &QToolButton::clicked, this, [this] { selectTool(Tool::Ui); });
    m_threeDTool = makeTool(
        QStringLiteral("3D"), QStringLiteral("threeDTool"), PixelIcon::ThreeD,
        QStringLiteral("3D tool: wireframe cubes, pyramids and octahedrons (world3d.json)"),
        QStringLiteral("Place wireframe 3D meshes; the generated EasyScript projects and "
                       "draws them with line() in the real Bravo runtime"));
    connect(m_threeDTool, &QToolButton::clicked, this, [this] { selectTool(Tool::ThreeD); });
    railLayout->addStretch(1);

    bodyLayout->addWidget(rail);

    // ------------------------------------------------- left / centre / right
    auto *mainSplit = new QSplitter(Qt::Horizontal, body);
    mainSplit->setObjectName(QStringLiteral("mainSplit"));
    mainSplit->setChildrenCollapsible(false);

    m_projectPanel = new ProjectPanel;
    m_projectPanel->setProjectOpen(false);

    auto *centreSplit = new QSplitter(Qt::Vertical);
    centreSplit->setObjectName(QStringLiteral("centreSplit"));
    centreSplit->setChildrenCollapsible(false);

    m_toolStack = new QStackedWidget(centreSplit);
    m_toolStack->setObjectName(QStringLiteral("toolStack"));
    // The stack holds wide tool pages (the sprite editor); letting the layout
    // ask for the widest one would push the whole window off a laptop screen.
    m_toolStack->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Expanding);

    // ---- Scene page (index 0)
    auto *scenePage = new QWidget(m_toolStack);
    scenePage->setObjectName(QStringLiteral("scenePage"));
    auto *sceneLayout = new QVBoxLayout(scenePage);
    sceneLayout->setContentsMargins(0, 0, 0, 0);
    sceneLayout->setSpacing(0);
    m_sceneView = new SceneView(scenePage);
    sceneLayout->addWidget(m_sceneView, 1);

    // ---- Code page (index 1)
    auto *centre = new QWidget(m_toolStack);
    centre->setObjectName(QStringLiteral("codePage"));
    auto *centreLayout = new QVBoxLayout(centre);
    centreLayout->setContentsMargins(0, 0, 0, 0);
    centreLayout->setSpacing(0);

    auto *fileBar = new QFrame(centre);
    fileBar->setProperty("role", "bar");
    fileBar->setFixedHeight(34);
    auto *fileBarLayout = new QHBoxLayout(fileBar);
    fileBarLayout->setContentsMargins(14, 2, 10, 2);
    fileBarLayout->setSpacing(8);
    m_fileLabel = new QLabel(QStringLiteral("src/main.es"), fileBar);
    m_fileLabel->setProperty("muted", true);
    m_fileLabel->setObjectName(QStringLiteral("fileLabel"));
    QPushButton *mainViewButton = new QPushButton(QStringLiteral("Show src/main.es"), fileBar);
    m_showMainButton = mainViewButton;
    mainViewButton->setObjectName(QStringLiteral("showMainScriptButton"));
    mainViewButton->setProperty("compact", true);
    mainViewButton->setVisible(false);
    mainViewButton->setToolTip(QStringLiteral(
        "Back to src/main.es: the hand-written script in plain mode, the generated one in "
        "Scene mode"));
    connect(mainViewButton, &QPushButton::clicked, this, [this] {
        m_editingCustom.clear();
        m_editingPreset.clear();
        refreshEditorContext();
        if (m_project.isOpen() && m_sceneMode) {
            syncEditorToContext();
            runLint();
        }
        m_projectPanel->setActiveScript(QString());
    });
    m_cursorLabel = new QLabel(QStringLiteral("Ln 1, Col 1"), fileBar);
    m_cursorLabel->setProperty("muted", true);
    m_cursorLabel->setObjectName(QStringLiteral("cursorPosition"));
    m_lintSummary = new QLabel(QString(), fileBar);
    m_lintSummary->setProperty("muted", true);
    m_lintSummary->setObjectName(QStringLiteral("lintSummary"));
    fileBarLayout->addWidget(m_fileLabel);
    fileBarLayout->addWidget(mainViewButton);
    fileBarLayout->addStretch(1);
    fileBarLayout->addWidget(m_cursorLabel);
    fileBarLayout->addSpacing(14);
    fileBarLayout->addWidget(m_lintSummary);
    centreLayout->addWidget(fileBar);

    m_editor = new CodeEditor(centre);
    m_editor->setAccessibleName(QStringLiteral("Game code"));
    m_editor->setAccessibleDescription(
        QStringLiteral("EasyScript source: src/main.es, or a custom script from scripts/"));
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
        if (m_editor->isReadOnly()) return;
        if (!m_editingCustom.isEmpty()) {
            // A custom script is open: the editor IS scripts/<id>.es.
            if (CustomScript *cs = findCustomScript(m_editingCustom))
                cs->text = m_editor->toPlainText();
            m_sceneDirty = true;
        }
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

    // ---- bottom dock: Problems / Log + PICO-8 style console prompt
    auto *dock = new QWidget(centreSplit);
    dock->setObjectName(QStringLiteral("bottomDock"));
    auto *dockLayout = new QVBoxLayout(dock);
    dockLayout->setContentsMargins(0, 0, 0, 0);
    dockLayout->setSpacing(0);

    auto *dockHeader = new QFrame(dock);
    dockHeader->setProperty("role", "bar");
    dockHeader->setFixedHeight(30);
    auto *dockHeaderLayout = new QHBoxLayout(dockHeader);
    dockHeaderLayout->setContentsMargins(14, 2, 10, 2);
    auto *dockTitle = new QLabel(QStringLiteral("PROBLEMS / LOG"), dockHeader);
    dockTitle->setProperty("role", "dockTitle");
    dockTitle->setAccessibleName(QStringLiteral("Errors & Log"));
    auto *dockNote = new QLabel(
        QStringLiteral("live syntax check - not a parser, the Bravo runtime stays the judge"),
        dockHeader);
    dockNote->setProperty("muted", true);
    dockNote->setProperty("small", true);
    auto *saveLogButton = new QPushButton(QStringLiteral("Save Log..."), dockHeader);
    saveLogButton->setObjectName(QStringLiteral("saveLogButton"));
    saveLogButton->setProperty("compact", true);
    saveLogButton->setToolTip(QStringLiteral("Write the whole Log to a text file"));
    connect(saveLogButton, &QPushButton::clicked, this, [this] {
        if (!m_project.isOpen()) return;
        const QString suggested = QDir(m_project.rootPath).filePath(QStringLiteral("bravoge.log"));
        const QString path = QFileDialog::getSaveFileName(
            this, QStringLiteral("Save Log"), suggested,
            QStringLiteral("Log files (*.log *.txt);;All files (*)"));
        if (path.isEmpty()) return;
        QString error;
        if (saveLogToFile(path, &error))
            m_log->addInfo(QStringLiteral("Log saved to %1").arg(QDir::toNativeSeparators(path)));
        else
            m_log->addError(error);
    });
    dockHeaderLayout->addWidget(dockTitle);
    dockHeaderLayout->addStretch(1);
    dockHeaderLayout->addWidget(dockNote);
    dockHeaderLayout->addSpacing(8);
    dockHeaderLayout->addWidget(saveLogButton);
    dockLayout->addWidget(dockHeader);

    m_log = new LogPanel(dock);
    dockLayout->addWidget(m_log, 1);
    connect(m_log, &LogPanel::diagnosticActivated, this, &Workspace::goToLine);

    auto *consoleRow = new QFrame(dock);
    consoleRow->setObjectName(QStringLiteral("consoleRow"));
    consoleRow->setProperty("role", "console");
    auto *consoleLayout = new QHBoxLayout(consoleRow);
    consoleLayout->setContentsMargins(12, 6, 10, 8);
    consoleLayout->setSpacing(8);
    auto *prompt = new QLabel(QStringLiteral(">"), consoleRow);
    prompt->setProperty("role", "prompt");
    prompt->setAccessibleName(QStringLiteral("Console prompt"));
    m_consoleInput = new QLineEdit(consoleRow);
    m_consoleInput->setObjectName(QStringLiteral("consoleInput"));
    m_consoleInput->setPlaceholderText(
        QStringLiteral("console: type help and press Enter (run, stop, save, scene, scripts, ls, "
                       "cat <file>)"));
    m_consoleInput->setAccessibleName(QStringLiteral("Console command"));
    m_consoleInput->setAccessibleDescription(QStringLiteral(
        "Type a console command and press Enter; try help for the full list"));
    consoleLayout->addWidget(prompt);
    consoleLayout->addWidget(m_consoleInput, 1);
    dockLayout->addWidget(consoleRow);

    connect(m_consoleInput, &QLineEdit::returnPressed, this, [this] {
        const QString line = m_consoleInput->text().trimmed();
        m_consoleInput->clear();
        if (line.isEmpty() || !m_project.isOpen()) return;
        m_log->addInfo(QStringLiteral("> ") + line);
        runConsoleCommand(line);
    });

    // ---- the stacked pages: Scene, Code, Sprites, Maps, Audio
    m_toolStack->addWidget(scenePage);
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
    m_roomsEditor = new RoomsEditor(m_toolStack);
    m_toolStack->addWidget(m_roomsEditor);
    m_uiEditor = new UiEditor(m_toolStack);
    m_toolStack->addWidget(m_uiEditor);
    m_threeDEditor = new ThreeDEditor(m_toolStack);
    m_toolStack->addWidget(m_threeDEditor);
    m_toolStack->setCurrentIndex(0);

    centreSplit->addWidget(m_toolStack);
    centreSplit->addWidget(dock);
    centreSplit->setStretchFactor(0, 3);
    centreSplit->setStretchFactor(1, 1);
    centreSplit->setSizes({540, 200});

    m_inspectorPanel = new InspectorPanel;

    mainSplit->addWidget(m_projectPanel);
    mainSplit->addWidget(centreSplit);
    mainSplit->addWidget(m_inspectorPanel);
    mainSplit->setStretchFactor(0, 0);
    mainSplit->setStretchFactor(1, 1);
    mainSplit->setStretchFactor(2, 0);
    mainSplit->setSizes({216, 860, 268});

    bodyLayout->addWidget(mainSplit, 1);
    root->addWidget(body, 1);

    // ------------------------------------------------- Scene wiring (0.2.1)
    connect(m_sceneView, &SceneView::objectSelected, this, &Workspace::onObjectSelected);
    connect(m_sceneView, &SceneView::objectMoved, this, &Workspace::onObjectMoved);
    connect(m_sceneView, &SceneView::scriptDropped, this, &Workspace::onAttachScript);
    connect(m_sceneView, &SceneView::addObjectRequested, this,
            [this](double x, double y) { onAddObject(x, y, QString()); });
    connect(m_sceneView, &SceneView::addObjectWithScriptRequested, this,
            [this](double x, double y, const QString &scriptId) { onAddObject(x, y, scriptId); });

    connect(m_projectPanel, &ProjectPanel::objectSelected, this, &Workspace::onObjectSelected);
    connect(m_projectPanel, &ProjectPanel::addObjectRequested, this, [this] {
        if (!m_project.isOpen()) return;
        // A free spot that walks across the screen, so several clicks in a row
        // do not stack objects on top of each other.
        const int n = m_scene.objects.size();
        const double x = qBound(0.0, 16.0 + (n * 12) % 116, double(Scene::kScreenWidth - 9));
        const double y = qBound(0.0, 16.0 + (n * 10) % 88, double(Scene::kScreenHeight - 9));
        onAddObject(x, y, QString());
    });
    connect(m_projectPanel, &ProjectPanel::removeObjectRequested, this, &Workspace::onRemoveObject);
    connect(m_projectPanel, &ProjectPanel::scriptDroppedOnObject, this, &Workspace::onAttachScript);
    connect(m_projectPanel, &ProjectPanel::scriptActivated, this, &Workspace::onScriptActivated);
    connect(m_projectPanel, &ProjectPanel::newScriptRequested, this, &Workspace::onNewScriptRequested);
    connect(m_projectPanel, &ProjectPanel::deleteScriptRequested, this, &Workspace::onDeleteScript);
    connect(m_projectPanel, &ProjectPanel::assetRequested, this, [this](const QString &kind) {
        if (kind == QLatin1String("sprites")) selectTool(Tool::Sprites);
        else if (kind == QLatin1String("map")) selectTool(Tool::Map);
        else if (kind == QLatin1String("audio")) selectTool(Tool::Audio);
    });

    connect(m_inspectorPanel, &InspectorPanel::nameEdited, this, &Workspace::onObjectNameEdited);
    connect(m_inspectorPanel, &InspectorPanel::spriteEdited, this, &Workspace::onObjectSpriteEdited);
    connect(m_inspectorPanel, &InspectorPanel::positionEdited, this,
            &Workspace::onObjectPositionEdited);
    connect(m_inspectorPanel, &InspectorPanel::drawSpriteEdited, this,
            &Workspace::onObjectDrawSpriteEdited);
    connect(m_inspectorPanel, &InspectorPanel::attachScriptRequested, this,
            &Workspace::onAttachScript);
    connect(m_inspectorPanel, &InspectorPanel::detachScriptRequested, this,
            &Workspace::onDetachScript);
}

// ------------------------------------------------------------------ project

void Workspace::setProject(const Project &project) {
    shutdownPreview();
    resetPreviewState();
    m_settingProject = true;
    m_project = project;
    m_tool = Tool::Code;
    m_exportedOnce = false;
    m_editingCustom.clear();
    m_editingPreset.clear();
    m_selectedObjectId = 0;
    m_sceneMode = false;
    m_scene = Scene();
    m_customScripts.clear();
    m_sceneDirty = false;
    if (m_autosaveTimer) m_autosaveTimer->stop();
    updateHeader();

    // Scene and custom scripts first: what the Code tool shows depends on them.
    if (sceneExists(project)) {
        QString error;
        if (loadScene(project, &m_scene, &error)) {
            m_sceneMode = true;
        } else {
            m_scene = Scene();
            m_log->addError(QStringLiteral("Scene: objects.json could not be read, so the project "
                                           "opens in plain script mode: %1")
                                .arg(error));
        }
        QString scriptError;
        if (!loadCustomScripts(project, &m_customScripts, &scriptError) &&
            !scriptError.isEmpty())
            m_log->addError(QStringLiteral("Scripts: ") + scriptError);
    }
    m_extras = Extras();
    m_extrasDirty = false;
    if (extrasExist(project)) {
        QString extrasError;
        if (loadExtras(project, &m_extras, &extrasError)) {
            if (m_extras.any() && !m_sceneMode) {
                m_sceneMode = true;
                QString scriptError;
                if (!loadCustomScripts(project, &m_customScripts, &scriptError) &&
                    !scriptError.isEmpty())
                    m_log->addError(QStringLiteral("Scripts: ") + scriptError);
            }
        } else {
            m_log->addError(QStringLiteral("Rooms / UI / 3D: ") + extrasError);
            m_extras = Extras();
        }
    }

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
    m_roomsEditor->setMapIds(listMapFiles(project));
    m_roomsEditor->setPalette(m_spriteEditor->palette().colors);
    m_roomsEditor->setDocument(m_extras.rooms);
    m_uiEditor->setPalette(m_spriteEditor->palette().colors);
    m_uiEditor->setDocument(m_extras.ui);
    m_threeDEditor->setPalette(m_spriteEditor->palette().colors);
    m_threeDEditor->setDocument(m_extras.world3d);
    m_loading = false;

    m_projectPanel->setProjectOpen(true);
    m_inspectorPanel->setProjectOpen(true);
    m_inspectorPanel->setSceneMode(m_sceneMode);
    syncSceneSprites();
    m_inspectorPanel->setScripts(m_customScripts);
    refreshSceneUi();
    refreshEditorContext();

    selectTool(m_sceneMode ? Tool::Scene : Tool::Code);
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
    rememberFingerprint();
    updateRunButtons();
    updatePreviewStatus();
    emit dirtyChanged(m_dirty);
    if (m_sceneMode)
        m_log->addInfo(QStringLiteral("Scene mode: %1 object(s) from objects.json; src/main.es "
                                      "is generated from the scene")
                           .arg(m_scene.objects.size()));
}

void Workspace::clearProject() {
    shutdownPreview();
    resetPreviewState();
    m_settingProject = true;
    if (m_autosaveTimer) m_autosaveTimer->stop();
    m_project = Project();
    m_sceneMode = false;
    m_scene = Scene();
    m_customScripts.clear();
    m_extras = Extras();
    m_extrasDirty = false;
    m_fingerprint.clear();
    m_selectedObjectId = 0;
    m_editingCustom.clear();
    m_editingPreset.clear();
    m_sceneDirty = false;
    m_loading = true;
    m_editor->setReadOnly(false);
    m_editor->clear();
    m_roomsEditor->clear();
    m_uiEditor->clear();
    m_threeDEditor->clear();
    m_loading = false;
    m_scriptDirty = false;
    m_exportedOnce = false;
    m_lintDiagnostics.clear();
    m_log->setDiagnostics({});
    m_lintSummary->clear();
    m_spriteEditor->clear();
    m_mapEditor->clear();
    m_audioPanel->clear();
    m_projectPanel->setProjectOpen(false);
    m_inspectorPanel->setProjectOpen(false);
    m_inspectorPanel->setSceneMode(false);
    m_inspectorPanel->setScripts({});
    syncSceneSprites();
    refreshSceneUi();
    refreshEditorContext();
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
        now = m_scriptDirty || m_sceneDirty || m_extrasDirty || m_spriteEditor->isDirty() ||
              m_mapEditor->isDirty();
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
        int index = 1;
        switch (tool) {
        case Tool::Scene: index = 0; break;
        case Tool::Code: index = 1; break;
        case Tool::Sprites: index = 2; break;
        case Tool::Map: index = 3; break;
        case Tool::Audio: index = 4; break;
        case Tool::Rooms: index = 5; break;
        case Tool::Ui: index = 6; break;
        case Tool::ThreeD: index = 7; break;
        }
        m_toolStack->setCurrentIndex(index);
        if (tool == Tool::Rooms && m_project.isOpen())
            m_roomsEditor->setMapIds(listMapFiles(m_project));
    }
    updateToolButtons();
}

void Workspace::updateToolButtons() {
    if (m_sceneTool) m_sceneTool->setChecked(m_tool == Tool::Scene);
    if (m_codeTool) m_codeTool->setChecked(m_tool == Tool::Code);
    if (m_spriteTool) m_spriteTool->setChecked(m_tool == Tool::Sprites);
    if (m_mapTool) m_mapTool->setChecked(m_tool == Tool::Map);
    if (m_audioTool) m_audioTool->setChecked(m_tool == Tool::Audio);
    if (m_roomsTool) m_roomsTool->setChecked(m_tool == Tool::Rooms);
    if (m_uiTool) m_uiTool->setChecked(m_tool == Tool::Ui);
    if (m_threeDTool) m_threeDTool->setChecked(m_tool == Tool::ThreeD);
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
    // Scene mode: objects.json and scripts/<id>.es next to src/main.es (which
    // the main window has already written from scriptText()).
    if (m_sceneMode) {
        QString err;
        if (!saveScene(m_project, m_scene, &err))
            return fail(err.isEmpty() ? QStringLiteral("objects.json could not be saved.") : err);
        if (!saveCustomScripts(m_project, m_customScripts, &err))
            return fail(err.isEmpty() ? QStringLiteral("The scripts could not be saved.") : err);
    }
    if (m_extrasDirty || extrasExist(m_project)) {
        QString err;
        if (!saveExtras(m_project, m_extras, &err))
            return fail(err.isEmpty() ? QStringLiteral("The Rooms / UI / 3D files could not be saved.") : err);
        m_extrasDirty = false;
    }
    refreshDirty();
    return true;
}

bool Workspace::autosaveNow() {
    if (!m_project.isOpen() || !m_dirty) return false;

    RecoveryState state;
    state.savedAt = QDateTime::currentDateTimeUtc();
    state.script = scriptText();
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
    if (m_sceneMode) {
        state.hasScene = true;
        state.sceneJson = sceneJsonText(m_scene);
        state.scripts = m_customScripts;
    }
    if (m_extrasDirty || m_extras.any() || extrasExist(m_project)) {
        state.hasExtras = true;
        state.roomsJson = roomsJsonText(m_extras.rooms);
        state.uiJson = uiJsonText(m_extras.ui);
        state.world3dJson = world3dJsonText(m_extras.world3d);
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

void Workspace::ingestRecoveryAssets(const RecoveryState &state, QStringList *restored) {
    if (state.hasSprites) {
        QString err;
        if (m_spriteEditor->applyRecovery(state.spritePng, state.spriteJson, state.palette,
                                          &err)) {
            restored->append(QStringLiteral("sprites and palette"));
        } else {
            m_log->addError(QStringLiteral("Recovery: ") + err);
        }
    }
    for (const RecoveryMap &m : state.maps) {
        QString err;
        if (m_mapEditor->applyRecoveryMap(m.stem, m.json, &err))
            restored->append(QStringLiteral("maps/%1").arg(m.stem));
        else
            m_log->addError(QStringLiteral("Recovery: ") + err);
    }
}

void Workspace::applyRecoveryState(const RecoveryState &state) {
    if (!m_project.isOpen()) return;

    m_editingCustom.clear();
    m_editingPreset.clear();
    m_selectedObjectId = 0;
    QStringList restored;

    if (state.hasExtras) {
        RoomsDoc rooms;
        UiDoc ui;
        World3D world;
        QString perr;
        if (parseRoomsJson(state.roomsJson, &rooms, &perr) &&
            parseUiJson(state.uiJson, &ui, &perr) &&
            parseWorld3dJson(state.world3dJson, &world, &perr)) {
            m_extras.rooms = rooms;
            m_extras.ui = ui;
            m_extras.world3d = world;
            m_extrasDirty = true;
            m_loading = true;
            m_roomsEditor->setDocument(m_extras.rooms);
            m_uiEditor->setDocument(m_extras.ui);
            m_threeDEditor->setDocument(m_extras.world3d);
            m_loading = false;
            restored << QStringLiteral("rooms.json") << QStringLiteral("ui.json")
                     << QStringLiteral("world3d.json");
        } else {
            m_log->addError(QStringLiteral("Recovery: ") + perr);
        }
    }
    if (state.hasScene) {
        Scene restoredScene;
        QString perr;
        m_loading = true;
        if (parseSceneJson(state.sceneJson, &restoredScene, &perr)) {
            m_scene = restoredScene;
            m_sceneMode = true;
            m_customScripts = state.scripts;
            restored << QStringLiteral("objects.json");
            for (const CustomScript &cs : m_customScripts)
                restored << QStringLiteral("scripts/%1").arg(cs.id);
        } else {
            m_log->addError(QStringLiteral("Recovery: ") + perr);
        }
        m_loading = false;
        ingestRecoveryAssets(state, &restored);
        if (m_sceneMode) {
            m_sceneDirty = true;
            m_scriptDirty = true;
            m_inspectorPanel->setSceneMode(true);
            m_inspectorPanel->setScripts(m_customScripts);
            syncSceneSprites();
            refreshSceneUi();
            refreshEditorContext();
            syncEditorToContext(); // generated src/main.es, read-only
        }
    } else {
        // The autosave copy was made in plain script mode.
        m_sceneMode = false;
        m_scene = Scene();
        m_customScripts.clear();
        m_loading = true;
        m_editor->setPlainText(state.script);
        m_loading = false;
        m_editor->setReadOnly(false);
        m_scriptDirty = true;
        ingestRecoveryAssets(state, &restored);
        restored.prepend(QStringLiteral("src/main.es"));
        m_inspectorPanel->setSceneMode(false);
        m_inspectorPanel->setScripts({});
        syncSceneSprites();
        refreshSceneUi();
        refreshEditorContext();
    }

    // Runtime findings described the old text; re-check the restored script.
    m_runtimeDiagnostics.clear();
    runLint();
    if (m_phase != PreviewPhase::Idle) {
        m_previewStale = true;
        updatePreviewStatus();
    }
    refreshDirty();
    m_log->addInfo(QStringLiteral("Recovery: restored %1 from the autosave copy. Save to keep "
                                  "it.")
                       .arg(restored.join(QStringLiteral(", "))));
}

void Workspace::updateHeader() {
    if (!m_project.isOpen()) {
        m_projectName->setText(QStringLiteral("-"));
        m_projectPath->setText(QString());
        refreshEditorContext();
        return;
    }
    m_projectName->setText(m_project.name);
    m_projectPath->setText(m_project.rootPath);
    m_projectPath->setToolTip(m_project.rootPath);
    refreshEditorContext();
}

bool Workspace::loadScript() {
    if (!m_project.isOpen()) return false;

    m_editingCustom.clear();
    m_editingPreset.clear();
    m_runtimeDiagnostics.clear();

    if (m_sceneMode) {
        // Scene mode: src/main.es is generated. It is shown read-only in the
        // Code tool; the generated text is what Save writes to disk.
        syncEditorToContext();
        refreshEditorContext();
        runLint();
        m_scriptDirty = false;
        refreshDirty();
        return true;
    }

    QString text;
    QString error;
    if (!ProjectStore::readScript(m_project, &text, &error)) {
        // Never leave the previous project's text in the editor.
        m_loading = true;
        m_editor->setPlainText(QString());
        m_loading = false;
        m_editor->setReadOnly(false);
        m_scriptDirty = false;
        m_lintDiagnostics.clear();
        m_log->setDiagnostics({});
        m_lintSummary->clear();
        refreshEditorContext();
        refreshDirty();
        m_log->addError(error);
        return false;
    }
    m_loading = true;
    m_editor->setPlainText(text);
    m_loading = false;
    m_editor->setReadOnly(false);
    refreshEditorContext();
    runLint();
    m_scriptDirty = false;
    refreshDirty();
    return true;
}

QString Workspace::scriptText() const {
    if (m_project.isOpen() && m_sceneMode)
        return generateMainScript(m_scene, m_customScripts, m_extras);
    return m_editor->toPlainText();
}

void Workspace::markSaved() {
    m_scriptDirty = false;
    m_sceneDirty = false;
    m_extrasDirty = false;
    m_spriteEditor->markSaved();
    m_mapEditor->markSaved();
    if (m_autosaveTimer) m_autosaveTimer->stop();
    rememberFingerprint();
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

QString Workspace::currentSourceForLint() const {
    if (m_sceneMode && m_editingCustom.isEmpty() && m_editingPreset.isEmpty())
        return generateMainScript(m_scene, m_customScripts, m_extras);
    return m_editor->toPlainText();
}

void Workspace::runLint() {
    if (!m_project.isOpen()) {
        m_lintDiagnostics.clear();
        m_log->setDiagnostics({});
        return;
    }
    const QString source = currentSourceForLint();
    // Live lint is a convenience; a very large script would freeze typing if
    // checked on every keystroke. The Bravo runtime stays the judge anyway.
    constexpr int kLargeScriptChars = 200000;
    if (source.size() > kLargeScriptChars) {
        // Not "no issues": say plainly that the live check did not run.
        Diagnostic note;
        note.line = 1;
        note.column = 1;
        note.severity = Diagnostic::Warning;
        note.message = QStringLiteral(
            "Large file (%1 KB): live check paused; Run or Export checks it with the Bravo runtime")
                           .arg(source.size() / 1024);
        m_lintDiagnostics = {note};
        refreshProblems();
        m_lintSummary->setText(QStringLiteral("large file (%1 KB) - live check paused")
                                   .arg(source.size() / 1024));
        return;
    }
    m_lintDiagnostics = lintEasyScript(source);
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
    // In Scene mode the scene is the main work surface; the Code tool is for
    // custom scripts and for reading the generated src/main.es.
    if (m_project.isOpen() && m_sceneMode && m_editingCustom.isEmpty() &&
        m_editingPreset.isEmpty()) {
        selectTool(Tool::Scene);
        if (m_sceneView) m_sceneView->setFocus();
        return;
    }
    selectTool(Tool::Code);
    m_editor->setFocus();
}

// ------------------------------------------------------------- Scene (0.2.1)

CustomScript *Workspace::findCustomScript(const QString &id) {
    for (CustomScript &cs : m_customScripts)
        if (cs.id == id) return &cs;
    return nullptr;
}

SceneObject *Workspace::selectedObjectPtr() {
    return m_selectedObjectId != 0 ? m_scene.findObject(m_selectedObjectId) : nullptr;
}

void Workspace::syncSceneSprites() {
    m_sceneView->setSprites(m_spriteEditor->document(), m_spriteEditor->palette());
    m_projectPanel->setSprites(m_spriteEditor->document(), m_spriteEditor->palette());
    QStringList names;
    for (const SpriteRect &r : m_spriteEditor->document().sprites) names << r.name;
    m_inspectorPanel->setSprites(names);
}

void Workspace::refreshSceneUi(bool rebuildInspector) {
    if (m_selectedObjectId != 0 && !m_scene.findObject(m_selectedObjectId)) m_selectedObjectId = 0;
    m_sceneView->setScene(m_scene);
    m_sceneView->setSelectedObject(m_selectedObjectId);
    m_projectPanel->setScene(m_scene, m_selectedObjectId);
    m_projectPanel->setScripts(m_customScripts);
    m_projectPanel->setSceneMode(m_sceneMode);
    m_projectPanel->setActiveScript(!m_editingCustom.isEmpty() ? m_editingCustom : m_editingPreset);
    m_inspectorPanel->setScripts(m_customScripts);
    m_inspectorPanel->setSceneMode(m_sceneMode);
    if (rebuildInspector)
        m_inspectorPanel->showObject(m_scene.findObject(m_selectedObjectId));
}

void Workspace::refreshEditorContext() {
    if (!m_project.isOpen()) {
        m_fileLabel->setText(QStringLiteral("src/main.es"));
        if (m_showMainButton) m_showMainButton->setVisible(false);
        return;
    }
    // "Show src/main.es" only means something while another file (a custom
    // script or a preset) is open in the Code tool.
    if (m_showMainButton)
        m_showMainButton->setVisible(
            m_sceneMode && (!m_editingCustom.isEmpty() || !m_editingPreset.isEmpty()));
    if (!m_editingPreset.isEmpty()) {
        const ScriptPreset *p = findPreset(m_editingPreset);
        m_fileLabel->setText(QStringLiteral("Preset: %1 (built-in - read-only)")
                                 .arg(p ? p->title : m_editingPreset));
    } else if (!m_editingCustom.isEmpty()) {
        m_fileLabel->setText(QStringLiteral("scripts/%1.es").arg(m_editingCustom));
    } else if (m_sceneMode) {
        m_fileLabel->setText(QStringLiteral("%1 (generated from the scene - read-only)")
                                 .arg(m_project.entryPath));
    } else {
        m_fileLabel->setText(m_project.entryPath);
    }
}

void Workspace::syncEditorToContext() {
    if (!m_project.isOpen()) {
        m_loading = true;
        m_editor->clear();
        m_loading = false;
        m_editor->setReadOnly(false);
        return;
    }
    QString text;
    bool readOnly = false;
    if (!m_editingPreset.isEmpty()) {
        const ScriptPreset *p = findPreset(m_editingPreset);
        text = p ? p->source : QString();
        readOnly = true;
    } else if (!m_editingCustom.isEmpty()) {
        const CustomScript *cs = findCustomScript(m_editingCustom);
        text = cs ? cs->text : QString();
        readOnly = false;
    } else if (m_sceneMode) {
        text = generateMainScript(m_scene, m_customScripts, m_extras);
        readOnly = true;
    } else {
        m_editor->setReadOnly(false);
        return; // plain mode: the editor holds the hand-written src/main.es
    }
    m_loading = true;
    m_editor->setPlainText(text);
    m_loading = false;
    m_editor->setReadOnly(readOnly);
    QTextCursor start(m_editor->document());
    m_editor->setTextCursor(start);
}

void Workspace::sceneEdited() {
    m_sceneDirty = true;
    if (!m_runtimeDiagnostics.isEmpty()) m_runtimeDiagnostics.clear();
    if (m_phase != PreviewPhase::Idle) {
        m_previewStale = true;
        updatePreviewStatus();
    }
    if (m_sceneMode && m_editingCustom.isEmpty() && m_editingPreset.isEmpty())
        syncEditorToContext();
    refreshSceneUi();
    refreshDirty();
    runLint();
}

void Workspace::enterSceneMode(const QString &reason) {
    if (m_sceneMode || !m_project.isOpen()) return;
    m_sceneMode = true;
    m_editingCustom.clear();
    m_editingPreset.clear();

    // Switching never throws the hand-written script away: it is kept as a
    // custom script (scripts/<id>.es) so nothing the user wrote is lost.
    const QString old = m_editor->toPlainText();
    if (!old.trimmed().isEmpty()) {
        QString backup = QStringLiteral("main_backup");
        int n = 2;
        while (isPresetScript(backup) || findCustomScript(backup))
            backup = QStringLiteral("main_backup_%1").arg(n++);
        m_customScripts.append({backup, old});
        m_log->addInfo(QStringLiteral("Scene: the hand-written script was kept as "
                                      "scripts/%1.es (it is no longer src/main.es: BravoGE "
                                      "generates src/main.es from the scene)")
                           .arg(backup));
    }
    m_sceneDirty = true;
    m_log->addInfo(QStringLiteral("Scene mode on: %1. src/main.es is now generated from "
                                  "objects.json and the scripts attached to the objects.")
                       .arg(reason));
    refreshSceneUi();
    refreshEditorContext();
    syncEditorToContext();
    refreshDirty();
}

void Workspace::selectObject(int id) {
    if (id != 0 && !m_scene.findObject(id)) id = 0;
    onObjectSelected(id);
}

void Workspace::onObjectSelected(int id) {
    if (!m_scene.findObject(id)) id = 0;
    m_selectedObjectId = id;
    m_sceneView->setSelectedObject(id);
    m_projectPanel->setSelectedObject(id);
    m_inspectorPanel->showObject(m_scene.findObject(id));
}

void Workspace::onAddObject(double x, double y, const QString &scriptId) {
    if (!m_project.isOpen()) return;
    if (!m_sceneMode) enterSceneMode(QStringLiteral("added the first object"));

    QString base = QStringLiteral("object");
    if (!scriptId.isEmpty()) {
        if (const ScriptPreset *p = findPreset(scriptId))
            base = p->id;
        else if (isValidScriptId(scriptId))
            base = scriptId;
    }
    const QString name = m_scene.uniqueObjectName(base);
    const SpriteDocument &doc = m_spriteEditor->document();
    QString sprite;
    if (doc.findSprite(QStringLiteral("hero")))
        sprite = QStringLiteral("hero");
    else if (!doc.sprites.isEmpty())
        sprite = doc.sprites.first().name;

    const QString scriptLabelForLog = scriptId.isEmpty() ? QString() : scriptLabel(scriptId, m_customScripts);
    SceneObject *added = m_scene.addObject(name, sprite, x, y);
    if (!added) {
        m_log->addError(QStringLiteral("Scene: could not add an object named \"%1\".").arg(name));
        return;
    }
    const int newId = added->id;
    if (!scriptId.isEmpty()) {
        if (!isValidScriptRef(scriptId) || scriptKind(scriptId, m_customScripts).isEmpty()) {
            m_log->addError(QStringLiteral("Scene: cannot attach \"%1\" - there is no such script.")
                                .arg(scriptId));
        } else if (!m_scene.attachScript(newId, scriptId)) {
            m_log->addError(QStringLiteral("Scene: could not attach \"%1\" to %2.")
                                .arg(scriptId, name));
        }
    }
    m_selectedObjectId = newId;
    if (!scriptId.isEmpty())
        m_log->addInfo(QStringLiteral("Scene: added object %1 (#%2) at %3, %4 with %5")
                           .arg(name)
                           .arg(newId)
                           .arg(x)
                           .arg(y)
                           .arg(scriptLabelForLog));
    else
        m_log->addInfo(QStringLiteral("Scene: added object %1 (#%2) at %3, %4")
                           .arg(name)
                           .arg(newId)
                           .arg(x)
                           .arg(y));
    sceneEdited();
}

void Workspace::onRemoveObject(int id) {
    const SceneObject *o = m_scene.findObject(id);
    if (!o) return;
    const QString name = o->name;
    if (!m_scene.removeObject(id)) return;
    if (m_selectedObjectId == id) m_selectedObjectId = 0;
    m_log->addInfo(QStringLiteral("Scene: removed object %1 (#%2)").arg(name).arg(id));
    sceneEdited();
}

void Workspace::onObjectMoved(int id, double x, double y) {
    if (!m_scene.findObject(id)) return;
    if (!m_scene.moveObject(id, x, y)) return;
    sceneEdited();
}

void Workspace::onObjectNameEdited(int id, const QString &name) {
    SceneObject *o = m_scene.findObject(id);
    if (!o || o->name == name) return;
    QString reason;
    if (!isValidObjectName(name, &reason)) {
        m_log->addError(QStringLiteral("Scene: %1").arg(reason));
        refreshSceneUi();
        return;
    }
    if (m_scene.hasObjectNamed(name)) {
        m_log->addError(QStringLiteral("Scene: an object named \"%1\" already exists.").arg(name));
        refreshSceneUi();
        return;
    }
    const QString old = o->name;
    o->name = name;
    m_log->addInfo(QStringLiteral("Scene: renamed %1 (#%2) to %3").arg(old).arg(id).arg(name));
    sceneEdited();
}

void Workspace::onObjectSpriteEdited(int id, const QString &sprite) {
    SceneObject *o = m_scene.findObject(id);
    if (!o || o->sprite == sprite) return;
    o->sprite = sprite;
    m_log->addInfo(sprite.isEmpty()
                       ? QStringLiteral("Scene: %1 no longer draws a sprite").arg(o->name)
                       : QStringLiteral("Scene: %1 now uses sprite \"%2\"").arg(o->name, sprite));
    sceneEdited();
}

void Workspace::onObjectPositionEdited(int id, double x, double y) {
    if (!m_scene.findObject(id)) return;
    if (!m_scene.moveObject(id, x, y)) return;
    sceneEdited();
}

void Workspace::onObjectDrawSpriteEdited(int id, bool draw) {
    SceneObject *o = m_scene.findObject(id);
    if (!o || o->drawSprite == draw) return;
    o->drawSprite = draw;
    m_log->addInfo(QStringLiteral("Scene: %1 %2")
                       .arg(o->name, draw ? QStringLiteral("draws its sprite before scripts")
                                          : QStringLiteral("no longer draws its sprite")));
    sceneEdited();
}

void Workspace::onAttachScript(int objectId, const QString &scriptId) {
    if (!m_project.isOpen()) return;
    const SceneObject *o = m_scene.findObject(objectId);
    if (!o) {
        m_log->addError(QStringLiteral("Scene: cannot attach %1 - there is no object #%2.")
                            .arg(scriptId)
                            .arg(objectId));
        return;
    }
    const QString objectName = o->name;
    if (!isValidScriptRef(scriptId)) {
        m_log->addError(QStringLiteral("Scene: \"%1\" is not a script id that can be attached.")
                            .arg(scriptId));
        return;
    }
    if (scriptKind(scriptId, m_customScripts).isEmpty()) {
        m_log->addError(QStringLiteral("Scene: cannot attach \"%1\" to %2 - there is no preset or "
                                       "scripts/%1.es.")
                            .arg(scriptId, objectName));
        return;
    }
    if (o->scripts.contains(scriptId)) {
        m_log->addInfo(QStringLiteral("Scene: %1 already has %2 attached.")
                           .arg(objectName, scriptLabel(scriptId, m_customScripts)));
        return;
    }
    const QString label = scriptLabel(scriptId, m_customScripts);
    if (!m_scene.attachScript(objectId, scriptId)) {
        m_log->addError(QStringLiteral("Scene: could not attach %1 to %2.")
                            .arg(scriptId, objectName));
        return;
    }
    m_log->addInfo(QStringLiteral("Scene: attached %1 to %2 (#%3)")
                       .arg(label, objectName)
                       .arg(objectId));
    sceneEdited();
}

void Workspace::onDetachScript(int objectId, const QString &scriptId) {
    const SceneObject *o = m_scene.findObject(objectId);
    if (!o) return;
    const QString objectName = o->name;
    if (!m_scene.detachScript(objectId, scriptId)) return;
    m_log->addInfo(QStringLiteral("Scene: detached %1 from %2 (#%3)")
                       .arg(scriptLabel(scriptId, m_customScripts), objectName)
                       .arg(objectId));
    sceneEdited();
}

void Workspace::onDeleteScript(const QString &id) {
    int index = -1;
    for (int i = 0; i < m_customScripts.size(); ++i)
        if (m_customScripts.at(i).id == id) index = i;
    if (index < 0) return;
    m_customScripts.removeAt(index);
    int detached = 0;
    for (SceneObject &o : m_scene.objects) {
        while (o.scripts.removeAll(id) > 0) ++detached;
    }
    if (m_editingCustom == id) m_editingCustom.clear();
    m_log->addInfo(detached > 0
                       ? QStringLiteral("Scene: deleted script %1 and detached it from %2 "
                                        "object(s)")
                             .arg(id)
                             .arg(detached)
                       : QStringLiteral("Scene: deleted script %1").arg(id));
    sceneEdited();
    refreshEditorContext();
}

void Workspace::onScriptActivated(const QString &scriptId) {
    if (!m_project.isOpen()) return;
    if (isPresetScript(scriptId)) {
        m_editingCustom.clear();
        m_editingPreset = scriptId;
        selectTool(Tool::Code);
        refreshEditorContext();
        syncEditorToContext();
        runLint();
        m_projectPanel->setActiveScript(scriptId);
        return;
    }
    if (!openCustomScript(scriptId))
        m_log->addError(QStringLiteral("Scene: there is no custom script \"%1\".").arg(scriptId));
}

bool Workspace::addCustomScript(const QString &id, const QString &text, QString *error) {
    auto fail = [&](const QString &message) {
        if (error) *error = message;
        return false;
    };
    if (!m_project.isOpen()) return fail(QStringLiteral("There is no open project."));
    QString reason;
    if (!isValidScriptId(id, &reason)) return fail(reason);
    if (isPresetScript(id))
        return fail(QStringLiteral("\"%1\" is a built-in preset id; pick another name.").arg(id));
    if (findCustomScript(id))
        return fail(QStringLiteral("A script named \"%1\" already exists.").arg(id));
    if (!m_sceneMode) enterSceneMode(QStringLiteral("added the script %1").arg(id));
    m_customScripts.append(
        {id, text.isEmpty() ? customScriptTemplate(id) : text});
    m_log->addInfo(QStringLiteral("Scene: created script scripts/%1.es").arg(id));
    sceneEdited();
    openCustomScript(id);
    return true;
}

bool Workspace::openCustomScript(const QString &id) {
    if (!m_project.isOpen() || !findCustomScript(id)) return false;
    m_editingPreset.clear();
    m_editingCustom = id;
    selectTool(Tool::Code);
    refreshEditorContext();
    syncEditorToContext();
    runLint();
    m_projectPanel->setActiveScript(id);
    return true;
}

void Workspace::onNewScriptRequested() {
    if (!m_project.isOpen()) return;
    QString suggestion = QStringLiteral("my_script");
    int n = 2;
    while (isPresetScript(suggestion) || findCustomScript(suggestion))
        suggestion = QStringLiteral("my_script_%1").arg(n++);
    for (;;) {
        bool ok = false;
        const QString id =
            QInputDialog::getText(this, QStringLiteral("New Script"),
                                  QStringLiteral("Script name (a-z, 0-9 and _, starting with a "
                                                 "letter; saved as scripts/<name>.es):"),
                                  QLineEdit::Normal, suggestion, &ok)
                .trimmed();
        if (!ok) return;
        QString error;
        if (addCustomScript(id, QString(), &error)) return;
        QMessageBox::warning(this, QStringLiteral("New Script"), error);
        suggestion = id;
    }
}

// --------------------------------------------------------------- console

QString Workspace::runConsoleCommand(const QString &raw) {
    auto reply = [this](const QString &text, bool error = false) {
        if (error)
            m_log->addError(text);
        else
            m_log->addInfo(text);
        m_lastLogReply = text;
        return text;
    };
    if (!m_project.isOpen()) return reply(QStringLiteral("No project is open."), true);
    const QString line = raw.trimmed();
    if (line.isEmpty()) return QString();

    const QString cmd = line.section(QLatin1Char(' '), 0, 0).toLower();
    const QString rest = line.mid(cmd.length()).trimmed();

    if (cmd == QLatin1String("help"))
        return reply(QStringLiteral("Commands: help, run, stop, save, export, scene, scripts, ls, "
                                    "cat <file>, version, clear"));
    if (cmd == QLatin1String("run") || cmd == QLatin1String("play")) {
        emit runRequested();
        return reply(QStringLiteral("Run: requested (saves first, then starts the Bravo "
                                    "runtime)."));
    }
    if (cmd == QLatin1String("stop")) {
        emit stopRequested();
        return reply(QStringLiteral("Stop: requested."));
    }
    if (cmd == QLatin1String("save")) {
        emit saveRequested();
        return reply(QStringLiteral("Save: requested."));
    }
    if (cmd == QLatin1String("export")) {
        emit exportRequested();
        return reply(QStringLiteral("Export: requested (checks the project, then writes the "
                                    ".brv package)."));
    }
    if (cmd == QLatin1String("clear")) {
        m_log->clearLog();
        m_log->addInfo(QStringLiteral("Log cleared."));
        m_lastLogReply.clear();
        return QString();
    }
    if (cmd == QLatin1String("version"))
        return reply(QStringLiteral("BravoGE %1").arg(QString::fromLatin1(BRAVOGE_VERSION)));
    if (cmd == QLatin1String("scene")) {
        if (!m_sceneMode)
            return reply(QStringLiteral("Plain script mode: there is no objects.json. Add an "
                                        "object to switch to Scene mode."));
        if (m_scene.objects.isEmpty()) return reply(QStringLiteral("Scene: 0 objects."));
        QStringList rows;
        for (const SceneObject &o : m_scene.objects)
            rows << QStringLiteral("#%1 %2 at %3,%4  sprite %5  scripts %6")
                        .arg(o.id)
                        .arg(o.name)
                        .arg(o.x)
                        .arg(o.y)
                        .arg(o.sprite.isEmpty() ? QStringLiteral("-") : o.sprite,
                             o.scripts.isEmpty() ? QStringLiteral("-")
                                                 : o.scripts.join(QStringLiteral(",")));
        reply(QStringLiteral("Scene: %1 object(s):").arg(m_scene.objects.size()));
        for (const QString &row : rows) m_log->addInfo(QStringLiteral("  ") + row);
        return rows.join(QLatin1Char('\n'));
    }
    if (cmd == QLatin1String("scripts")) {
        QStringList presets;
        for (const ScriptPreset &p : scriptPresets()) presets << p.id;
        QStringList customs;
        for (const CustomScript &c : m_customScripts) customs << c.id;
        return reply(QStringLiteral("Scripts: presets %1; custom %2")
                         .arg(presets.join(QStringLiteral(", ")),
                              customs.isEmpty() ? QStringLiteral("(none)")
                                                : customs.join(QStringLiteral(", "))));
    }
    if (cmd == QLatin1String("ls")) {
        const QString root = m_project.rootPath;
        QDirIterator it(root, QDir::Files | QDir::Hidden | QDir::NoDotAndDotDot,
                        QDirIterator::Subdirectories);
        QStringList files;
        while (it.hasNext()) {
            const QString path = it.next();
            const QString rel = QDir(root).relativeFilePath(path);
            if (rel.startsWith(QStringLiteral(".bravoge/"))) continue;
            files << rel;
            if (files.size() >= 200) break;
        }
        files.sort();
        if (files.isEmpty()) return reply(QStringLiteral("ls: no files."));
        reply(QStringLiteral("ls: %1 file(s):").arg(files.size()));
        for (const QString &f : files) m_log->addInfo(QStringLiteral("  ") + f);
        return files.join(QLatin1Char('\n'));
    }
    if (cmd == QLatin1String("cat")) {
        if (rest.isEmpty())
            return reply(QStringLiteral("cat: which file? Example: cat src/main.es"), true);
        const QString path = m_project.resolveInside(rest);
        if (path.isEmpty())
            return reply(QStringLiteral("cat: %1 is not a file inside the project folder.")
                             .arg(rest),
                         true);
        QFile f(path);
        if (!f.open(QIODevice::ReadOnly))
            return reply(QStringLiteral("cat: cannot read %1.").arg(rest), true);
        const QString text = QString::fromUtf8(f.readAll());
        const QStringList lines = text.split(QLatin1Char('\n'));
        int shown = 0;
        for (const QString &l : lines) {
            if (shown >= 200) {
                m_log->addInfo(QStringLiteral("  ... (shortened; see the file for the rest)"));
                break;
            }
            m_log->addInfo(QStringLiteral("  ") + l);
            ++shown;
        }
        m_lastLogReply = text;
        return text;
    }
    return reply(QStringLiteral("Unknown command \"%1\". Type help for the list.").arg(cmd), true);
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
    QString runtime;
    if (!m_runtimeOverride.isEmpty()) {
        if (QFileInfo::exists(m_runtimeOverride)) {
            runtime = m_runtimeOverride;
            searched = QStringLiteral("Settings runtime path: %1").arg(m_runtimeOverride);
        } else {
            searched = QStringLiteral("Settings runtime path (missing): %1").arg(m_runtimeOverride);
        }
    } else {
        runtime = findBravoRuntime(&searched);
    }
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
        if (m_preview && m_preview->state() != QProcess::NotRunning &&
            m_stopRequested && m_phase == PreviewPhase::Stopping)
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

// ------------------------------------------------------------- find / replace

void Workspace::showFindReplace(bool replace) {
    if (!m_project.isOpen()) return;
    QDialog dialog(this);
    dialog.setWindowTitle(replace ? QStringLiteral("Replace in Script")
                                  : QStringLiteral("Find in Script"));
    dialog.setObjectName(QStringLiteral("findReplaceDialog"));
    auto *layout = new QVBoxLayout(&dialog);
    auto *findEdit = new QLineEdit(&dialog);
    findEdit->setObjectName(QStringLiteral("findEdit"));
    findEdit->setPlaceholderText(QStringLiteral("Find"));
    findEdit->setAccessibleName(QStringLiteral("Find text"));
    auto *replaceEdit = new QLineEdit(&dialog);
    replaceEdit->setObjectName(QStringLiteral("replaceEdit"));
    replaceEdit->setPlaceholderText(QStringLiteral("Replace with"));
    replaceEdit->setAccessibleName(QStringLiteral("Replace with"));
    replaceEdit->setVisible(replace);
    auto *caseBox = new QCheckBox(QStringLiteral("Match case"), &dialog);
    caseBox->setObjectName(QStringLiteral("findMatchCase"));
    auto *status = new QLabel(&dialog);
    status->setProperty("muted", true);
    auto *buttons = new QHBoxLayout;
    auto *findButton = new QPushButton(QStringLiteral("Find Next"), &dialog);
    findButton->setObjectName(QStringLiteral("findNextButton"));
    findButton->setDefault(true);
    auto *replaceButton = new QPushButton(QStringLiteral("Replace All"), &dialog);
    replaceButton->setObjectName(QStringLiteral("replaceAllButton"));
    replaceButton->setVisible(replace);
    auto *closeButton = new QPushButton(QStringLiteral("Close"), &dialog);
    buttons->addWidget(findButton);
    buttons->addWidget(replaceButton);
    buttons->addStretch(1);
    buttons->addWidget(closeButton);
    layout->addWidget(findEdit);
    layout->addWidget(replaceEdit);
    layout->addWidget(caseBox);
    layout->addWidget(status);
    layout->addLayout(buttons);

    auto doFind = [this, findEdit, caseBox, status] {
        const QString needle = findEdit->text();
        if (needle.isEmpty()) {
            status->setText(QStringLiteral("Type something to find."));
            return;
        }
        const bool found = findInEditor(needle, false, caseBox->isChecked());
        status->setText(found ? QStringLiteral("Found \"%1\".").arg(needle)
                              : QStringLiteral("\"%1\" was not found.").arg(needle));
    };
    connect(findButton, &QPushButton::clicked, &dialog, doFind);
    connect(findEdit, &QLineEdit::returnPressed, &dialog, doFind);
    connect(replaceButton, &QPushButton::clicked, &dialog, [this, findEdit, replaceEdit, caseBox, status] {
        const QString needle = findEdit->text();
        if (needle.isEmpty()) {
            status->setText(QStringLiteral("Type something to find."));
            return;
        }
        const int count = replaceAllInEditor(needle, replaceEdit->text(), caseBox->isChecked());
        status->setText(count == 0
                            ? QStringLiteral("Nothing to replace.")
                            : QStringLiteral("Replaced %1 occurrence(s).").arg(count));
    });
    connect(closeButton, &QPushButton::clicked, &dialog, &QDialog::accept);
    dialog.exec();
}

bool Workspace::findInEditor(const QString &needle, bool backwards, bool matchCase) {
    if (needle.isEmpty() || !m_editor) return false;
    QTextDocument::FindFlags flags;
    if (backwards) flags |= QTextDocument::FindBackward;
    if (matchCase) flags |= QTextDocument::FindCaseSensitively;
    QTextCursor cursor = m_editor->textCursor();
    QTextCursor found = m_editor->document()->find(needle, cursor, flags);
    if (found.isNull()) {
        // Wrap around: start from the top (or bottom for a backward search).
        QTextCursor edge(m_editor->document());
        if (backwards) edge.movePosition(QTextCursor::End);
        found = m_editor->document()->find(needle, edge, flags);
    }
    if (found.isNull()) return false;
    m_editor->setTextCursor(found);
    m_editor->ensureCursorVisible();
    selectTool(Tool::Code);
    return true;
}

int Workspace::replaceAllInEditor(const QString &needle, const QString &replacement,
                                  bool matchCase) {
    if (needle.isEmpty() || !m_editor || m_editor->isReadOnly()) return 0;
    QTextCursor cursor = m_editor->textCursor();
    cursor.beginEditBlock();
    int count = 0;
    const QTextDocument::FindFlags flags =
        matchCase ? QTextDocument::FindCaseSensitively : QTextDocument::FindFlags();
    QTextCursor found = m_editor->document()->find(needle, 0, flags);
    while (!found.isNull()) {
        found.insertText(replacement);
        ++count;
        const int pos = found.position();
        found = m_editor->document()->find(needle, pos, flags);
    }
    cursor.endEditBlock();
    return count;
}

// -------------------------------------------------------------------- log file

QString Workspace::logText() const { return m_log ? m_log->fullLogText() : QString(); }

bool Workspace::saveLogToFile(const QString &path, QString *error) {
    QSaveFile f(path);
    if (!f.open(QIODevice::WriteOnly)) {
        if (error) *error = QStringLiteral("Cannot write the log to %1: %2")
                                .arg(QDir::toNativeSeparators(path), f.errorString());
        return false;
    }
    const QByteArray bytes = logText().toUtf8();
    if (f.write(bytes) != bytes.size() || !f.commit()) {
        if (error) *error = QStringLiteral("Cannot write the log to %1.").arg(QDir::toNativeSeparators(path));
        return false;
    }
    return true;
}

// ------------------------------------------------------ external file changes

void Workspace::rememberFingerprint() {
    if (m_project.isOpen()) m_fingerprint = fingerprintProject(m_project);
    else m_fingerprint.clear();
}

QStringList Workspace::checkExternalChanges() {
    if (!m_project.isOpen()) return {};
    const QMap<QString, QString> now = fingerprintProject(m_project);
    const QStringList diff = diffFingerprints(m_fingerprint, now);
    m_fingerprint = now;
    return diff;
}

} // namespace bravoge

#include "workspace.moc"
