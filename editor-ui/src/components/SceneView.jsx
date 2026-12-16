import React, { useCallback, useEffect, useMemo, useRef, useState } from 'react'
import { Ico } from '../icons.jsx'
import { SCENE_NAME } from '../data/scene.js'

// ---------------------------------------------------------------------------
// Scene viewport: perspective 3D grid, wireframe objects and an interactive
// XYZ orientation gizmo. Drag = orbit, wheel = zoom, single click = pick the
// nearest visible object. Everything is drawn on a 2D canvas from the object
// list (no WebGL needed in the editor shell).
// ---------------------------------------------------------------------------

const TARGET = [0, 1.2, 2]
const DEFAULT_YAW = 0.62
const DEFAULT_PITCH = 0.42

function makeProjection(width, height, yaw, pitch, dist) {
  const cp = Math.cos(pitch)
  const sp = Math.sin(pitch)
  const eye = [
    TARGET[0] + dist * Math.sin(yaw) * cp,
    TARGET[1] + dist * sp,
    TARGET[2] + dist * Math.cos(yaw) * cp,
  ]
  const forward = [TARGET[0] - eye[0], TARGET[1] - eye[1], TARGET[2] - eye[2]]
  const fl = Math.hypot(...forward) || 1
  forward[0] /= fl
  forward[1] /= fl
  forward[2] /= fl
  const upWorld = [0, 1, 0]
  let right = [
    forward[1] * upWorld[2] - forward[2] * upWorld[1],
    forward[2] * upWorld[0] - forward[0] * upWorld[2],
    forward[0] * upWorld[1] - forward[1] * upWorld[0],
  ]
  const rl = Math.hypot(...right) || 1
  right = right.map((v) => v / rl)
  const up = [
    right[1] * forward[2] - right[2] * forward[1],
    right[2] * forward[0] - right[0] * forward[2],
    right[0] * forward[1] - right[1] * forward[0],
  ]
  const focal = height * 1.05
  const project = (p) => {
    const rx = p[0] - eye[0]
    const ry = p[1] - eye[1]
    const rz = p[2] - eye[2]
    const cx = rx * right[0] + ry * right[1] + rz * right[2]
    const cy = rx * up[0] + ry * up[1] + rz * up[2]
    const cz = rx * forward[0] + ry * forward[1] + rz * forward[2]
    if (cz <= 0.08) return null
    return { x: width / 2 + (cx * focal) / cz, y: height / 2 - (cy * focal) / cz, z: cz }
  }
  return { project, eye, right, up, forward }
}

function boxCorners(center, size) {
  const [x, y, z] = center
  const [sx, sy, sz] = size
  const hx = sx / 2
  const hy = sy / 2
  const hz = sz / 2
  return [
    [x - hx, y - hy, z - hz],
    [x + hx, y - hy, z - hz],
    [x + hx, y - hy, z + hz],
    [x - hx, y - hy, z + hz],
    [x - hx, y + hy, z - hz],
    [x + hx, y + hy, z - hz],
    [x + hx, y + hy, z + hz],
    [x - hx, y + hy, z + hz],
  ]
}

const BOX_EDGES = [
  [0, 1],
  [1, 2],
  [2, 3],
  [3, 0],
  [4, 5],
  [5, 6],
  [6, 7],
  [7, 4],
  [0, 4],
  [1, 5],
  [2, 6],
  [3, 7],
]

function visualBox(o) {
  const t = o.transform || { pos: [0, 0, 0], scale: [1, 1, 1] }
  const scale = t.scale || [1, 1, 1]
  if (o.icon === 'terrain') return { center: [t.pos[0], 0.02, t.pos[2]], size: [Math.min(scale[0], 14), 0.08, Math.min(scale[2], 14)] }
  if (o.icon === 'water') return { center: [t.pos[0], 0.06, t.pos[2]], size: [Math.min(scale[0], 8), 0.08, Math.min(scale[2], 8)] }
  if (o.icon === 'folder') return null
  if (o.icon === 'camera' || o.icon === 'light') return { center: [t.pos[0], t.pos[1] + 0.3, t.pos[2]], size: [0.55, 0.55, 0.55] }
  return {
    center: [t.pos[0], t.pos[1] + Math.max(scale[1], 0.4) / 2, t.pos[2]],
    size: [Math.max(scale[0], 0.5), Math.max(scale[1], 0.5), Math.max(scale[2], 0.5)],
  }
}

export default function SceneView({
  objects,
  selectedId,
  onSelect,
  tool,
  onTool,
  hidden,
  pickable,
  playing,
}) {
  const wrapRef = useRef(null)
  const canvasRef = useRef(null)
  const [size, setSize] = useState({ w: 800, h: 420 })
  const [yaw, setYaw] = useState(DEFAULT_YAW)
  const [pitch, setPitch] = useState(DEFAULT_PITCH)
  const [dist, setDist] = useState(19)
  const [viewMode, setViewMode] = useState('Shaded')
  const [twoD, setTwoD] = useState(false)
  const [lighting, setLighting] = useState(true)
  const [audioOn, setAudioOn] = useState(false)
  const [gizmos, setGizmos] = useState(true)
  const [orbiting, setOrbiting] = useState(false)
  const [openMenu, setOpenMenu] = useState(null)
  const dragRef = useRef(null)
  const lastObjectsRef = useRef(objects)
  lastObjectsRef.current = objects

  // Resize observer keeps the canvas backing store crisp.
  useEffect(() => {
    const el = wrapRef.current
    if (!el) return undefined
    const update = () => {
      const r = el.getBoundingClientRect()
      setSize({ w: Math.max(100, Math.round(r.width)), h: Math.max(100, Math.round(r.height)) })
    }
    update()
    const ro = new ResizeObserver(update)
    ro.observe(el)
    return () => ro.disconnect()
  }, [])

  // Orbit / pick via pointer events on the canvas.
  useEffect(() => {
    const canvas = canvasRef.current
    if (!canvas) return undefined
    const onDown = (e) => {
      if (e.button !== 0) return
      dragRef.current = { x: e.clientX, y: e.clientY, yaw, pitch, moved: false }
      canvas.setPointerCapture?.(e.pointerId)
    }
    const onMove = (e) => {
      const d = dragRef.current
      if (!d) return
      const dx = e.clientX - d.x
      const dy = e.clientY - d.y
      if (!d.moved && Math.hypot(dx, dy) > 3) {
        d.moved = true
        setOrbiting(true)
      }
      if (d.moved) {
        setYaw(d.yaw - dx * 0.006)
        setPitch(Math.max(-0.05, Math.min(1.45, d.pitch + dy * 0.005)))
      }
    }
    const onUp = (e) => {
      const d = dragRef.current
      dragRef.current = null
      setOrbiting(false)
      if (!d || d.moved) return
      // click-to-pick: closest projected box centre within 26 px
      const rect = canvas.getBoundingClientRect()
      const px = e.clientX - rect.left
      const py = e.clientY - rect.top
      const proj = makeProjection(size.w, size.h, yaw, pitch, dist)
      let best = null
      for (const o of lastObjectsRef.current) {
        if (o.kind === 'scene' || hidden.has(o.id)) continue
        const vb = visualBox(o)
        if (!vb) continue
        const p = proj.project(vb.center)
        if (!p) continue
        const d2 = Math.hypot(p.x - px, p.y - py)
        if (d2 < 30 && (!best || d2 < best.d2)) best = { id: o.id, d2 }
      }
      if (best) onSelect(best.id)
    }
    const onWheel = (e) => {
      e.preventDefault()
      setDist((v) => Math.max(6, Math.min(48, v + Math.sign(e.deltaY) * 1.4)))
    }
    canvas.addEventListener('pointerdown', onDown)
    canvas.addEventListener('pointermove', onMove)
    canvas.addEventListener('pointerup', onUp)
    canvas.addEventListener('pointercancel', onUp)
    canvas.addEventListener('wheel', onWheel, { passive: false })
    return () => {
      canvas.removeEventListener('pointerdown', onDown)
      canvas.removeEventListener('pointermove', onMove)
      canvas.removeEventListener('pointerup', onUp)
      canvas.removeEventListener('pointercancel', onUp)
      canvas.removeEventListener('wheel', onWheel)
    }
  }, [yaw, pitch, dist, size.w, size.h, hidden, onSelect])

  // ---- draw loop ----------------------------------------------------------
  useEffect(() => {
    const canvas = canvasRef.current
    if (!canvas) return
    const dpr = window.devicePixelRatio || 1
    canvas.width = Math.round(size.w * dpr)
    canvas.height = Math.round(size.h * dpr)
    const ctx = canvas.getContext('2d')
    if (!ctx) return
    ctx.setTransform(dpr, 0, 0, dpr, 0, 0)
    const W = size.w
    const H = size.h
    ctx.clearRect(0, 0, W, H)

    if (twoD) {
      // Orthographic XY view (2D toggle): flat grid + top-down squares.
      ctx.fillStyle = '#2a2e33'
      ctx.fillRect(0, 0, W, H)
      const cell = 24
      ctx.strokeStyle = 'rgba(255,255,255,0.055)'
      ctx.lineWidth = 1
      for (let x = (W / 2) % cell; x < W; x += cell) {
        ctx.beginPath()
        ctx.moveTo(x + 0.5, 0)
        ctx.lineTo(x + 0.5, H)
        ctx.stroke()
      }
      for (let y = (H / 2) % cell; y < H; y += cell) {
        ctx.beginPath()
        ctx.moveTo(0, y + 0.5)
        ctx.lineTo(W, y + 0.5)
        ctx.stroke()
      }
      ctx.strokeStyle = 'rgba(200,80,80,0.55)'
      ctx.beginPath()
      ctx.moveTo(0, H / 2 + 0.5)
      ctx.lineTo(W, H / 2 + 0.5)
      ctx.stroke()
      ctx.strokeStyle = 'rgba(90,200,110,0.55)'
      ctx.beginPath()
      ctx.moveTo(W / 2 + 0.5, 0)
      ctx.lineTo(W / 2 + 0.5, H)
      ctx.stroke()
      const scale = 14
      for (const o of objects) {
        if (o.kind === 'scene' || hidden.has(o.id) || o.icon === 'folder') continue
        const t = o.transform || { pos: [0, 0], scale: [1, 1] }
        const vb = visualBox(o)
        if (!vb) continue
        const cx = W / 2 + vb.center[0] * scale
        const cy = H / 2 - vb.center[2] * scale
        const bw = Math.max(6, vb.size[0] * scale)
        const bh = Math.max(6, vb.size[2] * scale)
        const sel = o.id === selectedId
        ctx.fillStyle = sel ? 'rgba(60,130,200,0.35)' : 'rgba(165,170,176,0.16)'
        ctx.strokeStyle = sel ? '#65a9e8' : '#aab0b6'
        ctx.lineWidth = sel ? 1.6 : 1
        ctx.fillRect(cx - bw / 2, cy - bh / 2, bw, bh)
        ctx.strokeRect(cx - bw / 2, cy - bh / 2, bw, bh)
        if (gizmos && bw > 14) {
          ctx.fillStyle = sel ? '#d9ecff' : '#c2c7cc'
          ctx.font = '10px "Segoe UI", sans-serif'
          ctx.fillText(o.name, cx - bw / 2 + 3, cy - bh / 2 + 14)
        }
      }
      return
    }

    // Background gradient (darker at the bottom, like the scene skybox).
    const bg = ctx.createLinearGradient(0, 0, 0, H)
    bg.addColorStop(0, '#353a40')
    bg.addColorStop(0.55, '#2c3036')
    bg.addColorStop(1, '#202327')
    ctx.fillStyle = bg
    ctx.fillRect(0, 0, W, H)

    const proj = makeProjection(W, H, yaw, pitch, dist)
    const horizon = Math.max(0.1, H * 0.44)

    // Ground grid y = 0.
    const half = 14
    ctx.lineWidth = 1
    for (let i = -half; i <= half; i++) {
      const major = i % 5 === 0
      ctx.strokeStyle = major ? 'rgba(190,198,206,0.22)' : 'rgba(160,168,176,0.10)'
      const a1 = proj.project([i, 0, -half])
      const a2 = proj.project([i, 0, half])
      if (a1 && a2) {
        ctx.beginPath()
        ctx.moveTo(a1.x, a1.y)
        ctx.lineTo(a2.x, a2.y)
        ctx.stroke()
      }
      const b1 = proj.project([-half, 0, i])
      const b2 = proj.project([half, 0, i])
      if (b1 && b2) {
        ctx.beginPath()
        ctx.moveTo(b1.x, b1.y)
        ctx.lineTo(b2.x, b2.y)
        ctx.stroke()
      }
    }
    // World axes X (red) and Z (blue).
    const ax1 = proj.project([0, 0.02, 0])
    const ax2 = proj.project([6, 0.02, 0])
    const az2 = proj.project([0, 0.02, 6])
    if (ax1 && ax2) {
      ctx.strokeStyle = 'rgba(220,85,80,0.8)'
      ctx.beginPath()
      ctx.moveTo(ax1.x, ax1.y)
      ctx.lineTo(ax2.x, ax2.y)
      ctx.stroke()
    }
    if (ax1 && az2) {
      ctx.strokeStyle = 'rgba(85,140,230,0.8)'
      ctx.beginPath()
      ctx.moveTo(ax1.x, ax1.y)
      ctx.lineTo(az2.x, az2.y)
      ctx.stroke()
    }

    // Visible objects, far to near.
    const drawables = []
    for (const o of objects) {
      if (o.kind === 'scene' || hidden.has(o.id)) continue
      const vb = visualBox(o)
      if (!vb) continue
      const p = proj.project(vb.center)
      if (!p) continue
      drawables.push({ o, vb, depth: p.z })
    }
    drawables.sort((a, b) => b.depth - a.depth)
    const labels = []

    for (const { o, vb } of drawables) {
      const corners = boxCorners(vb.center, vb.size).map(proj.project)
      if (corners.some((c) => !c)) continue
      const sel = o.id === selectedId
      if (viewMode === 'Shaded' || sel) {
        // faint volume fill helps read overlapping shapes
        ctx.fillStyle = sel ? 'rgba(56,124,190,0.20)' : 'rgba(180,188,196,0.06)'
        const order = [0, 1, 2, 3, 7, 6, 5, 4]
        ctx.beginPath()
        order.forEach((idx, k) => {
          const c = corners[idx]
          if (k === 0) ctx.moveTo(c.x, c.y)
          else ctx.lineTo(c.x, c.y)
        })
        ctx.closePath()
        ctx.fill()
      }
      ctx.strokeStyle = sel ? '#69aef0' : viewMode === 'Wireframe' ? 'rgba(200,208,216,0.85)' : 'rgba(178,186,194,0.72)'
      ctx.lineWidth = sel ? 1.8 : 1
      for (const [a, b] of BOX_EDGES) {
        ctx.beginPath()
        ctx.moveTo(corners[a].x, corners[a].y)
        ctx.lineTo(corners[b].x, corners[b].y)
        ctx.stroke()
      }
      if (gizmos) {
        const top = corners[4].y < corners[0].y ? corners[4] : corners[0]
        labels.push({ name: o.name, x: top.x + 4, y: top.y - 4, sel })
      }
    }

    // Labels are drawn after all boxes so nothing paints over them. If a label
    // would land on an earlier one (parent/child at the same spot), nudge it up
    // by one line at a time until the text has clear space.
    ctx.font = '11px "Segoe UI", sans-serif'
    ctx.textBaseline = 'alphabetic'
    const placed = []
    for (const lb of labels) {
      const w = ctx.measureText(lb.name).width
      let y = lb.y
      for (let tries = 0; tries < 8; tries++) {
        const hit = placed.some((r) => Math.abs(r.y - y) < 12 && lb.x < r.x + r.w + 4 && lb.x + w + 4 > r.x)
        if (!hit) break
        y -= 12
      }
      placed.push({ x: lb.x, y, w })
      ctx.fillStyle = 'rgba(12,14,16,0.55)'
      ctx.fillText(lb.name, lb.x + 0.6, y + 0.6)
      ctx.fillStyle = lb.sel ? '#dcecff' : 'rgba(215,220,226,0.9)'
      ctx.fillText(lb.name, lb.x, y)
    }

    // Soft horizon shading.
    const shade = ctx.createLinearGradient(0, horizon * 0.4, 0, horizon)
    shade.addColorStop(0, 'rgba(0,0,0,0)')
    shade.addColorStop(1, 'rgba(15,18,22,0.16)')
    ctx.fillStyle = shade
    ctx.fillRect(0, 0, W, horizon)
  }, [objects, selectedId, hidden, pickable, viewMode, twoD, lighting, gizmos, yaw, pitch, dist, size.w, size.h])

  // ---- orientation gizmo (SVG, same camera basis) -------------------------
  const gizmo = useMemo(() => {
    const R = 26
    const cp = Math.cos(pitch)
    const sp = Math.sin(pitch)
    const eye = [TARGET[0] + dist * Math.sin(yaw) * cp, TARGET[1] + dist * sp, TARGET[2] + dist * Math.cos(yaw) * cp]
    const f = [TARGET[0] - eye[0], TARGET[1] - eye[1], TARGET[2] - eye[2]]
    const fl = Math.hypot(...f) || 1
    f[0] /= fl
    f[1] /= fl
    f[2] /= fl
    let right = [f[1] * 0 - f[2] * 1, f[2] * 0 - f[0] * 0, f[0] * 1 - f[1] * 0]
    const rl = Math.hypot(...right) || 1
    right = right.map((v) => v / rl)
    const up = [right[1] * f[2] - right[2] * f[1], right[2] * f[0] - right[0] * f[2], right[0] * f[1] - right[1] * f[0]]
    const axes = [
      { name: 'X', color: '#e0564f', v: [1, 0, 0] },
      { name: 'Y', color: '#7ac25a', v: [0, 1, 0] },
      { name: 'Z', color: '#4f8fe0', v: [0, 0, 1] },
    ]
    return axes
      .map((a) => {
        const cx = a.v[0] * right[0] + a.v[1] * right[1] + a.v[2] * right[2]
        const cy = a.v[0] * up[0] + a.v[1] * up[1] + a.v[2] * up[2]
        const cz = a.v[0] * f[0] + a.v[1] * f[1] + a.v[2] * f[2]
        return { ...a, x: cx * R, y: -cy * R, behind: cz < 0 }
      })
      .sort((a, b) => Number(a.behind) - Number(b.behind))
  }, [yaw, pitch, dist])

  const tools = [
    { id: 'view', icon: 'view', tip: 'View Tool (Q)' },
    { id: 'move', icon: 'move', tip: 'Move Tool (W)' },
    { id: 'rotate', icon: 'rotate', tip: 'Rotate Tool (E)' },
    { id: 'scale', icon: 'scale', tip: 'Scale Tool (R)' },
    { id: 'rect', icon: 'rect', tip: 'Rect Tool (T)' },
    { id: 'transform', icon: 'transform', tip: 'Transform Tool (Y)' },
  ]

  const selObj = objects.find((o) => o.id === selectedId)

  return (
    <>
      <div className="viewport-bar">
        <button
          type="button"
          className="tb-btn"
          data-scene-menu="shading"
          onClick={() => setViewMode(viewMode === 'Shaded' ? 'Wireframe' : 'Shaded')}
          title="Draw mode"
        >
          <Ico name="shaded" size={13} />
          <span>{viewMode}</span>
          <Ico name="caretDown" size={9} />
        </button>
        <button type="button" className={`icon-btn ${twoD ? 'on' : ''}`} onClick={() => setTwoD((v) => !v)} title="2D view" aria-label="Toggle 2D view">
          <Ico name="twod" size={14} />
        </button>
        <button type="button" className={`icon-btn ${lighting ? 'on' : ''}`} onClick={() => setLighting((v) => !v)} title="Scene lighting" aria-label="Toggle lighting">
          <Ico name="sun" size={14} />
        </button>
        <button type="button" className={`icon-btn ${audioOn ? 'on' : ''}`} onClick={() => setAudioOn((v) => !v)} title="Audio preview" aria-label="Toggle audio preview">
          <Ico name="speaker" size={14} />
        </button>
        <button type="button" className={`icon-btn ${gizmos ? 'on' : ''}`} onClick={() => setGizmos((v) => !v)} title="Gizmos and labels" aria-label="Toggle gizmos">
          <Ico name="gizmo" size={14} />
        </button>
        <div className="tb-sep" />
        <button type="button" className="tb-btn" title="Scene camera" onClick={() => { setYaw(DEFAULT_YAW); setPitch(DEFAULT_PITCH); setDist(19) }}>
          <Ico name="camera" size={13} />
          <span>Scene</span>
        </button>
        <div style={{ marginLeft: 'auto', display: 'flex', alignItems: 'center', gap: 4 }}>
          {playing && (
            <span className="chip" style={{ background: 'rgba(30,58,82,0.9)', color: '#bcdcff', height: 17 }}>
              {tool.toUpperCase()}
            </span>
          )}
          <span style={{ color: '#8f8f8f', fontSize: 10.5, paddingRight: 3 }}>Tools: {tool}</span>
        </div>
      </div>

      <div className="scene-wrap" ref={wrapRef}>
        <canvas
          ref={canvasRef}
          className={`scene-canvas ${orbiting ? 'orbiting' : ''}`}
          style={{ width: size.w, height: size.h }}
          aria-label="Scene viewport"
        />

        <div className="scene-tools" role="toolbar" aria-label="Scene tools">
          {tools.map((t, idx) => (
            <React.Fragment key={t.id}>
              {idx === 1 && <div className="sep" />}
              <button
                type="button"
                className={`scene-tool-btn ${tool === t.id ? 'active' : ''}`}
                title={t.tip}
                aria-label={t.tip}
                onClick={() => onTool(t.id)}
              >
                <Ico name={t.icon} size={15} />
              </button>
            </React.Fragment>
          ))}
        </div>

        <div className="scene-overlay-info">
          {playing && <span className="chip" style={{ color: '#ffd27a' }}>Play Mode active</span>}
          <span className="chip">
            <Ico name="grid" size={11} /> {SCENE_NAME}
          </span>
        </div>

        <div className="gizmo" aria-label="Orientation gizmo">
          <svg width="76" height="76" viewBox="0 0 76 76">
            <circle cx="38" cy="38" r="30" fill="rgba(24,24,24,0.35)" stroke="rgba(0,0,0,0.35)" strokeWidth="1" />
            {gizmo.map((a) => (
              <g key={a.name} opacity={a.behind ? 0.45 : 1}>
                <line x1="38" y1="38" x2={38 + a.x} y2={38 + a.y} stroke={a.color} strokeWidth="2.4" strokeLinecap="round" />
                <circle cx={38 + a.x} cy={38 + a.y} r="7.4" fill={a.color} stroke="rgba(0,0,0,0.45)" strokeWidth="1" />
                <text x={38 + a.x} y={38 + a.y + 3.4} textAnchor="middle" fontSize="9" fontWeight="700" fill="#fff" fontFamily="Segoe UI, sans-serif">
                  {a.name}
                </text>
              </g>
            ))}
            <circle cx="38" cy="38" r="2.4" fill="#e6e6e6" />
          </svg>
          <span style={{ fontSize: 10, color: '#bcbcbc', textShadow: '0 1px 2px #000', marginTop: -2 }}>
            {twoD ? 'Iso' : 'Persp'}
          </span>
        </div>
      </div>
    </>
  )
}
