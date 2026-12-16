import React, { useEffect, useRef, useState } from 'react'
import { Ico } from '../icons.jsx'
import { LAYERS, LAYOUTS } from '../data/scene.js'

// Unity-style sub toolbar: account/cloud/vcs on the left, Play/Pause/Step pill
// in the centre, undo/search/layers/layout on the right. In Play Mode the whole
// strip picks up the blue tint (amber while paused).
export default function SubToolbar({
  playing,
  paused,
  onTogglePlay,
  onPause,
  onStep,
  onOpenPalette,
  layoutName,
  onLayout,
  activeLayer,
  onLayer,
}) {
  const [menu, setMenu] = useState(null) // { kind: 'layers' | 'layout', x, y }
  const [check, setCheck] = useState({ playing: false, paused: false })
  const rootRef = useRef(null)

  useEffect(() => {
    setCheck({ playing, paused })
  }, [playing, paused])

  useEffect(() => {
    if (!menu) return undefined
    const close = (e) => {
      if (e.target.closest && (e.target.closest('.menu-pop') || e.target.closest('[data-tb-menu]'))) return
      setMenu(null)
    }
    const key = (e) => e.key === 'Escape' && setMenu(null)
    window.addEventListener('mousedown', close)
    window.addEventListener('keydown', key)
    return () => {
      window.removeEventListener('mousedown', close)
      window.removeEventListener('keydown', key)
    }
  }, [menu])

  const openMenu = (kind, el) => {
    const r = el.getBoundingClientRect()
    setMenu(menu && menu.kind === kind ? null : { kind, x: Math.round(r.right - 110), y: Math.round(r.bottom + 2) })
  }

  return (
    <div className={`subtoolbar ${check.playing ? (check.paused ? 'paused' : 'play') : ''}`} ref={rootRef}>
      <div className="toolbar-group">
        <button type="button" className="icon-btn" title="Account" aria-label="Account">
          <Ico name="account" size={15} />
        </button>
        <button type="button" className="icon-btn" title="Cloud Services" aria-label="Cloud">
          <Ico name="cloud" size={15} />
        </button>
        <button type="button" className="icon-btn" title="Version Control" aria-label="Version Control">
          <Ico name="vcs" size={15} />
        </button>
      </div>

      <div style={{ flex: 1, display: 'flex', justifyContent: 'center' }}>
        <div className="pill-group" role="group" aria-label="Play controls">
          <button
            type="button"
            className={`pill-btn ${check.playing && !check.paused ? 'active' : ''}`}
            title={playing ? 'Exit Play Mode (Ctrl+P)' : 'Play Mode (Ctrl+P)'}
            onClick={onTogglePlay}
            aria-label="Play"
          >
            <Ico name={playing ? 'stop' : 'play'} size={14} />
          </button>
          <button
            type="button"
            className={`pill-btn pause ${paused ? 'active' : ''}`}
            title="Pause (Ctrl+Shift+P)"
            onClick={onPause}
            disabled={!playing}
            aria-label="Pause"
          >
            <Ico name="pause" size={14} />
          </button>
          <button
            type="button"
            className="pill-btn"
            title="Step (Ctrl+Alt+P)"
            onClick={onStep}
            disabled={!playing}
            aria-label="Step"
          >
            <Ico name="step" size={14} />
          </button>
        </div>
      </div>

      <div className="toolbar-group">
        <button type="button" className="icon-btn" title="Undo History" aria-label="Undo History">
          <Ico name="undo" size={15} />
        </button>
        <button type="button" className="icon-btn" title="Search (Ctrl+K)" onClick={onOpenPalette} aria-label="Search">
          <Ico name="search" size={14} />
        </button>
        <button
          type="button"
          className={`tb-btn ${menu && menu.kind === 'layers' ? 'open' : ''}`}
          data-tb-menu="layers"
          onClick={(e) => openMenu('layers', e.currentTarget)}
          title="Layers"
        >
          <span>{activeLayer}</span>
          <Ico name="caretDown" size={10} />
        </button>
        <button
          type="button"
          className={`tb-btn ${menu && menu.kind === 'layout' ? 'open' : ''}`}
          data-tb-menu="layout"
          onClick={(e) => openMenu('layout', e.currentTarget)}
          title="Layout"
        >
          <Ico name="layout" size={13} />
          <span>{layoutName}</span>
          <Ico name="caretDown" size={10} />
        </button>
      </div>

      {menu && menu.kind === 'layers' && (
        <div className="menu-pop" style={{ left: menu.x, top: menu.y }}>
          {LAYERS.map((l) => (
            <button
              key={l}
              type="button"
              className="menu-item"
              onClick={() => {
                onLayer(l)
                setMenu(null)
              }}
            >
              {activeLayer === l ? <span className="menu-check"><Ico name="caretRight" size={10} /></span> : null}
              <span>{l}</span>
            </button>
          ))}
        </div>
      )}
      {menu && menu.kind === 'layout' && (
        <div className="menu-pop" style={{ left: menu.x, top: menu.y }}>
          {Object.keys(LAYOUTS).map((name) => (
            <button
              key={name}
              type="button"
              className="menu-item"
              onClick={() => {
                onLayout(name)
                setMenu(null)
              }}
            >
              {layoutName === name ? <span className="menu-check"><Ico name="caretRight" size={10} /></span> : null}
              <span>{name}</span>
            </button>
          ))}
          <div className="menu-sep" />
          <button type="button" className="menu-item" onClick={() => { onLayout('Default'); setMenu(null) }}>
            <span>Reset Layout</span>
          </button>
        </div>
      )}
    </div>
  )
}
