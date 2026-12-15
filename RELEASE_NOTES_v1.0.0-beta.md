# BravoGE — beta 1.0.0 (Stage 1)

**BravoGE — A Moron Bytes Game Studio Product**

The first release of BravoGE: a desktop project manager and editor for games
made for the Bravo virtual console. Windows, C++17, CMake and Qt 6 Widgets.

![BravoGE workspace](docs/screenshots/workspace.png)

## Download

| Platform | File | Notes |
| --- | --- | --- |
| Windows x64 | `BravoGE_Windows_beta_1.0.0.zip` | Portable folder — unzip, keep it together, run `BravoGE.exe`. Qt is bundled; no Qt install needed. |

The zip includes `vc_redist.x64.exe` for machines that do not have the MSVC
runtime yet; run it once if Windows asks for it.

## What is in this release

- **Start screen** with New Game, Open Project and Recent Projects. The
  headline reads *“Run your game anytime.”* and a visible note says that
  preview is planned.
- **New Game** asks for a name and a folder and creates only inside that
  folder: `bravo.project.json`, `src/main.es`, `assets/palette.json` (16
  default colours, 1..256 allowed), `assets/sprites/`, `exports/` and a short
  project `README.md`. Existing files are never overwritten — the dialog names
  the files that are in the way.
- **Open Project** validates the manifest (`format`, `format_version`, entry
  path, palette, paths that would leave the project folder). A broken project
  shows an error and keeps the current one open.
- **Save** writes the script, manifest and palette atomically (`QSaveFile`).
  Unsaved edits show as `*` in the title; closing or switching projects asks
  **Save / Discard / Cancel**. Cancel aborts, a failed save keeps the window
  open.
- **Workspace** with a top bar (Save, Run, Stop, Export), a left tool rail
  (Code active; Sprites, Map, Audio, Rooms, UI and 3D disabled with `Planned`
  tooltips), a code editor with line numbers and a highlighted current line,
  and the bottom **Errors & Log** panel.
- **Live EasyScript checks** while typing: non-ASCII characters, unclosed or
  extra brackets, unclosed strings, and unknown function calls with a “Did you
  mean …?” suggestion built from Bravo's real built-in list. This is a
  conservative helper, not a parser — the Bravo runtime stays the judge.
- **Branding** throughout: window title, About dialog, Windows resource
  metadata and start screen carry *BravoGE — A Moron Bytes Game Studio
  Product* by *Moron Bytes Game Studio*. The icon is a pixel “B” with the
  Bravo lime spine and a pink editor caret.

![BravoGE start screen](docs/screenshots/start.png)

## What is not in this release

BravoGE is **not** a runtime and does not ship its own EasyScript interpreter.
Run, Stop and Export are visible but disabled and labelled *planned*; the
preview will launch the same Bravo runtime that plays exported `.brv`
packages.

- Stage 2 — editor polish: EasyScript syntax highlighting, smarter
  indentation.
- Stage 3 — preview in the real Bravo runtime (Run / Stop).
- Stage 4 — validation and `.brv` export.
- Stage 5 — sprite and palette editor.
- Stage 6 — map editor, WAV import, autosave and recovery.

The R36S handheld is supported by the Bravo runtime only, never by BravoGE.

## Checks run for this release

- Debug build with MSVC 14.52 + Qt 6.8.3 (Ninja); CTest **4/4 suites
  passed**: `test_project` 27, `test_lint` 11, `test_theme` 6, `test_ui` 12
  (0 failed).
- Screenshots in `docs/screenshots/` rendered offscreen from the real widgets
  by `tools/screenshot.cpp`.
- The packaged portable exe launches from `dist/BravoGE/` with Qt removed from
  `PATH`; exe version metadata reports `1.0.0-beta`.

## Links

- Source: <https://github.com/g33k-dev-yt/bravoge>
- Bravo console: <https://bravo-emu.vercel.app>

---

BravoGE — A Moron Bytes Game Studio Product · Moron Bytes Game Studio
