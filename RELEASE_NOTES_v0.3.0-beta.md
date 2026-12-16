# BravoGE 0.3.0 beta - Rooms, UI, 3D and the G1-G14 sidequests

**BravoGE - A Moron Bytes Game Studio Product**

Version 0.3.0 beta turns the three remaining "Planned" tools into real editors
and finishes the G1-G14 sidequests. Every tool on the rail is now live:
nothing is disabled as planned, and the start screen, About dialog and toolbar
say so.

![BravoGE Rooms tool](docs/screenshots/rooms.png)

## Download

| Platform | File | Notes |
| --- | --- | --- |
| Windows x64 | `BravoGE_Setup_0.3.0.exe` | **Recommended.** Installs BravoGE with its bundled Qt libraries into `%LOCALAPPDATA%\Programs\BravoGE` (no admin prompt), adds Start Menu and optional desktop shortcuts and an uninstaller. Projects, settings and recovery copies are kept on upgrade and uninstall. |
| Windows x64 | `BravoGE_Windows_0.3.0.zip` | Portable folder - unzip the **whole** folder, keep it together, run `BravoGE.exe`. Qt is bundled; no Qt install needed. |

BravoGE does not bundle `bravo.exe`: install Bravo (0.1.0 or newer for
development mode) or set `BRAVO_RUNTIME` (or choose the runtime path in
Settings).

## What is new

### Rooms, UI and 3D are real

- **Rooms** (`rooms.json`, format `bravoge-rooms` v1) - rooms with a name, a
  background colour, a tile map from `assets/maps` and a spawn point, plus
  doorway exits to other rooms. The editor canvas paints the room at 3x. The
  generated `src/main.es` keeps `room_current`, declares `room_bgs` and
  `room_maps`, and in `update(dt)` moves the player to the target room's spawn
  point when an exit is touched.
- **UI** (`ui.json`, format `bravoge-ui` v1) - HUD `label`, `panel` and `bar`
  elements on the 160x120 screen. Generated `draw()` calls `text()`, `rect()`
  and `outline()`; bar variables such as `score` are declared automatically
  when no script defines them.
- **3D** (`world3d.json`, format `bravoge-3d` v1) - wireframe `cube`,
  `pyramid` and `octahedron` meshes with position, size, colour, camera
  distance and optional spin. The generated script does the rotation and
  perspective projection itself and draws the edges with `line()`, so the real
  Bravo runtime renders the mesh; the editor canvas shows the same projection.
- Up to 64 rooms (16 exits each), 64 UI elements and 16 meshes. Broken JSON,
  wrong format/version, duplicate room names, invalid variable names and
  over-limit files are refused with a message. Editing any of the three marks
  the project unsaved, switches to scene mode (generating `src/main.es`),
  updates live checks, and is included in Save, autosave/recovery and Export
  validation (an exit to a missing room is an export error; a missing room map
  is a warning).

### Sidequests G1-G14

- **G1 Find and Replace** - `Ctrl+F` opens Find / Replace (Find field, Find
  Next, Match case; wraps around; reports `Found "x".` / `"x" was not found.`
  and selects the match, switching to the Code tool if needed). `Ctrl+H` adds
  the Replace field and Replace All (`Replaced N occurrence(s).` or `Nothing
  to replace.`). A **Keyboard Shortcuts** dialog on `F1` lists every shortcut.
- **G2 Settings** - a Settings dialog sets the Bravo runtime path (overrides
  discovery; wrong paths are reported), the interface scale (100%, 125% or
  150%, saved and applied on the next start; `--scale N` overrides for one
  run) and the colour-blind-safe palette. Changing the scale shows a restart
  note; every save is logged.
- **G3 Validate without a window** - `BravoGE.exe --validate <folder-or-
  manifest>` prints the project, every issue and `OK: ...` or `FAILED: ...`
  (exit 0 ok, 1 errors, 2 bad arguments). `--version` / `-v` and `--help` /
  `-h` / `/?` work from a console too.
- **G4 Save log to file** - the **Save Log...** button in the dock header and
  the menu action write the whole session Log atomically to a text file and
  log where it went.
- **G5 New Game from a template** - the New Game dialog offers **Starter -
  Hero and Gem**, **Dodge - Arcade** (playable: uses `random()`, `draw()` and
  `score`) and **Empty - Plain Screen**; the chosen template script becomes
  `src/main.es`. Unknown template ids are refused with a reason.
- **G6 Keyboard only and 150% scaling** - every tool button is focusable with
  an accessible name, F1 lists all keys (including Tab, arrows, Enter/Space
  and Problems/Log copy keys), dialogs can be driven from the keyboard, and
  150% scaling is available in Settings or with `--scale 150`.
- **G7 Unsaved changes on every exit path** - closing the window, `Ctrl+Q`,
  Open Project, recent projects, New Game and opening a project from the
  command line all ask **Save / Discard / Cancel**; Cancel aborts and a failed
  save keeps the window open.
- **G8 External file changes** - every 2 seconds the project files are
  fingerprinted. A clean project reloads and logs `Files changed on disk
  (changed: src/main.es) - reloaded`; a dirty project warns once and keeps
  your unsaved text.
- **G9 Large file performance** - scripts over 200,000 characters pause the
  live check (`large file (N KB) - live check paused`) and the Problems list
  shows a warning that Run/Export still checks the script with the real
  runtime. Normal scripts resume live checks at once.
- **G10 Crash report dialog** - a session marker is written on start and
  cleared on a clean exit. After a crash or kill, the next start shows
  **BravoGE Closed Unexpectedly** with the crash details and **Save Report...**,
  **Copy Report** and **Close** buttons (shown once).
- **G11 Colour-blind-safe colours and contrast report** - a checkable
  **Colour-Blind-Safe Palette** action switches the five semantic colours
  (warm, lime, pink, success, error) and the stylesheet to a
  colour-blind-safe set and remembers the choice. A **Contrast Report** dialog
  shows the WCAG ratio of every colour against the background and panel for
  both palettes with PASS/FAIL against 4.5:1; both pass.
- **G12 Window state** - window geometry and dock layout are restored at the
  next start.
- **G13 Preview stop reliability** - Stop terminates the runtime and kills it
  after one second if it is stuck, guards against double clicks, and closing
  or switching projects or closing the window stops a running preview.
- **G14 Problems panel keyboard use** - arrow keys move through problems,
  Enter/Space jumps to the problem's line (and back to the Code tool), Ctrl+C
  copies the selected problems (with the "Did you mean" suggestion when there
  is one); in the Log tab Ctrl+A selects all lines and Ctrl+C copies them.

## Existing features

Everything from 0.2.x is still there: the Unity + PICO-8 style workspace, the
4x Scene view and scene/script system with generated `src/main.es`, Code tool
with live checks, preview in the real Bravo runtime, `.brv` export,
sprites/palette editor, tile map editor, WAV import, autosave/recovery and
the console.

## Under the hood

- New core modules: `extras` (rooms/UI/3D documents + EasyScript code
  generation), `app_settings`, `crash_log`, `file_watch`, `cli`.
- New real editors: `extras_editors` (`RoomsEditor`, `UiEditor`,
  `ThreeDEditor`).
- New test suites: `test_extras` and `test_features`; `test_ui` grows the
  0.3.0 feature tests and runs 40 cases against the real window.
- All thirteen CTest suites pass.
