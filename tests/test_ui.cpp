#include <QtTest>

#include <QAbstractButton>
#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QComboBox>
#include <QDialog>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QProcess>
#include <QPushButton>
#include <QSettings>
#include <QStackedWidget>
#include <QTabWidget>
#include <QTemporaryDir>
#include <QTextBlock>
#include <QTimer>
#include <QToolButton>

#include "bravoge/project/app_settings.h"
#include "bravoge/project/assets.h"
#include "bravoge/project/crash_log.h"
#include "bravoge/project/package.h"
#include "ui/extras_editors.h"
#include "bravoge/project/preview.h"
#include "bravoge/project/project.h"
#include "bravoge/project/recovery.h"
#include "bravoge/project/template_writer.h"
#include "bravoge/ui/theme.h"
#include "ui/audio_panel.h"
#include "ui/log_panel.h"
#include "ui/main_window.h"
#include "ui/map_editor.h"
#include "ui/sprite_editor.h"
#include "ui/workspace.h"

using namespace bravoge;

namespace {

// Clicks a button in the next modal QMessageBox that appears. The dialog runs a
// nested event loop, so the click has to come from a timer.
void answerModalBox(const QString &buttonText) {
    auto *timer = new QTimer(qApp);
    QObject::connect(timer, &QTimer::timeout, qApp, [timer, buttonText]() {
        auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
        if (!box) return;
        timer->stop();
        timer->deleteLater();
        for (QAbstractButton *b : box->buttons()) {
            QString text = b->text();
            text.remove(QLatin1Char('&'));
            if (text.compare(buttonText, Qt::CaseInsensitive) == 0) {
                b->click();
                return;
            }
        }
        box->reject();
    });
    timer->start(25);
}

QString readAll(const QString &path) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return QString();
    return QString::fromUtf8(f.readAll());
}

// Sends one key press straight to the widget, so the test does not depend on
// the keyboard layout of the machine it runs on.
void pressKey(QWidget *widget, int key, const QString &text = QString(),
              Qt::KeyboardModifiers mods = Qt::NoModifier) {
    QKeyEvent event(QEvent::KeyPress, key, mods, text);
    QApplication::sendEvent(widget, &event);
}

// Points the preview at the fake Bravo runtime (tests/fake_bravo.cpp) and puts
// the environment back exactly as it was, even when a QVERIFY fails early.
class EnvGuard {
public:
    EnvGuard(const char *name, const QByteArray &value)
        : m_name(name), m_old(qgetenv(name)), m_hadOld(!m_old.isNull()) {
        qputenv(name, value);
    }
    ~EnvGuard() {
        if (m_hadOld)
            qputenv(m_name.constData(), m_old);
        else
            qunsetenv(m_name.constData());
    }
    EnvGuard(const EnvGuard &) = delete;
    EnvGuard &operator=(const EnvGuard &) = delete;

private:
    QByteArray m_name;
    QByteArray m_old;
    bool m_hadOld = false;
};

QAction *actionWithShortcut(QWidget *root, const QKeySequence &shortcut) {
    for (QAction *a : root->findChildren<QAction *>()) {
        if (a->shortcut() == shortcut) return a;
    }
    return nullptr;
}

QAction *actionWithText(QWidget *root, const QString &needle) {
    for (QAction *a : root->findChildren<QAction *>()) {
        QString t = a->text();
        t.remove(QLatin1Char('&'));
        if (t.contains(needle)) return a;
    }
    return nullptr;
}

QStringList logLines(QWidget *root) {
    QStringList out;
    if (auto *log = root->findChild<QListWidget *>(QStringLiteral("logList"))) {
        for (int i = 0; i < log->count(); ++i) out << log->item(i)->text();
    }
    return out;
}

QStringList problemLines(QWidget *root) {
    QStringList out;
    if (auto *list = root->findChild<QListWidget *>(QStringLiteral("problemList"))) {
        for (int i = 0; i < list->count(); ++i) out << list->item(i)->text();
    }
    return out;
}

bool anyContains(const QStringList &lines, const QString &needle) {
    for (const QString &line : lines)
        if (line.contains(needle)) return true;
    return false;
}

QPushButton *buttonWithText(QWidget *root, const QString &text) {
    for (QPushButton *b : root->findChildren<QPushButton *>()) {
        QString t = b->text();
        t.remove(QLatin1Char('&'));
        if (t == text) return b;
    }
    return nullptr;
}

bool hasLabelText(QWidget *root, const QString &needle, bool visibleOnly = false) {
    for (QLabel *l : root->findChildren<QLabel *>()) {
        if (l->text().contains(needle) && (!visibleOnly || l->isVisible())) return true;
    }
    return false;
}

bool writeBytes(const QString &path, const QByteArray &bytes) {
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) return false;
    return f.write(bytes) == bytes.size();
}

QByteArray readBytes(const QString &path) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return QByteArray();
    return f.readAll();
}

// A tiny valid PCM WAV, the same shape Bravo's loader accepts.
void putLe16(QByteArray &b, quint16 v) {
    b.append(static_cast<char>(v & 0xFF));
    b.append(static_cast<char>((v >> 8) & 0xFF));
}

void putLe32(QByteArray &b, quint32 v) {
    b.append(static_cast<char>(v & 0xFF));
    b.append(static_cast<char>((v >> 8) & 0xFF));
    b.append(static_cast<char>((v >> 16) & 0xFF));
    b.append(static_cast<char>((v >> 24) & 0xFF));
}

QByteArray makeWav(int rate, int channels, int bits, int frames) {
    const int bytesPerSample = bits / 8;
    const int dataSize = frames * channels * bytesPerSample;
    QByteArray out;
    out.append("RIFF", 4);
    putLe32(out, static_cast<quint32>(36 + dataSize));
    out.append("WAVE", 4);
    out.append("fmt ", 4);
    putLe32(out, 16);
    putLe16(out, 1); // PCM
    putLe16(out, static_cast<quint16>(channels));
    putLe32(out, static_cast<quint32>(rate));
    putLe32(out, static_cast<quint32>(rate * channels * bytesPerSample));
    putLe16(out, static_cast<quint16>(channels * bytesPerSample));
    putLe16(out, static_cast<quint16>(bits));
    out.append("data", 4);
    putLe32(out, static_cast<quint32>(dataSize));
    out.append(QByteArray(dataSize, '\0'));
    return out;
}

} // namespace

class TestUi : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void startScreenShowsRequiredContent();
    void startScreenExplainsPreviewAndPlan();
    void plannedToolsAndButtonsAreDisabled();
    void runPreviewReportsBravoErrors();
    void runPreviewCapturesStdoutAndStopsOnShiftF5();
    void missingRuntimeIsReportedInTheLog();
    void closingWindowStopsPreview();
    void realRuntimeReportsSyntaxErrorsWhenInstalled();
    void windowTitleCarriesProductLine();
    void openProjectShowsWorkspaceAndScript();
    void editingMarksDirtyAndSaveWritesFile();
    void lintProblemsAreListedAndClickable();
    void editorIndentsInsideBraces();
    void editorExpandsBracesOnEnter();
    void editorTabAndCommentShortcut();
    void cursorLabelFollowsTheCaret();
    void failedOpenKeepsCurrentProject();
    void switchGuardCancelKeepsProject();
    void closeGuardCancelDiscard();
    void exportBuildsAndRefusesBrokenProjects();
    void spriteEditorPaintsUndoRedoSavesAndRefreshesMapTiles();
    void paletteSelectionAndEditMarkDirty();
    void mapEditorCreatesPaintsUndoSavesAndResizes();
    void audioPanelImportsAndRemovesSounds();
    void toolButtonsSwitchPages();
    void autosaveRecoveryRestoresAndDiscardRemoves();
    void realRuntimeAcceptsUiEditedExport();
    void findReplaceDialogsAndEditorSearch();
    void shortcutsAndContrastDialogs();
    void settingsDialogPersistsAndAppliesRuntime();
    void colourBlindPaletteAction();
    void newGameDialogCreatesTemplateProject();
    void saveLogWritesEveryLine();
    void externalChangesReloadOrWarn();
    void pendingCrashReportDialog();
    void problemsAndLogKeyboardCopy();
    void roomsUiThreeDEditorsSaveAndGenerate();
    void largeScriptPausesLiveCheck();
    void keyboardFocusableTools();

private:
    QString makeProject(const QString &folder, const QString &name);
};

void TestUi::initTestCase() {
    QApplication::setOrganizationName(QStringLiteral("Moron Bytes"));
    QApplication::setApplicationName(QStringLiteral("BravoGE"));

    // Keep the real recent-projects list out of the tests: point QSettings at a
    // throwaway ini file for the whole run.
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, QDir::tempPath());
    Theme::apply(*qApp);
}

void TestUi::init() {
    // Every test starts from the default Settings and the standard palette, so
    // one test saving settings can never change what the next one sees.
    saveAppSettings(AppSettings());
    Theme::setColourBlindSafe(false);
    Theme::apply(*qApp);
}

QString TestUi::makeProject(const QString &folder, const QString &name) {
    const ProjectStore::Result r = ProjectStore::create(folder, name);
    if (!r.ok) return QString();
    return folder;
}

void TestUi::startScreenShowsRequiredContent() {
    MainWindow win;
    win.show();

    QVERIFY(hasLabelText(&win, QStringLiteral("Run your game anytime."), true));
    QVERIFY(hasLabelText(&win, QStringLiteral("BravoGE"), true));
    QVERIFY(hasLabelText(&win, QStringLiteral("A Moron Bytes Game Studio Product"), true));
    QVERIFY(hasLabelText(&win, QStringLiteral("Recent Projects"), true));

    QPushButton *newGame = buttonWithText(&win, QStringLiteral("New Game"));
    QPushButton *open = buttonWithText(&win, QStringLiteral("Open Project"));
    QVERIFY2(newGame, "New Game button missing");
    QVERIFY2(open, "Open Project button missing");
    QVERIFY(newGame->isEnabled());
    QVERIFY(open->isEnabled());
    QVERIFY(newGame->isVisible());
    QVERIFY(open->isVisible());
}

void TestUi::startScreenExplainsPreviewAndPlan() {
    MainWindow win;
    win.show();

    // How preview works and what is still planned must be said in words, not
    // only in a tooltip or by a disabled button.
    QVERIFY2(hasLabelText(&win, QStringLiteral("Preview is live"), true),
             "visible note explaining that preview is live is missing");
    QVERIFY2(hasLabelText(&win, QStringLiteral("BRAVO_RUNTIME"), true),
             "visible note about BRAVO_RUNTIME is missing");
    QVERIFY2(hasLabelText(&win, QStringLiteral("Rooms, UI and 3D"), true),
             "visible note about the Rooms / UI / 3D tools is missing");
}

void TestUi::plannedToolsAndButtonsAreDisabled() {
    MainWindow win;
    win.show();

    // No project is open on the start screen, so Run and Stop have nothing to
    // do yet - but they are real features now and must not say "Planned".
    auto *run = win.findChild<QPushButton *>(QStringLiteral("runButton"));
    auto *stop = win.findChild<QPushButton *>(QStringLiteral("stopButton"));
    QVERIFY2(run && stop, "Run and Stop buttons missing");
    QVERIFY(!run->isEnabled());
    QVERIFY(!stop->isEnabled());
    QVERIFY2(run->toolTip().contains(QStringLiteral("F5")) &&
                 !run->toolTip().contains(QStringLiteral("Planned")),
             qPrintable(run->toolTip()));
    QVERIFY2(stop->toolTip().contains(QStringLiteral("Shift+F5")) &&
                 !stop->toolTip().contains(QStringLiteral("Planned")),
             qPrintable(stop->toolTip()));

    auto *exportButton = win.findChild<QPushButton *>(QStringLiteral("exportButton"));
    QVERIFY2(exportButton, "exportButton missing");
    // Export is live (Stage 4): with no project open it has nothing to build,
    // but it must not claim to be planned.
    QVERIFY(!exportButton->isEnabled());
    QVERIFY2(exportButton->toolTip().contains(QStringLiteral("Ctrl+E")) &&
                 !exportButton->toolTip().contains(QStringLiteral("Planned")),
             qPrintable(exportButton->toolTip()));

    auto *exportStatus = win.findChild<QLabel *>(QStringLiteral("exportStatus"));
    QVERIFY2(exportStatus, "visible export status next to Export missing");
    QVERIFY(exportStatus->text().contains(QStringLiteral("Export")));
    QVERIFY(exportStatus->text().contains(QStringLiteral("not built")));

    // Every tool on the rail is live: Scene, Code, Sprites, Map, Audio,
    // Rooms, UI and 3D. None says "Planned" and none is disabled.
    for (const QString &name : {QStringLiteral("sceneTool"), QStringLiteral("codeTool"),
                                 QStringLiteral("spriteTool"), QStringLiteral("mapTool"),
                                 QStringLiteral("audioTool"), QStringLiteral("roomsTool"),
                                 QStringLiteral("uiTool"), QStringLiteral("threeDTool")}) {
        auto *tool = win.findChild<QToolButton *>(name);
        QVERIFY2(tool, qPrintable(name + QStringLiteral(" missing")));
        QVERIFY2(tool->isEnabled(), qPrintable(name + QStringLiteral(" must be enabled")));
        QVERIFY2(!tool->toolTip().contains(QStringLiteral("Planned")),
                 qPrintable(name + QStringLiteral(" must not say Planned")));
    }
    for (QToolButton *b : win.findChildren<QToolButton *>())
        QVERIFY2(!b->toolTip().contains(QStringLiteral("Planned")),
                 qPrintable(b->text() + QStringLiteral(" must not say Planned")));

    auto *code = win.findChild<QToolButton *>(QStringLiteral("codeTool"));
    QVERIFY(code);
    QVERIFY(code->isEnabled());

    // With a project open Export (button and action) becomes available.
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString folder = dir.filePath(QStringLiteral("game"));
    QVERIFY(!makeProject(folder, QStringLiteral("Planned Check")).isEmpty());
    QVERIFY(win.openProjectAt(folder));
    QVERIFY(exportButton->isEnabled());
    auto *exportAction = actionWithShortcut(&win, QKeySequence(QStringLiteral("Ctrl+E")));
    QVERIFY2(exportAction, "Ctrl+E export action missing");
    QVERIFY(exportAction->isEnabled());
    QVERIFY(exportAction->text().contains(QStringLiteral(".brv")));
}

void TestUi::runPreviewReportsBravoErrors() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString folder = dir.filePath(QStringLiteral("game"));
    QVERIFY(!makeProject(folder, QStringLiteral("Preview Test")).isEmpty());
    EnvGuard runtime("BRAVO_RUNTIME",
                     QDir::toNativeSeparators(QString::fromUtf8(FAKE_BRAVO_PATH)).toUtf8());

    MainWindow win;
    win.show();
    QVERIFY(win.openProjectAt(folder));

    auto *workspace = win.findChild<Workspace *>();
    auto *editor = win.findChild<QPlainTextEdit *>(QStringLiteral("codeEditor"));
    auto *run = win.findChild<QPushButton *>(QStringLiteral("runButton"));
    auto *stop = win.findChild<QPushButton *>(QStringLiteral("stopButton"));
    auto *status = win.findChild<QLabel *>(QStringLiteral("previewStatus"));
    auto *problems = win.findChild<QListWidget *>(QStringLiteral("problemList"));
    QVERIFY(workspace && editor && run && stop && status && problems);

    QAction *f5 = actionWithShortcut(&win, QKeySequence(Qt::Key_F5));
    QAction *shiftF5 = actionWithShortcut(&win, QKeySequence(Qt::SHIFT | Qt::Key_F5));
    QVERIFY2(f5, "F5 action for Run missing");
    QVERIFY2(shiftF5, "Shift+F5 action for Stop missing");

    // With a project open Run is available and Stop is not.
    QVERIFY(run->isEnabled());
    QVERIFY(!stop->isEnabled());
    QVERIFY(f5->isEnabled());
    QVERIFY(!shiftF5->isEnabled());
    QCOMPARE(status->text(), QStringLiteral("Preview: not started (F5)"));

    // Unsaved text: F5 must save it first, because Bravo runs the file on disk.
    const QString badScript = QStringLiteral("function draw() {\n"
                                             "    clear(0)\n"
                                             "    # fail-parse\n"
                                             "}\n");
    editor->setPlainText(badScript);
    QVERIFY(workspace->isDirty());
    f5->trigger();

    QTRY_COMPARE_WITH_TIMEOUT(workspace->previewStatusText(),
                              QStringLiteral("Preview: stopped with errors"), 5000);
    QCOMPARE(readAll(folder + QStringLiteral("/src/main.es")), badScript);
    QVERIFY(!workspace->isPreviewRunning());
    QVERIFY(run->isEnabled());
    QVERIFY(!stop->isEnabled());
    QVERIFY(f5->isEnabled());
    QVERIFY(!shiftF5->isEnabled());

    // The error Bravo printed is in the Problems list with its line and column...
    const QStringList problemsAfter = problemLines(&win);
    QVERIFY2(anyContains(problemsAfter, QStringLiteral("main.es:3")),
             qPrintable(problemsAfter.join(QStringLiteral(" | "))));
    QVERIFY2(anyContains(problemsAfter, QStringLiteral("oczekiwano nazwy zmiennej po let")),
             qPrintable(problemsAfter.join(QStringLiteral(" | "))));
    QVERIFY2(anyContains(problemsAfter, QStringLiteral("Bravo runtime")),
             qPrintable(problemsAfter.join(QStringLiteral(" | "))));
    // ...and the Log shows which runtime ran which file.
    const QStringList logAfter = logLines(&win);
    QVERIFY2(anyContains(logAfter, QStringLiteral("Preview: starting Bravo runtime")),
             qPrintable(logAfter.join(QStringLiteral(" | "))));
    QVERIFY2(anyContains(logAfter, QStringLiteral("fake_bravo")),
             qPrintable(logAfter.join(QStringLiteral(" | "))));

    // Clicking the problem jumps the editor to line 3.
    problems->itemClicked(problems->item(0));
    QCOMPARE(editor->textCursor().blockNumber(), 2);

    // Editing after a failed preview marks it out of date and drops the stale
    // runtime finding (it described the old text).
    QTextCursor cursor(editor->document());
    cursor.movePosition(QTextCursor::End);
    cursor.insertText(QStringLiteral("# edited\n"));
    QTRY_COMPARE(workspace->previewStatusText(),
                 QStringLiteral("Preview out of date - run again (F5)"));
    QTRY_VERIFY_WITH_TIMEOUT(!anyContains(problemLines(&win), QStringLiteral("Bravo runtime")),
                             2000);

    // A script the runtime accepts ends as a normal stop, and the stale state
    // clears when Run is pressed again.
    const QString goodScript = QStringLiteral("# exit-ok\n"
                                              "function draw() {\n"
                                              "    clear(0)\n"
                                              "}\n");
    editor->setPlainText(goodScript);
    f5->trigger();
    QTRY_COMPARE_WITH_TIMEOUT(workspace->previewStatusText(), QStringLiteral("Preview: stopped"),
                              5000);
    QVERIFY2(anyContains(logLines(&win), QStringLiteral("Preview: stopped")),
             qPrintable(logLines(&win).join(QStringLiteral(" | "))));
    QVERIFY(run->isEnabled());
}

void TestUi::runPreviewCapturesStdoutAndStopsOnShiftF5() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString folder = dir.filePath(QStringLiteral("game"));
    QVERIFY(!makeProject(folder, QStringLiteral("Stop Test")).isEmpty());
    EnvGuard runtime("BRAVO_RUNTIME",
                     QDir::toNativeSeparators(QString::fromUtf8(FAKE_BRAVO_PATH)).toUtf8());

    MainWindow win;
    win.show();
    QVERIFY(win.openProjectAt(folder));

    auto *workspace = win.findChild<Workspace *>();
    auto *editor = win.findChild<QPlainTextEdit *>(QStringLiteral("codeEditor"));
    auto *run = win.findChild<QPushButton *>(QStringLiteral("runButton"));
    auto *stop = win.findChild<QPushButton *>(QStringLiteral("stopButton"));
    QVERIFY(workspace && editor && run && stop);

    QAction *f5 = actionWithShortcut(&win, QKeySequence(Qt::Key_F5));
    QAction *shiftF5 = actionWithShortcut(&win, QKeySequence(Qt::SHIFT | Qt::Key_F5));
    QVERIFY(f5 && shiftF5);

    // The fake runtime stays alive like a game window and prints to stdout.
    editor->setPlainText(QStringLiteral("function draw() {\n    clear(0)\n    # say-hello\n}\n"));
    run->click();

    QTRY_COMPARE_WITH_TIMEOUT(workspace->previewStatusText(), QStringLiteral("Preview: running"),
                              5000);
    QTRY_VERIFY(stop->isEnabled());
    QVERIFY(!run->isEnabled());
    QVERIFY(!f5->isEnabled());
    QVERIFY(shiftF5->isEnabled());
    QTRY_VERIFY_WITH_TIMEOUT(anyContains(logLines(&win), QStringLiteral("hello from fake bravo")),
                             3000);
    QVERIFY(workspace->isPreviewRunning());

    // Shift+F5 stops the preview; the buttons return to the stopped state.
    shiftF5->trigger();
    QTRY_COMPARE_WITH_TIMEOUT(workspace->previewStatusText(), QStringLiteral("Preview: stopped"),
                              5000);
    QTRY_VERIFY(!workspace->isPreviewRunning());
    QTRY_VERIFY(run->isEnabled());
    QVERIFY(!stop->isEnabled());
    QVERIFY(f5->isEnabled());
    QVERIFY(!shiftF5->isEnabled());
    QVERIFY2(anyContains(logLines(&win), QStringLiteral("Preview: stopped by user")),
             qPrintable(logLines(&win).join(QStringLiteral(" | "))));
}

void TestUi::missingRuntimeIsReportedInTheLog() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString folder = dir.filePath(QStringLiteral("game"));
    QVERIFY(!makeProject(folder, QStringLiteral("No Runtime")).isEmpty());
    // An explicit override that does not exist is authoritative: no fallback to
    // an installed copy, and the Log says exactly what was tried.
    EnvGuard runtime("BRAVO_RUNTIME",
                     "C:/BravoGE-tests/no-such-runtime/bravo.exe");

    MainWindow win;
    win.show();
    QVERIFY(win.openProjectAt(folder));

    auto *workspace = win.findChild<Workspace *>();
    auto *editor = win.findChild<QPlainTextEdit *>(QStringLiteral("codeEditor"));
    auto *run = win.findChild<QPushButton *>(QStringLiteral("runButton"));
    auto *status = win.findChild<QLabel *>(QStringLiteral("previewStatus"));
    QVERIFY(workspace && editor && run && status);

    editor->setPlainText(QStringLiteral("# no runtime here\nfunction draw() {\n    clear(0)\n}\n"));
    run->click();

    QVERIFY(!workspace->isPreviewRunning());
    QTRY_COMPARE(workspace->previewStatusText(),
                 QStringLiteral("Preview: unavailable - see Log"));
    // Run stays available so the user can try again after fixing the setup.
    QVERIFY(run->isEnabled());
    const QStringList log = logLines(&win);
    QVERIFY2(anyContains(log, QStringLiteral("Bravo runtime not found")),
             qPrintable(log.join(QStringLiteral(" | "))));
    QVERIFY2(anyContains(log, QStringLiteral("BRAVO_RUNTIME")),
             qPrintable(log.join(QStringLiteral(" | "))));
    QVERIFY2(anyContains(log, QStringLiteral("no-such-runtime")),
             qPrintable(log.join(QStringLiteral(" | "))));
    QVERIFY2(status->toolTip().contains(QStringLiteral("no-such-runtime")),
             qPrintable(status->toolTip()));
}

void TestUi::closingWindowStopsPreview() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString folder = dir.filePath(QStringLiteral("game"));
    QVERIFY(!makeProject(folder, QStringLiteral("Close Preview")).isEmpty());
    EnvGuard runtime("BRAVO_RUNTIME",
                     QDir::toNativeSeparators(QString::fromUtf8(FAKE_BRAVO_PATH)).toUtf8());

    MainWindow win;
    win.show();
    QVERIFY(win.openProjectAt(folder));

    auto *workspace = win.findChild<Workspace *>();
    auto *editor = win.findChild<QPlainTextEdit *>(QStringLiteral("codeEditor"));
    auto *run = win.findChild<QPushButton *>(QStringLiteral("runButton"));
    QVERIFY(workspace && editor && run);

    editor->setPlainText(QStringLiteral("function draw() {\n    clear(0)\n    # say-hello\n}\n"));
    run->click();
    QTRY_COMPARE_WITH_TIMEOUT(workspace->previewStatusText(), QStringLiteral("Preview: running"),
                              5000);

    // runPreview saved the edit first, so closing needs no prompt; it must take
    // the Bravo runtime window down with it.
    QVERIFY(win.close());
    QTRY_VERIFY(!workspace->isPreviewRunning());
}

void TestUi::realRuntimeReportsSyntaxErrorsWhenInstalled() {
    // Optional end-to-end check against the real installed Bravo: no override,
    // so this exercises findBravoRuntime() and the stderr parser on the actual
    // runtime. A syntax error makes Bravo exit before it opens a window, so it
    // also works on a machine without a display. Skips when Bravo is not here.
    QString searched;
    if (findBravoRuntime(&searched).isEmpty())
        QSKIP("Bravo runtime is not installed on this machine");

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString folder = dir.filePath(QStringLiteral("game"));
    QVERIFY(!makeProject(folder, QStringLiteral("Real Runtime")).isEmpty());
    // Make sure no override leaks in from the environment running the tests.
    if (!qEnvironmentVariableIsSet("BRAVO_RUNTIME") && !qEnvironmentVariableIsSet("BRAVO_EXE")) {
        // fine: the default search is used
    } else {
        QSKIP("BRAVO_RUNTIME / BRAVO_EXE is set; the real-runtime check needs the default search");
    }

    MainWindow win;
    win.show();
    QVERIFY(win.openProjectAt(folder));

    auto *workspace = win.findChild<Workspace *>();
    auto *editor = win.findChild<QPlainTextEdit *>(QStringLiteral("codeEditor"));
    auto *run = win.findChild<QPushButton *>(QStringLiteral("runButton"));
    QVERIFY(workspace && editor && run);

    // The live checks do not catch this (they are not a parser); Bravo does.
    editor->setPlainText(QStringLiteral("function draw() {\n"
                                        "    clear(0)\n"
                                        "    let = 3\n"
                                        "}\n"));
    run->click();

    QTRY_COMPARE_WITH_TIMEOUT(workspace->previewStatusText(),
                              QStringLiteral("Preview: stopped with errors"), 10000);
    const QStringList problems = problemLines(&win);
    QVERIFY2(anyContains(problems, QStringLiteral("Bravo runtime")),
             qPrintable(problems.join(QStringLiteral(" | "))));
    QVERIFY2(anyContains(problems, QStringLiteral("main.es:3")),
             qPrintable(problems.join(QStringLiteral(" | "))));
    QVERIFY(!workspace->isPreviewRunning());
    QVERIFY(run->isEnabled());
}

void TestUi::windowTitleCarriesProductLine() {
    MainWindow win;
    win.show();
    QVERIFY2(win.windowTitle().contains(QStringLiteral("BravoGE \u2014 A Moron Bytes Game Studio Product")),
             qPrintable(win.windowTitle()));
}

void TestUi::openProjectShowsWorkspaceAndScript() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString folder = dir.filePath(QStringLiteral("game"));
    QVERIFY(!makeProject(folder, QStringLiteral("Space Game")).isEmpty());

    MainWindow win;
    win.show();
    QVERIFY(win.openProjectAt(folder));

    auto *stack = win.findChild<QStackedWidget *>();
    QVERIFY(stack);
    QVERIFY(qobject_cast<Workspace *>(stack->currentWidget()) != nullptr);

    auto *name = win.findChild<QLabel *>(QStringLiteral("projectName"));
    QVERIFY(name);
    QCOMPARE(name->text(), QStringLiteral("Space Game"));

    auto *editor = win.findChild<QPlainTextEdit *>(QStringLiteral("codeEditor"));
    QVERIFY(editor);
    QVERIFY(!editor->isVisible() || editor->toPlainText().contains(QStringLiteral("function")));
    QCOMPARE(editor->toPlainText(), TemplateWriter::starterScript());

    // Freshly opened: clean title (no asterisk), Save disabled.
    QVERIFY(win.windowTitle().startsWith(QStringLiteral("Space Game - BravoGE")));
    QVERIFY2(win.windowTitle().contains(QStringLiteral("\u2014 A Moron Bytes Game Studio Product")),
             qPrintable(win.windowTitle()));
    QPushButton *save = win.findChild<QPushButton *>(QStringLiteral("saveButton"));
    QVERIFY(save);
    QVERIFY(!save->isEnabled());
}

void TestUi::editingMarksDirtyAndSaveWritesFile() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString folder = dir.filePath(QStringLiteral("game"));
    QVERIFY(!makeProject(folder, QStringLiteral("Save Test")).isEmpty());

    MainWindow win;
    win.show();
    QVERIFY(win.openProjectAt(folder));

    auto *editor = win.findChild<QPlainTextEdit *>(QStringLiteral("codeEditor"));
    QVERIFY(editor);
    QPushButton *save = win.findChild<QPushButton *>(QStringLiteral("saveButton"));
    QVERIFY(save);

    const QString newText = QStringLiteral("# changed in the UI test\nfunction draw() {\n    clear(1)\n}\n");
    editor->setPlainText(newText);

    QVERIFY2(win.windowTitle().startsWith(QStringLiteral("* Save Test")),
             qPrintable(win.windowTitle()));
    QVERIFY(save->isEnabled());

    // Saving through the real button really writes src/main.es.
    save->click();
    QTest::qWait(50);

    const QString scriptPath = folder + QStringLiteral("/src/main.es");
    QCOMPARE(readAll(scriptPath), newText);
    QVERIFY2(!win.windowTitle().startsWith(QStringLiteral("*")), qPrintable(win.windowTitle()));
    QVERIFY(!save->isEnabled());
}

void TestUi::lintProblemsAreListedAndClickable() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString folder = dir.filePath(QStringLiteral("game"));
    QVERIFY(!makeProject(folder, QStringLiteral("Lint Test")).isEmpty());

    MainWindow win;
    win.show();
    QVERIFY(win.openProjectAt(folder));

    auto *editor = win.findChild<QPlainTextEdit *>(QStringLiteral("codeEditor"));
    QVERIFY(editor);
    editor->setPlainText(QStringLiteral("function draw() {\n    clear(0)\n    cler(1)\n}\n"));

    auto *problems = win.findChild<QListWidget *>(QStringLiteral("problemList"));
    QVERIFY(problems);

    // Lint runs after a short debounce; wait for the WARNING row instead of
    // checking right after the placeholder ("No problems") appears.
    auto hasWarningRow = [problems]() {
        for (int i = 0; i < problems->count(); ++i) {
            const QString text = problems->item(i)->text();
            if (text.contains(QStringLiteral("WARNING")) && text.contains(QStringLiteral("cler")))
                return true;
        }
        return false;
    };
    QTRY_VERIFY_WITH_TIMEOUT(hasWarningRow(), 2000);
    QVERIFY(problems->count() == 1);

    // Clicking a row jumps the editor to that line (line 3 here).
    emit problems->itemClicked(problems->item(0));
    QCOMPARE(editor->textCursor().blockNumber() + 1, 3);
}

void TestUi::editorIndentsInsideBraces() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString folder = dir.filePath(QStringLiteral("game"));
    QVERIFY(!makeProject(folder, QStringLiteral("Indent Test")).isEmpty());

    MainWindow win;
    win.show();
    QVERIFY(win.openProjectAt(folder));
    auto *editor = win.findChild<QPlainTextEdit *>(QStringLiteral("codeEditor"));
    QVERIFY(editor);

    editor->setPlainText(QString());
    editor->insertPlainText(QStringLiteral("function draw() {"));
    pressKey(editor, Qt::Key_Return, QStringLiteral("\r"));
    editor->insertPlainText(QStringLiteral("clear(1)"));
    pressKey(editor, Qt::Key_Return, QStringLiteral("\r"));
    // Enter keeps the previous line's indentation.
    QCOMPARE(editor->textCursor().block().text(), QStringLiteral("    "));
    editor->insertPlainText(QStringLiteral("if button(\"a\") {"));
    pressKey(editor, Qt::Key_Return, QStringLiteral("\r"));
    // ...and adds one level after an opening brace.
    QCOMPARE(editor->textCursor().block().text(), QStringLiteral("        "));
    // A closing brace typed on an indented empty line steps back one level.
    pressKey(editor, Qt::Key_BraceRight, QStringLiteral("}"));
    QCOMPARE(editor->textCursor().block().text(), QStringLiteral("    }"));

    QCOMPARE(editor->toPlainText(), QStringLiteral("function draw() {\n"
                                                   "    clear(1)\n"
                                                   "    if button(\"a\") {\n"
                                                   "    }"));
}

void TestUi::editorExpandsBracesOnEnter() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString folder = dir.filePath(QStringLiteral("game"));
    QVERIFY(!makeProject(folder, QStringLiteral("Brace Test")).isEmpty());

    MainWindow win;
    win.show();
    QVERIFY(win.openProjectAt(folder));
    auto *editor = win.findChild<QPlainTextEdit *>(QStringLiteral("codeEditor"));
    QVERIFY(editor);

    editor->setPlainText(QStringLiteral("function start() {}"));
    QTextCursor cursor = editor->textCursor();
    cursor.setPosition(18); // between "{" and "}"
    editor->setTextCursor(cursor);

    pressKey(editor, Qt::Key_Return, QStringLiteral("\r"));

    QCOMPARE(editor->toPlainText(), QStringLiteral("function start() {\n    \n}"));
    QCOMPARE(editor->textCursor().blockNumber(), 1);
    QCOMPARE(editor->textCursor().positionInBlock(), 4);
}

void TestUi::editorTabAndCommentShortcut() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString folder = dir.filePath(QStringLiteral("game"));
    QVERIFY(!makeProject(folder, QStringLiteral("Edit Test")).isEmpty());

    MainWindow win;
    win.show();
    QVERIFY(win.openProjectAt(folder));
    auto *editor = win.findChild<QPlainTextEdit *>(QStringLiteral("codeEditor"));
    QVERIFY(editor);

    // Tab inserts four spaces.
    editor->setPlainText(QString());
    pressKey(editor, Qt::Key_Tab, QStringLiteral("\t"));
    QCOMPARE(editor->toPlainText(), QStringLiteral("    "));

    // Ctrl+/ comments the current line in place, keeping its indentation...
    editor->setPlainText(QStringLiteral("function draw() {\n    clear(1)\n}"));
    QTextCursor cursor = editor->textCursor();
    cursor.setPosition(22); // inside "clear(1)"
    editor->setTextCursor(cursor);
    pressKey(editor, Qt::Key_Slash, QStringLiteral("/"), Qt::ControlModifier);
    QCOMPARE(editor->toPlainText(), QStringLiteral("function draw() {\n    # clear(1)\n}"));
    // ...and the same shortcut removes the comment again.
    pressKey(editor, Qt::Key_Slash, QStringLiteral("/"), Qt::ControlModifier);
    QCOMPARE(editor->toPlainText(), QStringLiteral("function draw() {\n    clear(1)\n}"));

    // With a selection, every touched line is commented together, and the
    // unselected line stays untouched.
    QTextCursor selection(editor->document());
    selection.setPosition(0);
    selection.setPosition(30, QTextCursor::KeepAnchor); // through "    clear(1)"
    editor->setTextCursor(selection);
    pressKey(editor, Qt::Key_Slash, QStringLiteral("/"), Qt::ControlModifier);
    QCOMPARE(editor->toPlainText(),
             QStringLiteral("# function draw() {\n    # clear(1)\n}"));
    pressKey(editor, Qt::Key_Slash, QStringLiteral("/"), Qt::ControlModifier);
    QCOMPARE(editor->toPlainText(), QStringLiteral("function draw() {\n    clear(1)\n}"));
}

void TestUi::cursorLabelFollowsTheCaret() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString folder = dir.filePath(QStringLiteral("game"));
    QVERIFY(!makeProject(folder, QStringLiteral("Cursor Test")).isEmpty());

    MainWindow win;
    win.show();
    QVERIFY(win.openProjectAt(folder));
    auto *editor = win.findChild<QPlainTextEdit *>(QStringLiteral("codeEditor"));
    auto *label = win.findChild<QLabel *>(QStringLiteral("cursorPosition"));
    QVERIFY(editor);
    QVERIFY2(label, "line/column label missing from the editor bar");

    editor->setPlainText(QStringLiteral("let a = 1\nlet b = 2\n"));
    QTextCursor cursor(editor->document()->findBlockByNumber(1));
    cursor.movePosition(QTextCursor::Right, QTextCursor::MoveAnchor, 3);
    editor->setTextCursor(cursor);
    QCOMPARE(label->text(), QStringLiteral("Ln 2, Col 4"));
}

void TestUi::failedOpenKeepsCurrentProject() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString good = dir.filePath(QStringLiteral("good"));
    QVERIFY(!makeProject(good, QStringLiteral("Good Game")).isEmpty());

    // A folder that looks like a project but has a broken manifest.
    const QString bad = dir.filePath(QStringLiteral("bad"));
    QVERIFY(QDir().mkpath(bad));
    QFile f(bad + QStringLiteral("/bravo.project.json"));
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write("{ this is not json");
    f.close();

    MainWindow win;
    win.show();
    QVERIFY(win.openProjectAt(good));

    answerModalBox(QStringLiteral("OK"));
    QVERIFY(!win.openProjectAt(bad));

    auto *stack = win.findChild<QStackedWidget *>();
    QVERIFY(stack);
    QVERIFY(qobject_cast<Workspace *>(stack->currentWidget()) != nullptr);
    auto *name = win.findChild<QLabel *>(QStringLiteral("projectName"));
    QVERIFY(name);
    QCOMPARE(name->text(), QStringLiteral("Good Game"));
}

void TestUi::switchGuardCancelKeepsProject() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString first = dir.filePath(QStringLiteral("first"));
    const QString second = dir.filePath(QStringLiteral("second"));
    QVERIFY(!makeProject(first, QStringLiteral("First Game")).isEmpty());
    QVERIFY(!makeProject(second, QStringLiteral("Second Game")).isEmpty());

    MainWindow win;
    win.show();
    QVERIFY(win.openProjectAt(first));

    auto *editor = win.findChild<QPlainTextEdit *>(QStringLiteral("codeEditor"));
    QVERIFY(editor);
    editor->setPlainText(QStringLiteral("# unsaved work\nfunction draw() {\n    clear(0)\n}\n"));

    // Switching away while dirty asks first; Cancel keeps the current project.
    answerModalBox(QStringLiteral("Cancel"));
    QVERIFY(!win.openProjectAt(second));

    auto *name = win.findChild<QLabel *>(QStringLiteral("projectName"));
    QVERIFY(name);
    QCOMPARE(name->text(), QStringLiteral("First Game"));
    QVERIFY(win.windowTitle().startsWith(QStringLiteral("* First Game")));
    QVERIFY(!readAll(first + QStringLiteral("/src/main.es")).contains(
        QStringLiteral("# unsaved work")));

    // Answering Save writes the edit and then switches.
    answerModalBox(QStringLiteral("Save"));
    QVERIFY(win.openProjectAt(second));
    QCOMPARE(name->text(), QStringLiteral("Second Game"));
    QVERIFY(readAll(first + QStringLiteral("/src/main.es")).contains(
        QStringLiteral("# unsaved work")));
}

void TestUi::closeGuardCancelDiscard() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString folder = dir.filePath(QStringLiteral("game"));
    QVERIFY(!makeProject(folder, QStringLiteral("Close Test")).isEmpty());

    MainWindow win;
    win.show();
    QVERIFY(win.openProjectAt(folder));

    auto *editor = win.findChild<QPlainTextEdit *>(QStringLiteral("codeEditor"));
    QVERIFY(editor);
    editor->setPlainText(QStringLiteral("# unsaved\nfunction draw() {\n    clear(0)\n}\n"));

    // Cancel keeps the window open, still dirty, file untouched.
    answerModalBox(QStringLiteral("Cancel"));
    QVERIFY(!win.close());
    QVERIFY(win.isVisible());
    QVERIFY2(win.windowTitle().startsWith(QStringLiteral("* Close Test")),
             qPrintable(win.windowTitle()));
    QVERIFY(!readAll(folder + QStringLiteral("/src/main.es")).contains(
        QStringLiteral("# unsaved")));

    // Discard closes without writing the edit.
    answerModalBox(QStringLiteral("Discard"));
    QVERIFY(win.close());
    QVERIFY(!readAll(folder + QStringLiteral("/src/main.es")).contains(
        QStringLiteral("# unsaved")));
}

void TestUi::exportBuildsAndRefusesBrokenProjects() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString folder = dir.filePath(QStringLiteral("game"));
    QVERIFY(!makeProject(folder, QStringLiteral("Export Test")).isEmpty());

    MainWindow win;
    win.show();
    QVERIFY(win.openProjectAt(folder));

    auto *workspace = win.findChild<Workspace *>();
    auto *editor = win.findChild<QPlainTextEdit *>(QStringLiteral("codeEditor"));
    auto *exportButton = win.findChild<QPushButton *>(QStringLiteral("exportButton"));
    auto *exportStatus = win.findChild<QLabel *>(QStringLiteral("exportStatus"));
    QVERIFY(workspace && editor && exportButton && exportStatus);
    QVERIFY(exportButton->isEnabled());
    QVERIFY(exportStatus->text().contains(QStringLiteral("not built")));

    QAction *exportAction = actionWithShortcut(&win, QKeySequence(QStringLiteral("Ctrl+E")));
    QVERIFY2(exportAction, "Ctrl+E export action missing");
    QVERIFY(exportAction->isEnabled());

    // Export builds from the editors, so unsaved text is saved first.
    const QString edited = editor->toPlainText() + QStringLiteral("# export check\n");
    editor->setPlainText(edited);
    QVERIFY(workspace->isDirty());

    const QString packagePath = folder + QStringLiteral("/exports/export-test.brv");
    QVERIFY(!QFileInfo::exists(packagePath));
    answerModalBox(QStringLiteral("OK"));
    exportButton->click();

    QVERIFY2(QFileInfo::exists(packagePath), qPrintable(packagePath));
    QCOMPARE(readAll(folder + QStringLiteral("/src/main.es")), edited);
    QVERIFY(!workspace->isDirty());
    QVERIFY(!win.windowTitle().startsWith(QStringLiteral("*")));
    QVERIFY2(exportStatus->text().contains(QStringLiteral("export-test.brv")),
             qPrintable(exportStatus->text()));
    QVERIFY(exportStatus->text().contains(QStringLiteral("files")));
    QVERIFY(exportStatus->property("preview").toString() != QStringLiteral("error"));
    QVERIFY(anyContains(logLines(&win), QStringLiteral("Export: wrote")));

    // The package is a real ZIP carrying what Bravo needs.
    const QByteArray archive = readBytes(packagePath);
    QVERIFY(!archive.isEmpty());
    QMap<QString, QByteArray> entries;
    QString zipError;
    QVERIFY2(readZip(archive, &entries, &zipError), qPrintable(zipError));
    QVERIFY(entries.contains(QStringLiteral("manifest.json")));
    QVERIFY(entries.contains(QStringLiteral("src/main.es")));
    QVERIFY(entries.contains(QStringLiteral("assets/palette.json")));
    QVERIFY(entries.contains(QStringLiteral("assets/sprites.png")));
    QVERIFY(entries.contains(QStringLiteral("assets/sprites.json")));
    QCOMPARE(QString::fromUtf8(entries.value(QStringLiteral("src/main.es"))), edited);
    const QJsonObject manifest =
        QJsonDocument::fromJson(entries.value(QStringLiteral("manifest.json"))).object();
    QCOMPARE(manifest.value(QStringLiteral("id")).toString(), QStringLiteral("bravoge.export-test"));
    QCOMPARE(manifest.value(QStringLiteral("title")).toString(), QStringLiteral("Export Test"));

    // Exporting the unchanged project again gives the same bytes.
    answerModalBox(QStringLiteral("OK"));
    exportAction->trigger();
    QCOMPARE(readBytes(packagePath), archive);

    // Editing after a successful export says the package is out of date.
    editor->setPlainText(edited + QStringLiteral("# changed after export\n"));
    QVERIFY2(exportStatus->text().contains(QStringLiteral("Export out of date")),
             qPrintable(exportStatus->text()));

    // A script with an error Bravo would reject: Export refuses and writes nothing.
    editor->setPlainText(QStringLiteral("function draw() {\n    let broken = \"not closed\n}\n"));
    QVERIFY(workspace->isDirty());
    answerModalBox(QStringLiteral("OK"));
    exportButton->click();
    QVERIFY2(exportStatus->text().contains(QStringLiteral("Export refused")),
             qPrintable(exportStatus->text()));
    QVERIFY(exportStatus->text().contains(QStringLiteral("1 error")));
    QVERIFY(exportStatus->property("preview").toString() == QStringLiteral("error"));
    QVERIFY(anyContains(logLines(&win), QStringLiteral("ERROR")));
    QVERIFY(anyContains(logLines(&win), QStringLiteral("not closed")));
    QVERIFY(anyContains(logLines(&win), QStringLiteral("Export refused")));
    QCOMPARE(readBytes(packagePath), archive); // the earlier package stays as it was
    QVERIFY(!workspace->isDirty()); // the text was saved, only the export was refused

    // Fixing the script makes Export succeed again with the same bytes.
    editor->setPlainText(edited);
    answerModalBox(QStringLiteral("OK"));
    exportButton->click();
    QVERIFY2(exportStatus->text().contains(QStringLiteral("export-test.brv")),
             qPrintable(exportStatus->text()));
    QCOMPARE(readBytes(packagePath), archive);
}

void TestUi::spriteEditorPaintsUndoRedoSavesAndRefreshesMapTiles() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString folder = dir.filePath(QStringLiteral("game"));
    QVERIFY(!makeProject(folder, QStringLiteral("Sprite Test")).isEmpty());

    MainWindow win;
    win.show();
    QVERIFY(win.openProjectAt(folder));

    auto *workspace = win.findChild<Workspace *>();
    auto *sprites = workspace ? workspace->spriteEditor() : nullptr;
    QVERIFY(workspace && sprites);
    QVERIFY(sprites->hasDocument());
    QVERIFY(!sprites->isDirty());
    QCOMPARE(sprites->document().width, 32);
    QCOMPARE(sprites->document().height, 16);
    QCOMPARE(sprites->document().sprites.size(), 4);

    // sprites.json stores the sprites in a JSON object, so they come back in
    // name order and the first one starts selected.
    QCOMPARE(sprites->selectedSprite(), QStringLiteral("gem"));
    auto *spriteList = win.findChild<QListWidget *>(QStringLiteral("spriteList"));
    QVERIFY(spriteList);
    QCOMPARE(spriteList->count(), 4);
    QVERIFY(spriteList->item(0)->text().contains(QStringLiteral("gem  -  8x8 at 8,0")));
    sprites->selectSprite(QStringLiteral("hero"));
    QCOMPARE(sprites->selectedSprite(), QStringLiteral("hero"));
    QCOMPARE(spriteList->currentItem()->data(Qt::UserRole).toString(), QStringLiteral("hero"));

    auto *canvas = win.findChild<QWidget *>(QStringLiteral("pixelCanvas"));
    QVERIFY2(canvas, "pixel canvas missing");
    auto *paletteInfo = win.findChild<QLabel *>(QStringLiteral("paletteInfo"));
    QVERIFY(paletteInfo);
    QVERIFY(paletteInfo->text().contains(QStringLiteral("16 colours")));

    // Pencil paints only inside the selected sprite.
    sprites->selectColor(4);
    sprites->setTool(SpriteEditor::Tool::Pencil);
    QVERIFY(sprites->canPaintAt(1, 7));
    QVERIFY(!sprites->canPaintAt(8, 7)); // the gem starts at x = 8
    QVERIFY(sprites->paintAt(1, 7));
    QCOMPARE(int(sprites->document().pixel(1, 7)), 4);
    QVERIFY(sprites->isDirty());
    QVERIFY(workspace->isDirty());
    QCOMPARE(int(sprites->document().pixel(8, 7)), 0); // neighbour untouched
    QVERIFY(sprites->statusLabel()->text().contains(QStringLiteral("hero")));

    // Painting the same pixel with the same colour changes nothing.
    QVERIFY(!sprites->paintAt(1, 7));

    // Drawing outside the selection is refused with a spoken reason.
    QVERIFY(!sprites->paintAt(8, 7));
    QVERIFY2(sprites->statusLabel()->text().contains(QStringLiteral("Outside \"hero\"")),
             qPrintable(sprites->statusLabel()->text()));
    QCOMPARE(int(sprites->document().pixel(8, 7)), 0);
    QCOMPARE(int(sprites->document().pixel(9, 7)), 0);

    // Undo / redo.
    QCOMPARE(sprites->undoDepth(), 1);
    QVERIFY(sprites->undo());
    QCOMPARE(int(sprites->document().pixel(1, 7)), 0);
    QVERIFY(sprites->redo());
    QCOMPARE(int(sprites->document().pixel(1, 7)), 4);
    QCOMPARE(sprites->redoDepth(), 0);

    // Eraser paints the transparent index; undo brings the pixel back.
    sprites->setTool(SpriteEditor::Tool::Eraser);
    QVERIFY(sprites->paintAt(1, 7));
    QCOMPARE(int(sprites->document().pixel(1, 7)), 0);
    QVERIFY(sprites->undo());
    QCOMPARE(int(sprites->document().pixel(1, 7)), 4);

    // Fill stays inside the selected sprite's rectangle.
    sprites->selectSprite(QStringLiteral("gem"));
    QCOMPARE(sprites->selectedSprite(), QStringLiteral("gem"));
    sprites->selectColor(4);
    sprites->setTool(SpriteEditor::Tool::Fill);
    QVERIFY(sprites->paintAt(8, 0)); // gem pixel (0, 0) was transparent
    QCOMPARE(int(sprites->document().pixel(8, 0)), 4);
    QCOMPARE(int(sprites->document().pixel(11, 0)), 3); // pink centre of the gem stays
    QCOMPARE(int(sprites->document().pixel(10, 0)), 4);  // transparent rim joined the fill
    QCOMPARE(int(sprites->document().pixel(0, 0)), 0);  // hero's corner untouched
    QVERIFY(sprites->undo());
    QCOMPARE(int(sprites->document().pixel(8, 0)), 0);

    // Picker takes the colour under the cursor.
    sprites->selectColor(1);
    sprites->setTool(SpriteEditor::Tool::Picker);
    QVERIFY(sprites->paintAt(11, 2)); // white highlight in the gem
    QCOMPARE(sprites->currentColorIndex(), 14);

    // A new sprite grows the sheet, is placed right of the others and shows up
    // in the Map tool's tile picker at once.
    auto *tileList = win.findChild<QListWidget *>(QStringLiteral("mapTileList"));
    QVERIFY(tileList);
    QCOMPARE(tileList->count(), 5); // Erase + four sprites
    QString reason;
    QVERIFY2(sprites->addSprite(QStringLiteral("extra"), 8, 8, &reason), qPrintable(reason));
    QCOMPARE(sprites->selectedSprite(), QStringLiteral("extra"));
    const SpriteRect *extra = sprites->document().findSprite(QStringLiteral("extra"));
    QVERIFY(extra);
    QCOMPARE(extra->x, 32);
    QCOMPARE(extra->w, 8);
    QCOMPARE(sprites->document().width, 40);
    QCOMPARE(tileList->count(), 6);
    bool listed = false;
    for (int i = 0; i < tileList->count(); ++i) {
        if (tileList->item(i)->data(Qt::UserRole).toString() == QStringLiteral("extra")) listed = true;
    }
    QVERIFY2(listed, "new sprite missing from the map tile picker");

    // Names are validated: an existing or invalid name is refused with a reason.
    QString why;
    QVERIFY(!sprites->addSprite(QStringLiteral("hero"), 8, 8, &why));
    QVERIFY(why.contains(QStringLiteral("already exists")));
    QVERIFY(!sprites->addSprite(QStringLiteral("bad name!"), 8, 8, &why));
    QVERIFY(!why.isEmpty());

    // Save writes palette, PNG and JSON; the sheet reloads with all changes.
    QString error;
    QVERIFY2(sprites->save(&error), qPrintable(error));
    QVERIFY(!sprites->isDirty());
    QVERIFY(!workspace->isDirty());
    QVERIFY(QFileInfo::exists(folder + QStringLiteral("/assets/sprites.png")));
    QVERIFY(QFileInfo::exists(folder + QStringLiteral("/assets/sprites.json")));
    const Project project = ProjectStore::open(folder).project;
    SpriteDocument doc;
    Palette pal;
    QString loadError;
    QVERIFY2(loadSpriteDocument(project, &doc, &pal, &loadError), qPrintable(loadError));
    QCOMPARE(doc.width, 40);
    QCOMPARE(doc.height, 16);
    QCOMPARE(doc.sprites.size(), 5);
    QVERIFY(doc.findSprite(QStringLiteral("extra")) != nullptr);
    QCOMPARE(int(doc.pixel(1, 7)), 4);
    QCOMPARE(pal.colors.size(), 16);
}

void TestUi::paletteSelectionAndEditMarkDirty() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString folder = dir.filePath(QStringLiteral("game"));
    QVERIFY(!makeProject(folder, QStringLiteral("Palette Test")).isEmpty());

    MainWindow win;
    win.show();
    QVERIFY(win.openProjectAt(folder));

    auto *workspace = win.findChild<Workspace *>();
    auto *sprites = workspace ? workspace->spriteEditor() : nullptr;
    QVERIFY(workspace && sprites && sprites->hasDocument());

    // All 16 colours are visible as swatches without opening a window.
    for (int i = 0; i < 16; ++i) {
        QVERIFY2(win.findChild<QToolButton *>(QStringLiteral("paletteSwatch_%1").arg(i)),
                 qPrintable(QStringLiteral("paletteSwatch_%1 missing").arg(i)));
    }

    auto *swatch = win.findChild<QToolButton *>(QStringLiteral("paletteSwatch_5"));
    QVERIFY(swatch);
    QVERIFY(swatch->isEnabled());
    swatch->click();
    QCOMPARE(sprites->currentColorIndex(), 5);

    auto *colorLabel = win.findChild<QLabel *>(QStringLiteral("selectedColorLabel"));
    QVERIFY2(colorLabel, "selected colour label missing");
    QVERIFY2(colorLabel->text().contains(QStringLiteral("Selected colour: 5")),
             qPrintable(colorLabel->text()));
    QVERIFY(colorLabel->text().contains(QStringLiteral("#F59E0B")));

    // Picking the transparent index says so in words, not only in colour.
    auto *swatch0 = win.findChild<QToolButton *>(QStringLiteral("paletteSwatch_0"));
    QVERIFY(swatch0);
    swatch0->click();
    QCOMPARE(sprites->currentColorIndex(), 0);
    QVERIFY(colorLabel->text().contains(QStringLiteral("(transparent)")));

    // Changing a palette colour updates the swatch, marks work unsaved and
    // reaches the Map tool's tiles.
    QVERIFY(!sprites->isDirty());
    QVERIFY(sprites->changePaletteColor(5, QColor(QStringLiteral("#123456"))));
    QVERIFY(sprites->isDirty());
    QVERIFY(workspace->isDirty());
    QCOMPARE(sprites->palette().colors.at(5), QColor(QStringLiteral("#123456")));
    swatch = win.findChild<QToolButton *>(QStringLiteral("paletteSwatch_5"));
    QVERIFY(swatch);
    QVERIFY2(swatch->toolTip().contains(QStringLiteral("#123456")), qPrintable(swatch->toolTip()));
    auto *mapEditor = workspace->mapEditor();
    QVERIFY(mapEditor);
    QCOMPARE(mapEditor->palette().colors.at(5), QColor(QStringLiteral("#123456")));
    // The same colour again changes nothing.
    QVERIFY(!sprites->changePaletteColor(5, QColor(QStringLiteral("#123456"))));
    QCOMPARE(sprites->undoDepth(), 1);

    // A palette edit is undoable and redoable like a pixel change.
    QVERIFY(sprites->undo());
    QCOMPARE(sprites->palette().colors.at(5), QColor(QStringLiteral("#F59E0B")));
    swatch = win.findChild<QToolButton *>(QStringLiteral("paletteSwatch_5"));
    QVERIFY(swatch && swatch->toolTip().contains(QStringLiteral("#F59E0B")));
    QCOMPARE(mapEditor->palette().colors.at(5), QColor(QStringLiteral("#F59E0B")));
    QVERIFY(sprites->redo());
    QCOMPARE(sprites->palette().colors.at(5), QColor(QStringLiteral("#123456")));
    QCOMPARE(mapEditor->palette().colors.at(5), QColor(QStringLiteral("#123456")));

    QString error;
    QVERIFY2(workspace->saveAssets(&error), qPrintable(error));
    QVERIFY(!workspace->isDirty());
    QVERIFY(readAll(folder + QStringLiteral("/assets/palette.json"))
                .contains(QStringLiteral("#123456")));
    const Project project = ProjectStore::open(folder).project;
    SpriteDocument doc;
    Palette pal;
    QString loadError;
    QVERIFY2(loadSpriteDocument(project, &doc, &pal, &loadError), qPrintable(loadError));
    QCOMPARE(pal.colors.size(), 16);
    QCOMPARE(pal.colors.at(5), QColor(QStringLiteral("#123456")));
}

void TestUi::mapEditorCreatesPaintsUndoSavesAndResizes() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString folder = dir.filePath(QStringLiteral("game"));
    QVERIFY(!makeProject(folder, QStringLiteral("Map Test")).isEmpty());

    MainWindow win;
    win.show();
    QVERIFY(win.openProjectAt(folder));

    auto *workspace = win.findChild<Workspace *>();
    auto *maps = workspace ? workspace->mapEditor() : nullptr;
    QVERIFY(workspace && maps);
    QVERIFY(!maps->hasMap()); // a new project starts without a map
    QVERIFY(!maps->isDirty());
    QVERIFY2(win.findChild<QWidget *>(QStringLiteral("mapCanvas")), "map canvas missing");
    QVERIFY2(win.findChild<QWidget *>(QStringLiteral("mapPreview")), "whole-map preview missing");

    auto *tileList = win.findChild<QListWidget *>(QStringLiteral("mapTileList"));
    auto *selector = win.findChild<QComboBox *>(QStringLiteral("mapSelector"));
    auto *status = win.findChild<QLabel *>(QStringLiteral("mapStatus"));
    auto *tileLabel = win.findChild<QLabel *>(QStringLiteral("mapTileLabel"));
    auto *previewInfo = win.findChild<QLabel *>(QStringLiteral("mapPreviewInfo"));
    auto *saveButton = win.findChild<QPushButton *>(QStringLiteral("mapSaveButton"));
    QVERIFY(tileList && selector && status && tileLabel && previewInfo && saveButton);
    QCOMPARE(tileList->count(), 5); // Erase + hero, gem, tile, grass from the sheet
    QCOMPARE(tileList->item(0)->data(Qt::UserRole).toString(), QString());
    QVERIFY(tileList->item(0)->text().contains(QStringLiteral("Erase")));
    QVERIFY(!selector->isEnabled());
    QVERIFY(!saveButton->isEnabled());

    // Create a 4 x 3 map: it is dirty until saved.
    QString error;
    QVERIFY2(maps->createMap(QStringLiteral("Garden"), QStringLiteral("garden"), 4, 3, &error),
             qPrintable(error));
    QVERIFY(maps->hasMap());
    QVERIFY(maps->isDirty());
    QVERIFY(workspace->isDirty());
    QCOMPARE(maps->currentStem(), QStringLiteral("garden"));
    QCOMPARE(maps->document().width, 4);
    QCOMPARE(maps->document().height, 3);
    QCOMPARE(maps->document().cells.size(), 12);
    QCOMPARE(maps->document().tileSize, 8);
    QCOMPARE(selector->count(), 1);
    QCOMPARE(selector->currentText(), QStringLiteral("garden"));
    QVERIFY(selector->isEnabled());
    QVERIFY(saveButton->isEnabled());
    QVERIFY(status->text().contains(QStringLiteral("unsaved changes")));
    QVERIFY(previewInfo->text().contains(QStringLiteral("4 x 3 tiles")));
    QVERIFY(previewInfo->text().contains(QStringLiteral("32 x 24 px")));

    // A second map with the same file name would overwrite: refused.
    QVERIFY(!maps->createMap(QStringLiteral("Other"), QStringLiteral("garden"), 2, 2, &error));
    QVERIFY(error.contains(QStringLiteral("already exists")));
    QVERIFY(!maps->createMap(QStringLiteral("Other"), QStringLiteral("bad name"), 2, 2, &error));
    QVERIFY(!maps->createMap(QStringLiteral("Other"), QStringLiteral("other"), 0, 2, &error));

    // Paint tiles from the sheet; painting the same tile again is a no-op.
    maps->selectTile(QStringLiteral("grass"));
    QVERIFY(tileLabel->text().contains(QStringLiteral("grass")));
    QVERIFY(maps->paintCell(0, 0));
    QCOMPARE(maps->document().cell(0, 0), QStringLiteral("grass"));
    QVERIFY(!maps->paintCell(0, 0));
    QVERIFY(maps->paintCell(3, 2));
    QCOMPARE(maps->document().cell(3, 2), QStringLiteral("grass"));
    QVERIFY(!maps->paintCell(4, 0));  // out of bounds
    QVERIFY(!maps->paintCell(-1, 0));
    QCOMPARE(maps->undoDepth(), 2);

    // A tile name that is not on the sprite sheet is refused with a reason.
    maps->selectTile(QStringLiteral("missing"));
    QVERIFY(tileLabel->text().contains(QStringLiteral("blocked")));
    QVERIFY(!maps->paintCell(1, 0));
    QVERIFY(maps->document().cell(1, 0).isEmpty());
    QVERIFY2(status->text().contains(QStringLiteral("not on the sprite sheet")),
             qPrintable(status->text()));
    QCOMPARE(maps->undoDepth(), 2);

    // Erase (and the empty selection) clear a cell; undo/redo step through it.
    QVERIFY(maps->eraseCell(0, 0));
    QVERIFY(maps->document().cell(0, 0).isEmpty());
    QVERIFY(!maps->eraseCell(0, 0)); // already empty
    QCOMPARE(maps->undoDepth(), 3);
    QVERIFY(maps->undo());
    QCOMPARE(maps->document().cell(0, 0), QStringLiteral("grass"));
    QVERIFY(maps->redo());
    QVERIFY(maps->document().cell(0, 0).isEmpty());
    QVERIFY(maps->undo());
    QCOMPARE(maps->document().cell(0, 0), QStringLiteral("grass"));
    QCOMPARE(maps->redoDepth(), 1);

    maps->selectTile(QString()); // Erase (empty cell)
    QVERIFY(maps->eraseCell(3, 2));
    QVERIFY(maps->document().cell(3, 2).isEmpty());
    QVERIFY(maps->undo());
    QCOMPARE(maps->document().cell(3, 2), QStringLiteral("grass"));

    // Resizing keeps the overlapping cells and blanks the new ones.
    QVERIFY2(maps->resizeMap(6, 5, &error), qPrintable(error));
    QCOMPARE(maps->document().width, 6);
    QCOMPARE(maps->document().height, 5);
    QCOMPARE(maps->document().cells.size(), 30);
    QCOMPARE(maps->document().cell(0, 0), QStringLiteral("grass"));
    QCOMPARE(maps->document().cell(3, 2), QStringLiteral("grass"));
    QVERIFY(maps->document().cell(5, 4).isEmpty());
    QVERIFY(maps->undo()); // the resize is undoable too
    QCOMPARE(maps->document().width, 4);
    QCOMPARE(maps->document().height, 3);
    QCOMPARE(maps->document().cell(3, 2), QStringLiteral("grass"));
    QVERIFY(maps->redo());
    QCOMPARE(maps->document().width, 6);
    QCOMPARE(maps->document().height, 5);

    // Zoom only changes the view, never the map.
    const int zoomBefore = maps->zoom();
    maps->zoomIn();
    QCOMPARE(maps->zoom(), zoomBefore + 1);
    auto *zoomLabel = win.findChild<QLabel *>(QStringLiteral("mapZoomLabel"));
    QVERIFY(zoomLabel);
    QCOMPARE(zoomLabel->text(), QStringLiteral("Zoom: %1%").arg((zoomBefore + 1) * 100));
    maps->zoomOut();
    QCOMPARE(maps->zoom(), zoomBefore);
    QVERIFY(maps->isDirty());

    // Saving writes assets/maps/garden.json and reloads identically.
    QVERIFY2(maps->save(&error), qPrintable(error));
    QVERIFY(!maps->isDirty());
    QVERIFY(!workspace->isDirty());
    QVERIFY(status->text().contains(QStringLiteral("saved")));
    const QString mapPath = folder + QStringLiteral("/assets/maps/garden.json");
    QVERIFY(QFileInfo::exists(mapPath));
    const Project project = ProjectStore::open(folder).project;
    TileMapDocument doc;
    QString loadError;
    QVERIFY2(loadMapDocument(project, QStringLiteral("garden"), &doc, &loadError),
             qPrintable(loadError));
    QCOMPARE(doc.name, QStringLiteral("Garden"));
    QCOMPARE(doc.tileSize, 8);
    QCOMPARE(doc.width, 6);
    QCOMPARE(doc.height, 5);
    QCOMPARE(doc.cell(0, 0), QStringLiteral("grass"));
    QCOMPARE(doc.cell(3, 2), QStringLiteral("grass"));
    QVERIFY(doc.cell(1, 1).isEmpty());

    // A broken map file is reported, not silently treated as an empty map, and
    // the other map still opens.
    QVERIFY(writeBytes(folder + QStringLiteral("/assets/maps/a_broken.json"),
                       QByteArray("{ not json")));
    QString setError;
    QVERIFY(maps->setProject(project, maps->sprites(), maps->palette(), &setError));
    QVERIFY(anyContains(logLines(&win), QStringLiteral("Maps: cannot open assets/maps/a_broken.json")));
    QCOMPARE(maps->currentStem(), QStringLiteral("garden"));
    QCOMPARE(maps->document().cell(3, 2), QStringLiteral("grass"));
    QCOMPARE(selector->count(), 2);

    // Deleting removes the file and leaves no map open.
    QVERIFY2(maps->deleteCurrentMap(&error), qPrintable(error));
    QVERIFY(!maps->hasMap());
    QVERIFY(!QFileInfo::exists(mapPath));
    QVERIFY(!maps->isDirty());
}

void TestUi::audioPanelImportsAndRemovesSounds() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString folder = dir.filePath(QStringLiteral("game"));
    QVERIFY(!makeProject(folder, QStringLiteral("Audio Test")).isEmpty());

    MainWindow win;
    win.show();
    QVERIFY(win.openProjectAt(folder));

    auto *workspace = win.findChild<Workspace *>();
    auto *panel = workspace ? workspace->audioPanel() : nullptr;
    QVERIFY(workspace && panel);
    QVERIFY(panel->isOpen());
    QCOMPARE(panel->soundCount(), 0);
    QVERIFY(panel->sounds().isEmpty());

    auto *list = win.findChild<QListWidget *>(QStringLiteral("audioList"));
    auto *status = win.findChild<QLabel *>(QStringLiteral("audioStatus"));
    auto *removeButton = win.findChild<QPushButton *>(QStringLiteral("audioRemoveButton"));
    auto *nameEdit = win.findChild<QLineEdit *>(QStringLiteral("audioNameEdit"));
    QVERIFY(list && status && removeButton && nameEdit);
    QCOMPARE(list->count(), 0);
    QVERIFY(!removeButton->isEnabled()); // nothing selected to remove

    QCOMPARE(AudioPanel::suggestSoundName(QStringLiteral("C:/tmp/My Sound.WAV")),
             QStringLiteral("my_sound"));

    // Import a real PCM WAV from outside the project.
    const QString source = dir.filePath(QStringLiteral("win.wav"));
    QVERIFY(writeBytes(source, makeWav(22050, 1, 16, 2205)));
    QString error;
    QVERIFY2(panel->importWav(source, QStringLiteral("win"), &error), qPrintable(error));
    QCOMPARE(panel->soundCount(), 1);
    QCOMPARE(panel->sounds().first().id, QStringLiteral("assets/audio/win"));
    QCOMPARE(panel->sounds().first().relative, QStringLiteral("assets/audio/win.wav"));
    QVERIFY(panel->sounds().first().valid);
    QCOMPARE(panel->sounds().first().info.rate, 22050);
    QCOMPARE(panel->selectedId(), QStringLiteral("assets/audio/win"));
    QVERIFY(QFileInfo::exists(folder + QStringLiteral("/assets/audio/win.wav")));
    QCOMPARE(list->count(), 1);
    QVERIFY2(list->item(0)->text().contains(QStringLiteral("assets/audio/win  -  OK")),
             qPrintable(list->item(0)->text()));
    QVERIFY(list->item(0)->text().contains(QStringLiteral("22050 Hz, mono, 16-bit PCM")));
    QVERIFY(list->item(0)->toolTip().contains(QStringLiteral("play(\"assets/audio/win\")")));
    QVERIFY2(status->text().contains(QStringLiteral("play(\"assets/audio/win\")")),
             qPrintable(status->text()));
    QVERIFY(status->property("preview").toString() != QStringLiteral("error"));
    QVERIFY(removeButton->isEnabled());
    QVERIFY(anyContains(logLines(&win), QStringLiteral("Audio: imported assets/audio/win.wav")));

    // The original file stays where it was; the project has its own copy.
    QVERIFY(QFileInfo::exists(source));

    // Refusals explain themselves and change nothing.
    QVERIFY(!panel->importWav(source, QStringLiteral("win"), &error));
    QVERIFY2(error.contains(QStringLiteral("already exists")), qPrintable(error));
    QVERIFY(status->property("preview").toString() == QStringLiteral("error"));
    QVERIFY(anyContains(logLines(&win), QStringLiteral("Audio: A sound named \"win\" already exists")));
    QCOMPARE(panel->soundCount(), 1);

    QVERIFY(!panel->importWav(source, QStringLiteral("Bad Name!"), &error));
    QVERIFY(error.contains(QStringLiteral("Sound name")));

    const QString badSource = dir.filePath(QStringLiteral("bad.wav"));
    QVERIFY(writeBytes(badSource, QByteArray("this is not a wav file")));
    QVERIFY(!panel->importWav(badSource, QStringLiteral("bad"), &error));
    QVERIFY2(error.contains(QStringLiteral("bad.wav")), qPrintable(error));
    QCOMPARE(panel->soundCount(), 1);
    QVERIFY(!QFileInfo::exists(folder + QStringLiteral("/assets/audio/bad.wav")));

    // A broken file put in assets/audio by hand is listed as INVALID with the
    // reason, and can be removed from the panel.
    QVERIFY(writeBytes(folder + QStringLiteral("/assets/audio/broken.wav"),
                       QByteArray("RIFF", 4)));
    panel->refresh();
    QCOMPARE(panel->soundCount(), 2);
    QCOMPARE(list->count(), 2);
    int brokenRow = -1;
    for (int i = 0; i < list->count(); ++i) {
        if (list->item(i)->data(Qt::UserRole).toString() == QStringLiteral("assets/audio/broken"))
            brokenRow = i;
    }
    QVERIFY(brokenRow >= 0);
    QVERIFY2(list->item(brokenRow)->text().contains(QStringLiteral("INVALID")),
             qPrintable(list->item(brokenRow)->text()));
    const QVector<SoundFile> allSounds = panel->sounds();
    const SoundFile *broken = nullptr;
    for (const SoundFile &s : allSounds) {
        if (s.id == QStringLiteral("assets/audio/broken")) broken = &s;
    }
    QVERIFY(broken && !broken->valid && !broken->error.isEmpty());

    QVERIFY2(panel->removeSoundById(QStringLiteral("assets/audio/broken"), &error),
             qPrintable(error));
    QCOMPARE(panel->soundCount(), 1);
    QVERIFY(!QFileInfo::exists(folder + QStringLiteral("/assets/audio/broken.wav")));
    QVERIFY(anyContains(logLines(&win), QStringLiteral("Audio: removed assets/audio/broken.wav")));

    // Removing the last sound is confirmed in the Log and leaves an empty list.
    QVERIFY2(panel->removeSoundById(QStringLiteral("assets/audio/win"), &error),
             qPrintable(error));
    QCOMPARE(panel->soundCount(), 0);
    QCOMPARE(list->count(), 0);
    QVERIFY(!QFileInfo::exists(folder + QStringLiteral("/assets/audio/win.wav")));
    QVERIFY(status->text().contains(QStringLiteral("Removed assets/audio/win.wav")));
    QVERIFY(!removeButton->isEnabled());
    QVERIFY(anyContains(logLines(&win), QStringLiteral("Audio: removed assets/audio/win.wav")));

    // Removing something that is not there fails with a clear message.
    QVERIFY(!panel->removeSoundById(QStringLiteral("assets/audio/win"), &error));
    QVERIFY(!error.isEmpty());
}

void TestUi::toolButtonsSwitchPages() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString folder = dir.filePath(QStringLiteral("game"));
    QVERIFY(!makeProject(folder, QStringLiteral("Tools Test")).isEmpty());

    MainWindow win;
    win.show();
    QVERIFY(win.openProjectAt(folder));

    auto *workspace = win.findChild<Workspace *>();
    auto *stack = win.findChild<QStackedWidget *>(QStringLiteral("toolStack"));
    auto *editor = win.findChild<QPlainTextEdit *>(QStringLiteral("codeEditor"));
    auto *codeTool = win.findChild<QToolButton *>(QStringLiteral("codeTool"));
    auto *spriteTool = win.findChild<QToolButton *>(QStringLiteral("spriteTool"));
    auto *mapTool = win.findChild<QToolButton *>(QStringLiteral("mapTool"));
    auto *audioTool = win.findChild<QToolButton *>(QStringLiteral("audioTool"));
    QVERIFY(workspace && stack && editor && codeTool && spriteTool && mapTool && audioTool);
    QCOMPARE(workspace->currentTool(), Workspace::Tool::Code);
    QVERIFY(stack->currentWidget() == editor->parentWidget());
    QVERIFY(codeTool->isChecked());

    spriteTool->click();
    QCOMPARE(workspace->currentTool(), Workspace::Tool::Sprites);
    QVERIFY(stack->currentWidget() == workspace->spriteEditor());
    QVERIFY(spriteTool->isChecked());
    QVERIFY(!codeTool->isChecked());

    mapTool->click();
    QCOMPARE(workspace->currentTool(), Workspace::Tool::Map);
    QVERIFY(stack->currentWidget() == workspace->mapEditor());
    QVERIFY(mapTool->isChecked());

    audioTool->click();
    QCOMPARE(workspace->currentTool(), Workspace::Tool::Audio);
    QVERIFY(stack->currentWidget() == workspace->audioPanel());
    QVERIFY(audioTool->isChecked());

    auto *roomsTool = win.findChild<QToolButton *>(QStringLiteral("roomsTool"));
    auto *uiTool = win.findChild<QToolButton *>(QStringLiteral("uiTool"));
    auto *threeDTool = win.findChild<QToolButton *>(QStringLiteral("threeDTool"));
    QVERIFY(roomsTool && uiTool && threeDTool);

    roomsTool->click();
    QCOMPARE(workspace->currentTool(), Workspace::Tool::Rooms);
    QVERIFY(stack->currentWidget() == workspace->roomsEditor());
    QVERIFY(roomsTool->isChecked());

    uiTool->click();
    QCOMPARE(workspace->currentTool(), Workspace::Tool::Ui);
    QVERIFY(stack->currentWidget() == workspace->uiEditor());
    QVERIFY(uiTool->isChecked());

    threeDTool->click();
    QCOMPARE(workspace->currentTool(), Workspace::Tool::ThreeD);
    QVERIFY(stack->currentWidget() == workspace->threeDEditor());
    QVERIFY(threeDTool->isChecked());

    // Switching tools never edits anything.
    QVERIFY(!workspace->isDirty());

    // Clicking the active tool again keeps it selected (auto-exclusive).
    audioTool->click();
    QCOMPARE(workspace->currentTool(), Workspace::Tool::Audio);
    QVERIFY(audioTool->isChecked());

    codeTool->click();
    QCOMPARE(workspace->currentTool(), Workspace::Tool::Code);
    QVERIFY(codeTool->isChecked());
    QVERIFY(stack->currentWidget() == editor->parentWidget());

    // Jumping to a line from the Problems list brings the Code page back.
    mapTool->click();
    workspace->goToLine(2);
    QCOMPARE(workspace->currentTool(), Workspace::Tool::Code);
    QVERIFY(stack->currentWidget() == editor->parentWidget());
}

void TestUi::autosaveRecoveryRestoresAndDiscardRemoves() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString folder = dir.filePath(QStringLiteral("game"));
    QVERIFY(!makeProject(folder, QStringLiteral("Recovery Test")).isEmpty());

    const Project project = ProjectStore::open(folder).project;
    QVERIFY(project.isOpen());

    const QString scriptPath = folder + QStringLiteral("/src/main.es");
    const QString mapPath = folder + QStringLiteral("/assets/maps/garden.json");
    const QString recoveryPath = folder + QStringLiteral("/.bravoge/recovery.json");
    const QString originalScript = readAll(scriptPath);
    QVERIFY(!originalScript.isEmpty());
    QVERIFY(!QFileInfo::exists(recoveryPath));
    const QString unsavedScript = originalScript + QStringLiteral("\n# unsaved autosave edit\n");

    {
        MainWindow win;
        win.show();
        QVERIFY(win.openProjectAt(folder));
        auto *workspace = win.findChild<Workspace *>();
        auto *editor = win.findChild<QPlainTextEdit *>(QStringLiteral("codeEditor"));
        QVERIFY(workspace && editor);
        QVERIFY(!workspace->isDirty());

        // Nothing unsaved: autosave writes nothing.
        QVERIFY(!workspace->autosaveNow());
        QVERIFY(!QFileInfo::exists(recoveryPath));

        // Unsaved work in all three places: script, sprite and a new map.
        editor->setPlainText(unsavedScript);
        auto *sprites = workspace->spriteEditor();
        QVERIFY(sprites);
        sprites->selectSprite(QStringLiteral("hero"));
        sprites->selectColor(4);
        sprites->setTool(SpriteEditor::Tool::Pencil);
        QVERIFY(sprites->paintAt(1, 7));

        auto *maps = workspace->mapEditor();
        QVERIFY(maps);
        QString error;
        QVERIFY2(maps->createMap(QStringLiteral("Garden"), QStringLiteral("garden"), 4, 3, &error),
                 qPrintable(error));
        maps->selectTile(QStringLiteral("grass"));
        QVERIFY(maps->paintCell(1, 1));
        QVERIFY(workspace->isDirty());

        QVERIFY(workspace->autosaveNow());
        QVERIFY2(QFileInfo::exists(recoveryPath), qPrintable(recoveryPath));

        // The autosave copy never replaces the real project files.
        QCOMPARE(readAll(scriptPath), originalScript);
        QVERIFY(!QFileInfo::exists(mapPath));
        const QByteArray pngBefore = readBytes(folder + QStringLiteral("/assets/sprites.png"));
        const QByteArray jsonBefore = readBytes(folder + QStringLiteral("/assets/sprites.json"));
        QVERIFY(anyContains(logLines(&win),
                            QStringLiteral("Autosave: keeping a recovery copy")));

        // The copy names exactly what differs from the files on disk.
        RecoveryState st;
        QString rerr;
        QVERIFY2(readRecovery(project, &st, &rerr), qPrintable(rerr));
        QCOMPARE(st.script, unsavedScript);
        QVERIFY(st.hasSprites);
        QCOMPARE(st.palette.size(), 16);
        QCOMPARE(st.maps.size(), 1);
        QCOMPARE(st.maps.first().stem, QStringLiteral("garden"));
        QString summary;
        QVERIFY2(recoveryDiffersFromProject(project, st, &summary, &rerr), qPrintable(rerr));
        QVERIFY2(summary.contains(QStringLiteral("src/main.es")), qPrintable(summary));
        QVERIFY2(summary.contains(QStringLiteral("sprites")), qPrintable(summary));
        QVERIFY2(summary.contains(QStringLiteral("maps/garden")), qPrintable(summary));

        // A second autosave updates the copy and keeps the real files untouched.
        QVERIFY(workspace->autosaveNow());
        QCOMPARE(readAll(scriptPath), originalScript);
        QCOMPARE(readBytes(folder + QStringLiteral("/assets/sprites.png")), pngBefore);
        QCOMPARE(readBytes(folder + QStringLiteral("/assets/sprites.json")), jsonBefore);
        QVERIFY(!QFileInfo::exists(mapPath));
    }
    // The window is gone without saving (as after a crash); the copy stays.

    {
        MainWindow win;
        win.show();
        answerModalBox(QStringLiteral("Recover"));
        QVERIFY(win.openProjectAt(folder));

        auto *workspace = win.findChild<Workspace *>();
        auto *editor = win.findChild<QPlainTextEdit *>(QStringLiteral("codeEditor"));
        QVERIFY(workspace && editor);

        // Everything unsaved is back, in memory only.
        QCOMPARE(editor->toPlainText(), unsavedScript);
        QVERIFY(workspace->isDirty());
        QVERIFY2(win.windowTitle().startsWith(QStringLiteral("* Recovery Test")),
                 qPrintable(win.windowTitle()));
        auto *sprites = workspace->spriteEditor();
        QVERIFY(sprites && sprites->isDirty());
        QCOMPARE(int(sprites->document().pixel(1, 7)), 4);
        auto *maps = workspace->mapEditor();
        QVERIFY(maps && maps->hasMap() && maps->isDirty());
        QCOMPARE(maps->currentStem(), QStringLiteral("garden"));
        QCOMPARE(maps->document().cell(1, 1), QStringLiteral("grass"));
        QVERIFY(anyContains(logLines(&win), QStringLiteral("Recovery: restored")));
        QVERIFY(QFileInfo::exists(recoveryPath)); // removed only by a save or discard
        QCOMPARE(readAll(scriptPath), originalScript);
        QVERIFY(!QFileInfo::exists(mapPath));

        // Saving keeps the recovered work in the real files and drops the copy.
        QAction *save = actionWithShortcut(&win, QKeySequence::Save);
        QVERIFY(save);
        QVERIFY(save->isEnabled());
        save->trigger();
        QVERIFY(!workspace->isDirty());
        QVERIFY(!win.windowTitle().startsWith(QStringLiteral("*")));
        QVERIFY(!QFileInfo::exists(recoveryPath));
        QCOMPARE(readAll(scriptPath), unsavedScript);
        QVERIFY(QFileInfo::exists(mapPath));

        TileMapDocument savedMap;
        QString loadError;
        QVERIFY2(loadMapDocument(project, QStringLiteral("garden"), &savedMap, &loadError),
                 qPrintable(loadError));
        QCOMPARE(savedMap.cell(1, 1), QStringLiteral("grass"));
        SpriteDocument savedDoc;
        Palette savedPal;
        QVERIFY2(loadSpriteDocument(project, &savedDoc, &savedPal, &loadError),
                 qPrintable(loadError));
        QCOMPARE(int(savedDoc.pixel(1, 7)), 4);

        // Round two: unsaved script edit, autosaved, then the window is gone.
        editor->setPlainText(unsavedScript + QStringLiteral("# second unsaved edit\n"));
        QVERIFY(workspace->autosaveNow());
        QVERIFY(QFileInfo::exists(recoveryPath));
    }

    {
        // The user chooses Discard: the saved files open and the copy is gone.
        MainWindow win;
        win.show();
        answerModalBox(QStringLiteral("Discard"));
        QVERIFY(win.openProjectAt(folder));

        auto *workspace = win.findChild<Workspace *>();
        auto *editor = win.findChild<QPlainTextEdit *>(QStringLiteral("codeEditor"));
        QVERIFY(workspace && editor);
        QCOMPARE(editor->toPlainText(), unsavedScript);
        QVERIFY(!workspace->isDirty());
        QVERIFY(!win.windowTitle().startsWith(QStringLiteral("*")));
        QVERIFY(!QFileInfo::exists(recoveryPath));
        QVERIFY(anyContains(logLines(&win),
                            QStringLiteral("Recovery: discarded the autosave copy")));
        QVERIFY(!anyContains(logLines(&win), QStringLiteral("Recovery: restored")));
        QVERIFY(!workspace->spriteEditor()->isDirty());
        QVERIFY(!workspace->mapEditor()->isDirty());
    }
}

void TestUi::findReplaceDialogsAndEditorSearch() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString folder = dir.filePath(QStringLiteral("game"));
    QVERIFY(!makeProject(folder, QStringLiteral("Find Test")).isEmpty());

    MainWindow win;
    win.show();
    // Find/Replace wait for an open project.
    QAction *findAction = actionWithShortcut(&win, QKeySequence(Qt::CTRL | Qt::Key_F));
    QAction *replaceAction = actionWithShortcut(&win, QKeySequence(Qt::CTRL | Qt::Key_H));
    QVERIFY(findAction && replaceAction);
    QVERIFY(!findAction->isEnabled());
    QVERIFY(!replaceAction->isEnabled());
    QVERIFY(win.openProjectAt(folder));
    QVERIFY(findAction->isEnabled());
    QVERIFY(replaceAction->isEnabled());

    auto *workspace = win.findChild<Workspace *>();
    auto *editor = win.findChild<QPlainTextEdit *>(QStringLiteral("codeEditor"));
    QVERIFY(workspace && editor);
    QVERIFY(workspace->scriptText().contains(QStringLiteral("player_x")));

    // Ctrl+F: the dialog finds text, reports it and selects it in the editor.
    QString foundStatus;
    QTimer findTimer;
    QObject::connect(&findTimer, &QTimer::timeout, &win, [&]() {
        auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
        if (!dialog || dialog->objectName() != QLatin1String("findReplaceDialog")) return;
        findTimer.stop();
        auto *findEdit = dialog->findChild<QLineEdit *>(QStringLiteral("findEdit"));
        auto *findButton = dialog->findChild<QPushButton *>(QStringLiteral("findNextButton"));
        auto *replaceEdit = dialog->findChild<QLineEdit *>(QStringLiteral("replaceEdit"));
        QPushButton *close = nullptr;
        for (QPushButton *b : dialog->findChildren<QPushButton *>())
            if (b->text() == QLatin1String("Close")) close = b;
        if (!findEdit || !findButton || !replaceEdit || !close) {
            dialog->reject();
            return;
        }
        if (replaceEdit->isHidden()) foundStatus = QStringLiteral("hidden replace");
        findEdit->setText(QStringLiteral("player_x"));
        findButton->click();
        for (QLabel *l : dialog->findChildren<QLabel *>())
            if (l->text().contains(QStringLiteral("player_x"))) foundStatus = l->text();
        close->click();
    });
    findTimer.start(25);
    findAction->trigger();
    QVERIFY2(foundStatus.contains(QStringLiteral("Found")), qPrintable(foundStatus));
    QCOMPARE(editor->textCursor().selectedText(), QStringLiteral("player_x"));

    // Ctrl+H: Replace All changes every occurrence and marks the project dirty.
    QString replaceStatus;
    bool replaceFieldVisible = false;
    QTimer replaceTimer;
    QObject::connect(&replaceTimer, &QTimer::timeout, &win, [&]() {
        auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
        if (!dialog || dialog->objectName() != QLatin1String("findReplaceDialog")) return;
        replaceTimer.stop();
        auto *findEdit = dialog->findChild<QLineEdit *>(QStringLiteral("findEdit"));
        auto *replaceEdit = dialog->findChild<QLineEdit *>(QStringLiteral("replaceEdit"));
        auto *replaceButton = dialog->findChild<QPushButton *>(QStringLiteral("replaceAllButton"));
        QPushButton *close = nullptr;
        for (QPushButton *b : dialog->findChildren<QPushButton *>())
            if (b->text() == QLatin1String("Close")) close = b;
        if (!findEdit || !replaceEdit || !replaceButton || !close) {
            dialog->reject();
            return;
        }
        replaceFieldVisible = replaceEdit->isVisible();
        findEdit->setText(QStringLiteral("player_x"));
        replaceEdit->setText(QStringLiteral("hero_x"));
        replaceButton->click();
        for (QLabel *l : dialog->findChildren<QLabel *>())
            if (l->text().contains(QStringLiteral("Replaced"))) replaceStatus = l->text();
        close->click();
    });
    replaceTimer.start(25);
    replaceAction->trigger();
    QVERIFY(replaceFieldVisible);
    QVERIFY2(replaceStatus.contains(QStringLiteral("Replaced")), qPrintable(replaceStatus));
    QVERIFY(workspace->isDirty());
    QVERIFY(!workspace->scriptText().contains(QStringLiteral("player_x")));
    QVERIFY(workspace->scriptText().contains(QStringLiteral("hero_x")));

    // Direct search: match case, wrap-around, backwards and tool switching.
    QVERIFY(!workspace->findInEditor(QStringLiteral("HERO_X"), false, true));
    QVERIFY(workspace->findInEditor(QStringLiteral("HERO_X"), false, false));
    QVERIFY(workspace->findInEditor(QStringLiteral("hero_x"), true, true));
    workspace->selectTool(Workspace::Tool::Sprites);
    QVERIFY(workspace->findInEditor(QStringLiteral("hero_x")));
    QCOMPARE(workspace->currentTool(), Workspace::Tool::Code);
    const int replaced = workspace->replaceAllInEditor(QStringLiteral("hero_x"), QStringLiteral("hero_y"));
    QVERIFY(replaced > 0);
    QVERIFY(!workspace->scriptText().contains(QStringLiteral("hero_x")));
    QVERIFY(workspace->scriptText().contains(QStringLiteral("hero_y")));
}

void TestUi::shortcutsAndContrastDialogs() {
    MainWindow win;
    win.show();
    QAction *f1 = actionWithShortcut(&win, QKeySequence(Qt::Key_F1));
    QVERIFY(f1 && f1->isEnabled());

    QString keys;
    QTimer shortcutsTimer;
    QObject::connect(&shortcutsTimer, &QTimer::timeout, &win, [&]() {
        auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
        if (!dialog || dialog->objectName() != QLatin1String("shortcutsDialog")) return;
        shortcutsTimer.stop();
        if (auto *list = dialog->findChild<QPlainTextEdit *>(QStringLiteral("shortcutsList")))
            keys = list->toPlainText();
        dialog->reject();
    });
    shortcutsTimer.start(25);
    f1->trigger();
    QVERIFY2(keys.contains(QStringLiteral("Ctrl+F")), qPrintable(keys));
    QVERIFY(keys.contains(QStringLiteral("Ctrl+H")));
    QVERIFY(keys.contains(QStringLiteral("F5")));
    QVERIFY(keys.contains(QStringLiteral("Shift+F5")));
    QVERIFY(keys.contains(QStringLiteral("F1")));
    QVERIFY(keys.contains(QStringLiteral("Ctrl+C in Problems")));

    QAction *contrast = actionWithText(&win, QStringLiteral("Contrast Report"));
    QVERIFY(contrast && contrast->isEnabled());
    QString report;
    QTimer contrastTimer;
    QObject::connect(&contrastTimer, &QTimer::timeout, &win, [&]() {
        auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
        if (!dialog || dialog->objectName() != QLatin1String("contrastDialog")) return;
        contrastTimer.stop();
        if (auto *view = dialog->findChild<QPlainTextEdit *>(QStringLiteral("contrastReportText")))
            report = view->toPlainText();
        dialog->reject();
    });
    contrastTimer.start(25);
    contrast->trigger();
    QVERIFY2(report.contains(QStringLiteral("PASS")), qPrintable(report));
    QVERIFY(report.contains(QStringLiteral("4.5")));
    QVERIFY(!report.contains(QStringLiteral("FAIL")));
}

void TestUi::settingsDialogPersistsAndAppliesRuntime() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString folder = dir.filePath(QStringLiteral("game"));
    QVERIFY(!makeProject(folder, QStringLiteral("Settings Test")).isEmpty());

    MainWindow win;
    win.show();
    QVERIFY(win.openProjectAt(folder));
    auto *workspace = win.findChild<Workspace *>();
    QVERIFY(workspace);
    QAction *settingsAction = actionWithText(&win, QStringLiteral("Settings"));
    QVERIFY(settingsAction && settingsAction->isEnabled());

    const QString runtimePath = QStringLiteral("C:/Games/Fake/bravo.exe");
    bool settingsSeen = false;
    bool infoSeen = false;
    QTimer timer;
    QObject::connect(&timer, &QTimer::timeout, &win, [&]() {
        QWidget *w = QApplication::activeModalWidget();
        if (!w) return;
        // QMessageBox is a QDialog: check it first.
        if (auto *box = qobject_cast<QMessageBox *>(w)) {
            infoSeen = true;
            box->accept();
            timer.stop();
            return;
        }
        if (auto *dialog = qobject_cast<QDialog *>(w)) {
            if (dialog->objectName() != QLatin1String("settingsDialog")) return;
            settingsSeen = true;
            auto *runtime = dialog->findChild<QLineEdit *>(QStringLiteral("settingsRuntimePath"));
            auto *scale = dialog->findChild<QComboBox *>(QStringLiteral("settingsScale"));
            auto *cb = dialog->findChild<QCheckBox *>(QStringLiteral("settingsColourBlind"));
            if (!runtime || !scale || !cb) {
                dialog->reject();
                return;
            }
            runtime->setText(runtimePath);
            const int idx = scale->findData(150);
            scale->setCurrentIndex(idx >= 0 ? idx : 0);
            cb->setChecked(true);
            dialog->accept();
            return;
        }
    });
    timer.start(25);
    win.showSettings();
    timer.stop();
    QVERIFY(settingsSeen);
    QVERIFY2(infoSeen, "restart note for the 150% scale was not shown");

    const AppSettings saved = loadAppSettings();
    QCOMPARE(saved.runtimePath, runtimePath);
    QCOMPARE(saved.uiScalePercent, 150);
    QCOMPARE(saved.colourBlindSafe, true);
    QCOMPARE(workspace->runtimeOverride(), runtimePath);
    QVERIFY(Theme::colourBlindSafe());
    QVERIFY(anyContains(logLines(&win), QStringLiteral("Settings saved")));
    QVERIFY(anyContains(logLines(&win), QStringLiteral("150%")));

    // Back to defaults so the other tests see the standard setup.
    saveAppSettings(AppSettings());
    Theme::setColourBlindSafe(false);
    Theme::apply(*qApp);
}

void TestUi::colourBlindPaletteAction() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString folder = dir.filePath(QStringLiteral("game"));
    QVERIFY(!makeProject(folder, QStringLiteral("Colour Test")).isEmpty());

    MainWindow win;
    win.show();
    QVERIFY(win.openProjectAt(folder));
    QAction *cbAction = actionWithText(&win, QStringLiteral("Colour-Blind-Safe Palette"));
    QVERIFY(cbAction && cbAction->isCheckable());
    QVERIFY(!cbAction->isChecked());
    const QColor standardLime = Theme::Lime();

    cbAction->trigger();
    QVERIFY(cbAction->isChecked());
    QVERIFY(Theme::colourBlindSafe());
    QVERIFY(Theme::Lime() != standardLime);
    QVERIFY(loadAppSettings().colourBlindSafe);
    QVERIFY(anyContains(logLines(&win), QStringLiteral("colour-blind-safe colours on")));

    cbAction->trigger();
    QVERIFY(!cbAction->isChecked());
    QVERIFY(!Theme::colourBlindSafe());
    QCOMPARE(Theme::Lime().name(), QStringLiteral("#b7f34c"));
    QCOMPARE(loadAppSettings().colourBlindSafe, false);
    QVERIFY(anyContains(logLines(&win), QStringLiteral("Palette: standard colours")));
    Theme::setColourBlindSafe(false);
    Theme::apply(*qApp);
}

void TestUi::newGameDialogCreatesTemplateProject() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    MainWindow win;
    win.show();
    QAction *newAction = actionWithShortcut(&win, QKeySequence::New);
    QVERIFY(newAction && newAction->isEnabled());

    QStringList templateIds;
    QTimer timer;
    QObject::connect(&timer, &QTimer::timeout, &win, [&]() {
        auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
        if (!dialog || dialog->objectName() != QLatin1String("newGameDialog")) return;
        timer.stop();
        auto *name = dialog->findChild<QLineEdit *>(QStringLiteral("newGameName"));
        auto *folder = dialog->findChild<QLineEdit *>(QStringLiteral("newGameFolder"));
        auto *list = dialog->findChild<QListWidget *>(QStringLiteral("newGameTemplateList"));
        if (!name || !folder || !list) {
            dialog->reject();
            return;
        }
        for (int i = 0; i < list->count(); ++i) {
            const QString id = list->item(i)->data(Qt::UserRole).toString();
            templateIds << id;
            if (id == QLatin1String("dodge")) list->setCurrentRow(i);
        }
        name->setText(QStringLiteral("Dodge Demo"));
        folder->setText(dir.path());
        dialog->accept();
    });
    timer.start(25);
    newAction->trigger();
    timer.stop();

    QVERIFY2(templateIds.contains(QStringLiteral("starter")), qPrintable(templateIds.join(QStringLiteral(","))));
    QVERIFY(templateIds.contains(QStringLiteral("dodge")));
    QVERIFY(templateIds.contains(QStringLiteral("empty")));

    const QString target = QDir(dir.path()).filePath(Project::slugify(QStringLiteral("Dodge Demo")));
    QVERIFY2(QFileInfo::exists(target + QStringLiteral("/bravo.project.json")), qPrintable(target));
    QCOMPARE(readAll(target + QStringLiteral("/src/main.es")),
             TemplateWriter::scriptForTemplate(QStringLiteral("dodge")));
    QVERIFY(win.windowTitle().contains(QStringLiteral("Dodge Demo")));
    QVERIFY2(anyContains(logLines(&win), QStringLiteral("dodge template")),
             qPrintable(logLines(&win).join(QStringLiteral(" | "))));

    // Bad input is refused with a reason instead of creating a broken project.
    QString error;
    QVERIFY(!win.createProjectIn(dir.path(), QStringLiteral("Bad/Name"),
                                 QStringLiteral("starter"), &error));
    QVERIFY(!error.isEmpty());
    error.clear();
    QVERIFY(!win.createProjectIn(dir.path(), QStringLiteral("Template Trouble"),
                                 QStringLiteral("nope"), &error));
    QVERIFY2(error.contains(QStringLiteral("Unknown game template")), qPrintable(error));
}

void TestUi::saveLogWritesEveryLine() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString folder = dir.filePath(QStringLiteral("game"));
    QVERIFY(!makeProject(folder, QStringLiteral("Log Test")).isEmpty());

    MainWindow win;
    win.show();
    QVERIFY(win.openProjectAt(folder));
    auto *workspace = win.findChild<Workspace *>();
    QVERIFY(workspace);
    workspace->logPanel()->addInfo(QStringLiteral("hello-log-marker"));

    const QString text = workspace->logText();
    QVERIFY(text.contains(QStringLiteral("hello-log-marker")));
    QVERIFY(text.contains(QStringLiteral("Opened project")));

    const QString out = dir.filePath(QStringLiteral("session.log"));
    QString error;
    QVERIFY2(workspace->saveLogToFile(out, &error), qPrintable(error));
    QCOMPARE(readAll(out), text);
    // A folder path cannot be written as a file and says why.
    QVERIFY(!workspace->saveLogToFile(dir.path(), &error));
    QVERIFY(!error.isEmpty());

    auto *button = win.findChild<QPushButton *>(QStringLiteral("saveLogButton"));
    QVERIFY(button);
    QAction *action = actionWithText(&win, QStringLiteral("Save Log"));
    QVERIFY(action && action->isEnabled());
}

void TestUi::externalChangesReloadOrWarn() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString folder = dir.filePath(QStringLiteral("game"));
    QVERIFY(!makeProject(folder, QStringLiteral("External Test")).isEmpty());

    MainWindow win;
    win.show();
    QVERIFY(win.openProjectAt(folder));
    auto *workspace = win.findChild<Workspace *>();
    auto *editor = win.findChild<QPlainTextEdit *>(QStringLiteral("codeEditor"));
    QVERIFY(workspace && editor);
    const QString scriptPath = folder + QStringLiteral("/src/main.es");

    QCOMPARE(win.pollExternalFiles(), 0);

    // Outside edit while the editor is clean: reload and log it.
    QVERIFY(writeBytes(scriptPath, readBytes(scriptPath) + "\n# outside edit\n"));
    QCOMPARE(win.pollExternalFiles(), 1);
    QVERIFY2(anyContains(logLines(&win), QStringLiteral("Files changed on disk (changed: src/main.es) - reloaded")),
             qPrintable(logLines(&win).join(QStringLiteral(" | "))));
    QVERIFY(editor->toPlainText().contains(QStringLiteral("# outside edit")));
    QVERIFY(!workspace->isDirty());

    // Outside edit while the editor is dirty: warn once, keep the local text.
    editor->setPlainText(editor->toPlainText() + QStringLiteral("# local unsaved\n"));
    QVERIFY(workspace->isDirty());
    QVERIFY(writeBytes(scriptPath, readBytes(scriptPath) + "\n# second outside edit\n"));
    QCOMPARE(win.pollExternalFiles(), 1);
    QVERIFY2(anyContains(logLines(&win), QStringLiteral("while you have unsaved work")),
             qPrintable(logLines(&win).join(QStringLiteral(" | "))));
    QVERIFY(editor->toPlainText().contains(QStringLiteral("# local unsaved")));
    QVERIFY(!editor->toPlainText().contains(QStringLiteral("# second outside edit")));
    QCOMPARE(win.pollExternalFiles(), 0);
    int warnings = 0;
    for (const QString &line : logLines(&win))
        if (line.contains(QStringLiteral("while you have unsaved work"))) ++warnings;
    QCOMPARE(warnings, 1);
}

void TestUi::pendingCrashReportDialog() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString previous = crashStateDir();
    setCrashStateDir(dir.filePath(QStringLiteral("crash")));
    QVERIFY(QDir().mkpath(crashStateDir()));
    QVERIFY(writeBytes(crashMarkerPath(), "CRASH\nsignal=11\n"));

    MainWindow win;
    win.show();
    QString title;
    QString informative;
    QStringList buttonTexts;
    QTimer timer;
    QObject::connect(&timer, &QTimer::timeout, &win, [&]() {
        auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
        if (!box) return;
        timer.stop();
        title = box->windowTitle();
        informative = box->informativeText();
        for (QAbstractButton *b : box->buttons()) {
            QString t = b->text();
            t.remove(QLatin1Char('&'));
            buttonTexts << t;
            if (t == QLatin1String("Copy Report")) b->click();
            else if (t == QLatin1String("Close")) b->click();
        }
    });
    timer.start(25);
    win.showPendingCrashReport();
    timer.stop();
    QCOMPARE(title, QStringLiteral("BravoGE Closed Unexpectedly"));
    QVERIFY2(informative.contains(QStringLiteral("signal=11")), qPrintable(informative));
    QVERIFY(buttonTexts.contains(QStringLiteral("Save Report...")));
    QVERIFY(buttonTexts.contains(QStringLiteral("Copy Report")));
    QVERIFY(buttonTexts.contains(QStringLiteral("Close")));
    QVERIFY2(QApplication::clipboard()->text().contains(QStringLiteral("signal=11")),
             qPrintable(QApplication::clipboard()->text()));

    // The report is shown once; with nothing pending the call returns at once.
    win.showPendingCrashReport();
    setCrashStateDir(previous);
}

void TestUi::problemsAndLogKeyboardCopy() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString folder = dir.filePath(QStringLiteral("game"));
    QVERIFY(!makeProject(folder, QStringLiteral("Keys Test")).isEmpty());

    MainWindow win;
    win.show();
    QVERIFY(win.openProjectAt(folder));
    auto *workspace = win.findChild<Workspace *>();
    auto *editor = win.findChild<QPlainTextEdit *>(QStringLiteral("codeEditor"));
    auto *problems = win.findChild<QListWidget *>(QStringLiteral("problemList"));
    auto *logList = win.findChild<QListWidget *>(QStringLiteral("logList"));
    auto *tabs = win.findChild<QTabWidget *>(QStringLiteral("logTabs"));
    QVERIFY(workspace && editor && problems && logList && tabs);

    editor->setPlainText(QStringLiteral("let x = (\n"));
    QTRY_VERIFY_WITH_TIMEOUT(anyContains(problemLines(&win), QStringLiteral("main.es:1")), 2000);
    QVERIFY(problems->count() >= 1);

    problems->setCurrentRow(0);
    pressKey(problems, Qt::Key_C, QStringLiteral("\x03"), Qt::ControlModifier);
    const QString copied = QApplication::clipboard()->text();
    QVERIFY2(copied.contains(QStringLiteral("main.es:1")), qPrintable(copied));

    // Enter jumps to the problem's line and brings the Code tool back.
    workspace->selectTool(Workspace::Tool::Sprites);
    pressKey(problems, Qt::Key_Return);
    QCOMPARE(workspace->currentTool(), Workspace::Tool::Code);

    // Log: Ctrl+A selects every row and Ctrl+C copies them.
    tabs->setCurrentIndex(1);
    pressKey(logList, Qt::Key_A, QStringLiteral("\x01"), Qt::ControlModifier);
    QVERIFY(logList->count() > 0);
    QCOMPARE(logList->selectedItems().size(), logList->count());
    pressKey(logList, Qt::Key_C, QStringLiteral("\x03"), Qt::ControlModifier);
    const QString logClip = QApplication::clipboard()->text();
    QVERIFY2(logClip.contains(QStringLiteral("Opened project")), qPrintable(logClip));
}

void TestUi::roomsUiThreeDEditorsSaveAndGenerate() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString folder = dir.filePath(QStringLiteral("game"));
    QVERIFY(!makeProject(folder, QStringLiteral("Extras UI Test")).isEmpty());
    const Project project = ProjectStore::open(folder).project;
    QVERIFY(project.isOpen());

    MainWindow win;
    win.show();
    QVERIFY(win.openProjectAt(folder));
    auto *workspace = win.findChild<Workspace *>();
    QVERIFY(workspace);
    auto *rooms = workspace->roomsEditor();
    auto *ui = workspace->uiEditor();
    auto *threeD = workspace->threeDEditor();
    QVERIFY(rooms && ui && threeD);
    QVERIFY(!workspace->isDirty());

    // Rooms: adding a room marks the project dirty and regenerates the script.
    QVERIFY(rooms->addRoom(QStringLiteral("Hall")));
    QVERIFY(workspace->isDirty());
    QVERIFY(rooms->addRoom(QStringLiteral("Garden")));
    QCOMPARE(workspace->extras().rooms.rooms.size(), 2);
    QVERIFY(workspace->scriptText().contains(QStringLiteral("let room_current = 0")));
    QVERIFY(workspace->scriptText().contains(QStringLiteral("room_bgs")));

    // UI: add a label, type its text, then add a bar driven by "score".
    QVERIFY(ui->addElement(QStringLiteral("label")));
    auto *uiText = win.findChild<QLineEdit *>(QStringLiteral("uiTextEdit"));
    auto *uiVar = win.findChild<QLineEdit *>(QStringLiteral("uiVarEdit"));
    auto *typeCombo = win.findChild<QComboBox *>(QStringLiteral("uiTypeCombo"));
    QVERIFY(uiText && uiVar && typeCombo);
    uiText->setText(QStringLiteral("SCORE"));
    QVERIFY(QMetaObject::invokeMethod(uiText, "textEdited", Q_ARG(QString, QStringLiteral("SCORE"))));
    QCOMPARE(workspace->extras().ui.elements.first().text, QStringLiteral("SCORE"));
    typeCombo->setCurrentIndex(typeCombo->findText(QStringLiteral("bar")));
    QVERIFY(ui->addElement(typeCombo->currentText()));
    uiVar->setText(QStringLiteral("score"));
    QVERIFY(QMetaObject::invokeMethod(uiVar, "textEdited", Q_ARG(QString, QStringLiteral("score"))));
    QCOMPARE(workspace->extras().ui.elements.last().variable, QStringLiteral("score"));

    // 3D: one cube mesh.
    QVERIFY(threeD->addMesh(QStringLiteral("cube")));
    QCOMPARE(workspace->extras().world3d.meshes.size(), 1);

    const QString script = workspace->scriptText();
    QVERIFY(script.contains(QStringLiteral("text(")));
    QVERIFY(script.contains(QStringLiteral("SCORE")));
    QVERIFY(script.contains(QStringLiteral("outline(")));
    QVERIFY(script.contains(QStringLiteral("let score = 0")));
    QVERIFY(script.contains(QStringLiteral("w3d_1_p0x")));

    // The autosave copy carries the rooms/UI/3D documents too.
    QVERIFY(workspace->autosaveNow());
    RecoveryState st;
    QString rerr;
    QVERIFY2(readRecovery(project, &st, &rerr), qPrintable(rerr));
    QVERIFY(st.hasExtras);
    QVERIFY(!st.roomsJson.isEmpty());
    QVERIFY(!st.uiJson.isEmpty());
    QVERIFY(!st.world3dJson.isEmpty());

    // Save writes rooms.json, ui.json, world3d.json and the generated script.
    QAction *save = actionWithShortcut(&win, QKeySequence::Save);
    QVERIFY(save && save->isEnabled());
    save->trigger();
    QVERIFY(!workspace->isDirty());
    QVERIFY(QFileInfo::exists(folder + QStringLiteral("/rooms.json")));
    QVERIFY(QFileInfo::exists(folder + QStringLiteral("/ui.json")));
    QVERIFY(QFileInfo::exists(folder + QStringLiteral("/world3d.json")));
    QVERIFY(QFileInfo::exists(folder + QStringLiteral("/objects.json")));
    Extras loaded;
    QString error;
    QVERIFY2(loadExtras(project, &loaded, &error), qPrintable(error));
    QCOMPARE(loaded.rooms.rooms.size(), 2);
    QCOMPARE(loaded.ui.elements.size(), 2);
    QCOMPARE(loaded.world3d.meshes.size(), 1);
    const QString savedScript = readAll(folder + QStringLiteral("/src/main.es"));
    QVERIFY(savedScript.contains(QStringLiteral("room_current")));
    QVERIFY(savedScript.contains(QStringLiteral("SCORE")));
    QVERIFY(savedScript.contains(QStringLiteral("w3d_1_p0x")));
}

void TestUi::largeScriptPausesLiveCheck() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString folder = dir.filePath(QStringLiteral("game"));
    QVERIFY(!makeProject(folder, QStringLiteral("Large Test")).isEmpty());

    MainWindow win;
    win.show();
    QVERIFY(win.openProjectAt(folder));
    auto *editor = win.findChild<QPlainTextEdit *>(QStringLiteral("codeEditor"));
    auto *summary = win.findChild<QLabel *>(QStringLiteral("lintSummary"));
    QVERIFY(editor && summary);

    const QString big = QStringLiteral("let a = 1\n").repeated(22000); // 220 kB
    QVERIFY(big.size() > 200000);
    editor->setPlainText(big);
    QTRY_VERIFY_WITH_TIMEOUT(summary->text().contains(QStringLiteral("large file")), 3000);
    QVERIFY2(summary->text().contains(QStringLiteral("live check paused")), qPrintable(summary->text()));
    // The Problems list says the check did not run instead of claiming "no issues".
    QTRY_VERIFY_WITH_TIMEOUT(anyContains(problemLines(&win), QStringLiteral("live check paused")), 3000);
    QVERIFY(!anyContains(problemLines(&win), QStringLiteral("No problems")));

    // Back to a normal script: live checks run again.
    editor->setPlainText(QStringLiteral("let a = 1\n"));
    QTRY_VERIFY_WITH_TIMEOUT(summary->text().contains(QStringLiteral("no issues")), 3000);
    QVERIFY(!summary->text().contains(QStringLiteral("large file")));
    QTRY_VERIFY_WITH_TIMEOUT(anyContains(problemLines(&win), QStringLiteral("No problems")), 3000);
}

void TestUi::keyboardFocusableTools() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString folder = dir.filePath(QStringLiteral("game"));
    QVERIFY(!makeProject(folder, QStringLiteral("Focus Test")).isEmpty());

    MainWindow win;
    win.show();
    QVERIFY(win.openProjectAt(folder));
    const QStringList names = {QStringLiteral("sceneTool"), QStringLiteral("codeTool"),
                               QStringLiteral("spriteTool"), QStringLiteral("mapTool"),
                               QStringLiteral("audioTool"), QStringLiteral("roomsTool"),
                               QStringLiteral("uiTool"), QStringLiteral("threeDTool")};
    for (const QString &name : names) {
        auto *tool = win.findChild<QToolButton *>(name);
        QVERIFY2(tool, qPrintable(name));
        QVERIFY2(tool->focusPolicy() != Qt::NoFocus, qPrintable(name));
        QVERIFY2(tool->isEnabled(), qPrintable(name));
        QVERIFY2(!tool->toolTip().contains(QStringLiteral("Planned")), qPrintable(name));
        QVERIFY2(!tool->accessibleName().isEmpty(), qPrintable(name));
    }
    // Every dialog and tool is reachable from the keyboard: F1 lists the keys.
    QAction *f1 = actionWithShortcut(&win, QKeySequence(Qt::Key_F1));
    QVERIFY(f1 && f1->isEnabled());
}

void TestUi::realRuntimeAcceptsUiEditedExport() {
    // Opt-in end-to-end check: edit a project only through the UI (sprite,
    // map, sound, script), export it with Ctrl+E and let the real standalone
    // Bravo validate and run the package. Set BRAVO_RUNTIME to a Bravo 0.1.0+.
    const QString runtime = qEnvironmentVariable("BRAVO_RUNTIME").trimmed().isEmpty()
                                ? qEnvironmentVariable("BRAVO_EXE").trimmed()
                                : qEnvironmentVariable("BRAVO_RUNTIME").trimmed();
    if (runtime.isEmpty() || !QFileInfo::exists(runtime))
        QSKIP("Set BRAVO_RUNTIME to a Bravo 0.1.0+ runtime to run the UI-to-Bravo export check");

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString folder = dir.filePath(QStringLiteral("game"));
    QVERIFY(!makeProject(folder, QStringLiteral("UI Runtime")).isEmpty());

    MainWindow win;
    win.show();
    QVERIFY(win.openProjectAt(folder));

    auto *workspace = win.findChild<Workspace *>();
    auto *editor = win.findChild<QPlainTextEdit *>(QStringLiteral("codeEditor"));
    auto *exportButton = win.findChild<QPushButton *>(QStringLiteral("exportButton"));
    QVERIFY(workspace && editor && exportButton);

    // Sprites: paint a pixel on the hero and add one new sprite.
    auto *sprites = workspace->spriteEditor();
    QVERIFY(sprites && sprites->hasDocument());
    sprites->selectSprite(QStringLiteral("hero"));
    sprites->selectColor(4);
    sprites->setTool(SpriteEditor::Tool::Pencil);
    QVERIFY(sprites->paintAt(1, 7));
    QString error;
    QVERIFY2(sprites->addSprite(QStringLiteral("flag"), 8, 8, &error), qPrintable(error));
    sprites->selectColor(3);
    const SpriteRect *flag = sprites->document().findSprite(QStringLiteral("flag"));
    QVERIFY(flag);
    QVERIFY(sprites->paintAt(flag->x, 0));

    // Map: create and paint through the editor.
    auto *maps = workspace->mapEditor();
    QVERIFY(maps);
    QVERIFY2(maps->createMap(QStringLiteral("Garden"), QStringLiteral("garden"), 5, 4, &error),
             qPrintable(error));
    maps->selectTile(QStringLiteral("grass"));
    QVERIFY(maps->paintCell(0, 3));
    QVERIFY(maps->paintCell(4, 3));
    maps->selectTile(QStringLiteral("hero"));
    QVERIFY(maps->paintCell(1, 1));
    maps->selectTile(QStringLiteral("flag"));
    QVERIFY(maps->paintCell(3, 1));

    // Sound: import a PCM WAV from outside the project.
    auto *audio = workspace->audioPanel();
    QVERIFY(audio);
    const QString wav = dir.filePath(QStringLiteral("win.wav"));
    QVERIFY(writeBytes(wav, makeWav(22050, 1, 16, 441)));
    QVERIFY2(audio->importWav(wav, QStringLiteral("win"), &error), qPrintable(error));

    // Script that draws the edited assets.
    const QString script = QStringLiteral(
        "function init() {\n"
        "    play(\"assets/audio/win\")\n"
        "}\n"
        "function draw() {\n"
        "    clear(0)\n"
        "    map_draw(\"garden\", 8, 8)\n"
        "    sprite(\"hero\", 88, 24)\n"
        "    sprite(\"flag\", 104, 24)\n"
        "    text(4, 4, \"UI EXPORT\", 1)\n"
        "}\n");
    editor->setPlainText(script);
    QVERIFY(workspace->isDirty());

    // Ctrl+E saves everything and writes exports/<slug>.brv.
    const Project project = ProjectStore::open(folder).project;
    const QString packagePath = project.exportPackagePath();
    QVERIFY(!QFileInfo::exists(packagePath));
    answerModalBox(QStringLiteral("OK"));
    QAction *exportAction = actionWithShortcut(&win, QKeySequence(QStringLiteral("Ctrl+E")));
    QVERIFY(exportAction && exportAction->isEnabled());
    exportAction->trigger();
    QVERIFY2(QFileInfo::exists(packagePath), qPrintable(packagePath));
    QVERIFY(!workspace->isDirty());
    QVERIFY(QFileInfo::exists(folder + QStringLiteral("/assets/maps/garden.json")));
    QVERIFY(QFileInfo::exists(folder + QStringLiteral("/assets/audio/win.wav")));

    // The package carries the edits made in the editors.
    QMap<QString, QByteArray> entries;
    QString zipError;
    QVERIFY2(readZip(readBytes(packagePath), &entries, &zipError), qPrintable(zipError));
    QVERIFY(entries.contains(QStringLiteral("assets/maps/garden.json")));
    QVERIFY(entries.contains(QStringLiteral("assets/audio/win.wav")));
    QVERIFY(entries.contains(QStringLiteral("assets/sprites.png")));

    auto run = [&](const QStringList &args) {
        QProcess p;
        p.start(runtime, args);
        const bool finished = p.waitForFinished(30000);
        if (!finished) p.kill();
        return qMakePair(finished, p.exitCode());
    };

    const auto check = run({QStringLiteral("--check"), packagePath});
    QVERIFY2(check.first, "bravo --check did not finish");
    QVERIFY2(check.second == 0, "bravo --check rejected the package exported from the UI");

    const QString ppm = dir.filePath(QStringLiteral("frame.ppm"));
    const auto shot = run({QStringLiteral("--shot"), ppm, packagePath, QStringLiteral("--steps=8")});
    QVERIFY2(shot.first, "bravo --shot did not finish");
    QVERIFY2(shot.second == 0, "bravo --shot failed on the package exported from the UI");
    const QByteArray frame = readBytes(ppm);
    const QByteArray header("P6\n160 120\n255\n");
    QVERIFY(frame.startsWith(header));
    QCOMPARE(frame.size(), header.size() + 160 * 120 * 3);
    // Not a blank frame: the map, sprites and text really rendered.
    const QByteArray pixels = frame.mid(header.size());
    const QByteArray first = pixels.left(3);
    int different = 0;
    for (int i = 0; i + 2 < pixels.size() && different < 10; i += 3)
        if (pixels.mid(i, 3) != first) ++different;
    QVERIFY(different >= 10);
}

QTEST_MAIN(TestUi)
#include "test_ui.moc"
