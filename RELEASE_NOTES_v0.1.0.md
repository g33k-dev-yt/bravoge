# BravoGE - 0.1.0 (Stages 2-3): the EasyScript editor and live preview

**BravoGE - A Moron Bytes Game Studio Product**

Version 0.1.0 builds on the first release (beta 1.0.0, Stage 1) and adds the
two stages that make BravoGE usable for writing and running a game: a real
EasyScript editor and a preview that runs the game in the **same Bravo runtime
that plays `.brv` packages**. Windows, C++17, CMake and Qt 6 Widgets.

![BravoGE workspace](docs/screenshots/workspace.png)

## Download

| Platform | File | Notes |
| --- | --- | --- |
| Windows x64 | `BravoGE_Windows_0.1.0.zip` | Portable folder - unzip, keep it together, run `BravoGE.exe`. Qt is bundled; no Qt install needed. |

The zip includes `vc_redist.x64.exe` for machines that do not have the MSVC
runtime yet; run it once if Windows asks for it. It does **not** bundle
`bravo.exe`: install Bravo 0.1.0 or newer (or set `BRAVO_RUNTIME` to the full
path of a `bravo.exe`).

## What is new in 0.1.0

### Stage 2 - EasyScript editor

- **Syntax colouring** driven by the Bravo lexer's own keyword and built-in
  lists (the tests compare them against Bravo's source): keywords pink
  demi-bold, literals and numbers warm, built-in functions and the name after
  `function` lime, strings green, comments muted italic. An unterminated string
  is marked red with a wavy underline; user-defined function calls stay plain
  so the editor never claims a name is built in when Bravo would disagree.
- **Smart indentation**: Enter keeps the indentation and adds 4 spaces after
  `{`; if the text after the caret begins with `}`, Enter moves that brace to
  its own line first. Tab inserts 4 spaces. Typing `}` on an indentation-only
  line outdents it one level.
- **Ctrl+/** toggles `# ` comments on the selected lines, keeping indentation.
- **Cursor position** (`Ln X, Col Y`) in the editor bar.
- Shortcuts: `Ctrl+N`, `Ctrl+O`, `Ctrl+S`, `Ctrl+Z` / `Ctrl+Y`, `Ctrl+/`,
  `F5`, `Shift+F5`.

### Stage 3 - Preview in the real Bravo runtime

- **Run** (`F5`) saves unsaved edits first, then starts `bravo.exe` on
  `src/main.es` with the project folder as the working directory. **Stop**
  (`Shift+F5`) asks the runtime to close and kills it after a second if it does
  not. Both are also in the new **Run** menu.
- **Runtime discovery**: `BRAVO_RUNTIME` or `BRAVO_EXE` (an explicit override
  is authoritative - a bad path is reported, never silently replaced), then
  `bravo.exe` / `Bravo.exe` next to `BravoGE.exe` or in `runtime/`, then the
  standard install folders (`%ProgramFiles%\Bravo`, `%LOCALAPPDATA%\Programs\
  Bravo`), then `bravo.exe` on `PATH`. If nothing is found, the Log lists every
  path that was tried.
- **Log and error capture**: Bravo's stdout goes to the **Log** tab. Its error
  lines (`Bravo: <file>:<line>:<col> - <message>` and
  `Bravo: blad wykonania w <fn>(): <file>:<line>:<col> - <message>`) become
  clickable rows in **Problems** next to the live checks, with line and column;
  clicking one jumps there.
- **Clear states**: the top bar shows *Preview: not started (F5)*,
  *starting...*, *running*, *stopping...*, *stopped*, *stopped with errors*,
  *unavailable - see Log*, and *Preview out of date - run again (F5)* after
  editing the script following a preview. Runtime findings are dropped on the
  next edit because they describe the old text. Closing the project, switching
  projects or closing BravoGE stops a running preview.
- **Development mode**: Bravo 0.1.0 and newer recognise that the script is
  inside a BravoGE project folder and use the project's palette, sprites, maps
  and sounds plus an isolated `dev.<slug>` save slot - no `.brv` export needed
  to see the game as the project describes it.

## Still planned (not in this version)

- Stage 4 - validation and `.brv` export (Export is disabled and labelled
  *planned*).
- Stage 5 - sprite and palette editor.
- Stage 6 - map editor, WAV import, autosave and recovery.
- Rooms, UI and 3D - later; the first version is a 2D console.

BravoGE is **not** a runtime and does not ship its own EasyScript interpreter.
The R36S handheld is supported by the Bravo runtime only, never by BravoGE.

## Checks run for this release

- Debug build with MSVC 14.52 + Qt 6.8.3 (Ninja); CTest **6/6 suites
  passed**: `test_project` 27, `test_lint` 11, `test_theme` 6, `test_preview`
  14, `test_highlighter` 9, `test_ui` 21 (0 failed). `test_ui` drives Run and
  Stop through `tests/fake_bravo.cpp` and includes one test against the
  installed Bravo runtime (`C:\Program Files\Bravo\bravo.exe`), which passed.
- Screenshots in `docs/screenshots/` rendered offscreen from the real widgets
  by `tools/screenshot.cpp`.
- The packaged portable exe launches from `dist/BravoGE/` with Qt removed from
  `PATH`; exe version metadata reports `0.1.0`.

## Links

- Source: <https://github.com/g33k-dev-yt/bravoge>
- Bravo console: <https://bravo-emu.vercel.app>

---

BravoGE - A Moron Bytes Game Studio Product - Moron Bytes Game Studio
