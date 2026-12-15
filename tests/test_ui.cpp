#include <QtTest>

#include <QAbstractButton>
#include <QAction>
#include <QApplication>
#include <QDir>
#include <QFile>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSettings>
#include <QStackedWidget>
#include <QTemporaryDir>
#include <QTextBlock>
#include <QTimer>
#include <QToolButton>

#include "bravoge/project/preview.h"
#include "bravoge/project/project.h"
#include "bravoge/project/template_writer.h"
#include "bravoge/ui/theme.h"
#include "ui/main_window.h"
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

} // namespace

class TestUi : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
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
    QVERIFY2(hasLabelText(&win, QStringLiteral("planned"), true),
             "visible note about planned features is missing");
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
    QVERIFY(!exportButton->isEnabled());
    QVERIFY2(exportButton->toolTip().contains(QStringLiteral("Planned")),
             qPrintable(exportButton->toolTip()));

    auto *plannedNote = win.findChild<QLabel *>(QStringLiteral("plannedNote"));
    QVERIFY2(plannedNote, "visible planned note next to Export missing");
    QVERIFY(plannedNote->text().contains(QStringLiteral("Export")));
    QVERIFY(plannedNote->text().contains(QStringLiteral("planned")));

    for (const QString &tool : {QStringLiteral("Sprites"), QStringLiteral("Map"),
                                 QStringLiteral("Audio"), QStringLiteral("Rooms"),
                                 QStringLiteral("UI"), QStringLiteral("3D")}) {
        QToolButton *found = nullptr;
        for (QToolButton *b : win.findChildren<QToolButton *>()) {
            if (b->text() == tool) found = b;
        }
        QVERIFY2(found, qPrintable(tool + QStringLiteral(" tool missing")));
        QVERIFY2(!found->isEnabled(), qPrintable(tool + QStringLiteral(" must be disabled")));
        QVERIFY2(found->toolTip().contains(QStringLiteral("Planned")),
                 qPrintable(tool + QStringLiteral(" needs a 'Planned' tooltip")));
    }

    auto *code = win.findChild<QToolButton *>(QStringLiteral("codeTool"));
    QVERIFY(code);
    QVERIFY(code->isEnabled());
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

QTEST_MAIN(TestUi)
#include "test_ui.moc"
