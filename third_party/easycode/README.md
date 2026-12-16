# Easy-Code

Easy-Code is a standalone EasyScript editor for Windows, part of the Bravo ecosystem
and a **Moron Bytes Game Studio** product. It edits `.es` EasyScript files, highlights
the language, formats documents and checks scripts with the **real Bravo runtime**
(`bravo.exe`) instead of shipping a second interpreter.

Current release: **0.1.1 Beta**.

![Easy-Code editing an EasyScript file](docs/screenshots/editor.png)

## What it does

- **Code editor** - monospace editing with a line-number gutter, current-line highlight,
  bracket-aware indentation (4 spaces), Tab / Shift+Tab block indent and Enter that keeps
  indentation and adds a level after `{`.
- **EasyScript syntax highlighting** - keywords, literals, strings, comments and the
  runtime's built-in functions, coloured from the shared Bravo palette (pink keywords,
  warm literals, lime built-ins, green strings, muted comments, red unterminated strings).
- **Live lint** - the same conservative rules BravoGE uses: unclosed strings, brackets or
  braces, non-ASCII characters, and calls to names that are neither a built-in nor declared
  in the file (with a "Did you mean ...?" hint). Problems are underlined in the editor and
  listed in the **Problems** panel; clicking a row jumps to the line and column.
- **Format Document (Ctrl+Shift+F)** - deterministic and idempotent: indentation, spacing,
  operators, commas, semicolons and blank lines are normalised; strings and comments are
  never changed. The rules match `bravo --format` (Bravo 0.1.2), including `;` attached
  to the previous statement and followed by one space.
- **Check (F7) and Run (F5)** - start `bravo --check` and `bravo --dev` on the current
  script. The **Output** panel shows the command, its real output and the exit code.
- **Reference panel** - keywords, built-in functions, button names and a tiny starter
  snippet, read from the same shared tables the highlighter and linter use.
- **Tabs, Find / Replace (Ctrl+F, Ctrl+H), Open Recent, drag and drop, unsaved-change
  prompts, atomic saves** (QSaveFile).
- **Windowless CLI** - `EasyCode --version`, `--help`, `--lint <file.es>`.

## Where the real runtime is found

Easy-Code is not an interpreter. **Check** runs `bravo --check <script>` and **Run** starts
`bravo --dev <script>` with the real Bravo runtime. The runtime is looked up in this order:

1. `BRAVO_RUNTIME`, then `BRAVO_EXE` - when one is set it is authoritative; if that path
   does not exist the search stops there rather than silently using another runtime.
2. The path saved in **Settings**.
3. Next to `EasyCode.exe`: `bravo.exe`, `Bravo.exe`, `runtime/bravo.exe`, `runtime/Bravo.exe`.
4. `%ProgramFiles%\Bravo\bravo.exe` (also ProgramW6432 / ProgramFiles(x86)) and
   `%LOCALAPPDATA%\Programs\Bravo\bravo.exe`.
5. `bravo.exe` on `PATH`.

When no runtime is found, Check and Run say so, list every place that was tried, and the
status bar shows `Runtime: bravo.exe not found`. Check runs inside a temporary folder so
Bravo's `bravo_saves` scratch folder does not appear in your project folders.

## Build (Windows, MSVC + Qt 6)

Requirements: Visual Studio 2022/18 C++ tools, CMake 3.21+, Ninja, Qt 6.5+ (built with
`C:\Qt\6.8.3\msvc2022_64`), Python 3 and NSIS for packaging.

```bat
cd Source
tools\build_msvc.bat
```

or plainly:

```bat
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug -DCMAKE_PREFIX_PATH=C:\Qt\6.8.3\msvc2022_64 -DEASYCODE_BUILD_TOOLS=ON
cmake --build build
ctest --test-dir build --output-on-failure
```

The executable is `build\src\easycode\EasyCode.exe`. The folder is project-scoped: this
repository's `Source` folder is the CMake root, exactly like Bravo and BravoGE.

## Tests

`ctest` runs five targets that link the same libraries as the app:

| Test | Covers |
| --- | --- |
| `test_lint` | keyword / built-in / button tables, agreement with the Bravo runtime sources (drift guard), lint cases and suggestions |
| `test_format` | formatter rules, unchanged already-formatted code, idempotence on messy scripts |
| `test_cli` | `--version`, `--help`, `--lint` output and exit codes (0 clean, 1 issues, 2 bad arguments / unreadable file) |
| `test_runtime` | runtime discovery order and the authoritative override |
| `test_ui` | the real `MainWindow` offscreen: tabs, dirty state, save, live lint, problem navigation, Format, Find/Replace, Settings, Check and Run with a fake runtime, shortcuts, tab closing |

Two optional checks run only when the matching environment variables are set:

- `BRAVO_SOURCE_DIR` - path to the Bravo `Source` folder for `test_lint`'s drift guard
  (defaults to the sibling `..\..\..\..\Bravo\Source` checkout when present).
- `BRAVO_REAL_RUNTIME` - a real `bravo.exe`; `test_ui` then runs Check on Easy-Code's
  own starter text end to end.

Tests that would normally open a game window use the small `fake_bravo.exe` stand-in in
`tests/`; the shipped app always calls the real runtime.

## Command line

```
EasyCode [file.es]          open the editor (optionally with a script)
EasyCode --lint <file.es>   check a script without opening a window
EasyCode --version          print the version and exit
EasyCode --help             print usage and exit
```

`--lint` exit codes: `0` no issues, `1` issues found, `2` bad arguments or an unreadable
file. Diagnostics are printed as `<file>:<line>:<column>: <error|warning>: <message>`.

## Packaging

```bat
cd Source
tools\package_windows.bat 0.1.1
```

This configures and builds Release, runs `windeployqt`, writes the portable folder
`dist\EasyCode\`, zips it to `releases\EasyCode_Windows_0.1.1.zip` and, when NSIS is
installed, builds `releases\EasyCode_Setup_0.1.1.exe`. The installer installs per user
into `%LOCALAPPDATA%\Programs\EasyCode` (no administrator prompt), adds Start Menu
shortcuts and an optional desktop shortcut, and uninstalls without touching your scripts
or settings. `dxcompiler.dll` / `dxil.dll` are removed from the portable folder because
Easy-Code never compiles shaders.

## Screenshots

The images in `docs/screenshots/` are rendered by `tools/screenshot.cpp`
(`build\tools\easycode_screenshot.exe docs\screenshots`, built with
`-DEASYCODE_BUILD_TOOLS=ON`) from the real window offscreen: `editor.png`, `problems.png`
and `find.png`.

## Layout

```
Source/
  CMakeLists.txt              top-level build (also usable via add_subdirectory)
  src/easycode/
    core/                     lint, formatter, runtime discovery, windowless CLI
    ui/                       theme, highlighter, CodeEditor, MainWindow
    main.cpp                  CLI dispatch + windowed app
  tests/                      Qt Test targets + fake_bravo stand-in
  tools/                      build/package scripts, NSIS installer, screenshot tool
  docs/                       reference and screenshots
  assets/easycode/            icon, logo and wordmark (shared with BravoGE)
```

See [docs/reference.md](docs/reference.md) for the language reference Easy-Code checks
against, the lint rules, formatter rules and settings keys.

## Honest status

- Built and tested on Windows (MSVC, Qt 6.8.3); the test suite passes 5/5. No macOS or
  Linux build exists yet and none is claimed.
- The 0.1.1 installer was tested silently: install into a temporary folder, the installed
  `EasyCode.exe --version` prints `Easy-Code 0.1.1`, and the uninstaller removes the files, the Start
  Menu folder and the registry keys. The interactive wizard pages, an in-place upgrade and
  the optional desktop shortcut were not clicked through by hand.

## What changed in 0.1.1 Beta

- **Lint agrees with Bravo runtime 0.1.2**: the drift guard now reads the built-in table
  from `easyScriptBuiltins()` (`kBuiltins`), where Bravo 0.1.2 moved the name list, so a
  later runtime change still fails the test instead of silently matching nothing. The
  linter's suggestion helper distinguishes "no diagnostic" from "diagnostic without a
  hint"; unknown names with no close match stay a plain warning without a trailing dot.
- **Formatter matches `bravo --format`**: semicolons stick to the previous statement and
  are followed by one space (`df = rdf[k]; dr = rdr[k]`), so formatting a script in
  Easy-Code or with `bravo --format --write` produces the same text. Bravo's four
  `examples/` scripts are checked to be canonical.
- **Bundled in BravoGE 0.3.2-beta**: the same Easy-Code 0.1.1 source and executable ship
  with BravoGE (kept in sync by `tools\sync_easycode.bat`).

## Verification

- Test suite: 5/5 CTest targets pass (`test_lint`, `test_format`, `test_cli`,
  `test_runtime`, `test_ui`) with `BRAVO_SOURCE_DIR` pointing at Bravo 0.1.2 sources.
- Installer smoke test: silent install into a temporary folder, the installed
  `EasyCode.exe --version` prints `Easy-Code 0.1.1`, and the silent uninstall removes the files, the
  Start Menu folder and the uninstall registry keys.
- The lint is deliberately conservative and does not parse or execute EasyScript; only
  the Bravo runtime decides whether a script runs. Unknown names are warnings because a
  function may be defined through other means the linter does not track.
- Reports are in English, matching the BravoGE workspace. Easy-Code is a separate
  repository, [g33k-dev-yt/easy-code](https://github.com/g33k-dev-yt/easy-code), and a
  copy is bundled with BravoGE.
