#pragma once

#include <QWidget>

#include "bravoge/project/project.h"

class QPlainTextEdit;
class QPushButton;
class QLabel;
class QToolButton;

namespace bravoge {

class CodeEditor;
class LogPanel;

/// The project workspace: tool rail, code area and the errors/log dock.
///
/// Stage 1 only makes the code tool real. Sprites, map, audio, rooms, UI and 3D
/// are visible but disabled and labelled as planned, and Run/Stop/Export stay
/// disabled until the Bravo runtime is wired in - nothing pretends to work.
class Workspace : public QWidget {
    Q_OBJECT

public:
    explicit Workspace(QWidget *parent = nullptr);

    void setProject(const Project &project);
    void clearProject();

    bool isDirty() const { return m_dirty; }
    void markSaved();

    /// Loads `src/main.es` into the editor. Returns false and reports in the log
    /// when the file cannot be read.
    bool loadScript();

    /// Current editor text, used by the save path.
    QString scriptText() const;

    void goToLine(int line);
    void focusEditor();

    LogPanel *logPanel() const { return m_log; }

signals:
    void saveRequested();
    void dirtyChanged(bool dirty);

private:
    void buildUi();
    void updateHeader();
    void updateSaveButton();
    void runLint();

    Project m_project;
    bool m_dirty = false;

    QLabel *m_projectName = nullptr;
    QLabel *m_projectPath = nullptr;
    QLabel *m_fileLabel = nullptr;
    QLabel *m_lintSummary = nullptr;
    CodeEditor *m_editor = nullptr;
    LogPanel *m_log = nullptr;
    QPushButton *m_saveButton = nullptr;
    QToolButton *m_codeTool = nullptr;
};

} // namespace bravoge
