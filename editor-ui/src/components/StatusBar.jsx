import React from 'react'
import { EDITOR_VERSION, PROJECT_NAME, SCENE_NAME } from '../data/scene.js'

export default function StatusBar({ message, kind, selectedName, objectCount, playing, paused }) {
  return (
    <div className={`status-bar ${kind}`}>
      <span className="status-dot" />
      <span style={{ overflow: 'hidden', textOverflow: 'ellipsis', whiteSpace: 'nowrap' }}>{message}</span>
      <span className="status-right">
        {selectedName && <span>Selected: {selectedName}</span>}
        <span>{objectCount} objects</span>
        <span>Play Mode: {playing ? (paused ? 'Paused' : 'On') : 'Off'}</span>
        <span>
          {PROJECT_NAME} / {SCENE_NAME}
        </span>
        <span>{EDITOR_VERSION} — editor shell (UI replica)</span>
      </span>
    </div>
  )
}
