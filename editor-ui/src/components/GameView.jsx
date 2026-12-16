import React, { useEffect, useRef, useState } from 'react'
import { Ico } from '../icons.jsx'

// ---------------------------------------------------------------------------
// Game view: renders a 160x120 indexed-palette style preview (the Bravo
// screen size) anchored in the centre, with a small display/aspect toolbar.
// The picture is sample content for the editor shell, clearly marked as a
// preview; it animates only while Play Mode is running (and not paused).
// ---------------------------------------------------------------------------

const W = 160
const H = 120

function drawFrame(ctx, t) {
  // sky
  ctx.fillStyle = '#5d93c4'
  ctx.fillRect(0, 0, W, H)
  // distant hills
  ctx.fillStyle = '#44705a'
  ctx.beginPath()
  ctx.moveTo(0, 82)
  ctx.lineTo(28, 58 + Math.sin(t * 0.4) * 1.5)
  ctx.lineTo(56, 76)
  ctx.lineTo(92, 52)
  ctx.lineTo(126, 74)
  ctx.lineTo(160, 60)
  ctx.lineTo(160, 86)
  ctx.lineTo(0, 86)
  ctx.closePath()
  ctx.fill()
  // ground
  ctx.fillStyle = '#3f7038'
  ctx.fillRect(0, 84, W, 36)
  ctx.fillStyle = '#4a8240'
  for (let i = 0; i < 16; i++) {
    const gx = (i * 37) % W
    ctx.fillRect(gx, 86 + ((i * 11) % 30), 3, 2)
  }
  // sun
  ctx.fillStyle = '#f3d67a'
  ctx.fillRect(130, 12, 10, 10)
  ctx.fillStyle = '#c9a94f'
  ctx.fillRect(132, 14, 6, 6)
  // platforms
  ctx.fillStyle = '#7a5a36'
  ctx.fillRect(14, 96, 36, 6)
  ctx.fillRect(104, 92, 38, 6)
  ctx.fillStyle = '#5c4327'
  ctx.fillRect(14, 101, 36, 1)
  ctx.fillRect(104, 97, 38, 1)
  // player
  const bob = Math.sin(t * 2) * 1
  const px = 62
  const py = 82 + bob
  ctx.fillStyle = '#1c1d22'
  ctx.fillRect(px, py, 10, 14)
  ctx.fillStyle = '#f0e8d8'
  ctx.fillRect(px + 2, py + 2, 6, 6)
  ctx.fillStyle = '#c86a3a'
  ctx.fillRect(px + 2, py + 9, 6, 4)
  // coin
  const coinY = 76 + Math.sin(t * 3) * 2
  ctx.fillStyle = '#f2c84b'
  ctx.fillRect(118, coinY, 6, 6)
  ctx.fillStyle = '#fff1a8'
  ctx.fillRect(119, coinY + 1, 2, 2)
  // HUD
  ctx.fillStyle = 'rgba(20,20,24,0.72)'
  ctx.fillRect(4, 4, 48, 12)
  ctx.fillStyle = '#f4f1e8'
  ctx.font = 'bold 8px monospace'
  ctx.textBaseline = 'top'
  ctx.fillText('SCORE 120', 8, 7)
  ctx.fillStyle = 'rgba(20,20,24,0.72)'
  ctx.fillRect(120, 4, 36, 12)
  ctx.fillText('1UP 3', 124, 7)
}

export default function GameView({ playing, paused }) {
  const canvasRef = useRef(null)
  const wrapRef = useRef(null)
  const [box, setBox] = useState({ scale: 3 })
  const [stats, setStats] = useState(false)
  const [mute, setMute] = useState(false)
  const [playFocus, setPlayFocus] = useState(false)

  useEffect(() => {
    const el = wrapRef.current
    if (!el) return undefined
    const update = () => {
      const r = el.getBoundingClientRect()
      const scale = Math.max(1, Math.min(Math.floor(r.width / W), Math.floor(r.height / H)))
      setBox({ scale })
    }
    update()
    const ro = new ResizeObserver(update)
    ro.observe(el)
    return () => ro.disconnect()
  }, [])

  useEffect(() => {
    const canvas = canvasRef.current
    if (!canvas) return undefined
    const ctx = canvas.getContext('2d')
    if (!ctx) return undefined
    ctx.imageSmoothingEnabled = false
    let raf = 0
    let t = 1.2
    const start = performance.now()
    const paint = () => {
      if (playing && !paused) t = 1.2 + (performance.now() - start) / 1000
      drawFrame(ctx, t)
      if (playing && !paused) raf = requestAnimationFrame(paint)
    }
    paint()
    return () => cancelAnimationFrame(raf)
  }, [playing, paused])

  return (
    <>
      <div className="viewport-bar">
        <button type="button" className="tb-btn" title="Display">
          <Ico name="hud" size={13} />
          <span>Display 1</span>
          <Ico name="caretDown" size={9} />
        </button>
        <button type="button" className="tb-btn" title="Aspect ratio" onClick={() => setPlayFocus((v) => !v)}>
          <span>{playFocus ? 'Aspect 16:10' : '4:3 (160x120)'}</span>
          <Ico name="caretDown" size={9} />
        </button>
        <button type="button" className={`icon-btn ${stats ? 'on' : ''}`} onClick={() => setStats((v) => !v)} title="Preview info" aria-label="Preview info">
          <Ico name="info" size={14} />
        </button>
        <button type="button" className={`icon-btn ${mute ? 'on' : ''}`} onClick={() => setMute((v) => !v)} title="Mute preview audio" aria-label="Mute preview audio">
          <Ico name="speaker" size={14} />
        </button>
        <button type="button" className={`icon-btn ${playFocus ? 'on' : ''}`} onClick={() => setPlayFocus((v) => !v)} title="Maximize On Play" aria-label="Maximize on play">
          <Ico name="rect" size={14} />
        </button>
      </div>
      <div className="game-wrap" ref={wrapRef}>
        <canvas
          ref={canvasRef}
          width={W}
          height={H}
          className="game-canvas"
          style={{ width: W * box.scale, height: H * box.scale }}
          aria-label="Game preview"
        />
        <div className="game-hint">
          {playing ? (paused ? 'Paused — press Step or Pause to resume' : 'Playing — 160×120 preview') : 'Not playing — press Play (Ctrl+P)'}
        </div>
        {stats && (
          <div style={{ position: 'absolute', left: 10, top: 10, display: 'flex', flexDirection: 'column', gap: 2 }}>
            <span className="chip">Resolution 160 x 120</span>
            <span className="chip">Palette 256 indexed</span>
            <span className="chip">Sample content (UI replica)</span>
          </div>
        )}
      </div>
    </>
  )
}
