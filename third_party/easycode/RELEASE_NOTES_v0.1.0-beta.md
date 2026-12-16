# Easy-Code 0.1.0 Beta

First release of Easy-Code, a standalone EasyScript editor for Windows and a **Moron
Bytes Game Studio** product. It edits `.es` files and uses the real Bravo runtime for
Check and Run instead of shipping another interpreter.

## What is in this release

- **EasyScript editor** with line numbers, current-line highlight, 4-space indentation,
  Tab / Shift+Tab block indent, bracket-aware Enter and syntax highlighting in the Bravo
  palette.
- **Live lint** shared with BravoGE: unclosed strings and brackets, unexpected closing
  brackets, non-ASCII characters, and unknown function calls with "Did you mean ...?"
  hints. Problems are underlined and listed; clicking one jumps to the line and column.
- **Format Document (Ctrl+Shift+F)** - deterministic formatter that is idempotent and
  never changes text inside strings or comments.
- **Check (F7) and Run (F5)** - run the real Bravo runtime (`bravo --check` and
  `bravo --dev`). The Output tab shows the exact command, Bravo's output and the exit
  code. When no runtime is found the editor lists every location it tried.
- **EasyScript reference panel** with keywords, built-ins, button names and a starter
  snippet.
- **Tabs, Find and Replace (Ctrl+F, Ctrl+H, F3, Shift+F3), Open Recent, drag and drop**,
  unsaved-change prompts, atomic saves and a Settings dialog for the runtime path.
- **Windowless command line**: `--version`, `--help`, `--lint <file.es>` with exit codes
  0 / 1 / 2.
- **Packaging**: portable `EasyCode_Windows_0.1.0.zip` and per-user installer
  `EasyCode_Setup_0.1.0.exe`.

## Verification

- Test suite: 5/5 CTest targets pass (`test_lint`, `test_format`, `test_cli`,
  `test_runtime`, `test_ui`), including the drift guard that compares the keyword,
  built-in and button tables with the Bravo runtime sources.
- End-to-end: Check was run on Easy-Code's starter script with a real `bravo.exe`
  (`--check`, exit 0), both through the window's Check path and from the command line.
- Screenshots in `docs/screenshots/` are rendered offscreen from the real window.
- Installer smoke test: silent install into a temporary folder, the installed
  `EasyCode.exe --version` prints 0.1.0, and the silent uninstall removes the files, the
  Start Menu folder and the uninstall registry keys.

## Known limits

- Windows only so far; no macOS or Linux build.
- The installer's interactive wizard pages, an in-place upgrade over an older install and
  the optional desktop shortcut were not clicked through by hand.
- Lint is conservative and not a parser; only the Bravo runtime decides whether a script
  runs.
