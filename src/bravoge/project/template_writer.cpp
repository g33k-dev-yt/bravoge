#include "bravoge/project/template_writer.h"

#include <QDateTime>
#include <QJsonDocument>
#include <QJsonObject>

namespace bravoge {
namespace TemplateWriter {

namespace {

// The starter program follows docs/03_EASYSCRIPT.md: top-level `let`, `init`,
// `update(dt)` and `draw()`, colours as indices 0..15. It stays ASCII-only
// because the Bravo lexer treats non-ASCII bytes as an error.
const char *kStarterScript =
    "# Bravo - starter game. Press F5 in BravoGE to run it in the Bravo runtime.\n"
    "# The hero and gem come from assets/sprites.png (Sprites tool on the left).\n"
    "\n"
    "let player_x = 72\n"
    "let player_y = 52\n"
    "let speed = 60\n"
    "\n"
    "function init() {\n"
    "    player_x = 72\n"
    "    player_y = 52\n"
    "}\n"
    "\n"
    "function update(dt) {\n"
    "    if button(\"left\") {\n"
    "        player_x -= speed * dt\n"
    "    }\n"
    "\n"
    "    if button(\"right\") {\n"
    "        player_x += speed * dt\n"
    "    }\n"
    "\n"
    "    if button(\"up\") {\n"
    "        player_y -= speed * dt\n"
    "    }\n"
    "\n"
    "    if button(\"down\") {\n"
    "        player_y += speed * dt\n"
    "    }\n"
    "}\n"
    "\n"
    "function draw() {\n"
    "    clear(0)\n"
    "    sprite(\"gem\", 20, 52)\n"
    "    sprite(\"hero\", player_x, player_y)\n"
    "    text(4, 4, \"HELLO BRAVO\", 1)\n"
    "}\n";

} // namespace

QString starterScript() { return QString::fromUtf8(kStarterScript); }

QStringList defaultDirectories() {
    return {QStringLiteral("src"),          QStringLiteral("assets"),
            QStringLiteral("assets/sprites"), QStringLiteral("assets/maps"),
            QStringLiteral("assets/audio"), QStringLiteral("exports")};
}

QVector<File> defaultTemplate(const QString &name, const QString &slug) {
    QVector<File> files;

    QJsonObject engine;
    engine.insert(QStringLiteral("target"), QStringLiteral("bravo"));
    engine.insert(QStringLiteral("easy_script"), 1);
    QJsonObject screen;
    screen.insert(QStringLiteral("width"), 160);
    screen.insert(QStringLiteral("height"), 120);
    engine.insert(QStringLiteral("screen"), screen);

    QJsonObject assets;
    assets.insert(QStringLiteral("palette"), QStringLiteral("assets/palette.json"));
    assets.insert(QStringLiteral("sprites_dir"), QStringLiteral("assets/sprites"));

    QJsonObject exportCfg;
    exportCfg.insert(QStringLiteral("dir"), QStringLiteral("exports"));
    exportCfg.insert(QStringLiteral("package"), slug + QStringLiteral(".brv"));

    QJsonObject root;
    root.insert(QStringLiteral("format"), QString::fromLatin1("bravoge-project"));
    root.insert(QStringLiteral("format_version"), 1);
    root.insert(QStringLiteral("name"), name);
    root.insert(QStringLiteral("slug"), slug);
    root.insert(QStringLiteral("created"),
                QDateTime::currentDateTimeUtc().toString(Qt::ISODate));
    root.insert(QStringLiteral("engine"), engine);
    root.insert(QStringLiteral("entry"), QStringLiteral("src/main.es"));
    root.insert(QStringLiteral("assets"), assets);
    root.insert(QStringLiteral("export"), exportCfg);

    files.push_back({QStringLiteral("bravo.project.json"),
                     QString::fromUtf8(
                         QJsonDocument(root).toJson(QJsonDocument::Indented))});
    files.push_back({QStringLiteral("src/main.es"), starterScript()});

    // A README inside the project explains the layout without sending the user
    // to an external document.
    const QString readme =
        QStringLiteral(
            "# %1\n"
            "\n"
            "A Bravo game project created in BravoGE.\n"
            "\n"
            "  src/main.es           game code (EasyScript)\n"
            "  assets/palette.json   project palette (16 colours, up to 256)\n"
            "  assets/sprites.png    sprite sheet (8-bit indexed PNG, 256-colour slots)\n"
            "  assets/sprites.json   sprite names and rectangles on the sheet\n"
            "  assets/maps/          tile maps (*.json, one map per file)\n"
            "  assets/audio/         WAV sounds (play(\"assets/audio/<name>\"))\n"
            "  exports/              finished .brv packages (Export in BravoGE)\n"
            "\n"
            "bravo.project.json describes the project - you do not need to edit it by hand.\n"
            "The same project runs in Bravo's development mode: bravo <project folder>.\n")
            .arg(name);
    files.push_back({QStringLiteral("README.md"), readme});

    return files;
}

} // namespace TemplateWriter
} // namespace bravoge
