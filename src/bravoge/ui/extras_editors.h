#pragma once

#include <QColor>
#include <QVector>
#include <QWidget>

#include "bravoge/project/extras.h"

class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QPushButton;
class QSpinBox;

namespace bravoge {

class ColourCanvas;

/// Rooms tool: a list of rooms with a background colour, tile map, spawn
/// point and exits to other rooms. The canvas paints the room at 3x; the
/// document is saved to rooms.json and the generated src/main.es switches
/// rooms when the player object enters an exit.
class RoomsEditor : public QWidget {
    Q_OBJECT

public:
    explicit RoomsEditor(QWidget *parent = nullptr);

    void setDocument(const RoomsDoc &doc);
    const RoomsDoc &document() const { return m_doc; }
    void setMapIds(const QStringList &ids);
    void setPalette(const QVector<QColor> &palette);
    void clear();

    int selectedRoomId() const { return m_roomId; }
    void selectRoom(int id);
    bool addRoom(const QString &name = QString(), const QString &mapId = QString());
    bool removeRoom(int id);

signals:
    void edited();

private:
    void refreshLists();
    void loadRoomFields();
    void updateCanvas();
    void paintCanvas();
    Room *currentRoom();
    void emitEdited();

    RoomsDoc m_doc;
    int m_roomId = 0;
    int m_exitIndex = -1;
    bool m_updating = false;
    QStringList m_mapIds;
    QVector<QColor> m_palette;

    QListWidget *m_roomList = nullptr;
    QLineEdit *m_nameEdit = nullptr;
    QComboBox *m_mapCombo = nullptr;
    QSpinBox *m_bgSpin = nullptr;
    QSpinBox *m_spawnXSpin = nullptr;
    QSpinBox *m_spawnYSpin = nullptr;
    QListWidget *m_exitList = nullptr;
    QComboBox *m_exitTargetCombo = nullptr;
    QSpinBox *m_exitXSpin = nullptr;
    QSpinBox *m_exitYSpin = nullptr;
    QSpinBox *m_exitWSpin = nullptr;
    QSpinBox *m_exitHSpin = nullptr;
    QPushButton *m_addRoomButton = nullptr;
    QPushButton *m_removeRoomButton = nullptr;
    QPushButton *m_addExitButton = nullptr;
    QPushButton *m_removeExitButton = nullptr;
    ColourCanvas *m_canvas = nullptr;
};

/// UI tool: HUD labels, panels and bars placed on the 160x120 screen. Saved
/// to ui.json; the generated draw() emits text(), rect() and outline() calls.
class UiEditor : public QWidget {
    Q_OBJECT

public:
    explicit UiEditor(QWidget *parent = nullptr);

    void setDocument(const UiDoc &doc);
    const UiDoc &document() const { return m_doc; }
    void setPalette(const QVector<QColor> &palette);
    void clear();

    int selectedElementId() const { return m_elementId; }
    void selectElement(int id);
    bool addElement(const QString &type);
    bool removeElement(int id);

signals:
    void edited();

private:
    void refreshList();
    void loadFields();
    void updateCanvas();
    void paintCanvas();
    UiElement *currentElement();
    void emitEdited();

    UiDoc m_doc;
    int m_elementId = 0;
    bool m_updating = false;
    QVector<QColor> m_palette;

    QListWidget *m_list = nullptr;
    QComboBox *m_typeCombo = nullptr;
    QPushButton *m_addButton = nullptr;
    QPushButton *m_removeButton = nullptr;
    QLineEdit *m_textEdit = nullptr;
    QSpinBox *m_xSpin = nullptr;
    QSpinBox *m_ySpin = nullptr;
    QSpinBox *m_wSpin = nullptr;
    QSpinBox *m_hSpin = nullptr;
    QSpinBox *m_colorSpin = nullptr;
    QLineEdit *m_varEdit = nullptr;
    QDoubleSpinBox *m_maxSpin = nullptr;
    ColourCanvas *m_canvas = nullptr;
};

/// 3D tool: wireframe meshes (cube, pyramid, octahedron) rendered by
/// generated EasyScript with line(). Saved to world3d.json. The canvas shows
/// the same projection the generated program performs.
class ThreeDEditor : public QWidget {
    Q_OBJECT

public:
    explicit ThreeDEditor(QWidget *parent = nullptr);

    void setDocument(const World3D &world);
    const World3D &document() const { return m_world; }
    void setPalette(const QVector<QColor> &palette);
    void clear();

    int selectedMeshId() const { return m_meshId; }
    void selectMesh(int id);
    bool addMesh(const QString &shape);
    bool removeMesh(int id);

signals:
    void edited();

private:
    void refreshList();
    void loadFields();
    void updateCanvas();
    void paintCanvas();
    Mesh3D *currentMesh();
    void emitEdited();

    World3D m_world;
    int m_meshId = 0;
    bool m_updating = false;
    QVector<QColor> m_palette;

    QListWidget *m_list = nullptr;
    QComboBox *m_shapeCombo = nullptr;
    QPushButton *m_addButton = nullptr;
    QPushButton *m_removeButton = nullptr;
    QDoubleSpinBox *m_xSpin = nullptr;
    QDoubleSpinBox *m_ySpin = nullptr;
    QDoubleSpinBox *m_zSpin = nullptr;
    QDoubleSpinBox *m_sizeSpin = nullptr;
    QSpinBox *m_colorSpin = nullptr;
    QCheckBox *m_spinCheck = nullptr;
    QSpinBox *m_distanceSpin = nullptr;
    ColourCanvas *m_canvas = nullptr;
};

} // namespace bravoge
