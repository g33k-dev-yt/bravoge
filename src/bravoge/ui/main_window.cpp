#include "ui/main_window.h"

#include "bravoge/project/assets.h"
#include "bravoge/project/package.h"
#include "bravoge/project/crash_log.h"
#include "bravoge/project/template_writer.h"
#include "bravoge/project/recovery.h"
#include "bravoge/ui/theme.h"
#include "ui/about_dialog.h"
#include "ui/log_panel.h"
#include "ui/start_screen.h"
#include "ui/workspace.h"

#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QCloseEvent>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QPlainTextEdit>
#include <QSettings>
#include <QSignalBlocker>
#include <QTimer>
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
#include <QListWidget>
#include <QPushButton>
#include <QSaveFile>
#include <QScrollBar>
#include <QStackedWidget>
#include <QStatusBar>

#include <algorithm>

namespace bravoge {

namespace {
// Exact product line required by the brief; \u2014 is the em dash.
const char *kBaseTitle = "BravoGE \u2014 A Moron Bytes Game Studio Product";
const char *kVersionNote =
    "Version %1 beta - Scene, scripts, Rooms, UI, 3D, preview, sprites, maps, audio and .brv "
    "export.";
} // namespace

MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent) {
    setMinimumSize(1100, 660);
    resize(1360, 830);

    buildActions();
    buildLayout();
    loadWindowState();

    // Settings saved from the last run: runtime path and colour-blind palette.
    // (The UI scale is applied in main() before Qt starts, see scaleFactorEnvironment.)
    const AppSettings settings = loadAppSettings();
    m_colourBlindAction->setChecked(settings.colourBlindSafe);
    Theme::setColourBlindSafe(settings.colourBlindSafe);
    applyRuntimeOverride();

    // G8: watch the project folder for changes made in another program.
    m_externalTimer = new QTimer(this);
    m_externalTimer->setInterval(2000);
    connect(m_externalTimer, &QTimer::timeout, this, [this] { pollExternalFiles(); });
    m_externalTimer->start();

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

    m_findAction = new QAction(QStringLiteral("&Find..."), this);
    m_findAction->setShortcut(QKeySequence::Find);
    m_findAction->setStatusTip(QStringLiteral("Find text in the script (Ctrl+F)"));
    connect(m_findAction, &QAction::triggered, this, &MainWindow::showFind);

    m_replaceAction = new QAction(QStringLiteral("&Replace..."), this);
    m_replaceAction->setShortcut(QKeySequence(QStringLiteral("Ctrl+H")));
    m_replaceAction->setStatusTip(QStringLiteral("Find and replace in the script (Ctrl+H)"));
    connect(m_replaceAction, &QAction::triggered, this, &MainWindow::showReplace);

    m_saveLogAction = new QAction(QStringLiteral("Save &Log..."), this);
    m_saveLogAction->setStatusTip(QStringLiteral("Write the whole Log panel to a text file"));
    connect(m_saveLogAction, &QAction::triggered, this, &MainWindow::saveLogToFile);

    m_settingsAction = new QAction(QStringLiteral("&Settings..."), this);
    m_settingsAction->setStatusTip(QStringLiteral(
        "Bravo runtime path, interface scale, colour-blind-safe palette and contrast report"));
    connect(m_settingsAction, &QAction::triggered, this, &MainWindow::showSettings);

    m_shortcutsAction = new QAction(QStringLiteral("&Keyboard Shortcuts"), this);
    m_shortcutsAction->setShortcut(QKeySequence(Qt::Key_F1));
    connect(m_shortcutsAction, &QAction::triggered, this, &MainWindow::showShortcuts);

    m_colourBlindAction = new QAction(QStringLiteral("&Colour-Blind-Safe Palette"), this);
    m_colourBlindAction->setCheckable(true);
    connect(m_colourBlindAction, &QAction::toggled, this, [this](bool on) {
        if (on == Theme::colourBlindSafe()) return;
        setColourBlindSafe(on);
    });

    m_contrastAction = new QAction(QStringLiteral("Contrast &Report..."), this);
    connect(m_contrastAction, &QAction::triggered, this, &MainWindow::showContrastReport);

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
    projectMenu->addAction(m_saveLogAction);
    projectMenu->addAction(m_settingsAction);
    projectMenu->addSeparator();
    projectMenu->addAction(quitAction);

    auto *editMenu = menuBar()->addMenu(QStringLiteral("&Edit"));
    editMenu->addAction(m_findAction);
    editMenu->addAction(m_replaceAction);

    auto *viewMenu = menuBar()->addMenu(QStringLiteral("&View"));
    viewMenu->addAction(m_colourBlindAction);
    viewMenu->addAction(m_contrastAction);

    auto *runMenu = menuBar()->addMenu(QStringLiteral("&Run"));
    runMenu->addAction(m_runAction);
    runMenu->addAction(m_stopAction);
    runMenu->addSeparator();
    runMenu->addAction(m_exportAction);

    auto *helpMenu = menuBar()->addMenu(QStringLiteral("&Help"));
    helpMenu->addAction(m_shortcutsAction);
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
    if (m_findAction) m_findAction->setEnabled(open);
    if (m_replaceAction) m_replaceAction->setEnabled(open);
    if (m_saveLogAction) m_saveLogAction->setEnabled(open);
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
    applyRuntimeOverride();
    m_workspace->rememberFingerprint();
    m_externalWarningShown = false;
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
    m_externalWarningShown = false;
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

bool MainWindow::createProjectIn(const QString &folder, const QString &name,
                                 const QString &templateId, QString *error) {
    QString reason;
    if (!Project::validateName(name, &reason)) {
        if (error) *error = reason;
        return false;
    }
    if (folder.trimmed().isEmpty()) {
        if (error) *error = QStringLiteral("Choose the folder that will hold the new game folder.");
        return false;
    }
    const QString slug = Project::slugify(name);
    const QString target = QDir(folder).filePath(slug);
    const ProjectStore::Result result = ProjectStore::create(target, name, templateId);
    if (!result.ok) {
        if (error) {
            *error = result.error;
            if (!result.details.isEmpty())
                *error += QStringLiteral("\n") + result.details.join(QLatin1Char('\n'));
        }
        return false;
    }
    setProject(result.project);
    log(QStringLiteral("Created project in %1 (%2 template)")
            .arg(QDir::toNativeSeparators(target), templateId.isEmpty() ? QStringLiteral("starter")
                                                                        : templateId));
    return true;
}

void MainWindow::newProject() {
    if (!maybeSaveChanges()) return;

    QDialog dialog(this);
    dialog.setWindowTitle(QStringLiteral("New Game"));
    dialog.setObjectName(QStringLiteral("newGameDialog"));
    dialog.setMinimumWidth(520);
    auto *layout = new QVBoxLayout(&dialog);
    auto *form = new QFormLayout;
    auto *nameEdit = new QLineEdit(QStringLiteral("My Game"), &dialog);
    nameEdit->setObjectName(QStringLiteral("newGameName"));
    nameEdit->setAccessibleName(QStringLiteral("Game name"));
    nameEdit->selectAll();
    form->addRow(QStringLiteral("Game name:"), nameEdit);
    auto *templateList = new QListWidget(&dialog);
    templateList->setObjectName(QStringLiteral("newGameTemplateList"));
    templateList->setAccessibleName(QStringLiteral("Game template"));
    for (const TemplateWriter::TemplateInfo &info : TemplateWriter::templates()) {
        auto *item = new QListWidgetItem(
            QStringLiteral("%1\n%2").arg(info.title, info.summary), templateList);
        item->setData(Qt::UserRole, info.id);
        item->setToolTip(info.summary);
    }
    templateList->setCurrentRow(0);
    templateList->setMinimumHeight(140);
    form->addRow(QStringLiteral("Template:"), templateList);
    auto *folderRow = new QWidget(&dialog);
    auto *folderLayout = new QHBoxLayout(folderRow);
    folderLayout->setContentsMargins(0, 0, 0, 0);
    auto *folderEdit = new QLineEdit(QDir::homePath(), folderRow);
    folderEdit->setObjectName(QStringLiteral("newGameFolder"));
    folderEdit->setAccessibleName(QStringLiteral("Parent folder"));
    auto *browse = new QPushButton(QStringLiteral("Browse..."), folderRow);
    browse->setObjectName(QStringLiteral("newGameBrowse"));
    folderLayout->addWidget(folderEdit, 1);
    folderLayout->addWidget(browse);
    form->addRow(QStringLiteral("Create in:"), folderRow);
    layout->addLayout(form);
    auto *buttons = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    buttons->button(QDialogButtonBox::Ok)->setText(QStringLiteral("Create Game"));
    layout->addWidget(buttons);
    connect(browse, &QPushButton::clicked, &dialog, [&dialog, folderEdit] {
        const QString dir = QFileDialog::getExistingDirectory(
            &dialog, QStringLiteral("Choose the folder that will hold the new game folder"),
            folderEdit->text().isEmpty() ? QDir::homePath() : folderEdit->text());
        if (!dir.isEmpty()) folderEdit->setText(dir);
    });
    connect(buttons, &QDialogButtonBox::accepted, &dialog, [&dialog, &nameEdit, &folderEdit, &templateList] {
        QString reason;
        if (!Project::validateName(nameEdit->text(), &reason)) {
            QMessageBox::warning(&dialog, QStringLiteral("Invalid Name"), reason);
            return;
        }
        if (folderEdit->text().trimmed().isEmpty()) {
            QMessageBox::warning(&dialog, QStringLiteral("Choose a Folder"),
                                 QStringLiteral("Pick the folder that will hold the new game folder."));
            return;
        }
        Q_UNUSED(templateList);
        dialog.accept();
    });
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    if (dialog.exec() != QDialog::Accepted) return;

    const QListWidgetItem *chosen = templateList->currentItem();
    const QString templateId = chosen ? chosen->data(Qt::UserRole).toString()
                                      : QStringLiteral("starter");
    QString error;
    if (!createProjectIn(folderEdit->text(), nameEdit->text().trimmed(), templateId, &error)) {
        QMessageBox box(this);
        box.setIcon(QMessageBox::Warning);
        box.setWindowTitle(QStringLiteral("Could Not Create the Project"));
        box.setText(error.section(QLatin1Char('\n'), 0, 0));
        const QString rest = error.section(QLatin1Char('\n'), 1);
        if (!rest.isEmpty()) box.setInformativeText(rest);
        box.exec();
    }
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
    saveWindowState();
    event->accept();
}

void MainWindow::loadWindowState() {
    QSettings s;
    const QByteArray geometry = s.value(QStringLiteral("window/geometry")).toByteArray();
    if (!geometry.isEmpty() && restoreGeometry(geometry)) {
        const QByteArray state = s.value(QStringLiteral("window/state")).toByteArray();
        if (!state.isEmpty()) restoreState(state);
        return;
    }
    resize(1360, 830);
}

void MainWindow::saveWindowState() {
    QSettings s;
    s.setValue(QStringLiteral("window/geometry"), saveGeometry());
    s.setValue(QStringLiteral("window/state"), saveState());
    s.sync();
}

void MainWindow::applyRuntimeOverride() {
    if (!m_workspace) return;
    const AppSettings settings = loadAppSettings();
    m_workspace->setRuntimeOverride(settings.runtimePath);
}

void MainWindow::setColourBlindSafe(bool enabled, bool announce) {
    Theme::setColourBlindSafe(enabled);
    if (m_colourBlindAction) {
        QSignalBlocker block(m_colourBlindAction);
        m_colourBlindAction->setChecked(enabled);
    }
    if (auto *app = qobject_cast<QApplication *>(QCoreApplication::instance())) Theme::apply(*app);
    if (m_workspace) m_workspace->update();
    AppSettings settings = loadAppSettings();
    settings.colourBlindSafe = enabled;
    saveAppSettings(settings);
    if (announce && m_project.isOpen() && m_workspace)
        m_workspace->logPanel()->addInfo(enabled
                                             ? QStringLiteral("Palette: colour-blind-safe colours on")
                                             : QStringLiteral("Palette: standard colours"));
}

void MainWindow::showFind() {
    if (m_project.isOpen() && m_workspace) m_workspace->showFindReplace(false);
}

void MainWindow::showReplace() {
    if (m_project.isOpen() && m_workspace) m_workspace->showFindReplace(true);
}

void MainWindow::saveLogToFile() {
    if (!m_project.isOpen() || !m_workspace) return;
    const QString suggested = QDir(m_project.rootPath).filePath(QStringLiteral("bravoge.log"));
    const QString path = QFileDialog::getSaveFileName(
        this, QStringLiteral("Save Log"), suggested,
        QStringLiteral("Log files (*.log *.txt);;All files (*)"));
    if (path.isEmpty()) return;
    QString error;
    if (m_workspace->saveLogToFile(path, &error)) {
        m_workspace->logPanel()->addInfo(
            QStringLiteral("Log saved to %1").arg(QDir::toNativeSeparators(path)));
        statusBar()->showMessage(QStringLiteral("Log saved"), 4000);
    } else {
        QMessageBox::warning(this, QStringLiteral("Could Not Save the Log"), error);
    }
}

void MainWindow::showShortcuts() {
    QDialog dialog(this);
    dialog.setWindowTitle(QStringLiteral("Keyboard Shortcuts"));
    dialog.setObjectName(QStringLiteral("shortcutsDialog"));
    dialog.setMinimumSize(520, 480);
    auto *layout = new QVBoxLayout(&dialog);
    auto *heading = new QLabel(QStringLiteral("Everything works from the keyboard."), &dialog);
    heading->setProperty("role", "h2");
    layout->addWidget(heading);
    auto *list = new QPlainTextEdit(&dialog);
    list->setObjectName(QStringLiteral("shortcutsList"));
    list->setReadOnly(true);
    list->setFont(Theme::monoFont());
    list->setAccessibleName(QStringLiteral("Keyboard shortcuts"));
    const struct {
        const char *keys;
        const char *what;
    } rows[] = {
        {"Ctrl+N", "New Game"},
        {"Ctrl+O", "Open Project"},
        {"Ctrl+S", "Save"},
        {"Ctrl+E", "Export .brv"},
        {"F5", "Run Preview (save, then start Bravo)"},
        {"Shift+F5", "Stop Preview"},
        {"Ctrl+F", "Find in the script"},
        {"Ctrl+H", "Replace in the script"},
        {"Ctrl+Z / Ctrl+Y", "Undo / Redo in the script"},
        {"Ctrl+/", "Comment or uncomment the current lines"},
        {"Tab / Shift+Tab", "Indent / outdent selection in the script"},
        {"Enter", "New line with indentation; expands { }"},
        {"F1", "This keyboard shortcut list"},
        {"Left / Right / Up / Down", "Move between tool rail buttons, fields, lists and tree items"},
        {"Space / Enter", "Activate the focused button, tool, list row or problem"},
        {"Tab", "Move focus to the next control"},
        {"Alt+letter", "Open a menu or pick a menu item by its underlined letter"},
        {"Ctrl+C in Problems", "Copy the selected problem"},
        {"Ctrl+A / Ctrl+C in Log", "Select and copy log lines"},
        {"Ctrl+Q / Alt+F4", "Exit (asks to save unsaved work)"},
        {"Ctrl+= / Ctrl+-", "Zoom the Code editor text"},
    };
    QString text;
    for (const auto &r : rows)
        text += QString::fromLatin1(r.keys).leftJustified(26) + QString::fromLatin1(r.what) + QLatin1Char('\n');
    list->setPlainText(text);
    layout->addWidget(list, 1);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Close, &dialog);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    layout->addWidget(buttons);
    dialog.exec();
}

void MainWindow::showSettings() {
    AppSettings settings = loadAppSettings();
    QDialog dialog(this);
    dialog.setWindowTitle(QStringLiteral("BravoGE Settings"));
    dialog.setObjectName(QStringLiteral("settingsDialog"));
    dialog.setMinimumWidth(560);
    auto *layout = new QVBoxLayout(&dialog);
    auto *form = new QFormLayout;
    auto *runtimeRow = new QWidget(&dialog);
    auto *runtimeLayout = new QHBoxLayout(runtimeRow);
    runtimeLayout->setContentsMargins(0, 0, 0, 0);
    auto *runtimeEdit = new QLineEdit(settings.runtimePath, runtimeRow);
    runtimeEdit->setObjectName(QStringLiteral("settingsRuntimePath"));
    runtimeEdit->setPlaceholderText(QStringLiteral("Automatic search (BRAVO_RUNTIME, next to BravoGE, %ProgramFiles%/Bravo, PATH)"));
    runtimeEdit->setAccessibleName(QStringLiteral("Bravo runtime path"));
    auto *runtimeBrowse = new QPushButton(QStringLiteral("Browse..."), runtimeRow);
    runtimeBrowse->setObjectName(QStringLiteral("settingsRuntimeBrowse"));
    runtimeLayout->addWidget(runtimeEdit, 1);
    runtimeLayout->addWidget(runtimeBrowse);
    form->addRow(QStringLiteral("Bravo runtime (bravo.exe):"), runtimeRow);
    auto *scaleCombo = new QComboBox(&dialog);
    scaleCombo->setObjectName(QStringLiteral("settingsScale"));
    scaleCombo->addItem(QStringLiteral("100%"), 100);
    scaleCombo->addItem(QStringLiteral("125%"), 125);
    scaleCombo->addItem(QStringLiteral("150%"), 150);
    const int scaleIndex = scaleCombo->findData(settings.uiScalePercent);
    scaleCombo->setCurrentIndex(scaleIndex >= 0 ? scaleIndex : 0);
    form->addRow(QStringLiteral("Interface scale:"), scaleCombo);
    auto *cbBox = new QCheckBox(QStringLiteral("Colour-blind-safe palette (blue / yellow / orange)"), &dialog);
    cbBox->setObjectName(QStringLiteral("settingsColourBlind"));
    cbBox->setChecked(settings.colourBlindSafe);
    form->addRow(QString(), cbBox);
    auto *scaleNote = new QLabel(QStringLiteral(
        "The interface scale takes effect the next time BravoGE starts."), &dialog);
    scaleNote->setProperty("muted", true);
    form->addRow(QString(), scaleNote);
    layout->addLayout(form);
    auto *reportButton = new QPushButton(QStringLiteral("Show Contrast Report..."), &dialog);
    reportButton->setObjectName(QStringLiteral("settingsContrastReport"));
    layout->addWidget(reportButton, 0, Qt::AlignLeft);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    layout->addWidget(buttons);
    connect(runtimeBrowse, &QPushButton::clicked, &dialog, [&dialog, runtimeEdit] {
        const QString path = QFileDialog::getOpenFileName(
            &dialog, QStringLiteral("Choose bravo.exe"), runtimeEdit->text(),
            QStringLiteral("Bravo runtime (bravo.exe bravo);;Executables (*.exe);;All files (*)"));
        if (!path.isEmpty()) runtimeEdit->setText(QDir::toNativeSeparators(path));
    });
    connect(reportButton, &QPushButton::clicked, &dialog, [this, cbBox, &dialog] {
        const bool previous = Theme::colourBlindSafe();
        Theme::setColourBlindSafe(cbBox->isChecked());
        QString report = contrastReport(cbBox->isChecked());
        Theme::setColourBlindSafe(previous);
        QDialog reportDialog(&dialog);
        reportDialog.setWindowTitle(QStringLiteral("Contrast Report"));
        reportDialog.setObjectName(QStringLiteral("contrastDialog"));
        auto *rl = new QVBoxLayout(&reportDialog);
        auto *view = new QPlainTextEdit(&reportDialog);
        view->setObjectName(QStringLiteral("contrastReportText"));
        view->setReadOnly(true);
        view->setFont(Theme::monoFont());
        view->setPlainText(report);
        rl->addWidget(view);
        auto *bb = new QDialogButtonBox(QDialogButtonBox::Close, &reportDialog);
        connect(bb, &QDialogButtonBox::rejected, &reportDialog, &QDialog::reject);
        rl->addWidget(bb);
        reportDialog.exec();
    });
    connect(buttons, &QDialogButtonBox::accepted, &dialog, [&dialog, &scaleCombo, &runtimeEdit, &cbBox] {
        Q_UNUSED(scaleCombo);
        Q_UNUSED(runtimeEdit);
        Q_UNUSED(cbBox);
        dialog.accept();
    });
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    if (dialog.exec() != QDialog::Accepted) return;

    const AppSettings before = loadAppSettings();
    AppSettings updated;
    updated.runtimePath = runtimeEdit->text().trimmed();
    updated.uiScalePercent = scaleCombo->currentData().toInt();
    updated.colourBlindSafe = cbBox->isChecked();
    saveAppSettings(updated);
    applyRuntimeOverride();
    if (updated.colourBlindSafe != before.colourBlindSafe)
        setColourBlindSafe(updated.colourBlindSafe);
    if (updated.uiScalePercent != before.uiScalePercent) {
        QMessageBox::information(
            this, QStringLiteral("Interface Scale"),
            QStringLiteral("The %1% interface scale is saved. Restart BravoGE to use it.")
                .arg(updated.uiScalePercent));
    }
    if (m_project.isOpen() && m_workspace)
        m_workspace->logPanel()->addInfo(
            QStringLiteral("Settings saved (runtime: %1, scale: %2%, colour-blind-safe: %3)")
                .arg(updated.runtimePath.isEmpty() ? QStringLiteral("automatic") : updated.runtimePath)
                .arg(updated.uiScalePercent)
                .arg(updated.colourBlindSafe ? QStringLiteral("on") : QStringLiteral("off")));
}

void MainWindow::showContrastReport() {
    QDialog dialog(this);
    dialog.setWindowTitle(QStringLiteral("Contrast Report"));
    dialog.setObjectName(QStringLiteral("contrastDialog"));
    dialog.setMinimumSize(560, 300);
    auto *layout = new QVBoxLayout(&dialog);
    auto *view = new QPlainTextEdit(&dialog);
    view->setObjectName(QStringLiteral("contrastReportText"));
    view->setReadOnly(true);
    view->setFont(Theme::monoFont());
    view->setPlainText(contrastReport(Theme::colourBlindSafe()));
    layout->addWidget(view, 1);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Close, &dialog);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    layout->addWidget(buttons);
    dialog.exec();
}

int MainWindow::pollExternalFiles() {
    if (!m_project.isOpen() || !m_workspace) return 0;
    const QStringList diff = m_workspace->checkExternalChanges();
    if (diff.isEmpty()) return 0;
    const QString summary = diff.join(QStringLiteral(", "));
    if (!m_dirty) {
        const ProjectStore::Result reloaded = ProjectStore::open(m_project.rootPath);
        if (reloaded.ok) {
            const QString note = QStringLiteral("Files changed on disk (%1) - reloaded").arg(summary);
            setProject(reloaded.project);
            if (m_workspace) m_workspace->logPanel()->addInfo(note);
            statusBar()->showMessage(note, 4000);
            return diff.size();
        }
        m_workspace->logPanel()->addError(
            QStringLiteral("Files changed on disk (%1), but the project no longer opens: %2")
                .arg(summary, reloaded.error));
        return diff.size();
    }
    if (!m_externalWarningShown) {
        m_externalWarningShown = true;
        const QString note = QStringLiteral(
            "Files changed on disk (%1) while you have unsaved work. Saving will overwrite them; "
            "close the project to reload from disk.").arg(summary);
        m_workspace->logPanel()->addInfo(note);
        statusBar()->showMessage(QStringLiteral("Files changed on disk - save to overwrite or reopen"), 6000);
    }
    return diff.size();
}

void MainWindow::showPendingCrashReport() {
    QString report;
    if (!takePendingCrash(&report)) return;
    QMessageBox box(this);
    box.setIcon(QMessageBox::Warning);
    box.setWindowTitle(QStringLiteral("BravoGE Closed Unexpectedly"));
    box.setText(QStringLiteral("The previous BravoGE session ended unexpectedly."));
    box.setInformativeText(QStringLiteral("A short crash report is shown below. Nothing was sent anywhere: save or copy it "
        "if you want to report the problem.\n\n") + report.left(1500));
    box.setDetailedText(report);
    auto *save = box.addButton(QStringLiteral("Save Report..."), QMessageBox::ActionRole);
    auto *copy = box.addButton(QStringLiteral("Copy Report"), QMessageBox::ActionRole);
    box.addButton(QMessageBox::Close);
    box.exec();
    if (box.clickedButton() == save) {
        const QString path = QFileDialog::getSaveFileName(
            this, QStringLiteral("Save Crash Report"),
            QDir(QDir::homePath()).filePath(QStringLiteral("bravoge-crash-report.txt")),
            QStringLiteral("Text files (*.txt);;All files (*)"));
        if (!path.isEmpty()) {
            QSaveFile f(path);
            if (f.open(QIODevice::WriteOnly)) {
                f.write(report.toUtf8());
                if (!f.commit())
                    QMessageBox::warning(this, QStringLiteral("Could Not Save the Report"),
                                         QStringLiteral("Cannot write %1.").arg(path));
            }
        }
    } else if (box.clickedButton() == copy) {
        QApplication::clipboard()->setText(report);
    }
}

} // namespace bravoge
