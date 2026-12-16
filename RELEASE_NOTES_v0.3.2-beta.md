# BravoGE 0.3.2 beta - Easy-Script parity with Bravo 0.1.2

BravoGE 0.3.2 is a follow-up to 0.3.1 that keeps the bundled editor current
and makes BravoGE's EasyScript diagnostics agree with the Bravo 0.1.2 runtime
(Easy-Script sidequest E3).

## What's new in 0.3.2-beta

- **Bundled Easy-Code 0.1.1** - `EasyCode.exe` is now Easy-Code 0.1.1: its
  lint drift guard follows Bravo 0.1.2's built-in table and Format Document
  matches `bravo --format` (semicolons attached to the previous statement with
  one space). The source snapshot in `third_party/easycode/` and
  `tools\sync_easycode.bat` were refreshed; the sync script now copies every
  Easy-Code release note.
- **Same unknown-function wording as the runtime** - the Problems panel reports
  `nieznana funkcja "paly".` and the separate hint `Czy chodzilo o "play"?`,
  the same text Bravo prints (without the location prefix). With no close name
  the message has no trailing dot and no hint, exactly like the runtime.
- **Same suggestion threshold and tie-break** - edit distance <= 2, matching
  `kSuggestionMaxDistance` in Bravo's `suggest.h`.
- **Preview understands Bravo 0.1.2 errors** - `parseBravoStderrLine` accepts
  both the 0.1.1 shape (`blad wykonania w draw(): <file>:<line>:<col> - <msg>`)
  and the 0.1.2 shape (`<file>:<line>:<col> - blad wykonania w draw(): <msg>`,
  em dash separator), so runtime errors stay clickable and show the function
  name.
- **Drift tests** - `test_lint` reads Bravo's `lexer.cpp`, `game_api.cpp` and
  `suggest.h` (via `BRAVO_SOURCE_DIR` or the sibling checkout) and fails if the
  keyword list, built-in list or suggestion threshold differs; `test_preview`
  covers the location-first error shape.
- **Version 0.3.2** in `--version`, file properties, About dialog, start screen,
  installer and package scripts.

## Packages

| Platform | File | Notes |
| --- | --- | --- |
| Windows x64 | `BravoGE_Setup_0.3.2.exe` | **Recommended.** Installs BravoGE + Easy-Code 0.1.1 with bundled Qt libraries into `%LOCALAPPDATA%\Programs\BravoGE`, no admin prompt. |
| Windows x64 | `BravoGE_Windows_0.3.2.zip` | Portable folder - unzip the whole folder and run `BravoGE.exe` or `EasyCode.exe`. |

Both files are built into `releases/` (git-ignored build output) and attached to
the GitHub prerelease `v0.3.2-beta`.

## Verification

- 13/13 CTest suites pass against Bravo 0.1.2 sources (`BRAVO_SOURCE_DIR`),
  including the new wording, threshold and preview-parsing tests.
- `BravoGE.exe --version` reports 0.3.2 and the bundled `EasyCode.exe --version`
  reports `Easy-Code 0.1.1` from the packaged folder.
- Installer smoke-tested with a silent install/uninstall into a temporary
  folder; interactive wizard pages were not clicked through.
- Screenshots `start.png` and `about.png` were regenerated from the real
  windows at 0.3.2.

## Known limits

- The bundled Easy-Code's own 5 tests live in the Easy-Code repository and are
  not part of BravoGE's `ctest`; they pass there against the same Bravo 0.1.2
  sources.
- Windows only; no macOS/Linux build.
