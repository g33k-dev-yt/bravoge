#pragma once

#include <QMainWindow>

#include "bravoge/project/project.h"
#include "bravoge/project/recent_projects.h"

class QStackedWidget;
class QLabel;
class QAction;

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

    Project m_project;
    RecentProjects m_recent;
    bool m_dirty = false;
};

} // namespace bravoge
