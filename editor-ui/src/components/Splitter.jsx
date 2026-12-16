import React, { useState } from 'react'

// Draggable pane divider. `orientation` is the direction the divider runs:
// 'v' = vertical bar that resizes left/right, 'h' = horizontal bar that
// resizes top/bottom. Calls onDelta with the pixel movement since the last event.
export default function Splitter({ orientation = 'v', onDelta }) {
  const [dragging, setDragging] = useState(false)

  const onDown = (e) => {
    if (e.button !== 0) return
    e.preventDefault()
    let last = orientation === 'v' ? e.clientX : e.clientY
    setDragging(true)
    const cursor = orientation === 'v' ? 'col-resize' : 'row-resize'
    document.body.style.cursor = cursor
    const move = (ev) => {
      const cur = orientation === 'v' ? ev.clientX : ev.clientY
      const d = cur - last
      last = cur
      if (d !== 0) onDelta(d)
    }
    const up = () => {
      setDragging(false)
      document.body.style.cursor = ''
      window.removeEventListener('mousemove', move)
      window.removeEventListener('mouseup', up)
    }
    window.addEventListener('mousemove', move)
    window.addEventListener('mouseup', up)
  }

  return (
    <div
      className={`splitter ${orientation} ${dragging ? 'dragging' : ''}`}
      onMouseDown={onDown}
      role="separator"
      aria-orientation={orientation === 'v' ? 'vertical' : 'horizontal'}
    />
  )
}
