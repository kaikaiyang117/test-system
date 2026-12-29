import { app, BrowserWindow, ipcMain, dialog, Menu } from 'electron'
import { join, resolve, dirname, basename } from 'path'
import { readFileSync, existsSync, readdirSync, readlinkSync } from 'fs'
import { execFile, spawn } from 'child_process'
import * as http from 'http'

process.env.ELECTRON_DISABLE_SECURITY_WARNINGS = 'true'
app.commandLine.appendSwitch('disable-gpu-vsync')
app.commandLine.appendSwitch('disable-dev-shm-usage')
if (process.platform === 'linux') {
  app.commandLine.appendSwitch('no-sandbox')
  app.commandLine.appendSwitch('ignore-gpu-blocklist')
  app.commandLine.appendSwitch('enable-gpu-rasterization')
}
Menu.setApplicationMenu(null)

if (process.platform === 'win32') {
  app.setAppUserModelId('com.thesis.unmanned-cluster-test-client')
}

function resolveProjectRoot(): string {
  const envRoot = process.env.THESIS_PROJECT_ROOT?.trim()
  if (envRoot && existsSync(envRoot)) {
    return resolve(envRoot)
  }

  for (const seed of [__dirname, process.cwd()]) {
    if (!seed) continue
    let cur = resolve(seed)
    while (true) {
      if (existsSync(join(cur, 'configs/cluster_nodes.json'))) {
        return cur
      }
      const parent = dirname(cur)
      if (parent === cur) break
      cur = parent
    }
  }

  return '/home/mars/thesis-project/test-system'
}

let mainWindow: BrowserWindow | null = null
const PROJECT_ROOT = resolveProjectRoot()

function getAppIconPath() {
  const ext = process.platform === 'win32' ? '.ico' : '.png'
  return app.isPackaged
    ? join(process.resourcesPath, 'icon' + ext)
    : join(process.cwd(), 'build/icons/icon' + ext)
}

function execScript(scriptPath: string, args: string[] = []): Promise<{ ok: boolean; output: string }> {
  return new Promise((resolve) => {
    if (!existsSync(scriptPath)) {
      resolve({ ok: false, output: `未找到脚本: ${scriptPath}` })
      return
    }
    execFile('bash', [scriptPath, ...args], { timeout: 25000 }, (err, stdout, stderr) => {
      resolve({
        ok: !err,
        output: (stdout || stderr || (err ? err.message : '')).trim()
      })
    })
  })
}

function httpRequestJson(
  method: 'GET' | 'POST',
  urlStr: string,
  bodyObj?: any,
  timeoutMs = 120000
): Promise<{ status: number; data: any; error: string | null }> {
  return new Promise((resolve) => {
    try {
      const parsed = new URL(urlStr)
      const payload = bodyObj !== undefined ? JSON.stringify(bodyObj) : undefined
      const effTimeout = typeof timeoutMs === 'number' && timeoutMs > 0 ? timeoutMs : 120000
      const req = http.request(
        {
          hostname: parsed.hostname,
          port: parsed.port || 80,
          path: parsed.pathname + parsed.search,
          method,
          timeout: effTimeout,
          headers: payload
            ? {
                'Content-Type': 'application/json; charset=utf-8',
                'Content-Length': Buffer.byteLength(payload)
              }
            : {}
        },
        (res) => {
          let raw = ''
          res.setEncoding('utf-8')
          res.on('data', (chunk) => { raw += chunk })
          res.on('end', () => {
            try {
              const data = raw ? JSON.parse(raw) : {}
              resolve({ status: res.statusCode || 200, data, error: null })
            } catch (e: any) {
              resolve({ status: res.statusCode || 500, data: null, error: e.message })
            }
          })
        }
      )
      req.on('timeout', () => {
        req.destroy()
        resolve({ status: 0, data: null, error: '请求中心控制节点超时' })
      })
      req.on('error', (err) => {
        resolve({ status: 0, data: null, error: err.message })
      })
      if (payload) req.write(payload)
      req.end()
    } catch (err: any) {
      resolve({ status: 0, data: null, error: err.message })
    }
  })
}

function createWindow() {
  mainWindow = new BrowserWindow({
    width: 1520,
    height: 920,
    minWidth: 920,
    minHeight: 600,
    icon: getAppIconPath(),
    backgroundColor: '#F3F5F8',
    webPreferences: {
      preload: join(__dirname, 'preload.js'),
      contextIsolation: true,
      nodeIntegration: false
    }
  })

  if (process.env.VITE_DEV_SERVER_URL) {
    mainWindow.loadURL(process.env.VITE_DEV_SERVER_URL)
  } else {
    mainWindow.loadFile(join(__dirname, '../dist/index.html'))
  }
}

app.whenReady().then(() => {
  createWindow()
  app.on('activate', () => {
    if (BrowserWindow.getAllWindows().length === 0) createWindow()
  })
})

app.on('window-all-closed', () => {
  if (process.platform !== 'darwin') app.quit()
})

ipcMain.handle('http:get', (_evt, { url, timeoutMs }: { url: string; timeoutMs?: number }) =>
  httpRequestJson('GET', url, undefined, timeoutMs)
)
ipcMain.handle('http:post', (_evt, { url, body, timeoutMs }: { url: string; body?: any; timeoutMs?: number }) =>
  httpRequestJson('POST', url, body, timeoutMs)
)

ipcMain.handle('app:getVersion', () => app.getVersion())

ipcMain.handle('config:readDefault', () => {
  const cfgPath = join(PROJECT_ROOT, 'configs/cluster_nodes.json')
  if (existsSync(cfgPath)) {
    return { content: readFileSync(cfgPath, 'utf-8'), path: cfgPath, error: null }
  }
  return { content: null, path: null, error: '未找到默认集群配置文件' }
})

ipcMain.handle('dialog:openFile', async (_evt, { filters }: { filters?: { name: string; extensions: string[] }[] }) => {
  if (!mainWindow) return { filePath: null, content: null }
  const res = await dialog.showOpenDialog(mainWindow, {
    properties: ['openFile'],
    filters: filters || [{ name: 'Test Scripts', extensions: ['tdsl', 'json'] }]
  })
  if (res.canceled || res.filePaths.length === 0) return { filePath: null, content: null }
  const fp = res.filePaths[0]
  return { filePath: fp, content: readFileSync(fp, 'utf-8') }
})

ipcMain.handle('cluster:start', (_evt, opts?: { profileId?: string }) => {
  const args: string[] = []
  const pid = opts?.profileId?.trim() || ''
  if (pid && /^[A-Za-z0-9_-]+$/.test(pid)) {
    args.push('--profile', pid)
  }
  return execScript(join(PROJECT_ROOT, 'scripts/start_cluster.sh'), args)
})
ipcMain.handle('cluster:stop', () => execScript(join(PROJECT_ROOT, 'scripts/stop_cluster.sh')))

interface WhitelistedExternalTool {
  id: string
  label: string
  cwd: string
  command: string
  args?: string[]
  auto_open_keyword?: string
}

function isExternalToolProcessAlive(toolCwd: string, firstArg: string): boolean {
  try {
    for (const entry of readdirSync('/proc')) {
      if (!/^\d+$/.test(entry)) continue
      const pid = Number(entry)
      if (pid <= 1 || pid === process.pid) continue
      try {
        const exeName = basename(readlinkSync(`/proc/${pid}/exe`))
        const raw = readFileSync(`/proc/${pid}/cmdline`, 'utf-8').replace(/\0/g, ' ')
        if (!raw || raw.includes('smoke-test')) continue
        if (exeName === 'electron' && !raw.includes('--type=') && toolCwd && raw.includes(toolCwd)) {
          return true
        }
        if (firstArg && raw.includes(firstArg)) {
          return true
        }
      } catch {
        // Process exited or unreadable
      }
    }
  } catch {
    return false
  }
  return false
}

function launchWhitelistedExternalTool(profileId: string, toolId: string): { ok: boolean; output: string } {
  try {
    const profilesPath = join(PROJECT_ROOT, 'configs/profiles.json')
    if (!existsSync(profilesPath)) {
      return { ok: false, output: `未找到配置档注册表: ${profilesPath}` }
    }
    const registry = JSON.parse(readFileSync(profilesPath, 'utf-8'))
    const profiles = Array.isArray(registry?.profiles) ? registry.profiles : []
    const effProfileId = profileId?.trim() || registry?.default_profile_id || ''
    const matchedProfile = profiles.find((p: any) => p?.id === effProfileId)
    if (!matchedProfile) {
      return { ok: false, output: `未找到配置档: ${effProfileId}` }
    }
    const tools: WhitelistedExternalTool[] = Array.isArray(matchedProfile.external_tools)
      ? matchedProfile.external_tools
      : []
    const tool = tools.find((t) => t?.id === toolId)
    if (!tool || !tool.command) {
      return { ok: false, output: `当前配置档未注册外部联动工具: ${toolId}` }
    }

    const toolCwd = tool.cwd
      ? (tool.cwd.startsWith('/') ? tool.cwd : resolve(PROJECT_ROOT, tool.cwd))
      : PROJECT_ROOT
    if (!existsSync(toolCwd)) {
      return { ok: false, output: `外部工具工作目录不存在: ${toolCwd}` }
    }

    const toolArgs = Array.isArray(tool.args) ? tool.args.map(String) : []
    const firstArg = toolArgs[0] || ''
    if (firstArg && !firstArg.startsWith('-') && existsSync(join(toolCwd, firstArg)) === false && firstArg.includes('/')) {
      return { ok: false, output: `未找到外部工具入口文件: ${join(toolCwd, firstArg)}` }
    }

    if (isExternalToolProcessAlive(toolCwd, firstArg)) {
      return { ok: true, output: `${tool.label || tool.id}已处于打开联动状态` }
    }

    const childEnv = { ...process.env }
    delete childEnv.ELECTRON_RUN_AS_NODE
    delete childEnv.VITE_DEV_SERVER_URL
    const resolvedArgs = toolArgs.map((arg, idx) => {
      if (idx === 0 && !arg.startsWith('/') && !arg.startsWith('-') && existsSync(join(toolCwd, arg))) {
        return join(toolCwd, arg)
      }
      return arg
    })

    const child = spawn(tool.command, resolvedArgs, {
      cwd: toolCwd,
      detached: true,
      stdio: 'ignore',
      env: childEnv
    })
    child.unref()
    return { ok: true, output: `已拉起外部联动工具「${tool.label || tool.id}」(PID=${child.pid})` }
  } catch (err: any) {
    return { ok: false, output: err?.message || '启动外部联动工具失败' }
  }
}

ipcMain.handle('externalTool:launch', async (_evt, payload?: { profileId?: string; toolId?: string }) => {
  const profileId = payload?.profileId || ''
  const toolId = payload?.toolId || ''
  if (!toolId) {
    return { ok: false, output: '缺少外部工具标识 toolId' }
  }
  return launchWhitelistedExternalTool(profileId, toolId)
})

ipcMain.handle('simgui:open', async () => {
  return launchWhitelistedExternalTool('maritime-crms-8node', 'sim-3d-viewer')
})
