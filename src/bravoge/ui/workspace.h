#pragma once

#include <QMap>
#include <QProcess>
#include <QVector>
#include <QWidget>

#include "bravoge/project/easyscript_lint.h"
#include "bravoge/project/extras.h"
#include "bravoge/project/project.h"
#include "bravoge/project/recovery.h"
#include "bravoge/project/scene.h"

class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QPushButton;
class QStackedWidget;
class QTimer;
class QToolButton;

namespace bravoge {

class AudioPanel;
class CodeEditor;
class RoomsEditor;
class UiEditor;
class ThreeDEditor;
class InspectorPanel;
class LogPanel;
class MapEditor;
class ProjectPanel;
class SceneView;
class SpriteEditor;

/// The project workspace, laid out like a game editor: a toolbar on top
/// (Save, Play, Stop, Export), an icon tool rail on the far left, the
/// PROJECT / ASSETS dock (objects, script shelf, asset shortcuts), the centre
/// stage (Scene view, Code, Sprites, Map, Audio), the INSPECTOR dock on the
/// right and the Problems / Log dock with a PICO-8-style console prompt at
/// the bottom.
///
/// Two ways to write a game:
///   * Plain script mode (no objects.json): src/main.es is hand-written in
///     the Code tool, exactly as in 0.2.0.
///   * Scene mode (objects.json exists, even with zero objects): objects are
///     placed on the 160x120 screen (shown at exactly 4x = 640x480, the R36S
///     screen), scripts are dragged onto them, and BravoGE GENERATES
///     src/main.es from the scene (generateMainScript). Custom scripts live
///     in scripts/<id>.es and are edited in the Code tool.
///
/// Preview always runs the real Bravo runtime (bravo.exe), never an
/// interpreter inside BravoGE. The Rooms, UI and 3D tools are real editors:
/// they save rooms.json, ui.json and world3d.json, and the generated
/// src/main.es draws the rooms, HUD and wireframe 3D scene with EasyScript.
///
/// Unsaved work (script, scene, custom scripts, sprites, palette, the current
/// map) is kept in memory and mirrored into .bravoge/recovery.json by
/// autosave, never into the real project files, until the user saves.
class Workspace : public QWidget {
    Q_OBJECT

public:
    enum class Tool { Scene, Code, Sprites, Map, Audio, Rooms, Ui, ThreeD };

    explicit Workspace(QWidget *parent = nullptr);
    ~Workspace() override;

    void setProject(const Project &project);
    void clearProject();

    bool isDirty() const { return m_dirty; }
    void markSaved();

    /// Loads src/main.es (plain mode) or the generated script (scene mode)
    /// into the editor. Returns false and reports in the log when the file
    /// cannot be read in plain mode.
    bool loadScript();

    /// What the save path writes to src/main.es: the editor text in plain
    /// mode, the generated EasyScript in scene mode.
    QString scriptText() const;

    void goToLine(int line);
    void focusEditor();

    LogPanel *logPanel() const { return m_log; }

    // ------------------------------------------------------ Stages 4-6 tools
    SpriteEditor *spriteEditor() const { return m_spriteEditor; }
    MapEditor *mapEditor() const { return m_mapEditor; }
    AudioPanel *audioPanel() const { return m_audioPanel; }

    // --------------------------------------------------------- scene (0.2.1)
    SceneView *sceneView() const { return m_sceneView; }
    ProjectPanel *projectPanel() const { return m_projectPanel; }
    InspectorPanel *inspectorPanel() const { return m_inspectorPanel; }

    bool isSceneMode() const { return m_sceneMode; }
    const Scene &scene() const { return m_scene; }
    const QVector<CustomScript> &customScripts() const { return m_customScripts; }
    int selectedObject() const { return m_selectedObjectId; }

    /// Creates a custom script scripts/<id>.es (not yet on disk) and opens it
    /// in the Code tool. Returns false and fills `error` when the id is not
    /// valid, is a preset id, or already exists.
    bool addCustomScript(const QString &id, const QString &text, QString *error = nullptr);
    /// Opens an existing custom script in the Code tool. False if unknown.
    bool openCustomScript(const QString &id);
    /// Selects an object in all three panes (0 = none).
    void selectObject(int id);

    /// Runs one console line ("run", "stop", "save", "help", ...) and returns
    /// the reply that was logged. Nothing here is simulated: each command
    /// either does the real action or says it does not know the command.
    QString runConsoleCommand(const QString &line);

    // ------------------------------------------------- rooms / UI / 3D (0.3.0)
    RoomsEditor *roomsEditor() const { return m_roomsEditor; }
    UiEditor *uiEditor() const { return m_uiEditor; }
    ThreeDEditor *threeDEditor() const { return m_threeDEditor; }
    const Extras &extras() const { return m_extras; }

    /// Find / Replace in the active code editor. Returns true when a match was
    /// selected, and the number of replacements for replaceAllInEditor.
    void showFindReplace(bool replace);
    bool findInEditor(const QString &needle, bool backwards = false, bool matchCase = false);
    int replaceAllInEditor(const QString &needle, const QString &replacement,
                           bool matchCase = false);

    /// Writes every line of the Log to a UTF-8 text file.
    QString logText() const;
    bool saveLogToFile(const QString &path, QString *error = nullptr);

    /// Runtime chosen in Settings (empty = automatic search).
    void setRuntimeOverride(const QString &path) { m_runtimeOverride = path.trimmed(); }
    QString runtimeOverride() const { return m_runtimeOverride; }

    /// External-change detection: checks the project files against the
    /// fingerprint remembered after the last open/save. Returns a list of
    /// "changed: <file>" / "added: <file>" / "removed: <file>" rows and updates
    /// the stored fingerprint; empty when nothing changed.
    void rememberFingerprint();
    QStringList checkExternalChanges();

    void selectTool(Tool tool);
    Tool currentTool() const { return m_tool; }

    /// Saves unsaved sprite, map, scene and script work (src/main.es and the
    /// manifest are saved by the main window). Returns false and fills `error`
    /// on the first failure.
    bool saveAssets(QString *error);

    /// Shows the outcome of an export in the top bar.
    void setExportStatus(const QString &text, const QString &toolTip = QString(), bool error = false,
                         bool exported = false);

    /// Writes the autosave recovery copy right now. Returns false when there
    /// is nothing unsaved or the copy could not be written.
    bool autosaveNow();

    /// Replaces the in-memory script, sprites, palette, dirty maps, scene and
    /// custom scripts with the recovery copy. The project's files on disk stay
    /// untouched until Save.
    void applyRecoveryState(const RecoveryState &state);

    /// Starts the preview in the real Bravo runtime, running the saved
    /// src/main.es from the project folder. The main window saves first.
    /// Returns false and explains in the Log when no runtime could be found or
    /// started. Does nothing while a preview is already running.
    bool startPreview();

    /// Asks the running preview to close; if it does not exit within a second
    /// it is killed.
    void stopPreview();

    /// Stops the preview immediately without logging (destructor, close, switch).
    void shutdownPreview();

    bool isPreviewRunning() const;
    QString previewStatusText() const;

signals:
    void saveRequested();
    void runRequested();
    void stopRequested();
    void exportRequested();
    void dirtyChanged(bool dirty);
    /// Emitted whenever the preview process starts, stops or changes state, so
    /// the main window can enable or disable its Run and Stop actions.
    void previewStateChanged();

private:
    enum class PreviewPhase {
        Idle,              // no preview attempted for this project yet
        Starting,          // process launched, waiting for it to start
        Running,           // Bravo runtime is open
        Stopping,          // Stop pressed, waiting for the process to end
        Stopped,           // last preview ended normally
        StoppedWithErrors, // last preview ended with an error or crashed
        Unavailable,       // runtime missing or could not be started
    };

    void buildUi();

    // Header, buttons and dirty state
    void updateHeader();
    void updateSaveButton();
    void updateRunButtons();
    void updateToolButtons();
    void refreshDirty();

    // Scene and script editing
    void ingestRecoveryAssets(const RecoveryState &state, QStringList *restored);
    void enterSceneMode(const QString &reason);
    void syncSceneSprites();
    void refreshSceneUi(bool rebuildInspector = true);
    void refreshEditorContext();
    void syncEditorToContext();
    QString currentSourceForLint() const;
    CustomScript *findCustomScript(const QString &id);
    SceneObject *selectedObjectPtr();
    void onObjectSelected(int id);
    void onAddObject(double x, double y, const QString &scriptId);
    void onRemoveObject(int id);
    void onObjectMoved(int id, double x, double y);
    void onObjectNameEdited(int id, const QString &name);
    void onObjectSpriteEdited(int id, const QString &sprite);
    void onObjectPositionEdited(int id, double x, double y);
    void onObjectDrawSpriteEdited(int id, bool draw);
    void onAttachScript(int objectId, const QString &scriptId);
    void onDetachScript(int objectId, const QString &scriptId);
    void onDeleteScript(const QString &id);
    void onScriptActivated(const QString &scriptId);
    void onNewScriptRequested();
    void sceneEdited();

    // Preview and checks
    void updatePreviewStatus();
    void refreshProblems();
    void runLint();
    void resetPreviewState();

    void onPreviewStarted();
    void onPreviewFinished(int exitCode, QProcess::ExitStatus status);
    void onPreviewError(QProcess::ProcessError error);
    void onPreviewStderr();
    void onPreviewStdout();
    void consumeStderr();
    void consumeStdout();
    void handleStderrLine(const QString &line);
    void handleStdoutLine(const QString &line);

    Project m_project;
    bool m_dirty = false;          // script OR scene OR sprites OR palette OR the current map
    bool m_scriptDirty = false;    // editor text (main in plain mode, or a custom/preset view)
    bool m_sceneDirty = false;     // scene objects or custom scripts structure/text
    bool m_extrasDirty = false;    // rooms.json / ui.json / world3d.json
    bool m_loading = false;        // setPlainText while loading a project / recovery
    bool m_settingProject = false; // opening/clearing: never touch the recovery copy
    bool m_exportedOnce = false;
    Tool m_tool = Tool::Code;

    // Scene mode state
    bool m_sceneMode = false; // objects.json exists (even with zero objects)
    Scene m_scene;
    QVector<CustomScript> m_customScripts;
    Extras m_extras;
    QMap<QString, QString> m_fingerprint;
    QString m_runtimeOverride;
    int m_selectedObjectId = 0;
    QString m_editingCustom; // custom script open in the editor ("" = not editing one)
    QString m_editingPreset; // preset shown read-only in the editor ("" = none)
    QString m_lastLogReply;  // the reply of runConsoleCommand for the console

    QLabel *m_projectName = nullptr;
    QLabel *m_projectPath = nullptr;
    QLabel *m_fileLabel = nullptr;
    QLabel *m_cursorLabel = nullptr;
    QLabel *m_lintSummary = nullptr;
    QLabel *m_previewStatus = nullptr;
    QLabel *m_exportStatus = nullptr;
    QStackedWidget *m_toolStack = nullptr;
    CodeEditor *m_editor = nullptr;
    LogPanel *m_log = nullptr;
    SpriteEditor *m_spriteEditor = nullptr;
    MapEditor *m_mapEditor = nullptr;
    AudioPanel *m_audioPanel = nullptr;
    RoomsEditor *m_roomsEditor = nullptr;
    UiEditor *m_uiEditor = nullptr;
    ThreeDEditor *m_threeDEditor = nullptr;
    SceneView *m_sceneView = nullptr;
    ProjectPanel *m_projectPanel = nullptr;
    InspectorPanel *m_inspectorPanel = nullptr;
    QLineEdit *m_consoleInput = nullptr;
    QPushButton *m_saveButton = nullptr;
    QPushButton *m_runButton = nullptr;
    QPushButton *m_stopButton = nullptr;
    QPushButton *m_exportButton = nullptr;
    QPushButton *m_showMainButton = nullptr;
    QToolButton *m_sceneTool = nullptr;
    QToolButton *m_codeTool = nullptr;
    QToolButton *m_spriteTool = nullptr;
    QToolButton *m_mapTool = nullptr;
    QToolButton *m_audioTool = nullptr;
    QToolButton *m_roomsTool = nullptr;
    QToolButton *m_uiTool = nullptr;
    QToolButton *m_threeDTool = nullptr;
    QTimer *m_autosaveTimer = nullptr;

    // Live checks and runtime output are kept apart: editing clears the
    // runtime's findings because they describe an older version of the script.
    QVector<Diagnostic> m_lintDiagnostics;
    QVector<Diagnostic> m_runtimeDiagnostics;

    QProcess *m_preview = nullptr;
    PreviewPhase m_phase = PreviewPhase::Idle;
    bool m_previewStale = false;   // script changed since the last preview
    bool m_stopRequested = false;  // Stop was pressed for the running process
    bool m_runtimeErrorSeen = false;
    bool m_previewReset = false;   // ignore process signals while resetting
    QString m_previewRuntime;
    QString m_previewSearched;
    QString m_previewDetail;       // tooltip detail for the Unavailable state
    QByteArray m_stderrBuffer;
    QByteArray m_stdoutBuffer;
};

} // namespace bravoge
