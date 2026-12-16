import React, { useEffect } from 'react'
import { Ico } from '../icons.jsx'

// Detached panel window: drag the header to move, Dock puts the tab back into
// its original strip (or double-click the header).
export default function FloatingPanel({ win, onMove, onDock, children }) {
  const startDrag = (e) => {
    if (e.button !== 0) return
    if (e.target.closest && e.target.closest('.float-btn')) return
    e.preventDefault()
    const sx = e.clientX
    const sy = e.clientY
    const ox = win.x
    const oy = win.y
    const move = (ev) => {
      const nx = Math.max(0, Math.min(window.innerWidth - 120, ox + ev.clientX - sx))
      const ny = Math.max(28, Math.min(window.innerHeight - 60, oy + ev.clientY - sy))
      onMove(nx, ny)
    }
    const up = () => {
      window.removeEventListener('mousemove', move)
      window.removeEventListener('mouseup', up)
    }
    window.addEventListener('mousemove', move)
    window.addEventListener('mouseup', up)
  }

  // Keep floating windows on screen when the editor window is resized.
  useEffect(() => {
    const clamp = () => {
      const nx = Math.max(0, Math.min(window.innerWidth - 140, win.x))
      const ny = Math.max(28, Math.min(window.innerHeight - 80, win.y))
      if (nx !== win.x || ny !== win.y) onMove(nx, ny)
    }
    window.addEventListener('resize', clamp)
    return () => window.removeEventListener('resize', clamp)
  })

  return (
    <div className="float-win" style={{ left: win.x, top: win.y, width: win.w, height: win.h }} role="dialog" aria-label={`${win.title} (floating)`}>
      <div className="float-head" onMouseDown={startDrag} onDoubleClick={onDock}>
        <span style={{ color: '#7fb7e8', display: 'inline-flex' }}>
          <Ico name="layout" size={13} />
        </span>
        <span className="float-title">{win.title}</span>
        <button type="button" className="float-btn" onClick={onDock} title="Dock back into the editor">
          <Ico name="dock" size={12} />
          <span>Dock</span>
        </button>
        <button type="button" className="float-btn" onClick={onDock} title="Close (returns the tab)" aria-label="Close floating panel">
          <Ico name="close" size={11} />
        </button>
      </div>
      <div className="float-body">{children}</div>
    </div>
  )
}
