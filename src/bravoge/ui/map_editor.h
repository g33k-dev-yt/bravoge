#pragma once

#include <QHash>
#include <QPixmap>
#include <QStringList>
#include <QVector>
#include <QWidget>

#include "bravoge/project/assets.h"
#include "bravoge/project/project.h"

class QComboBox;
class QLabel;
class QListWidget;
class QPushButton;
class QScrollArea;

namespace bravoge {

class MapCanvas;
class MapPreview;

/// Stage 6: tile map editor for assets/maps/*.json.
///
/// Maps are grids of sprite names with 8x8 tiles. The tile picker shows every
/// sprite from the project's sheet (plus Erase), the canvas shows one cell per
/// tile with a subtle grid, and a whole-map preview always shows the full
/// result. Edits stay in memory until saved; switching maps with unsaved
/// changes asks first.
class MapEditor : public QWidget {
    Q_OBJECT

public:
    explicit MapEditor(QWidget *parent = nullptr);

    /// Loads the map list and the first map. `sprites` and `palette` feed the
    /// tile picker. Returns false (and fills `error`) only when the project is
    /// not open; unreadable map files are reported through logMessage().
    bool setProject(const Project &project, const SpriteDocument &sprites,
                    const Palette &palette, QString *error);
    void syncSprites(const SpriteDocument &sprites, const Palette &palette);
    void clear();

    bool hasMap() const { return m_hasMap; }
    bool isDirty() const { return m_dirty; }
    void markSaved();
    bool save(QString *error);

    const TileMapDocument &document() const { return m_map; }
    const SpriteDocument &sprites() const { return m_sprites; }
    const Palette &palette() const { return m_palette; }
    QStringList mapFiles() const { return m_files; }
    QString currentStem() const { return m_map.fileName; }
    QString selectedTile() const { return m_selectedTile; } // "" = erase
    int zoom() const { return m_zoom; }
    bool hasSprite(const QString &name) const { return m_sprites.findSprite(name) != nullptr; }
    bool canPaintCell(int tx, int ty) const;

    bool loadMap(const QString &stem, QString *error);
    bool createMap(const QString &name, const QString &stem, int width, int height, QString *error);
    bool deleteCurrentMap(QString *error);
    bool resizeMap(int width, int height, QString *error);
    void selectTile(const QString &spriteName);
    bool paintCell(int tx, int ty);
    bool eraseCell(int tx, int ty);
    bool undo();
    bool redo();
    int undoDepth() const { return m_undo.size(); }
    int redoDepth() const { return m_redo.size(); }
    void zoomIn();
    void zoomOut();

    // Autosave support
    QString mapJsonForRecovery(QString *stem) const;
    bool applyRecoveryMap(const QString &stem, const QString &json, QString *error);

signals:
    void dirtyChanged(bool dirty);
    void saveRequested();
    void logMessage(const QString &text, bool error);
    void currentMapChanged();

private:
    friend class MapCanvas;
    friend class MapPreview;

    void buildUi();
    void rebuildTileList();
    void rebuildMapSelector(const QString &selectStem);
    void refreshFiles();
    bool loadMapInternal(const QString &stem, QString *error);
    void requestSwitch(const QString &stem);
    void clearMap();
    void buildTilePixmaps();
    void paintTile(QPainter &painter, const QRect &target, const QString &spriteName) const;
    void updateStatus();
    void updateHistory();
    void updateZoom();
    void setDirty(bool dirty);
    // Undo/redo keep the map's size as well as its cells, so resizing can be
    // undone like any other edit.
    struct Snapshot {
        int width = 0;
        int height = 0;
        QStringList cells;
    };
    Snapshot snapshot() const;
    void applySnapshot(const Snapshot &snap);
    void pushUndo();
    void afterEdit();
    int cellPixels() const;

    Project m_project;
    TileMapDocument m_map;
    SpriteDocument m_sprites;
    Palette m_palette;
    QStringList m_files;
    QHash<QString, QPixmap> m_tilePixmaps;
    QString m_selectedTile; // "" = erase
    bool m_hasMap = false;
    bool m_dirty = false;
    bool m_updatingUi = false;
    int m_zoom = 3; // cell = tileSize * zoom (8 px tiles -> 24 px cells)
    QVector<Snapshot> m_undo;
    QVector<Snapshot> m_redo;

    QComboBox *m_mapSelector = nullptr;
    QListWidget *m_tileList = nullptr;
    QLabel *m_tileLabel = nullptr;
    QLabel *m_status = nullptr;
    QLabel *m_history = nullptr;
    QLabel *m_zoomLabel = nullptr;
    QScrollArea *m_canvasScroll = nullptr;
    MapCanvas *m_canvas = nullptr;
    MapPreview *m_preview = nullptr;
    QLabel *m_previewInfo = nullptr;
};

} // namespace bravoge
