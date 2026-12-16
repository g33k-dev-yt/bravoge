import React, { useEffect, useMemo, useRef, useState } from 'react'
import { Ico } from '../icons.jsx'

function buildMaps(objects) {
  const byId = new Map()
  const childrenOf = new Map()
  for (const o of objects) byId.set(o.id, o)
  for (const o of objects) {
    if (o.parent && byId.has(o.parent)) {
      if (!childrenOf.has(o.parent)) childrenOf.set(o.parent, [])
      childrenOf.get(o.parent).push(o.id)
    }
  }
  return { byId, childrenOf }
}

function objectIconColor(o) {
  if (o.kind === 'scene') return '#d7d7d7'
  if (o.prefab) return '#5b9de0'
  switch (o.icon) {
    case 'camera':
      return '#c9c9c9'
    case 'light':
      return '#e6c84f'
    case 'mesh':
      return '#cfcfcf'
    case 'terrain':
      return '#8fbf5a'
    case 'water':
      return '#5a9fd8'
    case 'folder':
      return '#c2a25a'
    case 'canvas':
    case 'hud':
      return '#b8b8b8'
    default:
      return '#bdbdbd'
  }
}

export default function Hierarchy({
  objects,
  selectedId,
  onSelect,
  expanded,
  onToggleExpand,
  hidden,
  onToggleHidden,
  pickable,
  onTogglePickable,
  onAddObject,
  onRename,
  onReparent,
}) {
  const [query, setQuery] = useState('')
  const [renaming, setRenaming] = useState(null)
  const inputRef = useRef(null)
  const { byId, childrenOf } = useMemo(() => buildMaps(objects), [objects])
  const [dropTarget, setDropTarget] = useState(null)
  const [dragging, setDragging] = useState(false)
  const dragRef = useRef(null)

  const roots = useMemo(() => objects.filter((o) => !o.parent).map((o) => o.id), [objects])
  const q = query.trim().toLowerCase()

  const rows = []
  const pushRows = (id, depth) => {
    const o = byId.get(id)
    if (!o) return
    const kids = childrenOf.get(id) || []
    if (q && !o.name.toLowerCase().includes(q)) {
      // a child may match even when the parent does not
      kids.forEach((k) => pushRows(k, depth))
      return
    }
    const isOpen = q ? true : expanded.has(id)
    rows.push({ o, depth, hasKids: kids.length > 0, isOpen })
    if (kids.length && isOpen) kids.forEach((k) => pushRows(k, depth + 1))
  }
  roots.forEach((r) => pushRows(r, 0))

  // Global mouse listeners during a potential drag (select vs. reparent).
  useEffect(() => {
    if (dragRef.current === null) return undefined
    const move = (ev) => {
      const d = dragRef.current
      if (!d) return
      if (!d.moved && Math.hypot(ev.clientX - d.startX, ev.clientY - d.startY) > 5) {
        d.moved = true
        setDragging(true)
      }
      if (d.moved) {
        const el = document.elementFromPoint(ev.clientX, ev.clientY)
        const row = el && el.closest ? el.closest('[data-hier-id]') : null
        const targetId = row ? row.getAttribute('data-hier-id') : null
        const t = targetId ? byId.get(targetId) : null
        setDropTarget(t && t.kind !== 'scene' && t.id !== d.id && !isDescendant(byId, childrenOf, t.id, d.id) ? t.id : null)
      }
    }
    const up = () => {
      const d = dragRef.current
      dragRef.current = null
      if (!d) return
      if (d.moved) {
        const targetId = dropTarget
        if (targetId) onReparent(d.id, targetId)
        setDropTarget(null)
        setDragging(false)
      }
    }
    const onKey = (ev) => {
      if (ev.key === 'Escape' && dragRef.current) {
        dragRef.current = null
        setDragging(false)
        setDropTarget(null)
      }
    }
    window.addEventListener('mousemove', move)
    window.addEventListener('mouseup', up)
    window.addEventListener('keydown', onKey)
    return () => {
      window.removeEventListener('mousemove', move)
      window.removeEventListener('mouseup', up)
      window.removeEventListener('keydown', onKey)
    }
  }, [byId, childrenOf, dropTarget, onReparent])

  const startRename = (o) => {
    setRenaming({ id: o.id, value: o.name })
    requestAnimationFrame(() => {
      if (inputRef.current) {
        inputRef.current.focus()
        inputRef.current.select()
      }
    })
  }

  const commitRename = () => {
    if (!renaming) return
    const value = renaming.value.trim()
    if (value && value !== byId.get(renaming.id)?.name) onRename(renaming.id, value)
    setRenaming(null)
  }

  const beginDrag = (e, o) => {
    if (e.button !== 0) return
    if (o.kind === 'scene') return
    if (e.target.closest && e.target.closest('.row-action')) return
    dragRef.current = { id: o.id, startX: e.clientX, startY: e.clientY, moved: false }
  }

  return (
    <div style={{ display: 'flex', flexDirection: 'column', flex: 1, minHeight: 0 }}>
      <div className="hier-search">
        <Ico name="search" size={12} style={{ color: '#8f8f8f', marginRight: 2 }} />
        <input
          className="input input-dark"
          style={{ height: 19, flex: 1 }}
          placeholder="All"
          value={query}
          onChange={(e) => setQuery(e.target.value)}
          aria-label="Search hierarchy"
        />
        <button type="button" className="icon-btn" style={{ width: 20, height: 20 }} title="Filter hierarchy" aria-label="Filter hierarchy">
          <Ico name="filter" size={13} />
        </button>
        <button
          type="button"
          className="icon-btn"
          style={{ width: 20, height: 20 }}
          title="Create Empty (child of the selection)"
          aria-label="Create empty object"
          onClick={() => {
            const sel = selectedId ? byId.get(selectedId) : null
            onAddObject(sel && sel.kind !== 'scene' ? sel.id : 'sample-scene')
          }}
        >
          <Ico name="plus" size={13} />
        </button>
      </div>
      <div className="tree-scroll" role="tree" aria-label="Hierarchy">
        {rows.length === 0 && (
          <div style={{ padding: '10px 10px', color: '#8a8a8a', fontSize: 11 }}>No objects match “{query}”.</div>
        )}
        {rows.map(({ o, depth, hasKids, isOpen }) => {
          const isSelected = o.id === selectedId
          const isHidden = hidden.has(o.id)
          const isPickable = pickable.has(o.id)
          return (
            <div
              key={o.id}
              data-hier-id={o.id}
              className={`tree-row ${isSelected ? 'selected' : ''} ${isHidden ? 'hidden-obj' : ''}`}
              style={{
                paddingLeft: 4 + depth * 14,
                outline: dropTarget === o.id ? '1px solid #7db8ec' : 'none',
                outlineOffset: -1,
                background: dropTarget === o.id ? 'rgba(44,93,135,.55)' : undefined,
              }}
              role="treeitem"
              aria-selected={isSelected}
              onMouseDown={(e) => beginDrag(e, o)}
              onClick={() => onSelect(o.id)}
              onDoubleClick={() => o.kind !== 'scene' && startRename(o)}
            >
              {hasKids ? (
                <span
                  className="tree-chev"
                  onClick={(e) => {
                    e.stopPropagation()
                    onToggleExpand(o.id)
                  }}
                >
                  <Ico name={isOpen ? 'caretDown' : 'caretRight'} size={10} />
                </span>
              ) : (
                <span className="tree-chev empty" />
              )}
              <span className="tree-icon" style={{ color: objectIconColor(o) }}>
                <Ico name={o.icon || 'mesh'} size={15} />
              </span>
              {renaming && renaming.id === o.id ? (
                <div className="inline-add" style={{ flex: 1, padding: 0 }} onClick={(e) => e.stopPropagation()}>
                  <input
                    ref={inputRef}
                    value={renaming.value}
                    onChange={(e) => setRenaming({ ...renaming, value: e.target.value })}
                    onBlur={commitRename}
                    onKeyDown={(e) => {
                      if (e.key === 'Enter') commitRename()
                      if (e.key === 'Escape') setRenaming(null)
                    }}
                  />
                </div>
              ) : (
                <span className="tree-name">{o.name}</span>
              )}
              {o.kind !== 'scene' && renaming?.id !== o.id && (
                <span className="row-actions">
                  <button
                    type="button"
                    className={`row-action ${isPickable ? 'on' : 'off'}`}
                    title={isPickable ? 'Pickable in Scene view' : 'Not pickable'}
                    aria-label="Toggle pickable"
                    onClick={(e) => {
                      e.stopPropagation()
                      onTogglePickable(o.id)
                    }}
                  >
                    <Ico name="hand" size={13} />
                  </button>
                  <button
                    type="button"
                    className={`row-action ${isHidden ? 'off' : 'on'}`}
                    title={isHidden ? 'Show in Scene' : 'Hide in Scene'}
                    aria-label="Toggle visibility"
                    onClick={(e) => {
                      e.stopPropagation()
                      onToggleHidden(o.id)
                    }}
                  >
                    <Ico name={isHidden ? 'eyeOff' : 'eye'} size={13} />
                  </button>
                </span>
              )}
            </div>
          )
        })}
        {dragging && <div style={{ padding: '6px 10px', color: '#8f8f8f', fontSize: 10.5 }}>Drop on an object to parent it.</div>}
      </div>
    </div>
  )
}

function isDescendant(byId, childrenOf, candidateId, ancestorId) {
  // true when candidateId is inside the subtree of ancestorId (prevents cycles)
  const stack = [...(childrenOf.get(ancestorId) || [])]
  while (stack.length) {
    const id = stack.pop()
    if (id === candidateId) return true
    const kids = childrenOf.get(id) || []
    stack.push(...kids)
  }
  return false
}
