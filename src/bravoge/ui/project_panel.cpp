#include "ui/project_panel.h"

#include "bravoge/ui/theme.h"
#include "ui/pixel_icons.h"
#include "ui/script_drag.h"

#include <QDrag>
#include <QDragEnterEvent>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QFont>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QMimeData>
#include <QPainter>
#include <QPixmap>
#include <QPushButton>
#include <QVBoxLayout>

#include <functional>
#include <utility>

namespace bravoge {

namespace {

constexpr int kIdRole = Qt::UserRole;
constexpr int kKindRole = Qt::UserRole + 1;
constexpr int kPresetKind = 0;
constexpr int kCustomKind = 1;

// The objects list also accepts a dropped script: the object under the cursor
// gets it attached.
class ObjectList : public QListWidget {
public:
    explicit ObjectList(QWidget *parent, std::function<void(int, const QString &)> onDrop)
        : QListWidget(parent), m_onDrop(std::move(onDrop)) {
        setAcceptDrops(true);
    }

protected:
    void dragEnterEvent(QDragEnterEvent *event) override {
        if (!scriptIdFromMime(event->mimeData()).isEmpty())
            event->acceptProposedAction();
        else
            QListWidget::dragEnterEvent(event);
    }
    void dragMoveEvent(QDragMoveEvent *event) override {
        if (!scriptIdFromMime(event->mimeData()).isEmpty())
            event->acceptProposedAction();
        else
            QListWidget::dragMoveEvent(event);
    }
    void dropEvent(QDropEvent *event) override {
        const QString scriptId = scriptIdFromMime(event->mimeData());
        if (scriptId.isEmpty()) {
            QListWidget::dropEvent(event);
            return;
        }
        if (QListWidgetItem *item = itemAt(event->position().toPoint())) {
            if (m_onDrop) m_onDrop(item->data(kIdRole).toInt(), scriptId);
        }
        event->acceptProposedAction();
    }

private:
    std::function<void(int, const QString &)> m_onDrop;
};

// The Scripts shelf is the drag source: pressing and dragging an entry starts
// a drag carrying the script id.
class ScriptShelf : public QListWidget {
public:
    explicit ScriptShelf(QWidget *parent) : QListWidget(parent) {
        setDragEnabled(true);
        setDragDropMode(QAbstractItemView::DragOnly);
        setDefaultDropAction(Qt::CopyAction);
    }

protected:
    void startDrag(Qt::DropActions) override {
        QListWidgetItem *item = currentItem();
        if (!item) return;
        const QString id = item->data(kIdRole).toString();
        if (id.isEmpty()) return;
        auto *drag = new QDrag(this);
        drag->setMimeData(makeScriptMime(id));
        drag->exec(Qt::CopyAction);
    }
};

QLabel *sectionTitle(const QString &text, QWidget *parent) {
    auto *label = new QLabel(text, parent);
    label->setProperty("role", "sectionTitle");
    return label;
}

} // namespace

ProjectPanel::ProjectPanel(QWidget *parent) : QWidget(parent) { buildUi(); }

void ProjectPanel::buildUi() {
    setObjectName(QStringLiteral("projectPanel"));
    setAccessibleName(QStringLiteral("Project and assets"));
    setMinimumWidth(204);

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    auto *header = new QFrame(this);
    header->setProperty("role", "bar");
    header->setFixedHeight(30);
    auto *headerLayout = new QHBoxLayout(header);
    headerLayout->setContentsMargins(10, 0, 8, 0);
    auto *headerTitle = new QLabel(QStringLiteral("PROJECT / ASSETS"), header);
    headerTitle->setProperty("role", "dockTitle");
    headerLayout->addWidget(headerTitle);
    headerLayout->addStretch(1);
    root->addWidget(header);

    auto *content = new QWidget(this);
    auto *layout = new QVBoxLayout(content);
    layout->setContentsMargins(10, 8, 10, 10);
    layout->setSpacing(6);

    m_modeNote = new QLabel(content);
    m_modeNote->setObjectName(QStringLiteral("sceneModeNote"));
    m_modeNote->setProperty("muted", true);
    m_modeNote->setWordWrap(true);
    layout->addWidget(m_modeNote);

    m_objectsTitle = sectionTitle(QStringLiteral("OBJECTS (0)"), content);
    layout->addWidget(m_objectsTitle);

    m_objects = new ObjectList(content, [this](int objectId, const QString &scriptId) {
        emit scriptDroppedOnObject(objectId, scriptId);
    });
    m_objects->setObjectName(QStringLiteral("objectList"));
    m_objects->setIconSize(QSize(24, 24));
    m_objects->setUniformItemSizes(true);
    m_objects->setMinimumHeight(96);
    m_objects->setToolTip(QStringLiteral(
        "Objects in the scene. Drop a script from the Scripts shelf on an object to attach it."));
    m_objects->setAccessibleName(QStringLiteral("Scene objects"));
    layout->addWidget(m_objects, 3);

    auto *objectButtons = new QHBoxLayout;
    objectButtons->setSpacing(6);
    m_addObject = new QPushButton(QStringLiteral("+ Add Object"), content);
    m_addObject->setObjectName(QStringLiteral("addObjectButton"));
    m_addObject->setProperty("compact", true);
    m_addObject->setToolTip(QStringLiteral(
        "Add an object to the scene. A plain-script project switches to Scene mode, where "
        "BravoGE generates src/main.es from the scene."));
    m_removeObject = new QPushButton(QStringLiteral("Remove"), content);
    m_removeObject->setObjectName(QStringLiteral("removeObjectButton"));
    m_removeObject->setProperty("compact", true);
    m_removeObject->setToolTip(QStringLiteral("Remove the selected object from the scene"));
    objectButtons->addWidget(m_addObject, 3);
    objectButtons->addWidget(m_removeObject, 2);
    layout->addLayout(objectButtons);

    layout->addSpacing(4);
    auto *scriptsHeader = new QHBoxLayout;
    scriptsHeader->addWidget(sectionTitle(QStringLiteral("SCRIPTS"), content));
    scriptsHeader->addStretch(1);
    auto *scriptsHint = new QLabel(QStringLiteral("drag onto an object"), content);
    scriptsHint->setProperty("muted", true);
    scriptsHint->setProperty("small", true);
    scriptsHeader->addWidget(scriptsHint);
    layout->addLayout(scriptsHeader);

    m_scripts = new ScriptShelf(content);
    m_scripts->setObjectName(QStringLiteral("scriptList"));
    m_scripts->setIconSize(QSize(18, 18));
    m_scripts->setMinimumHeight(120);
    m_scripts->setToolTip(QStringLiteral(
        "Preset and custom scripts. Drag one onto an object in the scene or the object list; "
        "double-click to read a preset or edit your own script in the Code tool."));
    m_scripts->setAccessibleName(QStringLiteral("Scripts shelf"));
    layout->addWidget(m_scripts, 4);

    auto *scriptButtons = new QHBoxLayout;
    scriptButtons->setSpacing(6);
    m_newScript = new QPushButton(QStringLiteral("New Script"), content);
    m_newScript->setObjectName(QStringLiteral("newScriptButton"));
    m_newScript->setProperty("compact", true);
    m_newScript->setToolTip(QStringLiteral(
        "Create a custom script in scripts/<id>.es and edit it in the Code tool"));
    m_deleteScript = new QPushButton(QStringLiteral("Delete"), content);
    m_deleteScript->setObjectName(QStringLiteral("deleteScriptButton"));
    m_deleteScript->setProperty("compact", true);
    m_deleteScript->setToolTip(QStringLiteral(
        "Delete the selected custom script and detach it from every object"));
    scriptButtons->addWidget(m_newScript, 3);
    scriptButtons->addWidget(m_deleteScript, 2);
    layout->addLayout(scriptButtons);

    layout->addSpacing(4);
    layout->addWidget(sectionTitle(QStringLiteral("ASSETS"), content));
    auto *assetButtons = new QHBoxLayout;
    assetButtons->setSpacing(6);
    auto makeAsset = [content, assetButtons](const QString &text, const QString &name,
                                             const QString &tip) {
        auto *b = new QPushButton(text, content);
        b->setObjectName(name);
        b->setProperty("compact", true);
        b->setToolTip(tip);
        assetButtons->addWidget(b);
        return b;
    };
    m_assetSprites = makeAsset(QStringLiteral("Sprites"), QStringLiteral("assetSpritesButton"),
                               QStringLiteral("Open the sprite and palette editor"));
    m_assetMap = makeAsset(QStringLiteral("Maps"), QStringLiteral("assetMapsButton"),
                           QStringLiteral("Open the tile map editor"));
    m_assetAudio = makeAsset(QStringLiteral("Audio"), QStringLiteral("assetAudioButton"),
                             QStringLiteral("Open the audio panel (WAV import)"));
    layout->addLayout(assetButtons);

    root->addWidget(content, 1);

    // ------------------------------------------------------------- behaviour
    connect(m_objects, &QListWidget::currentItemChanged, this,
            [this](QListWidgetItem *current) {
                if (m_rebuilding) return;
                emit objectSelected(current ? current->data(kIdRole).toInt() : 0);
                updateButtons();
            });
    connect(m_scripts, &QListWidget::currentItemChanged, this,
            [this](QListWidgetItem *) {
                if (!m_rebuilding) updateButtons();
            });
    connect(m_scripts, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem *item) {
        if (item) emit scriptActivated(item->data(kIdRole).toString());
    });
    connect(m_addObject, &QPushButton::clicked, this, &ProjectPanel::addObjectRequested);
    connect(m_removeObject, &QPushButton::clicked, this, [this] {
        const int id = selectedObjectId();
        if (id > 0) emit removeObjectRequested(id);
    });
    connect(m_newScript, &QPushButton::clicked, this, &ProjectPanel::newScriptRequested);
    connect(m_deleteScript, &QPushButton::clicked, this, [this] {
        bool custom = false;
        const QString id = selectedScriptId(&custom);
        if (custom && !id.isEmpty()) emit deleteScriptRequested(id);
    });
    connect(m_assetSprites, &QPushButton::clicked, this,
            [this] { emit assetRequested(QStringLiteral("sprites")); });
    connect(m_assetMap, &QPushButton::clicked, this,
            [this] { emit assetRequested(QStringLiteral("map")); });
    connect(m_assetAudio, &QPushButton::clicked, this,
            [this] { emit assetRequested(QStringLiteral("audio")); });

    updateModeNote();
    updateButtons();
}

void ProjectPanel::setProjectOpen(bool open) {
    m_projectOpen = open;
    if (!open) {
        m_scene = Scene();
        m_customScripts.clear();
        m_selectedId = 0;
        m_activeScriptId.clear();
        rebuildObjects();
        rebuildScripts();
    }
    updateModeNote();
    updateButtons();
}

void ProjectPanel::setSprites(const SpriteDocument &doc, const Palette &palette) {
    m_sprites = doc;
    m_palette = palette;
    m_hasSprites = doc.width > 0 && doc.height > 0 && !doc.pixels.isEmpty();
    rebuildObjects();
}

void ProjectPanel::clearSprites() {
    m_sprites = SpriteDocument();
    m_palette = Palette();
    m_hasSprites = false;
    rebuildObjects();
}

void ProjectPanel::setScene(const Scene &scene, int selectedId) {
    m_scene = scene;
    m_selectedId = selectedId;
    rebuildObjects();
}

void ProjectPanel::setScripts(const QVector<CustomScript> &customs) {
    m_customScripts = customs;
    rebuildScripts();
}

void ProjectPanel::setSceneMode(bool on) {
    m_sceneMode = on;
    updateModeNote();
}

void ProjectPanel::setSelectedObject(int id) {
    if (m_selectedId == id) return;
    m_selectedId = id;
    m_rebuilding = true;
    int row = -1;
    for (int i = 0; i < m_objects->count(); ++i)
        if (m_objects->item(i)->data(kIdRole).toInt() == id) row = i;
    if (row >= 0)
        m_objects->setCurrentRow(row);
    else
        m_objects->setCurrentRow(-1);
    m_rebuilding = false;
    updateButtons();
}

void ProjectPanel::setActiveScript(const QString &id) {
    if (m_activeScriptId == id) return;
    m_activeScriptId = id;
    for (int i = 0; i < m_scripts->count(); ++i) {
        QListWidgetItem *item = m_scripts->item(i);
        QFont f = m_scripts->font();
        if (item->data(kIdRole).toString() == m_activeScriptId) f.setBold(true);
        item->setFont(f);
    }
}

void ProjectPanel::updateModeNote() {
    if (!m_projectOpen) {
        m_modeNote->setText(QString());
        m_modeNote->setVisible(false);
        return;
    }
    m_modeNote->setVisible(true);
    if (m_sceneMode) {
        m_modeNote->setText(QStringLiteral(
            "Scene mode: Save writes objects.json, scripts/*.es and the generated src/main.es."));
    } else {
        m_modeNote->setText(QStringLiteral(
            "Plain script mode: src/main.es is hand-written. Adding an object or a script "
            "switches to Scene mode, where BravoGE generates src/main.es from the scene."));
    }
}

void ProjectPanel::updateButtons() {
    bool custom = false;
    const QString scriptId = selectedScriptId(&custom);
    if (m_addObject) m_addObject->setEnabled(m_projectOpen);
    if (m_removeObject) m_removeObject->setEnabled(m_projectOpen && selectedObjectId() > 0);
    if (m_newScript) m_newScript->setEnabled(m_projectOpen);
    if (m_deleteScript) m_deleteScript->setEnabled(m_projectOpen && custom && !scriptId.isEmpty());
    for (QPushButton *b : {m_assetSprites, m_assetMap, m_assetAudio})
        if (b) b->setEnabled(m_projectOpen);
}

int ProjectPanel::selectedObjectId() const {
    QListWidgetItem *item = m_objects ? m_objects->currentItem() : nullptr;
    return item ? item->data(kIdRole).toInt() : 0;
}

QString ProjectPanel::selectedScriptId(bool *isCustom) const {
    if (isCustom) *isCustom = false;
    QListWidgetItem *item = m_scripts ? m_scripts->currentItem() : nullptr;
    if (!item) return QString();
    if (isCustom) *isCustom = item->data(kKindRole).toInt() == kCustomKind;
    return item->data(kIdRole).toString();
}

QIcon ProjectPanel::objectThumb(const SceneObject &object) const {
    QPixmap pm(24, 24);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, false);

    if (m_hasSprites && !object.sprite.isEmpty()) {
        if (const SpriteRect *r = m_sprites.findSprite(object.sprite)) {
            if (r->w > 0 && r->h > 0 && r->x >= 0 && r->y >= 0 && r->x + r->w <= m_sprites.width &&
                r->y + r->h <= m_sprites.height) {
                QImage image(r->w, r->h, QImage::Format_ARGB32);
                image.fill(Qt::transparent);
                const int transparent = m_sprites.transparentIndex;
                const int colors = int(m_palette.colors.size());
                for (int y = 0; y < r->h; ++y) {
                    for (int x = 0; x < r->w; ++x) {
                        const int idx = m_sprites.pixel(r->x + x, r->y + y);
                        if (idx == transparent || idx < 0 || idx >= colors) continue;
                        image.setPixelColor(x, y, m_palette.colors.at(idx));
                    }
                }
                QPixmap src = QPixmap::fromImage(image);
                QPixmap scaled;
                if (r->w > 22 || r->h > 22)
                    scaled = src.scaled(22, 22, Qt::KeepAspectRatio, Qt::FastTransformation);
                else {
                    const int scale = qMax(1, qMin(22 / r->w, 22 / r->h));
                    scaled = src.scaled(r->w * scale, r->h * scale, Qt::KeepAspectRatio,
                                        Qt::FastTransformation);
                }
                p.drawPixmap((24 - scaled.width()) / 2, (24 - scaled.height()) / 2, scaled);
                p.end();
                return QIcon(pm);
            }
        }
    }

    // No sprite (or an unknown one): the same marker the Scene view shows.
    p.fillRect(4, 4, 16, 16, Theme::Raised());
    p.setPen(QPen(Theme::Warm(), 2));
    p.setBrush(Qt::NoBrush);
    p.drawRect(4, 4, 15, 15);
    p.end();
    return QIcon(pm);
}

void ProjectPanel::rebuildObjects() {
    m_rebuilding = true;
    m_objects->clear();
    int selectRow = -1;
    for (int i = 0; i < m_scene.objects.size(); ++i) {
        const SceneObject &o = m_scene.objects.at(i);
        auto *item = new QListWidgetItem(objectThumb(o), o.name);
        item->setData(kIdRole, o.id);
        QStringList tips;
        tips << QStringLiteral("Object #%1 at %2, %3").arg(o.id).arg(o.x).arg(o.y);
        tips << (o.sprite.isEmpty() ? QStringLiteral("no sprite")
                                    : QStringLiteral("sprite: %1").arg(o.sprite));
        tips << (o.scripts.isEmpty()
                     ? QStringLiteral("no scripts attached")
                     : QStringLiteral("scripts: %1").arg(o.scripts.join(QStringLiteral(", "))));
        tips << QStringLiteral("Drop a script here to attach it");
        item->setToolTip(tips.join(QLatin1Char('\n')));
        m_objects->addItem(item);
        if (o.id == m_selectedId) selectRow = i;
    }
    if (selectRow >= 0)
        m_objects->setCurrentRow(selectRow);
    else
        m_objects->setCurrentRow(-1);
    m_objectsTitle->setText(QStringLiteral("OBJECTS (%1)").arg(m_scene.objects.size()));
    m_rebuilding = false;
    updateButtons();
}

void ProjectPanel::rebuildScripts() {
    const QString keep = selectedScriptId();
    const QIcon scriptIcon = pixelIcon(PixelIcon::Script);

    m_rebuilding = true;
    m_scripts->clear();
    for (const ScriptPreset &p : scriptPresets()) {
        auto *item = new QListWidgetItem(scriptIcon, p.title);
        item->setData(kIdRole, p.id);
        item->setData(kKindRole, kPresetKind);
        item->setToolTip(QStringLiteral("%1 (built-in preset)\n%2\nDrag onto an object to attach "
                                        "it; double-click to read its code.")
                             .arg(p.title, p.summary));
        m_scripts->addItem(item);
    }
    for (const CustomScript &c : m_customScripts) {
        auto *item = new QListWidgetItem(scriptIcon, c.id);
        item->setData(kIdRole, c.id);
        item->setData(kKindRole, kCustomKind);
        item->setToolTip(QStringLiteral("%1 (your script: scripts/%1.es)\nDrag onto an object to "
                                        "attach it; double-click to edit it in the Code tool.")
                             .arg(c.id));
        m_scripts->addItem(item);
    }

    int selectRow = -1;
    int activeRow = -1;
    for (int i = 0; i < m_scripts->count(); ++i) {
        QListWidgetItem *item = m_scripts->item(i);
        const QString id = item->data(kIdRole).toString();
        if (id == m_activeScriptId) activeRow = i;
        if (!keep.isEmpty() && id == keep) selectRow = i;
        QFont f = m_scripts->font();
        if (id == m_activeScriptId) f.setBold(true);
        item->setFont(f);
    }
    if (selectRow < 0) selectRow = activeRow;
    if (selectRow < 0 && m_scripts->count() > 0) selectRow = 0;
    m_scripts->setCurrentRow(selectRow);
    m_rebuilding = false;
    updateButtons();
}

} // namespace bravoge
