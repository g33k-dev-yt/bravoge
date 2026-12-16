#include "ui/about_dialog.h"

#include "bravoge/ui/theme.h"

#include <QDialogButtonBox>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QPixmap>
#include <QPushButton>
#include <QVBoxLayout>

namespace bravoge {

AboutDialog::AboutDialog(QWidget *parent) : QDialog(parent) {
    setWindowTitle(QStringLiteral("About BravoGE"));
    setModal(true);
    setMinimumWidth(480);
    setObjectName(QStringLiteral("aboutDialog"));

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(24, 22, 24, 18);
    layout->setSpacing(0);

    auto *head = new QWidget(this);
    auto *headLayout = new QHBoxLayout(head);
    headLayout->setContentsMargins(0, 0, 0, 0);
    headLayout->setSpacing(14);

    const QString assets = Theme::assetsDirectory();
    bool haveWordmark = false;
    if (!assets.isEmpty()) {
        const QPixmap icon(assets + QStringLiteral("/branding/logo.png"));
        if (!icon.isNull()) {
            auto *logo = new QLabel(head);
            // 256 -> 64 is an exact quarter: pixel art stays crisp.
            logo->setPixmap(icon.scaled(64, 64, Qt::KeepAspectRatio, Qt::FastTransformation));
            logo->setAccessibleName(QStringLiteral("BravoGE icon"));
            logo->setFixedSize(64, 64);
            logo->setAlignment(Qt::AlignCenter);
            headLayout->addWidget(logo);
        }
    }

    auto *names = new QWidget(head);
    auto *namesLayout = new QVBoxLayout(names);
    namesLayout->setContentsMargins(0, 0, 0, 0);
    namesLayout->setSpacing(4);
    auto *product = new QLabel(QStringLiteral("BravoGE"), names);
    product->setProperty("role", "h1");
    if (!assets.isEmpty()) {
        const QPixmap word(assets + QStringLiteral("/branding/bravoge_wordmark.png"));
        if (!word.isNull()) {
            // The wordmark is 340x72; half size keeps the 3x5 pixel grid even.
            product->setPixmap(word.scaled(word.width() / 2, word.height() / 2,
                                           Qt::KeepAspectRatio, Qt::FastTransformation));
            product->setAccessibleName(QStringLiteral("BravoGE"));
            product->setToolTip(QStringLiteral("BravoGE"));
            haveWordmark = true;
        }
    }
    auto *tagline = new QLabel(QStringLiteral("A Moron Bytes Game Studio Product"), names);
    tagline->setProperty("muted", true);
    auto *version =
        new QLabel(QStringLiteral("Version %1").arg(QString::fromLatin1(BRAVOGE_VERSION)),
                   names);
    version->setProperty("muted", true);
    if (haveWordmark) {
        namesLayout->addWidget(product, 0, Qt::AlignLeft);
        namesLayout->addSpacing(2);
    } else {
        namesLayout->addWidget(product);
    }
    namesLayout->addWidget(tagline);
    namesLayout->addWidget(version);
    headLayout->addWidget(names);
    headLayout->addStretch(1);

    layout->addWidget(head);
    layout->addSpacing(18);

    auto *rule = new QFrame(this);
    rule->setProperty("role", "hline");
    rule->setFixedHeight(1);
    layout->addWidget(rule);
    layout->addSpacing(16);

    auto *body = new QLabel(
        QStringLiteral(
            "<p>A friendly place to make games for the Bravo virtual console:<br>"
            "projects, EasyScript, pixel art, maps and <b>.brv</b> export.</p>"
            "<p><b>Beta 0.3.2.</b> Create, open and save projects in a Unity + PICO-8 style "
            "workspace: a Scene view of the 160x120 screen at exactly 4x (640x480), an object list, "
            "a script shelf you drag onto objects, an Inspector and a console prompt. BravoGE "
            "generates <b>src/main.es</b> from the scene, or you can write it by hand in the Code "
            "tool with EasyScript syntax colouring, smart indentation and live checks; draw sprites "
            "on the 16-colour palette; paint tile maps with a whole-map preview; import WAV sounds; "
            "run the game (F5) in the real Bravo runtime; export a validated <b>.brv</b> package "
            "(Ctrl+E) that opens in standalone Bravo. Autosave keeps a recovery copy of unsaved "
            "work without touching the real project files.</p>"
            "<p>Preview starts the same Bravo runtime that plays exported .brv packages - "
            "BravoGE does not ship a separate interpreter. Rooms, UI / HUD and 3D wireframes "
            "are real tools (rooms.json, ui.json, world3d.json) whose data the generated "
            "src/main.es draws in the runtime; Find / Replace, Settings, a contrast report, "
            "colour-blind-safe colours and a crash report dialog are built in.</p>"
            "<p>Since 0.3.2 the package also ships <b>Easy-Code 0.1.1</b>, the standalone EasyScript "
            "editor, as EasyCode.exe next to BravoGE.exe. Easy-Code shares the same lint rules "
            "and starts the real Bravo runtime for Check (F7) and Run (F5).</p>"),
        this);
    body->setWordWrap(true);
    body->setTextFormat(Qt::RichText);
    body->setObjectName(QStringLiteral("aboutBody"));
    layout->addWidget(body);
    layout->addSpacing(16);

    auto *footNote = new QLabel(
        QStringLiteral("Made by Moron Bytes Game Studio\nC++17 / CMake / Qt 6 Widgets"), this);
    footNote->setProperty("muted", true);
    footNote->setWordWrap(true);
    layout->addWidget(footNote);

    layout->addSpacing(18);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Close, this);
    buttons->button(QDialogButtonBox::Close)->setText(QStringLiteral("Close"));
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    layout->addWidget(buttons);
}

} // namespace bravoge
