# BravoGE

![BravoGE wordmark](assets/branding/bravoge_wordmark.png)

**BravoGE - A Moron Bytes Game Studio Product**

A desktop project manager and editor for games made for the **Bravo** virtual
console: C++17, CMake and Qt 6 Widgets, built for Windows first.

This is **version 0.1.0** (Stages 1-3 of the roadmap). It creates, opens and
saves BravoGE projects, edits `src/main.es` in an EasyScript editor with syntax
colouring, smart indentation and live checks, and runs the game (F5) in the
**real Bravo runtime** - the same `bravo.exe` that plays `.brv` packages.
BravoGE is not an interpreter and does not ship its own EasyScript VM.
Sprites, maps, audio, autosave and `.brv` export are visible in the interface
but disabled and labelled as planned; nothing pretends to work yet.

![BravoGE start screen](docs/screenshots/start.png)

## What works in 0.1.0

- **Start screen** - New Game, Open Project and Recent Projects (stored with
  `QSettings`, invalid entries disappear automatically, no crash on a missing
  folder). The headline reads *"Run your game anytime."* and a visible note
  explains how preview works (F5, `BRAVO_RUNTIME`) and what is still planned.
- **New Game** - asks for a game name and a parent folder, then creates only
  inside the chosen folder:

  ```
  <Game>/
    bravo.project.json      project manifest (format "bravoge-project", v1)
    README.md               short description of the project folder
    src/main.es             starter EasyScript program
    assets/palette.json     16 default colours (1..256 allowed)
    assets/sprites/
    exports/
  ```

  If any of those files already exist, nothing is overwritten: the dialog names
  the files that are in the way.
- **Open Project** - validates the manifest (format id, format version, entry
  path, palette, paths that try to escape the project folder). On any error the
  currently open project stays open and the error explains what is wrong.
- **Save** - writes `src/main.es` first, then the manifest and the palette, with
  `QSaveFile` so a crash never leaves a half-written file. Unsaved changes show
  as `*` in the window title; closing or switching projects asks
  **Save / Discard / Cancel**. Cancel aborts the close/switch, and a failed save
  keeps the window open.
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
  (disabled, *planned* note next to it); left tool rail with Code active and
  Sprites, Map, Audio, Rooms, UI and 3D disabled with `Planned` tooltips;
  centre code editor; bottom **Errors & Log** panel with clickable problems and
  a session log.
- **Branding** - window title, About dialog, `.rc` metadata and the start screen
  all carry *BravoGE - A Moron Bytes Game Studio Product* by *Moron Bytes Game
  Studio*. The icon (pixel "B" with the Bravo lime spine and a pink editor
  caret) and the wordmark are generated by `tools/make_branding.py`.

![BravoGE workspace](docs/screenshots/workspace.png)

## What is planned (not in this version)

- **Export (Stage 4)** - validation and `.brv` packaging. Export is disabled
  and labelled *planned*.
- **Sprites and palette editor (Stage 5)** - 256-slot palette view, pixel canvas
  with pencil, eraser, fill, picker, undo/redo, saving `assets/sprites.png` and
  `assets/sprites.json`.
- **Map editor, WAV import, autosave (Stage 6)** - 8x8 tile maps, sound slots,
  autosave and recovery.
- **Rooms, UI, 3D** - later; the first version is a 2D console.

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

## Release package (portable Windows build)

```bat
Source\tools\package_windows.bat
```

It builds in Release mode into `build-release/`, copies the exe and `assets/`
into `dist/BravoGE/`, runs `windeployqt` so the folder needs no Qt install, and
zips everything into `releases/BravoGE_Windows_0.1.0.zip`. Pass a tag as
the first argument to name a different zip. `dist/` and `releases/` are not
committed: the zip is attached to the GitHub release at
<https://github.com/g33k-dev-yt/bravoge/releases>.

Unzip, keep the folder together and run `BravoGE.exe`. If Windows complains
about a missing MSVC runtime, run the `vc_redist.x64.exe` included in the
folder once. The portable folder does not bundle `bravo.exe`: install Bravo
(0.1.0 or newer for development mode) or set `BRAVO_RUNTIME`.

## Tests

`ctest --test-dir build --output-on-failure` runs six suites against the same
code the app links:

| Suite | What it checks |
| --- | --- |
| `test_project` | palette validation and JSON round-trip, name rules and slugging, project creation with no overwrite, manifest validation (bootstrapping, future versions, path escapes), saving, recent-projects pruning and limits |
| `test_lint` | the starter script is clean, brackets, strings, non-ASCII, unknown calls with suggestions, user functions, comments, and that the keyword / built-in lists match the Bravo lexer and API |
| `test_theme` | the palette constants and that the stylesheet covers each of them |
| `test_preview` | runtime discovery order (overrides, beside the app, install folders, `PATH`), that a bad override does not fall back, and the parser for Bravo's stderr messages (syntax errors, runtime errors with function names, dashes and paths with hyphens) |
| `test_highlighter` | EasyScript colouring: keywords, literals, built-ins, function names, strings, comments, unterminated strings, user function calls staying plain |
| `test_ui` | the real `MainWindow` offscreen: start-screen wording, planned tools and Export, the editor's indentation / braces / Tab / Ctrl+/ / cursor label, Run (F5) saving first and showing Bravo's errors in Problems and Log, stdout capture, Stop (Shift+F5), a missing runtime, closing the window stopping the preview, failed open keeping the project, and the close guard. Run and Stop are driven through `tests/fake_bravo.cpp`, a tiny stand-in runtime; one extra test runs against the installed Bravo when there is one and skips otherwise |

The suites run headless (`QT_QPA_PLATFORM=offscreen`); on Windows they read
system fonts from `C:/Windows/Fonts`.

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
recent-projects list is left alone.

## Project layout

```
CMakeLists.txt            root build, options BRAVOGE_BUILD_TESTS / BRAVOGE_BUILD_TOOLS
src/bravoge/
  main.cpp                QApplication, theme, icon, optional project path argument
  bravoge.rc              Windows icon + version resource (ASCII only)
  project/
    project.cpp           Palette, Project (manifest), ProjectStore (create/open/save)
    template_writer.cpp   starter src/main.es and project README
    recent_projects.cpp   QSettings recent list with pruning
    easyscript_lint.cpp   live non-parser checks, shared keyword/built-in lists
    preview.cpp           Bravo runtime discovery and stderr message parser
  ui/
    theme.cpp             palette colours, fonts, stylesheet, assets lookup
    main_window.cpp       start screen <-> workspace, guards, commands, Run/Stop
    start_screen.cpp      New Game, Open Project, Recent Projects
    workspace.cpp         top bar, tool rail, CodeEditor, preview process, lint wiring
    easyscript_highlighter.cpp  EasyScript syntax colouring
    log_panel.cpp         Errors & Log tabs
    about_dialog.cpp      About
include/bravoge/...       public headers
assets/branding/          logo.png, logo.ico, bravoge_wordmark.png
tests/                    CTest suites and fake_bravo.cpp
tools/                    build_msvc.bat, package_windows.bat, make_branding.py, screenshot.cpp
docs/screenshots/         images used in this README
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
| 4 | Validation and `.brv` export | next |
| 5 | Sprite and palette editor | planned |
| 6 | Map editor, WAV import, autosave and recovery | planned |

---

BravoGE - A Moron Bytes Game Studio Product - Moron Bytes Game Studio
