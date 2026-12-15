#pragma once

#include <QProcess>
#include <QVector>
#include <QWidget>

#include "bravoge/project/easyscript_lint.h"
#include "bravoge/project/project.h"

class QPlainTextEdit;
class QPushButton;
class QLabel;
class QToolButton;

namespace bravoge {

class CodeEditor;
class LogPanel;

/// The project workspace: tool rail, code area and the errors/log dock.
///
/// Code editing and preview are live. Preview runs the game with the real
/// Bravo runtime (bravo.exe), never with a separate interpreter inside
/// BravoGE. Sprites, map, audio, rooms, UI and 3D are visible but disabled and
/// labelled as planned, and Export stays disabled until Stage 4.
class Workspace : public QWidget {
    Q_OBJECT

public:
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
    bool m_dirty = false;

    QLabel *m_projectName = nullptr;
    QLabel *m_projectPath = nullptr;
    QLabel *m_fileLabel = nullptr;
    QLabel *m_cursorLabel = nullptr;
    QLabel *m_lintSummary = nullptr;
    QLabel *m_previewStatus = nullptr;
    CodeEditor *m_editor = nullptr;
    LogPanel *m_log = nullptr;
    QPushButton *m_saveButton = nullptr;
    QPushButton *m_runButton = nullptr;
    QPushButton *m_stopButton = nullptr;
    QToolButton *m_codeTool = nullptr;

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
