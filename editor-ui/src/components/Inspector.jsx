import React, { useEffect, useRef, useState } from 'react'
import { Ico } from '../icons.jsx'
import { LAYERS, TAGS } from '../data/scene.js'

const COMP_ICON = {
  Transform: 'transform',
  'Rect Transform': 'rect',
  Camera: 'camera',
  Light: 'light',
  'Mesh Renderer': 'mesh',
  Terrain: 'terrain',
  Text: 'hud',
  Canvas: 'canvas',
  'Canvas Scaler': 'scale',
  'Audio Listener': 'speaker',
  'Audio Source': 'speaker',
  'Mesh Filter': 'mesh',
  'Box Collider': 'rect',
  Rigidbody: 'gizmo',
}

const ADDABLE = ['Mesh Renderer', 'Mesh Filter', 'Box Collider', 'Rigidbody', 'Audio Source', 'Camera', 'Light', 'PlayerController']

const DEFAULT_DATA = {
  'Mesh Renderer': { material: 'None (Material)', castShadows: 'On', receiveShadows: true, tree: 'New' },
  'Mesh Filter': { mesh: 'None (Mesh)' },
  'Box Collider': { isTrigger: false, center: [0, 0, 0], size: [1, 1, 1] },
  Rigidbody: { mass: 1, drag: 0, useGravity: true, isKinematic: false },
  'Audio Source': { clip: 'None (Audio Clip)', playOnAwake: true, loop: false, volume: 1 },
  Camera: { fov: 60, near: 0.3, far: 1000, depth: 0, clear: 'Skybox', color: '#2b3a4a' },
  Light: { intensity: 1, shadow: 'Soft Shadows', mode: 'Realtime', color: '#fff4e0' },
  PlayerController: { speed: 6, jump: 4.2, target: 'None (Transform)' },
}

export function defaultCompData(type) {
  return { ...(DEFAULT_DATA[type] || {}) }
}

function fmt(v) {
  const n = Number(v)
  if (!Number.isFinite(n)) return '0'
  const r = Math.round(n * 1000) / 1000
  return String(r)
}

// ---- building blocks -------------------------------------------------------
function UCheck({ checked, onChange, title, label }) {
  return (
    <button
      type="button"
      className={`u-check ${checked ? 'checked' : ''}`}
      title={title || label}
      aria-label={title || label}
      aria-pressed={checked}
      onClick={() => onChange(!checked)}
    >
      {label ? <span style={{ marginLeft: 18, fontSize: 11, color: '#cfcfcf', whiteSpace: 'nowrap' }}>{label}</span> : null}
    </button>
  )
}

function CheckField({ checked, onChange, label }) {
  return (
    <button
      type="button"
      style={{ display: 'inline-flex', alignItems: 'center', gap: 6, height: 20, fontSize: 11, color: '#cfcfcf' }}
      onClick={() => onChange(!checked)}
      role="checkbox"
      aria-checked={checked}
      aria-label={label}
    >
      <span className={`u-check ${checked ? 'checked' : ''}`} />
      <span>{label}</span>
    </button>
  )
}

function SelectBox({ value, options, onChange, title }) {
  const [open, setOpen] = useState(false)
  const [pos, setPos] = useState({ x: 0, y: 0 })
  const btnRef = useRef(null)

  useEffect(() => {
    if (!open) return undefined
    const close = (e) => {
      if (btnRef.current && btnRef.current.contains(e.target)) return
      if (e.target.closest && e.target.closest('.select-pop')) return
      setOpen(false)
    }
    const key = (e) => e.key === 'Escape' && setOpen(false)
    window.addEventListener('mousedown', close)
    window.addEventListener('keydown', key)
    return () => {
      window.removeEventListener('mousedown', close)
      window.removeEventListener('keydown', key)
    }
  }, [open])

  return (
    <>
      <button
        type="button"
        ref={btnRef}
        className="select-btn"
        title={title || value}
        onClick={() => {
          const r = btnRef.current.getBoundingClientRect()
          setPos({ x: Math.round(r.left), y: Math.round(r.bottom + 2), w: Math.round(r.width) })
          setOpen((v) => !v)
        }}
      >
        <span style={{ overflow: 'hidden', textOverflow: 'ellipsis', whiteSpace: 'nowrap' }}>{value}</span>
        <span className="select-caret">
          <Ico name="caretDown" size={9} />
        </span>
      </button>
      {open && (
        <div className="select-pop" style={{ left: pos.x, top: pos.y, minWidth: Math.max(90, pos.w) }}>
          {options.map((opt) => (
            <button
              key={opt}
              type="button"
              className={`select-item ${opt === value ? 'on' : ''}`}
              onClick={() => {
                onChange(opt)
                setOpen(false)
              }}
            >
              {opt}
            </button>
          ))}
        </div>
      )}
    </>
  )
}

function NumField({ value, onChange, ariaLabel }) {
  const [text, setText] = useState(fmt(value))
  const [focused, setFocused] = useState(false)
  useEffect(() => {
    if (!focused) setText(fmt(value))
  }, [value, focused])

  const commit = (raw) => {
    // allow simple arithmetic like "2+2" or "-0.5" typed into the field
    let v
    const trimmed = raw.trim().replace(',', '.')
    if (/^[-+*/0-9.() ]+$/.test(trimmed) && trimmed.length > 0) {
      try {
        // eslint-disable-next-line no-new-func
        v = Function(`"use strict"; return (${trimmed})`)()
      } catch {
        v = NaN
      }
    } else {
      v = parseFloat(trimmed)
    }
    if (Number.isFinite(v)) onChange(Math.round(v * 1000) / 1000)
    else setText(fmt(value))
  }

  return (
    <input
      className="num-input"
      value={text}
      aria-label={ariaLabel}
      onChange={(e) => setText(e.target.value)}
      onFocus={(e) => {
        setFocused(true)
        e.target.select()
      }}
      onBlur={(e) => {
        setFocused(false)
        commit(e.target.value)
      }}
      onKeyDown={(e) => {
        if (e.key === 'Enter') e.target.blur()
        if (e.key === 'Escape') {
          setText(fmt(value))
          e.target.blur()
        }
      }}
    />
  )
}

function ScrubField({ axis, value, onChange, color, step = 0.05, label }) {
  const [dragging, setDragging] = useState(false)
  const startRef = useRef(null)

  const begin = (e) => {
    if (e.button !== 0) return
    e.preventDefault()
    startRef.current = { x: e.clientX, value: Number(value) || 0 }
    setDragging(true)
    document.body.style.cursor = 'ew-resize'
    const move = (ev) => {
      const s = startRef.current
      if (!s) return
      const next = Math.round((s.value + (ev.clientX - s.x) * step) * 1000) / 1000
      onChange(next)
    }
    const up = () => {
      startRef.current = null
      setDragging(false)
      document.body.style.cursor = ''
      window.removeEventListener('mousemove', move)
      window.removeEventListener('mouseup', up)
    }
    window.addEventListener('mousemove', move)
    window.addEventListener('mouseup', up)
  }

  return (
    <div className="vec-cell">
      <span
        className={`scrub ${dragging ? 'dragging' : ''}`}
        style={color ? { color } : undefined}
        onMouseDown={begin}
        title={`Drag to scrub ${label || axis}`}
        role="slider"
        aria-label={`Scrub ${label || axis}`}
      >
        {axis}
      </span>
      <NumField value={value} onChange={onChange} ariaLabel={label || axis} />
    </div>
  )
}

function Vec3Row({ label, values, onChange }) {
  const axes = ['X', 'Y', 'Z']
  return (
    <div className="vec-row" style={{ paddingLeft: 2 }}>
      <span className="vec-label">{label}</span>
      <div className="vec-fields">
        {axes.map((a, i) => (
          <ScrubField key={a} axis={a} value={values[i]} onChange={(v) => onChange(i, v)} label={`${label} ${a}`} step={label === 'Scale' ? 0.02 : label === 'Rotation' ? 0.5 : 0.05} />
        ))}
      </div>
    </div>
  )
}

function PropRow({ label, children }) {
  return (
    <div className="prop-row">
      <span className="prop-label" title={label}>{label}</span>
      <div className="prop-control">{children}</div>
    </div>
  )
}

function ObjectField({ name, onPick, empty = false }) {
  return (
    <div className="object-field" title={name}>
      <span className="object-name" style={empty ? { fontStyle: 'italic', color: '#8f8f8f' } : undefined}>
        {name || 'None'}
      </span>
      <span className="picker-dot" onClick={onPick} title="Pick object">
        <Ico name="picker" size={10} />
      </span>
    </div>
  )
}

function ColorField({ color, onClick }) {
  return (
    <div className="color-field" onClick={onClick} title="Color (sample)">
      <span className="color-swatch" style={{ background: color }} />
      <span style={{ fontSize: 11, color: '#d8d8d8', overflow: 'hidden', textOverflow: 'ellipsis' }}>{color}</span>
    </div>
  )
}

function Slider({ value, min, max, step = 0.01, onChange }) {
  return (
    <div style={{ display: 'flex', alignItems: 'center', gap: 6, flex: 1, minWidth: 0 }}>
      <input type="range" className="u-range" min={min} max={max} step={step} value={value} onChange={(e) => onChange(parseFloat(e.target.value))} style={{ flex: 1 }} />
      <span style={{ width: 38, textAlign: 'right', fontSize: 11, color: '#d0d0d0' }}>{fmt(value)}</span>
    </div>
  )
}

// ---- component bodies ------------------------------------------------------
function TransformBody({ obj, onTransform }) {
  const t = obj.transform || { pos: [0, 0, 0], rot: [0, 0, 0], scale: [1, 1, 1] }
  return (
    <>
      <Vec3Row label="Position" values={t.pos} onChange={(i, v) => onTransform('pos', i, v)} />
      <Vec3Row label="Rotation" values={t.rot} onChange={(i, v) => onTransform('rot', i, v)} />
      <Vec3Row label="Scale" values={t.scale} onChange={(i, v) => onTransform('scale', i, v)} />
    </>
  )
}

function DataBody({ type, data, set }) {
  const d = data || {}
  switch (type) {
    case 'Camera':
      return (
        <>
          <PropRow label="Clear Flags">
            <SelectBox value={d.clear || 'Skybox'} options={['Skybox', 'Solid Color', 'Depth Only', 'Nothing']} onChange={(v) => set('clear', v)} />
          </PropRow>
          <PropRow label="Background">
            <ColorField color={d.color || '#2b3a4a'} />
          </PropRow>
          <PropRow label="Projection">
            <SelectBox value={'Perspective'} options={['Perspective', 'Orthographic']} onChange={() => {}} />
          </PropRow>
          <PropRow label="Field of View">
            <div style={{ display: 'flex', alignItems: 'center', gap: 6, flex: 1 }}>
              <input type="range" className="u-range" min="20" max="110" step="1" value={d.fov ?? 60} onChange={(e) => set('fov', parseFloat(e.target.value))} style={{ flex: 1 }} />
              <div style={{ width: 44 }}>
                <NumField value={d.fov ?? 60} onChange={(v) => set('fov', v)} ariaLabel="Field of View" />
              </div>
            </div>
          </PropRow>
          <PropRow label="Near / Far">
            <div style={{ display: 'grid', gridTemplateColumns: '1fr 1fr', gap: 4, flex: 1 }}>
              <NumField value={d.near ?? 0.3} onChange={(v) => set('near', v)} ariaLabel="Near clip plane" />
              <NumField value={d.far ?? 1000} onChange={(v) => set('far', v)} ariaLabel="Far clip plane" />
            </div>
          </PropRow>
          <PropRow label="Depth">
            <NumField value={d.depth ?? 0} onChange={(v) => set('depth', v)} ariaLabel="Camera depth" />
          </PropRow>
        </>
      )
    case 'Light':
      return (
        <>
          <PropRow label="Color">
            <ColorField color={d.color || '#fff4e0'} />
          </PropRow>
          <PropRow label="Mode">
            <SelectBox value={d.mode || 'Realtime'} options={['Realtime', 'Mixed', 'Baked']} onChange={(v) => set('mode', v)} />
          </PropRow>
          <PropRow label="Intensity">
            <Slider value={d.intensity ?? 1} min={0} max={4} onChange={(v) => set('intensity', v)} />
          </PropRow>
          <PropRow label="Shadow Type">
            <SelectBox value={d.shadow || 'Soft Shadows'} options={['No Shadows', 'Hard Shadows', 'Soft Shadows']} onChange={(v) => set('shadow', v)} />
          </PropRow>
        </>
      )
    case 'Mesh Renderer':
      return (
        <>
          <div style={{ display: 'flex', gap: 6, alignItems: 'flex-start' }}>
            <span className="prop-label" style={{ paddingTop: 4 }}>Materials</span>
            <div style={{ flex: 1, minWidth: 0 }}>
              <div className="materials-box">
                <div className="materials-head">
                  <span>1</span>
                  <span style={{ display: 'inline-flex', gap: 2 }}>
                    <Ico name="plus" size={11} />
                    <Ico name="minus" size={11} />
                  </span>
                </div>
                <div className="material-elem">
                  <span className="elem-tag">Element 0</span>
                  <ObjectField name={d.material || 'None (Material)'} empty={!d.material || d.material === 'None (Material)'} />
                  <span className="picker-dot" style={{ width: 14, height: 14 }}>
                    <Ico name="picker" size={9} />
                  </span>
                </div>
              </div>
            </div>
          </div>
          <PropRow label="Cast Shadows">
            <SelectBox value={d.castShadows || 'On'} options={['Off', 'On', 'Two Sided', 'Shadows Only']} onChange={(v) => set('castShadows', v)} />
          </PropRow>
          <div style={{ paddingLeft: 2 }}>
            <CheckField checked={d.receiveShadows !== false} onChange={(v) => set('receiveShadows', v)} label="Receive Shadows" />
          </div>
          <div className="comp-sub">
            <div className="comp-sub-head">
              <Ico name="caretDown" size={9} />
              <span>Tree &amp; Detail Objects</span>
            </div>
            <div style={{ paddingLeft: 2 }}>
              <CheckField checked={Boolean(d.tree && d.tree !== 'New')} onChange={(v) => set('tree', v ? 'Heightmap' : 'New')} label="Heightmap" />
            </div>
          </div>
        </>
      )
    case 'Terrain':
      return (
        <>
          <PropRow label="Material">
            <ObjectField name={d.material || 'None (Material)'} />
          </PropRow>
          <PropRow label="Detail Density">
            <Slider value={d.detail ?? 1} min={0} max={2} onChange={(v) => set('detail', v)} />
          </PropRow>
          <PropRow label="Tree Distance">
            <NumField value={50} onChange={() => {}} ariaLabel="Tree distance" />
          </PropRow>
          <div style={{ paddingLeft: 2 }}>
            <CheckField checked={d.trees !== false} onChange={(v) => set('trees', v)} label="Enable Tree Collection" />
          </div>
        </>
      )
    case 'PlayerController':
      return (
        <>
          <PropRow label="Speed">
            <NumField value={d.speed ?? 6} onChange={(v) => set('speed', v)} ariaLabel="Player speed" />
          </PropRow>
          <PropRow label="Jump Force">
            <NumField value={d.jump ?? 4.2} onChange={(v) => set('jump', v)} ariaLabel="Jump force" />
          </PropRow>
          <PropRow label="Target">
            <ObjectField name={d.target || 'None (Transform)'} empty={!d.target || d.target === 'None (Transform)'} />
          </PropRow>
        </>
      )
    case 'CameraFollow':
      return (
        <>
          <PropRow label="Target">
            <ObjectField name={d.target || 'None (Transform)'} />
          </PropRow>
          <PropRow label="Smoothing">
            <NumField value={d.smoothing ?? 8} onChange={(v) => set('smoothing', v)} ariaLabel="Camera smoothing" />
          </PropRow>
        </>
      )
    case 'Audio Listener':
      return <div style={{ padding: '4px 4px', color: '#9a9a9a', fontSize: 10.5 }}>Receives audio from any Audio Source in the scene. Only one listener can be active at a time.</div>
    case 'Audio Source':
      return (
        <>
          <PropRow label="Audio Clip">
            <ObjectField name={d.clip || 'None (Audio Clip)'} empty={!d.clip || d.clip.startsWith('None')} />
          </PropRow>
          <div style={{ paddingLeft: 2 }}>
            <CheckField checked={d.playOnAwake !== false} onChange={(v) => set('playOnAwake', v)} label="Play On Awake" />
          </div>
          <div style={{ paddingLeft: 2 }}>
            <CheckField checked={Boolean(d.loop)} onChange={(v) => set('loop', v)} label="Loop" />
          </div>
          <PropRow label="Volume">
            <Slider value={d.volume ?? 1} min={0} max={1} onChange={(v) => set('volume', v)} />
          </PropRow>
        </>
      )
    case 'Canvas':
      return (
        <>
          <PropRow label="Render Mode">
            <SelectBox value={d.renderMode || 'Screen Space - Overlay'} options={['Screen Space - Overlay', 'Screen Space - Camera', 'World Space']} onChange={(v) => set('renderMode', v)} />
          </PropRow>
          <div style={{ paddingLeft: 2 }}>
            <CheckField checked={Boolean(d.pixelPerfect)} onChange={(v) => set('pixelPerfect', v)} label="Pixel Perfect" />
          </div>
          <PropRow label="Sorting Order">
            <NumField value={d.sortingOrder ?? 0} onChange={(v) => set('sortingOrder', v)} ariaLabel="Sorting order" />
          </PropRow>
        </>
      )
    case 'Canvas Scaler':
      return (
        <>
          <PropRow label="UI Scale Mode">
            <SelectBox value={d.scaleMode || 'Scale With Screen Size'} options={['Constant Pixel Size', 'Scale With Screen Size', 'Constant Physical Size']} onChange={(v) => set('scaleMode', v)} />
          </PropRow>
          <PropRow label="Match">
            <Slider value={d.match ?? 0.5} min={0} max={1} onChange={(v) => set('match', v)} />
          </PropRow>
        </>
      )
    case 'Rect Transform':
      return (
        <>
          <div className="vec-row" style={{ paddingLeft: 2 }}>
            <span className="vec-label">Pos X / Y</span>
            <div className="vec-fields" style={{ gridTemplateColumns: '1fr 1fr' }}>
              <NumField value={0} onChange={() => {}} ariaLabel="Pos X" />
              <NumField value={0} onChange={() => {}} ariaLabel="Pos Y" />
            </div>
          </div>
          <div className="vec-row" style={{ paddingLeft: 2 }}>
            <span className="vec-label">Width Height</span>
            <div className="vec-fields" style={{ gridTemplateColumns: '1fr 1fr' }}>
              <NumField value={160} onChange={() => {}} ariaLabel="Width" />
              <NumField value={120} onChange={() => {}} ariaLabel="Height" />
            </div>
          </div>
        </>
      )
    case 'Text':
      return (
        <>
          <div style={{ display: 'flex', gap: 6, alignItems: 'flex-start' }}>
            <span className="prop-label" style={{ paddingTop: 2 }}>Text</span>
            <textarea
              className="input"
              style={{ height: 44, padding: '3px 5px', resize: 'none', flex: 1, lineHeight: 1.35 }}
              value={d.text ?? ''}
              onChange={(e) => set('text', e.target.value)}
              aria-label="Text content"
            />
          </div>
          <PropRow label="Font Size">
            <NumField value={d.fontSize ?? 12} onChange={(v) => set('fontSize', v)} ariaLabel="Font size" />
          </PropRow>
          <PropRow label="Color">
            <ColorField color={d.color || '#f4f1e8'} />
          </PropRow>
          <PropRow label="Alignment">
            <SelectBox value={d.alignment || 'Upper Left'} options={['Upper Left', 'Upper Center', 'Upper Right', 'Middle Left', 'Middle Center']} onChange={(v) => set('alignment', v)} />
          </PropRow>
        </>
      )
    case 'Mesh Filter':
      return (
        <PropRow label="Mesh">
          <ObjectField name={d.mesh || 'None (Mesh)'} />
        </PropRow>
      )
    case 'Box Collider':
      return (
        <>
          <div style={{ paddingLeft: 2 }}>
            <CheckField checked={Boolean(d.isTrigger)} onChange={(v) => set('isTrigger', v)} label="Is Trigger" />
          </div>
          <PropRow label="Center">
            <div className="vec-fields">
              {['X', 'Y', 'Z'].map((a, i) => (
                <NumField key={a} value={(d.center || [0, 0, 0])[i]} onChange={() => {}} ariaLabel={`Center ${a}`} />
              ))}
            </div>
          </PropRow>
          <PropRow label="Size">
            <div className="vec-fields">
              {['X', 'Y', 'Z'].map((a, i) => (
                <NumField key={a} value={(d.size || [1, 1, 1])[i]} onChange={() => {}} ariaLabel={`Size ${a}`} />
              ))}
            </div>
          </PropRow>
        </>
      )
    case 'Rigidbody':
      return (
        <>
          <PropRow label="Mass">
            <NumField value={d.mass ?? 1} onChange={(v) => set('mass', v)} ariaLabel="Mass" />
          </PropRow>
          <PropRow label="Drag">
            <NumField value={d.drag ?? 0} onChange={(v) => set('drag', v)} ariaLabel="Drag" />
          </PropRow>
          <div style={{ paddingLeft: 2 }}>
            <CheckField checked={d.useGravity !== false} onChange={(v) => set('useGravity', v)} label="Use Gravity" />
          </div>
          <div style={{ paddingLeft: 2 }}>
            <CheckField checked={Boolean(d.isKinematic)} onChange={(v) => set('isKinematic', v)} label="Is Kinematic" />
          </div>
        </>
      )
    default:
      return null
  }
}

// ---- main Inspector --------------------------------------------------------
export default function Inspector({ obj, onPatch, onTransform, onCompData, onToggleComp, onToggleCompEnabled, onRemoveComp, onAddComponent }) {
  const [addOpen, setAddOpen] = useState(false)
  const addRef = useRef(null)

  useEffect(() => {
    setAddOpen(false)
  }, [obj ? obj.id : null])

  useEffect(() => {
    if (!addOpen) return undefined
    const close = (e) => {
      if (addRef.current && addRef.current.contains(e.target)) return
      if (e.target.closest && e.target.closest('.menu-pop')) return
      setAddOpen(false)
    }
    window.addEventListener('mousedown', close)
    return () => window.removeEventListener('mousedown', close)
  }, [addOpen])

  if (!obj) {
    return (
      <div style={{ display: 'flex', flexDirection: 'column', flex: 1, minHeight: 0 }}>
        <div className="insp-scroll">
          <div className="insp-empty">Select a GameObject in the Hierarchy or Scene view to see its components.</div>
        </div>
      </div>
    )
  }

  const setData = (comp, key, value) => onCompData(comp.id, key, value)

  return (
    <div style={{ display: 'flex', flexDirection: 'column', flex: 1, minHeight: 0 }}>
      <div className="insp-head">
        <div className="insp-name-row">
          <button
            type="button"
            className={`u-check ${obj.kind === 'scene' ? 'checked' : obj.visible !== false ? 'checked' : ''}`}
            title="Active"
            aria-label="Active"
            onClick={() => obj.kind !== 'scene' && onPatch({ visible: obj.visible === false })}
          />
          <input
            className="input input-dark"
            style={{ height: 20, flex: 1, fontSize: 11.5 }}
            value={obj.name}
            disabled={obj.kind === 'scene'}
            onChange={(e) => onPatch({ name: e.target.value })}
            aria-label="Object name"
          />
          <span style={{ color: '#9f9f9f', display: 'inline-flex' }} title={obj.prefab ? 'Prefab instance' : obj.kind}>
            <Ico name={obj.kind === 'scene' ? 'scene' : obj.prefab ? 'prefab' : obj.icon || 'mesh'} size={14} />
          </span>
        </div>
        {obj.kind !== 'scene' && (
          <>
            <div className="insp-meta-row">
              <button
                type="button"
                className={`u-check ${obj.static ? 'checked' : ''}`}
                title="Static"
                aria-label="Static"
                onClick={() => onPatch({ static: !obj.static })}
              />
              <span className="field-label" style={{ width: 'auto', fontSize: 11 }}>Static</span>
              <span style={{ marginLeft: 'auto', display: 'inline-flex', gap: 2 }}>
                <Ico name="caretDown" size={9} />
              </span>
            </div>
            <div className="insp-meta-row">
              <span className="field-label">Tag</span>
              <div style={{ flex: 1 }}>
                <SelectBox value={obj.tag || 'Untagged'} options={TAGS} onChange={(v) => onPatch({ tag: v })} />
              </div>
            </div>
            <div className="insp-meta-row">
              <span className="field-label">Layer</span>
              <div style={{ flex: 1 }}>
                <SelectBox value={obj.layer || 'Default'} options={LAYERS} onChange={(v) => onPatch({ layer: v })} />
              </div>
            </div>
          </>
        )}
      </div>

      <div className="insp-scroll">
        {(obj.components || []).map((comp) => {
          const disabled = comp.enabled === false
          const isScript = comp.script
          return (
            <div key={comp.id} className="comp">
              <div
                className="comp-head"
                onClick={() => onToggleComp(comp.id)}
                role="button"
                aria-expanded={comp.open !== false}
                tabIndex={-1}
              >
                <span className="comp-chev">
                  <Ico name={comp.open !== false ? 'caretDown' : 'caretRight'} size={10} />
                </span>
                <span style={{ color: isScript ? '#7fb7e8' : '#c9c9c9', display: 'inline-flex' }}>
                  <Ico name={isScript ? 'script' : COMP_ICON[comp.type] || 'transform'} size={14} />
                </span>
                <span className="comp-title" style={{ opacity: disabled ? 0.5 : 1 }}>{comp.type}</span>
                <span className="comp-tools" onClick={(e) => e.stopPropagation()}>
                  <button type="button" className="icon-btn" title="Help" aria-label="Component help">
                    <Ico name="help" size={13} />
                  </button>
                  <button type="button" className="icon-btn" title="Preset" aria-label="Component preset">
                    <Ico name="gear" size={13} />
                  </button>
                  {!isScript && comp.type !== 'Transform' && comp.type !== 'Rect Transform' && (
                    <>
                      <button
                        type="button"
                        className={`u-check ${!disabled ? 'checked' : ''}`}
                        style={{ margin: '0 4px' }}
                        title="Enable component"
                        aria-label="Enable component"
                        onClick={() => onToggleCompEnabled(comp.id)}
                      />
                      <button type="button" className="icon-btn" title="Remove component" aria-label="Remove component" onClick={() => onRemoveComp(comp.id)}>
                        <Ico name="minus" size={12} />
                      </button>
                    </>
                  )}
                  {isScript && (
                    <button type="button" className="icon-btn" title="Remove component" aria-label="Remove component" onClick={() => onRemoveComp(comp.id)}>
                      <Ico name="minus" size={12} />
                    </button>
                  )}
                </span>
              </div>
              {comp.open !== false && (
                <div className={`comp-body ${comp.type === 'Transform' || comp.type === 'Rect Transform' ? '' : ''}`} style={{ opacity: disabled ? 0.55 : 1 }}>
                  {comp.type === 'Transform' ? (
                    <TransformBody obj={obj} onTransform={onTransform} />
                  ) : (
                    <DataBody type={comp.type} data={comp.data} set={(k, v) => setData(comp, k, v)} />
                  )}
                </div>
              )}
            </div>
          )
        })}

        {obj.kind !== 'scene' && (
          <div className="add-comp-wrap" ref={addRef} style={{ position: 'relative' }}>
            <button type="button" className="add-comp-btn" onClick={() => setAddOpen((v) => !v)}>
              Add Component
            </button>
            {addOpen && (
              <div className="menu-pop" style={{ bottom: 40, left: '50%', transform: 'translateX(-50%)', maxHeight: 240, overflowY: 'auto' }}>
                {ADDABLE.map((t) => (
                  <button
                    key={t}
                    type="button"
                    className="menu-item"
                    onClick={() => {
                      setAddOpen(false)
                      onAddComponent(t)
                    }}
                  >
                    <span>{t}</span>
                  </button>
                ))}
              </div>
            )}
          </div>
        )}
      </div>
    </div>
  )
}
