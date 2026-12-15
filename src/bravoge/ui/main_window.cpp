#include "ui/main_window.h"

#include "bravoge/project/assets.h"
#include "bravoge/project/package.h"
#include "bravoge/project/recovery.h"
#include "bravoge/ui/theme.h"
#include "ui/about_dialog.h"
#include "ui/log_panel.h"
#include "ui/start_screen.h"
#include "ui/workspace.h"

#include <QAction>
#include <QApplication>
#include <QCloseEvent>
#include <QDateTime>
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

#include <algorithm>

namespace bravoge {

namespace {
// Exact product line required by the brief; \u2014 is the em dash.
const char *kBaseTitle = "BravoGE \u2014 A Moron Bytes Game Studio Product";
const char *kVersionNote =
    "Version %1 beta - Scene view, scripts, preview, sprites, maps, audio and .brv export.";
} // namespace

MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent) {
    setMinimumSize(1100, 660);
    resize(1360, 830);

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
    m_saveAction->setStatusTip(
        QStringLiteral("Save the script, sprites, palette, current map and the project"));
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

    m_exportAction = new QAction(QStringLiteral("&Export .brv..."), this);
    m_exportAction->setShortcut(QKeySequence(QStringLiteral("Ctrl+E")));
    m_exportAction->setStatusTip(
        QStringLiteral("Check the project and build the .brv game package (Ctrl+E)"));
    connect(m_exportAction, &QAction::triggered, this, &MainWindow::exportProject);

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
    runMenu->addSeparator();
    runMenu->addAction(m_exportAction);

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
    connect(m_workspace, &Workspace::exportRequested, this, &MainWindow::exportProject);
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
    m_exportAction->setEnabled(open);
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

    // An autosaved copy of unsaved work is offered, never applied silently and
    // never written over the project files. The saved files stay as they are
    // until the user saves.
    if (recoveryExists(project)) {
        RecoveryState state;
        QString readError;
        if (readRecovery(project, &state, &readError)) {
            QString summary;
            QString diffError;
            if (recoveryDiffersFromProject(project, state, &summary, &diffError)) {
                QMessageBox box(this);
                box.setIcon(QMessageBox::Question);
                box.setWindowTitle(QStringLiteral("Recover Unsaved Work?"));
                box.setText(
                    QStringLiteral("Project \"%1\" has an unsaved autosave copy.").arg(project.name));
                box.setInformativeText(
                    QStringLiteral("The autosave copy contains changes made after the last save: "
                                   "%1.\n\nRecover them, or discard the copy and open the saved "
                                   "files? Recovering does not change the files until you save.")
                        .arg(summary));
                auto *recover = box.addButton(QStringLiteral("Recover"), QMessageBox::AcceptRole);
                auto *discard =
                    box.addButton(QStringLiteral("Discard"), QMessageBox::DestructiveRole);
                box.setDefaultButton(recover);
                box.setEscapeButton(discard);
                box.exec();
                if (box.clickedButton() == recover) {
                    m_workspace->applyRecoveryState(state);
                    m_dirty = m_workspace->isDirty();
                    m_workspace->logPanel()->addInfo(QStringLiteral(
                        "Recovery: restored unsaved work from the autosave copy"));
                } else {
                    removeRecovery(project);
                    m_workspace->logPanel()->addInfo(
                        QStringLiteral("Recovery: discarded the autosave copy"));
                }
            } else {
                // Nothing newer than the files on disk: the copy is stale.
                removeRecovery(project);
                if (!diffError.isEmpty())
                    m_workspace->logPanel()->addError(
                        QStringLiteral("Autosave copy ignored: ") + diffError);
            }
        } else {
            m_workspace->logPanel()->addError(QStringLiteral("Autosave copy ignored: ") +
                                              readError);
            removeRecovery(project);
        }
    }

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
        QStringLiteral("Save them now? Without saving, changes to your script, sprites, palette "
                       "and maps will be lost."));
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

    // Script first: if anything cannot be written afterwards, the user's code
    // is still safe on disk. Assets (sprites, palette, the current map) come
    // next, then the manifest.
    const ProjectStore::Result script =
        ProjectStore::saveScript(m_project, m_workspace->scriptText());
    if (!script.ok) {
        m_workspace->logPanel()->addError(script.error);
        QMessageBox::critical(this, QStringLiteral("Could Not Save"), script.error);
        return false;
    }

    QString assetError;
    if (!m_workspace->saveAssets(&assetError)) {
        m_workspace->logPanel()->addError(assetError);
        QMessageBox::critical(this, QStringLiteral("Could Not Save the Assets"), assetError);
        return false;
    }

    const ProjectStore::Result meta = ProjectStore::save(m_project);
    if (!meta.ok) {
        m_workspace->logPanel()->addError(meta.error);
        QMessageBox::critical(this, QStringLiteral("Could Not Save the Project"), meta.error);
        return false;
    }

    m_workspace->markSaved(); // also drops the autosave recovery copy
    m_dirty = false;
    refreshTitle();
    updateProjectState();
    log(QStringLiteral("Saved %1").arg(m_project.entryPath));
    return true;
}

void MainWindow::exportProject() {
    if (!m_project.isOpen()) return;
    // The package is built from what is in the editors, so unsaved work is
    // written first. If the save fails nothing is exported.
    if (m_dirty && !saveProject()) return;

    const QString destination = m_project.exportPackagePath();
    const ExportOutcome out = exportBrv(m_project, m_workspace->scriptText(), destination);

    if (out.ok) {
        log(QStringLiteral("Export: wrote %1 (%2 files, %3, %4 uncompressed)")
                .arg(QDir::toNativeSeparators(out.packagePath))
                .arg(out.files.size())
                .arg(bytesText(out.archiveBytes), bytesText(out.uncompressedBytes)));
        m_workspace->setExportStatus(
            QStringLiteral("Export: %1 - %2 files, %3")
                .arg(QFileInfo(out.packagePath).fileName())
                .arg(out.files.size())
                .arg(bytesText(out.archiveBytes)),
            QDir::toNativeSeparators(out.packagePath), false, true);

        QStringList warnings;
        for (const ValidationIssue &issue : out.issues) {
            if (issue.severity != ValidationIssue::Warning) continue;
            const QString line = QStringLiteral("%1: %2").arg(issue.file, issue.message);
            warnings << line;
            m_workspace->logPanel()->addInfo(QStringLiteral("Export warning: ") + line);
        }

        QMessageBox box(this);
        box.setIcon(QMessageBox::Information);
        box.setWindowTitle(QStringLiteral("Export Complete"));
        box.setText(QStringLiteral("The .brv package was built."));
        QStringList details;
        details << QStringLiteral("File: %1").arg(QDir::toNativeSeparators(out.packagePath));
        details << QStringLiteral("%1 files - %2 - %3 uncompressed")
                       .arg(out.files.size())
                       .arg(bytesText(out.archiveBytes), bytesText(out.uncompressedBytes));
        if (!warnings.isEmpty())
            details << QStringLiteral("%1 warning(s); see the Log.").arg(warnings.size());
        details << QStringLiteral("The same package opens in the standalone Bravo runtime.");
        box.setInformativeText(details.join(QLatin1Char('\n')));
        box.setStandardButtons(QMessageBox::Ok);
        box.exec();
        return;
    }

    const int errors = static_cast<int>(std::count_if(
        out.issues.cbegin(), out.issues.cend(),
        [](const ValidationIssue &i) { return i.severity == ValidationIssue::Error; }));

    if (out.error.isEmpty()) {
        // Validation refused: list every problem, write nothing.
        QString firstError;
        for (const ValidationIssue &issue : out.issues) {
            const QString line =
                QStringLiteral("%1  %2: %3")
                    .arg(issue.severity == ValidationIssue::Error ? QStringLiteral("ERROR")
                                                                  : QStringLiteral("WARNING"),
                         issue.file, issue.message);
            if (issue.severity == ValidationIssue::Error) {
                m_workspace->logPanel()->addError(line);
                if (firstError.isEmpty()) firstError = issue.message;
            } else {
                m_workspace->logPanel()->addInfo(line);
            }
        }
        log(QStringLiteral("Export refused: %1 error(s) - nothing was written. Fix the problems "
                           "listed above.")
                .arg(errors));
        m_workspace->setExportStatus(
            QStringLiteral("Export refused: %1 error(s) - see Log").arg(errors),
            firstError, true, false);

        QMessageBox box(this);
        box.setIcon(QMessageBox::Warning);
        box.setWindowTitle(QStringLiteral("Export Refused"));
        box.setText(QStringLiteral("Bravo would not run this project yet."));
        QStringList shown;
        for (const ValidationIssue &issue : out.issues) {
            if (issue.severity != ValidationIssue::Error) continue;
            shown << QStringLiteral("%1: %2").arg(issue.file, issue.message);
            if (shown.size() >= 10) break;
        }
        if (errors > shown.size())
            shown << QStringLiteral("... and %1 more (see the Log).").arg(errors - shown.size());
        box.setInformativeText(shown.join(QLatin1Char('\n')));
        box.setStandardButtons(QMessageBox::Ok);
        box.exec();
        return;
    }

    // Writing the file itself failed.
    m_workspace->logPanel()->addError(QStringLiteral("Export: ") + out.error);
    m_workspace->setExportStatus(QStringLiteral("Export failed - see Log"), out.error, true, false);
    QMessageBox::critical(this, QStringLiteral("Export Failed"), out.error);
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
