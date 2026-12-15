#pragma once

#include <QWidget>

#include "bravoge/project/assets.h"
#include "bravoge/project/project.h"
#include "bravoge/project/scene.h"

class QLabel;
class QListWidget;
class QPushButton;

namespace bravoge {

/// The left dock, Unity's "Project" next to a pixel tool's icon rail:
///   * OBJECTS   - every object in the scene with its sprite thumbnail; accepts
///                 a dropped script (attaches it to that object),
///   * SCRIPTS   - the built-in presets (Player, Enemy, Coin, Platform, Bouncer)
///                 and the project's custom scripts (scripts/<id>.es); drag one
///                 onto an object, double-click to open it in the Code tool,
///   * ASSETS    - shortcuts to the Sprites, Map and Audio tool pages.
class ProjectPanel : public QWidget {
    Q_OBJECT

public:
    explicit ProjectPanel(QWidget *parent = nullptr);

    void setProjectOpen(bool open);
    void setSprites(const SpriteDocument &doc, const Palette &palette);
    void clearSprites();
    void setScene(const Scene &scene, int selectedId);
    void setScripts(const QVector<CustomScript> &customs);
    void setSceneMode(bool on);
    void setSelectedObject(int id);
    void setActiveScript(const QString &id);

    QListWidget *objectList() const { return m_objects; }
    QListWidget *scriptList() const { return m_scripts; }

signals:
    void objectSelected(int id);
    void addObjectRequested();
    void removeObjectRequested(int id);
    void scriptDroppedOnObject(int objectId, const QString &scriptId);
    /// A shelf entry was double-clicked (open a custom script or preview a preset).
    void scriptActivated(const QString &scriptId);
    void newScriptRequested();
    void deleteScriptRequested(const QString &scriptId);
    /// "sprites", "map" or "audio".
    void assetRequested(const QString &kind);

private:
    void buildUi();
    void rebuildObjects();
    void rebuildScripts();
    void updateModeNote();
    void updateButtons();
    QIcon objectThumb(const SceneObject &object) const;
    int selectedObjectId() const;
    QString selectedScriptId(bool *isCustom = nullptr) const;

    bool m_projectOpen = false;
    bool m_sceneMode = false;
    Scene m_scene;
    QVector<CustomScript> m_customScripts;
    SpriteDocument m_sprites;
    Palette m_palette;
    bool m_hasSprites = false;
    int m_selectedId = 0;
    QString m_activeScriptId;
    bool m_rebuilding = false;

    QLabel *m_modeNote = nullptr;
    QLabel *m_objectsTitle = nullptr;
    QListWidget *m_objects = nullptr;
    QPushButton *m_addObject = nullptr;
    QPushButton *m_removeObject = nullptr;
    QListWidget *m_scripts = nullptr;
    QPushButton *m_newScript = nullptr;
    QPushButton *m_deleteScript = nullptr;
    QPushButton *m_assetSprites = nullptr;
    QPushButton *m_assetMap = nullptr;
    QPushButton *m_assetAudio = nullptr;
};

} // namespace bravoge
