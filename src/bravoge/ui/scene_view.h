#pragma once

#include <QRect>
#include <QWidget>

#include "bravoge/project/assets.h"
#include "bravoge/project/project.h"
#include "bravoge/project/scene.h"

namespace bravoge {

/// The Scene view: the 160x120 Bravo screen drawn 1:1 in pixels at exactly 4x
/// (640x480, the R36S screen) on a dark grid canvas, with the scene's objects
/// on top. Objects can be clicked, dragged to move (hold Shift to snap to the
/// 8 px grid) and double-clicking empty canvas asks for a new object there.
/// A script dragged from the Scripts shelf can be dropped straight onto an
/// object (or on empty canvas, which asks for a new object carrying it).
class SceneView : public QWidget {
    Q_OBJECT

public:
    static constexpr int kScale = 4; // 160x120 -> 640x480
    static constexpr int kStageWidth = Scene::kScreenWidth * kScale;
    static constexpr int kStageHeight = Scene::kScreenHeight * kScale;

    explicit SceneView(QWidget *parent = nullptr);

    void setScene(const Scene &scene);
    const Scene &scene() const { return m_scene; }

    void setSelectedObject(int id);
    int selectedObject() const { return m_selectedId; }

    void setSprites(const SpriteDocument &doc, const Palette &palette);
    void clearSprites();

    /// Widget rectangle of the 640x480 stage.
    QRect stageRect() const;
    /// Widget point of a world position (top-left corner of that world pixel).
    QPoint worldToWidget(double wx, double wy) const;
    /// World position under a widget point (fractions allowed).
    QPointF widgetToWorld(const QPoint &pos) const;
    /// Bounds of an object in world pixels: its sprite, or a 12x12 marker.
    QRectF objectBounds(const SceneObject &object) const;
    /// Bounds of an object in widget pixels (empty when the id is unknown).
    QRect objectRectInWidget(int id) const;

    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

signals:
    void objectSelected(int id);
    void objectMoved(int id, double x, double y);
    void scriptDropped(int objectId, const QString &scriptId);
    void addObjectRequested(double x, double y);
    void addObjectWithScriptRequested(double x, double y, const QString &scriptId);

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void mouseDoubleClickEvent(QMouseEvent *event) override;
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dragMoveEvent(QDragMoveEvent *event) override;
    void dragLeaveEvent(QDragLeaveEvent *event) override;
    void dropEvent(QDropEvent *event) override;

private:
    int objectAt(const QPointF &world) const;
    QPointF origin() const;
    void paintObject(QPainter &p, const SceneObject &object, const QPoint &stageTopLeft) const;
    void paintSprite(QPainter &p, const SpriteRect &rect, const QPoint &stageTopLeft, double wx,
                     double wy) const;

    Scene m_scene;
    SpriteDocument m_sprites;
    Palette m_palette;
    bool m_hasSprites = false;

    int m_selectedId = 0;
    int m_dropTargetId = 0;

    // Drag state
    int m_dragId = 0;
    QPointF m_dragOffset;   // world offset from object origin to the cursor
    QPoint m_pressPos;
    bool m_dragMoved = false;
    bool m_pressedEmpty = false;
};

} // namespace bravoge
