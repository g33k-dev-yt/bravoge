# BravoGE

![BravoGE wordmark](assets/branding/bravoge_wordmark.png)

**BravoGE - A Moron Bytes Game Studio Product**

A desktop project manager and editor for games made for the **Bravo** virtual
console: C++17, CMake and Qt 6 Widgets, built for Windows first.

This is **version 0.3.2 beta** (Stages 1-8, the G1-G14 sidequests and bundled
Easy-Code 0.1.1). It
creates, opens and saves BravoGE projects in a Unity + PICO-8 style workspace:
a **Scene view** of the 160x120 screen at exactly 4x (640x480, the R36S
screen), objects you drag around, a script shelf you drag onto objects, an
Inspector, a bottom Problems / Log dock with a console prompt and a Code tool
where BravoGE's generated `src/main.es` or your hand-written scripts are edited
with syntax colouring, smart indentation and live checks. It runs the game (F5)
in the **real Bravo runtime** - the same `bravo.exe` that plays `.brv`
packages - and covers the rest of the workflow in one place: a 16-colour
palette view and pixel sprite editor, an 8x8 tile map editor with a whole-map
preview, WAV sound import, real **Rooms**, **UI** and **3D** editors whose data
(`rooms.json`, `ui.json`, `world3d.json`) is compiled into the generated
EasyScript, and autosave/recovery of unsaved work. **Export** (`Ctrl+E`)
validates the project and writes a `.brv` package that standalone Bravo opens.
BravoGE is not an interpreter and does not ship its own EasyScript VM.

Every tool on the rail is live - nothing is disabled as "planned" any more.
0.3.0 also adds Find/Replace (`Ctrl+F` / `Ctrl+H`), a Keyboard Shortcuts
dialog (`F1`), **Settings** (Bravo runtime path, 100/125/150% interface scale,
colour-blind-safe palette), a contrast report, Save Log to file, New Game
templates, external file-change detection, a crash-report dialog, window-state
memory and a `--validate` / `--version` / `--help` command line.

0.3.2 bundles **Easy-Code 0.1.1**, the standalone EasyScript editor from its
own repository ([g33k-dev-yt/easy-code](https://github.com/g33k-dev-yt/easy-code)).
Every BravoGE package ships `EasyCode.exe` next to `BravoGE.exe`: a full
editor with live lint, Format Document and Check / Run through the real Bravo
runtime. The Easy-Code source snapshot lives in `third_party/easycode/` and is
built as part of this project; `tools\sync_easycode.bat` copies a newer checkout
from the sibling `..\..\EasyCode\Source` folder. BravoGE itself does not call
into Easy-Code - it is a separate program that travels in the same folder.

0.3.2 keeps the bundle at Easy-Code 0.1.1 and agrees with the Bravo 0.1.2
runtime: the unknown-function lint message and its "Czy chodzilo o ...?" hint
use the runtime wording and edit-distance threshold (<= 2), the Problems panel
and the game report the same text, and the Preview parser accepts both the old
`blad wykonania w draw(): <file>:<line>:<col> - <msg>` shape and the 0.1.2
`<file>:<line>:<col> - blad wykonania w draw(): <msg>` shape. Drift tests pin
the keyword and built-in lists and the suggestion threshold to the Bravo
sources.

![BravoGE start screen](docs/screenshots/start.png)

## Editor shell (UI preview)

`editor-ui/` is a standalone Electron + React + Tailwind CSS replica of the
Unity 6 dark editor layout, prepared as the new look for BravoGE: frameless
title bar and menus, Play Mode toolbar, Hierarchy, Scene / Game viewport with a
canvas grid and XYZ gizmo, Project / Console dock, an Inspector with draggable
X / Y / Z scrubbers, drag-resizable splitters, detachable floating panels and a
command palette. It runs from Node.js (`cd editor-ui`, `npm install`,
`npm start`) and is independent of the Qt application described below. It is a
UI shell only: the scene, Hierarchy, Inspector and Console currently use sample
data and are not yet connected to the BravoGE project format or the Bravo
runtime. See [`editor-ui/README.md`](editor-ui/README.md) for controls,
shortcuts, screenshots and known limitations.

## What works in 0.3.2 beta

### Bundled Easy-Code (0.3.2 beta)

- `EasyCode.exe` (Easy-Code 0.1.1) sits next to `BravoGE.exe` in the portable
  folder, the installer folder (`%LOCALAPPDATA%\Programs\BravoGE`) and the
  Start Menu folder, sharing the same Qt libraries and `assets\easycode`
  branding.
- It edits `.es` files with EasyScript syntax colouring, live lint shared with
  BravoGE, **Format Document** (`Ctrl+Shift+F`), Find / Replace and
  **Check (F7) / Run (F5)** through `bravo.exe`. When no runtime is found it
  lists every location it tried.
- Its own tests are not part of BravoGE's `ctest`; they live with the Easy-Code
  repository and run there (`tools\build_msvc.bat` in that checkout).
- The About dialog and start screen mention the bundled editor; the uninstaller
  removes `EasyCode.exe` together with BravoGE.

### Workspace and scene mode

- **Layout** - top toolbar (Save, **Play** / Run, Stop, Export), far-left icon
  rail, left **PROJECT / ASSETS** dock (OBJECTS list, SCRIPTS shelf, asset
  shortcuts), centre tool page with the **Scene** view, right **Inspector** dock
  and bottom **PROBLEMS / LOG** dock with a console prompt - the Unity / Godot
  dock structure drawn in the Bravo pixel-art theme (square corners, pixel
  icons, hairline borders).
- **Scene mode** - a plain project opens on the **Code** tool with a
  hand-written `src/main.es`. Adding an object (or creating a script) switches
  the project to **Scene mode**: the hand-written script is kept as
  `scripts/main_backup.es` and BravoGE now **generates** `src/main.es` from
  `objects.json` and `scripts/*.es`. A project with `objects.json` opens in
  Scene mode; a broken `objects.json` is reported and falls back to plain mode.
  Saving writes `objects.json`, `scripts/*.es` and the generated `src/main.es`;
  autosave and recovery include the scene and every custom script.
- **Scene view** - the 160x120 game screen at exactly 4x (640x480) on a dark
  surround, with a 4/8-pixel grid, object sprites, a **No objects yet** hint,
  selection border with handles, drag to move (Shift snaps to 8 px) and drop
  highlight when a script is dragged over the stage.
- **Objects** - **+ Add Object** places a sprite at the walking position and
  selects it. Objects have a name (validated and unique), sprite, x/y, a
  `draw_sprite` toggle and attached scripts. The Inspector edits all of them;
  remove clears the selection. Removing logs which object went away.
- **Scripts** - five built-in read-only presets (**Player**, **Enemy**,
  **Coin**, **Platform**, **Bouncer**), custom scripts in `scripts/<id>.es`,
  **New Script** (unique, valid EasyScript ids; preset ids are refused),
  **Delete** (detaches from every object), drag a script onto an object or use
  **Attach** / **Detach** in the Inspector. Attaching checks the id, the file
  and duplicates and logs a clear error otherwise. Each instance's script is
  rewritten for that object (`o1_x`, `o1_mover_speed`, ...) so two objects can
  share one script without sharing state.
- **Code tool** - edits the generated `src/main.es` (read-only) or the selected
  custom script (editable) or reads a preset (read-only); **Show src/main.es**
  jumps back to the generated script. Switching context updates the file label
  and the live checks.
- **Console** - type `help`, `run`/`play`, `stop`, `save`, `export`, `clear`,
  `version`, `scene`, `scripts`, `ls`, `cat <file>`; unknown commands are errors.
  `cat` only reads files inside the project folder and `ls` hides `.bravoge/`.
- **Pixel art** - the branding set (`logos/`, `assets/branding/`,
  `assets/easycode/`) is drawn by `tools/make_branding.py` in the Bravo
  palette.

- **Start screen** - New Game, Open Project and Recent Projects (stored with
  `QSettings`, invalid entries disappear automatically, no crash on a missing
  folder). The headline reads *"Run your game anytime."* and a visible note
  explains how preview works (F5, `BRAVO_RUNTIME`) and that Rooms, UI and 3D
  are real tools feeding the generated `src/main.es`.
- **New Game** - asks for a game name, a template and a parent folder, then
  creates only inside the chosen folder. Three templates are offered:
  **Starter - Hero and Gem** (the classic moving-hero starter), **Dodge -
  Arcade** (a playable dodge game with `random()`, `draw()` and a `score`) and
  **Empty - Plain Screen** (a minimal `clear(1)` program). The chosen
  template's script becomes `src/main.es`; an unknown template id is refused
  with `Unknown game template "<id>".`

  ```
  <Game>/
    bravo.project.json      project manifest (format "bravoge-project", v1)
    README.md               short description of the project folder
    src/main.es             starter EasyScript program
    assets/palette.json     16 default colours (1..256 allowed)
    assets/sprites.png      starter sprite sheet (8-bit indexed PNG, 256-colour slots)
    assets/sprites.json     starter sprites: hero, gem, tile, grass (8x8 each)
    assets/maps/            tile maps (*.json, one map per file)
    assets/audio/           WAV sounds (play("assets/audio/<name>"))
    exports/                finished .brv packages
  ```

  `.bravoge/recovery.json` appears only while there is unsaved work (see
  *Autosave and recovery* below); it is never exported.
  If any of those files already exist, nothing is overwritten: the dialog names
  the files that are in the way.
- **Open Project** - validates the manifest (format id, format version, entry
  path, palette, paths that try to escape the project folder). On any error the
  currently open project stays open and the error explains what is wrong.
- **Save** - writes `src/main.es` first, then the changed assets (palette,
  sprites sheet and `sprites.json`, the current map), then the manifest, with
  `QSaveFile` so a crash never leaves a half-written file. Unsaved changes in
  any tool show as `*` in the window title; closing or switching projects asks
  **Save / Discard / Cancel** and says that unsaved script, sprites, palette
  and maps will be lost. Cancel aborts the close/switch, and a failed save
  keeps the window open. `Ctrl+S` saves everything; saving also removes the
  autosave recovery copy.
- **EasyScript editor** (Stage 2) - line numbers, a highlighted current line
  and a `Ln X, Col Y` position label.
  - **Syntax colouring** follows the Bravo lexer, not a second grammar:
    keywords are pink demi-bold, literals and numbers warm, built-in functions
    and the name after `function` lime, strings green, comments muted italic.
    An unterminated string is marked red with a wavy underline. Calls to your
    own functions stay plain text, so the colouring never claims a name is
    built in when Bravo would disagree.
  - **Indentation**: Enter keeps the current indentation and adds one level
    (4 spaces) after `{`; if the text after the caret starts with `}`, Enter
    first moves that brace to its own line. Tab inserts 4 spaces. Typing `}`
    on a line that only has indentation outdents it one level.
  - **Ctrl+/** toggles `# ` comments on the selected lines, keeping their
    indentation.
- **Live EasyScript checks** (debounced while typing; a conservative checker,
  not a parser - the Bravo runtime stays the judge): non-ASCII characters,
  unclosed or extra brackets, unclosed strings, and calls to unknown functions
  with a "Did you mean ...?" suggestion based on the Bravo built-in list.
- **Preview in the Bravo runtime** (Stage 3) - **Run** / `F5` and **Stop** /
  `Shift+F5`, also in the **Run** menu.
  - **Run** saves unsaved edits first (if saving fails, nothing is run and the
    old preview is not passed off as the current result), then starts
    `bravo.exe` on the project's `src/main.es` with the project folder as the
    working directory. A **visible status label** in the top bar says what is
    happening: *not started (F5)*, *starting...*, *running*, *stopping...*,
    *stopped*, *stopped with errors*, *unavailable - see Log*, or *Preview out
    of date - run again (F5)*.
  - **How the runtime is found** (first match wins): `BRAVO_RUNTIME`, then
    `BRAVO_EXE` - an explicit override is authoritative, so a wrong path is
    reported instead of silently using another copy; next to `BravoGE.exe`
    (`bravo.exe`, `Bravo.exe`, `runtime/bravo.exe`, `runtime/Bravo.exe`); the
    standard install folders (`%ProgramFiles%\Bravo\bravo.exe`,
    `%ProgramW6432%`, `%ProgramFiles(x86)%`,
    `%LOCALAPPDATA%\Programs\Bravo\bravo.exe`); then `bravo.exe` on `PATH`.
    When nothing is found the Log lists every place that was tried, and the
    status label's tooltip repeats it.
  - **Output capture**: everything Bravo prints on stdout goes to the **Log**
    tab. Error lines on stderr are understood in the runtime's own formats -
    `Bravo: <file>:<line>:<col> - <message>` and
    `Bravo: blad wykonania w <fn>(): <file>:<line>:<col> - <message>` (ASCII
    hyphen, en dash and em dash are accepted) - and become clickable rows in
    the **Problems** list next to the live checks; clicking one jumps to that
    line. Other stderr lines are shown as errors in the Log.
  - **Out-of-date results**: editing the script after a preview drops the
    runtime's findings (they described the old text) and marks the preview
    *out of date* until Run is pressed again.
  - **Stop** asks the runtime to close and kills it after a second if it does
    not; closing the project, switching projects or closing BravoGE also stops
    a running preview.
  - **Development mode in Bravo**: from Bravo 0.1.0 on, running a script inside
    a BravoGE project folder makes the runtime pick up the project's palette,
    sprites, maps and sounds and use a development save slot (`dev.<slug>`),
    so the preview shows the game as the project describes it. Older Bravo
    runtimes still run the script with the default palette.
- **Workspace** - top bar with the preview status, Save, Run, Stop and Export
  plus a visible **Export status** label (*Export: not built yet*, the built
  file and size, *Export out of date - export again (Ctrl+E)*, *Export
  refused: N error(s) - see Log*, *Export failed - see Log*). Left icon rail
  with **Scene**, **Code**, **Sprites**, **Maps**, **Audio**, **Rooms**,
  **UI** and **3D** all live (every tool button is reachable by Tab, has an
  accessible name and never says "Planned"). Centre tool page; bottom
  **Problems / Log** panel with clickable problems, a session log and a
  console prompt.
- **Branding** - window title, About dialog, `.rc` metadata and the start screen
  all carry *BravoGE - A Moron Bytes Game Studio Product* by *Moron Bytes Game
  Studio*. The icon (pixel "B" with the Bravo lime spine and a pink editor
  caret) and the wordmark are generated by `tools/make_branding.py`.

![BravoGE workspace](docs/screenshots/workspace.png)

### Export (Stage 4)

**Export** (`Ctrl+E`, the button in the top bar or **Run > Export .brv...**)
saves unsaved work first, validates the project and writes
`exports/<slug>.brv` atomically. Exporting the unchanged project twice gives
byte-identical packages.

- **Validation** runs before anything is written; errors refuse the export and
  leave an existing package untouched. Every problem is listed in the Log as
  `ERROR  <file>: <message>` / `WARNING  ...`, the Export status says
  *Export refused: N error(s) - see Log*, and a warning box lists the first
  errors. Warnings (for example an unknown function name the runtime would
  still tolerate) never block.
- **What is checked**: manifest fields (id, title, entry, 160x120 screen),
  palette (2..256 `#RRGGBB` entries), the entry script (empty, non-ASCII,
  unclosed strings, unbalanced brackets, unclosed text through the same live
  EasyScript checks), `assets/sprites.png` (8-bit indexed PNG that fits the
  palette) and `assets/sprites.json` (valid names, rectangles inside the
  sheet), every `assets/maps/*.json` (name, 8x8 tiles, dimensions, cell count,
  sprite names that exist on the sheet) and every `assets/audio/**/*.wav`
  (PCM, 8 or 16 bit, inside the file). Archive limits match Bravo's ZIP reader
  (64 MiB archive, 128 MiB uncompressed, 32 MiB per file, 4096 entries).
- **What is written**: a plain ZIP with no parent folder - `manifest.json`
  (`format_version` 1, `api_version` 1, id `bravoge.<slug>`, title, entry,
  screen, palette, optional `instr_limit`), `src/main.es`, the palette, the
  sprite sheet and `sprites.json`, the maps and the sounds (the member name
  without `.wav` is the `play()` id, e.g. `play("assets/audio/win")`).
- **Success** shows *Export Complete* with the path, file count and size; the
  Log records `Export: wrote <path> (N files, size, size uncompressed)` and
  any warnings. Editing anything afterwards changes the visible status to
  *Export out of date - export again (Ctrl+E)*.
- **Proven against the real runtime**: `test_export` and `test_ui` have
  opt-in end-to-end checks (`BRAVO_RUNTIME`) that run standalone
  `bravo.exe --check <package>` and `bravo.exe --shot <frame.ppm> <package>`;
  both the starter project and a game with edited sprites, a map, a sound and
  a script pass. One test drives the whole chain through the window: paint a
  sprite, add a sprite, paint a map, import a WAV, edit the script, press
  `Ctrl+E`, then run the exported `.brv` in Bravo.

### Sprites and palette (Stage 5)

The **Sprites** tool edits `assets/sprites.png` and `assets/sprites.json`; the
palette from `assets/palette.json` is always on screen next to the sheet.

![BravoGE sprites tool](docs/screenshots/sprites.png)

- **All 16 default colours are visible without opening a window**, eight per
  row in two rows; larger palettes scroll inside the same box. A swatch's
  tooltip says `Colour N: #RRGGBB (transparent index)` when it is the
  transparent index, and the label under the grid always spells out the
  selected colour: *Selected colour: 3 #FF5C8D* (with `(transparent)` added
  for the transparent index). Colour never carries meaning alone.
- **Pixel canvas** with a subtle grid, a visible outline around the selected
  sprite and the other sprites dimmed. Tools: **Pencil**, **Eraser** (paints
  the transparent index), **Fill** (flood fill limited to the selected
  sprite's rectangle) and **Picker** (selects the colour under the cursor).
  Right-click erases. Drawing is restricted to the selected sprite, so editing
  one sprite can never change a neighbour or another asset; clicking outside
  it is refused with a spoken reason.
- **Sprite list** (`hero  -  8x8 at 0,0`): pick a sprite to draw on it, **New...**
  adds an 8x8 sprite (the sheet grows to the right), **Rename...** and
  **Remove** work on the name (pixels stay on the sheet; removing a name that a
  map still uses is reported by export validation).
- **Undo / Redo** (`Ctrl+Z` / `Ctrl+Y`) cover every pixel change, palette edit,
  added/renamed/removed sprite, with a visible *Undo: N  |  Redo: M* count.
- **Zoom** (`-`, `+`, `Fit`, `Ctrl` + mouse wheel), a status line that names
  the selected sprite, tool and colour, and a **New Sprite** dialog that
  refuses invalid or duplicate names with a reason.
- **Save sprites** writes `assets/sprites.png` (8-bit indexed PNG using the
  project palette) and `assets/sprites.json` (`sheet`, `transparent_index`,
  `sprites{name:{x,y,w,h}}`) and the palette if it changed. A change marks the
  work unsaved and refreshes the Map tool's tile picker at once, so new sprites
  and colours appear there without reopening the project.
- **Edit colour...** changes the RGB of the selected palette slot; the swatch,
  the colour label, the canvas and the map tiles update immediately.
- The saved sheet is loaded by Bravo in development mode and inside exported
  `.brv` packages (covered by `test_export` and the opt-in real-runtime
  checks above).

### Maps, audio and autosave (Stage 6)

**Map** edits `assets/maps/*.json`: 8x8 tiles from the project's sprite sheet.

![BravoGE map tool](docs/screenshots/maps.png)

- **Tile picker** lists *Erase (empty cell)* plus every sprite on the sheet
  with its icon and size; the selected tile is named under the list (*Selected
  tile: "gem" (8x8)*). A tile that is not on the sheet is shown as
  `not on the sprite sheet` and refused with a reason.
- **Canvas** shows one square per tile with a subtle grid (cells are
  `tileSize x zoom`, default 24 px for 8 px tiles), left click paints, right
  click erases. A **whole-map preview** always shows the full result scaled to
  fit, next to the map size in tiles, cells, pixels and current zoom, and
  updates while you paint. Unknown sprite names found in a hand-edited map
  file are drawn with a red error tint and `?`.
- **Map list**: **New map...** (name, file name, size 1..64 tiles per side,
  validated), **Resize...** (keeps overlapping cells, blanks new ones),
  **Delete map...** (asks first), **Save map**. Switching maps with unsaved
  changes asks **Save / Discard / Cancel** first. Resizing and painting are
  undoable; **Undo: N  |  Redo: M** is always visible.
- A map file that cannot be read is reported in the Log with its file name
  (*Maps: cannot open assets/maps/...*) instead of being silently treated as an
  empty map; the other maps still open.
- **Audio** (`AudioPanel`) imports WAV files into `assets/audio/<name>.wav`:
  sound name (letters, digits, `_` and `-`), **Import WAV...**, **Remove
  sound** (asks first). Every sound is listed as
  `assets/audio/win  -  OK  -  22050 Hz, mono, 16-bit PCM  -  8.7 KB` or
  `...  -  INVALID: <reason>  -  ...`; the tooltip and status line show the
  exact call to use, `play("assets/audio/win")`. Import copies the file (the
  original stays where it is), validates it before writing, and refuses an
  existing name, an invalid name or a file that is not a PCM WAV with a
  spoken reason, logged as `Audio: <message>`.

![BravoGE audio tool](docs/screenshots/audio.png)

- **Autosave and recovery**: 20 seconds after work becomes unsaved and then
  every 20 seconds while it stays unsaved, BravoGE writes a recovery copy to
  `.bravoge/recovery.json` inside the project folder. It holds the script text,
  the dirty sprite sheet and palette, the dirty maps, the scene/scripts and the
  dirty `rooms.json`, `ui.json` and `world3d.json`, and it **never
  replaces `src/main.es`, the palette, the sprites, a map or a sound**: the
  files Bravo reads stay exactly as last saved. The Log notes once that the
  recovery copy is kept.
- When a project with a recovery copy is opened and the copy differs from the
  saved files, a dialog **Recover Unsaved Work?** names what differs
  (`src/main.es`, `sprites`, `palette`, `maps/<name>`, `rooms.json`, `ui.json`,
  `world3d.json`) and offers **Recover**
  (default) or **Discard** (Escape). Recovering puts the unsaved work back in
  the editors in memory, marks the project dirty and logs
  `Recovery: restored ...`; the files on disk change only when you save.
  Discarding removes the copy and logs `Recovery: discarded the autosave copy`.
  A stale copy (nothing differs from disk) is removed silently; an unreadable
  one is logged as `Autosave copy ignored: <reason>` and removed. Saving drops
  the copy.
- Unsaved work is tracked for the script, the sprites and palette, the
  current map, the scene/scripts and the rooms/UI/3D documents together;
  `Ctrl+S`, Run and Export save all of it.

### Rooms, UI and 3D (0.3.0 beta)

All three tools are real editors, saved next to `bravo.project.json` as
`rooms.json`, `ui.json` and `world3d.json`. Their data is compiled into the
generated `src/main.es` using only calls the Bravo runtime already has
(`clear`, `rect`, `outline`, `text`, `line`, `map_draw`, ...), so the game you
preview and export really contains them.

![BravoGE Rooms tool](docs/screenshots/rooms.png)

- **Rooms** (`rooms.json`, format `bravoge-rooms` v1) - add and name rooms,
  give each a background colour, a tile map from `assets/maps` and a spawn
  point, and add doorway exits (`x`, `y`, `w`, `h`, target room). The canvas
  paints the room at 3x. The generated script keeps `room_current`, declares
  `room_bgs` / `room_maps`, and in `update(dt)` checks the player object
  against the current room's exits; overlapping an exit moves the player to
  the target room's spawn point and switches room. Up to 64 rooms and 16
  exits each; duplicate names, broken JSON, a wrong format/version or too many
  entries are refused with a message.
- **UI** (`ui.json`, format `bravoge-ui` v1) - HUD elements of type `label`
  (`text(x, y, text, color)`), `panel` (`rect(x, y, w, h, color)`) and `bar`
  (an `outline` meter filled from a game variable such as `score`, with a
  maximum). Elements are drawn in `draw()` after everything else. Bar
  variables are declared as `let score = 0` if the scripts do not already
  define them. Up to 64 elements; invalid types or variable names are refused.
- **3D** (`world3d.json`, format `bravoge-3d` v1) - wireframe meshes (`cube`,
  `pyramid`, `octahedron`) with position, size and colour, a camera distance
  (80..400) and an optional spin in `update()`. The generated script computes
  the rotation and perspective projection and draws the edges with `line()`,
  so the Bravo runtime renders it for real; the tool canvas shows the same
  projection. Up to 16 meshes.
- Editing any of the three marks the project unsaved, switches a plain project
  into scene mode (generating `src/main.es`), refreshes live checks, and is
  included in Save, autosave/recovery and Export validation (an exit to a
  missing room is an error, a room map that does not exist is a warning).

![BravoGE UI tool](docs/screenshots/ui.png)

![BravoGE 3D tool](docs/screenshots/three_d.png)

### G1-G14 sidequests (0.3.0 beta)

- **Find and Replace** - `Ctrl+F` opens **Find / Replace** with a Find field,
  **Find Next** and **Match case**; the search wraps around, reports `Found
  "x".` or `"x" was not found.` and selects the match in the editor, switching
  to the Code tool if needed. `Ctrl+H` adds the Replace field and **Replace
  All**, which reports `Replaced N occurrence(s).` (or `Nothing to replace.`).
- **Keyboard Shortcuts** - `F1` opens a read-only list of every shortcut:
  `Ctrl+N/O/S/E`, `F5`, `Shift+F5`, `Ctrl+F`, `Ctrl+H`, `F1`, editor keys,
  Problems/Log copy keys and menu accelerators.
- **Settings** (menu action **Settings...**) - set the **Bravo runtime path**
  (overrides discovery; a wrong path is reported, never silently skipped),
  the **interface scale** (100%, 125% or 150%; saved in `QSettings` and applied
  on the next start through `QT_SCALE_FACTOR`, and `--scale N` on the command
  line overrides it), and the **colour-blind-safe palette**. The dialog says
  plainly that a scale change needs a restart, and every save is logged.
- **Contrast report** - a dialog showing the WCAG contrast ratio of every
  palette colour against the background and panel for the standard palette and
  for the colour-blind-safe palette, with `PASS`/`FAIL` against 4.5:1. Both
  palettes pass on the surfaces the report checks.
- **Colour-blind-safe colours** - a checkable menu action swaps the five
  semantic colours (warm, lime, pink, success, error) and the stylesheet to a
  colour-blind-safe set (warm `#F0E442`, lime `#56B4E9`, pink `#CC79A7`,
  success `#6FD3C7`, error `#F5A623`), persists the choice and logs `Palette:
  colour-blind-safe colours on` / `Palette: standard colours`.
- **Save Log to file** - the **Save Log...** button in the dock header and the
  **Save Log...** menu action write the whole session Log to a text file
  atomically (`QSaveFile`) and report the path in the Log.
- **Unsaved changes on every exit path** - closing the window, `Ctrl+Q`,
  closing or switching projects with **Open Project**, picking another recent
  project, **New Game** and opening a project from the command line all ask
  **Save / Discard / Cancel** when work is unsaved; Cancel keeps everything as
  it was and a failed save keeps the window open.
- **External file changes** - every 2 seconds BravoGE fingerprints the project
  files (`manifest`, palette, `objects.json`, `rooms.json`, `ui.json`,
  `world3d.json`, sprites, `scripts/*.es`, `src/main.es`, maps, sounds). When
  the project is clean it reloads and logs `Files changed on disk (changed:
  src/main.es) - reloaded`; when you have unsaved work it warns once in the
  Log (`... while you have unsaved work ...`) and keeps your text. Unchanged
  projects cost nothing.
- **Large files** - scripts over 200,000 characters pause the live check
  instead of freezing the editor; the status says `large file (N KB) - live
  check paused` and the Problems list shows a warning saying that Run or
  Export still checks it with the Bravo runtime. Normal scripts resume live
  checks immediately.
- **Crash report dialog** - a session marker is written on start and cleared
  on a clean exit. If the previous session died (a crash handler for
  `std::terminate` and SIGSEGV/SIGABRT/SIGFPE/SIGILL, or a kill), the next
  start shows **BravoGE Closed Unexpectedly** with the crash details and
  **Save Report...**, **Copy Report** and **Close** buttons; the report is
  shown once.
- **Preview stop reliability** - Stop never blocks on a stuck process:
  terminate first, kill after one second, and the Stop button/state guards
  against double clicks; closing the project, switching projects or closing
  the window stops the preview as well.
- **Problems panel keyboard use** - arrow keys move through problems,
  `Enter`/`Space` activates the focused problem (jumps to its line and brings
  the Code tool back), `Ctrl+C` copies the selected rows (with the "Did you
  mean" suggestion attached when there is one); in the Log tab `Ctrl+A`
  selects every line and `Ctrl+C` copies them.
- **Command line** - `BravoGE.exe --validate <project-folder-or-manifest>`
  checks a project without opening a window and prints the project, every
  issue and `OK: no errors, N warning(s), M file(s) would be packaged.` or
  `FAILED: N error(s), M warning(s).` (exit 0 ok, 1 errors, 2 bad arguments).
  `--version` / `-v` prints the version and `--help` / `-h` / `/?` prints
  usage. `--scale 100|125|150` overrides the saved scale for one run.
- **Window state** - window geometry and dock layout are saved on close and
  restored on the next start.

The R36S handheld is supported by the Bravo runtime only, never by BravoGE.

## Build (Windows)

Requirements:

- CMake 3.21 or newer and Ninja
- Visual Studio 2022 (or newer) with the MSVC C++ toolset
- Qt 6.5 or newer for MSVC 2022 64-bit (built and tested with **Qt 6.8.3**
  `msvc2022_64`)

One command, from the folder that contains this `Source` folder:

```bat
Source\tools\build_msvc.bat
```

The script finds `vcvars64.bat`, defaults `QT_DIR` to
`C:\Qt\6.8.3\msvc2022_64` (set `QT_DIR` to override), configures `build/` with
Ninja, builds everything and runs the tests.

Manual equivalent from the `Source` folder (inside an x64 Native Tools prompt):

```bat
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug ^
      -DCMAKE_PREFIX_PATH=C:/Qt/6.8.3/msvc2022_64 -DBRAVOGE_BUILD_TOOLS=ON
cmake --build build
ctest --test-dir build --output-on-failure
```

Run the app with Qt's `bin` folder on `PATH` (or after running `windeployqt` on
the exe):

```bat
build\src\bravoge\BravoGE.exe
build\src\bravoge\BravoGE.exe path\to\a\project-folder
```

To preview with a specific Bravo build (for example the one in
`Bravo\Source\build\src\bravo_app\bravo.exe`), set `BRAVO_RUNTIME` before
starting BravoGE.

## Release packages (Windows installer and portable build)

```bat
Source\tools\package_windows.bat
```

It builds in Release mode into `build-release/`, copies `BravoGE.exe`,
`EasyCode.exe` (bundled Easy-Code 0.1.1) and `assets/`
into `dist/BravoGE/`, runs `windeployqt` so the folder needs no Qt install, and
zips everything into `releases/BravoGE_Windows_0.3.2.zip`. When NSIS is
installed (`%ProgramFiles(x86)%\NSIS\makensis.exe`) the same run also builds the
Windows installer `releases/BravoGE_Setup_0.3.2.exe` from `tools/bravoge.nsi`.
Pass a tag as the first argument to name packages for a different version.
`dist/` and `releases/` are not committed: both files are attached to the
GitHub release at <https://github.com/g33k-dev-yt/bravoge/releases>.

- **Installer (recommended)**: run `BravoGE_Setup_0.3.2.exe`. It installs
  BravoGE with its Qt libraries into `%LOCALAPPDATA%\Programs\BravoGE` (no
  administrator prompt), adds a Start Menu shortcut and an optional desktop
  shortcut, and registers an uninstaller in *Apps & features*. Upgrading
  replaces only the program files; projects, recent-project settings and
  recovery copies are never stored in the program folder and are left alone.
  Uninstalling removes the program folder, shortcuts and installer registry
  entries, but keeps your project folders and settings. The installer never
  runs `BravoGE.exe` from a half-copied folder, so the *Qt6Widgets.dll was not
  found* error cannot happen with it.
- **Portable build**: unzip the **whole** folder, keep every file together and
  run `BravoGE.exe` from inside it. Running `BravoGE.exe` directly from the ZIP
  window, or copying only the exe somewhere else, fails with *Qt6Widgets.dll
  was not found* because the Qt libraries sit next to the exe.
- If Windows complains about a missing MSVC runtime, run the bundled
  `vc_redist.x64.exe` once. Neither package bundles `bravo.exe` - neither for
  BravoGE nor for the bundled `EasyCode.exe`: install Bravo (0.1.0 or newer for
  development mode) or set `BRAVO_RUNTIME`.

## Tests

`ctest --test-dir build --output-on-failure` runs thirteen suites against the
same code the app links:

| Suite | What it checks |
| --- | --- |
| `test_project` | palette validation and JSON round-trip, name rules and slugging, project creation with no overwrite, manifest validation (bootstrapping, future versions, path escapes), saving, recent-projects pruning and limits |
| `test_lint` | the starter script is clean, brackets, strings, non-ASCII, unknown calls with suggestions, user functions, comments, and that the keyword / built-in lists match the Bravo lexer and API |
| `test_theme` | the palette constants and that the stylesheet covers each of them |
| `test_preview` | runtime discovery order (overrides, beside the app, install folders, `PATH`), that a bad override does not fall back, and the parser for Bravo's stderr messages (syntax errors, runtime errors with function names, dashes and paths with hyphens) |
| `test_highlighter` | EasyScript colouring: keywords, literals, built-ins, function names, strings, comments, unterminated strings, user function calls staying plain |
| `test_assets` | CRC-32 and byte formatting, asset name rules, indexed PNG encode/decode (palette size, rows, CRC, bad signature / colour type / bit depth), the starter sheet, sprite JSON and map JSON round-trips, map file listing/deleting, WAV inspection (PCM 8/16-bit, stereo, RF64, truncated, wrong format) and sound import/removal rules |
| `test_export` | validation rules for palette, script, sprites, maps and sounds, safe ZIP paths and hostile archives (traversal, duplicates, oversized, bad CRC, truncated), deterministic output, and that refused exports write nothing; an opt-in test runs the real `bravo.exe --check` / `--shot` on exported packages when `BRAVO_RUNTIME` is set |
| `test_recovery` | the recovery copy path, write/read round-trip including sprites and maps, what differs from the project, stale and broken copies, removal, and that writing a copy never changes the project files |
| `test_scene` | the scene core: objects, unique names, valid ids, presets, custom scripts (folder names, preset/duplicate refusal), attach / detach rules, deletion detaching from all objects, moving, drawing order, `generateMainScript` (stable output, every object declared, per-instance rewrites keep x/y and locals apart), `objects.json` round-trip and rejection of broken files, template sanity, and an opt-in test that runs the real Bravo on a generated script |
| `test_scene_ui` | the real workspace offscreen in scene mode: plain project starts on Code with an editable script; Add Object and a first custom script switch to Scene mode and keep the old script as `main_backup`; the Inspector and Scene view edit the same object; presets / custom scripts / saving and reopening; broken `objects.json` falls back to plain mode; console commands; autosave, recovery and saving of scene + scripts |
| `test_extras` | the 0.3.0 extras: rooms / UI / 3D JSON round-trips and rejection of broken files, duplicate names and limits, saving the three files next to the manifest, code generation (`room_current`, `room_bgs`, `text(`, `outline(`, `line(`, `w3d_`), that the generated scripts pass the live lint and validate as a project, and an opt-in test that runs the real Bravo on a project with rooms, UI and a spinning mesh |
| `test_features` | the 0.3.0 sidequests' core: `AppSettings` round-trip and bad-scale refusal, the contrast report passing for both palettes and the colour-blind palette switching theme colours, crash marker lifecycle and report files, the file fingerprint detecting changed/added/removed project files, the `--version`, `--help` and `--validate` CLI paths, the three template scripts being distinct and valid, and creating projects from a chosen template (including refusal of an unknown template) |
| `test_ui` | the real `MainWindow` offscreen: start-screen wording, every tool live (including Rooms, UI and 3D - no "Planned" entries), the editor's indentation / braces / Tab / Ctrl+/ / cursor label, Run (F5) saving first and showing Bravo's errors in Problems and Log, stdout capture, Stop (Shift+F5), a missing runtime, closing the window stopping the preview, failed open keeping the project and the close guard; Export through the button and `Ctrl+E` (saves first, writes the package, is deterministic, refuses a broken script without overwriting and marks the package out of date after an edit); the sprite editor (pencil / eraser / fill / picker, selection boundaries, undo/redo, adding a sprite reaching the map tile picker, saving and reloading); palette swatches and colour editing; the map editor (creating, painting, refusing unknown tiles, undo/redo including resize, zoom, saving, broken map file, deleting); audio import and removal; tool switching; autosave, the recovery prompt, saving and discarding; Find/Replace via `Ctrl+F`/`Ctrl+H` and direct search (wrap, case, tool switch), the Shortcuts and Contrast Report dialogs, the Settings dialog persisting runtime path / 150% scale / colour-blind palette and showing the restart note, the colour-blind action, New Game choosing the `dodge` template and refusing bad input, Save Log writing every line, external changes reloading or warning once, the crash report dialog, keyboard copy/activate in Problems and Log, the Rooms/UI/3D editors adding elements and saving with the generated script, the large-script live-check pause, and every tool button being focusable with an accessible name. Run and Stop are driven through `tests/fake_bravo.cpp`, a tiny stand-in runtime; one test runs against the installed Bravo when there is one and skips otherwise. With `BRAVO_RUNTIME` set, another test edits a project only through the window, exports it with `Ctrl+E`, and checks that standalone Bravo accepts and renders the package; `test_extras` also runs the real Bravo on a rooms/UI/3D project |

The suites run headless (`QT_QPA_PLATFORM=offscreen`); on Windows they read
system fonts from `C:/Windows/Fonts`. To run the opt-in end-to-end checks
against a real Bravo 0.1.0+ runtime:

```bat
set BRAVO_RUNTIME=C:\path\to\bravo.exe
build\tests\test_export.exe realBravoAcceptsExportedPackages
build\tests\test_ui.exe realRuntimeAcceptsUiEditedExport
```

### Screenshots without a display

`tools/screenshot.cpp` drives the real widgets offscreen and writes PNGs - the
images in `docs/screenshots/` come from it:

```bat
set QT_QPA_PLATFORM=offscreen
set QT_QPA_FONTDIR=C:/Windows/Fonts
set PATH=C:\Qt\6.8.3\msvc2022_64\bin;%PATH%
set QT_LOGGING_RULES=*.debug=false
build\tools\bravoge_screenshot.exe docs\screenshots
```

It uses a temporary `QSettings` ini file and temporary projects, so your real
recent-projects list is left alone. Set `BRAVOGE_SHOT_PROJECTS` to a folder to
place the demo projects somewhere else (a short neutral path keeps personal
paths out of the screenshots); the 0.3.0 set adds `rooms.png`, `ui.png` and
`three_d.png` next to the earlier images.

## Project layout

```
CMakeLists.txt            root build, options BRAVOGE_BUILD_TESTS / BRAVOGE_BUILD_TOOLS
src/bravoge/
  main.cpp                QApplication, theme, icon, optional project path argument
  bravoge.rc              Windows icon + version resource (ASCII only)
  project/
    project.cpp           Palette, Project (manifest), ProjectStore (create/open/save)
    template_writer.cpp   starter src/main.es, starter sprites and project README
    recent_projects.cpp   QSettings recent list with pruning
    easyscript_lint.cpp   live non-parser checks, shared keyword/built-in lists
    preview.cpp           Bravo runtime discovery and stderr message parser
    assets.cpp            CRC-32, asset names, indexed PNG, sprite/map documents, WAV check, sound files
    package.cpp           project validation, .brv manifest, ZIP writer/reader, exportBrv
    recovery.cpp          .bravoge/recovery.json read/write and project comparison
    scene.cpp             objects, presets, custom scripts, objects.json, generateMainScript
    extras.cpp            rooms.json, ui.json, world3d.json documents, validation, EasyScript codegen
    app_settings.cpp      QSettings wrapper (runtime path, 100/125/150% scale, colour-blind palette)
    crash_log.cpp         session marker, crash report file, terminate/signal handlers
    file_watch.cpp        project file fingerprint and change diff (external edits)
    cli.cpp               --version / --help / --validate command line
  ui/
    theme.cpp             palette colours, fonts, stylesheet, assets lookup
    main_window.cpp       start screen <-> workspace, guards, Save, Run/Stop, Export, recovery prompt
    start_screen.cpp      New Game, Open Project, Recent Projects
    workspace.cpp         top bar, tool rail, CodeEditor, tool pages, preview process, lint, autosave, export status
    sprite_editor.cpp     palette swatches and pixel canvas for assets/sprites.*
    map_editor.cpp        tile picker, map canvas, whole-map preview
    audio_panel.cpp       WAV import, sound list and removal
    easyscript_highlighter.cpp  EasyScript syntax colouring
    log_panel.cpp         Problems / Log tabs + console prompt
    scene_view.cpp        4x scene stage, selection, drag-move, script drop
    project_panel.cpp     PROJECT / ASSETS dock: objects, script shelf, asset shortcuts
    inspector_panel.cpp   object name / sprite / position / scripts editor
    extras_editors.cpp    RoomsEditor, UiEditor, ThreeDEditor with 160x120 projection canvases
    pixel_icons.cpp       pixel-art icon set drawn in code
    script_drag.h         MIME type for dragging scripts onto objects
    about_dialog.cpp      About
include/bravoge/...       public headers
assets/branding/          logo.png, logo.ico, bravoge_wordmark.png
tests/                    CTest suites (test_project, test_lint, test_theme, test_preview,
                          test_highlighter, test_assets, test_export, test_recovery, test_scene,
                          test_extras, test_features, test_ui, test_scene_ui) and fake_bravo.cpp
tools/                    build_msvc.bat, package_windows.bat, make_branding.py, screenshot.cpp
docs/screenshots/         start, workspace, scene, code, sprites, maps, audio, rooms, ui,
                          three_d, about
```

## Project format (v1)

`bravo.project.json` is written and read by the app; you never need to edit it
by hand.

```json
{
  "format": "bravoge-project",
  "format_version": 1,
  "name": "My Game",
  "slug": "my-game",
  "created": "2026-01-01T12:00:00",
  "engine": { "target": "bravo", "easy_script": 1, "screen": { "width": 160, "height": 120 } },
  "entry": "src/main.es",
  "assets": { "palette": "assets/palette.json", "sprites_dir": "assets/sprites" },
  "export": { "dir": "exports", "package": "my-game.brv" }
}
```

The loader rejects an unknown `format`, a `format_version` newer than it
understands, missing `entry` / `assets.palette` files, and any path that leaves
the project folder.

`assets/palette.json` holds `{ "colors": ["#171A21", ...] }`; a project starts
with 16 colours and may grow to 256.

The Bravo runtime (0.1.0 and newer) reads the same manifest in development
mode, so the preview uses the project's palette, `assets/sprites.png` +
`assets/sprites.json`, `assets/maps/*.json` and `assets/audio/*.wav` without
exporting a `.brv` first.

## Branding

- Product line: **BravoGE - A Moron Bytes Game Studio Product**
- Studio: **Moron Bytes Game Studio**
- Colours: background `#171A21`, panel `#222631`, raised `#2B3040`, text
  `#F1EBDD`, muted `#A7ADBA`, warm `#F2B66D`, lime `#B7F34C`, pink `#FF5C8D`,
  success `#83C995`, error `#E57A72`.
- Regenerate the icon and wordmark from the repo root:
  `python Source\tools\make_branding.py` (if the repo root is `Source`, run
  `python tools\make_branding.py`).

See [docs/screenshots/about.png](docs/screenshots/about.png) for the About
dialog.

## Roadmap

| Stage | Scope | State |
| --- | --- | --- |
| 1 | App skeleton, project manager, saving guards, EasyScript editing with live checks | **done - beta 1.0.0** |
| 2 | EasyScript editor: syntax colouring, smart indentation, Ctrl+/ comments, cursor position | **done - 0.1.0** |
| 3 | Preview in the real Bravo runtime (Run / Stop), log capture, clickable runtime errors, out-of-date state | **done - 0.1.0** |
| 4 | Validation and `.brv` export (`Ctrl+E`), checked against standalone Bravo | **done - 0.2.0** |
| 5 | 16-colour palette view, pixel canvas, sprite list, saving `assets/sprites.png` + `assets/sprites.json` | **done - 0.2.0** |
| 6 | 8x8 tile map editor with whole-map preview, WAV import, autosave and recovery | **done - 0.2.0** |
| 7 | Unity + PICO-8 workspace, 4x Scene view, objects, script shelf, Inspector, console, generated `src/main.es` | **done - 0.2.1 beta** |
| 8 | Real Rooms, UI and 3D editors (`rooms.json`, `ui.json`, `world3d.json`) compiled into `src/main.es` | **done - 0.3.0 beta** |
| - | Sidequests G1-G14: Find/Replace, Shortcuts (F1), Settings, contrast report, colour-blind palette, Save Log, New Game templates, keyboard-only, window state, external changes, large-file guard, crash report, preview stop, Problems keyboard use, `--validate` CLI | **done - 0.3.0 beta** |
| - | Bundle Easy-Code 0.1.0 (`EasyCode.exe`, `third_party/easycode/`, sync script, installer/uninstaller and README updates) | **done - 0.3.1 beta** |
| - | Bundle Easy-Code 0.1.1; align unknown-function lint wording/hint and preview error parsing with Bravo 0.1.2 (E3 drift tests) | **done - 0.3.2 beta** |

---

BravoGE - A Moron Bytes Game Studio Product - Moron Bytes Game Studio
