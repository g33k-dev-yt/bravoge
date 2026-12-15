#include <QtTest>

#include <QAbstractButton>
#include <QApplication>
#include <QDir>
#include <QFile>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSettings>
#include <QStackedWidget>
#include <QTemporaryDir>
#include <QTimer>
#include <QToolButton>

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
    void startScreenNotesPlannedPreview();
    void plannedToolsAndButtonsAreDisabled();
    void windowTitleCarriesProductLine();
    void openProjectShowsWorkspaceAndScript();
    void editingMarksDirtyAndSaveWritesFile();
    void lintProblemsAreListedAndClickable();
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

void TestUi::startScreenNotesPlannedPreview() {
    MainWindow win;
    win.show();

    // The planned status of preview must be said in words, not only in colour
    // or in a tooltip.
    bool found = false;
    for (QLabel *l : win.findChildren<QLabel *>()) {
        if (l->text().contains(QStringLiteral("Preview is planned")) && l->isVisible()) {
            found = true;
            break;
        }
    }
    QVERIFY2(found, "visible note that preview is planned is missing");
}

void TestUi::plannedToolsAndButtonsAreDisabled() {
    MainWindow win;
    win.show();

    for (const QString &name : {QStringLiteral("runButton"), QStringLiteral("stopButton"),
                                 QStringLiteral("exportButton")}) {
        auto *b = win.findChild<QPushButton *>(name);
        QVERIFY2(b, qPrintable(name + QStringLiteral(" missing")));
        QVERIFY2(!b->isEnabled(), qPrintable(name + QStringLiteral(" must stay disabled")));
        QVERIFY2(b->toolTip().contains(QStringLiteral("Planned")),
                 qPrintable(name + QStringLiteral(" needs a 'Planned' tooltip")));
    }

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
