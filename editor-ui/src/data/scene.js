// ---------------------------------------------------------------------------
// Sample data for the BravoGE editor shell.
// This is demo content for the UI replica (the editor is not yet wired to the
// BravoGE project format). It shapes the Hierarchy, Scene/Game viewport,
// Inspector and Console.
// ---------------------------------------------------------------------------

export const PROJECT_NAME = 'My project'
export const SCENE_NAME = 'SampleScene'
export const EDITOR_VERSION = 'BravoGE 0.3.3 (Beta)'

let nextId = 100
export function uid(prefix = 'obj') {
  return `${prefix}-${nextId++}`
}

const tr = (pos, rot = [0, 0, 0], scale = [1, 1, 1]) => ({ pos, rot, scale })

export const initialObjects = [
  {
    id: 'sample-scene',
    name: 'SampleScene',
    kind: 'scene',
    icon: 'scene',
    parent: null,
    children: ['main-camera', 'directional-light', 'player', 'environment', 'ui'],
  },
  {
    id: 'main-camera',
    name: 'Main Camera',
    kind: 'object',
    icon: 'camera',
    parent: 'sample-scene',
    children: [],
    tag: 'MainCamera',
    layer: 'Default',
    static: false,
    visible: true,
    pickable: true,
    transform: tr([0, 1.2, -8], [8, 0, 0]),
    components: [
      { id: 'c-transform', type: 'Transform', open: true },
      { id: 'c-camera', type: 'Camera', open: true, data: { fov: 60, near: 0.3, far: 1000, depth: -1, clear: 'Skybox', color: '#2b3a4a' } },
      { id: 'c-listener', type: 'Audio Listener', open: false },
    ],
  },
  {
    id: 'directional-light',
    name: 'Directional Light',
    kind: 'object',
    icon: 'light',
    parent: 'sample-scene',
    children: [],
    tag: 'Untagged',
    layer: 'Default',
    static: false,
    visible: true,
    pickable: true,
    transform: tr([0, 6, -4], [45, -30, 0]),
    components: [
      { id: 'c-transform', type: 'Transform', open: true },
      { id: 'c-light', type: 'Light', open: true, data: { intensity: 1, shadow: 'Soft Shadows', mode: 'Realtime', color: '#fff4e0' } },
    ],
  },
  {
    id: 'player',
    name: 'Player',
    kind: 'object',
    icon: 'prefab',
    parent: 'sample-scene',
    children: ['player-mesh', 'camera-rig'],
    tag: 'Player',
    layer: 'Default',
    static: false,
    visible: true,
    pickable: true,
    prefab: true,
    transform: tr([0, 0, 0], [0, 0, 0]),
    components: [
      { id: 'c-transform', type: 'Transform', open: true },
      { id: 'c-player-controller', type: 'PlayerController', open: true, script: true, data: { speed: 6, jump: 4.2, target: 'CameraRig' } },
    ],
  },
  {
    id: 'player-mesh',
    name: 'Mesh',
    kind: 'object',
    icon: 'mesh',
    parent: 'player',
    children: [],
    tag: 'Untagged',
    layer: 'Default',
    static: false,
    visible: true,
    pickable: true,
    transform: tr([0, 0.5, 0], [0, 0, 0], [1, 1, 1]),
    components: [
      { id: 'c-transform', type: 'Transform', open: true },
      { id: 'c-mesh-renderer', type: 'Mesh Renderer', open: true, data: { material: 'PlayerSkin', castShadows: 'On', receiveShadows: true, tree: 'Player' } },
    ],
  },
  {
    id: 'camera-rig',
    name: 'CameraRig',
    kind: 'object',
    icon: 'camera',
    parent: 'player',
    children: [],
    tag: 'Untagged',
    layer: 'Default',
    static: false,
    visible: true,
    pickable: true,
    transform: tr([0, 3.2, -4.5], [18, 0, 0]),
    components: [
      { id: 'c-transform', type: 'Transform', open: true },
      { id: 'c-camera', type: 'Camera', open: false, data: { fov: 55, near: 0.3, far: 500, depth: 0, clear: 'Solid Color', color: '#1b2a38' } },
      { id: 'c-camera-follow', type: 'CameraFollow', open: true, script: true, data: { target: 'Player', smoothing: 8 } },
    ],
  },
  {
    id: 'environment',
    name: 'Environment',
    kind: 'object',
    icon: 'folder',
    parent: 'sample-scene',
    children: ['terrain', 'water'],
    tag: 'Untagged',
    layer: 'Environment',
    static: true,
    visible: true,
    pickable: true,
    transform: tr([0, 0, 0], [0, 0, 0]),
    components: [{ id: 'c-transform', type: 'Transform', open: false }],
  },
  {
    id: 'terrain',
    name: 'Terrain',
    kind: 'object',
    icon: 'terrain',
    parent: 'environment',
    children: [],
    tag: 'Untagged',
    layer: 'Environment',
    static: true,
    visible: true,
    pickable: true,
    transform: tr([0, 0, 4], [0, 0, 0], [40, 1, 40]),
    components: [
      { id: 'c-transform', type: 'Transform', open: true },
      { id: 'c-mesh-renderer', type: 'Mesh Renderer', open: false, data: { material: 'Grass', castShadows: 'On', receiveShadows: true, tree: 'Environment' } },
      { id: 'c-terrain', type: 'Terrain', open: true, data: { material: 'Grass', detail: 1, trees: true } },
    ],
  },
  {
    id: 'water',
    name: 'Water',
    kind: 'object',
    icon: 'water',
    parent: 'environment',
    children: [],
    tag: 'Untagged',
    layer: 'Water',
    static: false,
    visible: true,
    pickable: true,
    transform: tr([-4, 0.15, 6], [0, 0, 0], [12, 0.1, 9]),
    components: [
      { id: 'c-transform', type: 'Transform', open: true },
      { id: 'c-mesh-renderer', type: 'Mesh Renderer', open: true, data: { material: 'Water', castShadows: 'Off', receiveShadows: false, tree: 'Environment' } },
    ],
  },
  {
    id: 'ui',
    name: 'UI',
    kind: 'object',
    icon: 'folder',
    parent: 'sample-scene',
    children: ['canvas', 'hud'],
    tag: 'Untagged',
    layer: 'UI',
    static: false,
    visible: true,
    pickable: true,
    transform: tr([0, 0, 0], [0, 0, 0]),
    components: [{ id: 'c-transform', type: 'Transform', open: false }],
  },
  {
    id: 'canvas',
    name: 'Canvas',
    kind: 'object',
    icon: 'canvas',
    parent: 'ui',
    children: [],
    tag: 'Untagged',
    layer: 'UI',
    static: false,
    visible: true,
    pickable: true,
    transform: tr([0, 0, 0], [0, 0, 0]),
    components: [
      { id: 'c-rect', type: 'Rect Transform', open: true },
      { id: 'c-canvas', type: 'Canvas', open: true, data: { renderMode: 'Screen Space - Overlay', pixelPerfect: false, sortingOrder: 0 } },
      { id: 'c-scaler', type: 'Canvas Scaler', open: false, data: { scaleMode: 'Scale With Screen Size', match: 0.5 } },
    ],
  },
  {
    id: 'hud',
    name: 'HUD',
    kind: 'object',
    icon: 'hud',
    parent: 'ui',
    children: [],
    tag: 'Untagged',
    layer: 'UI',
    static: false,
    visible: true,
    pickable: true,
    transform: tr([0, 0, 0], [0, 0, 0]),
    components: [
      { id: 'c-rect', type: 'Rect Transform', open: true },
      { id: 'c-text', type: 'Text', open: true, data: { text: 'Score: 0', fontSize: 12, color: '#f4f1e8', alignment: 'Upper Left' } },
    ],
  },
]

export const TAGS = ['Untagged', 'Respawn', 'Finish', 'EditorOnly', 'MainCamera', 'Player', 'GameController']
export const LAYERS = ['Default', 'TransparentFX', 'Ignore Raycast', 'Water', 'UI', 'Player', 'Environment', 'Editor']
export const LAYER_COLORS = {
  Default: '#4f7fb5',
  TransparentFX: '#6a9a6a',
  'Ignore Raycast': '#8a8a8a',
  Water: '#3d8ec9',
  UI: '#b58b3d',
  Player: '#4fa06a',
  Environment: '#7a9a4a',
  Editor: '#9a6ab5',
}

// ---- Project panel --------------------------------------------------------
export const PROJECT_TREE = [
  { path: 'Assets', depth: 0, open: true },
  { path: 'Assets/Scenes', depth: 1 },
  { path: 'Assets/Scripts', depth: 1 },
  { path: 'Assets/Prefabs', depth: 1 },
  { path: 'Assets/Materials', depth: 1 },
  { path: 'Assets/Audio', depth: 1 },
  { path: 'Assets/Fonts', depth: 1 },
  { path: 'Assets/Editor', depth: 1 },
  { path: 'Packages', depth: 0 },
]

export const PROJECT_ASSETS = {
  Assets: [
    { name: 'Scenes', type: 'folder' },
    { name: 'Scripts', type: 'folder' },
    { name: 'Prefabs', type: 'folder' },
    { name: 'Materials', type: 'folder' },
    { name: 'Audio', type: 'folder' },
    { name: 'Fonts', type: 'folder' },
    { name: 'Editor', type: 'folder' },
    { name: 'README', type: 'text' },
  ],
  'Assets/Scenes': [
    { name: 'SampleScene', type: 'scene' },
    { name: 'MainMenu', type: 'scene' },
    { name: 'TestArena', type: 'scene' },
  ],
  'Assets/Scripts': [
    { name: 'PlayerController', type: 'script' },
    { name: 'CameraFollow', type: 'script' },
    { name: 'GameManager', type: 'script' },
    { name: 'EnemySpawner', type: 'script' },
    { name: 'HudController', type: 'script' },
    { name: 'SaveSystem', type: 'script' },
  ],
  'Assets/Prefabs': [
    { name: 'Player', type: 'prefab' },
    { name: 'Crate', type: 'prefab' },
    { name: 'Coin', type: 'prefab' },
    { name: 'Enemy', type: 'prefab' },
  ],
  'Assets/Materials': [
    { name: 'Grass', type: 'material', color: '#6a8f3d' },
    { name: 'Rock', type: 'material', color: '#8b8b8b' },
    { name: 'Water', type: 'material', color: '#3d7fb5' },
    { name: 'PlayerSkin', type: 'material', color: '#d08a4a' },
    { name: 'Sky', type: 'material', color: '#6fa8d8' },
  ],
  'Assets/Audio': [
    { name: 'jump', type: 'audio' },
    { name: 'coin', type: 'audio' },
    { name: 'wind_loop', type: 'audio' },
  ],
  'Assets/Fonts': [
    { name: 'BravoSans', type: 'font' },
    { name: 'PixelMono', type: 'font' },
  ],
  'Assets/Editor': [
    { name: 'BuildTools', type: 'script' },
    { name: 'SceneValidator', type: 'script' },
  ],
  Packages: [{ name: 'manifest.json', type: 'text' }],
}

export const ASSET_EXT = {
  folder: '',
  scene: '.unity',
  script: '.cs',
  prefab: '.prefab',
  material: '.mat',
  audio: '.wav',
  font: '.ttf',
  text: '.md',
  image: '.png',
}

export const ASSET_ICON = {
  folder: 'folder',
  scene: 'scene',
  script: 'script',
  prefab: 'prefab',
  material: 'material',
  audio: 'audio',
  font: 'script',
  text: 'script',
  image: 'image',
}

// ---- Console (sample session log) ------------------------------------------
export const SAMPLE_LOGS = [
  { level: 'info', time: '10:18:02', text: 'BravoGE editor shell started (sample session data).', stack: '' },
  {
    level: 'info',
    time: '10:18:03',
    text: "Opened project 'My project' at C:/Projects/My project",
    stack: 'BravoGE.Project.Load (Project.cs:142)\nBravoGE.StartScreen.Open (StartScreen.cs:88)',
  },
  {
    level: 'info',
    time: '10:18:03',
    text: "Loaded scene 'Assets/Scenes/SampleScene' with 11 objects",
    stack: 'BravoGE.Scene.Load (Scene.cs:64)',
  },
  {
    level: 'warn',
    time: '10:18:04',
    text: "[PlayerController] 'CameraRig' reference is set by name; assign the Transform in the Inspector to avoid a lookup at start.",
    stack: 'PlayerController.Awake (Assets/Scripts/PlayerController.cs:21)\nUnityEngine.GameObject:.ctor ()',
    count: 2,
  },
  {
    level: 'info',
    time: '10:19:41',
    text: 'Entered Play Mode',
    stack: 'BravoGE.Editor.PlayMode.Enter (PlayMode.cs:37)',
  },
  {
    level: 'error',
    time: '10:19:44',
    text: "Missing reference: Terrain material 'Grass' was not found in Assets/Materials (expected Assets/Materials/Grass.mat).",
    stack: 'BravoGE.Assets.ResolveMaterial (AssetDatabase.cs:310)\nBravoGE.Rendering.MeshRenderer.Bind (MeshRenderer.cs:118)',
  },
  {
    level: 'info',
    time: '10:19:45',
    text: 'Exited Play Mode (played 4.0 s)',
    stack: 'BravoGE.Editor.PlayMode.Exit (PlayMode.cs:52)',
  },
  {
    level: 'warn',
    time: '10:20:10',
    text: 'The scene has unsaved changes. Use File > Save (Ctrl+S) to keep them.',
    stack: '',
  },
  {
    level: 'info',
    time: '10:21:26',
    text: 'Play Mode paused at frame 37',
    stack: 'BravoGE.Editor.PlayMode.Pause (PlayMode.cs:64)',
  },
]

export const MENU_SHORTCUTS = [
  ['File', [
    { label: 'New Project...', key: 'Ctrl+Shift+N', cmd: 'newProject' },
    { label: 'Open Project...', key: 'Ctrl+O', cmd: 'openProject' },
    { sep: true },
    { label: 'Save', key: 'Ctrl+S', cmd: 'save' },
    { label: 'Save As...', key: 'Ctrl+Shift+S', cmd: 'save' },
    { sep: true },
    { label: 'Build Settings...', key: 'Ctrl+Shift+B', cmd: 'build' },
    { label: 'Exit', key: 'Alt+F4', cmd: 'exit' },
  ]],
  ['Edit', [
    { label: 'Undo', key: 'Ctrl+Z', cmd: 'noop' },
    { label: 'Redo', key: 'Ctrl+Y', cmd: 'noop' },
    { sep: true },
    { label: 'Cut', key: 'Ctrl+X', cmd: 'noop' },
    { label: 'Copy', key: 'Ctrl+C', cmd: 'noop' },
    { label: 'Paste', key: 'Ctrl+V', cmd: 'noop' },
    { label: 'Delete', key: 'Del', cmd: 'deleteSelected' },
    { sep: true },
    { label: 'Find in Scene', key: 'Ctrl+K', cmd: 'palette' },
  ]],
  ['Assets', [
    { label: 'Create > Scene', key: '', cmd: 'noop' },
    { label: 'Create > Script', key: '', cmd: 'noop' },
    { label: 'Create > Prefab', key: '', cmd: 'noop' },
    { label: 'Create > Material', key: '', cmd: 'noop' },
    { sep: true },
    { label: 'Refresh', key: 'Ctrl+R', cmd: 'noop' },
  ]],
  ['GameObject', [
    { label: 'Create Empty', key: 'Ctrl+Shift+N', cmd: 'addEmpty' },
    { label: '3D Object > Cube', key: '', cmd: 'noop' },
    { label: '3D Object > Sphere', key: '', cmd: 'noop' },
    { label: '3D Object > Plane', key: '', cmd: 'noop' },
    { label: 'Camera', key: '', cmd: 'noop' },
    { label: 'Light > Directional Light', key: '', cmd: 'noop' },
  ]],
  ['Component', [
    { label: 'Rendering > Mesh Renderer', key: '', cmd: 'noop' },
    { label: 'Physics > Rigidbody', key: '', cmd: 'noop' },
    { label: 'Audio > Audio Source', key: '', cmd: 'noop' },
    { label: 'Scripts > PlayerController', key: '', cmd: 'noop' },
  ]],
  ['Window', [
    { label: 'General > Console', key: 'Ctrl+Shift+C', cmd: 'toggleConsole' },
    { label: 'General > Hierarchy', key: 'Ctrl+4', cmd: 'noop' },
    { label: 'General > Inspector', key: 'Ctrl+3', cmd: 'noop' },
    { label: 'General > Project', key: 'Ctrl+5', cmd: 'noop' },
    { sep: true },
    { label: 'Layouts > Default', key: '', cmd: 'layoutDefault' },
    { label: 'Layouts > Wide', key: '', cmd: 'layoutWide' },
    { label: 'Layouts > Tall', key: '', cmd: 'layoutTall' },
    { sep: true },
    { label: 'Reset Layout', key: '', cmd: 'layoutReset' },
  ]],
  ['Help', [
    { label: 'Keyboard Shortcuts', key: 'Ctrl+/', cmd: 'shortcuts' },
    { label: 'BravoGE Documentation', key: '', cmd: 'noop' },
    { sep: true },
    { label: 'About BravoGE', key: '', cmd: 'about' },
  ]],
]

export const LAYOUTS = {
  Default: { hierarchy: 19, inspector: 24, scene: 62 },
  Wide: { hierarchy: 14, inspector: 28, scene: 70 },
  Tall: { hierarchy: 22, inspector: 22, scene: 52 },
}
