import React, { useCallback, useEffect, useMemo, useRef, useState } from 'react'
import TitleBar from './components/TitleBar.jsx'
import SubToolbar from './components/SubToolbar.jsx'
import Hierarchy from './components/Hierarchy.jsx'
import SceneView from './components/SceneView.jsx'
import GameView from './components/GameView.jsx'
import ProjectPanel from './components/ProjectPanel.jsx'
import ConsolePanel from './components/ConsolePanel.jsx'
import Inspector, { defaultCompData } from './components/Inspector.jsx'
import StatusBar from './components/StatusBar.jsx'
import Splitter from './components/Splitter.jsx'
import FloatingPanel from './components/FloatingPanel.jsx'
import CommandPalette from './components/CommandPalette.jsx'
import { Ico } from './icons.jsx'
import { EDITOR_VERSION, LAYOUTS, SAMPLE_LOGS, initialObjects, uid } from './data/scene.js'

const desktop = typeof window !== 'undefined' ? window.bravoDesktop : null

function nowTime() {
  const d = new Date()
  const p = (n) => String(n).padStart(2, '0')
  return `${p(d.getHours())}:${p(d.getMinutes())}:${p(d.getSeconds())}`
}

const PANEL_TITLES = { scene: 'Scene', game: 'Game', project: 'Project', console: 'Console' }
const FLOAT_SIZES = {
  scene: { w: 780, h: 500 },
  game: { w: 660, h: 460 },
  project: { w: 720, h: 340 },
  console: { w: 680, h: 320 },
}
const DEFAULT_FLOAT_SIZE = { w: 600, h: 360 }

// Tab strip with drag-to-detach. Dragging a tab header more than a few pixels
// tears it off into a floating window at the cursor; a normal click activates.
function TabStrip({ tabs, active, onActivate, onDetach, isDetached, right }) {
  const [ghost, setGhost] = useState(null)
  const downRef = useRef(null)

  const onTabDown = (e, tab) => {
    if (e.button !== 0 || !onDetach) return
    if (isDetached(tab.id)) return
    downRef.current = { id: tab.id, label: tab.label, x: e.clientX, y: e.clientY, moved: false }
    const move = (ev) => {
      const d = downRef.current
      if (!d) return
      if (!d.moved && Math.hypot(ev.clientX - d.x, ev.clientY - d.y) > 10) {
        d.moved = true
        setGhost({ id: d.id, label: d.label, x: ev.clientX - 40, y: ev.clientY - 12 })
      } else if (d.moved) {
        setGhost({ id: d.id, label: d.label, x: ev.clientX - 40, y: ev.clientY - 12 })
      }
    }
    const up = (ev) => {
      const d = downRef.current
      downRef.current = null
      setGhost(null)
      window.removeEventListener('mousemove', move)
      window.removeEventListener('mouseup', up)
      if (!d) return
      if (d.moved && onDetach) onDetach(d.id, ev.clientX - 40, ev.clientY - 24)
      else onActivate(d.id)
    }
    window.addEventListener('mousemove', move)
    window.addEventListener('mouseup', up)
  }

  return (
    <div className={`tab-strip ${tabs.some((t) => t.tint) ? 'tint' : ''}`} role="tablist">
      {tabs
        .filter((t) => !isDetached(t.id))
        .map((t) => (
          <button
            key={t.id}
            type="button"
            role="tab"
            aria-selected={active === t.id}
            className={`tab ${active === t.id ? 'active' : ''}`}
            title={onDetach ? `${t.label} — click to open, drag out to detach` : t.label}
            onMouseDown={(e) => onTabDown(e, t)}
            onClick={() => {
              /* activation happens on mouseup; keyboard Enter/Space fires click */
              if (!downRef.current) onActivate(t.id)
            }}
          >
            {t.icon && (
              <span style={{ color: active === t.id ? '#d6d6d6' : '#8f8f8f', display: 'inline-flex' }}>
                <Ico name={t.icon} size={12} />
              </span>
            )}
            <span className="tab-label">{t.label}</span>
          </button>
        ))}
      <div className="tab-strip-spacer" />
      <div className="tab-strip-tools">
        {right}
        <button type="button" className="icon-btn" title="Lock panel" aria-label="Lock panel">
          <Ico name="lock" size={12} />
        </button>
        <button type="button" className="icon-btn" title="Panel options" aria-label="Panel options">
          <Ico name="dotsH" size={13} />
        </button>
      </div>
      {ghost && (
        <div className="tab-ghost" style={{ left: ghost.x, top: ghost.y }}>
          <Ico name="layout" size={12} />
          <span>{ghost.label}</span>
          <span style={{ color: '#9fc4e8', fontSize: 10 }}>detach</span>
        </div>
      )}
    </div>
  )
}

function ShortcutRows({ rows }) {
  return (
    <div style={{ display: 'grid', gridTemplateColumns: 'auto 1fr', gap: '5px 18px', marginTop: 10 }}>
      {rows.map(([k, v]) => (
        <React.Fragment key={k}>
          <span style={{ fontFamily: 'var(--u-mono)', fontSize: 11, color: '#cfe4f8', whiteSpace: 'nowrap' }}>{k}</span>
          <span style={{ color: '#b8b8b8' }}>{v}</span>
        </React.Fragment>
      ))}
    </div>
  )
}

export default function App() {
  // Optional URL parameters (used by `electron . --query=... --screenshot=...`
  // for visual checks and docs): tab=console|project|scene|game, obj=<id>, play=1
  const query = typeof window !== 'undefined' ? new URLSearchParams(window.location.search) : new URLSearchParams()
  const qtab = query.get('tab')
  const qobj = query.get('obj')

  // ---- scene / selection state -------------------------------------------
  const [objects, setObjects] = useState(initialObjects)
  const [selectedId, setSelectedId] = useState(() => (qobj && initialObjects.some((o) => o.id === qobj) ? qobj : 'player'))
  const [expanded, setExpanded] = useState(() => new Set(['sample-scene', 'player', 'environment', 'ui']))
  const [hidden, setHidden] = useState(() => new Set())
  const [pickable, setPickable] = useState(() => new Set(initialObjects.filter((o) => o.kind !== 'scene').map((o) => o.id)))
  const [tool, setTool] = useState('move')
  const [activeLayer, setActiveLayer] = useState('Default')

  // ---- play mode ----------------------------------------------------------
  const [playing, setPlaying] = useState(() => query.get('play') === '1')
  const [paused, setPaused] = useState(false)
  const playStartRef = useRef(0)
  const frameRef = useRef(1)

  // ---- layout -------------------------------------------------------------
  const [layoutName, setLayoutName] = useState('Default')
  const [sizes, setSizes] = useState({ ...LAYOUTS.Default })
  const centerRef = useRef(null)
  const mainRef = useRef(null)

  // ---- tabs / floating windows -------------------------------------------
  const [mainTab, setMainTab] = useState(() => (['scene', 'game'].includes(qtab) ? qtab : query.get('play') === '1' ? 'game' : 'scene'))
  const [bottomTab, setBottomTab] = useState(() => (['project', 'console'].includes(qtab) ? qtab : 'project'))
  const [floats, setFloats] = useState(() => {
    const kinds = (query.get('float') || '').split(',').filter((k) => PANEL_TITLES[k])
    return kinds.map((kind, i) => ({
      id: `float-${i + 1}`,
      kind,
      title: PANEL_TITLES[kind],
      x: 230 + i * 34,
      y: 130 + i * 34,
      ...(FLOAT_SIZES[kind] || DEFAULT_FLOAT_SIZE),
    }))
  })
  const floatSeq = useRef(floats.length)

  // ---- project panel ------------------------------------------------------
  const [folder, setFolder] = useState('Assets/Scenes')
  const [selectedAsset, setSelectedAsset] = useState(null)
  const [assetScale, setAssetScale] = useState(1)

  // ---- console ------------------------------------------------------------
  const [logs, setLogs] = useState(() => SAMPLE_LOGS.map((l, i) => ({ ...l, id: `log-${i + 1}` })))
  const logSeq = useRef(100)
  const [consoleCollapsed, setConsoleCollapsed] = useState(false)
  const [errorPause, setErrorPause] = useState(false)
  const [consoleFilter, setConsoleFilter] = useState('all')
  const [consoleSelected, setConsoleSelected] = useState(null)

  // ---- overlays / status --------------------------------------------------
  const [paletteOpen, setPaletteOpen] = useState(() => query.get('palette') === '1')
  const [aboutOpen, setAboutOpen] = useState(false)
  const [shortcutsOpen, setShortcutsOpen] = useState(false)
  const [message, setMessage] = useState({ text: 'Ready', kind: 'idle' })
  const toastTimer = useRef(null)

  const selectedObj = useMemo(() => objects.find((o) => o.id === selectedId) || null, [objects, selectedId])

  const setStatus = useCallback((text, kind = 'idle', ms = 2600) => {
    setMessage({ text, kind })
    if (toastTimer.current) clearTimeout(toastTimer.current)
    if (ms > 0) {
      toastTimer.current = setTimeout(() => {
        setMessage({ text: 'Ready', kind: 'idle' })
      }, ms)
    }
  }, [])

  const addLog = useCallback(
    (level, text, stack = '') => {
      const entry = { id: `log-${++logSeq.current}`, level, time: nowTime(), text, stack }
      setLogs((l) => [...l, entry])
      if (level === 'error' && errorPause && playing) {
        setPaused(true)
        setStatus('Paused on error (Error Pause)', 'busy')
      }
      return entry
    },
    [errorPause, playing, setStatus],
  )

  // ---- object operations --------------------------------------------------
  const updateObject = useCallback((id, patch) => {
    setObjects((list) =>
      list.map((o) => {
        if (o.id !== id) return o
        return typeof patch === 'function' ? patch(o) : { ...o, ...patch }
      }),
    )
  }, [])

  const handleSelect = useCallback((id) => {
    setSelectedId(id)
  }, [])

  const toggleExpand = useCallback((id) => {
    setExpanded((s) => {
      const n = new Set(s)
      if (n.has(id)) n.delete(id)
      else n.add(id)
      return n
    })
  }, [])

  const toggleHidden = useCallback((id) => {
    setHidden((s) => {
      const n = new Set(s)
      if (n.has(id)) n.delete(id)
      else n.add(id)
      return n
    })
  }, [])

  const togglePickable = useCallback((id) => {
    setPickable((s) => {
      const n = new Set(s)
      if (n.has(id)) n.delete(id)
      else n.add(id)
      return n
    })
  }, [])

  const addObject = useCallback(
    (parentId) => {
      const id = uid('obj')
      const count = objects.filter((o) => o.name.startsWith('GameObject')).length + 1
      const name = `GameObject ${count}`
      const parent = objects.find((o) => o.id === parentId)
      const newObj = {
        id,
        name,
        kind: 'object',
        icon: 'mesh',
        parent: parent ? parent.id : 'sample-scene',
        children: [],
        tag: 'Untagged',
        layer: 'Default',
        static: false,
        visible: true,
        pickable: true,
        transform: { pos: parent && parent.kind !== 'scene' ? [0.5, 0, 0] : [0, 0, 0], rot: [0, 0, 0], scale: [1, 1, 1] },
        components: [{ id: 'c-transform', type: 'Transform', open: true }],
      }
      setObjects((list) => {
        const next = list.map((o) => (o.id === newObj.parent ? { ...o, children: [...(o.children || []), id] } : o))
        return [...next, newObj]
      })
      setPickable((s) => new Set([...s, id]))
      setExpanded((s) => new Set([...s, newObj.parent]))
      setSelectedId(id)
      addLog('info', `Created GameObject '${name}' under '${parent ? parent.name : 'SampleScene'}'`)
      setStatus(`Created ${name}`, 'ok')
    },
    [objects, addLog, setStatus],
  )

  const renameObject = useCallback(
    (id, name) => {
      updateObject(id, { name })
      addLog('info', `Renamed object to '${name}'`)
    },
    [updateObject, addLog],
  )

  const reparentObject = useCallback(
    (id, targetId) => {
      if (id === targetId) return
      const byId = new Map(objects.map((o) => [o.id, o]))
      const childrenOf = (pid) => objects.filter((o) => o.parent === pid).map((o) => o.id)
      // cycle guard: the target must not sit inside the dragged subtree
      const stack = [id]
      while (stack.length) {
        const cur = stack.pop()
        if (cur === targetId) return
        stack.push(...childrenOf(cur))
      }
      const target = byId.get(targetId)
      const moved = byId.get(id)
      if (!target || !moved || target.kind === 'scene' || moved.kind === 'scene') return
      setObjects((list) => {
        const without = list.map((o) => {
          if (o.id === moved.parent) return { ...o, children: (o.children || []).filter((c) => c !== id) }
          if (o.id === targetId) return { ...o, children: [...(o.children || []).filter((c) => c !== id), id] }
          return o
        })
        return without.map((o) => (o.id === id ? { ...o, parent: targetId } : o))
      })
      setExpanded((s) => new Set([...s, targetId]))
      addLog('info', `Moved '${moved.name}' under '${target.name}'`)
      setStatus(`Reparented ${moved.name} → ${target.name}`, 'ok')
    },
    [objects, addLog, setStatus],
  )

  const deleteSelected = useCallback(() => {
    const obj = objects.find((o) => o.id === selectedId)
    if (!obj || obj.kind === 'scene') return
    const removed = new Set([obj.id])
    let changed = true
    while (changed) {
      changed = false
      for (const o of objects) {
        if (!removed.has(o.id) && o.parent && removed.has(o.parent)) {
          removed.add(o.id)
          changed = true
        }
      }
    }
    setObjects((list) =>
      list
        .filter((o) => !removed.has(o.id))
        .map((o) => (o.parent && removed.has(o.parent) ? o : removed.has(o.id) ? o : o.id === obj.parent ? { ...o, children: (o.children || []).filter((c) => !removed.has(c)) } : o)),
    )
    setSelectedId(obj.parent || null)
    addLog('warn', `Deleted '${obj.name}' (${removed.size} object${removed.size === 1 ? '' : 's'})`)
    setStatus(`Deleted ${obj.name}`, 'idle')
  }, [objects, selectedId, addLog, setStatus])

  // ---- inspector edits ----------------------------------------------------
  const patchSelected = useCallback(
    (patch) => {
      if (!selectedId) return
      updateObject(selectedId, patch)
    },
    [selectedId, updateObject],
  )

  const transformSelected = useCallback(
    (kind, axis, value) => {
      if (!selectedId) return
      updateObject(selectedId, (o) => {
        const t = o.transform || { pos: [0, 0, 0], rot: [0, 0, 0], scale: [1, 1, 1] }
        const next = { ...t, [kind]: t[kind].map((v, i) => (i === axis ? value : v)) }
        return { ...o, transform: next }
      })
    },
    [selectedId, updateObject],
  )

  const setCompData = useCallback(
    (compId, key, value) => {
      if (!selectedId) return
      updateObject(selectedId, (o) => ({
        ...o,
        components: (o.components || []).map((c) => (c.id === compId ? { ...c, data: { ...(c.data || {}), [key]: value } } : c)),
      }))
    },
    [selectedId, updateObject],
  )

  const toggleComp = useCallback(
    (compId) => {
      if (!selectedId) return
      updateObject(selectedId, (o) => ({
        ...o,
        components: (o.components || []).map((c) => (c.id === compId ? { ...c, open: c.open === false } : c)),
      }))
    },
    [selectedId, updateObject],
  )

  const toggleCompEnabled = useCallback(
    (compId) => {
      if (!selectedId) return
      updateObject(selectedId, (o) => ({
        ...o,
        components: (o.components || []).map((c) => (c.id === compId ? { ...c, enabled: c.enabled === false } : c)),
      }))
    },
    [selectedId, updateObject],
  )

  const removeComp = useCallback(
    (compId) => {
      if (!selectedId) return
      updateObject(selectedId, (o) => ({
        ...o,
        components: (o.components || []).filter((c) => c.id !== compId || c.type === 'Transform' || c.type === 'Rect Transform'),
      }))
      setStatus('Removed component', 'idle')
    },
    [selectedId, updateObject, setStatus],
  )

  const addComponent = useCallback(
    (type) => {
      if (!selectedId) return
      const comp = { id: `c-${type.toLowerCase().replace(/\s+/g, '-')}-${Date.now()}`, type, open: true, script: type === 'PlayerController' }
      if (type !== 'Audio Listener') comp.data = defaultCompData(type)
      updateObject(selectedId, (o) => ({ ...o, components: [...(o.components || []), comp] }))
      addLog('info', `Added component '${type}' to '${selectedObj ? selectedObj.name : ''}'`)
      setStatus(`Added ${type}`, 'ok')
    },
    [selectedId, selectedObj, updateObject, addLog, setStatus],
  )

  // ---- play mode ----------------------------------------------------------
  const togglePlay = useCallback(() => {
    if (!playing) {
      setPlaying(true)
      setPaused(false)
      setMainTab('game')
      playStartRef.current = performance.now()
      frameRef.current = 1
      addLog('info', 'Entered Play Mode', 'BravoGE.Editor.PlayMode.Enter (PlayMode.cs:37)')
      setStatus('Play Mode started', 'ok', 1600)
    } else {
      const secs = ((performance.now() - playStartRef.current) / 1000).toFixed(1)
      setPlaying(false)
      setPaused(false)
      setMainTab('scene')
      addLog('info', `Exited Play Mode (played ${secs} s)`, 'BravoGE.Editor.PlayMode.Exit (PlayMode.cs:52)')
      setStatus('Play Mode stopped', 'idle', 1600)
    }
  }, [playing, addLog, setStatus])

  const togglePause = useCallback(() => {
    if (!playing) return
    setPaused((p) => {
      const next = !p
      addLog('info', next ? `Play Mode paused at frame ${frameRef.current}` : 'Play Mode resumed', 'BravoGE.Editor.PlayMode.Pause (PlayMode.cs:64)')
      setStatus(next ? 'Paused' : 'Resumed', next ? 'busy' : 'ok', 1400)
      return next
    })
  }, [playing, addLog, setStatus])

  const stepFrame = useCallback(() => {
    if (!playing) return
    frameRef.current += 1
    setPaused(true)
    addLog('info', `Stepped one frame (frame ${frameRef.current})`)
    setStatus(`Stepped frame ${frameRef.current}`, 'busy', 1400)
  }, [playing, addLog, setStatus])

  const saveProject = useCallback(() => {
    addLog('info', "Saved scene 'Assets/Scenes/SampleScene'", 'BravoGE.Scene.Save (Scene.cs:212)')
    setStatus('Project saved: Assets/Scenes/SampleScene', 'ok', 2200)
  }, [addLog, setStatus])

  // ---- detachable panels --------------------------------------------------
  const isDetached = useCallback((kind) => floats.some((w) => w.kind === kind), [floats])

  const detachPanel = useCallback(
    (kind, x, y) => {
      const defaults = FLOAT_SIZES[kind] || DEFAULT_FLOAT_SIZE
      const title = PANEL_TITLES[kind] || kind
      const nx = Math.max(8, Math.min(window.innerWidth - 260, x))
      const ny = Math.max(32, Math.min(window.innerHeight - 120, y))
      setFloats((f) => [...f.filter((w) => w.kind !== kind), { id: `float-${++floatSeq.current}`, kind, title, x: nx, y: ny, ...defaults }])
      setStatus(`${title} detached — drag its header to move, Dock to bring it back`, 'idle', 3000)
    },
    [setStatus],
  )

  const dockPanel = useCallback((kind) => {
    setFloats((f) => f.filter((w) => w.kind !== kind))
    setStatus(`${PANEL_TITLES[kind] || kind} docked`, 'ok', 1400)
  }, [setStatus])

  const moveFloat = useCallback((id, x, y) => {
    setFloats((f) => f.map((w) => (w.id === id ? { ...w, x, y } : w)))
  }, [])

  // ---- layout switch ------------------------------------------------------
  const applyLayout = useCallback(
    (name) => {
      const n = LAYOUTS[name] ? name : 'Default'
      setLayoutName(n)
      setSizes({ ...LAYOUTS[n] })
      setStatus(`Layout: ${n}`, 'idle', 1400)
    },
    [setStatus],
  )

  // ---- splitters ----------------------------------------------------------
  const resizeHierarchy = useCallback((deltaPx) => {
    const w = mainRef.current ? mainRef.current.getBoundingClientRect().width : window.innerWidth
    setSizes((s) => {
      const next = Math.max(12, Math.min(34, s.hierarchy + (deltaPx / w) * 100))
      return { ...s, hierarchy: next, inspector: Math.min(s.inspector, 62 - next - 20 < 16 ? 16 : Math.min(s.inspector, 100 - next - 34)) }
    })
  }, [])

  const resizeInspector = useCallback((deltaPx) => {
    const w = mainRef.current ? mainRef.current.getBoundingClientRect().width : window.innerWidth
    setSizes((s) => {
      const next = Math.max(16, Math.min(40, s.inspector - (deltaPx / w) * 100))
      return { ...s, inspector: next, hierarchy: Math.min(s.hierarchy, 100 - next - 34) }
    })
  }, [])

  const resizeCenter = useCallback((deltaPx) => {
    const h = centerRef.current ? centerRef.current.getBoundingClientRect().height : 600
    setSizes((s) => ({ ...s, scene: Math.max(35, Math.min(78, s.scene + (deltaPx / h) * 100)) }))
  }, [])

  // ---- commands / palette -------------------------------------------------
  const runCommand = useCallback(
    (cmd) => {
      switch (cmd) {
        case 'save':
          saveProject()
          break
        case 'togglePlay':
          togglePlay()
          break
        case 'pause':
          togglePause()
          break
        case 'step':
          stepFrame()
          break
        case 'deleteSelected':
          deleteSelected()
          break
        case 'addEmpty':
          addObject(selectedObj && selectedObj.kind !== 'scene' ? selectedObj.id : 'sample-scene')
          break
        case 'palette':
          setPaletteOpen(true)
          break
        case 'toggleConsole':
          if (bottomTab === 'console') setBottomTab('project')
          else setBottomTab('console')
          break
        case 'layoutDefault':
          applyLayout('Default')
          break
        case 'layoutWide':
          applyLayout('Wide')
          break
        case 'layoutTall':
          applyLayout('Tall')
          break
        case 'layoutReset':
          setFloats([])
          applyLayout('Default')
          break
        case 'shortcuts':
          setShortcutsOpen(true)
          break
        case 'about':
          setAboutOpen(true)
          break
        case 'exit':
          if (desktop) desktop.close()
          else setStatus('Exit is handled by the desktop shell', 'idle')
          break
        case 'newProject':
        case 'openProject':
          setStatus('Project dialogs are not wired in this UI replica yet', 'idle')
          break
        case 'build':
          setStatus('Build Settings are not wired in this UI replica yet', 'idle')
          break
        default:
          break
      }
    },
    [saveProject, togglePlay, togglePause, stepFrame, deleteSelected, addObject, selectedObj, bottomTab, applyLayout, setStatus],
  )

  const commands = useMemo(
    () => [
      { id: 'save', label: 'File: Save Scene', key: 'Ctrl+S', group: 'File', icon: 'script', run: () => runCommand('save') },
      { id: 'new', label: 'File: New Project', key: '', group: 'File', icon: 'plus', run: () => runCommand('newProject') },
      { id: 'open', label: 'File: Open Project', key: 'Ctrl+O', group: 'File', icon: 'folder', run: () => runCommand('openProject') },
      { id: 'build', label: 'File: Build Settings', key: 'Ctrl+Shift+B', group: 'File', icon: 'gear', run: () => runCommand('build') },
      { id: 'play', label: playing ? 'Play Mode: Stop' : 'Play Mode: Play', key: 'Ctrl+P', group: 'Play', icon: 'play', run: () => runCommand('togglePlay') },
      { id: 'pause', label: playing && paused ? 'Play Mode: Resume' : 'Play Mode: Pause', key: 'Ctrl+Shift+P', group: 'Play', icon: 'pause', run: () => runCommand('pause') },
      { id: 'step', label: 'Play Mode: Step Frame', key: '', group: 'Play', icon: 'step', run: () => runCommand('step') },
      { id: 'add', label: 'GameObject: Create Empty', key: '', group: 'Scene', icon: 'plus', run: () => runCommand('addEmpty') },
      { id: 'del', label: 'Edit: Delete Selected', key: 'Del', group: 'Scene', icon: 'close', run: () => runCommand('deleteSelected') },
      { id: 'console', label: 'Window: Toggle Console', key: 'Ctrl+Shift+C', group: 'Window', icon: 'info', run: () => runCommand('toggleConsole') },
      { id: 'detach-console', label: 'Window: Detach Console to Floating Window', key: '', group: 'Window', icon: 'detach', run: () => { if (!isDetached('console')) detachPanel('console', 260, 200) } },
      { id: 'detach-project', label: 'Window: Detach Project to Floating Window', key: '', group: 'Window', icon: 'detach', run: () => { if (!isDetached('project')) detachPanel('project', 240, 240) } },
      { id: 'detach-game', label: 'Window: Detach Game View', key: '', group: 'Window', icon: 'detach', run: () => { if (!isDetached('game')) detachPanel('game', 220, 120) } },
      { id: 'lay-def', label: 'Layout: Default', key: '', group: 'Layout', icon: 'layout', run: () => runCommand('layoutDefault') },
      { id: 'lay-wide', label: 'Layout: Wide', key: '', group: 'Layout', icon: 'layout', run: () => runCommand('layoutWide') },
      { id: 'lay-tall', label: 'Layout: Tall', key: '', group: 'Layout', icon: 'layout', run: () => runCommand('layoutTall') },
      { id: 'lay-reset', label: 'Layout: Reset Layout', key: '', group: 'Layout', icon: 'layout', run: () => runCommand('layoutReset') },
      { id: 'tool-move', label: 'Tools: Move Tool', key: 'W', group: 'Tools', icon: 'move', run: () => setTool('move') },
      { id: 'tool-rotate', label: 'Tools: Rotate Tool', key: 'E', group: 'Tools', icon: 'rotate', run: () => setTool('rotate') },
      { id: 'tool-scale', label: 'Tools: Scale Tool', key: 'R', group: 'Tools', icon: 'scale', run: () => setTool('scale') },
      { id: 'tool-rect', label: 'Tools: Rect Tool', key: 'T', group: 'Tools', icon: 'rect', run: () => setTool('rect') },
      { id: 'tool-view', label: 'Tools: View Tool', key: 'Q', group: 'Tools', icon: 'view', run: () => setTool('view') },
      { id: 'tool-transform', label: 'Tools: Transform Tool', key: 'Y', group: 'Tools', icon: 'transform', run: () => setTool('transform') },
      { id: 'shortcuts', label: 'Help: Keyboard Shortcuts', key: 'Ctrl+/', group: 'Help', icon: 'keyboard', run: () => runCommand('shortcuts') },
      { id: 'about', label: 'Help: About BravoGE', key: '', group: 'Help', icon: 'help', run: () => runCommand('about') },
    ],
    [runCommand, playing, paused, isDetached, detachPanel],
  )

  // ---- global keyboard shortcuts -----------------------------------------
  useEffect(() => {
    const onKey = (e) => {
      const t = e.target
      const typing = t && (t.tagName === 'INPUT' || t.tagName === 'TEXTAREA' || t.isContentEditable)
      const mod = e.ctrlKey || e.metaKey
      const k = e.key.length === 1 ? e.key.toLowerCase() : e.key

      if (e.key === 'Escape') {
        if (paletteOpen) setPaletteOpen(false)
        if (aboutOpen) setAboutOpen(false)
        if (shortcutsOpen) setShortcutsOpen(false)
        return
      }
      if (mod && k === 'k') {
        e.preventDefault()
        setPaletteOpen((v) => !v)
        return
      }
      if (paletteOpen) return
      if (mod && k === 's') {
        e.preventDefault()
        saveProject()
        return
      }
      if (mod && k === 'p' && e.shiftKey) {
        e.preventDefault()
        togglePause()
        return
      }
      if (mod && k === 'p') {
        e.preventDefault()
        togglePlay()
        return
      }
      if (mod && e.key === '/') {
        e.preventDefault()
        setShortcutsOpen((v) => !v)
        return
      }
      if (mod && e.shiftKey && k === 'c') {
        e.preventDefault()
        runCommand('toggleConsole')
        return
      }
      if (typing) return
      if (e.key === 'Delete' && selectedId) {
        e.preventDefault()
        deleteSelected()
        return
      }
      if (!mod && !e.altKey) {
        if (k === 'q') setTool('view')
        else if (k === 'w') setTool('move')
        else if (k === 'e') setTool('rotate')
        else if (k === 'r') setTool('scale')
        else if (k === 't') setTool('rect')
        else if (k === 'y') setTool('transform')
      }
    }
    window.addEventListener('keydown', onKey)
    return () => window.removeEventListener('keydown', onKey)
  }, [paletteOpen, aboutOpen, shortcutsOpen, selectedId, deleteSelected, saveProject, togglePause, togglePlay, runCommand])

  // ---- render helper for detachable panel bodies --------------------------
  const sceneProps = {
    objects,
    selectedId,
    onSelect: handleSelect,
    tool,
    onTool: setTool,
    hidden,
    pickable,
    playing,
  }

  const projectProps = {
    folder,
    onFolder: setFolder,
    selected: selectedAsset,
    onSelect: setSelectedAsset,
    scale: assetScale,
    onScale: setAssetScale,
  }

  const consoleProps = {
    logs,
    onClear: () => {
      setLogs([])
      setConsoleSelected(null)
    },
    collapsed: consoleCollapsed,
    onToggleCollapse: () => setConsoleCollapsed((v) => !v),
    errorPause,
    onToggleErrorPause: () => setErrorPause((v) => !v),
    filter: consoleFilter,
    onFilter: setConsoleFilter,
    selectedId: consoleSelected,
    onSelect: setConsoleSelected,
  }

  const renderBody = (kind) => {
    switch (kind) {
      case 'scene':
        return <SceneView {...sceneProps} />
      case 'game':
        return <GameView playing={playing} paused={paused} />
      case 'project':
        return <ProjectPanel {...projectProps} />
      case 'console':
        return <ConsolePanel {...consoleProps} />
      default:
        return null
    }
  }

  const dockPlaceholder = (kind) => (
    <div className="dock-placeholder">
      <div style={{ display: 'flex', flexDirection: 'column', alignItems: 'center', gap: 8 }}>
        <span>
          {PANEL_TITLES[kind]} is open in a floating window.
        </span>
        <button type="button" className="add-comp-btn" onClick={() => dockPanel(kind)}>
          Dock back
        </button>
      </div>
    </div>
  )

  const topDetached = isDetached(mainTab)
  const bottomDetached = isDetached(bottomTab)

  return (
    <div style={{ display: 'flex', flexDirection: 'column', height: '100%', background: '#191919' }}>
      <TitleBar runCommand={runCommand} />

      <SubToolbar
        playing={playing}
        paused={paused}
        onTogglePlay={togglePlay}
        onPause={togglePause}
        onStep={stepFrame}
        onOpenPalette={() => setPaletteOpen(true)}
        layoutName={layoutName}
        onLayout={applyLayout}
        activeLayer={activeLayer}
        onLayer={setActiveLayer}
      />

      <div ref={mainRef} style={{ flex: 1, minHeight: 0, display: 'flex' }}>
        {/* ---------------- Left: Hierarchy ---------------- */}
        <aside className="panel" style={{ width: `${sizes.hierarchy}%` }}>
          <TabStrip
            tabs={[{ id: 'hierarchy', label: 'Hierarchy', icon: 'layers' }]}
            active="hierarchy"
            onActivate={() => {}}
            isDetached={() => false}
          />
          <Hierarchy
            objects={objects}
            selectedId={selectedId}
            onSelect={handleSelect}
            expanded={expanded}
            onToggleExpand={toggleExpand}
            hidden={hidden}
            onToggleHidden={toggleHidden}
            pickable={pickable}
            onTogglePickable={togglePickable}
            onAddObject={addObject}
            onRename={renameObject}
            onReparent={reparentObject}
          />
        </aside>

        <Splitter orientation="v" onDelta={resizeHierarchy} />

        {/* ---------------- Centre: Scene/Game over Project/Console ---------------- */}
        <div ref={centerRef} style={{ flex: 1, minWidth: 0, minHeight: 0, display: 'flex', flexDirection: 'column' }}>
          <section className="panel" style={{ flexBasis: `${sizes.scene}%`, flexGrow: 0, flexShrink: 0 }}>
            <TabStrip
              tabs={[
                { id: 'scene', label: 'Scene', icon: 'scene' },
                { id: 'game', label: 'Game', icon: 'play', tint: true },
              ]}
              active={mainTab}
              onActivate={setMainTab}
              onDetach={detachPanel}
              isDetached={isDetached}
            />
            {topDetached ? dockPlaceholder(mainTab) : renderBody(mainTab)}
          </section>

          <Splitter orientation="h" onDelta={resizeCenter} />

          <section className="panel" style={{ flex: 1, minHeight: 0 }}>
            <TabStrip
              tabs={[
                { id: 'project', label: 'Project', icon: 'folder' },
                { id: 'console', label: 'Console', icon: 'info' },
              ]}
              active={bottomTab}
              onActivate={setBottomTab}
              onDetach={detachPanel}
              isDetached={isDetached}
            />
            {bottomDetached ? dockPlaceholder(bottomTab) : renderBody(bottomTab)}
          </section>
        </div>

        <Splitter orientation="v" onDelta={resizeInspector} />

        {/* ---------------- Right: Inspector ---------------- */}
        <aside className="panel" style={{ width: `${sizes.inspector}%` }}>
          <TabStrip
            tabs={[{ id: 'inspector', label: 'Inspector', icon: 'transform' }]}
            active="inspector"
            onActivate={() => {}}
            isDetached={() => false}
          />
          <Inspector
            obj={selectedObj}
            onPatch={patchSelected}
            onTransform={transformSelected}
            onCompData={setCompData}
            onToggleComp={toggleComp}
            onToggleCompEnabled={toggleCompEnabled}
            onRemoveComp={removeComp}
            onAddComponent={addComponent}
          />
        </aside>
      </div>

      <StatusBar
        message={message.text}
        kind={message.kind}
        selectedName={selectedObj ? selectedObj.name : ''}
        objectCount={objects.length}
        playing={playing}
        paused={paused}
      />

      {/* ---------------- Floating (detached) panels ---------------- */}
      {floats.map((w) => (
        <FloatingPanel key={w.id} win={w} onMove={(x, y) => moveFloat(w.id, x, y)} onDock={() => dockPanel(w.kind)}>
          {renderBody(w.kind)}
        </FloatingPanel>
      ))}

      {/* ---------------- Command palette ---------------- */}
      {paletteOpen && (
        <CommandPalette
          commands={commands}
          onClose={() => setPaletteOpen(false)}
          onRun={(c) => {
            if (c && c.run) c.run()
          }}
        />
      )}

      {/* ---------------- About dialog ---------------- */}
      {aboutOpen && (
        <div className="overlay" onMouseDown={(e) => e.target === e.currentTarget && setAboutOpen(false)}>
          <div className="about-box" role="dialog" aria-label="About BravoGE">
            <div style={{ display: 'flex', gap: 10, alignItems: 'center', marginBottom: 8 }}>
              <span style={{ color: '#5b9de0' }}>
                <Ico name="unity" size={28} />
              </span>
              <div>
                <h2 style={{ margin: 0 }}>{EDITOR_VERSION}</h2>
                <div style={{ fontSize: 10.5, color: '#8f8f8f' }}>A Moron Bytes Game Studio Product</div>
              </div>
            </div>
            <p>
              Unity-style dark editor shell (UI replica) built with Electron, React and Tailwind CSS. It reproduces the
              four-pane layout, Play Mode tint, Inspector scrubbing, detachable panels and console from the design brief.
            </p>
            <p>
              The Hierarchy, Scene, Inspector and Console currently show sample scene data for the UI replica; they are not
              yet wired to the C++/Qt BravoGE project format. File actions that need the engine (New/Open Project, Build
              Settings) report that they are not available here yet.
            </p>
            <div className="about-foot">
              <button type="button" className="add-comp-btn" onClick={() => setAboutOpen(false)}>
                Close
              </button>
            </div>
          </div>
        </div>
      )}

      {/* ---------------- Keyboard shortcuts dialog ---------------- */}
      {shortcutsOpen && (
        <div className="overlay" onMouseDown={(e) => e.target === e.currentTarget && setShortcutsOpen(false)}>
          <div className="about-box" style={{ width: 460 }} role="dialog" aria-label="Keyboard shortcuts">
            <h2>Keyboard Shortcuts</h2>
            <ShortcutRows
              rows={[
                ['Ctrl+S', 'Save the current scene'],
                ['Ctrl+P', 'Toggle Play Mode'],
                ['Ctrl+Shift+P', 'Pause / resume Play Mode'],
                ['Q / W / E / R / T / Y', 'View, Move, Rotate, Scale, Rect, Transform tools'],
                ['Delete', 'Remove the selected Hierarchy item'],
                ['Double-click object', 'Rename in the Hierarchy'],
                ['Drag Hierarchy row', 'Re-parent under the drop target'],
                ['Ctrl+K', 'Command palette / search'],
                ['Ctrl+Shift+C', 'Toggle the Console tab'],
                ['Ctrl+/', 'This shortcut list'],
                ['Esc', 'Close dialogs and menus'],
                ['Drag viewport / wheel', 'Orbit / zoom the Scene camera'],
                ['Drag X / Y / Z label', 'Scrub a numeric field in the Inspector'],
                ['Drag a tab header', 'Detach it into a floating window; Dock returns it'],
              ]}
            />
            <div className="about-foot">
              <button type="button" className="add-comp-btn" onClick={() => setShortcutsOpen(false)}>
                Close
              </button>
            </div>
          </div>
        </div>
      )}
    </div>
  )
}
