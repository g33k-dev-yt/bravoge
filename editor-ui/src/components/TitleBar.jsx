import React, { useEffect, useRef, useState } from 'react'
import { Ico } from '../icons.jsx'
import { MENU_SHORTCUTS, PROJECT_NAME, SCENE_NAME } from '../data/scene.js'

const desktop = typeof window !== 'undefined' ? window.bravoDesktop : null

export default function TitleBar({ runCommand }) {
  const [open, setOpen] = useState(null) // { label, x, y }
  const barRef = useRef(null)

  useEffect(() => {
    if (!open) return undefined
    const onDown = (e) => {
      if (barRef.current && barRef.current.contains(e.target)) return
      if (e.target.closest && e.target.closest('.menu-pop')) return
      setOpen(null)
    }
    const onKey = (e) => {
      if (e.key === 'Escape') setOpen(null)
    }
    window.addEventListener('mousedown', onDown)
    window.addEventListener('keydown', onKey)
    return () => {
      window.removeEventListener('mousedown', onDown)
      window.removeEventListener('keydown', onKey)
    }
  }, [open])

  const openMenuFor = (label, el) => {
    const rect = el.getBoundingClientRect()
    setOpen({ label, x: Math.round(rect.left), y: Math.round(rect.bottom) })
  }

  return (
    <div className="titlebar" ref={barRef}>
      <div className="titlebar-appicon" title="BravoGE">
        <Ico name="unity" size={17} />
      </div>
      <div className="titlebar-title">
        {PROJECT_NAME} - {SCENE_NAME} - Windows, Mac, Linux - Unity 6
      </div>
      <div className="titlebar-menu" role="menubar">
        {MENU_SHORTCUTS.map(([label, items]) => (
          <button
            key={label}
            type="button"
            className={`titlebar-menu-btn ${open && open.label === label ? 'open' : ''}`}
            onClick={(e) => (open && open.label === label ? setOpen(null) : openMenuFor(label, e.currentTarget))}
            onMouseEnter={(e) => {
              if (open && open.label !== label) openMenuFor(label, e.currentTarget)
            }}
          >
            {label}
          </button>
        ))}
      </div>
      <div className="titlebar-spacer" />
      <button type="button" className="winbtn" title="Minimize" onClick={() => desktop?.minimize()} aria-label="Minimize">
        <svg width="10" height="10" viewBox="0 0 10 10">
          <path d="M0 5.5h10" stroke="currentColor" strokeWidth="1" />
        </svg>
      </button>
      <button type="button" className="winbtn" title="Maximize" onClick={() => desktop?.toggleMaximize()} aria-label="Maximize">
        <svg width="10" height="10" viewBox="0 0 10 10">
          <rect x="0.5" y="0.5" width="9" height="9" fill="none" stroke="currentColor" strokeWidth="1" />
        </svg>
      </button>
      <button type="button" className="winbtn close" title="Close" onClick={() => (desktop ? desktop.close() : runCommand('exit'))} aria-label="Close">
        <svg width="10" height="10" viewBox="0 0 10 10">
          <path d="M0.5 0.5 9.5 9.5M9.5 0.5 0.5 9.5" stroke="currentColor" strokeWidth="1" />
        </svg>
      </button>

      {open && (
        <div className="menu-pop" style={{ left: open.x, top: open.y }} role="menu">
          {MENU_SHORTCUTS.find(([l]) => l === open.label)[1].map((item, idx) =>
            item.sep ? (
              <div key={`sep-${idx}`} className="menu-sep" />
            ) : (
              <button
                key={item.label}
                type="button"
                className="menu-item"
                role="menuitem"
                onClick={() => {
                  setOpen(null)
                  if (item.cmd && item.cmd !== 'noop') runCommand(item.cmd)
                }}
              >
                <span>{item.label}</span>
                {item.key ? <span className="menu-key">{item.key}</span> : null}
              </button>
            ),
          )}
        </div>
      )}
    </div>
  )
}
