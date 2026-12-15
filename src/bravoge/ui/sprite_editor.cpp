#include "ui/sprite_editor.h"

#include "bravoge/ui/theme.h"

#include <QAbstractButton>
#include <QButtonGroup>
#include <QColorDialog>
#include <QFileInfo>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QKeySequence>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QScrollArea>
#include <QShortcut>
#include <QToolButton>
#include <QVBoxLayout>
#include <QVector>

#include <functional>

namespace bravoge {

namespace {

QString toolName(SpriteEditor::Tool t) {
    switch (t) {
    case SpriteEditor::Tool::Pencil: return QStringLiteral("pencil");
    case SpriteEditor::Tool::Eraser: return QStringLiteral("eraser");
    case SpriteEditor::Tool::Fill: return QStringLiteral("fill");
    case SpriteEditor::Tool::Picker: return QStringLiteral("picker");
    }
    return QStringLiteral("pencil");
}

QString stepText(int steps) {
    if (steps == 1) return QStringLiteral("1 step");
    return QStringLiteral("%1 steps").arg(steps);
}

// A colour the palette does not define is painted in the error tint so it is
// visible at once; the status footer and the export validation both call it out.
QColor indexColor(const Palette &palette, int index) {
    if (index >= 0 && index < palette.colors.size()) return palette.colors.at(index);
    return QColor(QStringLiteral("#5B2B3B"));
}

} // namespace

// ----------------------------------------------------------------- pixel canvas

class PixelCanvas : public QWidget {
public:
    explicit PixelCanvas(SpriteEditor *editor) : QWidget(editor), m_editor(editor) {
        setObjectName(QStringLiteral("pixelCanvas"));
        setMouseTracking(true);
        setFocusPolicy(Qt::StrongFocus);
        setAccessibleName(QStringLiteral("Sprite pixel canvas"));
        setAccessibleDescription(
            QStringLiteral("Left click draws with the current tool, right click erases"));
        setCursor(Qt::CrossCursor);
    }

    void refreshSize() {
        if (!m_editor->hasDocument()) {
            setFixedSize(420, 240);
        } else {
            const SpriteDocument &d = m_editor->document();
            const int z = m_editor->zoom();
            setFixedSize(qMax(1, d.width * z), qMax(1, d.height * z));
        }
        update();
    }

    int hoverX() const { return m_hoverX; }
    int hoverY() const { return m_hoverY; }

protected:
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.fillRect(rect(), QColor(QStringLiteral("#10131A")));
        p.setRenderHint(QPainter::Antialiasing, false);
        if (!m_editor->hasDocument()) {
            p.setPen(Theme::Muted());
            p.drawText(rect(), Qt::AlignCenter,
                       QStringLiteral("No sprite sheet loaded - see the status bar below."));
            return;
        }
        const SpriteDocument &doc = m_editor->document();
        const Palette &pal = m_editor->palette();
        const int z = m_editor->zoom();

        for (int y = 0; y < doc.height; ++y) {
            for (int x = 0; x < doc.width; ++x) {
                p.fillRect(x * z, y * z, z, z, indexColor(pal, doc.pixel(x, y)));
            }
        }

        // A subtle pixel grid appears once a pixel is big enough to aim at.
        if (z >= 4) {
            QPen grid(QColor(42, 47, 59, 170));
            grid.setWidth(1);
            p.setPen(grid);
            for (int x = 1; x < doc.width; ++x) p.drawLine(x * z, 0, x * z, doc.height * z);
            for (int y = 1; y < doc.height; ++y) p.drawLine(0, y * z, doc.width * z, y * z);
        }

        // Sprite rectangles: the selected one in warm colour, the others as a
        // quiet dashed outline so the user always sees which pixels belong to
        // which sprite and that drawing stays inside the selection.
        const QString selected = m_editor->selectedSprite();
        for (const SpriteRect &r : doc.sprites) {
            const QRect box(r.x * z, r.y * z, r.w * z, r.h * z);
            if (r.name == selected) {
                QPen pen(Theme::Warm());
                pen.setWidth(2);
                p.setPen(pen);
                p.setBrush(Qt::NoBrush);
                p.drawRect(box.adjusted(1, 1, -1, -1));
            } else {
                QPen pen(QColor(167, 173, 186, 170));
                pen.setWidth(1);
                pen.setStyle(Qt::DashLine);
                p.setPen(pen);
                p.setBrush(Qt::NoBrush);
                p.drawRect(box.adjusted(0, 0, -1, -1));
            }
        }

        if (m_hoverX >= 0 && m_hoverY >= 0 && m_hoverX < doc.width && m_hoverY < doc.height) {
            QPen pen(m_editor->canPaintAt(m_hoverX, m_hoverY) ? Theme::Text() : Theme::Muted());
            pen.setWidth(2);
            p.setPen(pen);
            p.setBrush(Qt::NoBrush);
            const QRect cell(m_hoverX * z, m_hoverY * z, z, z);
            p.drawRect(cell.adjusted(1, 1, -1, -1));
        }
    }

    void mousePressEvent(QMouseEvent *event) override {
        setFocus();
        int x = 0, y = 0;
        if (!mapToSheet(event->pos(), &x, &y)) return;
        if (event->button() == Qt::LeftButton) {
            m_editor->paintAt(x, y);
        } else if (event->button() == Qt::RightButton) {
            m_editor->eraseAt(x, y);
        }
        event->accept();
    }

    void mouseMoveEvent(QMouseEvent *event) override {
        int x = 0, y = 0;
        const bool inside = mapToSheet(event->pos(), &x, &y);
        const int nx = inside ? x : -1;
        const int ny = inside ? y : -1;
        if (nx != m_hoverX || ny != m_hoverY) {
            m_hoverX = nx;
            m_hoverY = ny;
            update();
        }
        if (inside && (event->buttons() & Qt::LeftButton)) {
            m_editor->paintAt(x, y);
        } else if (inside && (event->buttons() & Qt::RightButton)) {
            m_editor->eraseAt(x, y);
        }
    }

    void leaveEvent(QEvent *) override {
        if (m_hoverX != -1 || m_hoverY != -1) {
            m_hoverX = -1;
            m_hoverY = -1;
            update();
        }
    }

private:
    bool mapToSheet(const QPoint &pos, int *x, int *y) const {
        if (!m_editor->hasDocument()) return false;
        const int z = qMax(1, m_editor->zoom());
        const SpriteDocument &doc = m_editor->document();
        const int px = pos.x() / z;
        const int py = pos.y() / z;
        if (px < 0 || py < 0 || px >= doc.width || py >= doc.height) return false;
        *x = px;
        *y = py;
        return true;
    }

    SpriteEditor *m_editor = nullptr;
    int m_hoverX = -1;
    int m_hoverY = -1;
};

// ----------------------------------------------------------------- sprite editor

SpriteEditor::SpriteEditor(QWidget *parent) : QWidget(parent) {
    buildUi();
    clear();
}

void SpriteEditor::buildUi() {
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    // ------------------------------------------------------------- top bar
    auto *bar = new QFrame(this);
    bar->setProperty("role", "bar");
    bar->setFixedHeight(40);
    auto *barLayout = new QHBoxLayout(bar);
    barLayout->setContentsMargins(14, 4, 10, 4);
    barLayout->setSpacing(10);
    auto *title = new QLabel(QStringLiteral("SPRITES & PALETTE"), bar);
    title->setProperty("muted", true);
    auto *active = new QLabel(QStringLiteral("edits stay in memory until you save"), bar);
    active->setProperty("muted", true);
    auto *save = new QPushButton(QStringLiteral("Save sprites"), bar);
    save->setObjectName(QStringLiteral("spriteSaveButton"));
    save->setProperty("role", "primary");
    save->setToolTip(QStringLiteral("Save assets/sprites.png, assets/sprites.json and the palette (Ctrl+S)"));
    save->setAccessibleDescription(
        QStringLiteral("Writes the sprite sheet and palette files of the project"));
    connect(save, &QPushButton::clicked, this, &SpriteEditor::saveRequested);
    barLayout->addWidget(title);
    barLayout->addWidget(active);
    barLayout->addStretch(1);
    barLayout->addWidget(save);
    root->addWidget(bar);

    // --------------------------------------------------------------- body
    auto *bodyWidget = new QWidget(this);
    auto *body = new QHBoxLayout(bodyWidget);
    body->setContentsMargins(0, 0, 0, 0);
    body->setSpacing(0);

    // ---- left column: sprites, palette, selected colour
    auto *left = new QFrame(bodyWidget);
    left->setFixedWidth(268); // fits three compact buttons and 8 swatches per row
    left->setObjectName(QStringLiteral("spriteSidePanel"));
    auto *leftLayout = new QVBoxLayout(left);
    leftLayout->setContentsMargins(12, 12, 12, 12);
    leftLayout->setSpacing(6);

    auto *spritesTitle = new QLabel(QStringLiteral("SPRITES"), left);
    spritesTitle->setProperty("muted", true);
    leftLayout->addWidget(spritesTitle);

    m_spriteList = new QListWidget(left);
    m_spriteList->setObjectName(QStringLiteral("spriteList"));
    m_spriteList->setMinimumHeight(112);
    m_spriteList->setMaximumHeight(176); // room for the five starter sprites without scrolling
    m_spriteList->setAccessibleName(QStringLiteral("Sprites on the sheet"));
    m_spriteList->setToolTip(
        QStringLiteral("Pick a sprite to draw on it. Drawing never changes pixels outside the "
                       "selected sprite."));
    connect(m_spriteList, &QListWidget::currentItemChanged, this,
            [this](QListWidgetItem *current, QListWidgetItem *) {
                if (m_updatingUi || !current) return;
                selectSprite(current->data(Qt::UserRole).toString());
            });
    leftLayout->addWidget(m_spriteList);

    auto *spriteButtons = new QHBoxLayout;
    spriteButtons->setSpacing(4);
    auto *newButton = new QPushButton(QStringLiteral("New..."), left);
    newButton->setObjectName(QStringLiteral("spriteNewButton"));
    newButton->setProperty("compact", true);
    newButton->setToolTip(QStringLiteral("Add an 8x8 sprite to the sheet"));
    connect(newButton, &QPushButton::clicked, this, [this] {
        if (!m_hasDoc) return;
        bool ok = false;
        int n = 1;
        QString suggestion;
        do {
            suggestion = QStringLiteral("sprite_%1").arg(n++);
        } while (m_doc.indexOfSprite(suggestion) >= 0);
        const QString name = QInputDialog::getText(
            this, QStringLiteral("New Sprite"), QStringLiteral("Sprite name:"), QLineEdit::Normal,
            suggestion, &ok);
        if (!ok || name.isEmpty()) return;
        QString reason;
        if (!addSprite(name, 8, 8, &reason)) {
            emit logMessage(QStringLiteral("Sprites: ") + reason, true);
            return;
        }
        emit logMessage(QStringLiteral("Sprites: added \"%1\" (8x8) - save to write it to the "
                                       "project").arg(name), false);
    });
    auto *renameButton = new QPushButton(QStringLiteral("Rename..."), left);
    renameButton->setObjectName(QStringLiteral("spriteRenameButton"));
    renameButton->setProperty("compact", true);
    renameButton->setToolTip(QStringLiteral("Rename the selected sprite"));
    connect(renameButton, &QPushButton::clicked, this, [this] {
        if (!m_hasDoc || selectedSprite().isEmpty()) return;
        const QString oldName = selectedSprite();
        bool ok = false;
        const QString name = QInputDialog::getText(
            this, QStringLiteral("Rename Sprite"), QStringLiteral("New name:"), QLineEdit::Normal,
            oldName, &ok);
        if (!ok || name == oldName || name.isEmpty()) return;
        QString reason;
        if (!renameSprite(oldName, name, &reason)) {
            emit logMessage(QStringLiteral("Sprites: ") + reason, true);
            return;
        }
        emit logMessage(QStringLiteral("Sprites: renamed \"%1\" to \"%2\"").arg(oldName, name), false);
    });
    auto *removeButton = new QPushButton(QStringLiteral("Remove"), left);
    removeButton->setObjectName(QStringLiteral("spriteRemoveButton"));
    removeButton->setProperty("compact", true);
    removeButton->setToolTip(
        QStringLiteral("Remove the selected name from sprites.json (the pixels stay on the sheet)"));
    connect(removeButton, &QPushButton::clicked, this, [this] {
        const QString name = selectedSprite();
        if (!m_hasDoc || name.isEmpty()) return;
        if (!removeSprite(name)) return;
        emit logMessage(QStringLiteral("Sprites: removed \"%1\" from the list; its pixels stay on "
                                       "the sheet").arg(name), false);
    });
    spriteButtons->addWidget(newButton);
    spriteButtons->addWidget(renameButton);
    spriteButtons->addWidget(removeButton);
    leftLayout->addLayout(spriteButtons);

    leftLayout->addSpacing(8);
    auto *paletteTitle = new QLabel(QStringLiteral("PALETTE"), left);
    paletteTitle->setProperty("muted", true);
    leftLayout->addWidget(paletteTitle);

    m_paletteInfo = new QLabel(left);
    m_paletteInfo->setProperty("muted", true);
    m_paletteInfo->setWordWrap(true);
    m_paletteInfo->setObjectName(QStringLiteral("paletteInfo"));
    leftLayout->addWidget(m_paletteInfo);

    m_paletteScroll = new QScrollArea(left);
    m_paletteScroll->setObjectName(QStringLiteral("paletteScroll"));
    m_paletteScroll->setFrameShape(QFrame::NoFrame);
    m_paletteScroll->setWidgetResizable(true);
    m_paletteScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_paletteScroll->setFixedHeight(64);
    m_paletteScroll->setAccessibleName(QStringLiteral("Palette colours"));
    m_paletteHost = new QWidget(m_paletteScroll);
    m_paletteHost->setObjectName(QStringLiteral("paletteHost"));
    auto *paletteLayout = new QGridLayout(m_paletteHost);
    paletteLayout->setContentsMargins(2, 2, 2, 2);
    paletteLayout->setHorizontalSpacing(4);
    paletteLayout->setVerticalSpacing(4);
    m_paletteScroll->setWidget(m_paletteHost);
    leftLayout->addWidget(m_paletteScroll);

    m_paletteGroup = new QButtonGroup(this);
    m_paletteGroup->setExclusive(true);
    connect(m_paletteGroup, &QButtonGroup::idClicked, this, [this](int id) {
        if (!m_updatingUi) selectColor(id);
    });

    m_colorLabel = new QLabel(left);
    m_colorLabel->setObjectName(QStringLiteral("selectedColorLabel"));
    m_colorLabel->setWordWrap(true);
    leftLayout->addWidget(m_colorLabel);

    auto *editColor = new QPushButton(QStringLiteral("Edit colour..."), left);
    editColor->setObjectName(QStringLiteral("paletteEditButton"));
    editColor->setToolTip(QStringLiteral("Change the RGB value of the selected palette slot"));
    connect(editColor, &QPushButton::clicked, this, [this] {
        if (!m_hasDoc || m_colorIndex < 0 || m_colorIndex >= m_palette.colors.size()) return;
        const QColor current = m_palette.colors.at(m_colorIndex);
        const QColor picked = QColorDialog::getColor(
            current, this,
            QStringLiteral("Palette colour %1").arg(m_colorIndex));
        if (!picked.isValid()) return;
        if (changePaletteColor(m_colorIndex, picked)) {
            emit logMessage(QStringLiteral("Palette: colour %1 changed to %2")
                                .arg(m_colorIndex)
                                .arg(picked.name(QColor::HexRgb).toUpper()),
                            false);
        }
    });
    leftLayout->addWidget(editColor);
    leftLayout->addStretch(1);

    body->addWidget(left);

    // ---- right column: tools, canvas, status
    auto *right = new QWidget(bodyWidget);
    auto *rightLayout = new QVBoxLayout(right);
    rightLayout->setContentsMargins(0, 0, 0, 0);
    rightLayout->setSpacing(0);

    auto *toolsBar = new QFrame(right);
    toolsBar->setProperty("role", "bar");
    auto *toolsLayout = new QHBoxLayout(toolsBar);
    toolsLayout->setContentsMargins(10, 6, 10, 6);
    toolsLayout->setSpacing(4);
    m_toolGroup = new QButtonGroup(this);
    m_toolGroup->setExclusive(true);
    auto makeTool = [this, toolsBar](const QString &text, const QString &name, Tool tool,
                                     const QString &tip) {
        auto *b = new QToolButton(toolsBar);
        b->setText(text);
        b->setObjectName(name);
        b->setProperty("role", "tool");
        b->setCheckable(true);
        b->setToolButtonStyle(Qt::ToolButtonTextOnly);
        b->setToolTip(tip);
        b->setAccessibleDescription(tip);
        m_toolGroup->addButton(b, int(tool));
        return b;
    };
    m_pencilButton = makeTool(QStringLiteral("Pencil"), QStringLiteral("pencilTool"), Tool::Pencil,
                              QStringLiteral("Pencil (P): paint with the selected colour"));
    m_eraserButton = makeTool(QStringLiteral("Eraser"), QStringLiteral("eraserTool"), Tool::Eraser,
                              QStringLiteral("Eraser (E): paint the transparent index"));
    m_fillButton = makeTool(QStringLiteral("Fill"), QStringLiteral("fillTool"), Tool::Fill,
                            QStringLiteral("Fill (F): fill the connected area inside the selected sprite"));
    m_pickerButton = makeTool(QStringLiteral("Picker"), QStringLiteral("pickerTool"), Tool::Picker,
                              QStringLiteral("Picker (I): pick the colour under the cursor"));
    connect(m_toolGroup, &QButtonGroup::idClicked, this, [this](int id) {
        if (!m_updatingUi) setTool(static_cast<Tool>(id));
    });
    toolsLayout->addWidget(m_pencilButton);
    toolsLayout->addWidget(m_eraserButton);
    toolsLayout->addWidget(m_fillButton);
    toolsLayout->addWidget(m_pickerButton);
    toolsLayout->addSpacing(12);

    auto *undoButton = new QPushButton(QStringLiteral("Undo"), toolsBar);
    undoButton->setObjectName(QStringLiteral("spriteUndoButton"));
    undoButton->setToolTip(QStringLiteral("Undo the last pixel change (Ctrl+Z)"));
    connect(undoButton, &QPushButton::clicked, this, [this] { undo(); });
    auto *redoButton = new QPushButton(QStringLiteral("Redo"), toolsBar);
    redoButton->setObjectName(QStringLiteral("spriteRedoButton"));
    redoButton->setToolTip(QStringLiteral("Redo the undone change (Ctrl+Y)"));
    connect(redoButton, &QPushButton::clicked, this, [this] { redo(); });
    toolsLayout->addWidget(undoButton);
    toolsLayout->addWidget(redoButton);
    toolsLayout->addStretch(1);

    auto *zoomOut = new QPushButton(QStringLiteral("-"), toolsBar);
    zoomOut->setObjectName(QStringLiteral("spriteZoomOut"));
    zoomOut->setToolTip(QStringLiteral("Zoom out"));
    zoomOut->setFixedWidth(34);
    zoomOut->setAccessibleName(QStringLiteral("Zoom out"));
    connect(zoomOut, &QPushButton::clicked, this, &SpriteEditor::zoomOut);
    m_zoomLabel = new QLabel(toolsBar);
    m_zoomLabel->setObjectName(QStringLiteral("spriteZoomLabel"));
    m_zoomLabel->setProperty("muted", true);
    m_zoomLabel->setMinimumWidth(78);
    m_zoomLabel->setAlignment(Qt::AlignCenter);
    auto *zoomIn = new QPushButton(QStringLiteral("+"), toolsBar);
    zoomIn->setObjectName(QStringLiteral("spriteZoomIn"));
    zoomIn->setToolTip(QStringLiteral("Zoom in"));
    zoomIn->setFixedWidth(34);
    zoomIn->setAccessibleName(QStringLiteral("Zoom in"));
    connect(zoomIn, &QPushButton::clicked, this, &SpriteEditor::zoomIn);
    auto *zoomFit = new QPushButton(QStringLiteral("Fit"), toolsBar);
    zoomFit->setObjectName(QStringLiteral("spriteZoomFit"));
    zoomFit->setToolTip(QStringLiteral("Fit the whole sheet in the window"));
    connect(zoomFit, &QPushButton::clicked, this, &SpriteEditor::fitZoom);
    toolsLayout->addWidget(zoomOut);
    toolsLayout->addWidget(m_zoomLabel);
    toolsLayout->addWidget(zoomIn);
    toolsLayout->addWidget(zoomFit);
    rightLayout->addWidget(toolsBar);

    m_canvasScroll = new QScrollArea(right);
    m_canvasScroll->setObjectName(QStringLiteral("spriteCanvasScroll"));
    m_canvasScroll->setFrameShape(QFrame::NoFrame);
    m_canvasScroll->setWidgetResizable(false);
    m_canvasScroll->setAlignment(Qt::AlignCenter);
    m_canvasScroll->setStyleSheet(QStringLiteral("QScrollArea { background: #10131A; }"));
    m_canvas = new PixelCanvas(this);
    m_canvasScroll->setWidget(m_canvas);
    rightLayout->addWidget(m_canvasScroll, 1);

    auto *footer = new QFrame(right);
    footer->setProperty("role", "bar");
    footer->setFixedHeight(30);
    auto *footerLayout = new QHBoxLayout(footer);
    footerLayout->setContentsMargins(12, 2, 10, 2);
    m_status = new QLabel(footer);
    m_status->setObjectName(QStringLiteral("spriteStatus"));
    m_status->setProperty("muted", true);
    m_history = new QLabel(footer);
    m_history->setObjectName(QStringLiteral("spriteHistory"));
    m_history->setProperty("muted", true);
    footerLayout->addWidget(m_status, 1);
    footerLayout->addWidget(m_history);
    rightLayout->addWidget(footer);

    body->addWidget(right, 1);
    root->addWidget(bodyWidget, 1);

    // ---- shortcuts, active only while the sprite editor has focus
    auto addShortcut = [this](const QKeySequence &sequence, const std::function<void()> &fn) {
        auto *sc = new QShortcut(sequence, this);
        sc->setContext(Qt::WidgetWithChildrenShortcut);
        connect(sc, &QShortcut::activated, this, fn);
    };
    addShortcut(QKeySequence(Qt::Key_P), [this] { setTool(Tool::Pencil); });
    addShortcut(QKeySequence(Qt::Key_E), [this] { setTool(Tool::Eraser); });
    addShortcut(QKeySequence(Qt::Key_F), [this] { setTool(Tool::Fill); });
    addShortcut(QKeySequence(Qt::Key_I), [this] { setTool(Tool::Picker); });
    addShortcut(QKeySequence::Undo, [this] { undo(); });
    addShortcut(QKeySequence::Redo, [this] { redo(); });
    addShortcut(QKeySequence(QStringLiteral("Ctrl+Shift+Z")), [this] { redo(); });
}

// ------------------------------------------------------------------ project I/O

bool SpriteEditor::setProject(const Project &project, QString *error) {
    auto fail = [&](const QString &message) {
        if (error) *error = message;
        m_hasDoc = false;
        m_dirty = false;
        m_updatingUi = false;
        rebuildPalette();
        updateStatus();
        updateColorLabel();
        updateHistory();
        updateZoom();
        if (m_spriteList) m_spriteList->clear();
        if (m_canvas) m_canvas->refreshSize();
        return false;
    };

    m_project = project;
    m_doc = SpriteDocument();
    m_palette = Palette();
    m_hasDoc = false;
    m_dirty = false;
    m_selected.clear();
    m_undo.clear();
    m_redo.clear();
    m_updatingUi = true;

    if (!project.isOpen()) {
        m_updatingUi = false;
        return fail(QStringLiteral("There is no open project."));
    }

    const QString pngPath = project.resolveInside(QStringLiteral("assets/sprites.png"));
    const QString jsonPath = project.resolveInside(QStringLiteral("assets/sprites.json"));
    const bool hasPng = !pngPath.isEmpty() && QFileInfo::exists(pngPath);
    const bool hasJson = !jsonPath.isEmpty() && QFileInfo::exists(jsonPath);

    if (!hasPng && !hasJson) {
        // A project folder without a sheet yet: offer the starter sheet in
        // memory, clean until the user draws or saves, so nothing is written
        // just because the folder was opened.
        QString palError;
        const Palette pal = Palette::load(project.paletteAbsolutePath(), &palError);
        if (pal.colors.isEmpty())
            return fail(palError.isEmpty() ? QStringLiteral("Cannot read the palette.") : palError);
        m_palette = pal;
        m_doc = starterSpriteDocument();
        m_hasDoc = true;
        m_dirty = false;
    } else {
        SpriteDocument doc;
        Palette pal;
        QString loadError;
        if (!loadSpriteDocument(project, &doc, &pal, &loadError)) return fail(loadError);
        m_doc = doc;
        m_palette = pal;
        m_hasDoc = true;
        m_dirty = false;
    }

    if (m_palette.colors.isEmpty()) return fail(QStringLiteral("The palette has no colours."));
    if (m_colorIndex < 0 || m_colorIndex >= m_palette.colors.size()) m_colorIndex = 0;
    m_selected = m_doc.sprites.isEmpty() ? QString() : m_doc.sprites.first().name;

    rebuildSpriteList();
    rebuildPalette();
    updateToolButtons();
    m_updatingUi = false;

    fitZoom(); // also resizes the canvas and updates the zoom label
    updateColorLabel();
    updateHistory();
    updateStatus();
    if (m_canvas) m_canvas->update();

    emit documentChanged();
    emit dirtyChanged(false);
    return true;
}

void SpriteEditor::clear() {
    m_project = Project();
    m_doc = SpriteDocument();
    m_palette = Palette();
    m_hasDoc = false;
    m_dirty = false;
    m_selected.clear();
    m_undo.clear();
    m_redo.clear();
    m_updatingUi = true;
    if (m_spriteList) m_spriteList->clear();
    rebuildPalette();
    m_updatingUi = false;
    if (m_canvas) m_canvas->refreshSize();
    updateColorLabel();
    updateHistory();
    updateStatus();
    updateZoom();
}

bool SpriteEditor::save(QString *error) {
    if (!m_hasDoc) {
        if (error) *error = QStringLiteral("There is no sprite sheet to save.");
        return false;
    }
    if (!m_project.isOpen()) {
        if (error) *error = QStringLiteral("There is no open project.");
        return false;
    }
    if (!saveSpriteDocument(m_project, m_doc, m_palette, error)) return false;
    markSaved();
    emit documentChanged();
    return true;
}

void SpriteEditor::markSaved() {
    if (!m_dirty) return;
    m_dirty = false;
    emit dirtyChanged(false);
}

QByteArray SpriteEditor::pngBytes() const {
    if (!m_hasDoc) return QByteArray();
    return encodeIndexedPng(m_doc.width, m_doc.height, m_doc.pixels, m_palette.colors);
}

QString SpriteEditor::jsonText() const {
    if (!m_hasDoc) return QString();
    return spriteJsonText(m_doc);
}

bool SpriteEditor::applyRecovery(const QByteArray &png, const QString &json,
                                 const QVector<QColor> &palette, QString *error) {
    auto fail = [&](const QString &message) {
        if (error) *error = message;
        return false;
    };
    int w = 0, h = 0;
    QVector<quint8> pixels;
    QString derr;
    if (!decodeIndexedPng(png, &w, &h, &pixels, &derr))
        return fail(QStringLiteral("Recovery sprite sheet: ") + derr);
    SpriteDocument doc;
    QString jerr;
    if (!parseSpriteJson(json, &doc, &jerr)) return fail(QStringLiteral("Recovery ") + jerr);
    doc.width = w;
    doc.height = h;
    doc.pixels = pixels;
    QString reason;
    if (!doc.isValid(&reason)) return fail(QStringLiteral("Recovery sprite sheet: ") + reason);

    Palette pal;
    if (palette.size() >= Palette::kMinColors) {
        pal.colors = palette;
        QString perr;
        if (!pal.isValid(&perr)) return fail(QStringLiteral("Recovery palette: ") + perr);
    } else if (m_palette.colors.size() >= Palette::kMinColors) {
        pal = m_palette;
    } else {
        return fail(QStringLiteral("The recovery copy has no valid palette."));
    }

    m_doc = doc;
    m_palette = pal;
    m_hasDoc = true;
    m_selected = doc.sprites.isEmpty() ? QString() : doc.sprites.first().name;
    if (m_colorIndex < 0 || m_colorIndex >= m_palette.colors.size()) m_colorIndex = 0;
    m_undo.clear();
    m_redo.clear();

    m_updatingUi = true;
    rebuildSpriteList();
    rebuildPalette();
    m_updatingUi = false;

    if (m_canvas) m_canvas->refreshSize();
    updateColorLabel();
    updateHistory();
    updateStatus();
    setDirty(true);
    emit documentChanged();
    return true;
}

// ------------------------------------------------------------------- UI refresh

void SpriteEditor::rebuildSpriteList() {
    if (!m_spriteList) return;
    const bool wasUpdating = m_updatingUi;
    m_updatingUi = true;
    m_spriteList->clear();
    for (const SpriteRect &r : m_doc.sprites) {
        auto *item = new QListWidgetItem(
            QStringLiteral("%1  -  %2x%3 at %4,%5").arg(r.name).arg(r.w).arg(r.h).arg(r.x).arg(r.y),
            m_spriteList);
        item->setData(Qt::UserRole, r.name);
        item->setToolTip(QStringLiteral("sprite(\"%1\", x, y) draws these %2x%3 pixels").arg(r.name).arg(r.w).arg(r.h));
        if (r.name == m_selected) m_spriteList->setCurrentItem(item);
    }
    m_updatingUi = wasUpdating;
}

void SpriteEditor::rebuildPalette() {
    if (!m_paletteHost || !m_paletteGroup) return;
    for (QToolButton *b : m_swatches) {
        m_paletteGroup->removeButton(b);
        delete b;
    }
    m_swatches.clear();
    if (QLayout *old = m_paletteHost->layout()) {
        while (QLayoutItem *item = old->takeAt(0)) delete item;
    }
    auto *grid = static_cast<QGridLayout *>(m_paletteHost->layout());
    if (!grid) return;
    const int columns = qBound(1, static_cast<int>(m_palette.colors.size()), 8);

    for (int i = 0; i < m_palette.colors.size(); ++i) {
        const QColor c = m_palette.colors.at(i);
        const QString hex = c.name(QColor::HexRgb).toUpper();
        auto *b = new QToolButton(m_paletteHost);
        b->setObjectName(QStringLiteral("paletteSwatch_%1").arg(i));
        b->setProperty("swatch", true);
        b->setCheckable(true);
        b->setFixedSize(24, 24);
        b->setToolTip(QStringLiteral("Colour %1: %2%3")
                          .arg(i)
                          .arg(hex, i == m_doc.transparentIndex && m_hasDoc
                                       ? QStringLiteral(" (transparent index)")
                                       : QString()));
        b->setAccessibleName(QStringLiteral("Colour %1 %2").arg(i).arg(hex));
        b->setAccessibleDescription(QStringLiteral("Palette slot %1").arg(i));
        b->setStyleSheet(QStringLiteral(
                             "QToolButton { background-color: %1; border: 1px solid #3C4356; border-radius: 3px; padding: 0; }"
                             "QToolButton:hover { border: 1px solid #F1EBDD; }"
                             "QToolButton:checked { border: 3px solid #F1EBDD; }"
                             "QToolButton:focus { border: 2px solid #F2B66D; }")
                             .arg(c.name()));
        m_paletteGroup->addButton(b, i);
        // Eight swatches per row: the 16 default colours form two rows that
        // are visible at once; larger palettes scroll inside the box.
        grid->addWidget(b, i / columns, i % columns);
        m_swatches.append(b);
        if (i == m_colorIndex) b->setChecked(true);
    }
    if (m_paletteInfo) {
        const QString paletteFile = m_project.isOpen() ? m_project.palettePath
                                                       : QStringLiteral("assets/palette.json");
        m_paletteInfo->setText(QStringLiteral("%1 colours  -  %2")
                                   .arg(m_palette.colors.size())
                                   .arg(paletteFile));
    }
}

void SpriteEditor::updateColorLabel() {
    if (!m_colorLabel) return;
    if (!m_hasDoc || m_colorIndex < 0 || m_colorIndex >= m_palette.colors.size()) {
        m_colorLabel->setText(QStringLiteral("Selected colour: -"));
        return;
    }
    const QString hex = m_palette.colors.at(m_colorIndex).name(QColor::HexRgb).toUpper();
    const QString extra = (m_colorIndex == m_doc.transparentIndex)
                              ? QStringLiteral(" (transparent)")
                              : QString();
    m_colorLabel->setText(
        QStringLiteral("Selected colour: %1  %2%3").arg(m_colorIndex).arg(hex, extra));
}

void SpriteEditor::updateToolButtons() {
    const bool wasUpdating = m_updatingUi;
    m_updatingUi = true;
    if (QAbstractButton *b = m_toolGroup->button(int(m_tool))) b->setChecked(true);
    m_updatingUi = wasUpdating;
}

void SpriteEditor::updateHistory() {
    if (!m_history) return;
    m_history->setText(QStringLiteral("Undo: %1  |  Redo: %2")
                           .arg(stepText(m_undo.size()), stepText(m_redo.size())));
    if (auto *undoButton = findChild<QPushButton *>(QStringLiteral("spriteUndoButton")))
        undoButton->setEnabled(m_hasDoc && !m_undo.isEmpty());
    if (auto *redoButton = findChild<QPushButton *>(QStringLiteral("spriteRedoButton")))
        redoButton->setEnabled(m_hasDoc && !m_redo.isEmpty());
}

void SpriteEditor::updateStatus() {
    if (!m_status) return;
    if (!m_hasDoc) {
        m_status->setText(QStringLiteral("No sprite sheet loaded."));
        return;
    }
    const SpriteRect *r = selectedRect();
    QString colour = QStringLiteral("colour %1").arg(m_colorIndex);
    if (m_colorIndex >= 0 && m_colorIndex < m_palette.colors.size())
        colour = QStringLiteral("colour %1 (%2)")
                     .arg(m_colorIndex)
                     .arg(m_palette.colors.at(m_colorIndex).name(QColor::HexRgb).toUpper());
    if (!r) {
        m_status->setText(QStringLiteral("Sheet %1x%2  -  no sprite selected (use New... or pick "
                                         "one)  -  %3")
                              .arg(m_doc.width)
                              .arg(m_doc.height)
                              .arg(colour));
        return;
    }
    m_status->setText(QStringLiteral("Sprite \"%1\" (%2x%3 at %4,%5)  -  %6  -  %7")
                          .arg(r->name)
                          .arg(r->w)
                          .arg(r->h)
                          .arg(r->x)
                          .arg(r->y)
                          .arg(toolName(m_tool), colour));
}

void SpriteEditor::updateZoom() {
    if (m_zoomLabel) m_zoomLabel->setText(QStringLiteral("Zoom: %1%").arg(m_zoom * 100));
    if (m_canvas) m_canvas->refreshSize();
}

void SpriteEditor::scrollToSprite(const SpriteRect &rect) {
    if (!m_canvasScroll || !m_canvas) return;
    const int z = m_zoom;
    const QRect area(rect.x * z, rect.y * z, rect.w * z, rect.h * z);
    m_canvasScroll->ensureVisible(area.center().x(), area.center().y(), area.width() / 2 + 24,
                                  area.height() / 2 + 24);
}

void SpriteEditor::setDirty(bool dirty) {
    if (m_dirty == dirty) return;
    m_dirty = dirty;
    emit dirtyChanged(m_dirty);
}

// -------------------------------------------------------------------- selection

QString SpriteEditor::selectedSprite() const { return m_selected; }

const SpriteRect *SpriteEditor::selectedRect() const {
    if (!m_hasDoc) return nullptr;
    return m_doc.findSprite(m_selected);
}

bool SpriteEditor::canPaintAt(int x, int y) const {
    const SpriteRect *r = selectedRect();
    return r && x >= r->x && y >= r->y && x < r->x + r->w && y < r->y + r->h;
}

void SpriteEditor::selectSprite(const QString &name) {
    if (!m_hasDoc || m_doc.indexOfSprite(name) < 0) return;
    m_selected = name;
    const bool wasUpdating = m_updatingUi;
    m_updatingUi = true;
    for (int i = 0; i < m_spriteList->count(); ++i) {
        if (m_spriteList->item(i)->data(Qt::UserRole).toString() == name) {
            m_spriteList->setCurrentRow(i);
            break;
        }
    }
    m_updatingUi = wasUpdating;
    updateStatus();
    if (m_canvas) m_canvas->update();
    if (const SpriteRect *r = selectedRect()) scrollToSprite(*r);
}

void SpriteEditor::selectColor(int index) {
    if (!m_hasDoc || index < 0 || index >= m_palette.colors.size()) return;
    m_colorIndex = index;
    const bool wasUpdating = m_updatingUi;
    m_updatingUi = true;
    if (QAbstractButton *b = m_paletteGroup->button(index)) b->setChecked(true);
    m_updatingUi = wasUpdating;
    updateColorLabel();
    updateStatus();
}

void SpriteEditor::setTool(Tool tool) {
    m_tool = tool;
    updateToolButtons();
    updateStatus();
    if (m_canvas) m_canvas->setCursor(tool == Tool::Picker ? Qt::PointingHandCursor : Qt::CrossCursor);
}

void SpriteEditor::zoomIn() {
    m_zoom = qMin(32, m_zoom < 1 ? 2 : m_zoom * 2);
    updateZoom();
    if (const SpriteRect *r = selectedRect()) scrollToSprite(*r);
}

void SpriteEditor::zoomOut() {
    m_zoom = qMax(1, m_zoom / 2);
    updateZoom();
    if (const SpriteRect *r = selectedRect()) scrollToSprite(*r);
}

void SpriteEditor::fitZoom() {
    if (!m_hasDoc) {
        updateZoom();
        return;
    }
    QSize viewport(480, 300);
    if (m_canvasScroll && m_canvasScroll->viewport()->width() > 40 &&
        m_canvasScroll->viewport()->height() > 40)
        viewport = m_canvasScroll->viewport()->size();
    const int zx = viewport.width() / qMax(1, m_doc.width);
    const int zy = viewport.height() / qMax(1, m_doc.height);
    m_zoom = qBound(1, qMin(zx, zy) - 1, 24);
    if (m_zoom < 1) m_zoom = 1;
    updateZoom();
}

// -------------------------------------------------------------------- painting

void SpriteEditor::pushUndo() {
    m_undo.append(snapshot());
    if (m_undo.size() > 80) m_undo.removeFirst();
    m_redo.clear();
    updateHistory();
}

SpriteEditor::Snapshot SpriteEditor::snapshot() const {
    Snapshot s;
    s.pixels = m_doc.pixels;
    s.sprites = m_doc.sprites;
    s.palette = m_palette.colors;
    s.selected = m_selected;
    s.width = m_doc.width;
    s.height = m_doc.height;
    return s;
}

void SpriteEditor::applySnapshot(const Snapshot &snap) {
    m_doc.width = snap.width;
    m_doc.height = snap.height;
    m_doc.pixels = snap.pixels;
    m_doc.sprites = snap.sprites;
    m_selected = snap.selected;
    if (!snap.palette.isEmpty()) m_palette.colors = snap.palette;
    rebuildSpriteList();
    rebuildPalette();
    updateColorLabel();
    updateZoom();
    updateStatus();
    updateHistory();
    if (m_canvas) m_canvas->update();
    setDirty(true);
    emit documentChanged();
}

bool SpriteEditor::undo() {
    if (!m_hasDoc || m_undo.isEmpty()) return false;
    const Snapshot snap = m_undo.takeLast();
    m_redo.append(snapshot());
    applySnapshot(snap);
    return true;
}

bool SpriteEditor::redo() {
    if (!m_hasDoc || m_redo.isEmpty()) return false;
    const Snapshot snap = m_redo.takeLast();
    m_undo.append(snapshot());
    applySnapshot(snap);
    return true;
}

bool SpriteEditor::writePixel(int x, int y, quint8 index) {
    if (!m_hasDoc || !canPaintAt(x, y)) return false;
    if (m_doc.pixel(x, y) == index) return false;
    pushUndo();
    m_doc.setPixel(x, y, index);
    setDirty(true);
    if (m_canvas) m_canvas->update();
    updateHistory();
    updateStatus();
    emit documentChanged();
    return true;
}

bool SpriteEditor::floodFill(int x, int y, quint8 index) {
    const SpriteRect *r = selectedRect();
    if (!m_hasDoc || !r || !canPaintAt(x, y)) return false;
    const quint8 target = m_doc.pixel(x, y);
    if (target == index) return false;

    QVector<QPoint> stack;
    QVector<QPoint> region;
    QVector<bool> seen(static_cast<qsizetype>(r->w) * r->h, false);
    stack.append(QPoint(x, y));
    seen[(y - r->y) * r->w + (x - r->x)] = true;
    while (!stack.isEmpty()) {
        const QPoint p = stack.takeLast();
        if (m_doc.pixel(p.x(), p.y()) != target) continue;
        region.append(p);
        const int dx[4] = {1, -1, 0, 0};
        const int dy[4] = {0, 0, 1, -1};
        for (int k = 0; k < 4; ++k) {
            const int nx = p.x() + dx[k];
            const int ny = p.y() + dy[k];
            if (nx < r->x || ny < r->y || nx >= r->x + r->w || ny >= r->y + r->h) continue;
            const qsizetype si = static_cast<qsizetype>(ny - r->y) * r->w + (nx - r->x);
            if (seen.at(si)) continue;
            seen[si] = true;
            stack.append(QPoint(nx, ny));
        }
    }
    if (region.isEmpty()) return false;
    pushUndo();
    for (const QPoint &p : region) m_doc.setPixel(p.x(), p.y(), index);
    setDirty(true);
    if (m_canvas) m_canvas->update();
    updateHistory();
    updateStatus();
    emit documentChanged();
    return true;
}

bool SpriteEditor::paintAt(int x, int y) {
    if (!m_hasDoc) return false;
    const SpriteRect *r = selectedRect();
    if (!r) {
        m_status->setText(QStringLiteral("Select a sprite in the list before drawing."));
        return false;
    }
    if (!canPaintAt(x, y)) {
        m_status->setText(QStringLiteral("Outside \"%1\" - pick that sprite in the list to draw on it.")
                              .arg(r->name));
        return false;
    }
    const int transparent = qBound(0, m_doc.transparentIndex, 255);
    switch (m_tool) {
    case Tool::Pencil:
        return writePixel(x, y, static_cast<quint8>(qBound(0, m_colorIndex, 255)));
    case Tool::Eraser:
        return writePixel(x, y, static_cast<quint8>(transparent));
    case Tool::Fill:
        return floodFill(x, y, static_cast<quint8>(qBound(0, m_colorIndex, 255)));
    case Tool::Picker: {
        const int idx = m_doc.pixel(x, y);
        if (idx < m_palette.colors.size()) {
            selectColor(idx);
            return true;
        }
        m_status->setText(QStringLiteral("Pixel (%1, %2) uses colour index %3, which is not in the "
                                         "palette.").arg(x).arg(y).arg(idx));
        return false;
    }
    }
    return false;
}

bool SpriteEditor::eraseAt(int x, int y) {
    if (!m_hasDoc || !canPaintAt(x, y)) return false;
    return writePixel(x, y, static_cast<quint8>(qBound(0, m_doc.transparentIndex, 255)));
}

bool SpriteEditor::growSheet(int newWidth, int newHeight) {
    if (newWidth < m_doc.width || newHeight < m_doc.height || newWidth > SpriteDocument::kMaxSide ||
        newHeight > SpriteDocument::kMaxSide)
        return false;
    if (newWidth == m_doc.width && newHeight == m_doc.height) return true;
    QVector<quint8> grown(static_cast<qsizetype>(newWidth) * newHeight,
                          static_cast<quint8>(qBound(0, m_doc.transparentIndex, 255)));
    for (int y = 0; y < m_doc.height; ++y)
        for (int x = 0; x < m_doc.width; ++x) grown[y * newWidth + x] = m_doc.pixel(x, y);
    m_doc.pixels = grown;
    m_doc.width = newWidth;
    m_doc.height = newHeight;
    return true;
}

bool SpriteEditor::addSprite(const QString &name, int width, int height, QString *reason) {
    auto fail = [&](const QString &message) {
        if (reason) *reason = message;
        return false;
    };
    if (!m_hasDoc) return fail(QStringLiteral("No sprite sheet is loaded."));
    QString nameReason;
    if (!isValidAssetName(name, &nameReason)) return fail(nameReason);
    if (m_doc.indexOfSprite(name) >= 0)
        return fail(QStringLiteral("A sprite named \"%1\" already exists.").arg(name));
    if (width < 1 || height < 1 || width > SpriteDocument::kMaxSide ||
        height > SpriteDocument::kMaxSide)
        return fail(QStringLiteral("A sprite must be between 1x1 and %1x%1 pixels.")
                        .arg(SpriteDocument::kMaxSide));
    // Place the new sprite right of the last one, on the top row.
    int x = 0;
    for (const SpriteRect &r : m_doc.sprites) x = qMax(x, r.x + r.w);
    const int y = 0;
    if (x + width > SpriteDocument::kMaxSide)
        return fail(QStringLiteral("The sheet has no room for another sprite at the right edge."));
    const int newWidth = qMax(m_doc.width, x + width);
    const int newHeight = qMax(m_doc.height, y + height);
    pushUndo();
    if (!growSheet(newWidth, newHeight)) return fail(QStringLiteral("Could not grow the sheet."));
    SpriteRect r;
    r.name = name;
    r.x = x;
    r.y = y;
    r.w = width;
    r.h = height;
    m_doc.sprites.append(r);
    m_selected = name;
    rebuildSpriteList();
    updateZoom();
    updateStatus();
    updateHistory();
    if (m_canvas) m_canvas->update();
    setDirty(true);
    emit documentChanged();
    return true;
}

bool SpriteEditor::renameSprite(const QString &oldName, const QString &newName) {
    if (!m_hasDoc) return false;
    const int idx = m_doc.indexOfSprite(oldName);
    if (idx < 0 || oldName == newName) return false;
    QString nameReason;
    if (!isValidAssetName(newName, &nameReason)) return false;
    if (m_doc.indexOfSprite(newName) >= 0) return false;
    pushUndo();
    m_doc.sprites[idx].name = newName;
    if (m_selected == oldName) m_selected = newName;
    rebuildSpriteList();
    updateHistory();
    updateStatus();
    setDirty(true);
    emit documentChanged();
    return true;
}

bool SpriteEditor::renameSprite(const QString &oldName, const QString &newName, QString *reason) {
    if (!m_hasDoc) {
        if (reason) *reason = QStringLiteral("No sprite sheet is loaded.");
        return false;
    }
    QString nameReason;
    if (!isValidAssetName(newName, &nameReason)) {
        if (reason) *reason = nameReason;
        return false;
    }
    if (m_doc.indexOfSprite(oldName) < 0) {
        if (reason) *reason = QStringLiteral("There is no sprite named \"%1\".").arg(oldName);
        return false;
    }
    if (m_doc.indexOfSprite(newName) >= 0) {
        if (reason) *reason = QStringLiteral("A sprite named \"%1\" already exists.").arg(newName);
        return false;
    }
    if (!renameSprite(oldName, newName)) {
        if (reason) *reason = QStringLiteral("The sprite could not be renamed.");
        return false;
    }
    return true;
}

bool SpriteEditor::removeSprite(const QString &name) {
    if (!m_hasDoc) return false;
    const int idx = m_doc.indexOfSprite(name);
    if (idx < 0) return false;
    pushUndo();
    m_doc.sprites.removeAt(idx);
    if (m_selected == name) {
        if (m_doc.sprites.isEmpty())
            m_selected.clear();
        else
            m_selected = m_doc.sprites.at(qMin(idx, static_cast<int>(m_doc.sprites.size()) - 1)).name;
    }
    rebuildSpriteList();
    updateZoom();
    updateHistory();
    updateStatus();
    if (m_canvas) m_canvas->update();
    setDirty(true);
    emit documentChanged();
    return true;
}

bool SpriteEditor::changePaletteColor(int index, const QColor &color) {
    if (!m_hasDoc || index < 0 || index >= m_palette.colors.size() || !color.isValid())
        return false;
    if (m_palette.colors.at(index) == color) return false;
    pushUndo(); // a palette edit is undoable like a pixel change
    m_palette.colors[index] = color;
    const bool wasUpdating = m_updatingUi;
    m_updatingUi = true;
    rebuildPalette();
    m_updatingUi = wasUpdating;
    updateColorLabel();
    updateStatus();
    if (m_canvas) m_canvas->update();
    setDirty(true);
    emit documentChanged();
    return true;
}

} // namespace bravoge
