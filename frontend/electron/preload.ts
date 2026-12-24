import { contextBridge, ipcRenderer } from 'electron'

contextBridge.exposeInMainWorld('electronAPI', {
  httpGet: (url: string, timeoutMs?: number) => ipcRenderer.invoke('http:get', { url, timeoutMs }),
  httpPost: (url: string, body?: any, timeoutMs?: number) => ipcRenderer.invoke('http:post', { url, body, timeoutMs }),
  openFile: (filters?: { name: string; extensions: string[] }[]) =>
    ipcRenderer.invoke('dialog:openFile', { filters }),
  readDefaultConfig: () => ipcRenderer.invoke('config:readDefault'),
  getVersion: () => ipcRenderer.invoke('app:getVersion'),
  clusterStart: (opts?: { profileId?: string }) => ipcRenderer.invoke('cluster:start', opts || {}),
  clusterStop: () => ipcRenderer.invoke('cluster:stop'),
  launchExternalTool: (opts: { profileId: string; toolId: string }) =>
    ipcRenderer.invoke('externalTool:launch', opts),
  openSimGui: () => ipcRenderer.invoke('simgui:open')
})
