#include "ui/scene_view.h"

#include "bravoge/ui/theme.h"
#include "ui/script_drag.h"

#include <QDragEnterEvent>
#include <QDragLeaveEvent>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QFontMetrics>
#include <QGuiApplication>
#include <QImage>
#include <QMouseEvent>
#include <QMimeData>
#include <QPainter>

#include <cmath>

namespace bravoge {

namespace {

constexpr int kPlaceholderSize = 12; // world pixels, for objects without a sprite

QString numberText(double v) {
    const double rounded = std::floor(v + 0.5);
    if (std::fabs(v - rounded) < 1e-9) return QString::number(static_cast<qlonglong>(rounded));
    return QString::number(v, 'f', 1);
}

QString boundsLabel(const SceneObject &o) {
    return QStringLiteral("%1  %2, %3").arg(o.name, numberText(o.x), numberText(o.y));
}

} // namespace

SceneView::SceneView(QWidget *parent) : QWidget(parent) {
    setObjectName(QStringLiteral("sceneView"));
    setAcceptDrops(true);
    setMouseTracking(true);
    setFocusPolicy(Qt::StrongFocus);
    setAccessibleName(QStringLiteral("Scene view"));
    setAccessibleDescription(QStringLiteral(
        "The 160 by 120 game screen shown at 4x (640 by 480). Click an object to select it, "
        "drag it to move it, double-click empty space to add an object and drop a script onto "
        "an object to attach it."));
    setMinimumSize(420, 340);
}

QSize SceneView::sizeHint() const { return QSize(kStageWidth + 48, kStageHeight + 48); }

QSize SceneView::minimumSizeHint() const { return QSize(420, 340); }

void SceneView::setScene(const Scene &scene) {
    m_scene = scene;
    if (m_selectedId != 0 && !m_scene.findObject(m_selectedId)) m_selectedId = 0;
    if (m_dragId != 0 && !m_scene.findObject(m_dragId)) {
        m_dragId = 0;
        m_dragMoved = false;
    }
    if (m_dropTargetId != 0 && !m_scene.findObject(m_dropTargetId)) m_dropTargetId = 0;
    update();
}

void SceneView::setSelectedObject(int id) {
    if (m_selectedId == id) return;
    m_selectedId = id;
    update();
}

void SceneView::setSprites(const SpriteDocument &doc, const Palette &palette) {
    m_sprites = doc;
    m_palette = palette;
    m_hasSprites = doc.width > 0 && doc.height > 0 && !doc.pixels.isEmpty();
    update();
}

void SceneView::clearSprites() {
    m_sprites = SpriteDocument();
    m_palette = Palette();
    m_hasSprites = false;
    update();
}

QPointF SceneView::origin() const {
    // Centred when there is room; otherwise pinned near the top-left so the
    // stage never scrolls out of reach. The stage is never scaled.
    const int x = qMax(10, (width() - kStageWidth) / 2);
    const int y = qMax(10, (height() - kStageHeight) / 2);
    return QPointF(x, y);
}

QRect SceneView::stageRect() const {
    const QPointF o = origin();
    return QRect(qRound(o.x()), qRound(o.y()), kStageWidth, kStageHeight);
}

QPoint SceneView::worldToWidget(double wx, double wy) const {
    const QPointF o = origin();
    return QPoint(qRound(o.x() + wx * kScale), qRound(o.y() + wy * kScale));
}

QPointF SceneView::widgetToWorld(const QPoint &pos) const {
    const QPointF o = origin();
    return QPointF((pos.x() - o.x()) / kScale, (pos.y() - o.y()) / kScale);
}

QRectF SceneView::objectBounds(const SceneObject &object) const {
    if (m_hasSprites && !object.sprite.isEmpty()) {
        if (const SpriteRect *r = m_sprites.findSprite(object.sprite))
            return QRectF(object.x, object.y, r->w, r->h);
    }
    return QRectF(object.x, object.y, kPlaceholderSize, kPlaceholderSize);
}

QRect SceneView::objectRectInWidget(int id) const {
    const SceneObject *o = m_scene.findObject(id);
    if (!o) return QRect();
    const QRectF b = objectBounds(*o);
    const QPoint tl = worldToWidget(b.x(), b.y());
    return QRect(tl.x(), tl.y(), qRound(b.width() * kScale), qRound(b.height() * kScale));
}

int SceneView::objectAt(const QPointF &world) const {
    // Topmost first: later objects are drawn over earlier ones.
    for (int i = m_scene.objects.size() - 1; i >= 0; --i) {
        const SceneObject &o = m_scene.objects.at(i);
        const QRectF b = objectBounds(o).adjusted(-1, -1, 1, 1);
        if (b.contains(world)) return o.id;
    }
    return 0;
}

void SceneView::paintSprite(QPainter &p, const SpriteRect &rect, const QPoint &stageTopLeft,
                            double wx, double wy) const {
    if (rect.w <= 0 || rect.h <= 0) return;
    if (rect.x < 0 || rect.y < 0 || rect.x + rect.w > m_sprites.width ||
        rect.y + rect.h > m_sprites.height)
        return;
    QImage image(rect.w, rect.h, QImage::Format_ARGB32);
    image.fill(Qt::transparent);
    const int transparent = m_sprites.transparentIndex;
    for (int y = 0; y < rect.h; ++y) {
        for (int x = 0; x < rect.w; ++x) {
            const int idx = m_sprites.pixel(rect.x + x, rect.y + y);
            if (idx == transparent || idx < 0 || idx >= m_palette.colors.size()) continue;
            image.setPixelColor(x, y, m_palette.colors.at(idx));
        }
    }
    const QPoint tl = stageTopLeft + QPoint(qRound(wx * kScale), qRound(wy * kScale));
    p.setRenderHint(QPainter::SmoothPixmapTransform, false);
    p.drawImage(QRect(tl.x(), tl.y(), rect.w * kScale, rect.h * kScale), image);
}

void SceneView::paintObject(QPainter &p, const SceneObject &object,
                            const QPoint &stageTopLeft) const {
    const QRectF bounds = objectBounds(object);
    const QPoint tl = stageTopLeft +
                      QPoint(qRound(bounds.x() * kScale), qRound(bounds.y() * kScale));
    const QRect screen(tl.x(), tl.y(), qRound(bounds.width() * kScale),
                       qRound(bounds.height() * kScale));

    if (object.drawSprite && m_hasSprites && !object.sprite.isEmpty()) {
        if (const SpriteRect *r = m_sprites.findSprite(object.sprite)) {
            paintSprite(p, *r, stageTopLeft, object.x, object.y);
        } else {
            // Unknown sprite: show a marker with a question mark rather than
            // pretending the object is invisible.
            p.fillRect(screen, QColor(43, 48, 64, 220));
            p.setPen(QPen(Theme::Error(), 2, Qt::DashLine));
            p.drawRect(screen.adjusted(1, 1, -1, -1));
            p.setPen(Theme::Error());
            QFont f = font();
            f.setPixelSize(22);
            f.setBold(true);
            p.setFont(f);
            p.drawText(screen, Qt::AlignCenter, QStringLiteral("?"));
        }
    } else {
        // No sprite drawn: a dashed frame marks where the object is, so it can
        // still be seen, selected and dragged in the scene.
        p.fillRect(screen, QColor(43, 48, 64, 90));
        QPen pen(Theme::Muted(), 2, object.drawSprite ? Qt::DotLine : Qt::DashLine);
        p.setPen(pen);
        p.drawRect(screen.adjusted(1, 1, -1, -1));
    }

    // Name tag under the object.
    QFont f = font();
    f.setPixelSize(11);
    p.setFont(f);
    const QFontMetrics fm(f);
    const QString tag = object.id == m_selectedId ? boundsLabel(object) : object.name;
    const int textWidth = fm.horizontalAdvance(tag);
    QRect tagRect(screen.left(), screen.bottom() + 3, textWidth + 8, fm.height() + 2);
    // Keep tags inside the stage.
    if (tagRect.bottom() > stageTopLeft.y() + kStageHeight - 1)
        tagRect.moveBottom(screen.top() - 3);
    if (tagRect.right() > stageTopLeft.x() + kStageWidth - 1)
        tagRect.moveRight(stageTopLeft.x() + kStageWidth - 2);
    p.fillRect(tagRect, QColor(13, 16, 22, 205));
    p.setPen(object.id == m_selectedId ? Theme::Warm() : QColor(QStringLiteral("#C9CFDA")));
    p.drawText(tagRect, Qt::AlignCenter, tag);
}

void SceneView::paintEvent(QPaintEvent *) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, false);
    p.setRenderHint(QPainter::TextAntialiasing, true);

    // Dark navy surround, like a console screen sitting on a desk.
    p.fillRect(rect(), QColor(QStringLiteral("#0D1016")));

    const QRect stage = stageRect();
    const QPoint topLeft = stage.topLeft();

    // The console screen: palette colour 0, or black.
    const QColor clearColor = (!m_palette.colors.isEmpty() && m_palette.colors.at(0).isValid())
                                  ? m_palette.colors.at(0)
                                  : QColor(Qt::black);
    p.fillRect(stage, clearColor);

    // Grid: one line per 4 world pixels (16 screen px), stronger every 8
    // (32 screen px), so positions are easy to read off the canvas.
    p.save();
    p.setClipRect(stage);
    for (int x = 0; x <= Scene::kScreenWidth; x += 4) {
        const bool major = x % 8 == 0;
        p.setPen(QColor(255, 255, 255, major ? 24 : 11));
        p.drawLine(topLeft.x() + x * kScale, stage.top(), topLeft.x() + x * kScale,
                   stage.bottom() + 1);
    }
    for (int y = 0; y <= Scene::kScreenHeight; y += 4) {
        const bool major = y % 8 == 0;
        p.setPen(QColor(255, 255, 255, major ? 24 : 11));
        p.drawLine(stage.left(), topLeft.y() + y * kScale, stage.right() + 1,
                   topLeft.y() + y * kScale);
    }

    // Objects, in scene order.
    for (const SceneObject &o : m_scene.objects) paintObject(p, o, topLeft);
    p.restore();

    // Stage frame with tick marks, like a viewfinder.
    p.setPen(QPen(QColor(QStringLiteral("#3C4356")), 2));
    p.drawRect(stage.adjusted(0, 0, -1, -1));

    // Selection and drop-target overlays are drawn after everything else.
    p.save();
    p.setClipRect(stage.adjusted(0, 0, 0, 0));
    if (const SceneObject *sel = m_scene.findObject(m_selectedId)) {
        const QRect r = objectRectInWidget(sel->id).adjusted(-3, -3, 3, 3).intersected(stage);
        if (!r.isEmpty()) {
            p.setPen(QPen(Theme::Warm(), 2));
            p.setBrush(Qt::NoBrush);
            p.drawRect(r.adjusted(1, 1, -1, -1));
            // Corner handles.
            p.setPen(Qt::NoPen);
            p.setBrush(Theme::Warm());
            const int h = 4;
            p.drawRect(r.left() - h / 2, r.top() - h / 2, h, h);
            p.drawRect(r.right() - h / 2 + 1, r.top() - h / 2, h, h);
            p.drawRect(r.left() - h / 2, r.bottom() - h / 2 + 1, h, h);
            p.drawRect(r.right() - h / 2 + 1, r.bottom() - h / 2 + 1, h, h);
        }
    }
    if (const SceneObject *target = m_scene.findObject(m_dropTargetId)) {
        const QRect r = objectRectInWidget(target->id).adjusted(-5, -5, 5, 5).intersected(stage);
        if (!r.isEmpty()) {
            QPen pen(Theme::Lime(), 3);
            p.setPen(pen);
            p.setBrush(QColor(183, 243, 76, 28));
            p.drawRect(r.adjusted(1, 1, -1, -1));
        }
    }
    p.restore();

    // Empty scene: say what can be done instead of showing a silent void.
    if (m_scene.objects.isEmpty()) {
        QFont f = font();
        f.setPixelSize(15);
        f.setBold(true);
        p.setFont(f);
        p.setPen(QColor(QStringLiteral("#D7DCE6")));
        const QRect titleRect(stage.left(), stage.top() + stage.height() / 2 - 28, stage.width(), 24);
        p.drawText(titleRect, Qt::AlignCenter, QStringLiteral("No objects yet"));
        f.setPixelSize(12);
        f.setBold(false);
        p.setFont(f);
        p.setPen(Theme::Muted());
        const QRect hintRect(stage.left(), stage.top() + stage.height() / 2, stage.width(), 24);
        p.drawText(hintRect, Qt::AlignCenter,
                   QStringLiteral("Double-click the canvas to add an object, or drag a script here "
                                  "from the left panel."));
    }
}

void SceneView::mousePressEvent(QMouseEvent *event) {
    if (event->button() != Qt::LeftButton) {
        QWidget::mousePressEvent(event);
        return;
    }
    const QPointF world = widgetToWorld(event->position().toPoint());
    const int id = objectAt(world);
    m_pressPos = event->position().toPoint();
    m_dragMoved = false;
    m_pressedEmpty = false;
    if (id != 0) {
        if (m_selectedId != id) {
            m_selectedId = id;
            update();
            emit objectSelected(id);
        }
        const SceneObject *o = m_scene.findObject(id);
        m_dragId = id;
        m_dragOffset = o ? QPointF(world.x() - o->x, world.y() - o->y) : QPointF();
    } else {
        m_dragId = 0;
        m_pressedEmpty = stageRect().contains(event->position().toPoint());
        if (m_selectedId != 0) {
            m_selectedId = 0;
            update();
            emit objectSelected(0);
        }
    }
}

void SceneView::mouseMoveEvent(QMouseEvent *event) {
    if (m_dragId == 0 || !(event->buttons() & Qt::LeftButton)) {
        QWidget::mouseMoveEvent(event);
        return;
    }
    if (!m_dragMoved &&
        (event->position().toPoint() - m_pressPos).manhattanLength() < 3)
        return;
    m_dragMoved = true;
    const SceneObject *o = m_scene.findObject(m_dragId);
    if (!o) return;
    const QPointF world = widgetToWorld(event->position().toPoint());
    double nx = world.x() - m_dragOffset.x();
    double ny = world.y() - m_dragOffset.y();
    const bool snap = QGuiApplication::keyboardModifiers() & Qt::ShiftModifier;
    const double step = snap ? 8.0 : 1.0;
    nx = std::round(nx / step) * step;
    ny = std::round(ny / step) * step;
    nx = qBound(0.0, nx, double(Scene::kScreenWidth - 1));
    ny = qBound(0.0, ny, double(Scene::kScreenHeight - 1));
    if (std::fabs(nx - o->x) > 1e-9 || std::fabs(ny - o->y) > 1e-9)
        emit objectMoved(m_dragId, nx, ny);
}

void SceneView::mouseReleaseEvent(QMouseEvent *event) {
    if (event->button() == Qt::LeftButton) {
        m_dragId = 0;
        m_dragMoved = false;
        m_pressedEmpty = false;
    }
    QWidget::mouseReleaseEvent(event);
}

void SceneView::mouseDoubleClickEvent(QMouseEvent *event) {
    if (event->button() != Qt::LeftButton) {
        QWidget::mouseDoubleClickEvent(event);
        return;
    }
    if (!stageRect().contains(event->position().toPoint())) return;
    const QPointF world = widgetToWorld(event->position().toPoint());
    if (objectAt(world) != 0) {
        // Double-clicking an object keeps it selected; nothing else to do.
        m_dragId = 0;
        return;
    }
    m_dragId = 0;
    const double x = qBound(0.0, std::round(world.x()), double(Scene::kScreenWidth - 1));
    const double y = qBound(0.0, std::round(world.y()), double(Scene::kScreenHeight - 1));
    emit addObjectRequested(x, y);
}

void SceneView::dragEnterEvent(QDragEnterEvent *event) {
    if (!scriptIdFromMime(event->mimeData()).isEmpty()) {
        event->acceptProposedAction();
    } else {
        event->ignore();
    }
}

void SceneView::dragMoveEvent(QDragMoveEvent *event) {
    const QString scriptId = scriptIdFromMime(event->mimeData());
    if (scriptId.isEmpty()) {
        event->ignore();
        return;
    }
    const QPointF world = widgetToWorld(event->position().toPoint());
    const int target = objectAt(world);
    if (target != m_dropTargetId) {
        m_dropTargetId = target;
        update();
    }
    event->acceptProposedAction();
}

void SceneView::dragLeaveEvent(QDragLeaveEvent *event) {
    if (m_dropTargetId != 0) {
        m_dropTargetId = 0;
        update();
    }
    QWidget::dragLeaveEvent(event);
}

void SceneView::dropEvent(QDropEvent *event) {
    const QString scriptId = scriptIdFromMime(event->mimeData());
    m_dropTargetId = 0;
    update();
    if (scriptId.isEmpty()) {
        event->ignore();
        return;
    }
    const QPointF world = widgetToWorld(event->position().toPoint());
    const int target = objectAt(world);
    if (target != 0) {
        emit scriptDropped(target, scriptId);
    } else if (stageRect().contains(event->position().toPoint())) {
        const double x = qBound(0.0, std::round(world.x()), double(Scene::kScreenWidth - 1));
        const double y = qBound(0.0, std::round(world.y()), double(Scene::kScreenHeight - 1));
        emit addObjectWithScriptRequested(x, y, scriptId);
    }
    event->acceptProposedAction();
}

} // namespace bravoge
