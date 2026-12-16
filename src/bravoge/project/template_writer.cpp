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

const char *kEmptyScript =
    "# Bravo - empty project. Write your game here and press F5 to run it.\n"
    "\n"
    "function init() {\n"
    "}\n"
    "\n"
    "function update(dt) {\n"
    "}\n"
    "\n"
    "function draw() {\n"
    "    clear(0)\n"
    "}\n";

const char *kDodgeScript =
    "# Bravo - Dodge. Move the hero with the arrow keys and stay away from the\n"
    "# falling rock. Press F5 in BravoGE to play it in the Bravo runtime.\n"
    "\n"
    "let hero_x = 72\n"
    "let hero_y = 96\n"
    "let speed = 70\n"
    "let rock_x = 60\n"
    "let rock_y = 0\n"
    "let rock_speed = 48\n"
    "let score = 0\n"
    "\n"
    "function init() {\n"
    "    hero_x = 72\n"
    "    hero_y = 96\n"
    "    rock_x = random(8, 140)\n"
    "    rock_y = 0\n"
    "    score = 0\n"
    "}\n"
    "\n"
    "function update(dt) {\n"
    "    if button(\"left\") {\n"
    "        hero_x -= speed * dt\n"
    "    }\n"
    "    if button(\"right\") {\n"
    "        hero_x += speed * dt\n"
    "    }\n"
    "    if button(\"up\") {\n"
    "        hero_y -= speed * dt\n"
    "    }\n"
    "    if button(\"down\") {\n"
    "        hero_y += speed * dt\n"
    "    }\n"
    "    if hero_x < 4 {\n"
    "        hero_x = 4\n"
    "    }\n"
    "    if hero_x > 148 {\n"
    "        hero_x = 148\n"
    "    }\n"
    "    if hero_y < 16 {\n"
    "        hero_y = 16\n"
    "    }\n"
    "    if hero_y > 104 {\n"
    "        hero_y = 104\n"
    "    }\n"
    "    rock_y += rock_speed * dt\n"
    "    if rock_y > 120 {\n"
    "        rock_y = -8\n"
    "        rock_x = random(8, 140)\n"
    "        score += 1\n"
    "        rock_speed += 4\n"
    "    }\n"
    "    if rock_x + 8 > hero_x and rock_x < hero_x + 8 and rock_y + 8 > hero_y and rock_y < hero_y + 8 {\n"
    "        rock_y = -8\n"
    "        rock_x = random(8, 140)\n"
    "        rock_speed = 48\n"
    "        score = 0\n"
    "    }\n"
    "}\n"
    "\n"
    "function draw() {\n"
    "    clear(0)\n"
    "    rect(4, 4, 32, 9, 1)\n"
    "    text(6, 6, \"SCORE\", 0)\n"
    "    text(24, 6, score, 0)\n"
    "    rect(rock_x, rock_y, 8, 8, 8)\n"
    "    rect(hero_x, hero_y, 8, 8, 11)\n"
    "}\n";

} // namespace

QString starterScript() { return QString::fromUtf8(kStarterScript); }

QString scriptForTemplate(const QString &id) {
    if (id == QLatin1String("empty")) return QString::fromUtf8(kEmptyScript);
    if (id == QLatin1String("dodge")) return QString::fromUtf8(kDodgeScript);
    return starterScript();
}

QVector<TemplateInfo> templates() {
    return {
        {QStringLiteral("starter"), QStringLiteral("Starter - Hero and Gem"),
         QStringLiteral("A small sprite demo: move the hero around with the arrow keys.")},
        {QStringLiteral("dodge"), QStringLiteral("Dodge - Arcade"),
         QStringLiteral("Move left/right and dodge falling rocks while the score climbs.")},
        {QStringLiteral("empty"), QStringLiteral("Empty - Plain Screen"),
         QStringLiteral("Only the three empty hooks (init, update, draw) to start from scratch.")},
    };
}

QVector<File> templateFiles(const QString &id, const QString &name, const QString &slug) {
    QVector<File> files = defaultTemplate(name, slug);
    for (File &f : files) {
        if (f.relativePath == QLatin1String("src/main.es"))
            f.content = scriptForTemplate(id);
    }
    return files;
}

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
