# BravoGE - 0.2.0 (Stages 4-6): export, sprites, maps, audio and autosave

**BravoGE - A Moron Bytes Game Studio Product**

Version 0.2.0 completes the 2D workflow of the roadmap. BravoGE can now
validate a project and build a `.brv` package that standalone Bravo runs, edit
the palette and pixel sprites, lay out tile maps with a whole-map preview,
import WAV sounds and keep unsaved work safe with autosave and recovery.
Windows, C++17, CMake and Qt 6 Widgets.

![BravoGE workspace](docs/screenshots/workspace.png)

## Download

| Platform | File | Notes |
| --- | --- | --- |
| Windows x64 | `BravoGE_Setup_0.2.0.exe` | **Recommended.** Installs BravoGE with its bundled Qt libraries into `%LOCALAPPDATA%\Programs\BravoGE` (no admin prompt), adds Start Menu and optional desktop shortcuts and an uninstaller. Your project folders and settings are kept on upgrade and uninstall. |
| Windows x64 | `BravoGE_Windows_0.2.0.zip` | Portable folder - unzip the **whole** folder, keep it together, run `BravoGE.exe`. Qt is bundled; no Qt install needed. |

Do not run `BravoGE.exe` straight from the ZIP window or copy the exe by
itself: it needs the Qt DLLs that sit next to it and Windows then reports
*Qt6Widgets.dll was not found*. Use the installer, or unzip the whole folder.

The packages include `vc_redist.x64.exe` for machines that do not have the
MSVC runtime yet; run it once if Windows asks for it. They do **not** bundle
`bravo.exe`: install Bravo 0.1.0 or newer (or set `BRAVO_RUNTIME` to the full
path of a `bravo.exe`).

## What is new in 0.2.0

### Stage 4 - Validation and `.brv` export

- **Export** (`Ctrl+E`, the top-bar button or **Run > Export .brv...**) saves
  all unsaved work first, validates the project and writes `exports/<slug>.brv`
  atomically. Exporting the same project twice gives byte-identical packages.
- **Validation** runs before anything is written: errors refuse the export and
  leave an existing package untouched; warnings never block. Every problem is
  listed in the **Log** as `ERROR  <file>: <message>` / `WARNING  ...`, the
  **Export status** label says *Export refused: N error(s) - see Log*, and a
  message box names the first errors.
- **What is checked**: manifest fields, the palette (2..256 `#RRGGBB`
  colours, inside the 256-colour limit), the entry script (empty, non-ASCII,
  unclosed strings, unbalanced brackets), `assets/sprites.png` (8-bit indexed
  PNG whose indices fit the palette), `assets/sprites.json` (valid names,
  rectangles inside the sheet), every map (8x8 tiles, dimensions, cell count,
  tile names that exist on the sheet) and every sound (PCM WAV, 8 or 16 bit,
  complete file). Archive limits match Bravo's ZIP reader.
- **What is written**: a plain ZIP with no parent folder - `manifest.json`
  (`format_version` 1, `api_version` 1, id `bravoge.<slug>`, title, entry,
  160x120 screen, palette, optional `instr_limit`), `src/main.es`, the palette,
  the sprite sheet and `sprites.json`, the maps and the sounds. The member name
  without `.wav` is the `play()` id, e.g. `play("assets/audio/win")`.
- The top bar always says where the package stands: *Export: not built yet*,
  the built file and size, *Export out of date - export again (Ctrl+E)* after
  any edit, or the failure state. Nothing pretends an old package is current.

### Stage 5 - Sprites and palette

![BravoGE sprites tool](docs/screenshots/sprites.png)

- **Palette always on screen**: all 16 default colours are visible in two rows
  of eight without opening a window; larger palettes scroll inside the same
  box. The selected colour is spelled out (`Selected colour: 3 #FF5C8D`,
  with `(transparent)` for the transparent index) and each swatch's tooltip
  gives its number and hex value - colour never carries meaning alone.
- **Pixel canvas** with a subtle grid, an outline around the selected sprite
  and the other sprites dimmed. Tools: **Pencil** (`P`), **Eraser** (`E`,
  paints the transparent index), **Fill** (`F`, flood fill kept inside the
  selected sprite) and **Picker** (`I`). Right-click erases.
- **Selection boundaries**: drawing is limited to the selected sprite's
  rectangle, so editing one sprite never changes a neighbour or another asset.
- **Sprite list** (`hero  -  8x8 at 0,0`): **New...** adds an 8x8 sprite (the
  sheet grows to the right), **Rename...** and **Remove** work on the name.
  Invalid or duplicate names are refused with a reason.
- **Undo / Redo** (`Ctrl+Z` / `Ctrl+Y`) cover pixel changes, palette edits and
  added, renamed or removed sprites, with a visible *Undo: N | Redo: M* count.
- **Zoom** (`-`, `+`, `Fit`, `Ctrl` + mouse wheel) and a status line naming the
  selected sprite, tool and colour.
- **Save sprites** writes an 8-bit indexed `assets/sprites.png` using the
  project palette and `assets/sprites.json` (`sheet`, `transparent_index`,
  `sprites{name:{x,y,w,h}}`). A new sprite appears in the Map tool's tile
  picker at once.
- **Edit colour...** changes the RGB of the selected palette slot; the swatch,
  label, canvas and map tiles update immediately, and the edit is undoable.

### Stage 6 - Maps, WAV import, autosave and recovery

![BravoGE map tool](docs/screenshots/maps.png)

- **Map editor** for `assets/maps/*.json`, built from 8x8 tiles on the project
  sprite sheet. The **tile picker** lists *Erase (empty cell)* plus every
  sprite with its icon and size and names the selected tile beneath it
  (`Selected tile: "gem" (8x8)`). Unknown tile names are refused with a reason.
- **Canvas and whole-map preview**: one square per tile with a subtle grid,
  left click paints, right click erases. A whole-map preview is always
  visible next to the map size in tiles, cells and pixels; unknown sprite names
  in a hand-edited map are drawn with a red tint and `?`.
- **Map list**: **New map...** (name, file name, size 1..64 tiles per side),
  **Resize...** (keeps overlapping cells, blanks new ones), **Delete map...**
  (asks first), **Save map**. Switching maps with unsaved changes asks
  **Save / Discard / Cancel**. Painting and resizing are undoable.
- A map file that cannot be read is reported in the Log with its file name; the
  other maps still open.
- **Audio** imports WAV files into `assets/audio/<name>.wav` (sound names:
  letters, digits, `_`, `-`). Each sound is listed with its id, validity,
  format (rate, channels, bits), size and the exact call to use, e.g.
  `play("assets/audio/win")`. Import copies the file, validates it first and
  refuses an existing name, an invalid name or a non-PCM WAV with a reason.
  **Remove sound** asks first.

![BravoGE audio tool](docs/screenshots/audio.png)

- **Autosave and recovery**: 20 seconds after work becomes unsaved and every
  20 seconds while it stays unsaved, BravoGE writes `.bravoge/recovery.json`
  inside the project folder. It holds the script, the dirty sprite sheet and
  palette and the dirty maps, and **never replaces the saved project files**.
- Opening a project whose recovery copy differs from disk shows **Recover
  Unsaved Work?** naming what differs (`src/main.es`, `sprites`, `palette`,
  `maps/<name>`): **Recover** puts the unsaved work back in the editors in
  memory and marks the project dirty; **Discard** removes the copy. A stale or
  unreadable copy is removed silently or logged and removed. Saving drops it.
- **Save** (`Ctrl+S`) writes `src/main.es`, then the changed sprites and
  palette, the current map and the manifest, using `QSaveFile` throughout.
  Unsaved work in any tool counts together and shows as `*` in the title bar.

## Still planned (not in this version)

- Rooms, UI and 3D - later; they stay disabled in the tool rail with
  `Planned` tooltips and are named as planned in the start screen footer and
  the About dialog.

BravoGE is **not** a runtime and does not ship its own EasyScript interpreter.
The R36S handheld is supported by the Bravo runtime only, never by BravoGE.

## Checks run for this release

- Debug build with MSVC 14.52 + Qt 6.8.3 (Ninja); CTest **9/9 suites passed**:
  `test_project` 27, `test_lint` 11, `test_theme` 6, `test_preview` 14,
  `test_assets` 41, `test_export` 29 (+1 opt-in skipped), `test_recovery` 13,
  `test_highlighter` 9, `test_ui` 28 (+1 opt-in skipped), 0 failed.
- **End-to-end with the real standalone Bravo 0.1.0 runtime**
  (`BRAVO_RUNTIME` set; `bravo.exe` built from the Bravo source at
  `Bravo\Source\build\src\bravo_app\bravo.exe`):
  `test_export realBravoAcceptsExportedPackages` passed - `bravo --check` and
  `bravo --shot` accept and render both the starter project and a game with
  edited sprites, a map and a sound. `test_ui realRuntimeAcceptsUiEditedExport`
  passed - a project edited only through the window (paint a sprite, add a
  sprite, create and paint a map, import a WAV, edit the script) was exported
  with `Ctrl+E` and accepted and rendered by Bravo.
- Screenshots in `docs/screenshots/` (start, workspace, sprites, maps, audio,
  about) rendered offscreen from the real widgets by `tools/screenshot.cpp`.
- The packaged portable exe launches from `dist/BravoGE/` with Qt removed from
  `PATH`; exe metadata reports FileVersion/ProductVersion `0.2.0`, Company
  `Moron Bytes Game Studio`, Description
  `BravoGE - A Moron Bytes Game Studio Product`. The zip has 31 entries under
  a single `BravoGE/` folder.

## Links

- Source: <https://github.com/g33k-dev-yt/bravoge>
- Bravo console: <https://bravo-emu.vercel.app>

---

BravoGE - A Moron Bytes Game Studio Product - Moron Bytes Game Studio
