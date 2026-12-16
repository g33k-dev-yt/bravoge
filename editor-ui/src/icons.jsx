import React from 'react'

// ---------------------------------------------------------------------------
// Vector icon set. Every glyph is a plain SVG path so the whole UI stays
// self-contained (no icon font, no external files). 16x16 design grid.
// ---------------------------------------------------------------------------

const stroke = { fill: 'none', stroke: 'currentColor', strokeWidth: 1.4, strokeLinecap: 'round', strokeLinejoin: 'round' }

function Svg({ children, size = 16 }) {
  return (
    <svg width={size} height={size} viewBox="0 0 16 16" aria-hidden="true" style={{ display: 'block', flex: 'none' }}>
      {children}
    </svg>
  )
}

const ICONS = {
  unity: () => (
    <Svg>
      <path d="M8 1.2 14.6 4.4v7.2L8 14.8 1.4 11.6V4.4z" {...stroke} strokeWidth={1.2} />
      <path d="M1.4 4.4 8 1.2l6.6 3.2M8 1.2v13.6M1.4 11.6 8 8.4l6.6 3.2" {...stroke} opacity={0.55} strokeWidth={1} />
    </Svg>
  ),
  play: () => <Svg><path d="M4 2.5 12.6 8 4 13.5Z" fill="currentColor" /></Svg>,
  pause: () => <Svg><rect x="4" y="2.5" width="2.6" height="11" fill="currentColor" /><rect x="9.4" y="2.5" width="2.6" height="11" fill="currentColor" /></Svg>,
  step: () => <Svg><path d="M3.5 2.5 10 8 3.5 13.5Z" fill="currentColor" /><rect x="11.6" y="2.5" width="2" height="11" fill="currentColor" /></Svg>,
  stop: () => <Svg><rect x="3.5" y="3.5" width="9" height="9" fill="currentColor" /></Svg>,
  search: () => <Svg><circle cx="7" cy="7" r="4.2" {...stroke} /><path d="M10 10 13.4 13.4" {...stroke} strokeWidth={1.6} /></Svg>,
  layers: () => <Svg><path d="M8 2.2 14 7 2 7Z" {...stroke} /><path d="M8 9 14 13.4 2 13.4Z" {...stroke} /></Svg>,
  layout: () => <Svg><rect x="1.8" y="2.2" width="12.4" height="11.6" rx="1" {...stroke} /><path d="M5 2.2v11.6M9.4 2.2v11.6M1.8 6.6h12.4" {...stroke} strokeWidth={1} opacity={0.55} /></Svg>,
  undo: () => <Svg><path d="M5.6 4.6h4.9a3.4 3.4 0 0 1 0 6.8H5.2" {...stroke} /><path d="M7.4 2.4 4 4.6l3.4 2.4" {...stroke} /></Svg>,
  account: () => <Svg><circle cx="8" cy="5" r="2.4" {...stroke} /><path d="M2.8 13c0-3.1 2.3-4.6 5.2-4.6s5.2 1.5 5.2 4.6" {...stroke} /></Svg>,
  cloud: () => <Svg><path d="M4.6 10.6a2.6 2.6 0 0 0 1.2-4.8 3.4-3.4 3.6-3.6 4.4 2.4" {...stroke} /><path d="M4.8 7.4h6.4a2.2 2.2 0 0 0 1.2 3.9" {...stroke} /></Svg>,
  vcs: () => <Svg><circle cx="4.2" cy="3.4" r="1.7" {...stroke} /><circle cx="11.8" cy="12.6" r="1.7" {...stroke} /><path d="M4.2 5.4c0 4 6 3 7.6 5.3" {...stroke} /></Svg>,
  eye: () => <Svg><path d="M2 8c2-3.8 4.1-4.6 6-4.6s4 0.8 6 4.6c-2 3-4 3.8-6 3.8s-4-0.8-6-3.8Z" {...stroke} /><circle cx="8" cy="8" r="1.6" fill="currentColor" /></Svg>,
  eyeOff: () => <Svg><path d="M2 8c2-3.8 4.1-4.6 6-4.6s4 0.8 6 4.6" {...stroke} opacity={0.5} /><path d="M3.4 11.4 12.6 11.4" {...stroke} /></Svg>,
  hand: () => <Svg><path d="M6 13.4V7.4c0-1 1-1.6 1.8-1.2l0.8 2.4 2.6-0.8c0.9-0.3 1.4 0.5 1.2 1.3l-0.6 2.6-3.6 1.2" {...stroke} /><path d="M6 7.4v-3.2" {...stroke} /></Svg>,
  camera: () => <Svg><rect x="1.6" y="4.6" width="8.4" height="6.6" rx="0.8" {...stroke} /><path d="M10 6.2 13.4 4.4 12.2 8.8 13.6 12.6 10 10.4Z" {...stroke} /><circle cx="6.6" cy="7.8" r="1.7" {...stroke} /></Svg>,
  light: () => <Svg><circle cx="8" cy="8" r="2.6" fill="currentColor" /><path d="M8 1.6v2M8 12.4v2M1.6 8h2M12.4 8h2M3.6 3.6l1.4 1.4M11 11l1.4 1.4M12.4 3.6 11 5M5 11 3.6 12.4" {...stroke} strokeWidth={1} /></Svg>,
  mesh: () => <Svg><path d="M3 12.6 8 2.2 13 12.6Z" {...stroke} /><path d="M3 12.6h10M8 2.2v10.4" {...stroke} strokeWidth={0.9} opacity={0.5} /></Svg>,
  terrain: () => <Svg><path d="M1.6 11.6 5 6 7.6 9.4 10.4 4.6 14.4 11.6Z" {...stroke} /><path d="M1.6 11.6h12.8" {...stroke} /></Svg>,
  water: () => <Svg><path d="M1.6 7c1.6-1.6 3.2 1.2 4.8-0.6 1.6-1.6 3.2 1 4.8-0.4 1.2 0.4 2.4 2.2 3.2 0.4" {...stroke} /><path d="M2 10.4c2-1.4 3.6 1 5.4-0.6 1.8-1.4 3.4 0.8 6.6 1" {...stroke} opacity={0.6} /></Svg>,
  canvas: () => <Svg><rect x="2" y="2.6" width="12" height="10.8" rx="0.8" {...stroke} /><path d="M4 5h3M4 7.4h3" {...stroke} strokeWidth={1} opacity={0.6} /></Svg>,
  hud: () => <Svg><rect x="2" y="5.4" width="12" height="5.2" rx="0.8" {...stroke} /><path d="M4.4 8h1.6M8 6.6V9.4M10 8h1.6" {...stroke} strokeWidth={1.2} /></Svg>,
  folder: () => <Svg><path d="M2.2 5.2c0-1.6 1-1.6 2-1.6h5c0.6 0 0.8 0.6 0.8 1.2v2.6c0 1.2-0.6 1.6-1.6 1.6h-4.4c-1 0-1.8-0.6-1.8-1.8Z" fill="currentColor" opacity={0.85} /><path d="M2.2 8c0 1.6 0.8 2.2 2.2 2.2h5.2c1.4 0 2.2-0.8 2.2-2.2" {...stroke} strokeWidth={1} opacity={0.35} /></Svg>,
  script: () => <Svg><path d="M3.4 2h6.4c1.8 0 2.8 1.4 2.8 3.2v2.6l-3.4 6.2H4.2c-1.6 0-2.6-1.2-2.6-2.8V4.2c0-1.4 0.8-2.2 1.8-2.2Z" {...stroke} /><path d="M4.4 6h7M4.4 9h5" {...stroke} strokeWidth={0.9} opacity={0.6} /></Svg>,
  prefab: () => <Svg><path d="M8 1.4 13.6 4.4v7.2L8 14.6 2.4 11.6V4.4Z" fill="currentColor" opacity={0.9} /><path d="M8 1.4 13.6 4.4L8 7.4 2.4 4.4Z" fill="#fff" opacity={0.18} /></Svg>,
  material: () => <Svg><circle cx="8" cy="8" r="5.6" fill="currentColor" opacity={0.85} /><circle cx="6" cy="6" r="2.4" fill="#fff" opacity={0.3} /></Svg>,
  scene: () => <Svg><rect x="2" y="2" width="12" height="12" rx="1" fill="currentColor" opacity={0.2} /><path d="M8 2.8 12.4 6 8 13.2 3.6 10Z" {...stroke} /></Svg>,
  image: () => <Svg><rect x="2" y="3" width="12" height="10" rx="0.8" {...stroke} /><circle cx="6" cy="7" r="1.8" fill="currentColor" opacity={0.7} /><path d="M2 12.4 6 8.8 9 11 14 9.2" {...stroke} strokeWidth={0.9} opacity={0.5} /></Svg>,
  audio: () => <Svg><path d="M3.4 12.6V4.2l2.4 1.4V6.6c1.6-1.8 4-2.8 6-2.8V12.4h-8.4Z" {...stroke} /><path d="M11.8 6.4v6" {...stroke} opacity={0.6} /></Svg>,
  move: () => <Svg><path d="M8 1.4v13.2M1.4 8h13.2" {...stroke} strokeWidth={1.2} /><path d="M8 1.4 6.8 3.4h2.4ZM8 14.6l-1.2-2h2.4ZM1.4 8l2-1.2v2.4ZM14.6 8l-2-1.2v2.4Z" fill="currentColor" /></Svg>,
  rotate: () => (
    <Svg>
      <path d="M12.8 9.6A5.2 5.2 0 1 1 8 2.8" {...stroke} />
      <path d="M8 0.9 10.6 2.8 8 4.7Z" fill="currentColor" />
      <circle cx="8" cy="8" r="1.4" {...stroke} strokeWidth={1} />
    </Svg>
  ),
  scale: () => <Svg><rect x="2.4" y="2.4" width="5.2" height="5.2" {...stroke} /><path d="M11.2 8.6 8.6 13.8h5.2" {...stroke} /><path d="M9.6 9.6 11.2 12" {...stroke} strokeWidth={1} opacity={0.5} /></Svg>,
  rect: () => <Svg><rect x="2.4" y="4.2" width="11.2" height="7.6" {...stroke} /><path d="M2.4 4.2h3M10.6 11.8h3" {...stroke} strokeWidth={1} opacity={0.5} /></Svg>,
  transform: () => <Svg><path d="M4 12 12 4" {...stroke} /><path d="M2.2 14 6.6 9.6M9.4 6.4 13.8 2" {...stroke} strokeWidth={1} opacity={0.6} /><circle cx="4" cy="12" r="1.8" {...stroke} /><circle cx="12" cy="4" r="1.8" {...stroke} /></Svg>,
  view: () => <Svg><path d="M2.2 7.2 7.6 3.4 8.4 8.6 4.2 12.6 2.2 7.2Z" {...stroke} /><path d="M8.4 8.6 13.8 10.2 12.6 13.4 4.2 12.6Z" {...stroke} /><circle cx="7.4" cy="8.4" r="0.9" fill="currentColor" /></Svg>,
  shaded: () => <Svg><circle cx="8" cy="8" r="5.4" fill="url(#g)" /><defs><radialGradient id="g" cx="35%" cy="30%"><stop offset="0" stopColor="#eee" /><stop offset="0.55" stopColor="#9aa" /><stop offset="1" stopColor="#334" /></radialGradient></defs><circle cx="8" cy="8" r="5.4" {...stroke} strokeWidth={0.8} opacity={0.5} /></Svg>,
  wireframe: () => <Svg><path d="M8 1.8 13.6 4.6v7L8 14.2 2.4 11.4V4.6Z" {...stroke} /><path d="M8 1.8 13.6 4.6L8 7.4 2.4 4.6ZM8 7.4v6.8M2.4 11.4 8 7.4l5.6 4" {...stroke} strokeWidth={0.8} opacity={0.55} /></Svg>,
  twod: () => <Svg><path d="M2.4 3.4h11.2v9.2H2.4Z" {...stroke} /><path d="M5 6.4h5.4v3.4H5Z" {...stroke} strokeWidth={1} opacity={0.6} /></Svg>,
  sun: () => <Svg><circle cx="8" cy="8" r="2.8" fill="currentColor" /><path d="M8 1.6v1.4M8 13v1.4M1.6 8h1.4M13 8h1.4M3.6 3.6l1.1 1.1M11.3 11.3l1.1 1.1M12.4 3.6 11.3 4.7M4.7 11.3 3.6 12.4" {...stroke} strokeWidth={0.9} /></Svg>,
  speaker: () => <Svg><path d="M3 4.4h2.6v7.2H3Z" {...stroke} /><path d="M5.6 6 11.4 3v10l-5.8-3Z" fill="currentColor" opacity={0.35} /><path d="M5.6 6 11.4 3v10l-5.8-3Z" {...stroke} /></Svg>,
  gizmo: () => <Svg><circle cx="8" cy="8" r="5.2" {...stroke} strokeDasharray="2 2" /><path d="M8 8v-5M8 8l4 3M8 8 4.4 12.6" {...stroke} /></Svg>,
  grid: () => <Svg><path d="M1.6 4.4h12.8M1.6 8h12.8M1.6 11.6h12.8M4.4 1.6v12.8M8 1.6v12.8M11.6 1.6v12.8" {...stroke} strokeWidth={0.9} /></Svg>,
  snap: () => <Svg><path d="M2.2 8.4 8 2.6l5.8 5.8-3.4 3.4-3.6-0.4-3.6-3Z" {...stroke} /><path d="M6.2 6.4 9.6 9.8" {...stroke} strokeWidth={1} /></Svg>,
  ortho: () => <Svg><path d="M2.4 2.6h11v10.8H2.4Z" {...stroke} /><path d="M2.4 2.6 13.4 2.6 8 8 2.4 8Z" {...stroke} opacity={0.55} /><path d="M8 8v5.4M2.4 8h11" {...stroke} strokeWidth={1} opacity={0.5} /></Svg>,
  info: () => <Svg><circle cx="8" cy="8" r="6.2" fill="currentColor" opacity={0.95} /><path d="M8 5v1.5M8 8.4v2.8" stroke="#fff" strokeWidth={1.6} strokeLinecap="round" /><circle cx="8" cy="7.4" r="0.8" fill="#fff" /></Svg>,
  warn: () => <Svg><path d="M8 1.4 14.6 13H1.4Z" fill="currentColor" /><path d="M8 5.4v1.4M8 8.4v2.2" stroke="#1b1b1b" strokeWidth={1.6} strokeLinecap="round" /><circle cx="8" cy="7.6" r="0.75" fill="#1b1b1b" /></Svg>,
  error: () => <Svg><circle cx="8" cy="8" r="6.2" fill="currentColor" /><path d="M5.2 5.2 10.8 10.8M10.8 5.2 5.2 10.8" stroke="#1b1b1b" strokeWidth={1.7} strokeLinecap="round" /></Svg>,
  chevron: () => <Svg><path d="M5.6 3.4 10.4 8 5.6 12.6Z" fill="currentColor" /></Svg>,
  caretDown: () => <Svg><path d="M3.6 6h8.8L8 11Z" fill="currentColor" /></Svg>,
  caretRight: () => <Svg><path d="M6 3.6h1.6L11 8l-3.4 4.4H6Z" fill="currentColor" opacity={0.8} /></Svg>,
  caretUp: () => <Svg><path d="M3.6 10h8.8L8 5Z" fill="currentColor" /></Svg>,
  plus: () => <Svg><path d="M8 2.6v10.8M2.6 8h10.8" {...stroke} strokeWidth={1.5} /></Svg>,
  minus: () => <Svg><path d="M2.6 8h10.8" {...stroke} strokeWidth={1.5} /></Svg>,
  close: () => <Svg><path d="M4 4 12 12M12 4 4 12" {...stroke} strokeWidth={1.3} /></Svg>,
  dock: () => <Svg><path d="M2.4 3.4h11.2v9.2H2.4Z" {...stroke} /><path d="M8 2.6v3.2" {...stroke} strokeWidth={1.6} /></Svg>,
  detach: () => <Svg><rect x="1.8" y="4.4" width="8" height="7.2" {...stroke} /><path d="M11 2.4 13.8 2.4M12.4 2.4v3.6M14.8 6.4h-3.4M11.8 6.4 10 11.8" {...stroke} strokeWidth={1.1} /></Svg>,
  dots: () => <Svg><circle cx="8" cy="3" r="1.1" fill="currentColor" /><circle cx="8" cy="8" r="1.1" fill="currentColor" /><circle cx="8" cy="13" r="1.1" fill="currentColor" /></Svg>,
  dotsH: () => <Svg><circle cx="3" cy="8" r="1.1" fill="currentColor" /><circle cx="8" cy="8" r="1.1" fill="currentColor" /><circle cx="13" cy="8" r="1.1" fill="currentColor" /></Svg>,
  gear: () => <Svg><circle cx="8" cy="8" r="3.4" {...stroke} /><path d="M8 1.8v1.8M8 12.4v1.8M1.8 8h1.8M12.4 8h1.8" {...stroke} strokeWidth={1.6} /><circle cx="8" cy="8" r="1.1" fill="currentColor" /></Svg>,
  keyboard: () => <Svg><rect x="1.6" y="4.4" width="12.8" height="7.2" rx="1" {...stroke} /><path d="M3.4 6.4h1.2M6.4 6.4h1.2M9.4 6.4h1.2M5 9.4h1.2M8 9.4h1.2M11 9.4h1.2" fill="currentColor" /></Svg>,
  help: () => <Svg><circle cx="8" cy="8" r="6" {...stroke} /><path d="M6.2 6.4c0.6-0.6 2.4-0.6 2.6 1.2 0 1-1.2 1.4-2 1.4" {...stroke} /><path d="M8 9.4v2.2" {...stroke} /><circle cx="8" cy="9.2" r="0.9" fill="currentColor" /></Svg>,
  picker: () => <Svg><circle cx="8" cy="8" r="3.6" {...stroke} /><path d="M8 1.6v3M8 11.4v3M1.6 8h3M11.4 8h3" {...stroke} strokeWidth={1.2} /></Svg>,
  pickerFill: () => <Svg><circle cx="8" cy="8" r="4.4" fill="currentColor" /><circle cx="8" cy="8" r="2" fill="#fff" opacity={0.6} /></Svg>,
  lock: () => <Svg><rect x="3.4" y="6.4" width="9.2" height="7.2" rx="1.2" {...stroke} /><path d="M5.8 6.4c0-2.4 0.8-4.6 2.2-4.6s2.2 2.2 2.2 4.6" {...stroke} /></Svg>,
  warningPause: () => <Svg><path d="M5 2 11.6 8 5 14Z" fill="currentColor" opacity={0.5} /><rect x="12.6" y="2" width="2.4" height="12" fill="currentColor" /></Svg>,
  collapse: () => <Svg><path d="M3.4 5 7.6 8 3.4 11ZM9 5h3.8v6H9Z" {...stroke} strokeWidth={1.1} /></Svg>,
  filter: () => <Svg><path d="M2.4 4h11.2M4 8h8M5.6 12h4.8" {...stroke} strokeWidth={1.3} /></Svg>,
  gridView: () => <Svg><rect x="2" y="2" width="5" height="5" {...stroke} /><rect x="9" y="2" width="5" height="5" {...stroke} /><rect x="2" y="9" width="5" height="5" {...stroke} /><rect x="9" y="9" width="5" height="5" {...stroke} /></Svg>,
  sort: () => <Svg><path d="M4 3v10M4 3h3.4M8.4 6.4h3.4M12.6 9.8h1.4" {...stroke} strokeWidth={1.2} /><path d="M2 12.6h12" {...stroke} strokeWidth={1} opacity={0.6} /></Svg>,
}

export const iconNames = Object.keys(ICONS)

export function Ico({ name, size = 16, className = '', style }) {
  const fn = ICONS[name] || ICONS.info
  return (
    <span
      className={`ico ${className}`}
      style={{ display: 'inline-flex', alignItems: 'center', justifyContent: 'center', width: size, height: size, flex: 'none', ...style }}
    >
      {fn()}
    </span>
  )
}

export default Ico
