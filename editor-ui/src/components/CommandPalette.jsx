import React, { useEffect, useMemo, useRef, useState } from 'react'
import { Ico } from '../icons.jsx'

export default function CommandPalette({ commands, onClose, onRun }) {
  const [query, setQuery] = useState('')
  const [hot, setHot] = useState(0)
  const inputRef = useRef(null)

  useEffect(() => {
    inputRef.current?.focus()
  }, [])

  const list = useMemo(() => {
    const q = query.trim().toLowerCase()
    const hit = q
      ? commands.filter((c) => c.label.toLowerCase().includes(q) || (c.group || '').toLowerCase().includes(q))
      : commands
    return hit.slice(0, 40)
  }, [commands, query])

  useEffect(() => {
    setHot(0)
  }, [query])

  const run = (c) => {
    if (!c) return
    onClose()
    onRun(c)
  }

  return (
    <div className="overlay" onMouseDown={(e) => e.target === e.currentTarget && onClose()}>
      <div className="palette" role="dialog" aria-label="Search commands">
        <div className="palette-input-row">
          <Ico name="search" size={15} />
          <input
            ref={inputRef}
            value={query}
            placeholder="Search BravoGE (commands, panels, actions)…"
            onChange={(e) => setQuery(e.target.value)}
            onKeyDown={(e) => {
              if (e.key === 'Escape') onClose()
              if (e.key === 'ArrowDown') {
                e.preventDefault()
                setHot((h) => Math.min(list.length - 1, h + 1))
              }
              if (e.key === 'ArrowUp') {
                e.preventDefault()
                setHot((h) => Math.max(0, h - 1))
              }
              if (e.key === 'Enter') run(list[hot])
            }}
            aria-label="Command search"
          />
          <span style={{ fontSize: 10, color: '#8a8a8a', border: '1px solid #444', borderRadius: 2, padding: '1px 4px' }}>Esc</span>
        </div>
        <div className="palette-list" role="listbox">
          {list.length === 0 && <div className="palette-empty">No commands match “{query}”.</div>}
          {list.map((c, i) => (
            <button
              key={c.id}
              type="button"
              className={`palette-item ${i === hot ? 'hot' : ''}`}
              role="option"
              aria-selected={i === hot}
              onMouseEnter={() => setHot(i)}
              onClick={() => run(c)}
            >
              <span style={{ display: 'inline-flex', color: '#a9c6e2' }}>
                <Ico name={c.icon || 'gear'} size={14} />
              </span>
              <span>{c.label}</span>
              <span className="pal-kind">
                {c.group}
                {c.key ? ` · ${c.key}` : ''}
              </span>
            </button>
          ))}
        </div>
        <div className="palette-foot">
          <span>↑↓ navigate</span>
          <span>Enter run</span>
          <span>Esc close</span>
          <span style={{ marginLeft: 'auto' }}>{list.length} result{list.length === 1 ? '' : 's'}</span>
        </div>
      </div>
    </div>
  )
}
