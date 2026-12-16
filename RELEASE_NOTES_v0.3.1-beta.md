# BravoGE 0.3.1 beta - Easy-Code bundled

BravoGE 0.3.1 is a small follow-up to 0.3.0: every package now ships
**Easy-Code 0.1.0**, the standalone EasyScript editor, next to `BravoGE.exe`.

## What is new

- **EasyCode.exe in the package** - the Easy-Code 0.1.0 beta editor (its own
  repository, [g33k-dev-yt/easy-code](https://github.com/g33k-dev-yt/easy-code))
  is built from `third_party/easycode/` and placed next to `BravoGE.exe` in the
  portable folder and the installer. It shares the same Qt libraries and
  `assets/easycode` branding, so no extra DLLs are shipped.
- **Easy-Code in one line** - a tabbed `.es` editor with EasyScript syntax
  colouring, live lint shared with BravoGE (unclosed strings/brackets,
  non-ASCII, unknown function calls with "Did you mean ...?" hints),
  Format Document (`Ctrl+Shift+F`), Find / Replace and **Check (F7) / Run (F5)**
  through the real Bravo runtime (found via `BRAVO_RUNTIME`, `BRAVO_EXE`, the
  path saved in Settings, next to `EasyCode.exe`, the standard Bravo install
  folders or `PATH`).
- **Keeping the bundle in sync** - `tools\sync_easycode.bat` copies the source
  from the sibling `..\..\EasyCode\Source` checkout (or a path given as the
  first argument) into `third_party\easycode`.
- **About dialog and start screen** mention the bundled editor and the version
  is 0.3.1 everywhere (`BravoGE --version`, file properties, installer).
- **Installer** installs `EasyCode.exe` too and the uninstaller removes it with
  the rest of the program folder.

## Packages

| Platform | File | Notes |
| --- | --- | --- |
| Windows x64 | `BravoGE_Setup_0.3.1.exe` | **Recommended.** Installs BravoGE + Easy-Code with bundled Qt libraries into `%LOCALAPPDATA%\Programs\BravoGE`, no admin prompt. |
| Windows x64 | `BravoGE_Windows_0.3.1.zip` | Portable folder - unzip the whole folder and run `BravoGE.exe` or `EasyCode.exe`. |

## Verification

- 13/13 CTest suites pass, including the build of the bundled `EasyCode.exe`
  and the existing UI tests whose start screen / About expectations were
  updated for 0.3.1.
- `BravoGE.exe --version` and `EasyCode.exe --version` were checked from the
  packaged portable folder (0.3.1 and 0.1.0).
- Screenshots `start.png` and `about.png` were regenerated from the real
  windows at 0.3.1.

## Known limits

- The Easy-Code bundled here is 0.1.0; its own test suite runs in the Easy-Code
  repository, not in BravoGE's `ctest`.
- `EasyCode.exe` needs a Bravo runtime (`bravo.exe`) for Check and Run;
  without one it explains where it looked. Bravo is not bundled.
- The 0.3.1 installer was smoke-tested with a silent install/uninstall into a
  temporary folder; the interactive wizard pages were not clicked through.
