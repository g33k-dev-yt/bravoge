import React, { useMemo, useState } from 'react'
import { Ico } from '../icons.jsx'
import { PROJECT_TREE, PROJECT_ASSETS, ASSET_EXT, ASSET_ICON } from '../data/scene.js'

function AssetThumb({ asset, scale }) {
  const s = Math.round(34 * scale)
  if (asset.type === 'folder') {
    return (
      <svg width={s + 6} height={s} viewBox="0 0 40 34" style={{ display: 'block' }}>
        <path d="M3 9c0-3.2 2-4.4 4.4-4.4h8.2c1.4 0 2.6.6 3.4 2l1.6 2.6H33c2.6 0 4 1.8 4 4.4v10.8c0 2.8-1.8 4.6-4.6 4.6H7c-2.6 0-4-1.8-4-4.4Z" fill="#c79a3e" />
        <path d="M3 13.6h34v10.8c0 2.6-1.6 4-4.2 4H7c-2.4 0-4-1.6-4-4Z" fill="#dcb257" />
      </svg>
    )
  }
  if (asset.type === 'material') {
    return (
      <svg width={s} height={s} viewBox="0 0 40 40" style={{ display: 'block' }}>
        <circle cx="20" cy="20" r="15" fill={asset.color || '#888'} />
        <ellipse cx="15" cy="13" rx="6" ry="4" fill="#fff" opacity="0.32" />
        <ellipse cx="24" cy="28" rx="9" ry="4" fill="#000" opacity="0.18" />
        <circle cx="20" cy="20" r="15" fill="none" stroke="rgba(0,0,0,0.45)" strokeWidth="1" />
      </svg>
    )
  }
  if (asset.type === 'scene') {
    return (
      <svg width={s} height={s} viewBox="0 0 40 40" style={{ display: 'block' }}>
        <rect x="5" y="5" width="30" height="30" rx="2" fill="#3a3a3a" stroke="#1c1c1c" />
        <path d="M20 7.4 31.6 14 20 34.6 8.4 27.4Z" fill="none" stroke="#e2e2e2" strokeWidth="1.6" strokeLinejoin="round" />
        <path d="M20 7.4v27.2M8.4 14 20 20.6 31.6 14" fill="none" stroke="#9a9a9a" strokeWidth="1" />
      </svg>
    )
  }
  if (asset.type === 'prefab') {
    return (
      <svg width={s} height={s} viewBox="0 0 40 40" style={{ display: 'block' }}>
        <path d="M20 4 34 11.6v16.8L20 36 6 28.4V11.6Z" fill="#4b97e0" />
        <path d="M20 4 34 11.6 20 19.2 6 11.6Z" fill="#79b8f2" />
        <path d="M20 19.2V36l14-7.6V11.6Z" fill="#3a7fc2" />
        <path d="M20 4 34 11.6v16.8L20 36 6 28.4V11.6Z" fill="none" stroke="#1f4d7c" strokeWidth="1.2" strokeLinejoin="round" />
      </svg>
    )
  }
  if (asset.type === 'script') {
    return (
      <svg width={s} height={s} viewBox="0 0 40 40" style={{ display: 'block' }}>
        <path d="M10 4h14l8 8v22c0 1.2-.8 2-2 2H10c-1.2 0-2-.8-2-2V6c0-1.2.8-2 2-2Z" fill="#d9dde2" stroke="#3a3f45" />
        <path d="M24 4v8h8" fill="#aeb6be" stroke="#3a3f45" />
        <path d="M17.6 18.4 13.4 22l4.2 3.6M22.2 18.4 26.4 22l-4.2 3.6M20.6 17.4l-1.4 9.2" fill="none" stroke="#2f5f95" strokeWidth="1.8" strokeLinecap="round" strokeLinejoin="round" />
      </svg>
    )
  }
  if (asset.type === 'audio') {
    return (
      <svg width={s} height={s} viewBox="0 0 40 40" style={{ display: 'block' }}>
        <rect x="5" y="5" width="30" height="30" rx="2" fill="#363b40" stroke="#1c1c1c" />
        <path d="M11 22v-5l6 2.2v7.4M14 26.4a2.4 2.4 0 1 1-3-2.3" fill="none" stroke="#d8dde2" strokeWidth="1.8" strokeLinecap="round" />
        <path d="M22 17.6c2.6.6 4.4 2.6 4.4 5.2M25 14.4c4 1 6.6 4.2 6.6 8.2" fill="none" stroke="#7fb7e8" strokeWidth="1.6" strokeLinecap="round" />
        <circle cx="14" cy="27" r="2" fill="#d8dde2" />
      </svg>
    )
  }
  if (asset.type === 'font') {
    return (
      <svg width={s} height={s} viewBox="0 0 40 40" style={{ display: 'block' }}>
        <rect x="5" y="5" width="30" height="30" rx="2" fill="#353535" stroke="#1c1c1c" />
        <text x="20" y="27" textAnchor="middle" fontFamily="Georgia, serif" fontSize="20" fill="#e4e4e4">
          Aa
        </text>
      </svg>
    )
  }
  return (
    <svg width={s} height={s} viewBox="0 0 40 40" style={{ display: 'block' }}>
      <rect x="5" y="5" width="30" height="30" rx="2" fill="#363b40" stroke="#1c1c1c" />
      <Ico name={ASSET_ICON[asset.type] || 'script'} size={22} />
    </svg>
  )
}

export default function ProjectPanel({ folder, onFolder, selected, onSelect, scale, onScale }) {
  const treeRows = useMemo(() => {
    const rows = []
    // Assets tree: children are visible only while Assets is open.
    let assetsOpen = true
    let packagesOpen = false
    for (const node of PROJECT_TREE) {
      if (node.path === 'Packages') {
        rows.push(node)
        continue
      }
      if (node.path.startsWith('Assets/')) {
        if (assetsOpen) rows.push({ ...node, depth: 1 })
      } else {
        rows.push({ ...node, depth: 0 })
        assetsOpen = true
      }
    }
    return rows
  }, [])

  const [openState, setOpenState] = useState({ Assets: true, Packages: false })
  const visibleRows = useMemo(() => {
    const out = []
    for (const node of PROJECT_TREE) {
      const top = node.path.split('/')[0]
      if (node.depth === 0) out.push(node)
      else if (openState[top]) out.push(node)
    }
    return out
  }, [openState])

  const assets = PROJECT_ASSETS[folder] || []
  const parts = folder.split('/')
  const count = assets.length

  return (
    <div className="proj-split">
      <div className="proj-tree" role="tree" aria-label="Project folders">
        {visibleRows.map((node) => {
          const top = node.path.split('/')[0]
          const isTop = node.depth === 0
          const name = isTop ? node.path : node.path.split('/').pop()
          const sel = folder === node.path
          return (
            <div
              key={node.path}
              className={`proj-tree-row ${sel ? 'selected' : ''}`}
              style={{ paddingLeft: 4 + node.depth * 14 }}
              role="treeitem"
              aria-selected={sel}
              onClick={() => {
                onFolder(node.path)
                onSelect(null)
              }}
            >
              <span
                className="tree-chev"
                onClick={(e) => {
                  e.stopPropagation()
                  if (isTop) setOpenState((s) => ({ ...s, [top]: !s[top] }))
                }}
              >
                {isTop ? <Ico name={openState[top] ? 'caretDown' : 'caretRight'} size={10} /> : <span />}
              </span>
              <span style={{ color: '#c79a3e', display: 'inline-flex' }}>
                <Ico name="folder" size={14} />
              </span>
              <span className="tree-name">{name}</span>
            </div>
          )
        })}
      </div>

      <div className="proj-main">
        <div className="proj-crumb">
          {parts.map((p, idx) => {
            const path = parts.slice(0, idx + 1).join('/')
            return (
              <React.Fragment key={path}>
                {idx > 0 && <span style={{ color: '#7c7c7c' }}>›</span>}
                <button type="button" className="crumb" onClick={() => onFolder(path)}>
                  {p}
                </button>
              </React.Fragment>
            )
          })}
          <span style={{ marginLeft: 'auto', color: '#8f8f8f', fontSize: 10.5 }}>
            {count} item{count === 1 ? '' : 's'}
          </span>
        </div>
        <div className="proj-grid-wrap">
          {assets.length === 0 ? (
            <div className="proj-empty">This folder is empty.</div>
          ) : (
            <div
              style={{
                display: 'grid',
                gridTemplateColumns: `repeat(auto-fill, minmax(${Math.round(72 * scale)}px, 1fr))`,
                gap: 2,
                alignContent: 'start',
              }}
            >
              {assets.map((asset) => {
                const key = `${folder}/${asset.name}`
                return (
                  <button
                    type="button"
                    key={key}
                    className={`asset-tile ${selected === key ? 'selected' : ''}`}
                    onClick={() => onSelect(key)}
                    onDoubleClick={() => {
                      if (asset.type === 'folder') {
                        const next = `${folder}/${asset.name}`
                        if (PROJECT_ASSETS[next]) onFolder(next)
                      }
                    }}
                    title={asset.name + (ASSET_EXT[asset.type] || '')}
                  >
                    <AssetThumb asset={asset} scale={scale} />
                    <span className="asset-name">
                      {asset.name}
                      <span style={{ color: selected === key ? '#d7e6f4' : '#8f8f8f', fontSize: 10 }}>
                        {ASSET_EXT[asset.type] || ''}
                      </span>
                    </span>
                    <span className="asset-sub">
                      {asset.type === 'folder' ? `${(PROJECT_ASSETS[`${folder}/${asset.name}`] || []).length} items` : asset.type.charAt(0).toUpperCase() + asset.type.slice(1)}
                    </span>
                  </button>
                )
              })}
            </div>
          )}
        </div>
        <div className="proj-footer">
          <span style={{ overflow: 'hidden', textOverflow: 'ellipsis', whiteSpace: 'nowrap' }}>
            {selected ? selected.split('/').pop() : folder}
          </span>
          <div className="scale-wrap" title="Icon scale">
            <Ico name="gridView" size={12} />
            <input
              type="range"
              className="u-range"
              min="0.7"
              max="1.5"
              step="0.05"
              value={scale}
              onChange={(e) => onScale(parseFloat(e.target.value))}
              aria-label="Icon scale"
            />
            <Ico name="sort" size={12} />
          </div>
        </div>
      </div>
    </div>
  )
}
