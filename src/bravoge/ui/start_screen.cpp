#include "ui/start_screen.h"

#include "bravoge/ui/theme.h"

#include <QDir>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QPixmap>
#include <QPushButton>
#include <QVBoxLayout>

namespace bravoge {

StartScreen::StartScreen(QWidget *parent) : QWidget(parent) { buildUi(); }

void StartScreen::buildUi() {
    // The content sits in one readable column, up to 780 px wide, centred by
    // two stretches. The mid stretch factor lets the column grow first and caps
    // it at 780; whatever is left over goes to the stretches, so the column
    // stays centred on wide windows and shrinks cleanly on narrow ones.
    auto *outer = new QHBoxLayout(this);
    outer->setContentsMargins(32, 32, 32, 28);
    outer->setSpacing(0);

    auto *column = new QWidget(this);
    column->setMaximumWidth(780);
    column->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    auto *box = new QVBoxLayout(column);
    box->setContentsMargins(0, 0, 0, 0);
    box->setSpacing(0);

    // ---------------------------------------------------------------- brand
    auto *brandRow = new QWidget(column);
    auto *brandLayout = new QHBoxLayout(brandRow);
    brandLayout->setContentsMargins(0, 0, 0, 0);
    brandLayout->setSpacing(12);

    auto *logo = new QLabel(brandRow);
    const QString assets = Theme::assetsDirectory();
    bool haveLogo = false;
    if (!assets.isEmpty()) {
        const QPixmap pix(assets + QStringLiteral("/branding/logo.png"));
        if (!pix.isNull()) {
            // 256 -> 64 is an exact quarter, so the pixel art stays crisp.
            logo->setPixmap(pix.scaled(64, 64, Qt::KeepAspectRatio, Qt::FastTransformation));
            logo->setFixedSize(64, 64);
            logo->setAlignment(Qt::AlignCenter);
            logo->setAccessibleName(QStringLiteral("BravoGE icon"));
            haveLogo = true;
        }
    }
    if (haveLogo) {
        brandLayout->addWidget(logo);
    } else {
        logo->hide();
    }

    auto *brandText = new QWidget(brandRow);
    auto *brandTextLayout = new QVBoxLayout(brandText);
    brandTextLayout->setContentsMargins(0, 0, 0, 0);
    brandTextLayout->setSpacing(2);
    auto *brandName = new QLabel(QStringLiteral("BravoGE"), brandText);
    brandName->setProperty("role", "brand");
    auto *studio = new QLabel(QStringLiteral("A Moron Bytes Game Studio Product"), brandText);
    studio->setProperty("role", "product");
    brandTextLayout->addWidget(brandName);
    brandTextLayout->addWidget(studio);
    brandLayout->addWidget(brandText);
    brandLayout->addStretch(1);

    box->addWidget(brandRow);
    box->addSpacing(36);

    // ---------------------------------------------------------------- hero
    // The headline is the required phrase; the paragraph below it says plainly
    // how preview works and which tools are live, not hidden behind a tooltip.
    auto *headline = new QLabel(QStringLiteral("Run your game anytime."), column);
    headline->setProperty("role", "h1");
    box->addWidget(headline);
    box->addSpacing(8);

    auto *lead = new QLabel(
        QStringLiteral("Build games for the Bravo console in one place: projects, EasyScript, "
                       "pixel art, maps and export.\n"
                       "160x120 screen, the Bravo palette, no setup."),
        column);
    lead->setProperty("muted", true);
    lead->setWordWrap(true);
    box->addWidget(lead);
    box->addSpacing(12);

    auto *note = new QLabel(
        QStringLiteral("Preview is live: press F5 and BravoGE runs your game with the same "
                       "Bravo runtime that plays .brv packages. It finds bravo.exe next to "
                       "BravoGE, in C:\\Program Files\\Bravo or on PATH; set BRAVO_RUNTIME to "
                       "use another copy. The Scene view places objects on the 160x120 screen and "
                       "attaches scripts to them; sprites, maps, audio and .brv export (Ctrl+E) are "
                       "live too, and autosave keeps a recovery copy of unsaved work. Rooms, UI "
                       "and 3D are real tools: rooms.json, ui.json and world3d.json feed the "
                       "generated src/main.es."),
        column);
    note->setProperty("role", "note");
    note->setWordWrap(true);
    box->addWidget(note);
    box->addSpacing(24);

    // ---------------------------------------------------------------- actions
    auto *actions = new QWidget(column);
    auto *actionLayout = new QHBoxLayout(actions);
    actionLayout->setContentsMargins(0, 0, 0, 0);
    actionLayout->setSpacing(12);

    auto *newButton = new QPushButton(QStringLiteral("New Game"), actions);
    newButton->setObjectName(QStringLiteral("newGameButton"));
    newButton->setProperty("role", "big");
    newButton->setMinimumHeight(88);
    newButton->setToolTip(
        QStringLiteral("Create a project folder with bravo.project.json, src/main.es and a "
                       "16-colour palette (Ctrl+N)"));
    newButton->setAccessibleDescription(
        QStringLiteral("Creates a new game project in a folder you choose"));
    newButton->setFocus();

    auto *openButton = new QPushButton(QStringLiteral("Open Project"), actions);
    openButton->setObjectName(QStringLiteral("openProjectButton"));
    openButton->setProperty("role", "big");
    openButton->setMinimumHeight(88);
    openButton->setToolTip(
        QStringLiteral("Pick a project folder containing bravo.project.json (Ctrl+O)"));
    openButton->setAccessibleDescription(
        QStringLiteral("Opens an existing BravoGE project folder"));

    actionLayout->addWidget(newButton, 1);
    actionLayout->addWidget(openButton, 1);
    box->addWidget(actions);

    connect(newButton, &QPushButton::clicked, this, &StartScreen::newGameRequested);
    connect(openButton, &QPushButton::clicked, this, &StartScreen::openProjectRequested);

    box->addSpacing(30);

    // ---------------------------------------------------------------- recent
    auto *recentHead = new QWidget(column);
    auto *recentHeadLayout = new QHBoxLayout(recentHead);
    recentHeadLayout->setContentsMargins(0, 0, 0, 0);
    auto *recentTitle = new QLabel(QStringLiteral("Recent Projects"), recentHead);
    recentTitle->setProperty("role", "h2");
    m_recentHint = new QLabel(recentHead);
    m_recentHint->setProperty("muted", true);
    recentHeadLayout->addWidget(recentTitle);
    recentHeadLayout->addStretch(1);
    recentHeadLayout->addWidget(m_recentHint);
    box->addWidget(recentHead);
    box->addSpacing(10);

    auto *recentPanel = new QFrame(column);
    recentPanel->setProperty("role", "panel");
    auto *recentLayout = new QVBoxLayout(recentPanel);
    recentLayout->setContentsMargins(6, 6, 6, 6);
    recentLayout->setSpacing(4);

    m_recent = new QListWidget(recentPanel);
    m_recent->setObjectName(QStringLiteral("recentList"));
    m_recent->setFrameShape(QFrame::NoFrame);
    m_recent->setMinimumHeight(132);
    m_recent->setMaximumHeight(196);
    m_recent->setUniformItemSizes(true);
    m_recent->setAccessibleName(QStringLiteral("Recent Projects"));
    m_recent->setToolTip(
        QStringLiteral("Select a project to open it. Projects whose folder is gone disappear "
                       "from this list automatically."));
    recentLayout->addWidget(m_recent);

    m_emptyHint = new QLabel(
        QStringLiteral("Nothing here yet. Your first project will show up in this list."),
        recentPanel);
    m_emptyHint->setProperty("muted", true);
    m_emptyHint->setAlignment(Qt::AlignCenter);
    m_emptyHint->setMinimumHeight(132);
    m_emptyHint->setWordWrap(true);
    recentLayout->addWidget(m_emptyHint);

    box->addWidget(recentPanel);

    // A single click or Enter opens; no double-click precision needed.
    connect(m_recent, &QListWidget::itemActivated, this, [this](QListWidgetItem *item) {
        if (!item) return;
        const QString folder = item->data(Qt::UserRole).toString();
        if (!folder.isEmpty()) emit recentProjectRequested(folder);
    });
    connect(m_recent, &QListWidget::itemClicked, this, [this](QListWidgetItem *item) {
        if (!item) return;
        const QString folder = item->data(Qt::UserRole).toString();
        if (!folder.isEmpty()) emit recentProjectRequested(folder);
    });

    box->addStretch(1);
    box->addSpacing(24);

    // ---------------------------------------------------------------- footer
    auto *rule = new QFrame(column);
    rule->setProperty("role", "hline");
    rule->setFixedHeight(1);
    box->addWidget(rule);
    box->addSpacing(12);

    auto *footer = new QLabel(
        QStringLiteral("Beta 0.3.1: place objects on the 160x120 scene at 4x (640x480), drag "
                       "scripts onto them and BravoGE generates src/main.es; edit Rooms, UI / HUD "
                       "and 3D wireframes; write code with Find (Ctrl+F) and Replace (Ctrl+H); "
                       "draw sprites and the 16-colour palette; paint tile maps; import WAV sounds; "
                       "run the game (F5) in the real Bravo runtime; export a checked .brv package "
                       "(Ctrl+E) that standalone Bravo opens. EasyCode.exe (Easy-Code, the "
                       "standalone EasyScript editor) ships next to BravoGE.exe. F1 lists every "
                       "shortcut."),
        column);
    footer->setProperty("muted", true);
    footer->setWordWrap(true);
    box->addWidget(footer);

    outer->addStretch(1);
    outer->addWidget(column, 10);
    outer->addStretch(1);
}

void StartScreen::setRecentProjects(const QStringList &folders) {
    m_recent->clear();
    for (const QString &folder : folders) {
        const QDir dir(folder);
        auto *item = new QListWidgetItem(dir.dirName(), m_recent);
        item->setData(Qt::UserRole, folder);
        item->setData(Qt::ToolTipRole, folder);
        item->setData(Qt::AccessibleTextRole,
                      QStringLiteral("Open project %1 in %2").arg(dir.dirName(), folder));
    }
    const bool empty = folders.isEmpty();
    m_recent->setVisible(!empty);
    m_emptyHint->setVisible(empty);
    m_recentHint->setText(empty ? QString()
                                : (folders.size() == 1
                                       ? QStringLiteral("1 project")
                                       : QStringLiteral("%1 projects").arg(folders.size())));
}

} // namespace bravoge
