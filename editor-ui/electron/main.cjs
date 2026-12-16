const { app, BrowserWindow, ipcMain, Menu, shell } = require('electron')
const fs = require('node:fs')
const path = require('node:path')
const { pathToFileURL } = require('node:url')

// ---------------------------------------------------------------------------
// BravoGE editor shell main process.
// Frameless window + IPC for the custom title bar, plus a deterministic
// `--screenshot=<file>` mode used for visual checks and the docs.
// ---------------------------------------------------------------------------

const argv = process.argv.slice(1)
function argValue(name) {
  const prefix = `--${name}=`
  const hit = argv.find((a) => a.startsWith(prefix))
  if (hit) return hit.slice(prefix.length)
  const idx = argv.indexOf(`--${name}`)
  if (idx >= 0 && idx + 1 < argv.length && !argv[idx + 1].startsWith('--')) return argv[idx + 1]
  return null
}

const shotRequested = argv.some((a) => a === '--screenshot' || a.startsWith('--screenshot='))
const screenshotPath = argValue('screenshot') || (shotRequested ? path.resolve('editor-screenshot.png') : null)
const shotQuery = argValue('query') || ''
const sizeArg = argValue('size') || '1600x900'
const [width, height] = sizeArg
  .toLowerCase()
  .split('x')
  .map((n) => parseInt(n, 10))
const winWidth = Number.isFinite(width) && width >= 800 ? width : 1600
const winHeight = Number.isFinite(height) && height >= 600 ? height : 900
const shotDelay = parseInt(argValue('delay') || '900', 10)

let mainWindow = null

function createWindow() {
  mainWindow = new BrowserWindow({
    width: winWidth,
    height: winHeight,
    minWidth: 1100,
    minHeight: 660,
    show: false,
    frame: false,
    backgroundColor: '#191919',
    title: 'My project - SampleScene - Windows, Mac, Linux - Unity 6',
    autoHideMenuBar: true,
    webPreferences: {
      preload: path.join(__dirname, 'preload.cjs'),
      contextIsolation: true,
      nodeIntegration: false,
      sandbox: false,
      spellcheck: false,
      backgroundThrottling: false,
    },
  })
  mainWindow.setMenuBarVisibility(false)

  const devServer = process.env.VITE_DEV_SERVER_URL
  const params = new URLSearchParams(shotQuery)
  if (devServer) {
    const url = new URL(devServer)
    for (const [k, v] of params) url.searchParams.set(k, v)
    mainWindow.loadURL(url.toString())
  } else {
    const file = path.join(__dirname, '..', 'dist', 'index.html')
    mainWindow.loadURL(pathToFileURL(file).toString() + (shotQuery ? `?${params.toString()}` : ''))
  }

  mainWindow.once('ready-to-show', () => {
    if (!screenshotPath) mainWindow.show()
  })
  mainWindow.on('maximize', () => mainWindow.webContents.send('win:maximized', true))
  mainWindow.on('unmaximize', () => mainWindow.webContents.send('win:maximized', false))
  mainWindow.on('closed', () => {
    mainWindow = null
  })

  // External links open in the default browser, never inside the editor.
  mainWindow.webContents.setWindowOpenHandler(({ url }) => {
    if (/^https?:\/\//i.test(url)) shell.openExternal(url)
    return { action: 'deny' }
  })

  if (screenshotPath) {
    mainWindow.webContents.once('did-finish-load', () => {
      setTimeout(async () => {
        try {
          const image = await mainWindow.webContents.capturePage()
          const out = path.resolve(screenshotPath)
          fs.mkdirSync(path.dirname(out), { recursive: true })
          fs.writeFileSync(out, image.toPNG())
          console.log(`screenshot: ${out}`)
        } catch (err) {
          console.error('screenshot failed:', err)
          process.exitCode = 1
        } finally {
          app.quit()
        }
      }, Math.max(100, shotDelay))
    })
  }
}

ipcMain.on('win:minimize', () => mainWindow?.minimize())
ipcMain.on('win:toggle-maximize', () => {
  if (!mainWindow) return
  if (mainWindow.isMaximized()) mainWindow.unmaximize()
  else mainWindow.maximize()
})
ipcMain.on('win:close', () => mainWindow?.close())
ipcMain.handle('win:is-maximized', () => Boolean(mainWindow?.isMaximized()))

Menu.setApplicationMenu(null)

app.whenReady().then(() => {
  createWindow()
  app.on('activate', () => {
    if (BrowserWindow.getAllWindows().length === 0) createWindow()
  })
})

app.on('window-all-closed', () => {
  if (process.platform !== 'darwin') app.quit()
})
