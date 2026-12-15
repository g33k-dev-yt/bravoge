#pragma once

#include <QVector>
#include <QWidget>

#include "bravoge/project/assets.h"
#include "bravoge/project/project.h"

class QLabel;
class QLineEdit;
class QListWidget;
class QPushButton;

namespace bravoge {

/// Stage 6: WAV sounds under assets/audio.
///
/// The list shows every sound with its play() id and either "OK" and its WAV
/// format or "INVALID" and the reason. Import copies a PCM WAV into the
/// project (files are written immediately, so there is no unsaved state);
/// Remove deletes the file after the panel's own confirmation.
class AudioPanel : public QWidget {
    Q_OBJECT

public:
    explicit AudioPanel(QWidget *parent = nullptr);

    void setProject(const Project &project);
    void clear();
    void refresh();

    bool isOpen() const { return m_project.isOpen(); }
    int soundCount() const;
    QVector<SoundFile> sounds() const { return m_sounds; }
    QString selectedId() const;

    /// Copies `sourceWav` into assets/audio/<soundName>.wav, refreshes the
    /// list and selects the new sound. On failure nothing is written and the
    /// reason is shown in the panel and the log.
    bool importWav(const QString &sourceWav, const QString &soundName, QString *error);
    bool removeSoundById(const QString &soundId, QString *error);

    static QString suggestSoundName(const QString &filePath);

signals:
    void changed(); // a sound file was added or removed
    void logMessage(const QString &text, bool error);

private:
    void buildUi();
    void setStatus(const QString &text, bool error);
    void updateButtons();
    void selectSound(const QString &id);
    void onSelectionChanged();

    Project m_project;
    QVector<SoundFile> m_sounds;

    QListWidget *m_list = nullptr;
    QLabel *m_emptyHint = nullptr;
    QLabel *m_status = nullptr;
    QLabel *m_nameHint = nullptr;
    QLineEdit *m_nameEdit = nullptr;
    QPushButton *m_importButton = nullptr;
    QPushButton *m_removeButton = nullptr;
};

} // namespace bravoge
