import React, { useMemo, useState } from 'react'
import { Ico } from '../icons.jsx'

const LEVEL_ICON = { info: 'info', warn: 'warn', error: 'error' }
const LEVEL_COLOR = { info: '#9fc4e8', warn: '#e3b341', error: '#e5534b' }

export default function ConsolePanel({
  logs,
  onClear,
  collapsed,
  onToggleCollapse,
  errorPause,
  onToggleErrorPause,
  filter,
  onFilter,
  selectedId,
  onSelect,
}) {
  const [query, setQuery] = useState('')

  const counts = useMemo(() => {
    let info = 0
    let warn = 0
    let error = 0
    for (const l of logs) {
      if (l.level === 'info') info += 1
      else if (l.level === 'warn') warn += 1
      else if (l.level === 'error') error += 1
    }
    return { info, warn, error }
  }, [logs])

  const rows = useMemo(() => {
    const q = query.trim().toLowerCase()
    const filtered = logs.filter((l) => {
      if (filter !== 'all' && l.level !== filter) return false
      if (q && !l.text.toLowerCase().includes(q)) return false
      return true
    })
    if (!collapsed) return filtered.map((l) => ({ ...l, count: l.count || 1, key: l.id }))
    const groups = new Map()
    for (const l of filtered) {
      const k = `${l.level}|${l.text}`
      if (groups.has(k)) {
        const g = groups.get(k)
        g.count += l.count || 1
      } else {
        groups.set(k, { ...l, count: l.count || 1, key: k })
      }
    }
    return [...groups.values()]
  }, [logs, collapsed, filter, query])

  const selected = logs.find((l) => l.id === selectedId) || null

  return (
    <div style={{ display: 'flex', flexDirection: 'column', flex: 1, minHeight: 0 }}>
      <div className="console-bar">
        <button type="button" className="tb-btn" onClick={onClear} title="Clear console entries">
          <Ico name="close" size={11} />
          <span>Clear</span>
        </button>
        <button type="button" className={`tb-btn ${collapsed ? 'on' : ''}`} onClick={onToggleCollapse} title="Collapse identical messages">
          <Ico name="collapse" size={12} />
          <span>Collapse</span>
        </button>
        <button type="button" className={`tb-btn ${errorPause ? 'on' : ''}`} onClick={onToggleErrorPause} title="Pause play mode on error">
          <Ico name="warningPause" size={12} />
          <span>Error Pause</span>
        </button>
        <div className="tb-sep" />
        <div style={{ display: 'flex', alignItems: 'center', gap: 4, height: 20, padding: '0 5px', background: '#232323', border: '1px solid #141414', borderRadius: 2, width: 130 }}>
          <Ico name="search" size={11} style={{ color: '#8a8a8a' }} />
          <input
            value={query}
            onChange={(e) => setQuery(e.target.value)}
            placeholder="Search console"
            aria-label="Search console"
            style={{ flex: 1, minWidth: 0, background: 'transparent', border: 0, color: '#ddd', fontSize: 10.5, height: 16 }}
          />
        </div>
        <div style={{ marginLeft: 'auto', display: 'flex', alignItems: 'center', gap: 1 }}>
          <button
            type="button"
            className={`console-badge ${filter === 'info' ? 'on' : ''}`}
            onClick={() => onFilter(filter === 'info' ? 'all' : 'info')}
            title="Show info messages"
          >
            <Ico name={LEVEL_ICON.info} size={13} />
            <span>{counts.info}</span>
          </button>
          <button
            type="button"
            className={`console-badge ${filter === 'warn' ? 'on' : ''}`}
            onClick={() => onFilter(filter === 'warn' ? 'all' : 'warn')}
            title="Show warnings"
          >
            <Ico name={LEVEL_ICON.warn} size={13} />
            <span>{counts.warn}</span>
          </button>
          <button
            type="button"
            className={`console-badge ${filter === 'error' ? 'on' : ''}`}
            onClick={() => onFilter(filter === 'error' ? 'all' : 'error')}
            title="Show errors"
          >
            <Ico name={LEVEL_ICON.error} size={13} />
            <span>{counts.error}</span>
          </button>
        </div>
      </div>

      <div className="console-list" role="list" aria-label="Console messages">
        {rows.length === 0 && (
          <div style={{ padding: '14px 12px', color: '#8a8a8a', fontSize: 11 }}>
            {logs.length === 0 ? 'Console cleared. Messages appear here while the editor runs.' : 'No messages match the current filter.'}
          </div>
        )}
        {rows.map((l) => (
          <div
            key={l.key}
            className={`log-row ${selectedId === l.id ? 'selected' : ''}`}
            role="listitem"
            onClick={() => onSelect(l.id)}
          >
            <span className="log-icon" style={{ color: LEVEL_COLOR[l.level] }}>
              <Ico name={LEVEL_ICON[l.level] || 'info'} size={13} />
            </span>
            <span className="log-text">{l.text}</span>
            {l.count > 1 && <span className="log-count">{l.count}</span>}
            <span className="log-time">{l.time}</span>
          </div>
        ))}
      </div>

      {selected && (
        <div className="console-detail">
          <div style={{ display: 'flex', gap: 6, alignItems: 'center' }}>
            <span style={{ color: LEVEL_COLOR[selected.level], display: 'inline-flex' }}>
              <Ico name={LEVEL_ICON[selected.level] || 'info'} size={13} />
            </span>
            <span style={{ color: '#a6a6a6', fontSize: 10.5 }}>{selected.time}</span>
            <span style={{ color: '#d6d6d6', flex: 1 }}>{selected.text}</span>
          </div>
          {selected.stack ? (
            <div className="stack">{selected.stack}</div>
          ) : (
            <div className="stack" style={{ fontStyle: 'italic' }}>No stack trace for this message.</div>
          )}
        </div>
      )}
    </div>
  )
}
