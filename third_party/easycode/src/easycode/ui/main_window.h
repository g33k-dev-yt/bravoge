#pragma once

#include <QMainWindow>
#include <QStringList>
#include <QVector>

#include "core/lint.h"

class QTabWidget;
class QListWidget;
class QPlainTextEdit;
class QTextBrowser;
class QLabel;
class QAction;
class QDialog;
class QLineEdit;
class QCheckBox;
class QTimer;
class QMenu;

namespace easycode {

class CodeEditor;
class EasyScriptHighlighter;

/// Easy-Code's only window: menu bar, action bar, EasyScript reference dock,
/// tabbed code editors, Problems / Output panel and status bar.
///
/// The window never interprets EasyScript itself: live lint is the shared
/// conservative check, while Check (F7) and Run (F5) start the real Bravo
/// runtime (bravo.exe).
class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

    static QString baseTitle();

    // File operations (also used by tests).
    bool openPath(const QString &path, bool interactive = false);
    bool newFile();
    bool saveCurrent();
    bool saveCurrentTo(const QString &path);

    // Editor operations.
    void formatCurrent();
    int checkCurrent();
    bool runCurrent();
    bool findInCurrent(const QString &needle, bool backwards = false, bool matchCase = false);
    int replaceAllInCurrent(const QString &needle, const QString &replacement,
                            bool matchCase = false);
    void activateProblem(int index);
    void lintNow();
    void appendOutput(const QString &text);
    QString resolvedRuntime(QString *searched = nullptr) const;

    // State accessors.
    int currentIndex() const;
    int documentCount() const;
    CodeEditor *currentEditor() const;
    QVector<Diagnostic> currentDiagnostics() const;
    QString outputText() const;
    QString referenceText() const;
    bool closeCurrentTab();

    QTabWidget *tabsWidget() const { return m_tabs; }
    QListWidget *problemListWidget() const { return m_problems; }
    QPlainTextEdit *outputWidget() const { return m_output; }
    QTextBrowser *referenceWidget() const { return m_reference; }
    QTabWidget *bottomTabsWidget() const { return m_bottomTabs; }

public slots:
    void showFindDialog();
    void showFinderReplace();
    void showSettingsDialog();
    void showShortcuts();
    void showAbout();

protected:
    void closeEvent(QCloseEvent *event) override;
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dropEvent(QDropEvent *event) override;

private:
    struct Document {
        CodeEditor *editor = nullptr;
        EasyScriptHighlighter *highlighter = nullptr;
        QString path;
        QString title;
        bool dirty = false;
        QVector<Diagnostic> diagnostics;
    };

    QWidget *buildTopBar();
    QWidget *buildReferencePanel();
    QWidget *buildBottomPanel();
    void buildActions();
    void buildMenus();
    void buildFindDialog();
    void buildSettingsDialog();
    void buildStatusBar();

    int addDocument(const QString &text, const QString &path);
    int indexOfEditor(CodeEditor *editor) const;
    void onEditorTextChanged(CodeEditor *editor);
    void onCurrentChanged(int index);
    void updateTabTitle(int index);
    void updateProblemsView();
    void updateProblemLabel();
    void updatePositionLabel();
    void updateRuntimeLabel();
    void updateRecentMenu();
    void addRecentFile(const QString &path);
    QString referenceHtml() const;
    QString newFileText() const;
    void findFromDialog(bool backwards);
    void replaceAllFromDialog();
    bool writeDocument(int index, const QString &path);
    bool saveDocumentIndex(int index, bool interactive);
    bool promptDocument(int index);
    bool closeTab(int index);
    void applySettingsFromDialog();

    QVector<Document> m_docs;
    QTabWidget *m_tabs = nullptr;
    QListWidget *m_problems = nullptr;
    QLabel *m_problemsSummary = nullptr;
    QTabWidget *m_bottomTabs = nullptr;
    QPlainTextEdit *m_output = nullptr;
    QTextBrowser *m_reference = nullptr;
    QLabel *m_positionLabel = nullptr;
    QLabel *m_problemLabel = nullptr;
    QLabel *m_runtimeLabel = nullptr;

    QAction *m_newAction = nullptr;
    QAction *m_openAction = nullptr;
    QAction *m_saveAction = nullptr;
    QAction *m_saveAsAction = nullptr;
    QAction *m_closeTabAction = nullptr;
    QAction *m_exitAction = nullptr;
    QAction *m_findAction = nullptr;
    QAction *m_findNextAction = nullptr;
    QAction *m_findPrevAction = nullptr;
    QAction *m_replaceAction = nullptr;
    QAction *m_formatAction = nullptr;
    QAction *m_checkAction = nullptr;
    QAction *m_runAction = nullptr;
    QAction *m_settingsAction = nullptr;
    QAction *m_shortcutsAction = nullptr;
    QAction *m_aboutAction = nullptr;

    QTimer *m_lintTimer = nullptr;
    QStringList m_recent;

    QMenu *m_recentMenu = nullptr;
    QDialog *m_findDialog = nullptr;
    QLineEdit *m_findEdit = nullptr;
    QLineEdit *m_replaceEdit = nullptr;
    QCheckBox *m_matchCase = nullptr;
    QLabel *m_findStatus = nullptr;

    QDialog *m_settingsDialog = nullptr;
    QLineEdit *m_runtimePathEdit = nullptr;

    QDialog *m_shortcutsDialog = nullptr;
    int m_untitledCounter = 0;
};

} // namespace easycode
