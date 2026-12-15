#pragma once

#include <QVector>
#include <QWidget>

#include "bravoge/project/assets.h"
#include "bravoge/project/project.h"

class QLabel;
class QListWidget;
class QPushButton;
class QScrollArea;
class QToolButton;
class QButtonGroup;

namespace bravoge {

class PixelCanvas;

/// Stage 5: palette view and pixel canvas for assets/sprites.png + sprites.json.
///
/// The palette from assets/palette.json is always on screen next to the sheet.
/// Drawing is limited to the selected sprite rectangle, so painting one sprite
/// can never touch a neighbour or another asset. Undo/redo keep a bounded
/// history of pixel and sprite-list snapshots; nothing is written to disk until
/// the user saves.
class SpriteEditor : public QWidget {
    Q_OBJECT

public:
    enum class Tool { Pencil, Eraser, Fill, Picker };

    explicit SpriteEditor(QWidget *parent = nullptr);

    /// Loads the palette and the sprite sheet of `project`. Returns false and
    /// fills `error` when the sheet or palette cannot be read; the editor then
    /// shows the reason and disables drawing instead of pretending it loaded.
    bool setProject(const Project &project, QString *error);
    void clear();

    bool hasDocument() const { return m_hasDoc; }
    bool isDirty() const { return m_dirty; }
    void markSaved();
    bool save(QString *error);

    const SpriteDocument &document() const { return m_doc; }
    const Palette &palette() const { return m_palette; }
    QString selectedSprite() const;
    int currentColorIndex() const { return m_colorIndex; }
    Tool tool() const { return m_tool; }
    int zoom() const { return m_zoom; }
    bool canPaintAt(int x, int y) const;

    // Commands shared by the toolbar, the shortcuts, the mouse and the tests.
    void selectSprite(const QString &name);
    void selectColor(int index);
    void setTool(Tool tool);
    void zoomIn();
    void zoomOut();
    void fitZoom();
    bool paintAt(int x, int y); // current tool at sheet pixel (x, y)
    bool eraseAt(int x, int y); // right mouse button: eraser at (x, y)
    bool addSprite(const QString &name, int width = 8, int height = 8, QString *reason = nullptr);
    bool removeSprite(const QString &name);
    bool renameSprite(const QString &oldName, const QString &newName);
    bool renameSprite(const QString &oldName, const QString &newName, QString *reason);
    bool changePaletteColor(int index, const QColor &color);
    bool undo();
    bool redo();
    int undoDepth() const { return m_undo.size(); }
    int redoDepth() const { return m_redo.size(); }

    // Autosave support: the exact bytes a recovery copy would hold.
    QByteArray pngBytes() const;
    QString jsonText() const;
    bool applyRecovery(const QByteArray &png, const QString &json, const QVector<QColor> &palette,
                       QString *error);

    QLabel *statusLabel() const { return m_status; }

signals:
    void dirtyChanged(bool dirty);
    void documentChanged(); // sprites or palette changed: the map editor refreshes tiles
    void saveRequested();
    void logMessage(const QString &text, bool error);

private:
    friend class PixelCanvas;

    struct Snapshot {
        QVector<quint8> pixels;
        QVector<SpriteRect> sprites;
        QVector<QColor> palette;
        QString selected;
        int width = 0;
        int height = 0;
    };

    void buildUi();
    void rebuildSpriteList();
    void rebuildPalette();
    void updateColorLabel();
    void updateToolButtons();
    void updateHistory();
    void updateStatus();
    void updateZoom();
    void scrollToSprite(const SpriteRect &rect);
    void setDirty(bool dirty);
    void pushUndo();
    bool writePixel(int x, int y, quint8 index);
    bool floodFill(int x, int y, quint8 index);
    bool growSheet(int newWidth, int newHeight);
    const SpriteRect *selectedRect() const;
    void applySnapshot(const Snapshot &snap);
    Snapshot snapshot() const;

    Project m_project;
    SpriteDocument m_doc;
    Palette m_palette;
    bool m_hasDoc = false;
    bool m_dirty = false;
    bool m_updatingUi = false;
    int m_colorIndex = 2;
    Tool m_tool = Tool::Pencil;
    int m_zoom = 16;

    QVector<Snapshot> m_undo;
    QVector<Snapshot> m_redo;

    QLabel *m_status = nullptr;
    QLabel *m_history = nullptr;
    QLabel *m_colorLabel = nullptr;
    QLabel *m_paletteInfo = nullptr;
    QLabel *m_zoomLabel = nullptr;
    QListWidget *m_spriteList = nullptr;
    QScrollArea *m_paletteScroll = nullptr;
    QWidget *m_paletteHost = nullptr;
    QButtonGroup *m_paletteGroup = nullptr;
    QVector<QToolButton *> m_swatches;
    QButtonGroup *m_toolGroup = nullptr;
    QToolButton *m_pencilButton = nullptr;
    QToolButton *m_eraserButton = nullptr;
    QToolButton *m_fillButton = nullptr;
    QToolButton *m_pickerButton = nullptr;
    QScrollArea *m_canvasScroll = nullptr;
    PixelCanvas *m_canvas = nullptr;
    QString m_selected;
};

} // namespace bravoge
