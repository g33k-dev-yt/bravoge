#include "ui/log_panel.h"

#include "bravoge/ui/theme.h"

#include <QApplication>
#include <QClipboard>
#include <QDateTime>
#include <QKeyEvent>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QTabWidget>
#include <QVBoxLayout>

namespace bravoge {

namespace {

// A word, not a colour, carries the meaning; colour only reinforces it.
QString severityMark(Diagnostic::Severity s) {
    return s == Diagnostic::Error ? QStringLiteral("ERROR") : QStringLiteral("WARNING");
}

} // namespace

LogPanel::LogPanel(QWidget *parent) : QWidget(parent) {
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    m_tabs = new QTabWidget(this);
    m_tabs->setDocumentMode(true);
    m_tabs->setObjectName(QStringLiteral("logTabs"));

    m_problems = new QListWidget(m_tabs);
    m_problems->setObjectName(QStringLiteral("problemList"));
    m_problems->setFrameShape(QFrame::NoFrame);
    m_problems->setAlternatingRowColors(true);
    m_problems->setAccessibleName(QStringLiteral("Problems"));
    m_problems->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_problems->setToolTip(QStringLiteral(
        "Click a problem or press Enter to jump to its line; Ctrl+C copies the selected row"));
    m_problems->installEventFilter(this);
    connect(m_problems, &QListWidget::itemActivated, this, [this](QListWidgetItem *item) {
        if (!item) return;
        const int line = item->data(Qt::UserRole).toInt();
        if (line > 0) emit diagnosticActivated(line);
    });
    connect(m_problems, &QListWidget::itemClicked, this, [this](QListWidgetItem *item) {
        if (!item) return;
        const int line = item->data(Qt::UserRole).toInt();
        if (line > 0) emit diagnosticActivated(line);
    });

    m_log = new QListWidget(m_tabs);
    m_log->setObjectName(QStringLiteral("logList"));
    m_log->setFrameShape(QFrame::NoFrame);
    m_log->setAlternatingRowColors(true);
    m_log->setAccessibleName(QStringLiteral("Log"));
    m_log->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_log->installEventFilter(this);

    m_tabs->addTab(m_problems, QString());
    m_tabs->addTab(m_log, QStringLiteral("Log"));
    layout->addWidget(m_tabs);

    refreshTabTitles();
}

void LogPanel::refreshTabTitles() {
    m_tabs->setTabText(0, m_problemCount == 0
                              ? QStringLiteral("Problems")
                              : QStringLiteral("Problems (%1)").arg(m_problemCount));
    m_tabs->setTabToolTip(0, QStringLiteral("Problems found in src/main.es"));
    m_tabs->setTabToolTip(1, QStringLiteral("What BravoGE did in this session"));
}

void LogPanel::setDiagnostics(const QVector<Diagnostic> &diagnostics) {
    m_problems->clear();
    m_problemCount = diagnostics.size();

    for (const Diagnostic &d : diagnostics) {
        const QString text = QStringLiteral("%1  main.es:%2  %3")
                                 .arg(severityMark(d.severity))
                                 .arg(d.line)
                                 .arg(d.message);
        auto *item = new QListWidgetItem(text, m_problems);
        item->setData(Qt::UserRole, d.line);
        item->setData(Qt::UserRole + 1, d.column);
        if (!d.suggestion.isEmpty()) item->setToolTip(d.suggestion);
        item->setForeground(d.severity == Diagnostic::Error ? Theme::Error() : Theme::Warm());
    }

    if (diagnostics.isEmpty()) {
        auto *item = new QListWidgetItem(QStringLiteral("No problems in src/main.es."),
                                         m_problems);
        item->setForeground(Theme::Success());
        item->setData(Qt::UserRole, 0);
    }

    refreshTabTitles();
    if (!diagnostics.isEmpty()) m_tabs->setCurrentIndex(0);
}

void LogPanel::addInfo(const QString &text) {
    const QString stamp = QDateTime::currentDateTime().toString(QStringLiteral("HH:mm:ss"));
    auto *item = new QListWidgetItem(QStringLiteral("%1  %2").arg(stamp, text), m_log);
    item->setForeground(Theme::Muted());
    m_log->scrollToBottom();
}

void LogPanel::addError(const QString &text) {
    const QString stamp = QDateTime::currentDateTime().toString(QStringLiteral("HH:mm:ss"));
    auto *item = new QListWidgetItem(QStringLiteral("%1  ERROR  %2").arg(stamp, text), m_log);
    item->setForeground(Theme::Error());
    m_log->scrollToBottom();
    m_tabs->setCurrentIndex(1);
}

void LogPanel::clearLog() { m_log->clear(); }

QString LogPanel::fullLogText() const {
    QStringList lines;
    for (int i = 0; i < m_log->count(); ++i) lines << m_log->item(i)->text();
    return lines.join(QLatin1Char('\n')) + (lines.isEmpty() ? QString() : QStringLiteral("\n"));
}

void LogPanel::copySelection() {
    // Copy from whichever list has focus (or a selection): rows joined by newlines.
    QListWidget *source = nullptr;
    if (m_problems->hasFocus() || (m_tabs->currentIndex() == 0 && !m_problems->selectedItems().isEmpty()))
        source = m_problems;
    else if (!m_log->selectedItems().isEmpty() || m_log->hasFocus())
        source = m_log;
    else
        source = m_tabs->currentIndex() == 0 ? m_problems : m_log;
    QStringList lines;
    for (QListWidgetItem *item : source->selectedItems()) {
        QString text = item->text();
        if (source == m_problems && !item->toolTip().isEmpty())
            text += QStringLiteral("  [") + item->toolTip() + QStringLiteral("]");
        lines << text;
    }
    if (lines.isEmpty() && source->currentItem()) lines << source->currentItem()->text();
    if (!lines.isEmpty()) QApplication::clipboard()->setText(lines.join(QLatin1Char('\n')));
}

bool LogPanel::eventFilter(QObject *watched, QEvent *event) {
    if (event->type() != QEvent::KeyPress) return QWidget::eventFilter(watched, event);
    auto *key = static_cast<QKeyEvent *>(event);
    if (watched == m_problems) {
        if (key->matches(QKeySequence::Copy)) {
            copySelection();
            return true;
        }
        if (key->key() == Qt::Key_Return || key->key() == Qt::Key_Enter ||
            key->key() == Qt::Key_Space) {
            QListWidgetItem *item = m_problems->currentItem();
            if (item) {
                const int line = item->data(Qt::UserRole).toInt();
                if (line > 0) emit diagnosticActivated(line);
            }
            return true;
        }
    } else if (watched == m_log) {
        const bool ctrl = (key->modifiers() & Qt::ControlModifier) != 0 &&
                          (key->modifiers() & Qt::AltModifier) == 0;
        if (key->matches(QKeySequence::Copy) ||
            (key->key() == Qt::Key_C && ctrl)) {
            copySelection();
            return true;
        }
        if (key->matches(QKeySequence::SelectAll) ||
            (key->key() == Qt::Key_A && ctrl)) {
            m_log->selectAll();
            return true;
        }
    }
    return QWidget::eventFilter(watched, event);
}

} // namespace bravoge
