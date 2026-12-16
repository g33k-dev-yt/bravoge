#pragma once

#include <QMainWindow>

#include "bravoge/project/app_settings.h"
#include "bravoge/project/project.h"
#include "bravoge/project/recent_projects.h"

class QStackedWidget;
class QLabel;
class QAction;
class QTimer;

namespace bravoge {

class StartScreen;
class Workspace;

/// The whole application: one window that switches between the start screen and
/// the project workspace, owns the open project and guards unsaved work.
class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

    /// Opens `path`, which may be a project folder or a `bravo.project.json`.
    /// Shows an error dialog and keeps the current project on failure.
    bool openProjectAt(const QString &path);

    /// Creates a project without any dialog (the New Game dialog calls this).
    bool createProjectIn(const QString &folder, const QString &name,
                         const QString &templateId, QString *error = nullptr);

    /// Checks the project files for outside changes. A clean project reloads;
    /// unsaved work is never overwritten and only a note is logged. Returns the
    /// number of file changes seen.
    int pollExternalFiles();

    /// Shows the crash report left by the previous session, if any.
    void showPendingCrashReport();

    void showShortcuts();
    void showSettings();
    void showContrastReport();
    void showFind();
    void showReplace();
    void saveLogToFile();

protected:
    void closeEvent(QCloseEvent *event) override;

private slots:
    void newProject();
    void openProject();
    bool saveProject();
    void closeProject();
    void runPreview();
    void stopPreview();
    void exportProject();
    void showAbout();

private:
    void buildActions();
    void loadWindowState();
    void saveWindowState();
    void applyRuntimeOverride();
    void setColourBlindSafe(bool enabled, bool announce = true);
    void buildLayout();
    bool maybeSaveChanges();     // false = the user cancelled
    void setProject(const Project &project);
    void clearProject();
    void refreshTitle();
    void updateProjectState();
    void log(const QString &line);

    QStackedWidget *m_stack = nullptr;
    StartScreen *m_start = nullptr;
    Workspace *m_workspace = nullptr;
    QLabel *m_statusLabel = nullptr;

    QAction *m_newAction = nullptr;
    QAction *m_openAction = nullptr;
    QAction *m_saveAction = nullptr;
    QAction *m_closeAction = nullptr;
    QAction *m_runAction = nullptr;
    QAction *m_stopAction = nullptr;
    QAction *m_exportAction = nullptr;
    QAction *m_findAction = nullptr;
    QAction *m_replaceAction = nullptr;
    QAction *m_saveLogAction = nullptr;
    QAction *m_settingsAction = nullptr;
    QAction *m_shortcutsAction = nullptr;
    QAction *m_colourBlindAction = nullptr;
    QAction *m_contrastAction = nullptr;
    QTimer *m_externalTimer = nullptr;
    bool m_externalWarningShown = false;

    Project m_project;
    RecentProjects m_recent;
    bool m_dirty = false;
};

} // namespace bravoge
