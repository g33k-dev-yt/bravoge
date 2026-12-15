#include "ui/inspector_panel.h"

#include "bravoge/ui/theme.h"
#include "ui/script_drag.h"

#include <QAction>
#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QDragEnterEvent>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QPushButton>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QStyle>
#include <QVBoxLayout>

#include <functional>
#include <utility>

namespace bravoge {

namespace {

constexpr int kIdRole = Qt::UserRole;

class ScriptDropList : public QListWidget {
public:
    explicit ScriptDropList(QWidget *parent, std::function<void(const QString &)> onDrop)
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
        const QString id = scriptIdFromMime(event->mimeData());
        if (id.isEmpty()) {
            QListWidget::dropEvent(event);
            return;
        }
        event->acceptProposedAction();
        if (m_onDrop) m_onDrop(id);
    }

private:
    std::function<void(const QString &)> m_onDrop;
};

} // namespace

InspectorPanel::InspectorPanel(QWidget *parent) : QWidget(parent) { buildUi(); }

void InspectorPanel::buildUi() {
    setObjectName(QStringLiteral("inspectorPanel"));
    setAccessibleName(QStringLiteral("Inspector"));
    setMinimumWidth(252);

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    auto *header = new QFrame(this);
    header->setProperty("role", "bar");
    header->setFixedHeight(30);
    auto *headerLayout = new QHBoxLayout(header);
    headerLayout->setContentsMargins(10, 0, 8, 0);
    auto *headerTitle = new QLabel(QStringLiteral("INSPECTOR"), header);
    headerTitle->setProperty("role", "dockTitle");
    headerLayout->addWidget(headerTitle);
    headerLayout->addStretch(1);
    root->addWidget(header);

    auto *scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto *content = new QWidget(scroll);
    content->setObjectName(QStringLiteral("inspectorContent"));
    auto *lay = new QVBoxLayout(content);
    lay->setContentsMargins(10, 10, 10, 10);
    lay->setSpacing(8);

    m_emptyNote = new QLabel(content);
    m_emptyNote->setObjectName(QStringLiteral("inspectorEmptyNote"));
    m_emptyNote->setProperty("muted", true);
    m_emptyNote->setWordWrap(true);
    lay->addWidget(m_emptyNote);

    // ------------------------------------------------------- object editor
    m_editorBox = new QWidget(content);
    m_editorBox->setObjectName(QStringLiteral("objectEditor"));
    auto *box = new QVBoxLayout(m_editorBox);
    box->setContentsMargins(0, 0, 0, 0);
    box->setSpacing(8);

    m_objectTitle = new QLabel(m_editorBox);
    m_objectTitle->setProperty("role", "sectionTitle");
    box->addWidget(m_objectTitle);

    auto *grid = new QGridLayout;
    grid->setContentsMargins(0, 0, 0, 0);
    grid->setHorizontalSpacing(8);
    grid->setVerticalSpacing(6);
    grid->setColumnStretch(1, 1);

    auto *nameLabel = new QLabel(QStringLiteral("Name"), m_editorBox);
    nameLabel->setProperty("muted", true);
    m_nameEdit = new QLineEdit(m_editorBox);
    m_nameEdit->setObjectName(QStringLiteral("objectNameEdit"));
    m_nameEdit->setMaxLength(32);
    m_nameEdit->setPlaceholderText(QStringLiteral("object name"));
    m_nameEdit->setAccessibleDescription(QStringLiteral(
        "Name of the selected object: letters, digits and '_', at most 32 characters"));
    grid->addWidget(nameLabel, 0, 0);
    grid->addWidget(m_nameEdit, 0, 1);

    m_nameError = new QLabel(m_editorBox);
    m_nameError->setObjectName(QStringLiteral("objectNameError"));
    m_nameError->setProperty("tone", "error");
    m_nameError->setProperty("small", true);
    m_nameError->setWordWrap(true);
    m_nameError->setVisible(false);
    grid->addWidget(m_nameError, 1, 0, 1, 2);

    auto *spriteLabel = new QLabel(QStringLiteral("Sprite"), m_editorBox);
    spriteLabel->setProperty("muted", true);
    m_spriteCombo = new QComboBox(m_editorBox);
    m_spriteCombo->setObjectName(QStringLiteral("objectSprite"));
    m_spriteCombo->setAccessibleDescription(QStringLiteral(
        "Sprite drawn for the selected object, from the project's sprite sheet"));
    grid->addWidget(spriteLabel, 2, 0);
    grid->addWidget(m_spriteCombo, 2, 1);

    auto *posLabel = new QLabel(QStringLiteral("Position"), m_editorBox);
    posLabel->setProperty("muted", true);
    auto *posRow = new QWidget(m_editorBox);
    auto *posLayout = new QHBoxLayout(posRow);
    posLayout->setContentsMargins(0, 0, 0, 0);
    posLayout->setSpacing(6);
    auto *xLabel = new QLabel(QStringLiteral("X"), posRow);
    xLabel->setProperty("muted", true);
    m_xSpin = new QDoubleSpinBox(posRow);
    m_xSpin->setObjectName(QStringLiteral("objectX"));
    m_xSpin->setDecimals(1);
    m_xSpin->setRange(0.0, double(Scene::kScreenWidth - 1));
    m_xSpin->setSingleStep(1.0);
    m_xSpin->setKeyboardTracking(false);
    m_xSpin->setMaximumWidth(78);
    m_xSpin->setAccessibleName(QStringLiteral("X position"));
    m_xSpin->setToolTip(QStringLiteral("Horizontal position in pixels (0-159)"));
    auto *yLabel = new QLabel(QStringLiteral("Y"), posRow);
    yLabel->setProperty("muted", true);
    m_ySpin = new QDoubleSpinBox(posRow);
    m_ySpin->setObjectName(QStringLiteral("objectY"));
    m_ySpin->setDecimals(1);
    m_ySpin->setRange(0.0, double(Scene::kScreenHeight - 1));
    m_ySpin->setSingleStep(1.0);
    m_ySpin->setKeyboardTracking(false);
    m_ySpin->setMaximumWidth(78);
    m_ySpin->setAccessibleName(QStringLiteral("Y position"));
    m_ySpin->setToolTip(QStringLiteral("Vertical position in pixels (0-119)"));
    posLayout->addWidget(xLabel);
    posLayout->addWidget(m_xSpin);
    posLayout->addSpacing(4);
    posLayout->addWidget(yLabel);
    posLayout->addWidget(m_ySpin);
    posLayout->addStretch(1);
    grid->addWidget(posLabel, 3, 0);
    grid->addWidget(posRow, 3, 1);
    box->addLayout(grid);

    m_drawCheck = new QCheckBox(QStringLiteral("Draw sprite before scripts"), m_editorBox);
    m_drawCheck->setObjectName(QStringLiteral("drawSpriteCheck"));
    m_drawCheck->setToolTip(QStringLiteral(
        "When off, the sprite is not drawn on the scene; scripts still run for the object"));
    box->addWidget(m_drawCheck);

    box->addSpacing(2);
    auto *scriptsTitle = new QLabel(QStringLiteral("SCRIPTS ON THIS OBJECT"), m_editorBox);
    scriptsTitle->setProperty("role", "sectionTitle");
    box->addWidget(scriptsTitle);

    m_scriptList = new ScriptDropList(m_editorBox, [this](const QString &scriptId) {
        if (m_objectId > 0) emit attachScriptRequested(m_objectId, scriptId);
    });
    m_scriptList->setObjectName(QStringLiteral("objectScripts"));
    m_scriptList->setMinimumHeight(74);
    m_scriptList->setToolTip(QStringLiteral(
        "Scripts attached to this object, in run order. Drop a script here to attach it."));
    m_scriptList->setAccessibleName(QStringLiteral("Scripts on the selected object"));
    box->addWidget(m_scriptList);

    m_noScripts = new QLabel(
        QStringLiteral("No scripts attached yet. Drag one from the Scripts shelf here or onto "
                       "the object, or use Add script / preset."),
        m_editorBox);
    m_noScripts->setProperty("muted", true);
    m_noScripts->setProperty("small", true);
    m_noScripts->setWordWrap(true);
    box->addWidget(m_noScripts);

    auto *scriptButtons = new QHBoxLayout;
    scriptButtons->setSpacing(6);
    m_attachButton = new QPushButton(QStringLiteral("Add script / preset"), m_editorBox);
    m_attachButton->setObjectName(QStringLiteral("attachScriptButton"));
    m_attachButton->setProperty("compact", true);
    m_attachButton->setToolTip(QStringLiteral("Attach a preset or custom script to this object"));
    m_attachMenu = new QMenu(m_attachButton);
    m_attachButton->setMenu(m_attachMenu);
    m_detachButton = new QPushButton(QStringLiteral("Remove"), m_editorBox);
    m_detachButton->setObjectName(QStringLiteral("detachScriptButton"));
    m_detachButton->setProperty("compact", true);
    m_detachButton->setToolTip(QStringLiteral("Detach the selected script from this object"));
    scriptButtons->addWidget(m_attachButton, 3);
    scriptButtons->addWidget(m_detachButton, 2);
    box->addLayout(scriptButtons);

    auto *hint = new QLabel(
        QStringLiteral("Inside an attached script, x, y and sprite are this object's values. "
                       "The generated src/main.es is written on Save."),
        m_editorBox);
    hint->setProperty("muted", true);
    hint->setProperty("small", true);
    hint->setWordWrap(true);
    box->addWidget(hint);

    lay->addWidget(m_editorBox);

    // -------------------------------------------------------- mode footer
    auto *line = new QFrame(content);
    line->setProperty("role", "hline");
    line->setFixedHeight(1);
    lay->addWidget(line);

    m_note = new QLabel(content);
    m_note->setObjectName(QStringLiteral("generatedNote"));
    m_note->setProperty("muted", true);
    m_note->setProperty("small", true);
    m_note->setWordWrap(true);
    lay->addWidget(m_note);
    lay->addStretch(1);

    scroll->setWidget(content);
    root->addWidget(scroll, 1);

    // ------------------------------------------------------------ behaviour
    connect(m_nameEdit, &QLineEdit::editingFinished, this, [this] {
        if (m_updating || m_objectId <= 0) return;
        const QString name = m_nameEdit->text().trimmed();
        QString reason;
        if (!isValidObjectName(name, &reason)) {
            setNameError(reason);
            return;
        }
        setNameError(QString());
        emit nameEdited(m_objectId, name);
    });
    connect(m_spriteCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            [this](int index) {
                if (m_updating || m_objectId <= 0 || index < 0) return;
                const QString sprite = m_spriteCombo->itemData(index).toString();
                if (sprite == m_shownSprite) return;
                emit spriteEdited(m_objectId, sprite);
            });
    connect(m_xSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this,
            [this](double) {
                if (m_updating || m_objectId <= 0) return;
                emit positionEdited(m_objectId, m_xSpin->value(), m_ySpin->value());
            });
    connect(m_ySpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this,
            [this](double) {
                if (m_updating || m_objectId <= 0) return;
                emit positionEdited(m_objectId, m_xSpin->value(), m_ySpin->value());
            });
    connect(m_drawCheck, &QCheckBox::toggled, this, [this](bool checked) {
        if (m_updating || m_objectId <= 0) return;
        emit drawSpriteEdited(m_objectId, checked);
    });
    connect(m_scriptList, &QListWidget::currentRowChanged, this,
            [this](int) { if (!m_updating) updateButtons(); });
    connect(m_detachButton, &QPushButton::clicked, this, [this] {
        if (m_objectId <= 0) return;
        QListWidgetItem *item = m_scriptList->currentItem();
        if (!item) return;
        const QString id = item->data(kIdRole).toString();
        if (!id.isEmpty()) emit detachScriptRequested(m_objectId, id);
    });
    connect(m_attachMenu, &QMenu::aboutToShow, this, &InspectorPanel::rebuildAttachMenu);

    m_emptyNote->setText(QStringLiteral("No project open."));
    m_editorBox->setVisible(false);
    updateModeNote();
    updateButtons();
}

void InspectorPanel::setProjectOpen(bool open) {
    m_projectOpen = open;
    if (!open) showObject(nullptr);
    updateModeNote();
}

void InspectorPanel::setSceneMode(bool on) {
    m_sceneMode = on;
    updateModeNote();
}

void InspectorPanel::setSprites(const QStringList &spriteNames) {
    m_spriteNames = spriteNames;
    rebuildSpriteCombo();
}

void InspectorPanel::setScripts(const QVector<CustomScript> &customScripts) {
    m_customScripts = customScripts;
    rebuildScriptList();
}

void InspectorPanel::showObject(const SceneObject *object) {
    m_updating = true;
    m_objectId = object ? object->id : 0;
    m_editorBox->setVisible(object != nullptr);
    m_emptyNote->setVisible(object == nullptr);
    m_emptyNote->setText(m_projectOpen
                             ? QStringLiteral("Select an object in the scene or the object list "
                                              "to edit its properties.")
                             : QStringLiteral("No project open."));
    if (object) {
        m_objectTitle->setText(QStringLiteral("OBJECT #%1").arg(object->id));
        m_shownSprite = object->sprite;
        m_attached = object->scripts;
        m_nameEdit->setText(object->name);
        setNameError(QString());
        rebuildSpriteCombo();
        m_xSpin->setValue(object->x);
        m_ySpin->setValue(object->y);
        m_drawCheck->setChecked(object->drawSprite);
        rebuildScriptList();
    } else {
        m_shownSprite.clear();
        m_attached.clear();
    }
    m_updating = false;
    updateButtons();
}

void InspectorPanel::setNameError(const QString &text) {
    const bool bad = !text.isEmpty();
    m_nameError->setText(text);
    m_nameError->setVisible(bad);
    if (m_nameEdit->property("invalid").toBool() != bad) {
        m_nameEdit->setProperty("invalid", bad);
        m_nameEdit->style()->unpolish(m_nameEdit);
        m_nameEdit->style()->polish(m_nameEdit);
    }
}

void InspectorPanel::rebuildSpriteCombo() {
    const QSignalBlocker block(m_spriteCombo);
    m_spriteCombo->clear();
    m_spriteCombo->addItem(QStringLiteral("(no sprite)"), QString());
    for (const QString &name : m_spriteNames) m_spriteCombo->addItem(name, name);
    int index = m_spriteCombo->findData(m_shownSprite);
    if (index < 0 && !m_shownSprite.isEmpty()) {
        m_spriteCombo->addItem(QStringLiteral("%1 (missing)").arg(m_shownSprite), m_shownSprite);
        index = m_spriteCombo->count() - 1;
    }
    m_spriteCombo->setCurrentIndex(index < 0 ? 0 : index);
}

void InspectorPanel::rebuildScriptList() {
    const QSignalBlocker block(m_scriptList);
    m_scriptList->clear();
    for (const QString &id : m_attached) {
        auto *item = new QListWidgetItem(scriptLabel(id, m_customScripts));
        item->setData(kIdRole, id);
        const QString kind = scriptKind(id, m_customScripts);
        if (kind.isEmpty()) {
            item->setForeground(Theme::Error());
            item->setToolTip(QStringLiteral(
                "This script is missing: there is no preset or scripts/%1.es. Remove it, or "
                "create that script.").arg(id));
        } else if (kind == QStringLiteral("preset")) {
            item->setToolTip(QStringLiteral("Built-in preset script (read-only)"));
        } else {
            item->setToolTip(QStringLiteral("Custom script: scripts/%1.es").arg(id));
        }
        m_scriptList->addItem(item);
    }
    m_scriptList->setCurrentRow(-1);
    m_noScripts->setVisible(m_attached.isEmpty());
}

void InspectorPanel::rebuildAttachMenu() {
    m_attachMenu->clear();
    const bool hasObject = m_objectId > 0;
    auto addEntry = [this](const QString &id, const QString &text, const QString &summary) {
        const bool attached = m_attached.contains(id);
        QAction *action = m_attachMenu->addAction(
            attached ? QStringLiteral("%1 - attached").arg(text) : text);
        action->setToolTip(summary);
        action->setEnabled(!attached);
        connect(action, &QAction::triggered, this, [this, id] {
            if (m_objectId > 0) emit attachScriptRequested(m_objectId, id);
        });
    };
    for (const ScriptPreset &p : scriptPresets())
        addEntry(p.id, QStringLiteral("%1 (preset)").arg(p.title), p.summary);
    if (!m_customScripts.isEmpty()) {
        m_attachMenu->addSeparator();
        for (const CustomScript &c : m_customScripts)
            addEntry(c.id, QStringLiteral("%1 (custom)").arg(c.id),
                     QStringLiteral("scripts/%1.es").arg(c.id));
    }
    m_attachMenu->setEnabled(hasObject);
}

void InspectorPanel::updateModeNote() {
    if (!m_projectOpen) {
        m_note->setText(QString());
        return;
    }
    if (m_sceneMode) {
        m_note->setText(QStringLiteral(
            "Scene mode: BravoGE generates src/main.es from the scene and its scripts when you "
            "save or run. To write your own EasyScript, create a script in PROJECT / ASSETS and "
            "open it in the Code tool."));
    } else {
        m_note->setText(QStringLiteral(
            "Plain script mode: src/main.es is hand-written. Add an object or a script to switch "
            "to Scene mode, where BravoGE generates src/main.es from the scene."));
    }
}

void InspectorPanel::updateButtons() {
    const bool hasObject = m_objectId > 0;
    if (m_attachButton) m_attachButton->setEnabled(hasObject);
    if (m_detachButton)
        m_detachButton->setEnabled(hasObject && m_scriptList && m_scriptList->currentItem());
}

} // namespace bravoge
