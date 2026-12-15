#include "ui/main_window.h"

#include "bravoge/ui/theme.h"
#include "ui/about_dialog.h"
#include "ui/log_panel.h"
#include "ui/start_screen.h"
#include "ui/workspace.h"

#include <QAction>
#include <QApplication>
#include <QCloseEvent>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QPushButton>
#include <QStackedWidget>
#include <QStatusBar>

namespace bravoge {

namespace {
// Exact product line required by the brief; \u2014 is the em dash.
const char *kBaseTitle = "BravoGE \u2014 A Moron Bytes Game Studio Product";
const char *kVersionNote =
    "Version %1 - Stage 3: projects, EasyScript editing and preview in the Bravo runtime.";
} // namespace

MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent) {
    setMinimumSize(980, 620);
    resize(1180, 760);

    buildActions();
    buildLayout();

    m_statusLabel = new QLabel(this);
    m_statusLabel->setProperty("muted", true);
    m_statusLabel->setObjectName(QStringLiteral("statusLabel"));
    // A permanent widget on the right never fights with the temporary status
    // messages on the left, so the two never draw over each other.
    statusBar()->addPermanentWidget(m_statusLabel);
    statusBar()->setSizeGripEnabled(false);

    refreshTitle();
    updateProjectState();

    m_start->setRecentProjects(m_recent.list());
}

MainWindow::~MainWindow() = default;

void MainWindow::buildActions() {
    m_newAction = new QAction(QStringLiteral("&New Game..."), this);
    m_newAction->setShortcut(QKeySequence::New);
    m_newAction->setStatusTip(QStringLiteral("Create a new project in a folder you choose"));
    connect(m_newAction, &QAction::triggered, this, &MainWindow::newProject);

    m_openAction = new QAction(QStringLiteral("&Open Project..."), this);
    m_openAction->setShortcut(QKeySequence::Open);
    m_openAction->setStatusTip(QStringLiteral("Open a folder with bravo.project.json"));
    connect(m_openAction, &QAction::triggered, this, &MainWindow::openProject);

    m_saveAction = new QAction(QStringLiteral("&Save"), this);
    m_saveAction->setShortcut(QKeySequence::Save);
    m_saveAction->setStatusTip(QStringLiteral("Save the game script and the project"));
    connect(m_saveAction, &QAction::triggered, this, [this] { saveProject(); });

    m_closeAction = new QAction(QStringLiteral("&Close Project"), this);
    m_closeAction->setStatusTip(QStringLiteral("Return to the start screen"));
    connect(m_closeAction, &QAction::triggered, this, &MainWindow::closeProject);

    m_runAction = new QAction(QStringLiteral("&Run Preview"), this);
    m_runAction->setShortcut(QKeySequence(Qt::Key_F5));
    m_runAction->setStatusTip(
        QStringLiteral("Save and run src/main.es in the Bravo runtime (F5)"));
    connect(m_runAction, &QAction::triggered, this, &MainWindow::runPreview);

    m_stopAction = new QAction(QStringLiteral("&Stop Preview"), this);
    m_stopAction->setShortcut(QKeySequence(Qt::SHIFT | Qt::Key_F5));
    m_stopAction->setStatusTip(QStringLiteral("Stop the running preview (Shift+F5)"));
    connect(m_stopAction, &QAction::triggered, this, &MainWindow::stopPreview);

    auto *quitAction = new QAction(QStringLiteral("E&xit"), this);
    quitAction->setShortcut(QKeySequence::Quit);
    connect(quitAction, &QAction::triggered, this, &QWidget::close);

    auto *aboutAction = new QAction(QStringLiteral("&About BravoGE"), this);
    connect(aboutAction, &QAction::triggered, this, &MainWindow::showAbout);

    auto *projectMenu = menuBar()->addMenu(QStringLiteral("&Project"));
    projectMenu->addAction(m_newAction);
    projectMenu->addAction(m_openAction);
    projectMenu->addSeparator();
    projectMenu->addAction(m_saveAction);
    projectMenu->addAction(m_closeAction);
    projectMenu->addSeparator();
    projectMenu->addAction(quitAction);

    auto *runMenu = menuBar()->addMenu(QStringLiteral("&Run"));
    runMenu->addAction(m_runAction);
    runMenu->addAction(m_stopAction);

    auto *helpMenu = menuBar()->addMenu(QStringLiteral("&Help"));
    helpMenu->addAction(aboutAction);
}

void MainWindow::buildLayout() {
    m_stack = new QStackedWidget(this);

    m_start = new StartScreen(this);
    m_workspace = new Workspace(this);

    m_stack->addWidget(m_start);
    m_stack->addWidget(m_workspace);
    setCentralWidget(m_stack);

    connect(m_start, &StartScreen::newGameRequested, this, &MainWindow::newProject);
    connect(m_start, &StartScreen::openProjectRequested, this, &MainWindow::openProject);
    connect(m_start, &StartScreen::recentProjectRequested, this, &MainWindow::openProjectAt);

    connect(m_workspace, &Workspace::saveRequested, this, [this] { saveProject(); });
    connect(m_workspace, &Workspace::runRequested, this, &MainWindow::runPreview);
    connect(m_workspace, &Workspace::stopRequested, this, &MainWindow::stopPreview);
    connect(m_workspace, &Workspace::previewStateChanged, this, &MainWindow::updateProjectState);
    connect(m_workspace, &Workspace::dirtyChanged, this, [this](bool dirty) {
        m_dirty = dirty;
        refreshTitle();
        updateProjectState();
    });
}

// ----------------------------------------------------------------------- state

void MainWindow::refreshTitle() {
    QString title;
    if (m_project.isOpen()) {
        if (m_dirty) title += QStringLiteral("* ");
        title += m_project.name;
        title += QStringLiteral(" - ");
    }
    title += QString::fromUtf8(kBaseTitle);
    setWindowTitle(title);
}

void MainWindow::updateProjectState() {
    const bool open = m_project.isOpen();
    const bool previewing = m_workspace && m_workspace->isPreviewRunning();
    m_saveAction->setEnabled(open && m_dirty);
    m_closeAction->setEnabled(open);
    m_runAction->setEnabled(open && !previewing);
    m_stopAction->setEnabled(open && previewing);
    if (open) {
        m_statusLabel->setText(QStringLiteral("%1  |  %2")
                                   .arg(m_project.rootPath,
                                        m_dirty ? QStringLiteral("unsaved changes")
                                                : QStringLiteral("saved")));
    } else {
        m_statusLabel->setText(QString::fromUtf8(kVersionNote)
                                   .arg(QString::fromLatin1(BRAVOGE_VERSION)));
    }
}

void MainWindow::log(const QString &line) {
    if (m_workspace && m_project.isOpen()) m_workspace->logPanel()->addInfo(line);
    statusBar()->showMessage(line, 4000);
}

void MainWindow::setProject(const Project &project) {
    m_project = project;
    m_stack->setCurrentWidget(m_workspace);
    m_workspace->setProject(project);
    m_dirty = false;
    m_recent.add(project.rootPath);
    m_start->setRecentProjects(m_recent.list());
    refreshTitle();
    updateProjectState();
    m_workspace->focusEditor();
    log(QStringLiteral("Opened project \"%1\" (%2)").arg(project.name, project.rootPath));
}

void MainWindow::clearProject() {
    m_project = Project();
    m_dirty = false;
    if (m_workspace) m_workspace->clearProject();
    m_stack->setCurrentWidget(m_start);
    m_start->setRecentProjects(m_recent.list());
    refreshTitle();
    updateProjectState();
}

// ---------------------------------------------------------------------- guards

bool MainWindow::maybeSaveChanges() {
    if (!m_project.isOpen() || !m_dirty) return true;

    QMessageBox box(this);
    box.setIcon(QMessageBox::Warning);
    box.setWindowTitle(QStringLiteral("Unsaved Changes"));
    box.setText(QStringLiteral("Project \"%1\" has unsaved changes.").arg(m_project.name));
    box.setInformativeText(
        QStringLiteral("Save them now? Without saving, changes to src/main.es will be lost."));
    auto *save = box.addButton(QStringLiteral("Save"), QMessageBox::AcceptRole);
    auto *discard = box.addButton(QStringLiteral("Discard"), QMessageBox::DestructiveRole);
    auto *cancel = box.addButton(QStringLiteral("Cancel"), QMessageBox::RejectRole);
    box.setDefaultButton(save);
    box.setEscapeButton(cancel);
    box.exec();

    // Only an explicit Save or Discard lets the caller continue. Cancel, Escape
    // and closing the prompt with its X all abort, and a failed save keeps the
    // window open because the project is still dirty.
    if (box.clickedButton() == discard) return true;
    if (box.clickedButton() == save) {
        saveProject();
        return !m_dirty;
    }
    return false;
}

// ------------------------------------------------------------------- commands

void MainWindow::newProject() {
    if (!maybeSaveChanges()) return;

    bool ok = false;
    const QString name = QInputDialog::getText(
        this, QStringLiteral("New Game"), QStringLiteral("Game name:"),
        QLineEdit::Normal, QStringLiteral("My Game"), &ok);
    if (!ok) return;

    QString reason;
    if (!Project::validateName(name, &reason)) {
        QMessageBox::warning(this, QStringLiteral("Invalid Name"), reason);
        return;
    }

    const QString parent = QFileDialog::getExistingDirectory(
        this, QStringLiteral("Choose the folder that will hold the new game folder"),
        QDir::homePath());
    if (parent.isEmpty()) return;

    const QString slug = Project::slugify(name);
    const QString folder = QDir(parent).filePath(slug);

    const ProjectStore::Result result = ProjectStore::create(folder, name);
    if (!result.ok) {
        QMessageBox box(this);
        box.setIcon(QMessageBox::Warning);
        box.setWindowTitle(QStringLiteral("Could Not Create the Project"));
        box.setText(result.error);
        if (!result.details.isEmpty())
            box.setInformativeText(
                QStringLiteral("These files already exist in %1:\n%2\n\nNothing was overwritten.")
                    .arg(folder, result.details.join(QLatin1Char('\n'))));
        box.exec();
        return;
    }

    setProject(result.project);
    log(QStringLiteral("Created project in %1").arg(folder));
}

void MainWindow::openProject() {
    if (!maybeSaveChanges()) return;

    const QString folder = QFileDialog::getExistingDirectory(
        this, QStringLiteral("Open BravoGE Project (folder with bravo.project.json)"),
        QDir::homePath());
    if (folder.isEmpty()) return;

    openProjectAt(folder);
}

bool MainWindow::openProjectAt(const QString &path) {
    if (!maybeSaveChanges()) return false;

    const QFileInfo info(path);
    const ProjectStore::Result result =
        info.suffix().compare(QStringLiteral("json"), Qt::CaseInsensitive) == 0
            ? ProjectStore::openManifest(info.absoluteFilePath())
            : ProjectStore::open(info.absoluteFilePath());

    if (!result.ok) {
        // The currently open project stays open; only the error is new.
        QMessageBox box(this);
        box.setIcon(QMessageBox::Warning);
        box.setWindowTitle(QStringLiteral("Cannot Open the Project"));
        box.setText(result.error);
        QStringList extra = result.details;
        if (m_project.isOpen())
            extra << QStringLiteral("The open project stays exactly as it was.");
        if (!extra.isEmpty()) box.setInformativeText(extra.join(QLatin1Char('\n')));
        box.exec();
        if (m_workspace) m_workspace->logPanel()->addError(result.error);
        return false;
    }

    setProject(result.project);
    return true;
}

bool MainWindow::saveProject() {
    if (!m_project.isOpen()) return false;

    // Script first: if the manifest cannot be written afterwards, the user's
    // code is still safe on disk.
    const ProjectStore::Result script =
        ProjectStore::saveScript(m_project, m_workspace->scriptText());
    if (!script.ok) {
        m_workspace->logPanel()->addError(script.error);
        QMessageBox::critical(this, QStringLiteral("Could Not Save"), script.error);
        return false;
    }

    const ProjectStore::Result meta = ProjectStore::save(m_project);
    if (!meta.ok) {
        m_workspace->logPanel()->addError(meta.error);
        QMessageBox::critical(this, QStringLiteral("Could Not Save the Project"), meta.error);
        return false;
    }

    m_workspace->markSaved();
    m_dirty = false;
    refreshTitle();
    updateProjectState();
    log(QStringLiteral("Saved %1").arg(m_project.entryPath));
    return true;
}

void MainWindow::closeProject() {
    if (!maybeSaveChanges()) return;
    clearProject();
    log(QStringLiteral("Closed the project"));
}

void MainWindow::runPreview() {
    if (!m_project.isOpen() || m_workspace->isPreviewRunning()) return;
    // Preview runs the file on disk, so unsaved edits are written first. If the
    // save fails, nothing is run: the old preview result is not passed off as
    // the result of the current text.
    if (m_dirty && !saveProject()) return;
    m_workspace->startPreview();
    updateProjectState();
}

void MainWindow::stopPreview() {
    if (!m_workspace) return;
    m_workspace->stopPreview();
    updateProjectState();
}

void MainWindow::showAbout() {
    AboutDialog dialog(this);
    dialog.exec();
}

void MainWindow::closeEvent(QCloseEvent *event) {
    if (!maybeSaveChanges()) {
        event->ignore();
        return;
    }
    // Closing the editor must not leave the Bravo runtime window behind.
    if (m_workspace) m_workspace->shutdownPreview();
    event->accept();
}

} // namespace bravoge
