#pragma once

#include <QVector>
#include <QWidget>

#include "bravoge/project/easyscript_lint.h"

class QListWidget;
class QTabWidget;
class QLabel;

namespace bravoge {

/// The "Errors & Log" panel: script problems and a running log of what BravoGE
/// actually did. Nothing here is simulated - a line appears only after an action
/// really ran.
class LogPanel : public QWidget {
    Q_OBJECT

public:
    explicit LogPanel(QWidget *parent = nullptr);

    void setDiagnostics(const QVector<Diagnostic> &diagnostics);
    void addInfo(const QString &text);
    void addError(const QString &text);
    void clearLog();

signals:
    /// A problem row was activated; the workspace jumps to this 1-based line.
    void diagnosticActivated(int line);

private:
    void refreshTabTitles();

    QTabWidget *m_tabs = nullptr;
    QListWidget *m_problems = nullptr;
    QListWidget *m_log = nullptr;
    int m_problemCount = 0;
};

} // namespace bravoge
