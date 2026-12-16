#include "ui/extras_editors.h"

#include "bravoge/ui/theme.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPainter>
#include <QPushButton>
#include <QSpinBox>
#include <QVBoxLayout>

#include <cmath>
#include <functional>

namespace bravoge {

// ------------------------------------------------------------- shared canvas

class ColourCanvas : public QWidget {
public:
    explicit ColourCanvas(QWidget *parent = nullptr) : QWidget(parent) {
        setMinimumSize(360, 270);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        setAutoFillBackground(false);
    }

    std::function<void(QPainter &, const QSize &)> paint;

protected:
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.fillRect(rect(), Theme::Panel());
        if (paint) paint(p, size());
        p.setPen(Theme::Muted());
        p.setBrush(Qt::NoBrush);
        p.drawRect(rect().adjusted(0, 0, -1, -1));
    }
};

namespace {

QColor paletteColor(const QVector<QColor> &palette, int index, const QColor &fallback) {
    if (index >= 0 && index < palette.size() && palette.at(index).isValid())
        return palette.at(index);
    return fallback;
}

QString defaultText(int id) { return QStringLiteral("Element %1").arg(id); }

void prepareList(QListWidget *list, const QString &name) {
    list->setAccessibleName(name);
    list->setFocusPolicy(Qt::StrongFocus);
    list->setMinimumWidth(150);
}

} // namespace

// ---------------------------------------------------------------- RoomsEditor

RoomsEditor::RoomsEditor(QWidget *parent) : QWidget(parent) {
    setObjectName(QStringLiteral("roomsEditorPage"));
    setAccessibleName(QStringLiteral("Rooms tool"));

    auto *root = new QHBoxLayout(this);
    root->setContentsMargins(12, 12, 12, 12);
    root->setSpacing(12);

    auto *left = new QVBoxLayout;
    auto *leftTitle = new QLabel(QStringLiteral("ROOMS"), this);
    leftTitle->setProperty("role", "dockTitle");
    left->addWidget(leftTitle);
    m_roomList = new QListWidget(this);
    m_roomList->setObjectName(QStringLiteral("roomList"));
    prepareList(m_roomList, QStringLiteral("Rooms"));
    left->addWidget(m_roomList, 1);
    auto *leftButtons = new QHBoxLayout;
    m_addRoomButton = new QPushButton(QStringLiteral("Add Room"), this);
    m_addRoomButton->setObjectName(QStringLiteral("addRoomButton"));
    m_removeRoomButton = new QPushButton(QStringLiteral("Remove"), this);
    m_removeRoomButton->setObjectName(QStringLiteral("removeRoomButton"));
    leftButtons->addWidget(m_addRoomButton);
    leftButtons->addWidget(m_removeRoomButton);
    left->addLayout(leftButtons);
    root->addLayout(left);

    auto *form = new QFormLayout;
    form->setLabelAlignment(Qt::AlignRight);
    m_nameEdit = new QLineEdit(this);
    m_nameEdit->setObjectName(QStringLiteral("roomNameEdit"));
    m_nameEdit->setMaxLength(32);
    m_mapCombo = new QComboBox(this);
    m_mapCombo->setObjectName(QStringLiteral("roomMapCombo"));
    m_bgSpin = new QSpinBox(this);
    m_bgSpin->setObjectName(QStringLiteral("roomBgSpin"));
    m_bgSpin->setRange(0, 15);
    m_spawnXSpin = new QSpinBox(this);
    m_spawnXSpin->setObjectName(QStringLiteral("roomSpawnXSpin"));
    m_spawnXSpin->setRange(0, 159);
    m_spawnYSpin = new QSpinBox(this);
    m_spawnYSpin->setObjectName(QStringLiteral("roomSpawnYSpin"));
    m_spawnYSpin->setRange(0, 119);
    form->addRow(QStringLiteral("Name"), m_nameEdit);
    form->addRow(QStringLiteral("Map"), m_mapCombo);
    form->addRow(QStringLiteral("Background"), m_bgSpin);
    form->addRow(QStringLiteral("Spawn X"), m_spawnXSpin);
    form->addRow(QStringLiteral("Spawn Y"), m_spawnYSpin);

    m_exitList = new QListWidget(this);
    m_exitList->setObjectName(QStringLiteral("roomExitList"));
    prepareList(m_exitList, QStringLiteral("Room exits"));
    m_exitList->setMaximumHeight(90);
    form->addRow(QStringLiteral("Exits"), m_exitList);

    auto *exitGrid = new QGridLayout;
    m_exitTargetCombo = new QComboBox(this);
    m_exitTargetCombo->setObjectName(QStringLiteral("roomExitTargetCombo"));
    m_exitXSpin = new QSpinBox(this);
    m_exitXSpin->setRange(0, 160);
    m_exitYSpin = new QSpinBox(this);
    m_exitYSpin->setRange(0, 120);
    m_exitWSpin = new QSpinBox(this);
    m_exitWSpin->setRange(1, 160);
    m_exitHSpin = new QSpinBox(this);
    m_exitHSpin->setRange(1, 120);
    exitGrid->addWidget(new QLabel(QStringLiteral("Target"), this), 0, 0);
    exitGrid->addWidget(m_exitTargetCombo, 0, 1);
    exitGrid->addWidget(new QLabel(QStringLiteral("X"), this), 1, 0);
    exitGrid->addWidget(m_exitXSpin, 1, 1);
    exitGrid->addWidget(new QLabel(QStringLiteral("Y"), this), 1, 2);
    exitGrid->addWidget(m_exitYSpin, 1, 3);
    exitGrid->addWidget(new QLabel(QStringLiteral("W"), this), 2, 0);
    exitGrid->addWidget(m_exitWSpin, 2, 1);
    exitGrid->addWidget(new QLabel(QStringLiteral("H"), this), 2, 2);
    exitGrid->addWidget(m_exitHSpin, 2, 3);
    form->addRow(exitGrid);
    auto *exitButtons = new QHBoxLayout;
    m_addExitButton = new QPushButton(QStringLiteral("Add Exit"), this);
    m_addExitButton->setObjectName(QStringLiteral("addExitButton"));
    m_removeExitButton = new QPushButton(QStringLiteral("Remove Exit"), this);
    m_removeExitButton->setObjectName(QStringLiteral("removeExitButton"));
    exitButtons->addWidget(m_addExitButton);
    exitButtons->addWidget(m_removeExitButton);
    form->addRow(exitButtons);
    root->addLayout(form);

    m_canvas = new ColourCanvas(this);
    m_canvas->setObjectName(QStringLiteral("roomsCanvas"));
    m_canvas->paint = [this](QPainter &p, const QSize &size) {
        Q_UNUSED(size);
        const double scale = 3.0;
        const QRect screen(QPoint(12, 12), QSize(int(160 * scale), int(120 * scale)));
        p.fillRect(screen, QColor(QStringLiteral("#0E1015")));
        p.setPen(Theme::Muted());
        p.drawRect(screen.adjusted(0, 0, -1, -1));
        auto toScreen = [&](double x, double y) {
            return QPointF(screen.left() + x * scale, screen.top() + y * scale);
        };
        const Room *room = m_doc.findRoom(m_roomId);
        if (!room) {
            p.drawText(screen, Qt::AlignCenter,
                       QStringLiteral("No rooms yet. Add a room to start."));
            return;
        }
        const QColor bg = paletteColor(m_palette, room->bgColor, QColor(QStringLiteral("#1B2030")));
        p.fillRect(screen.adjusted(1, 1, -1, -1), bg);
        for (const RoomExit &e : room->exits) {
            p.setPen(QPen(Theme::Warm(), 2, Qt::DashLine));
            p.setBrush(QColor(242, 182, 109, 45));
            p.drawRect(QRectF(toScreen(e.x, e.y), QSizeF(e.w * scale, e.h * scale)));
            p.setPen(Theme::Text());
            p.drawText(QRectF(toScreen(e.x, e.y), QSizeF(qMax(36.0, e.w * scale), 16)),
                       Qt::AlignLeft | Qt::AlignTop, QStringLiteral("> %1").arg(e.targetRoomId));
        }
        p.setPen(QPen(Theme::Lime(), 2));
        p.setBrush(Theme::Lime());
        const QPointF spawn = toScreen(room->spawnX, room->spawnY);
        p.drawEllipse(spawn, 5, 5);
        p.setBrush(Qt::NoBrush);
        p.setPen(Theme::Text());
        p.drawText(QRectF(screen.left() + 6, screen.bottom() + 8, screen.width(), 20),
                   Qt::AlignLeft, QStringLiteral("%1  |  bg %2  |  %3 exit(s)")
                                      .arg(room->name)
                                      .arg(room->bgColor)
                                      .arg(room->exits.size()));
    };
    root->addWidget(m_canvas, 1);

    connect(m_addRoomButton, &QPushButton::clicked, this, [this] {
        if (m_doc.rooms.size() >= 64) return;
        addRoom(QStringLiteral("Room %1").arg(m_doc.nextId));
    });
    connect(m_removeRoomButton, &QPushButton::clicked, this, [this] {
        if (m_roomId != 0) removeRoom(m_roomId);
    });
    connect(m_roomList, &QListWidget::currentRowChanged, this, [this](int row) {
        if (m_updating || row < 0 || row >= m_doc.rooms.size()) return;
        m_roomId = m_doc.rooms.at(row).id;
        m_exitIndex = -1;
        m_updating = true;
        refreshLists();
        loadRoomFields();
        m_updating = false;
        updateCanvas();
    });
    connect(m_nameEdit, &QLineEdit::textEdited, this, [this](const QString &text) {
        if (m_updating) return;
        Room *r = currentRoom();
        if (!r) return;
        QString clean;
        for (QChar c : text)
            if (c.unicode() >= 32 && c.unicode() <= 126) clean += c;
        clean = clean.left(32).trimmed();
        if (clean.isEmpty()) return;
        for (const Room &other : m_doc.rooms)
            if (other.id != r->id && other.name == clean) return;
        r->name = clean;
        m_updating = true;
        refreshLists();
        m_updating = false;
        updateCanvas();
        emitEdited();
    });
    connect(m_mapCombo, &QComboBox::currentTextChanged, this, [this](const QString &text) {
        if (m_updating) return;
        Room *r = currentRoom();
        if (!r) return;
        const QString id = text == QLatin1String("(none)") ? QString() : text;
        if (r->mapId == id) return;
        r->mapId = id;
        updateCanvas();
        emitEdited();
    });
    auto spinEdit = [this](QSpinBox *spin, int Room::*field) {
        connect(spin, QOverload<int>::of(&QSpinBox::valueChanged), this, [this, field](int v) {
            if (m_updating) return;
            Room *r = currentRoom();
            if (!r) return;
            r->*field = v;
            updateCanvas();
            emitEdited();
        });
    };
    spinEdit(m_bgSpin, &Room::bgColor);
    {
        connect(m_spawnXSpin, QOverload<int>::of(&QSpinBox::valueChanged), this, [this](int v) {
            if (m_updating) return;
            if (Room *r = currentRoom()) {
                r->spawnX = v;
                updateCanvas();
                emitEdited();
            }
        });
        connect(m_spawnYSpin, QOverload<int>::of(&QSpinBox::valueChanged), this, [this](int v) {
            if (m_updating) return;
            if (Room *r = currentRoom()) {
                r->spawnY = v;
                updateCanvas();
                emitEdited();
            }
        });
    }
    connect(m_exitList, &QListWidget::currentRowChanged, this, [this](int row) {
        if (m_updating) return;
        m_exitIndex = row;
        m_updating = true;
        const Room *r = currentRoom();
        if (r && row >= 0 && row < r->exits.size()) {
            const RoomExit &e = r->exits.at(row);
            const int idx = m_exitTargetCombo->findData(e.targetRoomId);
            if (idx >= 0) m_exitTargetCombo->setCurrentIndex(idx);
            m_exitXSpin->setValue(int(std::lround(e.x)));
            m_exitYSpin->setValue(int(std::lround(e.y)));
            m_exitWSpin->setValue(int(std::lround(e.w)));
            m_exitHSpin->setValue(int(std::lround(e.h)));
        }
        m_updating = false;
    });
    connect(m_addExitButton, &QPushButton::clicked, this, [this] {
        Room *r = currentRoom();
        if (!r || r->exits.size() >= 16 || m_doc.rooms.size() < 2) return;
        RoomExit e;
        e.targetRoomId = (m_doc.rooms.first().id == r->id) ? m_doc.rooms.at(1).id
                                                           : m_doc.rooms.first().id;
        e.x = 140;
        e.y = 52;
        e.w = 16;
        e.h = 16;
        r->exits.append(e);
        m_exitIndex = r->exits.size() - 1;
        refreshLists();
        loadRoomFields();
        updateCanvas();
        emitEdited();
    });
    connect(m_removeExitButton, &QPushButton::clicked, this, [this] {
        Room *r = currentRoom();
        if (!r || m_exitIndex < 0 || m_exitIndex >= r->exits.size()) return;
        r->exits.removeAt(m_exitIndex);
        m_exitIndex = -1;
        refreshLists();
        loadRoomFields();
        updateCanvas();
        emitEdited();
    });
    auto exitFieldChanged = [this] {
        if (m_updating) return;
        Room *r = currentRoom();
        if (!r || m_exitIndex < 0 || m_exitIndex >= r->exits.size()) return;
        RoomExit &e = r->exits[m_exitIndex];
        if (m_exitTargetCombo->currentData().isValid())
            e.targetRoomId = m_exitTargetCombo->currentData().toInt();
        e.x = m_exitXSpin->value();
        e.y = m_exitYSpin->value();
        e.w = m_exitWSpin->value();
        e.h = m_exitHSpin->value();
        refreshLists();
        loadRoomFields();
        updateCanvas();
        emitEdited();
    };
    connect(m_exitTargetCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            [exitFieldChanged](int) { exitFieldChanged(); });
    for (QSpinBox *s : {m_exitXSpin, m_exitYSpin, m_exitWSpin, m_exitHSpin})
        connect(s, QOverload<int>::of(&QSpinBox::valueChanged), this,
                [exitFieldChanged](int) { exitFieldChanged(); });
}

void RoomsEditor::setDocument(const RoomsDoc &doc) {
    m_doc = doc;
    if (!m_doc.findRoom(m_roomId)) m_roomId = m_doc.rooms.isEmpty() ? 0 : m_doc.rooms.first().id;
    m_exitIndex = -1;
    m_updating = true;
    refreshLists();
    loadRoomFields();
    m_updating = false;
    updateCanvas();
}

void RoomsEditor::setMapIds(const QStringList &ids) {
    m_mapIds = ids;
    m_updating = true;
    const QString current = m_mapCombo->currentText();
    m_mapCombo->clear();
    m_mapCombo->addItem(QStringLiteral("(none)"));
    m_mapCombo->addItems(m_mapIds);
    const int idx = m_mapCombo->findText(current);
    if (idx >= 0) m_mapCombo->setCurrentIndex(idx);
    m_updating = false;
}

void RoomsEditor::setPalette(const QVector<QColor> &palette) {
    m_palette = palette;
    updateCanvas();
}

void RoomsEditor::clear() {
    m_doc = RoomsDoc();
    m_roomId = 0;
    m_exitIndex = -1;
    m_doc.rooms.clear();
    m_updating = true;
    refreshLists();
    loadRoomFields();
    m_updating = false;
    updateCanvas();
}

void RoomsEditor::selectRoom(int id) {
    if (!m_doc.findRoom(id)) return;
    m_roomId = id;
    m_exitIndex = -1;
    m_updating = true;
    refreshLists();
    loadRoomFields();
    m_updating = false;
    updateCanvas();
}

bool RoomsEditor::addRoom(const QString &name, const QString &mapId) {
    Room *r = m_doc.addRoom(name, mapId);
    if (!r) return false;
    m_roomId = r->id;
    m_exitIndex = -1;
    m_updating = true;
    refreshLists();
    loadRoomFields();
    m_updating = false;
    updateCanvas();
    emitEdited();
    return true;
}

bool RoomsEditor::removeRoom(int id) {
    if (!m_doc.removeRoom(id)) return false;
    if (m_roomId == id) m_roomId = m_doc.rooms.isEmpty() ? 0 : m_doc.rooms.first().id;
    m_exitIndex = -1;
    m_updating = true;
    refreshLists();
    loadRoomFields();
    m_updating = false;
    updateCanvas();
    emitEdited();
    return true;
}

void RoomsEditor::refreshLists() {
    const bool had = m_updating;
    m_updating = true;
    m_roomList->clear();
    int currentRow = -1;
    for (int i = 0; i < m_doc.rooms.size(); ++i) {
        const Room &r = m_doc.rooms.at(i);
        m_roomList->addItem(QStringLiteral("%1  -  %2").arg(r.name).arg(r.id));
        if (r.id == m_roomId) currentRow = i;
    }
    if (currentRow >= 0) m_roomList->setCurrentRow(currentRow);

    m_exitTargetCombo->clear();
    for (const Room &r : m_doc.rooms)
        if (r.id != m_roomId) m_exitTargetCombo->addItem(r.name, r.id);
    m_exitList->clear();
    if (const Room *r = m_doc.findRoom(m_roomId)) {
        for (const RoomExit &e : r->exits) {
            QString target = QStringLiteral("room %1").arg(e.targetRoomId);
            if (const Room *t = m_doc.findRoom(e.targetRoomId)) target = t->name;
            m_exitList->addItem(QStringLiteral("-> %1  [%2,%3 %4x%5]")
                                    .arg(target).arg(int(e.x)).arg(int(e.y)).arg(int(e.w)).arg(int(e.h)));
        }
        if (m_exitIndex >= 0 && m_exitIndex < m_exitList->count())
            m_exitList->setCurrentRow(m_exitIndex);
    }
    m_updating = had;
}

void RoomsEditor::loadRoomFields() {
    const bool had = m_updating;
    m_updating = true;
    const Room *r = m_doc.findRoom(m_roomId);
    const bool has = r != nullptr;
    m_nameEdit->setEnabled(has);
    m_mapCombo->setEnabled(has);
    m_bgSpin->setEnabled(has);
    m_spawnXSpin->setEnabled(has);
    m_spawnYSpin->setEnabled(has);
    m_exitList->setEnabled(has);
    m_exitTargetCombo->setEnabled(has);
    for (QWidget *w : {static_cast<QWidget *>(m_exitXSpin), static_cast<QWidget *>(m_exitYSpin),
                       static_cast<QWidget *>(m_exitWSpin), static_cast<QWidget *>(m_exitHSpin)})
        w->setEnabled(has && m_exitIndex >= 0);
    m_addExitButton->setEnabled(has && m_doc.rooms.size() >= 2);
    m_removeExitButton->setEnabled(has && m_exitIndex >= 0);
    m_removeRoomButton->setEnabled(has);
    if (r) {
        m_nameEdit->setText(r->name);
        m_mapCombo->clear();
        m_mapCombo->addItem(QStringLiteral("(none)"));
        m_mapCombo->addItems(m_mapIds);
        int idx = m_mapCombo->findText(r->mapId);
        if (idx < 0) idx = 0;
        m_mapCombo->setCurrentIndex(idx);
        m_bgSpin->setValue(r->bgColor);
        m_spawnXSpin->setValue(int(std::lround(r->spawnX)));
        m_spawnYSpin->setValue(int(std::lround(r->spawnY)));
        if (m_exitIndex >= 0 && m_exitIndex < r->exits.size()) {
            const RoomExit &e = r->exits.at(m_exitIndex);
            const int ti = m_exitTargetCombo->findData(e.targetRoomId);
            if (ti >= 0) m_exitTargetCombo->setCurrentIndex(ti);
            m_exitXSpin->setValue(int(std::lround(e.x)));
            m_exitYSpin->setValue(int(std::lround(e.y)));
            m_exitWSpin->setValue(int(std::lround(e.w)));
            m_exitHSpin->setValue(int(std::lround(e.h)));
        }
    } else {
        m_nameEdit->clear();
        m_mapCombo->clear();
        m_mapCombo->addItem(QStringLiteral("(none)"));
        m_exitList->clear();
    }
    m_updating = had;
}

void RoomsEditor::updateCanvas() { if (m_canvas) m_canvas->update(); }
void RoomsEditor::paintCanvas() {}
Room *RoomsEditor::currentRoom() { return m_doc.findRoom(m_roomId); }
void RoomsEditor::emitEdited() { emit edited(); }

// ------------------------------------------------------------------ UiEditor

UiEditor::UiEditor(QWidget *parent) : QWidget(parent) {
    setObjectName(QStringLiteral("uiEditorPage"));
    setAccessibleName(QStringLiteral("UI tool"));

    auto *root = new QHBoxLayout(this);
    root->setContentsMargins(12, 12, 12, 12);
    root->setSpacing(12);

    auto *left = new QVBoxLayout;
    auto *title = new QLabel(QStringLiteral("UI / HUD"), this);
    title->setProperty("role", "dockTitle");
    left->addWidget(title);
    m_list = new QListWidget(this);
    m_list->setObjectName(QStringLiteral("uiElementList"));
    prepareList(m_list, QStringLiteral("UI elements"));
    left->addWidget(m_list, 1);
    m_typeCombo = new QComboBox(this);
    m_typeCombo->setObjectName(QStringLiteral("uiTypeCombo"));
    m_typeCombo->addItems({QStringLiteral("label"), QStringLiteral("panel"), QStringLiteral("bar")});
    left->addWidget(m_typeCombo);
    auto *buttons = new QHBoxLayout;
    m_addButton = new QPushButton(QStringLiteral("Add"), this);
    m_addButton->setObjectName(QStringLiteral("addUiButton"));
    m_removeButton = new QPushButton(QStringLiteral("Remove"), this);
    m_removeButton->setObjectName(QStringLiteral("removeUiButton"));
    buttons->addWidget(m_addButton);
    buttons->addWidget(m_removeButton);
    left->addLayout(buttons);
    root->addLayout(left);

    auto *form = new QFormLayout;
    m_textEdit = new QLineEdit(this);
    m_textEdit->setObjectName(QStringLiteral("uiTextEdit"));
    m_textEdit->setMaxLength(32);
    auto makeSpin = [this](const QString &name, int lo, int hi) {
        auto *s = new QSpinBox(this);
        s->setObjectName(name);
        s->setRange(lo, hi);
        return s;
    };
    m_xSpin = makeSpin(QStringLiteral("uiXSpin"), 0, 160);
    m_ySpin = makeSpin(QStringLiteral("uiYSpin"), 0, 120);
    m_wSpin = makeSpin(QStringLiteral("uiWSpin"), 1, 160);
    m_hSpin = makeSpin(QStringLiteral("uiHSpin"), 1, 120);
    m_colorSpin = makeSpin(QStringLiteral("uiColorSpin"), 0, 15);
    m_varEdit = new QLineEdit(this);
    m_varEdit->setObjectName(QStringLiteral("uiVarEdit"));
    m_varEdit->setMaxLength(24);
    m_maxSpin = new QDoubleSpinBox(this);
    m_maxSpin->setObjectName(QStringLiteral("uiMaxSpin"));
    m_maxSpin->setRange(0.001, 1000000);
    m_maxSpin->setDecimals(2);
    form->addRow(QStringLiteral("Text"), m_textEdit);
    form->addRow(QStringLiteral("X"), m_xSpin);
    form->addRow(QStringLiteral("Y"), m_ySpin);
    form->addRow(QStringLiteral("Width"), m_wSpin);
    form->addRow(QStringLiteral("Height"), m_hSpin);
    form->addRow(QStringLiteral("Colour 0-15"), m_colorSpin);
    form->addRow(QStringLiteral("Bar variable"), m_varEdit);
    form->addRow(QStringLiteral("Bar max"), m_maxSpin);
    root->addLayout(form);

    m_canvas = new ColourCanvas(this);
    m_canvas->setObjectName(QStringLiteral("uiCanvas"));
    m_canvas->paint = [this](QPainter &p, const QSize &) {
        const double scale = 3.0;
        const QRect screen(QPoint(12, 12), QSize(int(160 * scale), int(120 * scale)));
        p.fillRect(screen, QColor(QStringLiteral("#0E1015")));
        p.setPen(Theme::Muted());
        p.drawRect(screen.adjusted(0, 0, -1, -1));
        auto toScreen = [&](int x, int y) {
            return QPointF(screen.left() + x * scale, screen.top() + y * scale);
        };
        p.setClipRect(screen.adjusted(1, 1, -1, -1));
        for (const UiElement &e : m_doc.elements) {
            const QColor c = paletteColor(m_palette, e.color, Theme::Text());
            if (e.type == QLatin1String("label")) {
                p.setPen(c);
                QFont f = font();
                f.setPointSizeF(7.5);
                p.setFont(f);
                p.drawText(toScreen(e.x, e.y), e.text);
            } else if (e.type == QLatin1String("panel")) {
                p.fillRect(QRectF(toScreen(e.x, e.y), QSizeF(e.w * scale, e.h * scale)), c);
            } else if (e.type == QLatin1String("bar")) {
                const QRectF r(toScreen(e.x, e.y), QSizeF(e.w * scale, e.h * scale));
                p.setPen(c);
                p.setBrush(Qt::NoBrush);
                p.drawRect(r);
                p.fillRect(r.adjusted(2, 2, -2, -2), QColor(c.red(), c.green(), c.blue(), 60));
            }
        }
        p.setClipping(false);
        p.setPen(Theme::Text());
        p.drawText(QRectF(screen.left() + 6, screen.bottom() + 8, screen.width(), 20),
                   Qt::AlignLeft,
                   QStringLiteral("%1 UI element(s)").arg(m_doc.elements.size()));
    };
    root->addWidget(m_canvas, 1);

    connect(m_list, &QListWidget::currentRowChanged, this, [this](int row) {
        if (m_updating || row < 0 || row >= m_doc.elements.size()) return;
        m_elementId = m_doc.elements.at(row).id;
        m_updating = true;
        loadFields();
        m_updating = false;
        updateCanvas();
    });
    connect(m_addButton, &QPushButton::clicked, this,
            [this] { addElement(m_typeCombo->currentText()); });
    connect(m_removeButton, &QPushButton::clicked, this, [this] {
        if (m_elementId != 0) removeElement(m_elementId);
    });
    connect(m_textEdit, &QLineEdit::textEdited, this, [this](const QString &text) {
        if (m_updating) return;
        UiElement *e = currentElement();
        if (!e) return;
        QString clean;
        for (QChar c : text)
            if (c.unicode() >= 32 && c.unicode() <= 126) clean += c;
        e->text = clean.left(32);
        refreshList();
        updateCanvas();
        emitEdited();
    });
    auto spinChanged = [this](QSpinBox *s, int UiElement::*field) {
        connect(s, QOverload<int>::of(&QSpinBox::valueChanged), this, [this, field](int v) {
            if (m_updating) return;
            if (UiElement *e = currentElement()) {
                e->*field = v;
                refreshList();
                updateCanvas();
                emitEdited();
            }
        });
    };
    spinChanged(m_xSpin, &UiElement::x);
    spinChanged(m_ySpin, &UiElement::y);
    spinChanged(m_wSpin, &UiElement::w);
    spinChanged(m_hSpin, &UiElement::h);
    spinChanged(m_colorSpin, &UiElement::color);
    connect(m_varEdit, &QLineEdit::textEdited, this, [this](const QString &text) {
        if (m_updating) return;
        UiElement *e = currentElement();
        if (!e) return;
        const QString clean = text.trimmed().left(24);
        if (!isValidVariableName(clean)) return;
        e->variable = clean;
        refreshList();
        updateCanvas();
        emitEdited();
    });
    connect(m_maxSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this,
            [this](double v) {
                if (m_updating) return;
                if (UiElement *e = currentElement()) {
                    e->maxValue = v <= 0 ? 0.001 : v;
                    refreshList();
                    updateCanvas();
                    emitEdited();
                }
            });
}

void UiEditor::setDocument(const UiDoc &doc) {
    m_doc = doc;
    if (!m_doc.findElement(m_elementId))
        m_elementId = m_doc.elements.isEmpty() ? 0 : m_doc.elements.first().id;
    m_updating = true;
    refreshList();
    loadFields();
    m_updating = false;
    updateCanvas();
}

void UiEditor::setPalette(const QVector<QColor> &palette) {
    m_palette = palette;
    updateCanvas();
}

void UiEditor::clear() {
    m_doc = UiDoc();
    m_elementId = 0;
    m_updating = true;
    refreshList();
    loadFields();
    m_updating = false;
    updateCanvas();
}

void UiEditor::selectElement(int id) {
    if (!m_doc.findElement(id)) return;
    m_elementId = id;
    m_updating = true;
    refreshList();
    loadFields();
    m_updating = false;
    updateCanvas();
}

bool UiEditor::addElement(const QString &type) {
    UiElement *e = m_doc.addElement(type);
    if (!e) return false;
    m_elementId = e->id;
    m_updating = true;
    refreshList();
    loadFields();
    m_updating = false;
    updateCanvas();
    emitEdited();
    return true;
}

bool UiEditor::removeElement(int id) {
    if (!m_doc.removeElement(id)) return false;
    if (m_elementId == id)
        m_elementId = m_doc.elements.isEmpty() ? 0 : m_doc.elements.first().id;
    m_updating = true;
    refreshList();
    loadFields();
    m_updating = false;
    updateCanvas();
    emitEdited();
    return true;
}

void UiEditor::refreshList() {
    m_updating = true;
    m_list->clear();
    int row = -1;
    for (int i = 0; i < m_doc.elements.size(); ++i) {
        const UiElement &e = m_doc.elements.at(i);
        const QString label = e.type == QLatin1String("label")
                                  ? QStringLiteral("label  \"%1\"").arg(e.text)
                                  : e.type == QLatin1String("bar")
                                        ? QStringLiteral("bar  %1 / %2").arg(e.variable).arg(e.maxValue)
                                        : QStringLiteral("panel  %1x%2").arg(e.w).arg(e.h);
        m_list->addItem(QStringLiteral("%1  (%2)").arg(label).arg(e.color));
        if (e.id == m_elementId) row = i;
    }
    if (row >= 0) m_list->setCurrentRow(row);
    m_updating = false;
}

void UiEditor::loadFields() {
    const bool had = m_updating;
    m_updating = true;
    const UiElement *e = m_doc.findElement(m_elementId);
    const bool has = e != nullptr;
    m_removeButton->setEnabled(has);
    for (QWidget *w : {static_cast<QWidget *>(m_textEdit), static_cast<QWidget *>(m_xSpin),
                       static_cast<QWidget *>(m_ySpin), static_cast<QWidget *>(m_wSpin),
                       static_cast<QWidget *>(m_hSpin), static_cast<QWidget *>(m_colorSpin),
                       static_cast<QWidget *>(m_varEdit), static_cast<QWidget *>(m_maxSpin)})
        w->setEnabled(has);
    if (e) {
        m_textEdit->setText(e->text);
        m_xSpin->setValue(e->x);
        m_ySpin->setValue(e->y);
        m_wSpin->setValue(e->w);
        m_hSpin->setValue(e->h);
        m_colorSpin->setValue(e->color);
        m_varEdit->setText(e->variable);
        m_maxSpin->setValue(e->maxValue);
        const bool label = e->type == QLatin1String("label");
        const bool panel = e->type == QLatin1String("panel");
        const bool bar = e->type == QLatin1String("bar");
        m_textEdit->setEnabled(label);
        m_wSpin->setEnabled(panel || bar);
        m_hSpin->setEnabled(panel || bar);
        m_varEdit->setEnabled(bar);
        m_maxSpin->setEnabled(bar);
    } else {
        m_textEdit->clear();
        m_varEdit->clear();
    }
    m_updating = had;
}

void UiEditor::updateCanvas() { if (m_canvas) m_canvas->update(); }
void UiEditor::paintCanvas() {}
UiElement *UiEditor::currentElement() { return m_doc.findElement(m_elementId); }
void UiEditor::emitEdited() { emit edited(); }

// -------------------------------------------------------------- ThreeDEditor

namespace {

struct V3d {
    double x, y, z;
};

void geometryFor(const QString &shape, QVector<V3d> *verts, QVector<QPair<int, int>> *edges) {
    verts->clear();
    edges->clear();
    if (shape == QLatin1String("pyramid")) {
        *verts = {{-0.8, 0.8, -0.8}, {0.8, 0.8, -0.8}, {0.8, 0.8, 0.8},
                  {-0.8, 0.8, 0.8},  {0, -0.9, 0}};
        *edges = {{0, 1}, {1, 2}, {2, 3}, {3, 0}, {0, 4}, {1, 4}, {2, 4}, {3, 4}};
    } else if (shape == QLatin1String("octa")) {
        *verts = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
        *edges = {{0, 2}, {0, 3}, {0, 4}, {0, 5}, {1, 2}, {1, 3},
                  {1, 4}, {1, 5}, {2, 4}, {2, 5}, {3, 4}, {3, 5}};
    } else {
        *verts = {{-1, -1, -1}, {1, -1, -1}, {1, 1, -1}, {-1, 1, -1},
                  {-1, -1, 1},  {1, -1, 1},  {1, 1, 1},  {-1, 1, 1}};
        *edges = {{0, 1}, {1, 2}, {2, 3}, {3, 0}, {4, 5}, {5, 6},
                  {6, 7}, {7, 4}, {0, 4}, {1, 5}, {2, 6}, {3, 7}};
    }
}

V3d tiltVertex(const V3d &v) {
    const double ax = 0.35, ay = 0.44;
    const double cx = std::cos(ax), sx = std::sin(ax);
    const double cy = std::cos(ay), sy = std::sin(ay);
    const double y1 = v.y * cx - v.z * sx;
    const double z1 = v.y * sx + v.z * cx;
    return {v.x * cy + z1 * sy, y1, z1 * cy - v.x * sy};
}

} // namespace

ThreeDEditor::ThreeDEditor(QWidget *parent) : QWidget(parent) {
    setObjectName(QStringLiteral("threeDEditorPage"));
    setAccessibleName(QStringLiteral("3D tool"));

    auto *root = new QHBoxLayout(this);
    root->setContentsMargins(12, 12, 12, 12);
    root->setSpacing(12);

    auto *left = new QVBoxLayout;
    auto *title = new QLabel(QStringLiteral("3D WIREFRAME"), this);
    title->setProperty("role", "dockTitle");
    left->addWidget(title);
    m_list = new QListWidget(this);
    m_list->setObjectName(QStringLiteral("meshList"));
    prepareList(m_list, QStringLiteral("3D meshes"));
    left->addWidget(m_list, 1);
    m_shapeCombo = new QComboBox(this);
    m_shapeCombo->setObjectName(QStringLiteral("meshShapeCombo"));
    m_shapeCombo->addItems({QStringLiteral("cube"), QStringLiteral("pyramid"),
                            QStringLiteral("octa")});
    left->addWidget(m_shapeCombo);
    auto *buttons = new QHBoxLayout;
    m_addButton = new QPushButton(QStringLiteral("Add"), this);
    m_addButton->setObjectName(QStringLiteral("addMeshButton"));
    m_removeButton = new QPushButton(QStringLiteral("Remove"), this);
    m_removeButton->setObjectName(QStringLiteral("removeMeshButton"));
    buttons->addWidget(m_addButton);
    buttons->addWidget(m_removeButton);
    left->addLayout(buttons);
    root->addLayout(left);

    auto *form = new QFormLayout;
    auto makeDSpin = [this](const QString &name, double lo, double hi) {
        auto *s = new QDoubleSpinBox(this);
        s->setObjectName(name);
        s->setRange(lo, hi);
        s->setDecimals(1);
        return s;
    };
    m_xSpin = makeDSpin(QStringLiteral("meshXSpin"), -60, 60);
    m_ySpin = makeDSpin(QStringLiteral("meshYSpin"), -60, 60);
    m_zSpin = makeDSpin(QStringLiteral("meshZSpin"), -30, 30);
    m_sizeSpin = makeDSpin(QStringLiteral("meshSizeSpin"), 4, 36);
    m_sizeSpin->setValue(18);
    m_colorSpin = new QSpinBox(this);
    m_colorSpin->setObjectName(QStringLiteral("meshColorSpin"));
    m_colorSpin->setRange(0, 15);
    m_colorSpin->setValue(7);
    m_spinCheck = new QCheckBox(QStringLiteral("Spin in update()"), this);
    m_spinCheck->setObjectName(QStringLiteral("meshSpinCheck"));
    m_spinCheck->setChecked(true);
    m_distanceSpin = new QSpinBox(this);
    m_distanceSpin->setObjectName(QStringLiteral("worldDistanceSpin"));
    m_distanceSpin->setRange(80, 400);
    m_distanceSpin->setValue(160);
    form->addRow(QStringLiteral("X"), m_xSpin);
    form->addRow(QStringLiteral("Y"), m_ySpin);
    form->addRow(QStringLiteral("Z"), m_zSpin);
    form->addRow(QStringLiteral("Size"), m_sizeSpin);
    form->addRow(QStringLiteral("Colour 0-15"), m_colorSpin);
    form->addRow(QStringLiteral("Camera distance"), m_distanceSpin);
    form->addRow(m_spinCheck);
    root->addLayout(form);

    m_canvas = new ColourCanvas(this);
    m_canvas->setObjectName(QStringLiteral("threeDCanvas"));
    m_canvas->paint = [this](QPainter &p, const QSize &) {
        const double scale = 3.0;
        const QRect screen(QPoint(12, 12), QSize(int(160 * scale), int(120 * scale)));
        p.fillRect(screen, QColor(QStringLiteral("#0E1015")));
        p.setPen(Theme::Muted());
        p.drawRect(screen.adjusted(0, 0, -1, -1));
        auto toScreen = [&](double x, double y) {
            return QPointF(screen.left() + x * scale, screen.top() + y * scale);
        };
        p.setClipRect(screen.adjusted(1, 1, -1, -1));
        for (const Mesh3D &m : m_world.meshes) {
            QVector<V3d> verts;
            QVector<QPair<int, int>> edges;
            geometryFor(m.shape, &verts, &edges);
            QVector<QPointF> projected;
            for (const V3d &v : verts) {
                const V3d t = tiltVertex(v);
                const double vx = t.x * m.size;
                const double vy = t.y * m.size;
                const double vz = t.z * m.size;
                const double factor = m_world.distance / (m_world.distance + m.z + vz);
                projected.append(toScreen(80 + (m.x + vx) * factor, 60 + (m.y + vy) * factor));
            }
            const QColor c = paletteColor(m_palette, m.color, Theme::Lime());
            p.setPen(QPen(c, 1.5));
            for (const QPair<int, int> &e : edges) {
                if (e.first < projected.size() && e.second < projected.size())
                    p.drawLine(projected.at(e.first), projected.at(e.second));
            }
        }
        p.setClipping(false);
        p.setPen(Theme::Text());
        p.drawText(QRectF(screen.left() + 6, screen.bottom() + 8, screen.width(), 20),
                   Qt::AlignLeft,
                   QStringLiteral("%1 mesh(es)  |  camera %2  |  %3")
                       .arg(m_world.meshes.size())
                       .arg(int(m_world.distance))
                       .arg(m_world.spin ? QStringLiteral("spin on") : QStringLiteral("spin off")));
    };
    root->addWidget(m_canvas, 1);

    connect(m_list, &QListWidget::currentRowChanged, this, [this](int row) {
        if (m_updating || row < 0 || row >= m_world.meshes.size()) return;
        m_meshId = m_world.meshes.at(row).id;
        m_updating = true;
        loadFields();
        m_updating = false;
        updateCanvas();
    });
    connect(m_addButton, &QPushButton::clicked, this,
            [this] { addMesh(m_shapeCombo->currentText()); });
    connect(m_removeButton, &QPushButton::clicked, this, [this] {
        if (m_meshId != 0) removeMesh(m_meshId);
    });
    auto dSpin = [this](QDoubleSpinBox *s, double Mesh3D::*field) {
        connect(s, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this,
                [this, field](double v) {
                    if (m_updating) return;
                    if (Mesh3D *m = currentMesh()) {
                        m->*field = v;
                        refreshList();
                        updateCanvas();
                        emitEdited();
                    }
                });
    };
    dSpin(m_xSpin, &Mesh3D::x);
    dSpin(m_ySpin, &Mesh3D::y);
    dSpin(m_zSpin, &Mesh3D::z);
    dSpin(m_sizeSpin, &Mesh3D::size);
    connect(m_colorSpin, QOverload<int>::of(&QSpinBox::valueChanged), this, [this](int v) {
        if (m_updating) return;
        if (Mesh3D *m = currentMesh()) {
            m->color = v;
            refreshList();
            updateCanvas();
            emitEdited();
        }
    });
    connect(m_spinCheck, &QCheckBox::toggled, this, [this](bool on) {
        if (m_updating) return;
        if (m_world.spin == on) return;
        m_world.spin = on;
        updateCanvas();
        emitEdited();
    });
    connect(m_distanceSpin, QOverload<int>::of(&QSpinBox::valueChanged), this, [this](int v) {
        if (m_updating) return;
        if (int(m_world.distance) == v) return;
        m_world.distance = v;
        updateCanvas();
        emitEdited();
    });
}

void ThreeDEditor::setDocument(const World3D &world) {
    m_world = world;
    if (!m_world.findMesh(m_meshId))
        m_meshId = m_world.meshes.isEmpty() ? 0 : m_world.meshes.first().id;
    m_updating = true;
    refreshList();
    loadFields();
    m_updating = false;
    updateCanvas();
}

void ThreeDEditor::setPalette(const QVector<QColor> &palette) {
    m_palette = palette;
    updateCanvas();
}

void ThreeDEditor::clear() {
    m_world = World3D();
    m_meshId = 0;
    m_updating = true;
    m_spinCheck->setChecked(m_world.spin);
    m_distanceSpin->setValue(int(m_world.distance));
    refreshList();
    loadFields();
    m_updating = false;
    updateCanvas();
}

void ThreeDEditor::selectMesh(int id) {
    if (!m_world.findMesh(id)) return;
    m_meshId = id;
    m_updating = true;
    refreshList();
    loadFields();
    m_updating = false;
    updateCanvas();
}

bool ThreeDEditor::addMesh(const QString &shape) {
    Mesh3D *m = m_world.addMesh(shape);
    if (!m) return false;
    m_meshId = m->id;
    m_updating = true;
    refreshList();
    loadFields();
    m_updating = false;
    updateCanvas();
    emitEdited();
    return true;
}

bool ThreeDEditor::removeMesh(int id) {
    if (!m_world.removeMesh(id)) return false;
    if (m_meshId == id) m_meshId = m_world.meshes.isEmpty() ? 0 : m_world.meshes.first().id;
    m_updating = true;
    refreshList();
    loadFields();
    m_updating = false;
    updateCanvas();
    emitEdited();
    return true;
}

void ThreeDEditor::refreshList() {
    m_updating = true;
    m_list->clear();
    int row = -1;
    for (int i = 0; i < m_world.meshes.size(); ++i) {
        const Mesh3D &m = m_world.meshes.at(i);
        m_list->addItem(QStringLiteral("%1  (%2)").arg(m.name, m.shape));
        if (m.id == m_meshId) row = i;
    }
    if (row >= 0) m_list->setCurrentRow(row);
    m_updating = false;
}

void ThreeDEditor::loadFields() {
    const bool had = m_updating;
    m_updating = true;
    m_spinCheck->setChecked(m_world.spin);
    m_distanceSpin->setValue(int(std::lround(m_world.distance)));
    const Mesh3D *m = m_world.findMesh(m_meshId);
    const bool has = m != nullptr;
    m_removeButton->setEnabled(has);
    for (QWidget *w : {static_cast<QWidget *>(m_xSpin), static_cast<QWidget *>(m_ySpin),
                       static_cast<QWidget *>(m_zSpin), static_cast<QWidget *>(m_sizeSpin),
                       static_cast<QWidget *>(m_colorSpin)})
        w->setEnabled(has);
    if (m) {
        m_xSpin->setValue(m->x);
        m_ySpin->setValue(m->y);
        m_zSpin->setValue(m->z);
        m_sizeSpin->setValue(m->size);
        m_colorSpin->setValue(m->color);
    }
    m_updating = had;
}

void ThreeDEditor::updateCanvas() { if (m_canvas) m_canvas->update(); }
void ThreeDEditor::paintCanvas() {}
Mesh3D *ThreeDEditor::currentMesh() { return m_world.findMesh(m_meshId); }
void ThreeDEditor::emitEdited() { emit edited(); }

} // namespace bravoge
