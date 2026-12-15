#pragma once

#include <QWidget>

class QListWidget;
class QLabel;

namespace bravoge {

/// First screen of the app: brand, the two ways in, and recent projects.
class StartScreen : public QWidget {
    Q_OBJECT

public:
    explicit StartScreen(QWidget *parent = nullptr);

    void setRecentProjects(const QStringList &folders);

signals:
    void newGameRequested();
    void openProjectRequested();
    void recentProjectRequested(const QString &folder);

private:
    void buildUi();

    QListWidget *m_recent = nullptr;
    QLabel *m_emptyHint = nullptr;
    QLabel *m_recentHint = nullptr;
};

} // namespace bravoge
