#pragma once

#include <QProcess>
#include <QVector>
#include <QWidget>

#include "bravoge/project/easyscript_lint.h"
#include "bravoge/project/project.h"
#include "bravoge/project/recovery.h"

class QPlainTextEdit;
class QPushButton;
class QLabel;
class QToolButton;
class QStackedWidget;
class QTimer;

namespace bravoge {

class CodeEditor;
class LogPanel;
class SpriteEditor;
class MapEditor;
class AudioPanel;

/// The project workspace: tool rail, the active tool page and the errors/log dock.
///
/// Code editing and preview are live. Preview runs the game with the real
/// Bravo runtime (bravo.exe), never with a separate interpreter inside
/// BravoGE. Sprites, maps, audio and .brv export are live too (Stages 4-6).
/// Rooms, UI and 3D stay visible but disabled and labelled as planned.
///
/// Unsaved work (script, sprites, palette, the current map) is kept in memory
/// and mirrored into .bravoge/recovery.json by autosave, never into the real
/// project files, until the user saves.
class Workspace : public QWidget {
    Q_OBJECT

public:
    enum class Tool { Code, Sprites, Map, Audio };

    explicit Workspace(QWidget *parent = nullptr);
    ~Workspace() override;

    void setProject(const Project &project);
    void clearProject();

    bool isDirty() const { return m_dirty; }
    void markSaved();

    /// Loads `src/main.es` into the editor. Returns false and reports in the log
    /// when the file cannot be read.
    bool loadScript();

    /// Current editor text, used by the save path.
    QString scriptText() const;

    void goToLine(int line);
    void focusEditor();

    LogPanel *logPanel() const { return m_log; }

    // ------------------------------------------------------ Stages 4-6 tools
    SpriteEditor *spriteEditor() const { return m_spriteEditor; }
    MapEditor *mapEditor() const { return m_mapEditor; }
    AudioPanel *audioPanel() const { return m_audioPanel; }

    void selectTool(Tool tool);
    Tool currentTool() const { return m_tool; }

    /// Saves unsaved sprite and map work (the script and manifest are saved by
    /// the main window). Returns false and fills `error` on the first failure.
    bool saveAssets(QString *error);

    /// Shows the outcome of an export in the top bar.
    void setExportStatus(const QString &text, const QString &toolTip = QString(),
                         bool error = false, bool exported = false);

    /// Writes the autosave recovery copy right now. Returns false when there
    /// is nothing unsaved or the copy could not be written.
    bool autosaveNow();

    /// Replaces the in-memory script, sprites, palette and dirty maps with the
    /// recovery copy. The project's files on disk stay untouched until Save.
    void applyRecoveryState(const RecoveryState &state);

    /// Starts the preview in the real Bravo runtime, running the saved
    /// `src/main.es` from the project folder. The main window saves first.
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
    void updateHeader();
    void updateSaveButton();
    void updateRunButtons();
    void updateToolButtons();
    void refreshDirty();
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
    bool m_dirty = false;       // script OR sprites OR palette OR the current map
    bool m_scriptDirty = false;
    bool m_loading = false;     // setPlainText while loading a project / recovery
    bool m_settingProject = false; // opening/clearing: never touch the recovery copy
    bool m_exportedOnce = false;
    Tool m_tool = Tool::Code;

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
    QPushButton *m_saveButton = nullptr;
    QPushButton *m_runButton = nullptr;
    QPushButton *m_stopButton = nullptr;
    QPushButton *m_exportButton = nullptr;
    QToolButton *m_codeTool = nullptr;
    QToolButton *m_spriteTool = nullptr;
    QToolButton *m_mapTool = nullptr;
    QToolButton *m_audioTool = nullptr;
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
