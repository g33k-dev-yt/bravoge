#pragma once

#include <QStringList>
#include <QWidget>

#include "bravoge/project/assets.h"
#include "bravoge/project/scene.h"

class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QMenu;
class QPushButton;

namespace bravoge {

/// The right dock (Unity's Inspector): properties of the selected object
/// (name, sprite, position, whether the sprite is drawn) and the scripts
/// attached to it. Scripts can be dropped straight onto the attached-scripts
/// list, added from the "Add script / preset" menu or removed again.
class InspectorPanel : public QWidget {
    Q_OBJECT

public:
    explicit InspectorPanel(QWidget *parent = nullptr);

    void setProjectOpen(bool open);
    void setSceneMode(bool on);
    void setSprites(const QStringList &spriteNames);
    void setScripts(const QVector<CustomScript> &customScripts);
    /// Shows `object` (copied field by field), or the "nothing selected" hint
    /// when `object` is null. An object that no longer exists must be passed as
    /// null.
    void showObject(const SceneObject *object);

signals:
    void nameEdited(int id, const QString &name);
    void spriteEdited(int id, const QString &sprite);
    void positionEdited(int id, double x, double y);
    void drawSpriteEdited(int id, bool draw);
    void attachScriptRequested(int id, const QString &scriptId);
    void detachScriptRequested(int id, const QString &scriptId);

private:
    void buildUi();
    void rebuildSpriteCombo();
    void rebuildScriptList();
    void rebuildAttachMenu();
    void updateModeNote();
    void updateButtons();
    void setNameError(const QString &text);

    bool m_projectOpen = false;
    bool m_sceneMode = false;
    bool m_updating = false;
    int m_objectId = 0;
    QString m_shownSprite;
    QStringList m_spriteNames;
    QVector<CustomScript> m_customScripts;
    QStringList m_attached;

    QLabel *m_emptyNote = nullptr;
    QWidget *m_editorBox = nullptr;
    QLabel *m_objectTitle = nullptr;
    QLineEdit *m_nameEdit = nullptr;
    QLabel *m_nameError = nullptr;
    QComboBox *m_spriteCombo = nullptr;
    QDoubleSpinBox *m_xSpin = nullptr;
    QDoubleSpinBox *m_ySpin = nullptr;
    QCheckBox *m_drawCheck = nullptr;
    QListWidget *m_scriptList = nullptr;
    QLabel *m_noScripts = nullptr;
    QPushButton *m_attachButton = nullptr;
    QMenu *m_attachMenu = nullptr;
    QPushButton *m_detachButton = nullptr;
    QLabel *m_note = nullptr;
};

} // namespace bravoge
