#include "ui/audio_panel.h"

#include "bravoge/ui/theme.h"

#include <QFileDialog>
#include <QFileInfo>
#include <QFrame>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QStyle>
#include <QVBoxLayout>

namespace bravoge {

AudioPanel::AudioPanel(QWidget *parent) : QWidget(parent) {
    buildUi();
    clear();
}

void AudioPanel::buildUi() {
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    // ------------------------------------------------------------- top bar
    auto *bar = new QFrame(this);
    bar->setProperty("role", "bar");
    bar->setFixedHeight(40);
    auto *barLayout = new QHBoxLayout(bar);
    barLayout->setContentsMargins(14, 4, 10, 4);
    barLayout->setSpacing(10);
    auto *title = new QLabel(QStringLiteral("AUDIO"), bar);
    title->setProperty("muted", true);
    auto *note = new QLabel(
        QStringLiteral("WAV files in assets/audio - the path without .wav is the play() id"), bar);
    note->setProperty("muted", true);
    barLayout->addWidget(title);
    barLayout->addWidget(note);
    barLayout->addStretch(1);
    root->addWidget(bar);

    // --------------------------------------------------------------- body
    auto *content = new QWidget(this);
    auto *outer = new QHBoxLayout(content);
    outer->setContentsMargins(20, 16, 20, 16);
    outer->setSpacing(0);

    auto *column = new QWidget(content);
    column->setMaximumWidth(860);
    column->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    auto *box = new QVBoxLayout(column);
    box->setContentsMargins(0, 0, 0, 0);
    box->setSpacing(10);

    auto *intro = new QLabel(
        QStringLiteral("Sounds use Bravo's WAV player: PCM, 8 or 16 bits, data inside the file. "
                       "A file assets/audio/win.wav is played with "
                       "play(\"assets/audio/win\"); sub-folders become part of the id too."),
        column);
    intro->setProperty("muted", true);
    intro->setWordWrap(true);
    box->addWidget(intro);

    // ---- import row
    auto *importPanel = new QFrame(column);
    importPanel->setProperty("role", "panel");
    auto *importLayout = new QHBoxLayout(importPanel);
    importLayout->setContentsMargins(12, 10, 12, 10);
    importLayout->setSpacing(8);
    auto *nameLabel = new QLabel(QStringLiteral("Sound name:"), importPanel);
    nameLabel->setBuddy(nullptr);
    m_nameEdit = new QLineEdit(importPanel);
    m_nameEdit->setObjectName(QStringLiteral("audioNameEdit"));
    m_nameEdit->setPlaceholderText(QStringLiteral("e.g. win"));
    m_nameEdit->setMaxLength(48);
    m_nameEdit->setMinimumWidth(160);
    m_nameEdit->setAccessibleName(QStringLiteral("Sound name"));
    m_nameEdit->setToolTip(
        QStringLiteral("Name of the new file in assets/audio: letters, digits, '_' and '-', "
                       "at most 48 characters. It becomes the play() id."));
    nameLabel->setBuddy(m_nameEdit);

    m_importButton = new QPushButton(QStringLiteral("Import WAV..."), importPanel);
    m_importButton->setObjectName(QStringLiteral("audioImportButton"));
    m_importButton->setProperty("role", "primary");
    m_importButton->setToolTip(
        QStringLiteral("Copy a .wav file into assets/audio under the name above"));
    m_importButton->setAccessibleDescription(
        QStringLiteral("Choose a WAV file on this PC and copy it into the project's audio folder"));
    connect(m_importButton, &QPushButton::clicked, this, [this] {
        if (!m_project.isOpen()) return;
        const QString source = QFileDialog::getOpenFileName(
            this, QStringLiteral("Import WAV Sound"), QString(),
            QStringLiteral("WAV audio (*.wav)"));
        if (source.isEmpty()) return;
        if (m_nameEdit->text().trimmed().isEmpty())
            m_nameEdit->setText(suggestSoundName(source));
        QString error;
        importWav(source, m_nameEdit->text().trimmed(), &error);
    });

    m_removeButton = new QPushButton(QStringLiteral("Remove sound"), importPanel);
    m_removeButton->setObjectName(QStringLiteral("audioRemoveButton"));
    m_removeButton->setToolTip(
        QStringLiteral("Delete the selected .wav file from the project's assets/audio folder"));
    connect(m_removeButton, &QPushButton::clicked, this, [this] {
        const QString id = selectedId();
        if (!m_project.isOpen() || id.isEmpty()) return;
        const QString relative = id + QStringLiteral(".wav");
        QMessageBox box(this);
        box.setIcon(QMessageBox::Warning);
        box.setWindowTitle(QStringLiteral("Remove Sound"));
        box.setText(QStringLiteral("Remove sound \"%1\"?").arg(id));
        box.setInformativeText(
            QStringLiteral("This deletes %1 from the project folder. This cannot be undone.")
                .arg(relative));
        auto *remove = box.addButton(QStringLiteral("Remove"), QMessageBox::DestructiveRole);
        auto *cancel = box.addButton(QStringLiteral("Cancel"), QMessageBox::RejectRole);
        box.setDefaultButton(cancel);
        box.setEscapeButton(cancel);
        box.exec();
        if (box.clickedButton() != remove) return;
        QString error;
        removeSoundById(id, &error);
    });

    importLayout->addWidget(nameLabel);
    importLayout->addWidget(m_nameEdit);
    importLayout->addWidget(m_importButton);
    importLayout->addStretch(1);
    importLayout->addWidget(m_removeButton);
    box->addWidget(importPanel);

    m_nameHint = new QLabel(
        QStringLiteral("Letters, digits, '_' and '-' only. Import copies the file into "
                       "assets/audio/<name>.wav; the original stays where it is."),
        column);
    m_nameHint->setProperty("muted", true);
    m_nameHint->setWordWrap(true);
    box->addWidget(m_nameHint);

    // ---- list
    m_list = new QListWidget(column);
    m_list->setObjectName(QStringLiteral("audioList"));
    m_list->setAlternatingRowColors(true);
    m_list->setAccessibleName(QStringLiteral("Sound files"));
    m_list->setToolTip(
        QStringLiteral("Every WAV under assets/audio with its play() id and whether Bravo can "
                       "play it."));
    connect(m_list, &QListWidget::currentItemChanged, this,
            [this](QListWidgetItem *, QListWidgetItem *) { onSelectionChanged(); });
    box->addWidget(m_list, 1);

    m_emptyHint = new QLabel(
        QStringLiteral("No sounds yet.\nImport a .wav above and call play(\"assets/audio/<name>\") "
                       "from your script."),
        column);
    m_emptyHint->setProperty("muted", true);
    m_emptyHint->setAlignment(Qt::AlignCenter);
    m_emptyHint->setWordWrap(true);
    m_emptyHint->setMinimumHeight(160);
    box->addWidget(m_emptyHint, 1);

    m_status = new QLabel(column);
    m_status->setObjectName(QStringLiteral("audioStatus"));
    m_status->setWordWrap(true);
    m_status->setProperty("muted", true);
    box->addWidget(m_status);

    outer->addStretch(1);
    outer->addWidget(column, 10);
    outer->addStretch(1);
    root->addWidget(content, 1);
}

QString AudioPanel::suggestSoundName(const QString &filePath) {
    const QString base = QFileInfo(filePath).completeBaseName().toLower();
    QString out;
    for (const QChar ch : base) {
        if ((ch.isLetterOrNumber() && ch.unicode() < 128) || ch == QLatin1Char('_') ||
            ch == QLatin1Char('-'))
            out.append(ch);
        else
            out.append(QLatin1Char('_'));
    }
    while (out.startsWith(QLatin1Char('-'))) out.remove(0, 1);
    if (out.size() > 48) out.truncate(48);
    if (out.isEmpty()) out = QStringLiteral("sound");
    return out;
}

void AudioPanel::setStatus(const QString &text, bool error) {
    if (!m_status) return;
    m_status->setText(text);
    m_status->setProperty("muted", !error);
    m_status->setProperty("preview", error ? QStringLiteral("error") : QString());
    m_status->style()->unpolish(m_status);
    m_status->style()->polish(m_status);
}

void AudioPanel::updateButtons() {
    const bool open = m_project.isOpen();
    if (m_importButton) m_importButton->setEnabled(open);
    if (m_removeButton) m_removeButton->setEnabled(open && !selectedId().isEmpty());
    if (m_nameEdit) m_nameEdit->setEnabled(open);
}

QString AudioPanel::selectedId() const {
    if (!m_list) return QString();
    QListWidgetItem *item = m_list->currentItem();
    return item ? item->data(Qt::UserRole).toString() : QString();
}

int AudioPanel::soundCount() const { return static_cast<int>(m_sounds.size()); }

void AudioPanel::setProject(const Project &project) {
    m_project = project;
    refresh();
    if (!m_project.isOpen()) {
        setStatus(QStringLiteral("No project open."), false);
        return;
    }
    if (m_sounds.isEmpty())
        setStatus(QStringLiteral("No sounds yet. Type a name and choose Import WAV..."), false);
    else
        setStatus(QStringLiteral("%1 sound%2 in assets/audio.")
                      .arg(m_sounds.size())
                      .arg(m_sounds.size() == 1 ? QString() : QStringLiteral("s")),
                  false);
}

void AudioPanel::clear() {
    m_project = Project();
    m_sounds.clear();
    if (m_list) m_list->clear();
    if (m_nameEdit) m_nameEdit->clear();
    if (m_emptyHint) m_emptyHint->setVisible(true);
    if (m_list) m_list->setVisible(false);
    updateButtons();
    setStatus(QStringLiteral("No project open."), false);
}

void AudioPanel::refresh() {
    if (!m_list) return;
    const QString keep = selectedId();
    m_sounds = m_project.isOpen() ? listSounds(m_project) : QVector<SoundFile>();
    m_list->blockSignals(true);
    m_list->clear();
    int selectRow = -1;
    for (int i = 0; i < m_sounds.size(); ++i) {
        const SoundFile &s = m_sounds.at(i);
        QString text;
        if (s.valid) {
            text = QStringLiteral("%1  -  OK  -  %2  -  %3")
                       .arg(s.id, describeWav(s.info), bytesText(s.size));
        } else {
            text = QStringLiteral("%1  -  INVALID: %2  -  %3")
                       .arg(s.id, s.error, bytesText(s.size));
        }
        auto *item = new QListWidgetItem(text, m_list);
        item->setData(Qt::UserRole, s.id);
        item->setToolTip(s.valid
                             ? QStringLiteral("%1\n%2\nUse: play(\"%3\")")
                                   .arg(QDir::toNativeSeparators(s.absolute), describeWav(s.info),
                                        s.id)
                             : QStringLiteral("%1\nBravo cannot play this file: %2")
                                   .arg(QDir::toNativeSeparators(s.absolute), s.error));
        if (!s.valid) item->setForeground(Theme::Error());
        if (s.id == keep) selectRow = i;
    }
    if (selectRow >= 0) m_list->setCurrentRow(selectRow);
    m_list->blockSignals(false);

    const bool empty = m_sounds.isEmpty();
    m_list->setVisible(!empty);
    if (m_emptyHint) m_emptyHint->setVisible(empty);
    onSelectionChanged();
}

void AudioPanel::selectSound(const QString &id) {
    if (!m_list) return;
    for (int i = 0; i < m_list->count(); ++i) {
        if (m_list->item(i)->data(Qt::UserRole).toString() == id) {
            m_list->setCurrentRow(i);
            return;
        }
    }
}

void AudioPanel::onSelectionChanged() {
    updateButtons();
    const QString id = selectedId();
    if (id.isEmpty()) return;
    const SoundFile *found = nullptr;
    for (const SoundFile &s : m_sounds) {
        if (s.id == id) {
            found = &s;
            break;
        }
    }
    if (!found) return;
    if (found->valid) {
        setStatus(QStringLiteral("Selected %1 (%2). Use it in code: play(\"%3\")")
                      .arg(found->relative, describeWav(found->info), found->id),
                  false);
    } else {
        setStatus(QStringLiteral("Selected %1 - Bravo cannot play it: %2")
                      .arg(found->relative, found->error),
                  true);
    }
}

bool AudioPanel::importWav(const QString &sourceWav, const QString &soundName, QString *error) {
    auto fail = [&](const QString &message) {
        setStatus(message, true);
        emit logMessage(QStringLiteral("Audio: ") + message, true);
        if (error) *error = message;
        return false;
    };
    if (!m_project.isOpen()) return fail(QStringLiteral("There is no open project."));

    const QString name = soundName.trimmed();
    SoundFile imported;
    QString importError;
    if (!bravoge::importSound(m_project, sourceWav, name, &imported, &importError))
        return fail(importError);

    refresh();
    selectSound(imported.id);
    setStatus(QStringLiteral("Imported %1 (%2). Use it in code: play(\"%3\")")
                  .arg(imported.relative, describeWav(imported.info), imported.id),
              false);
    emit logMessage(QStringLiteral("Audio: imported %1 (%2, %3)")
                        .arg(imported.relative, describeWav(imported.info),
                             bytesText(imported.size)),
                    false);
    emit changed();
    return true;
}

bool AudioPanel::removeSoundById(const QString &soundId, QString *error) {
    auto fail = [&](const QString &message) {
        setStatus(message, true);
        emit logMessage(QStringLiteral("Audio: ") + message, true);
        if (error) *error = message;
        return false;
    };
    if (!m_project.isOpen()) return fail(QStringLiteral("There is no open project."));
    if (soundId.isEmpty()) return fail(QStringLiteral("Pick a sound in the list first."));

    QString removeError;
    const QString relative = soundId + QStringLiteral(".wav");
    if (!bravoge::removeSound(m_project, soundId, &removeError)) return fail(removeError);

    refresh();
    if (m_sounds.isEmpty())
        setStatus(QStringLiteral("Removed %1. No sounds left in assets/audio.").arg(relative), false);
    else
        setStatus(QStringLiteral("Removed %1.").arg(relative), false);
    emit logMessage(QStringLiteral("Audio: removed %1").arg(relative), false);
    emit changed();
    return true;
}

} // namespace bravoge
