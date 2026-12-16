#include "ui/main_window.h"

#include "core/format.h"
#include "core/runtime.h"
#include "ui/editor.h"
#include "ui/highlighter.h"
#include "ui/theme.h"

#include <QAction>
#include <QCheckBox>
#include <QCloseEvent>
#include <QCoreApplication>
#include <QDir>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QMimeData>
#include <QPlainTextEdit>
#include <QProcess>
#include <QProcessEnvironment>
#include <QPushButton>
#include <QSaveFile>
#include <QSettings>
#include <QSignalBlocker>
#include <QSplitter>
#include <QStatusBar>
#include <QTabWidget>
#include <QTemporaryDir>
#include <QTextBlock>
#include <QTextBrowser>
#include <QTextCursor>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>

namespace easycode {

MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent) {
    setObjectName(QStringLiteral("mainWindow"));
    setWindowTitle(baseTitle());
    resize(1120, 760);
    setMinimumSize(860, 560);
    setAcceptDrops(true);

    m_lintTimer = new QTimer(this);
    m_lintTimer->setSingleShot(true);
    connect(m_lintTimer, &QTimer::timeout, this, &MainWindow::lintNow);

    buildActions();
    buildFindDialog();
    buildSettingsDialog();
    buildMenus();

    m_recent = QSettings().value(QStringLiteral("recentFiles")).toStringList();
    updateRecentMenu();

    auto *central = new QWidget(this);
    auto *outer = new QVBoxLayout(central);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(0);
    outer->addWidget(buildTopBar());

    auto *mainSplit = new QSplitter(Qt::Horizontal, central);
    mainSplit->setObjectName(QStringLiteral("mainSplitter"));
    mainSplit->setChildrenCollapsible(false);
    mainSplit->addWidget(buildReferencePanel());

    auto *rightSplit = new QSplitter(Qt::Vertical, mainSplit);
    rightSplit->setObjectName(QStringLiteral("rightSplitter"));
    rightSplit->setChildrenCollapsible(false);

    m_tabs = new QTabWidget(rightSplit);
    m_tabs->setObjectName(QStringLiteral("tabs"));
    m_tabs->setTabsClosable(true);
    m_tabs->setDocumentMode(true);
    m_tabs->setMovable(false);
    m_tabs->setElideMode(Qt::ElideRight);
    connect(m_tabs, &QTabWidget::currentChanged, this, &MainWindow::onCurrentChanged);
    connect(m_tabs, &QTabWidget::tabCloseRequested, this, [this](int index) { closeTab(index); });
    rightSplit->addWidget(m_tabs);
    rightSplit->addWidget(buildBottomPanel());
    rightSplit->setStretchFactor(0, 4);
    rightSplit->setStretchFactor(1, 1);
    rightSplit->setSizes({520, 190});

    mainSplit->addWidget(rightSplit);
    mainSplit->setStretchFactor(0, 0);
    mainSplit->setStretchFactor(1, 1);
    mainSplit->setSizes({250, 900});
    outer->addWidget(mainSplit, 1);
    setCentralWidget(central);

    buildStatusBar();

    const QByteArray geometry = QSettings().value(QStringLiteral("window/geometry")).toByteArray();
    if (!geometry.isEmpty()) restoreGeometry(geometry);

    newFile();
    updateRuntimeLabel();
}

MainWindow::~MainWindow() = default;

QString MainWindow::baseTitle() {
    return QStringLiteral("Easy-Code \u2014 A Moron Bytes Game Studio Product");
}

// ---------------------------------------------------------------------- UI

QWidget *MainWindow::buildTopBar() {
    auto *bar = new QFrame;
    bar->setObjectName(QStringLiteral("topBar"));
    bar->setProperty("role", "bar");
    auto *row = new QHBoxLayout(bar);
    row->setContentsMargins(12, 8, 12, 8);
    row->setSpacing(8);

    auto *brand = new QLabel(QStringLiteral("EASY-CODE"));
    brand->setProperty("role", "brand");
    row->addWidget(brand);
    auto *product = new QLabel(QStringLiteral("A Moron Bytes Game Studio Product"));
    product->setProperty("role", "product");
    row->addWidget(product);
    row->addSpacing(10);

    auto addButton = [&](const QString &text, const QString &name, QAction *action,
                         const QString &tip) {
        auto *button = new QPushButton(text);
        button->setObjectName(name);
        button->setToolTip(tip);
        button->setAccessibleName(tip);
        button->setAutoDefault(false);
        connect(button, &QPushButton::clicked, action, &QAction::trigger);
        row->addWidget(button);
        return button;
    };
    auto addSeparator = [&]() {
        auto *line = new QFrame;
        line->setFixedSize(1, 22);
        line->setStyleSheet(QStringLiteral("background:#2E3542;"));
        row->addSpacing(2);
        row->addWidget(line);
        row->addSpacing(2);
    };

    addButton(QStringLiteral("New"), QStringLiteral("newButton"), m_newAction,
              QStringLiteral("New script (Ctrl+N)"));
    addButton(QStringLiteral("Open"), QStringLiteral("openButton"), m_openAction,
              QStringLiteral("Open script (Ctrl+O)"));
    addButton(QStringLiteral("Save"), QStringLiteral("saveButton"), m_saveAction,
              QStringLiteral("Save script (Ctrl+S)"));
    addSeparator();
    addButton(QStringLiteral("Check"), QStringLiteral("checkButton"), m_checkAction,
              QStringLiteral("Check with the real Bravo runtime (F7)"));
    QPushButton *run = addButton(QStringLiteral("Run"), QStringLiteral("runButton"), m_runAction,
                                 QStringLiteral("Run in the Bravo runtime (F5)"));
    run->setProperty("role", "primary");
    addSeparator();
    addButton(QStringLiteral("Format"), QStringLiteral("formatButton"), m_formatAction,
              QStringLiteral("Format document (Ctrl+Shift+F)"));
    row->addStretch(1);
    addButton(QStringLiteral("Find"), QStringLiteral("findButton"), m_findAction,
              QStringLiteral("Find and replace (Ctrl+F)"));
    addButton(QStringLiteral("Settings"), QStringLiteral("settingsButton"), m_settingsAction,
              QStringLiteral("Bravo runtime path"));
    return bar;
}

QWidget *MainWindow::buildReferencePanel() {
    auto *panel = new QFrame;
    panel->setObjectName(QStringLiteral("referencePanel"));
    panel->setProperty("role", "panel");
    panel->setMinimumWidth(210);
    auto *layout = new QVBoxLayout(panel);
    layout->setContentsMargins(10, 10, 10, 10);
    layout->setSpacing(8);

    auto *title = new QLabel(QStringLiteral("EASYSCRIPT REFERENCE"));
    title->setProperty("role", "kicker");
    layout->addWidget(title);

    m_reference = new QTextBrowser(panel);
    m_reference->setObjectName(QStringLiteral("referenceView"));
    m_reference->setOpenLinks(false);
    m_reference->setHtml(referenceHtml());
    layout->addWidget(m_reference, 1);
    return panel;
}

QWidget *MainWindow::buildBottomPanel() {
    m_bottomTabs = new QTabWidget;
    m_bottomTabs->setObjectName(QStringLiteral("bottomTabs"));
    m_bottomTabs->setDocumentMode(true);

    auto *problemsPage = new QWidget;
    auto *problemsLayout = new QVBoxLayout(problemsPage);
    problemsLayout->setContentsMargins(8, 8, 8, 8);
    problemsLayout->setSpacing(6);
    m_problemsSummary = new QLabel(QStringLiteral("No file open."));
    m_problemsSummary->setObjectName(QStringLiteral("problemsSummary"));
    m_problemsSummary->setProperty("muted", true);
    problemsLayout->addWidget(m_problemsSummary);

    m_problems = new QListWidget(problemsPage);
    m_problems->setObjectName(QStringLiteral("problemList"));
    m_problems->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_problems->setWordWrap(true);
    m_problems->setAccessibleName(QStringLiteral("Problems"));
    connect(m_problems, &QListWidget::itemClicked, this,
            [this](QListWidgetItem *item) { activateProblem(m_problems->row(item)); });
    connect(m_problems, &QListWidget::itemActivated, this,
            [this](QListWidgetItem *item) { activateProblem(m_problems->row(item)); });
    problemsLayout->addWidget(m_problems, 1);
    m_bottomTabs->addTab(problemsPage, QStringLiteral("PROBLEMS"));

    m_output = new QPlainTextEdit;
    m_output->setObjectName(QStringLiteral("outputView"));
    m_output->setReadOnly(true);
    m_output->setFont(Theme::monoFont());
    m_output->setLineWrapMode(QPlainTextEdit::NoWrap);
    m_output->setMaximumBlockCount(4000);
    m_output->setAccessibleName(QStringLiteral("Output"));
    m_output->setPlaceholderText(QStringLiteral("Check (F7) and Run (F5) output appears here."));
    m_bottomTabs->addTab(m_output, QStringLiteral("OUTPUT"));
    m_bottomTabs->setCurrentIndex(0);
    return m_bottomTabs;
}

void MainWindow::buildStatusBar() {
    m_runtimeLabel = new QLabel;
    m_runtimeLabel->setObjectName(QStringLiteral("runtimeLabel"));
    m_problemLabel = new QLabel(QStringLiteral("No problems"));
    m_problemLabel->setObjectName(QStringLiteral("problemLabel"));
    m_positionLabel = new QLabel(QStringLiteral("Ln -, Col -"));
    m_positionLabel->setObjectName(QStringLiteral("positionLabel"));
    statusBar()->addWidget(m_runtimeLabel, 1);
    statusBar()->addPermanentWidget(m_problemLabel);
    statusBar()->addPermanentWidget(m_positionLabel);
}

void MainWindow::buildActions() {
    auto *lastDir = new QSettings(this);
    Q_UNUSED(lastDir);

    m_newAction = new QAction(QStringLiteral("&New"), this);
    m_newAction->setShortcut(QKeySequence::New);
    connect(m_newAction, &QAction::triggered, this, [this]() { newFile(); });

    m_openAction = new QAction(QStringLiteral("&Open..."), this);
    m_openAction->setShortcut(QKeySequence::Open);
    connect(m_openAction, &QAction::triggered, this, [this]() {
        QSettings settings;
        QString dir = settings.value(QStringLiteral("lastDir")).toString();
        if (dir.isEmpty()) dir = QDir::homePath();
        const QString path = QFileDialog::getOpenFileName(
            this, QStringLiteral("Open EasyScript"), dir,
            QStringLiteral("EasyScript (*.es);;All files (*)"));
        if (path.isEmpty()) return;
        settings.setValue(QStringLiteral("lastDir"), QFileInfo(path).absolutePath());
        openPath(path, true);
    });

    m_saveAction = new QAction(QStringLiteral("&Save"), this);
    m_saveAction->setShortcut(QKeySequence::Save);
    connect(m_saveAction, &QAction::triggered, this, [this]() { saveCurrent(); });

    m_saveAsAction = new QAction(QStringLiteral("Save &As..."), this);
    m_saveAsAction->setShortcut(QKeySequence::SaveAs);
    connect(m_saveAsAction, &QAction::triggered, this, [this]() { saveDocumentIndex(currentIndex(), true); });

    m_closeTabAction = new QAction(QStringLiteral("&Close Tab"), this);
    m_closeTabAction->setShortcut(QKeySequence::Close);
    connect(m_closeTabAction, &QAction::triggered, this, [this]() { closeCurrentTab(); });

    m_exitAction = new QAction(QStringLiteral("E&xit"), this);
    m_exitAction->setShortcut(QKeySequence::Quit);
    connect(m_exitAction, &QAction::triggered, this, &QWidget::close);

    m_findAction = new QAction(QStringLiteral("&Find..."), this);
    m_findAction->setShortcut(QKeySequence::Find);
    connect(m_findAction, &QAction::triggered, this, &MainWindow::showFindDialog);

    m_findNextAction = new QAction(QStringLiteral("Find &Next"), this);
    m_findNextAction->setShortcut(QKeySequence(Qt::Key_F3));
    connect(m_findNextAction, &QAction::triggered, this, [this]() { findFromDialog(false); });

    m_findPrevAction = new QAction(QStringLiteral("Find &Previous"), this);
    m_findPrevAction->setShortcut(QKeySequence(Qt::SHIFT | Qt::Key_F3));
    connect(m_findPrevAction, &QAction::triggered, this, [this]() { findFromDialog(true); });

    m_replaceAction = new QAction(QStringLiteral("&Replace..."), this);
    m_replaceAction->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_H));
    connect(m_replaceAction, &QAction::triggered, this, &MainWindow::showFinderReplace);

    m_formatAction = new QAction(QStringLiteral("For&mat Document"), this);
    m_formatAction->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_F));
    connect(m_formatAction, &QAction::triggered, this, [this]() { formatCurrent(); });

    m_checkAction = new QAction(QStringLiteral("&Check"), this);
    m_checkAction->setShortcut(QKeySequence(Qt::Key_F7));
    connect(m_checkAction, &QAction::triggered, this, [this]() { checkCurrent(); });

    m_runAction = new QAction(QStringLiteral("&Run"), this);
    m_runAction->setShortcut(QKeySequence(Qt::Key_F5));
    connect(m_runAction, &QAction::triggered, this, [this]() { runCurrent(); });

    m_settingsAction = new QAction(QStringLiteral("&Settings..."), this);
    connect(m_settingsAction, &QAction::triggered, this, &MainWindow::showSettingsDialog);

    m_shortcutsAction = new QAction(QStringLiteral("&Keyboard Shortcuts"), this);
    m_shortcutsAction->setShortcut(QKeySequence(Qt::Key_F1));
    connect(m_shortcutsAction, &QAction::triggered, this, &MainWindow::showShortcuts);

    m_aboutAction = new QAction(QStringLiteral("&About Easy-Code"), this);
    connect(m_aboutAction, &QAction::triggered, this, &MainWindow::showAbout);
}

void MainWindow::buildMenus() {
    QMenu *fileMenu = menuBar()->addMenu(QStringLiteral("&File"));
    fileMenu->addAction(m_newAction);
    fileMenu->addAction(m_openAction);
    m_recentMenu = fileMenu->addMenu(QStringLiteral("Open &Recent"));
    fileMenu->addSeparator();
    fileMenu->addAction(m_saveAction);
    fileMenu->addAction(m_saveAsAction);
    fileMenu->addSeparator();
    fileMenu->addAction(m_closeTabAction);
    fileMenu->addAction(m_exitAction);

    QMenu *editMenu = menuBar()->addMenu(QStringLiteral("&Edit"));
    QAction *undo = editMenu->addAction(QStringLiteral("&Undo"));
    undo->setShortcut(QKeySequence::Undo);
    connect(undo, &QAction::triggered, this, [this]() {
        if (CodeEditor *e = currentEditor()) e->undo();
    });
    QAction *redo = editMenu->addAction(QStringLiteral("&Redo"));
    redo->setShortcut(QKeySequence::Redo);
    connect(redo, &QAction::triggered, this, [this]() {
        if (CodeEditor *e = currentEditor()) e->redo();
    });
    editMenu->addSeparator();
    QAction *cut = editMenu->addAction(QStringLiteral("Cu&t"));
    cut->setShortcut(QKeySequence::Cut);
    connect(cut, &QAction::triggered, this, [this]() {
        if (CodeEditor *e = currentEditor()) e->cut();
    });
    QAction *copy = editMenu->addAction(QStringLiteral("&Copy"));
    copy->setShortcut(QKeySequence::Copy);
    connect(copy, &QAction::triggered, this, [this]() {
        if (CodeEditor *e = currentEditor()) e->copy();
    });
    QAction *paste = editMenu->addAction(QStringLiteral("&Paste"));
    paste->setShortcut(QKeySequence::Paste);
    connect(paste, &QAction::triggered, this, [this]() {
        if (CodeEditor *e = currentEditor()) e->paste();
    });
    QAction *selectAll = editMenu->addAction(QStringLiteral("Select &All"));
    selectAll->setShortcut(QKeySequence::SelectAll);
    connect(selectAll, &QAction::triggered, this, [this]() {
        if (CodeEditor *e = currentEditor()) e->selectAll();
    });
    editMenu->addSeparator();
    editMenu->addAction(m_findAction);
    editMenu->addAction(m_findNextAction);
    editMenu->addAction(m_findPrevAction);
    editMenu->addAction(m_replaceAction);
    editMenu->addSeparator();
    editMenu->addAction(m_formatAction);

    QMenu *runMenu = menuBar()->addMenu(QStringLiteral("&Run"));
    runMenu->addAction(m_checkAction);
    runMenu->addAction(m_runAction);

    QMenu *helpMenu = menuBar()->addMenu(QStringLiteral("&Help"));
    helpMenu->addAction(m_shortcutsAction);
    helpMenu->addAction(m_aboutAction);
}

void MainWindow::buildFindDialog() {
    m_findDialog = new QDialog(this);
    m_findDialog->setObjectName(QStringLiteral("findDialog"));
    m_findDialog->setWindowTitle(QStringLiteral("Find and Replace"));
    m_findDialog->setModal(false);
    m_findDialog->resize(460, 210);
    auto *grid = new QGridLayout(m_findDialog);
    grid->setContentsMargins(14, 14, 14, 14);
    grid->setHorizontalSpacing(10);
    grid->setVerticalSpacing(8);

    auto *findLabel = new QLabel(QStringLiteral("Fi&nd:"));
    m_findEdit = new QLineEdit;
    m_findEdit->setObjectName(QStringLiteral("findEdit"));
    findLabel->setBuddy(m_findEdit);
    grid->addWidget(findLabel, 0, 0);
    grid->addWidget(m_findEdit, 0, 1);

    auto *replaceLabel = new QLabel(QStringLiteral("&Replace with:"));
    m_replaceEdit = new QLineEdit;
    m_replaceEdit->setObjectName(QStringLiteral("replaceEdit"));
    replaceLabel->setBuddy(m_replaceEdit);
    grid->addWidget(replaceLabel, 1, 0);
    grid->addWidget(m_replaceEdit, 1, 1);

    m_matchCase = new QCheckBox(QStringLiteral("Match &case"));
    m_matchCase->setObjectName(QStringLiteral("matchCaseCheck"));
    grid->addWidget(m_matchCase, 2, 1);

    auto *buttons = new QHBoxLayout;
    auto *findNext = new QPushButton(QStringLiteral("Find Next"));
    findNext->setObjectName(QStringLiteral("findNextButton"));
    findNext->setAutoDefault(false);
    auto *findPrev = new QPushButton(QStringLiteral("Find Previous"));
    findPrev->setObjectName(QStringLiteral("findPrevButton"));
    findPrev->setAutoDefault(false);
    auto *replaceAll = new QPushButton(QStringLiteral("Replace All"));
    replaceAll->setObjectName(QStringLiteral("replaceAllButton"));
    replaceAll->setAutoDefault(false);
    auto *close = new QPushButton(QStringLiteral("Close"));
    close->setObjectName(QStringLiteral("closeFindButton"));
    close->setAutoDefault(false);
    buttons->addWidget(findNext);
    buttons->addWidget(findPrev);
    buttons->addWidget(replaceAll);
    buttons->addStretch(1);
    buttons->addWidget(close);
    grid->addLayout(buttons, 3, 0, 1, 2);

    m_findStatus = new QLabel;
    m_findStatus->setObjectName(QStringLiteral("findStatusLabel"));
    m_findStatus->setProperty("muted", true);
    grid->addWidget(m_findStatus, 4, 0, 1, 2);

    connect(findNext, &QPushButton::clicked, this, [this]() { findFromDialog(false); });
    connect(findPrev, &QPushButton::clicked, this, [this]() { findFromDialog(true); });
    connect(replaceAll, &QPushButton::clicked, this, [this]() { replaceAllFromDialog(); });
    connect(close, &QPushButton::clicked, m_findDialog, &QDialog::hide);
    connect(m_findEdit, &QLineEdit::returnPressed, this, [this]() { findFromDialog(false); });
    connect(m_replaceEdit, &QLineEdit::returnPressed, this, [this]() { replaceAllFromDialog(); });
}

void MainWindow::buildSettingsDialog() {
    m_settingsDialog = new QDialog(this);
    m_settingsDialog->setObjectName(QStringLiteral("settingsDialog"));
    m_settingsDialog->setWindowTitle(QStringLiteral("Settings"));
    m_settingsDialog->setModal(true);
    m_settingsDialog->resize(580, 210);
    auto *layout = new QVBoxLayout(m_settingsDialog);
    layout->setContentsMargins(16, 16, 16, 16);
    layout->setSpacing(10);

    auto *title = new QLabel(QStringLiteral("BRAVO RUNTIME"));
    title->setProperty("role", "kicker");
    layout->addWidget(title);

    auto *note = new QLabel(QStringLiteral(
        "Check (F7) and Run (F5) start the real Bravo runtime (bravo.exe). "
        "Easy-Code looks for it in this order: BRAVO_RUNTIME, BRAVO_EXE, this saved path, "
        "next to EasyCode.exe, the standard Bravo install folders and PATH."));
    note->setProperty("muted", true);
    note->setWordWrap(true);
    layout->addWidget(note);

    auto *row = new QHBoxLayout;
    m_runtimePathEdit = new QLineEdit;
    m_runtimePathEdit->setObjectName(QStringLiteral("runtimePathEdit"));
    m_runtimePathEdit->setPlaceholderText(QStringLiteral("Path to bravo.exe (optional)"));
    row->addWidget(m_runtimePathEdit, 1);
    auto *browse = new QPushButton(QStringLiteral("Browse..."));
    browse->setObjectName(QStringLiteral("runtimePathBrowse"));
    browse->setAutoDefault(false);
    row->addWidget(browse);
    layout->addLayout(row);

    auto *buttons = new QHBoxLayout;
    buttons->addStretch(1);
    auto *cancel = new QPushButton(QStringLiteral("Cancel"));
    cancel->setObjectName(QStringLiteral("settingsCancelButton"));
    cancel->setAutoDefault(false);
    auto *ok = new QPushButton(QStringLiteral("OK"));
    ok->setObjectName(QStringLiteral("settingsOkButton"));
    ok->setProperty("role", "primary");
    ok->setAutoDefault(false);
    ok->setDefault(true);
    buttons->addWidget(cancel);
    buttons->addWidget(ok);
    layout->addStretch(1);
    layout->addLayout(buttons);

    connect(browse, &QPushButton::clicked, this, [this]() {
        QSettings settings;
        QString dir = settings.value(QStringLiteral("lastDir")).toString();
        if (dir.isEmpty()) dir = QDir::homePath();
        const QString path = QFileDialog::getOpenFileName(
            this, QStringLiteral("Locate bravo.exe"), dir,
            QStringLiteral("Bravo runtime (bravo.exe Bravo.exe);;Programs (*.exe);;All files (*)"));
        if (!path.isEmpty()) m_runtimePathEdit->setText(QDir::toNativeSeparators(path));
    });
    connect(cancel, &QPushButton::clicked, m_settingsDialog, &QDialog::reject);
    connect(ok, &QPushButton::clicked, this, [this]() { applySettingsFromDialog(); });
}

void MainWindow::applySettingsFromDialog() {
    const QString path = m_runtimePathEdit->text().trimmed();
    QSettings().setValue(QStringLiteral("runtime/path"), path);
    m_settingsDialog->accept();
    updateRuntimeLabel();
    appendOutput(path.isEmpty()
                     ? QStringLiteral("Settings saved: runtime path cleared (automatic detection).")
                     : QStringLiteral("Settings saved: runtime path \"%1\".")
                           .arg(QDir::toNativeSeparators(path)));
}

void MainWindow::showFindDialog() {
    if (CodeEditor *editor = currentEditor()) {
        const QString selected = editor->textCursor().selectedText();
        if (!selected.isEmpty() && !selected.contains(QChar::ParagraphSeparator) &&
            !selected.contains(QLatin1Char('\n')))
            m_findEdit->setText(selected);
    }
    m_findDialog->show();
    m_findDialog->raise();
    m_findDialog->activateWindow();
    m_findEdit->setFocus();
    m_findEdit->selectAll();
}

void MainWindow::showFinderReplace() {
    showFindDialog();
    m_replaceEdit->setFocus();
    m_replaceEdit->selectAll();
}

void MainWindow::showSettingsDialog() {
    m_runtimePathEdit->setText(
        QDir::toNativeSeparators(QSettings().value(QStringLiteral("runtime/path")).toString()));
    m_settingsDialog->exec();
}

void MainWindow::showShortcuts() {
    if (!m_shortcutsDialog) {
        m_shortcutsDialog = new QDialog(this);
        m_shortcutsDialog->setObjectName(QStringLiteral("shortcutsDialog"));
        m_shortcutsDialog->setWindowTitle(QStringLiteral("Keyboard Shortcuts"));
        m_shortcutsDialog->setModal(false);
        m_shortcutsDialog->resize(420, 360);
        auto *layout = new QVBoxLayout(m_shortcutsDialog);
        auto *view = new QTextBrowser(m_shortcutsDialog);
        view->setOpenLinks(false);
        view->setPlainText(QStringLiteral(
            "New                   Ctrl+N\n"
            "Open                  Ctrl+O\n"
            "Save                  Ctrl+S\n"
            "Save As               Ctrl+Shift+S\n"
            "Close Tab             Ctrl+W\n"
            "Exit                  Ctrl+Q\n"
            "\n"
            "Undo / Redo           Ctrl+Z / Ctrl+Y\n"
            "Find                  Ctrl+F\n"
            "Find Next / Previous  F3 / Shift+F3\n"
            "Replace               Ctrl+H\n"
            "Format Document       Ctrl+Shift+F\n"
            "\n"
            "Check with bravo.exe  F7\n"
            "Run with bravo.exe    F5\n"
            "\n"
            "Tab / Shift+Tab       indent / outdent selected lines\n"
            "Enter                 keeps indentation, adds 4 spaces after {\n"
            "\n"
            "Keyboard Shortcuts    F1\n"));
        layout->addWidget(view);
        auto *close = new QPushButton(QStringLiteral("Close"));
        close->setAutoDefault(false);
        layout->addWidget(close);
        connect(close, &QPushButton::clicked, m_shortcutsDialog, &QDialog::hide);
    }
    m_shortcutsDialog->show();
    m_shortcutsDialog->raise();
    m_shortcutsDialog->activateWindow();
}

void MainWindow::showAbout() {
    QMessageBox::about(
        this, QStringLiteral("About Easy-Code"),
        QStringLiteral("Easy-Code %1\nA Moron Bytes Game Studio Product\n\n"
                       "EasyScript editor with live lint, Format Document (Ctrl+Shift+F) and "
                       "the real Bravo runtime for Check (F7) and Run (F5).\n\n"
                       "Live lint is a conservative check only; the Bravo runtime decides "
                       "whether a script runs.")
            .arg(QString::fromLatin1(EASYCODE_VERSION)));
}

QString MainWindow::referenceHtml() const {
    auto list = [](const QStringList &names) { return names.join(QStringLiteral(", ")); };
    return QStringLiteral(
               "<html><body style=\"color:#F1EBDD; font-size:12px;\">"
               "<p><b style=\"color:#F2B66D;\">KEYWORDS</b><br>%1</p>"
               "<p><b style=\"color:#F2B66D;\">BUILT-IN FUNCTIONS</b><br>%2</p>"
               "<p><b style=\"color:#F2B66D;\">BUTTON NAMES</b><br>%3</p>"
               "<p><b style=\"color:#F2B66D;\">START</b><br>"
               "let speed = 60<br>"
               "function init() { }<br>"
               "function update(dt) { }<br>"
               "function draw() { clear(0) }</p>"
               "<p><b style=\"color:#F2B66D;\">NOTES</b><br>"
               "ASCII only. Four-space indent. # comments. Double-quoted strings. "
               "The lists above come from the shared EasyScript tables - the same ones "
               "BravoGE and the Bravo runtime check against.</p>"
               "</body></html>")
        .arg(list(easyScriptKeywords()), list(easyScriptBuiltins()), list(easyScriptButtons()));
}

// ------------------------------------------------------------------ documents

QString MainWindow::newFileText() const {
    return QStringLiteral(
        "# EasyScript file. Check with F7, run with F5, format with Ctrl+Shift+F.\n"
        "\n"
        "let score = 0\n"
        "\n"
        "function init() {\n"
        "}\n"
        "\n"
        "function update(dt) {\n"
        "}\n"
        "\n"
        "function draw() {\n"
        "    clear(0)\n"
        "}\n");
}

int MainWindow::currentIndex() const { return m_tabs ? m_tabs->currentIndex() : -1; }

int MainWindow::documentCount() const { return m_docs.size(); }

CodeEditor *MainWindow::currentEditor() const {
    const int idx = currentIndex();
    if (idx < 0 || idx >= m_docs.size()) return nullptr;
    return m_docs.at(idx).editor;
}

QVector<Diagnostic> MainWindow::currentDiagnostics() const {
    const int idx = currentIndex();
    if (idx < 0 || idx >= m_docs.size()) return {};
    return m_docs.at(idx).diagnostics;
}

QString MainWindow::outputText() const { return m_output ? m_output->toPlainText() : QString(); }

QString MainWindow::referenceText() const {
    return m_reference ? m_reference->toPlainText() : QString();
}

int MainWindow::indexOfEditor(CodeEditor *editor) const {
    for (int i = 0; i < m_docs.size(); ++i) {
        if (m_docs.at(i).editor == editor) return i;
    }
    return -1;
}

int MainWindow::addDocument(const QString &text, const QString &path) {
    Document doc;
    doc.editor = new CodeEditor;
    doc.highlighter = new EasyScriptHighlighter(doc.editor->document());
    {
        QSignalBlocker blocker(doc.editor);
        doc.editor->setPlainText(text);
    }
    doc.path = path.isEmpty() ? QString() : QFileInfo(path).absoluteFilePath();
    doc.dirty = false;
    if (doc.path.isEmpty()) {
        for (;;) {
            ++m_untitledCounter;
            const QString candidate = QStringLiteral("untitled-%1.es").arg(m_untitledCounter);
            bool taken = false;
            for (const Document &d : m_docs) {
                if (d.title == candidate) {
                    taken = true;
                    break;
                }
            }
            if (!taken) {
                doc.title = candidate;
                break;
            }
        }
    } else {
        doc.title = QFileInfo(doc.path).fileName();
    }

    CodeEditor *editor = doc.editor;
    const int index = m_docs.size();
    m_docs.append(doc);
    m_tabs->addTab(editor, doc.title);
    updateTabTitle(index);
    connect(editor, &QPlainTextEdit::textChanged, this,
            [this, editor]() { onEditorTextChanged(editor); });
    connect(editor, &QPlainTextEdit::cursorPositionChanged, this, [this, editor]() {
        if (currentEditor() == editor) updatePositionLabel();
    });
    m_tabs->setCurrentIndex(index);
    lintNow();
    return index;
}

bool MainWindow::newFile() {
    const int idx = addDocument(newFileText(), QString());
    if (idx < 0) return false;
    if (CodeEditor *editor = m_docs[idx].editor) editor->setFocus();
    return true;
}

bool MainWindow::openPath(const QString &path, bool interactive) {
    const QFileInfo info(path);
    if (!info.exists() || !info.isFile()) {
        const QString message = QStringLiteral("Could not open \"%1\": file not found.")
                                    .arg(QDir::toNativeSeparators(path));
        appendOutput(message);
        if (interactive) QMessageBox::warning(this, QStringLiteral("Easy-Code"), message);
        return false;
    }
    const QString absolute = info.absoluteFilePath();
    for (int i = 0; i < m_docs.size(); ++i) {
        if (!m_docs.at(i).path.isEmpty() && m_docs.at(i).path == absolute) {
            m_tabs->setCurrentIndex(i);
            return true;
        }
    }
    QFile file(absolute);
    if (!file.open(QIODevice::ReadOnly)) {
        const QString message =
            QStringLiteral("Could not open \"%1\": %2")
                .arg(QDir::toNativeSeparators(absolute), file.errorString());
        appendOutput(message);
        if (interactive) QMessageBox::warning(this, QStringLiteral("Easy-Code"), message);
        return false;
    }
    const QString text = QString::fromUtf8(file.readAll());
    const int idx = addDocument(text, absolute);
    addRecentFile(absolute);
    appendOutput(QStringLiteral("Opened %1").arg(QDir::toNativeSeparators(absolute)));
    return idx >= 0;
}

bool MainWindow::writeDocument(int index, const QString &path) {
    if (index < 0 || index >= m_docs.size()) return false;
    Document &doc = m_docs[index];
    const QString absolute = QFileInfo(path).absoluteFilePath();
    QSaveFile file(absolute);
    if (!file.open(QIODevice::WriteOnly)) {
        const QString message = QStringLiteral("Could not save \"%1\": %2")
                                    .arg(QDir::toNativeSeparators(absolute), file.errorString());
        appendOutput(message);
        return false;
    }
    file.write(doc.editor->toPlainText().toUtf8());
    if (!file.commit()) {
        const QString message = QStringLiteral("Could not save \"%1\": %2")
                                    .arg(QDir::toNativeSeparators(absolute), file.errorString());
        appendOutput(message);
        return false;
    }
    doc.path = absolute;
    doc.title = QFileInfo(absolute).fileName();
    doc.dirty = false;
    updateTabTitle(index);
    addRecentFile(absolute);
    QSettings().setValue(QStringLiteral("lastDir"), QFileInfo(absolute).absolutePath());
    appendOutput(QStringLiteral("Saved %1").arg(QDir::toNativeSeparators(absolute)));
    statusBar()->showMessage(QStringLiteral("Saved %1").arg(doc.title), 2500);
    return true;
}

bool MainWindow::saveDocumentIndex(int index, bool interactive) {
    if (index < 0 || index >= m_docs.size()) return false;
    Document &doc = m_docs[index];
    if (!doc.path.isEmpty()) return writeDocument(index, doc.path);
    if (!interactive) return false;
    QSettings settings;
    QString dir = settings.value(QStringLiteral("lastDir")).toString();
    if (dir.isEmpty()) dir = QDir::homePath();
    const QString path = QFileDialog::getSaveFileName(
        this, QStringLiteral("Save EasyScript"), QDir(dir).filePath(doc.title),
        QStringLiteral("EasyScript (*.es);;All files (*)"));
    if (path.isEmpty()) return false;
    return writeDocument(index, path);
}

bool MainWindow::saveCurrent() { return saveDocumentIndex(currentIndex(), true); }

bool MainWindow::saveCurrentTo(const QString &path) {
    return writeDocument(currentIndex(), path);
}

bool MainWindow::promptDocument(int index) {
    if (index < 0 || index >= m_docs.size()) return true;
    Document &doc = m_docs[index];
    if (!doc.dirty) return true;
    QMessageBox box(this);
    box.setWindowTitle(QStringLiteral("Easy-Code"));
    box.setIcon(QMessageBox::Question);
    box.setText(QStringLiteral("\"%1\" has unsaved changes.").arg(doc.title));
    box.setInformativeText(QStringLiteral("Do you want to save before closing?"));
    QPushButton *save = box.addButton(QStringLiteral("Save"), QMessageBox::AcceptRole);
    QPushButton *discard = box.addButton(QStringLiteral("Discard"), QMessageBox::DestructiveRole);
    QPushButton *cancel = box.addButton(QStringLiteral("Cancel"), QMessageBox::RejectRole);
    box.setDefaultButton(save);
    box.setEscapeButton(cancel);
    box.exec();
    if (box.clickedButton() == cancel) return false;
    if (box.clickedButton() == discard) return true;
    return saveDocumentIndex(index, true);
}

bool MainWindow::closeTab(int index) {
    if (index < 0 || index >= m_docs.size()) return false;
    if (m_docs.at(index).dirty && !promptDocument(index)) return false;
    CodeEditor *editor = m_docs.at(index).editor;
    m_docs.removeAt(index);
    m_tabs->removeTab(index);
    if (editor) editor->deleteLater();
    if (m_docs.isEmpty()) {
        if (m_lintTimer) m_lintTimer->stop();
        if (m_problems) m_problems->clear();
        if (m_problemsSummary) m_problemsSummary->setText(QStringLiteral("No file open."));
        updateProblemLabel();
        updatePositionLabel();
    }
    return true;
}

bool MainWindow::closeCurrentTab() { return closeTab(currentIndex()); }

void MainWindow::closeEvent(QCloseEvent *event) {
    for (int i = 0; i < m_docs.size(); ++i) {
        if (!m_docs.at(i).dirty) continue;
        m_tabs->setCurrentIndex(i);
        if (!promptDocument(i)) {
            event->ignore();
            return;
        }
    }
    QSettings().setValue(QStringLiteral("window/geometry"), saveGeometry());
    event->accept();
}

void MainWindow::dragEnterEvent(QDragEnterEvent *event) {
    if (event->mimeData()->hasUrls()) {
        for (const QUrl &url : event->mimeData()->urls()) {
            if (url.isLocalFile()) {
                event->acceptProposedAction();
                return;
            }
        }
    }
}

void MainWindow::dropEvent(QDropEvent *event) {
    if (!event->mimeData()->hasUrls()) return;
    for (const QUrl &url : event->mimeData()->urls()) {
        if (url.isLocalFile()) openPath(url.toLocalFile(), false);
    }
    event->acceptProposedAction();
}

// ------------------------------------------------------------- editor events

void MainWindow::onEditorTextChanged(CodeEditor *editor) {
    const int idx = indexOfEditor(editor);
    if (idx < 0) return;
    Document &doc = m_docs[idx];
    if (!doc.dirty) {
        doc.dirty = true;
        updateTabTitle(idx);
    }
    if (idx == currentIndex() && m_lintTimer) m_lintTimer->start(200);
}

void MainWindow::onCurrentChanged(int index) {
    if (index < 0 || index >= m_docs.size()) {
        if (m_lintTimer) m_lintTimer->stop();
        if (m_problems) m_problems->clear();
        if (m_problemsSummary) m_problemsSummary->setText(QStringLiteral("No file open."));
        updateProblemLabel();
        updatePositionLabel();
        return;
    }
    lintNow();
    updatePositionLabel();
}

void MainWindow::updateTabTitle(int index) {
    if (index < 0 || index >= m_docs.size() || !m_tabs) return;
    const Document &doc = m_docs.at(index);
    m_tabs->setTabText(index, doc.title + (doc.dirty ? QStringLiteral("*") : QString()));
    m_tabs->setTabToolTip(index,
                          doc.path.isEmpty() ? doc.title : QDir::toNativeSeparators(doc.path));
}

void MainWindow::lintNow() {
    if (m_lintTimer) m_lintTimer->stop();
    const int idx = currentIndex();
    if (idx < 0 || idx >= m_docs.size()) return;
    CodeEditor *editor = m_docs[idx].editor;
    m_docs[idx].diagnostics = lintEasyScript(editor->toPlainText());
    editor->setDiagnostics(m_docs[idx].diagnostics);
    updateProblemsView();
    updateProblemLabel();
}

void MainWindow::updateProblemsView() {
    if (!m_problems || !m_problemsSummary) return;
    m_problems->clear();
    const int idx = currentIndex();
    if (idx < 0 || idx >= m_docs.size()) {
        m_problemsSummary->setText(QStringLiteral("No file open."));
        return;
    }
    const Document &doc = m_docs.at(idx);
    const int count = doc.diagnostics.size();
    if (count == 0) {
        m_problemsSummary->setText(
            QStringLiteral("No problems in \"%1\".").arg(doc.title));
        return;
    }
    m_problemsSummary->setText(
        QStringLiteral("%1 issue%2 in \"%3\".")
            .arg(count)
            .arg(count == 1 ? QString() : QStringLiteral("s"))
            .arg(doc.title));
    for (const Diagnostic &d : doc.diagnostics) {
        const QString tag = d.severity == Diagnostic::Error ? QStringLiteral("ERROR")
                                                            : QStringLiteral("WARN");
        QString text = QStringLiteral("%1  Ln %2, Col %3  %4")
                           .arg(tag)
                           .arg(d.line)
                           .arg(d.column)
                           .arg(d.message);
        if (!d.suggestion.isEmpty()) text += QLatin1Char(' ') + d.suggestion;
        auto *item = new QListWidgetItem(text, m_problems);
        item->setForeground(d.severity == Diagnostic::Error ? Theme::Error() : Theme::Warm());
        item->setData(Qt::UserRole + 1, d.line);
        item->setData(Qt::UserRole + 2, d.column);
        item->setToolTip(text);
    }
}

void MainWindow::activateProblem(int index) {
    if (!m_problems || index < 0 || index >= m_problems->count()) return;
    QListWidgetItem *item = m_problems->item(index);
    const int line = item->data(Qt::UserRole + 1).toInt();
    const int column = item->data(Qt::UserRole + 2).toInt();
    if (CodeEditor *editor = currentEditor()) editor->goTo(line, column);
    statusBar()->showMessage(
        QStringLiteral("Problem at line %1, column %2.").arg(line).arg(column), 3000);
}

void MainWindow::updateProblemLabel() {
    if (!m_problemLabel) return;
    const int idx = currentIndex();
    if (idx < 0 || idx >= m_docs.size()) {
        m_problemLabel->setText(QStringLiteral("No problems"));
        return;
    }
    int errors = 0;
    int warnings = 0;
    for (const Diagnostic &d : m_docs.at(idx).diagnostics) {
        if (d.severity == Diagnostic::Error)
            ++errors;
        else
            ++warnings;
    }
    QStringList parts;
    if (errors > 0)
        parts << QStringLiteral("%1 error%2").arg(errors).arg(errors == 1 ? QString() : QStringLiteral("s"));
    if (warnings > 0)
        parts << QStringLiteral("%1 warning%2")
                     .arg(warnings)
                     .arg(warnings == 1 ? QString() : QStringLiteral("s"));
    m_problemLabel->setText(parts.isEmpty() ? QStringLiteral("No problems") : parts.join(QStringLiteral(", ")));
    m_problemLabel->setProperty("tone", errors > 0 ? "error" : (parts.isEmpty() ? "ok" : ""));
}

void MainWindow::updatePositionLabel() {
    if (!m_positionLabel) return;
    CodeEditor *editor = currentEditor();
    if (!editor) {
        m_positionLabel->setText(QStringLiteral("Ln -, Col -"));
        return;
    }
    const QTextCursor cursor = editor->textCursor();
    m_positionLabel->setText(QStringLiteral("Ln %1, Col %2")
                                 .arg(cursor.blockNumber() + 1)
                                 .arg(cursor.positionInBlock() + 1));
}

QString MainWindow::resolvedRuntime(QString *searched) const {
    const QString saved = QSettings().value(QStringLiteral("runtime/path")).toString();
    return findBravoRuntime(QCoreApplication::applicationDirPath(),
                            QProcessEnvironment::systemEnvironment(), saved, searched);
}

void MainWindow::updateRuntimeLabel() {
    if (!m_runtimeLabel) return;
    const QString runtime = resolvedRuntime();
    if (runtime.isEmpty()) {
        m_runtimeLabel->setText(QStringLiteral("Runtime: bravo.exe not found"));
        m_runtimeLabel->setToolTip(QStringLiteral(
            "Install Bravo, set BRAVO_RUNTIME, or choose the runtime in Settings."));
    } else {
        m_runtimeLabel->setText(QStringLiteral("Runtime: %1").arg(QDir::toNativeSeparators(runtime)));
        m_runtimeLabel->setToolTip(QDir::toNativeSeparators(runtime));
    }
}

// ------------------------------------------------------------------- recents

void MainWindow::updateRecentMenu() {
    if (!m_recentMenu) return;
    m_recentMenu->clear();
    if (m_recent.isEmpty()) {
        QAction *none = m_recentMenu->addAction(QStringLiteral("No recent files"));
        none->setEnabled(false);
    } else {
        for (const QString &path : m_recent) {
            QAction *action = m_recentMenu->addAction(QDir::toNativeSeparators(path));
            connect(action, &QAction::triggered, this, [this, path]() { openPath(path, true); });
        }
        m_recentMenu->addSeparator();
        QAction *clear = m_recentMenu->addAction(QStringLiteral("Clear Recent"));
        connect(clear, &QAction::triggered, this, [this]() {
            m_recent.clear();
            QSettings().setValue(QStringLiteral("recentFiles"), m_recent);
            updateRecentMenu();
        });
    }
}

void MainWindow::addRecentFile(const QString &path) {
    const QString absolute = QFileInfo(path).absoluteFilePath();
    m_recent.removeAll(absolute);
    m_recent.prepend(absolute);
    while (m_recent.size() > 8) m_recent.removeLast();
    QSettings().setValue(QStringLiteral("recentFiles"), m_recent);
    updateRecentMenu();
}

// ---------------------------------------------------------- format / find / run

void MainWindow::formatCurrent() {
    CodeEditor *editor = currentEditor();
    if (!editor) return;
    const QString before = editor->toPlainText();
    const QString formatted = formatEasyScript(before);
    if (formatted == before) {
        statusBar()->showMessage(QStringLiteral("Already formatted."), 2500);
        return;
    }
    QTextCursor cursor(editor->document());
    cursor.beginEditBlock();
    cursor.select(QTextCursor::Document);
    cursor.insertText(formatted);
    cursor.endEditBlock();
    QTextCursor start(editor->document());
    start.movePosition(QTextCursor::Start);
    editor->setTextCursor(start);
    const int idx = currentIndex();
    if (idx >= 0 && idx < m_docs.size())
        appendOutput(QStringLiteral("Formatted %1").arg(m_docs.at(idx).title));
    statusBar()->showMessage(QStringLiteral("Formatted."), 2500);
}

bool MainWindow::findInCurrent(const QString &needle, bool backwards, bool matchCase) {
    CodeEditor *editor = currentEditor();
    if (!editor || needle.isEmpty()) return false;
    QTextDocument::FindFlags flags;
    if (backwards) flags |= QTextDocument::FindBackward;
    if (matchCase) flags |= QTextDocument::FindCaseSensitively;

    QTextCursor found = editor->document()->find(needle, editor->textCursor(), flags);
    if (found.isNull()) {
        QTextCursor wrap(editor->document());
        wrap.movePosition(backwards ? QTextCursor::End : QTextCursor::Start);
        found = editor->document()->find(needle, wrap, flags);
    }
    if (found.isNull()) return false;
    editor->setTextCursor(found);
    editor->ensureCursorVisible();
    return true;
}

int MainWindow::replaceAllInCurrent(const QString &needle, const QString &replacement,
                                    bool matchCase) {
    CodeEditor *editor = currentEditor();
    if (!editor || needle.isEmpty()) return 0;
    const QString text = editor->toPlainText();
    const Qt::CaseSensitivity cs = matchCase ? Qt::CaseSensitive : Qt::CaseInsensitive;
    QString result;
    int pos = 0;
    int count = 0;
    for (;;) {
        const int found = text.indexOf(needle, pos, cs);
        if (found < 0) break;
        result += text.mid(pos, found - pos);
        result += replacement;
        pos = found + needle.size();
        ++count;
    }
    if (count == 0) return 0;
    result += text.mid(pos);
    QTextCursor cursor(editor->document());
    cursor.beginEditBlock();
    cursor.select(QTextCursor::Document);
    cursor.insertText(result);
    cursor.endEditBlock();
    return count;
}

void MainWindow::findFromDialog(bool backwards) {
    const QString needle = m_findEdit->text();
    if (needle.isEmpty()) {
        m_findStatus->setText(QStringLiteral("Type something to find."));
        return;
    }
    const bool found = findInCurrent(needle, backwards, m_matchCase->isChecked());
    m_findStatus->setText(found ? QStringLiteral("Found.")
                                : QStringLiteral("\"%1\" was not found.").arg(needle));
}

void MainWindow::replaceAllFromDialog() {
    const QString needle = m_findEdit->text();
    if (needle.isEmpty()) {
        m_findStatus->setText(QStringLiteral("Type something to replace."));
        return;
    }
    const int count = replaceAllInCurrent(needle, m_replaceEdit->text(), m_matchCase->isChecked());
    m_findStatus->setText(count == 0 ? QStringLiteral("Nothing to replace.")
                                     : QStringLiteral("Replaced %1 occurrence(s).").arg(count));
}

void MainWindow::appendOutput(const QString &text) {
    if (!m_output) return;
    QString line = text;
    if (!line.endsWith(QLatin1Char('\n'))) line += QLatin1Char('\n');
    m_output->moveCursor(QTextCursor::End);
    m_output->insertPlainText(line);
    m_output->moveCursor(QTextCursor::End);
}

int MainWindow::checkCurrent() {
    const int idx = currentIndex();
    if (idx < 0 || idx >= m_docs.size()) return -1;
    Document &doc = m_docs[idx];

    QString searched;
    const QString runtime = resolvedRuntime(&searched);
    if (runtime.isEmpty()) {
        appendOutput(QStringLiteral(
            "Bravo runtime (bravo.exe) was not found.\nSearched:\n%1\n"
            "Install Bravo, set BRAVO_RUNTIME or BRAVO_EXE, or set the path in Settings.")
                         .arg(searched));
        m_bottomTabs->setCurrentIndex(1);
        updateRuntimeLabel();
        statusBar()->showMessage(QStringLiteral("Check: Bravo runtime not found."), 4000);
        return -1;
    }

    QTemporaryDir tempDir;
    QString scriptPath = doc.path;
    bool temporary = false;
    if (scriptPath.isEmpty() || doc.dirty) {
        if (!tempDir.isValid()) {
            appendOutput(QStringLiteral("Could not create a temporary folder for the check."));
            m_bottomTabs->setCurrentIndex(1);
            return -1;
        }
        scriptPath = tempDir.filePath(QStringLiteral("check.es"));
        QFile file(scriptPath);
        if (!file.open(QIODevice::WriteOnly)) {
            appendOutput(QStringLiteral("Could not write the temporary script: %1")
                             .arg(file.errorString()));
            m_bottomTabs->setCurrentIndex(1);
            return -1;
        }
        file.write(doc.editor->toPlainText().toUtf8());
        file.close();
        temporary = true;
    }

    const QString label = QDir::toNativeSeparators(doc.path.isEmpty() ? doc.title : doc.path);
    appendOutput(QStringLiteral("> bravo --check %1%2")
                     .arg(label, temporary ? QStringLiteral(" (unsaved text)") : QString()));

    QProcess process;
    process.setProcessChannelMode(QProcess::MergedChannels);
    // Bravo writes its save scratch folder relative to the working directory.
    // Running the check inside the temporary folder keeps that out of the
    // user's project folders; it is removed together with the folder.
    if (tempDir.isValid()) process.setWorkingDirectory(tempDir.path());
    process.setProgram(runtime);
    process.setArguments({QStringLiteral("--check"), scriptPath});
    process.start();
    if (!process.waitForStarted(5000)) {
        appendOutput(QStringLiteral("Could not start the Bravo runtime: %1").arg(process.errorString()));
        m_bottomTabs->setCurrentIndex(1);
        return -1;
    }
    if (!process.waitForFinished(20000)) {
        process.kill();
        process.waitForFinished(2000);
        appendOutput(QStringLiteral("Check timed out after 20 seconds."));
        m_bottomTabs->setCurrentIndex(1);
        return -1;
    }
    const QString outText = QString::fromLocal8Bit(process.readAllStandardOutput()).trimmed();
    if (!outText.isEmpty()) appendOutput(outText);
    const int code = process.exitStatus() == QProcess::NormalExit ? process.exitCode() : -1;
    appendOutput(QStringLiteral("Exit code %1 - %2")
                     .arg(code)
                     .arg(code == 0 ? QStringLiteral("check passed") : QStringLiteral("check failed")));
    m_bottomTabs->setCurrentIndex(1);
    statusBar()->showMessage(code == 0 ? QStringLiteral("Check passed.")
                                       : QStringLiteral("Check failed - see Output."),
                             4000);
    return code;
}

bool MainWindow::runCurrent() {
    const int idx = currentIndex();
    if (idx < 0 || idx >= m_docs.size()) return false;
    Document &doc = m_docs[idx];

    QString searched;
    const QString runtime = resolvedRuntime(&searched);
    if (runtime.isEmpty()) {
        appendOutput(QStringLiteral(
            "Bravo runtime (bravo.exe) was not found.\nSearched:\n%1\n"
            "Install Bravo, set BRAVO_RUNTIME or BRAVO_EXE, or set the path in Settings.")
                         .arg(searched));
        m_bottomTabs->setCurrentIndex(1);
        updateRuntimeLabel();
        statusBar()->showMessage(QStringLiteral("Run: Bravo runtime not found."), 4000);
        return false;
    }
    if (doc.path.isEmpty()) {
        appendOutput(QStringLiteral("Save the script before running it."));
        m_bottomTabs->setCurrentIndex(1);
        statusBar()->showMessage(QStringLiteral("Run: save the script first."), 4000);
        return false;
    }
    if (doc.dirty && !writeDocument(idx, doc.path)) return false;

    const bool started = QProcess::startDetached(
        runtime, {QStringLiteral("--dev"), QDir::toNativeSeparators(doc.path)});
    appendOutput(QStringLiteral("> bravo --dev %1").arg(QDir::toNativeSeparators(doc.path)));
    appendOutput(started ? QStringLiteral("Started the Bravo runtime.")
                         : QStringLiteral("Could not start the Bravo runtime."));
    m_bottomTabs->setCurrentIndex(1);
    statusBar()->showMessage(started ? QStringLiteral("Started the Bravo runtime.")
                                     : QStringLiteral("Could not start the Bravo runtime."),
                             4000);
    return started;
}

} // namespace easycode
