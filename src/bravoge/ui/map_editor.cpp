#include "ui/map_editor.h"

#include "bravoge/ui/theme.h"

#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFileInfo>
#include <QFormLayout>
#include <QFrame>
#include <QHBoxLayout>
#include <QIcon>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QScrollArea>
#include <QSpinBox>
#include <QToolButton>
#include <QVBoxLayout>
#include <cmath>

namespace bravoge {

namespace {

QString stepText(int steps) {
    if (steps == 1) return QStringLiteral("1 step");
    return QStringLiteral("%1 steps").arg(steps);
}

// A cell with no tile is the plain canvas back colour; a cell whose sprite is
// gone from the sheet is shown in the error tint with a "?" - never silent.
const QColor kCanvasBg(0x10, 0x13, 0x1A);
const QColor kMissingTint(0x5B, 0x2B, 0x3B);
const QColor kGridLine(241, 235, 221, 26);

QIcon tileIcon(const QPixmap &pm) {
    if (pm.isNull()) return QIcon();
    const QSize target(qBound(16, pm.width() * 2, 40), qBound(16, pm.height() * 2, 40));
    return QIcon(pm.scaled(target, Qt::KeepAspectRatio, Qt::FastTransformation));
}

} // namespace

// ------------------------------------------------------------------ map canvas

class MapCanvas : public QWidget {
public:
    explicit MapCanvas(MapEditor *editor) : QWidget(editor), m_editor(editor) {
        setObjectName(QStringLiteral("mapCanvas"));
        setMouseTracking(true);
        setFocusPolicy(Qt::StrongFocus);
        setAccessibleName(QStringLiteral("Map canvas"));
        setAccessibleDescription(
            QStringLiteral("Left click paints the selected tile, right click erases a cell"));
        setCursor(Qt::CrossCursor);
    }

    void refreshSize() {
        if (!m_editor->hasMap()) {
            setFixedSize(360, 220);
        } else {
            const TileMapDocument &m = m_editor->m_map;
            const int cell = m_editor->cellPixels();
            setFixedSize(qMax(1, m.width * cell), qMax(1, m.height * cell));
        }
        update();
    }

protected:
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.fillRect(rect(), kCanvasBg);
        p.setRenderHint(QPainter::Antialiasing, false);
        if (!m_editor->hasMap()) {
            p.setPen(Theme::Muted());
            p.drawText(rect(), Qt::AlignCenter,
                       QStringLiteral("No map yet - use New map... to create one."));
            return;
        }
        const TileMapDocument &m = m_editor->m_map;
        const int cell = m_editor->cellPixels();

        for (int ty = 0; ty < m.height; ++ty) {
            for (int tx = 0; tx < m.width; ++tx) {
                m_editor->paintTile(p, QRect(tx * cell, ty * cell, cell, cell), m.cell(tx, ty));
            }
        }

        // A subtle grid once cells are big enough to aim at.
        if (cell >= 8) {
            p.setPen(QPen(kGridLine, 1));
            for (int tx = 1; tx < m.width; ++tx) p.drawLine(tx * cell, 0, tx * cell, m.height * cell);
            for (int ty = 1; ty < m.height; ++ty) p.drawLine(0, ty * cell, m.width * cell, ty * cell);
        }

        if (m_hoverX >= 0 && m_hoverY >= 0 && m_hoverX < m.width && m_hoverY < m.height) {
            QPen pen(Theme::Text());
            pen.setWidth(2);
            p.setPen(pen);
            p.setBrush(Qt::NoBrush);
            p.drawRect(QRect(m_hoverX * cell, m_hoverY * cell, cell, cell).adjusted(1, 1, -1, -1));
        }
    }

    void mousePressEvent(QMouseEvent *event) override {
        setFocus();
        int tx = 0, ty = 0;
        if (!mapToCell(event->pos(), &tx, &ty)) return;
        if (event->button() == Qt::LeftButton) {
            m_editor->paintCell(tx, ty);
        } else if (event->button() == Qt::RightButton) {
            m_editor->eraseCell(tx, ty);
        }
        event->accept();
    }

    void mouseMoveEvent(QMouseEvent *event) override {
        int tx = 0, ty = 0;
        const bool inside = mapToCell(event->pos(), &tx, &ty);
        const int nx = inside ? tx : -1;
        const int ny = inside ? ty : -1;
        if (nx != m_hoverX || ny != m_hoverY) {
            m_hoverX = nx;
            m_hoverY = ny;
            update();
        }
        if (inside && (event->buttons() & Qt::LeftButton)) {
            m_editor->paintCell(tx, ty);
        } else if (inside && (event->buttons() & Qt::RightButton)) {
            m_editor->eraseCell(tx, ty);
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
    bool mapToCell(const QPoint &pos, int *tx, int *ty) const {
        if (!m_editor->hasMap()) return false;
        const int cell = qMax(1, m_editor->cellPixels());
        const TileMapDocument &m = m_editor->m_map;
        const int x = pos.x() / cell;
        const int y = pos.y() / cell;
        if (!m.inBounds(x, y)) return false;
        *tx = x;
        *ty = y;
        return true;
    }

    MapEditor *m_editor = nullptr;
    int m_hoverX = -1;
    int m_hoverY = -1;
};

// ----------------------------------------------------------------- map preview

class MapPreview : public QWidget {
public:
    explicit MapPreview(MapEditor *editor) : QWidget(editor), m_editor(editor) {
        setObjectName(QStringLiteral("mapPreview"));
        setAccessibleName(QStringLiteral("Whole map preview"));
        setAccessibleDescription(
            QStringLiteral("The complete map drawn with the current sprite sheet, scaled to fit"));
        setToolTip(QStringLiteral("Whole map preview: every tile at once, scaled to fit."));
    }

    void refreshSize() {
        if (!m_editor->hasMap()) {
            setFixedSize(184, 110);
            update();
            return;
        }
        const TileMapDocument &m = m_editor->m_map;
        const int ts = qBound(1, m.tileSize, 64);
        const double wpx = static_cast<double>(m.width) * ts;
        const double hpx = static_cast<double>(m.height) * ts;
        const double maxW = 184.0;
        const double maxH = 152.0;
        double scale = qMin(maxW / wpx, maxH / hpx);
        // Enlarge only by whole steps so tiny maps stay crisp; shrink smoothly
        // when the map is larger than the preview box.
        if (scale >= 1.0) scale = std::floor(scale);
        const int w = qBound(1, static_cast<int>(wpx * scale + 0.5), static_cast<int>(maxW));
        const int h = qBound(1, static_cast<int>(hpx * scale + 0.5), static_cast<int>(maxH));
        setFixedSize(w, h);
        update();
    }

protected:
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.fillRect(rect(), kCanvasBg);
        p.setRenderHint(QPainter::Antialiasing, false);
        if (!m_editor->hasMap()) {
            p.setPen(Theme::Muted());
            p.drawText(rect(), Qt::AlignCenter, QStringLiteral("No map yet"));
            return;
        }
        const TileMapDocument &m = m_editor->m_map;
        if (m.width <= 0 || m.height <= 0) return;
        const double sw = static_cast<double>(width()) / m.width;
        const double sh = static_cast<double>(height()) / m.height;

        for (int ty = 0; ty < m.height; ++ty) {
            const int y0 = qRound(ty * sh);
            const int y1 = qMax(y0 + 1, qRound((ty + 1) * sh));
            for (int tx = 0; tx < m.width; ++tx) {
                const int x0 = qRound(tx * sw);
                const int x1 = qMax(x0 + 1, qRound((tx + 1) * sw));
                m_editor->paintTile(p, QRect(x0, y0, x1 - x0, y1 - y0), m.cell(tx, ty));
            }
        }

        // Whole-tile grid only when a tile is at least 8 px wide in the preview;
        // finer lines would hide the art.
        if (sw >= 8.0) {
            p.setPen(QPen(kGridLine, 1));
            for (int tx = 1; tx < m.width; ++tx) {
                const int x = qRound(tx * sw);
                p.drawLine(x, 0, x, height());
            }
            for (int ty = 1; ty < m.height; ++ty) {
                const int y = qRound(ty * sh);
                p.drawLine(0, y, width(), y);
            }
        }
    }

private:
    MapEditor *m_editor = nullptr;
};

// ------------------------------------------------------------------ map editor

MapEditor::MapEditor(QWidget *parent) : QWidget(parent) {
    buildUi();
    clear();
}

void MapEditor::buildUi() {
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    // ------------------------------------------------------------- top bar
    auto *bar = new QFrame(this);
    bar->setProperty("role", "bar");
    bar->setFixedHeight(40);
    auto *barLayout = new QHBoxLayout(bar);
    barLayout->setContentsMargins(14, 4, 10, 4);
    barLayout->setSpacing(8);
    auto *title = new QLabel(QStringLiteral("MAPS"), bar);
    title->setProperty("muted", true);
    barLayout->addWidget(title);

    m_mapSelector = new QComboBox(bar);
    m_mapSelector->setObjectName(QStringLiteral("mapSelector"));
    m_mapSelector->setMinimumWidth(150);
    m_mapSelector->setAccessibleName(QStringLiteral("Open map"));
    m_mapSelector->setToolTip(QStringLiteral("Pick the map to edit"));
    connect(m_mapSelector, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int) {
        if (m_updatingUi) return;
        const QString stem = m_mapSelector->currentData().toString();
        if (!stem.isEmpty()) requestSwitch(stem);
    });
    barLayout->addWidget(m_mapSelector);

    auto *newButton = new QPushButton(QStringLiteral("New map..."), bar);
    newButton->setObjectName(QStringLiteral("mapNewButton"));
    newButton->setToolTip(QStringLiteral("Create a new tile map in assets/maps"));
    connect(newButton, &QPushButton::clicked, this, [this] {
        if (!m_project.isOpen()) return;
        // Suggest a name/file pair that is not taken yet.
        int n = 1;
        QString stem;
        do {
            stem = QStringLiteral("map_%1").arg(n++);
        } while (m_files.contains(stem) ||
                 QFileInfo::exists(m_project.resolveInside(QStringLiteral("assets/maps/%1.json").arg(stem))));

        QDialog dialog(this);
        dialog.setWindowTitle(QStringLiteral("New Map"));
        auto *form = new QFormLayout(&dialog);
        form->setContentsMargins(20, 18, 20, 16);
        form->setSpacing(10);
        auto *nameEdit = new QLineEdit(QStringLiteral("Map %1").arg(n - 1), &dialog);
        nameEdit->setMaxLength(48);
        nameEdit->setAccessibleName(QStringLiteral("Map name"));
        auto *stemEdit = new QLineEdit(stem, &dialog);
        stemEdit->setMaxLength(48);
        stemEdit->setAccessibleName(QStringLiteral("Map file name"));
        stemEdit->setToolTip(QStringLiteral("File name without .json: letters, digits, '_' and '-'"));
        auto *widthSpin = new QSpinBox(&dialog);
        widthSpin->setRange(1, TileMapDocument::kMaxDimension);
        widthSpin->setValue(20);
        widthSpin->setSuffix(QStringLiteral(" tiles"));
        widthSpin->setAccessibleName(QStringLiteral("Width in tiles"));
        auto *heightSpin = new QSpinBox(&dialog);
        heightSpin->setRange(1, TileMapDocument::kMaxDimension);
        heightSpin->setValue(15);
        heightSpin->setSuffix(QStringLiteral(" tiles"));
        heightSpin->setAccessibleName(QStringLiteral("Height in tiles"));
        auto *errorLabel = new QLabel(&dialog);
        errorLabel->setProperty("preview", "error");
        errorLabel->setWordWrap(true);
        form->addRow(QStringLiteral("Name:"), nameEdit);
        form->addRow(QStringLiteral("File:"), stemEdit);
        form->addRow(QStringLiteral("Width:"), widthSpin);
        form->addRow(QStringLiteral("Height:"), heightSpin);
        form->addRow(errorLabel);
        auto *buttons =
            new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
        buttons->button(QDialogButtonBox::Ok)->setText(QStringLiteral("Create map"));
        form->addRow(buttons);

        // While the user types the name, keep the file name in step until the
        // file name is edited by hand.
        bool stemEdited = false;
        connect(stemEdit, &QLineEdit::textEdited, &dialog, [&stemEdited] { stemEdited = true; });
        connect(nameEdit, &QLineEdit::textEdited, &dialog, [&stemEdited, stemEdit](const QString &t) {
            if (stemEdited) return;
            QString s = t.trimmed().toLower();
            QString out;
            for (const QChar ch : s) {
                if (ch.isLetterOrNumber() && ch.unicode() < 128)
                    out.append(ch);
                else if (ch == QLatin1Char(' ') || ch == QLatin1Char('-') || ch == QLatin1Char('_'))
                    out.append(QLatin1Char('_'));
            }
            while (out.startsWith(QLatin1Char('_'))) out.remove(0, 1);
            stemEdit->setText(out);
        });

        QString createdStem;
        auto accept = [&] {
            QString error;
            if (nameEdit->text().trimmed().isEmpty()) {
                errorLabel->setText(QStringLiteral("Give the map a name."));
                return;
            }
            if (!isValidAssetName(stemEdit->text().trimmed(), &error)) {
                errorLabel->setText(QStringLiteral("File name: ") + error);
                return;
            }
            if (m_files.contains(stemEdit->text().trimmed())) {
                errorLabel->setText(QStringLiteral("A map with this file name already exists."));
                return;
            }
            QString reason;
            if (!createMap(nameEdit->text().trimmed(), stemEdit->text().trimmed(),
                           widthSpin->value(), heightSpin->value(), &reason)) {
                errorLabel->setText(reason);
                return;
            }
            createdStem = currentStem();
            dialog.accept();
        };
        connect(buttons, &QDialogButtonBox::accepted, &dialog, accept);
        connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
        connect(nameEdit, &QLineEdit::returnPressed, &dialog, accept);
        nameEdit->setFocus();
        nameEdit->selectAll();
        if (dialog.exec() && !createdStem.isEmpty()) {
            emit logMessage(QStringLiteral("Maps: created \"%1\" (assets/maps/%2.json) - save to write it "
                                           "to the project")
                                .arg(m_map.name, createdStem),
                            false);
        }
    });
    barLayout->addWidget(newButton);

    auto *resizeButton = new QPushButton(QStringLiteral("Resize..."), bar);
    resizeButton->setObjectName(QStringLiteral("mapResizeButton"));
    resizeButton->setToolTip(QStringLiteral("Change the number of tiles across and down"));
    connect(resizeButton, &QPushButton::clicked, this, [this] {
        if (!m_hasMap) return;
        bool ok = false;
        const int w = QInputDialog::getInt(
            this, QStringLiteral("Resize Map"), QStringLiteral("Width in tiles:"), m_map.width, 1,
            TileMapDocument::kMaxDimension, 1, &ok);
        if (!ok) return;
        const int h = QInputDialog::getInt(
            this, QStringLiteral("Resize Map"), QStringLiteral("Height in tiles:"), m_map.height, 1,
            TileMapDocument::kMaxDimension, 1, &ok);
        if (!ok) return;
        if (w == m_map.width && h == m_map.height) return; // nothing to change
        QString error;
        if (!resizeMap(w, h, &error)) {
            emit logMessage(QStringLiteral("Maps: ") + error, true);
            return;
        }
        emit logMessage(QStringLiteral("Maps: resized \"%1\" to %2 x %3 tiles - save to write it")
                            .arg(m_map.name)
                            .arg(w)
                            .arg(h),
                        false);
    });
    barLayout->addWidget(resizeButton);

    auto *deleteButton = new QPushButton(QStringLiteral("Delete map..."), bar);
    deleteButton->setObjectName(QStringLiteral("mapDeleteButton"));
    deleteButton->setToolTip(QStringLiteral("Remove the current map from the project"));
    connect(deleteButton, &QPushButton::clicked, this, [this] {
        if (!m_hasMap) return;
        const QString stem = m_map.fileName;
        const bool onDisk = QFileInfo::exists(
            m_project.resolveInside(QStringLiteral("assets/maps/%1.json").arg(stem)));
        QMessageBox box(this);
        box.setIcon(QMessageBox::Warning);
        box.setWindowTitle(QStringLiteral("Delete Map"));
        box.setText(QStringLiteral("Delete map \"%1\"?").arg(m_map.name));
        box.setInformativeText(
            onDisk ? QStringLiteral("This removes assets/maps/%1.json from the project folder. "
                                    "This cannot be undone.")
                         .arg(stem)
                    : QStringLiteral("This map has not been saved yet; deleting it discards the "
                                     "unsaved tiles. This cannot be undone."));
        auto *del = box.addButton(QStringLiteral("Delete"), QMessageBox::DestructiveRole);
        auto *cancel = box.addButton(QStringLiteral("Cancel"), QMessageBox::RejectRole);
        box.setDefaultButton(cancel);
        box.setEscapeButton(cancel);
        box.exec();
        if (box.clickedButton() != del) return;
        QString error;
        if (!deleteCurrentMap(&error)) {
            emit logMessage(QStringLiteral("Maps: ") + error, true);
            return;
        }
        emit logMessage(QStringLiteral("Maps: deleted \"%1\" (assets/maps/%2.json)").arg(stem, stem),
                        false);
    });
    barLayout->addWidget(deleteButton);

    barLayout->addStretch(1);
    auto *saveButton = new QPushButton(QStringLiteral("Save map"), bar);
    saveButton->setObjectName(QStringLiteral("mapSaveButton"));
    saveButton->setProperty("role", "primary");
    saveButton->setToolTip(QStringLiteral("Save the current map to assets/maps (Ctrl+S)"));
    saveButton->setAccessibleDescription(
        QStringLiteral("Writes the current tile map to assets/maps/<file>.json"));
    connect(saveButton, &QPushButton::clicked, this, &MapEditor::saveRequested);
    barLayout->addWidget(saveButton);
    root->addWidget(bar);

    // --------------------------------------------------------------- body
    auto *bodyWidget = new QWidget(this);
    auto *body = new QHBoxLayout(bodyWidget);
    body->setContentsMargins(0, 0, 0, 0);
    body->setSpacing(0);

    // ---- left: tile picker
    auto *left = new QFrame(bodyWidget);
    left->setObjectName(QStringLiteral("mapSidePanel"));
    left->setFixedWidth(232);
    auto *leftLayout = new QVBoxLayout(left);
    leftLayout->setContentsMargins(12, 12, 12, 12);
    leftLayout->setSpacing(6);
    auto *tilesTitle = new QLabel(QStringLiteral("TILES"), left);
    tilesTitle->setProperty("muted", true);
    leftLayout->addWidget(tilesTitle);

    m_tileList = new QListWidget(left);
    m_tileList->setObjectName(QStringLiteral("mapTileList"));
    m_tileList->setIconSize(QSize(40, 40));
    m_tileList->setAccessibleName(QStringLiteral("Tile picker"));
    m_tileList->setToolTip(
        QStringLiteral("Pick a tile, then click cells on the map. Right click erases a cell."));
    connect(m_tileList, &QListWidget::currentItemChanged, this,
            [this](QListWidgetItem *current, QListWidgetItem *) {
                if (m_updatingUi || !current) return;
                selectTile(current->data(Qt::UserRole).toString());
            });
    leftLayout->addWidget(m_tileList, 1);

    m_tileLabel = new QLabel(left);
    m_tileLabel->setObjectName(QStringLiteral("mapTileLabel"));
    m_tileLabel->setWordWrap(true);
    leftLayout->addWidget(m_tileLabel);

    auto *hint = new QLabel(
        QStringLiteral("Left click paints the selected tile. Right click erases a cell. Tiles are "
                       "sprites from the Sprites tool."),
        left);
    hint->setProperty("muted", true);
    hint->setWordWrap(true);
    leftLayout->addWidget(hint);
    body->addWidget(left);

    // ---- centre: canvas + zoom bar
    auto *centre = new QWidget(bodyWidget);
    auto *centreLayout = new QVBoxLayout(centre);
    centreLayout->setContentsMargins(0, 0, 0, 0);
    centreLayout->setSpacing(0);

    auto *zoomBar = new QFrame(centre);
    zoomBar->setProperty("role", "bar");
    auto *zoomLayout = new QHBoxLayout(zoomBar);
    zoomLayout->setContentsMargins(10, 6, 10, 6);
    zoomLayout->setSpacing(4);
    auto *zoomOut = new QPushButton(QStringLiteral("-"), zoomBar);
    zoomOut->setObjectName(QStringLiteral("mapZoomOut"));
    zoomOut->setToolTip(QStringLiteral("Zoom out"));
    zoomOut->setFixedWidth(34);
    zoomOut->setAccessibleName(QStringLiteral("Zoom out"));
    connect(zoomOut, &QPushButton::clicked, this, &MapEditor::zoomOut);
    m_zoomLabel = new QLabel(zoomBar);
    m_zoomLabel->setObjectName(QStringLiteral("mapZoomLabel"));
    m_zoomLabel->setProperty("muted", true);
    m_zoomLabel->setMinimumWidth(86);
    m_zoomLabel->setAlignment(Qt::AlignCenter);
    auto *zoomIn = new QPushButton(QStringLiteral("+"), zoomBar);
    zoomIn->setObjectName(QStringLiteral("mapZoomIn"));
    zoomIn->setToolTip(QStringLiteral("Zoom in"));
    zoomIn->setFixedWidth(34);
    zoomIn->setAccessibleName(QStringLiteral("Zoom in"));
    connect(zoomIn, &QPushButton::clicked, this, &MapEditor::zoomIn);
    zoomLayout->addWidget(zoomOut);
    zoomLayout->addWidget(m_zoomLabel);
    zoomLayout->addWidget(zoomIn);
    zoomLayout->addSpacing(10);
    auto *zoomHint = new QLabel(QStringLiteral("One square = one tile"), zoomBar);
    zoomHint->setProperty("muted", true);
    zoomLayout->addWidget(zoomHint);
    zoomLayout->addStretch(1);
    centreLayout->addWidget(zoomBar);

    m_canvasScroll = new QScrollArea(centre);
    m_canvasScroll->setObjectName(QStringLiteral("mapCanvasScroll"));
    m_canvasScroll->setFrameShape(QFrame::NoFrame);
    m_canvasScroll->setWidgetResizable(false);
    m_canvasScroll->setAlignment(Qt::AlignCenter);
    m_canvasScroll->setStyleSheet(QStringLiteral("QScrollArea { background: #10131A; }"));
    m_canvas = new MapCanvas(this);
    m_canvasScroll->setWidget(m_canvas);
    centreLayout->addWidget(m_canvasScroll, 1);
    body->addWidget(centre, 1);

    // ---- right: whole-map preview
    auto *right = new QFrame(bodyWidget);
    right->setObjectName(QStringLiteral("mapPreviewPanel"));
    right->setFixedWidth(208);
    auto *rightLayout = new QVBoxLayout(right);
    rightLayout->setContentsMargins(12, 12, 12, 12);
    rightLayout->setSpacing(8);
    auto *previewTitle = new QLabel(QStringLiteral("WHOLE MAP"), right);
    previewTitle->setProperty("muted", true);
    rightLayout->addWidget(previewTitle);
    m_preview = new MapPreview(this);
    rightLayout->addWidget(m_preview, 0, Qt::AlignHCenter);
    m_previewInfo = new QLabel(right);
    m_previewInfo->setObjectName(QStringLiteral("mapPreviewInfo"));
    m_previewInfo->setProperty("muted", true);
    m_previewInfo->setWordWrap(true);
    rightLayout->addWidget(m_previewInfo);
    auto *previewHint = new QLabel(
        QStringLiteral("The preview shows the whole map with the current tiles. It updates while "
                       "you paint."),
        right);
    previewHint->setProperty("muted", true);
    previewHint->setWordWrap(true);
    rightLayout->addWidget(previewHint);
    rightLayout->addStretch(1);
    body->addWidget(right);

    root->addWidget(bodyWidget, 1);

    // ------------------------------------------------------------- footer
    auto *footer = new QFrame(this);
    footer->setProperty("role", "bar");
    footer->setFixedHeight(32);
    auto *footerLayout = new QHBoxLayout(footer);
    footerLayout->setContentsMargins(12, 2, 10, 2);
    footerLayout->setSpacing(6);
    m_status = new QLabel(footer);
    m_status->setObjectName(QStringLiteral("mapStatus"));
    m_status->setProperty("muted", true);
    footerLayout->addWidget(m_status, 1);
    auto *undoButton = new QPushButton(QStringLiteral("Undo"), footer);
    undoButton->setObjectName(QStringLiteral("mapUndoButton"));
    undoButton->setToolTip(QStringLiteral("Undo the last tile change (Ctrl+Z on the canvas)"));
    connect(undoButton, &QPushButton::clicked, this, [this] { undo(); });
    auto *redoButton = new QPushButton(QStringLiteral("Redo"), footer);
    redoButton->setObjectName(QStringLiteral("mapRedoButton"));
    redoButton->setToolTip(QStringLiteral("Redo the undone tile change (Ctrl+Y on the canvas)"));
    connect(redoButton, &QPushButton::clicked, this, [this] { redo(); });
    m_history = new QLabel(footer);
    m_history->setObjectName(QStringLiteral("mapHistory"));
    m_history->setProperty("muted", true);
    footerLayout->addWidget(m_history);
    footerLayout->addWidget(undoButton);
    footerLayout->addWidget(redoButton);
    root->addWidget(footer);
}

// ------------------------------------------------------------------ project I/O

bool MapEditor::setProject(const Project &project, const SpriteDocument &sprites,
                           const Palette &palette, QString *error) {
    auto fail = [&](const QString &message) {
        if (error) *error = message;
        return false;
    };
    clear();
    m_project = project;
    m_sprites = sprites;
    m_palette = palette;
    buildTilePixmaps();
    if (!m_project.isOpen()) {
        rebuildTileList();
        updateZoom();
        updateStatus();
        return fail(QStringLiteral("There is no open project."));
    }

    refreshFiles();
    rebuildTileList();

    QString firstError;
    QString loadedStem;
    for (const QString &stem : m_files) {
        QString mapError;
        if (loadMapInternal(stem, &mapError)) {
            loadedStem = stem;
            break;
        }
        if (firstError.isEmpty()) firstError = mapError;
        emit logMessage(QStringLiteral("Maps: cannot open assets/maps/%1.json: %2")
                            .arg(stem, mapError),
                        true);
    }
    if (loadedStem.isEmpty()) {
        clearMap();
        if (!m_files.isEmpty() && !firstError.isEmpty())
            emit logMessage(QStringLiteral("Maps: none of the %1 map files could be read.")
                                .arg(m_files.size()),
                            true);
    }
    m_updatingUi = true;
    rebuildMapSelector(loadedStem);
    m_updatingUi = false;
    updateZoom();
    updateStatus();
    updateHistory();
    emit currentMapChanged();
    emit dirtyChanged(false);
    return true;
}

void MapEditor::syncSprites(const SpriteDocument &sprites, const Palette &palette) {
    m_sprites = sprites;
    m_palette = palette;
    buildTilePixmaps();
    rebuildTileList();
    if (m_canvas) m_canvas->update();
    if (m_preview) m_preview->update();
    updateStatus();
}

void MapEditor::clear() {
    m_updatingUi = true;
    m_project = Project();
    m_sprites = SpriteDocument();
    m_palette = Palette();
    m_files.clear();
    m_tilePixmaps.clear();
    m_selectedTile.clear();
    m_hasMap = false;
    m_dirty = false;
    m_undo.clear();
    m_redo.clear();
    m_map = TileMapDocument();
    m_zoom = 3;
    if (m_mapSelector) m_mapSelector->clear();
    if (m_tileList) m_tileList->clear();
    m_updatingUi = false;
    if (m_canvas) m_canvas->refreshSize();
    if (m_preview) m_preview->refreshSize();
    if (m_status) updateStatus();
    if (m_history) updateHistory();
    if (m_zoomLabel) updateZoom();
}

void MapEditor::refreshFiles() { m_files = listMapFiles(m_project); }

bool MapEditor::save(QString *error) {
    if (!m_project.isOpen()) {
        if (error) *error = QStringLiteral("There is no open project.");
        return false;
    }
    if (!m_hasMap) {
        if (error) *error = QStringLiteral("There is no map to save.");
        return false;
    }
    if (!saveMapDocument(m_project, m_map, error)) return false;
    const QString stem = m_map.fileName;
    refreshFiles();
    m_updatingUi = true;
    rebuildMapSelector(stem);
    m_updatingUi = false;
    markSaved();
    updateStatus();
    return true;
}

void MapEditor::markSaved() {
    if (m_dirty) {
        m_dirty = false;
        emit dirtyChanged(false);
    }
    updateStatus();
    updateHistory();
}

void MapEditor::rebuildMapSelector(const QString &selectStem) {
    if (!m_mapSelector) return;
    m_mapSelector->blockSignals(true);
    m_mapSelector->clear();
    for (const QString &stem : m_files) {
        m_mapSelector->addItem(stem, stem);
        m_mapSelector->setItemData(m_mapSelector->count() - 1,
                                   QStringLiteral("assets/maps/%1.json").arg(stem),
                                   Qt::ToolTipRole);
    }
    if (!selectStem.isEmpty()) {
        const int idx = m_mapSelector->findData(selectStem);
        if (idx >= 0) m_mapSelector->setCurrentIndex(idx);
    }
    m_mapSelector->setEnabled(!m_files.isEmpty());
    m_mapSelector->blockSignals(false);
}

void MapEditor::rebuildTileList() {
    if (!m_tileList) return;
    const bool wasUpdating = m_updatingUi;
    m_updatingUi = true;
    m_tileList->clear();

    auto *erase = new QListWidgetItem(QStringLiteral("Erase (empty cell)"), m_tileList);
    erase->setData(Qt::UserRole, QString());
    erase->setToolTip(QStringLiteral("Empty cell: removes the tile from painted cells"));

    QListWidgetItem *selectedItem = (m_selectedTile.isEmpty()) ? erase : nullptr;
    for (const SpriteRect &r : m_sprites.sprites) {
        auto *item = new QListWidgetItem(
            QStringLiteral("%1  -  %2x%3").arg(r.name).arg(r.w).arg(r.h), m_tileList);
        item->setData(Qt::UserRole, r.name);
        item->setIcon(tileIcon(m_tilePixmaps.value(r.name)));
        item->setToolTip(QStringLiteral("Tile from sprite \"%1\" (%2x%3 pixels at %4,%5 in "
                                        "assets/sprites.png)")
                             .arg(r.name)
                             .arg(r.w)
                             .arg(r.h)
                             .arg(r.x)
                             .arg(r.y));
        if (r.name == m_selectedTile) selectedItem = item;
    }

    // A map may name a sprite that is not on the sheet (for example after a
    // rename). Keep the selection visible and say why it cannot be painted.
    if (!m_selectedTile.isEmpty() && !hasSprite(m_selectedTile)) {
        auto *item = new QListWidgetItem(
            QStringLiteral("%1  -  not on the sprite sheet").arg(m_selectedTile), m_tileList);
        item->setData(Qt::UserRole, m_selectedTile);
        item->setToolTip(QStringLiteral("The map refers to sprite \"%1\", but the sheet has no "
                                        "sprite with that name. Painting with it is blocked.")
                             .arg(m_selectedTile));
        selectedItem = item;
    }

    if (selectedItem) m_tileList->setCurrentItem(selectedItem);
    m_updatingUi = wasUpdating;
    updateStatus();
}

void MapEditor::buildTilePixmaps() {
    m_tilePixmaps.clear();
    if (m_sprites.width <= 0 || m_sprites.height <= 0) return;
    const int transparent = m_sprites.transparentIndex;
    for (const SpriteRect &r : m_sprites.sprites) {
        const int w = qMin(r.w, m_sprites.width - r.x);
        const int h = qMin(r.h, m_sprites.height - r.y);
        if (r.x < 0 || r.y < 0 || w <= 0 || h <= 0) continue;
        QPixmap pm(w, h);
        pm.fill(Qt::transparent);
        QPainter p(&pm);
        for (int y = 0; y < h; ++y) {
            for (int x = 0; x < w; ++x) {
                const int idx = m_sprites.pixel(r.x + x, r.y + y);
                if (idx == transparent) continue;
                const QColor c = (idx >= 0 && idx < m_palette.colors.size())
                                     ? m_palette.colors.at(idx)
                                     : kMissingTint;
                p.fillRect(x, y, 1, 1, c);
            }
        }
        p.end();
        m_tilePixmaps.insert(r.name, pm);
    }
}

void MapEditor::paintTile(QPainter &painter, const QRect &target, const QString &spriteName) const {
    painter.fillRect(target, kCanvasBg);
    if (spriteName.isEmpty()) return;
    const QPixmap pm = m_tilePixmaps.value(spriteName);
    if (pm.isNull()) {
        // The map names a sprite the sheet does not have: mark the cell instead
        // of drawing nothing, so it is never mistaken for an empty cell.
        painter.fillRect(target, kMissingTint);
        painter.setPen(Theme::Text());
        QFont f = painter.font();
        f.setBold(true);
        painter.setFont(f);
        painter.drawText(target, Qt::AlignCenter, QStringLiteral("?"));
        return;
    }
    painter.setRenderHint(QPainter::SmoothPixmapTransform, false);
    painter.drawPixmap(target, pm);
}

bool MapEditor::loadMapInternal(const QString &stem, QString *error) {
    TileMapDocument doc;
    QString loadError;
    if (!loadMapDocument(m_project, stem, &doc, &loadError)) {
        if (error) *error = loadError;
        return false;
    }
    m_map = doc;
    m_hasMap = true;
    m_dirty = false;
    m_undo.clear();
    m_redo.clear();
    if (m_preview) m_preview->refreshSize();
    updateZoom();
    updateStatus();
    updateHistory();
    return true;
}

bool MapEditor::loadMap(const QString &stem, QString *error) {
    if (!m_project.isOpen()) {
        if (error) *error = QStringLiteral("There is no open project.");
        return false;
    }
    if (!loadMapInternal(stem, error)) return false;
    if (!m_files.contains(stem)) {
        m_files.append(stem);
        m_files.sort();
    }
    m_updatingUi = true;
    rebuildMapSelector(stem);
    m_updatingUi = false;
    emit currentMapChanged();
    emit dirtyChanged(false);
    return true;
}

void MapEditor::requestSwitch(const QString &stem) {
    if (stem == m_map.fileName && m_hasMap) return;
    if (m_dirty && m_hasMap) {
        QMessageBox box(this);
        box.setIcon(QMessageBox::Warning);
        box.setWindowTitle(QStringLiteral("Unsaved Map Changes"));
        box.setText(QStringLiteral("Map \"%1\" has unsaved changes.").arg(m_map.name));
        box.setInformativeText(
            QStringLiteral("Save them before switching to \"%1\"? Without saving, edits to this "
                           "map will be lost.")
                .arg(stem));
        auto *saveChoice = box.addButton(QStringLiteral("Save"), QMessageBox::AcceptRole);
        box.addButton(QStringLiteral("Discard"), QMessageBox::DestructiveRole);
        auto *cancel = box.addButton(QStringLiteral("Cancel"), QMessageBox::RejectRole);
        box.setDefaultButton(saveChoice);
        box.setEscapeButton(cancel);
        box.exec();
        if (box.clickedButton() == cancel || box.clickedButton() == nullptr) {
            m_updatingUi = true;
            rebuildMapSelector(m_map.fileName);
            m_updatingUi = false;
            return;
        }
        if (box.clickedButton() == saveChoice) {
            QString error;
            if (!save(&error)) {
                emit logMessage(QStringLiteral("Maps: ") + error, true);
                QMessageBox::critical(this, QStringLiteral("Could Not Save the Map"), error);
                m_updatingUi = true;
                rebuildMapSelector(m_map.fileName);
                m_updatingUi = false;
                return;
            }
            emit logMessage(QStringLiteral("Maps: saved assets/maps/%1.json").arg(m_map.fileName),
                            false);
        }
    }
    QString error;
    if (!loadMapInternal(stem, &error)) {
        emit logMessage(QStringLiteral("Maps: cannot open assets/maps/%1.json: %2").arg(stem, error),
                        true);
        m_updatingUi = true;
        rebuildMapSelector(m_hasMap ? m_map.fileName : QString());
        m_updatingUi = false;
        return;
    }
    m_updatingUi = true;
    rebuildMapSelector(stem);
    m_updatingUi = false;
    emit currentMapChanged();
    emit dirtyChanged(false);
}

void MapEditor::clearMap() {
    m_map = TileMapDocument();
    m_hasMap = false;
    m_dirty = false;
    m_undo.clear();
    m_redo.clear();
    if (m_canvas) m_canvas->refreshSize();
    if (m_preview) m_preview->refreshSize();
    updateZoom();
    updateStatus();
    updateHistory();
}

bool MapEditor::createMap(const QString &name, const QString &stem, int width, int height,
                          QString *error) {
    auto fail = [&](const QString &message) {
        if (error) *error = message;
        return false;
    };
    if (!m_project.isOpen()) return fail(QStringLiteral("There is no open project."));
    QString reason;
    const QString cleanName = name.trimmed();
    if (cleanName.isEmpty() || cleanName.size() > 48)
        return fail(QStringLiteral("A map needs a name of 1 to 48 characters."));
    if (!isValidAssetName(stem, &reason)) return fail(QStringLiteral("File name: ") + reason);
    if (width < 1 || height < 1 || width > TileMapDocument::kMaxDimension ||
        height > TileMapDocument::kMaxDimension)
        return fail(QStringLiteral("Map size %1 x %2 is outside 1..%3 tiles per side.")
                        .arg(width)
                        .arg(height)
                        .arg(TileMapDocument::kMaxDimension));
    const QString path = m_project.resolveInside(QStringLiteral("assets/maps/%1.json").arg(stem));
    if (path.isEmpty()) return fail(QStringLiteral("The map path points outside the project folder."));
    if (m_files.contains(stem) || QFileInfo::exists(path))
        return fail(QStringLiteral("A map file named assets/maps/%1.json already exists.").arg(stem));

    TileMapDocument doc;
    doc.fileName = stem;
    doc.name = cleanName;
    doc.tileSize = TileMapDocument::kDefaultTileSize;
    doc.width = width;
    doc.height = height;
    doc.cells = QStringList();
    doc.cells.reserve(width * height);
    for (int i = 0; i < width * height; ++i) doc.cells.append(QString());

    m_map = doc;
    m_hasMap = true;
    m_undo.clear();
    m_redo.clear();
    refreshFiles();
    if (!m_files.contains(stem)) {
        m_files.append(stem);
        m_files.sort();
    }
    m_updatingUi = true;
    rebuildMapSelector(stem);
    m_updatingUi = false;
    if (m_canvas) m_canvas->refreshSize();
    if (m_preview) m_preview->refreshSize();
    updateZoom();
    updateStatus();
    updateHistory();
    setDirty(true);
    emit currentMapChanged();
    return true;
}

bool MapEditor::deleteCurrentMap(QString *error) {
    auto fail = [&](const QString &message) {
        if (error) *error = message;
        return false;
    };
    if (!m_project.isOpen()) return fail(QStringLiteral("There is no open project."));
    if (!m_hasMap) return fail(QStringLiteral("There is no map open."));
    const QString stem = m_map.fileName;
    const QString path = m_project.resolveInside(QStringLiteral("assets/maps/%1.json").arg(stem));
    if (!path.isEmpty() && QFileInfo::exists(path)) {
        QString delError;
        if (!deleteMapFile(m_project, stem, &delError)) return fail(delError);
    }
    refreshFiles();
    const QString next = m_files.isEmpty() ? QString() : m_files.first();
    m_updatingUi = true;
    rebuildMapSelector(next);
    m_updatingUi = false;

    bool loaded = false;
    if (!next.isEmpty()) {
        QString loadError;
        loaded = loadMapInternal(next, &loadError);
        if (!loaded) {
            // Keep going with the next readable map; the broken one is reported.
            emit logMessage(QStringLiteral("Maps: cannot open assets/maps/%1.json: %2")
                                .arg(next, loadError),
                            true);
            for (const QString &stem2 : m_files) {
                if (stem2 == next) continue;
                if (loadMapInternal(stem2, &loadError)) {
                    m_updatingUi = true;
                    rebuildMapSelector(stem2);
                    m_updatingUi = false;
                    loaded = true;
                    break;
                }
            }
        }
    }
    if (!loaded) {
        clearMap();
        if (m_selectedTile.isEmpty()) rebuildTileList();
    }
    emit currentMapChanged();
    emit dirtyChanged(false);
    return true;
}

bool MapEditor::resizeMap(int width, int height, QString *error) {
    auto fail = [&](const QString &message) {
        if (error) *error = message;
        return false;
    };
    if (!m_project.isOpen()) return fail(QStringLiteral("There is no open project."));
    if (!m_hasMap) return fail(QStringLiteral("There is no map open."));
    if (width < 1 || height < 1 || width > TileMapDocument::kMaxDimension ||
        height > TileMapDocument::kMaxDimension)
        return fail(QStringLiteral("Map size %1 x %2 is outside 1..%3 tiles per side.")
                        .arg(width)
                        .arg(height)
                        .arg(TileMapDocument::kMaxDimension));
    if (width == m_map.width && height == m_map.height) return true;

    pushUndo();
    QStringList cells;
    cells.reserve(width * height);
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            if (x < m_map.width && y < m_map.height)
                cells.append(m_map.cell(x, y));
            else
                cells.append(QString());
        }
    }
    m_map.width = width;
    m_map.height = height;
    m_map.cells = cells;
    afterEdit();
    return true;
}

// -------------------------------------------------------------------- selection

void MapEditor::selectTile(const QString &spriteName) {
    m_selectedTile = spriteName;
    const bool wasUpdating = m_updatingUi;
    m_updatingUi = true;
    if (m_tileList) {
        for (int i = 0; i < m_tileList->count(); ++i) {
            if (m_tileList->item(i)->data(Qt::UserRole).toString() == spriteName) {
                m_tileList->setCurrentRow(i);
                break;
            }
        }
    }
    m_updatingUi = wasUpdating;
    updateStatus();
}

// -------------------------------------------------------------------- editing

int MapEditor::cellPixels() const {
    const int ts = m_hasMap ? qBound(1, m_map.tileSize, 64) : TileMapDocument::kDefaultTileSize;
    return ts * qBound(1, m_zoom, 24);
}

bool MapEditor::canPaintCell(int tx, int ty) const {
    return m_hasMap && m_map.inBounds(tx, ty);
}

MapEditor::Snapshot MapEditor::snapshot() const {
    Snapshot s;
    s.width = m_map.width;
    s.height = m_map.height;
    s.cells = m_map.cells;
    return s;
}

void MapEditor::applySnapshot(const Snapshot &snap) {
    m_map.width = snap.width;
    m_map.height = snap.height;
    m_map.cells = snap.cells;
    afterEdit();
}

void MapEditor::pushUndo() {
    m_undo.append(snapshot());
    if (m_undo.size() > 80) m_undo.removeFirst();
    m_redo.clear();
    updateHistory();
}

void MapEditor::afterEdit() {
    updateZoom(); // also resizes the canvas and whole-map preview after a resize undo
    if (m_canvas) m_canvas->update();
    if (m_preview) m_preview->update();
    updateHistory();
    updateStatus();
    setDirty(true);
}

void MapEditor::setDirty(bool dirty) {
    if (m_dirty == dirty) return;
    m_dirty = dirty;
    updateStatus();
    updateHistory();
    emit dirtyChanged(m_dirty);
}

bool MapEditor::paintCell(int tx, int ty) {
    if (!m_hasMap || !m_map.inBounds(tx, ty)) return false;
    if (m_selectedTile.isEmpty()) return eraseCell(tx, ty);
    if (!hasSprite(m_selectedTile)) {
        m_status->setText(
            QStringLiteral("Tile \"%1\" is not on the sprite sheet - pick another tile or add it "
                           "in the Sprites tool.")
                .arg(m_selectedTile));
        return false;
    }
    if (m_map.cell(tx, ty) == m_selectedTile) return false;
    pushUndo();
    m_map.setCell(tx, ty, m_selectedTile);
    afterEdit();
    return true;
}

bool MapEditor::eraseCell(int tx, int ty) {
    if (!m_hasMap || !m_map.inBounds(tx, ty)) return false;
    if (m_map.cell(tx, ty).isEmpty()) return false;
    pushUndo();
    m_map.setCell(tx, ty, QString());
    afterEdit();
    return true;
}

bool MapEditor::undo() {
    if (!m_hasMap || m_undo.isEmpty()) return false;
    m_redo.append(snapshot());
    applySnapshot(m_undo.takeLast());
    return true;
}

bool MapEditor::redo() {
    if (!m_hasMap || m_redo.isEmpty()) return false;
    m_undo.append(snapshot());
    applySnapshot(m_redo.takeLast());
    return true;
}

void MapEditor::zoomIn() {
    m_zoom = qMin(12, m_zoom + 1);
    updateZoom();
}

void MapEditor::zoomOut() {
    m_zoom = qMax(1, m_zoom - 1);
    updateZoom();
}

// --------------------------------------------------------------- UI refresh

void MapEditor::updateStatus() {
    if (m_tileLabel) {
        if (!m_hasMap) {
            m_tileLabel->setText(QStringLiteral("Selected tile: -"));
        } else if (m_selectedTile.isEmpty()) {
            m_tileLabel->setText(QStringLiteral("Selected tile: Erase (empty cell)"));
        } else if (const SpriteRect *r = m_sprites.findSprite(m_selectedTile)) {
            m_tileLabel->setText(QStringLiteral("Selected tile: \"%1\" (%2x%3)")
                                     .arg(r->name)
                                     .arg(r->w)
                                     .arg(r->h));
        } else {
            m_tileLabel->setText(
                QStringLiteral("Selected tile: \"%1\" - not on the sprite sheet; painting is "
                               "blocked until that sprite exists.")
                    .arg(m_selectedTile));
        }
    }
    if (m_status) {
        if (!m_hasMap) {
            m_status->setText(m_project.isOpen()
                                  ? QStringLiteral("No map open. Use New map... to create one.")
                                  : QStringLiteral("No map open."));
        } else {
            m_status->setText(QStringLiteral("Map \"%1\"  -  %2 x %3 tiles  -  %4  -  assets/maps/%5.json")
                                  .arg(m_map.name)
                                  .arg(m_map.width)
                                  .arg(m_map.height)
                                  .arg(m_dirty ? QStringLiteral("unsaved changes")
                                               : QStringLiteral("saved"))
                                  .arg(m_map.fileName));
        }
    }
    if (auto *b = findChild<QPushButton *>(QStringLiteral("mapSaveButton")))
        b->setEnabled(m_hasMap && m_dirty);
    if (auto *b = findChild<QPushButton *>(QStringLiteral("mapResizeButton")))
        b->setEnabled(m_hasMap);
    if (auto *b = findChild<QPushButton *>(QStringLiteral("mapDeleteButton")))
        b->setEnabled(m_hasMap);
    if (auto *b = findChild<QPushButton *>(QStringLiteral("mapZoomIn")))
        b->setEnabled(m_hasMap && m_zoom < 12);
    if (auto *b = findChild<QPushButton *>(QStringLiteral("mapZoomOut")))
        b->setEnabled(m_hasMap && m_zoom > 1);
    if (auto *w = findChild<QListWidget *>(QStringLiteral("mapTileList")))
        w->setEnabled(m_project.isOpen());
    if (auto *w = findChild<QComboBox *>(QStringLiteral("mapSelector")))
        w->setEnabled(!m_files.isEmpty());
    if (auto *w = findChild<QPushButton *>(QStringLiteral("mapNewButton")))
        w->setEnabled(m_project.isOpen());
}

void MapEditor::updateHistory() {
    if (m_history)
        m_history->setText(QStringLiteral("Undo: %1  |  Redo: %2")
                               .arg(stepText(m_undo.size()), stepText(m_redo.size())));
    if (auto *b = findChild<QPushButton *>(QStringLiteral("mapUndoButton")))
        b->setEnabled(m_hasMap && !m_undo.isEmpty());
    if (auto *b = findChild<QPushButton *>(QStringLiteral("mapRedoButton")))
        b->setEnabled(m_hasMap && !m_redo.isEmpty());
}

void MapEditor::updateZoom() {
    if (m_zoomLabel) m_zoomLabel->setText(QStringLiteral("Zoom: %1%").arg(m_zoom * 100));
    if (m_canvas) m_canvas->refreshSize();
    if (m_preview) m_preview->refreshSize();
    if (m_previewInfo) {
        if (!m_hasMap) {
            m_previewInfo->setText(QStringLiteral("No map to preview yet."));
        } else {
            const int ts = qBound(1, m_map.tileSize, 64);
            m_previewInfo->setText(
                QStringLiteral("%1 x %2 tiles  =  %3 cells\n%4 x %5 px  at  %6 px per tile")
                    .arg(m_map.width)
                    .arg(m_map.height)
                    .arg(static_cast<qint64>(m_map.width) * m_map.height)
                    .arg(m_map.width * ts)
                    .arg(m_map.height * ts)
                    .arg(ts));
        }
    }
    if (auto *b = findChild<QPushButton *>(QStringLiteral("mapZoomIn")))
        b->setEnabled(m_hasMap && m_zoom < 12);
    if (auto *b = findChild<QPushButton *>(QStringLiteral("mapZoomOut")))
        b->setEnabled(m_hasMap && m_zoom > 1);
}

// -------------------------------------------------------------------- recovery

QString MapEditor::mapJsonForRecovery(QString *stem) const {
    if (!m_hasMap || !m_dirty) return QString();
    if (stem) *stem = m_map.fileName;
    return mapJsonText(m_map);
}

bool MapEditor::applyRecoveryMap(const QString &stem, const QString &json, QString *error) {
    auto fail = [&](const QString &message) {
        if (error) *error = message;
        return false;
    };
    if (!m_project.isOpen()) return fail(QStringLiteral("There is no open project."));
    QString reason;
    if (!isValidAssetName(stem, &reason)) return fail(QStringLiteral("Recovery map file: ") + reason);
    TileMapDocument doc;
    QString parseError;
    if (!parseMapJson(json, &doc, &parseError))
        return fail(QStringLiteral("Recovery map \"%1\": %2").arg(stem, parseError));
    doc.fileName = stem;

    m_map = doc;
    m_hasMap = true;
    m_undo.clear();
    m_redo.clear();
    refreshFiles();
    if (!m_files.contains(stem)) {
        m_files.append(stem);
        m_files.sort();
    }
    m_updatingUi = true;
    rebuildMapSelector(stem);
    m_updatingUi = false;
    if (m_canvas) m_canvas->refreshSize();
    if (m_preview) m_preview->refreshSize();
    updateZoom();
    updateStatus();
    updateHistory();
    setDirty(true);
    emit currentMapChanged();
    return true;
}

} // namespace bravoge
