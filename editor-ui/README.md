# BravoGE editor shell

A standalone Electron + React + Tailwind CSS replica of the Unity 6 dark editor
layout, built as the new look for BravoGE. It reproduces the four-pane desktop
editor from the UI brief: custom title bar and menu, Play Mode toolbar, Hierarchy,
Scene / Game viewport, Project / Console dock, Inspector and a status bar.

![BravoGE editor shell](docs/preview.png)

> **Status:** this is a UI shell. The Hierarchy, Scene, Inspector and Console use
> sample scene data (`src/data/scene.js`) and are **not yet wired to the
> BravoGE C++/Qt project format** or the Bravo runtime. The existing Qt editor
> (`../src/bravoge`, `BravoGE.exe`) is unchanged. File actions that need the
> engine (New/Open Project, Build Settings) report that in the status bar.

## Run

Requirements: Node.js 20+ (tested on Node 24) and npm.

```powershell
cd editor-ui
npm install
npm start          # vite build + electron (desktop window)
```

Other scripts:

```powershell
npm run build          # production bundle into dist/
npm run dev            # Vite dev server only (http://127.0.0.1:5173)
npm run dev:electron   # Vite + Electron with hot reload
npm run shot           # build and save ./editor-screenshot.png
```

The window is frameless (`frame: false`); Minimize / Maximize / Close and
double-click-to-maximize on the title bar go through `window.bravoDesktop`
(preload IPC in `electron/preload.cjs`). The renderer has no Node access,
context isolation is on, and a Content-Security-Policy meta tag restricts
scripts and connections to local files.

## What is in the UI

| Area | Details |
|---|---|
| Title bar | 28 px `#191919` bar: cube mark, `My project - SampleScene - Windows, Mac, Linux - Unity 6`, File / Edit / Assets / GameObject / Component / Window / Help menus with shortcuts, window buttons |
| Sub-toolbar | Account, Cloud, Version Control on the left; centred Play / Pause / Step pill; Undo History, Search (Ctrl+K), Layers dropdown and Layout switcher (Default / Wide / Tall) on the right. In Play Mode the bar and tab strips take the `#1E3A52` / `#2C5D87` tint |
| Hierarchy (left) | Scene tree with search box and collapse filter, expand/collapse, double-click rename, hover eye (hide) and hand (pickable) toggles, blue prefab icons, drag a row onto another to re-parent (cycle-safe), `+` adds a GameObject, Delete removes the selected item and its children |
| Scene view (centre top) | Dark perspective grid drawn on canvas: drag to orbit, wheel to zoom, click to pick the nearest object. Viewport bar has Shaded / Wireframe, 2D orthographic toggle, Lighting, Audio and Gizmos toggles. Floating vertical tool strip (View, Move, Rotate, Scale, Rect, Transform), scene chip and an interactive XYZ orientation gizmo |
| Game view | Runs in the Game tab (Play Mode opens it): 160x120 pixel-art sample scene scaled 4:3 with pause/step support. It is a scripted preview animation, not engine output |
| Project panel (centre bottom) | Folder tree (`Assets` > Scenes, Scripts, Prefabs, Materials, Audio, Fonts, Editor; `Packages`), breadcrumb, asset grid with per-type vector thumbnails, icon-size slider in the footer |
| Console panel | Clear, Collapse, Error Pause, search, Info / Warning / Error counters that also act as filters, log list with timestamps and stack preview, detail pane below the selected row |
| Inspector (right) | Active checkbox, name field, Static checkbox, Tag / Layer dropdowns, collapsible components with enable / reset / remove tools: Transform (draggable X / Y / Z labels that scrub values, typed arithmetic in fields), Rect Transform, Camera, Light, Mesh Renderer (materials list), Mesh Filter, Box Collider, Rigidbody, Audio Listener, Audio Source, Canvas, Canvas Scaler, Text, Terrain, script components, and an Add Component menu |
| Panels | Every divider is a drag-resizable splitter. Drag a Scene / Game / Project / Console tab header out of its strip to detach it into a floating window; drag the floating header to move it, **Dock** (or double-click the header) puts it back. The vacated dock shows a Dock back placeholder |
| Extras | Status bar (left click message, selection, object count, Play Mode state, project/scene, build tag), command palette with 25 commands, About dialog and Keyboard Shortcuts dialog |

## Keyboard shortcuts

| Keys | Action |
|---|---|
| `Ctrl+S` | Save the current scene (status + console entry) |
| `Ctrl+P` | Toggle Play Mode |
| `Ctrl+Shift+P` | Pause / resume Play Mode |
| `Ctrl+K` | Command palette |
| `Ctrl+Shift+C` | Toggle the Console tab |
| `Ctrl+/` | Keyboard shortcuts dialog |
| `Q` `W` `E` `R` `T` `Y` | View, Move, Rotate, Scale, Rect, Transform tools |
| `Delete` | Remove the selected Hierarchy item |
| `Esc` | Close dialogs, menus and the palette |
| Double-click object | Rename in the Hierarchy |
| Drag viewport / wheel | Orbit / zoom the Scene camera |
| Drag X / Y / Z label | Scrub a numeric Inspector field |
| Drag a tab header | Detach into a floating window |

## Screenshots and visual checks

`electron/main.cjs` accepts a small screenshot mode used for the images in
`docs/`:

```powershell
npx electron . --screenshot=docs/preview.png --size=1600x900
npx electron . --screenshot=docs/preview-play.png --size=1600x900 --query="play=1"
npx electron . --screenshot=docs/preview-console.png --size=1600x900 --query="tab=console&obj=player-mesh"
npx electron . --screenshot=docs/preview-float.png --size=1600x900 --query="float=console&tab=console"
```

`--query` forwards the URL parameters the app reads on startup: `tab`
(`scene`, `game`, `project`, `console`), `obj=<object id>` (Inspector
selection), `play=1` (start in Play Mode), `float=<panel>[,<panel>]` (open
floating panels) and `palette=1` (open the command palette). These exist so a
deterministic screenshot can be taken of any state; interactive use does not
need them.

![Play Mode](docs/preview-play.png)

## Project layout

```
editor-ui/
  electron/main.cjs        frameless BrowserWindow, IPC, --screenshot mode
  electron/preload.cjs     window.bravoDesktop bridge
  index.html               CSP meta, root element
  vite.config.mjs          React + Tailwind v4 plugins, base './'
  src/main.jsx             React entry
  src/App.jsx              state, shortcuts, layout, tabs, floating panels, dialogs
  src/index.css            Unity 6 palette tokens and all component styles
  src/icons.jsx            ~70 hand-written inline SVG icons
  src/data/scene.js        sample scene, project tree, console log, menus, layouts
  src/components/          TitleBar, SubToolbar, Hierarchy, SceneView, GameView,
                           ProjectPanel, ConsolePanel, Inspector, Splitter,
                           FloatingPanel, StatusBar, CommandPalette
  docs/                    preview screenshots
```

## Palette

Panels `#282828` / `#383838`, recessed lists `#202020` / `#2A2A2A`, title bar
and toolbar `#191919`, tab strips `#2D2D2D`, 1 px `#1A1A1A` borders, selection
and active tabs `#2C5D87`, Play Mode tint `#1E3A52` / `#2C5D87`. Text is 11–12 px
Segoe UI / Inter, inputs and dropdowns have a 2 px radius.

## Known limitations

- Sample data only: nothing is persisted to disk, and the scene is reset on
  reload. New/Open Project and Build Settings are placeholders.
- The Game view plays a scripted 160x120 preview animation; it does not run
  EasyScript or load a `.brv` package.
- Add Component offers a fixed list of component types and does not add script
  files from disk.
- Undo History, Cloud, Account and Version Control buttons are visual only.
- Unsigned development build: `npm start` launches Electron directly, there is
  no installer or code signing yet.
