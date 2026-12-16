const { contextBridge, ipcRenderer } = require('electron')

// Minimal, explicit bridge: the renderer never gets Node access.
contextBridge.exposeInMainWorld('bravoDesktop', {
  platform: process.platform,
  minimize: () => ipcRenderer.send('win:minimize'),
  toggleMaximize: () => ipcRenderer.send('win:toggle-maximize'),
  close: () => ipcRenderer.send('win:close'),
  isMaximized: () => ipcRenderer.invoke('win:is-maximized'),
  onMaximizeChange: (callback) => {
    const listener = (_event, value) => callback(Boolean(value))
    ipcRenderer.on('win:maximized', listener)
    return () => ipcRenderer.removeListener('win:maximized', listener)
  },
})
