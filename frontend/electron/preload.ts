import { contextBridge, ipcRenderer } from 'electron'

contextBridge.exposeInMainWorld('electronAPI', {
  httpGet: (url: string) => ipcRenderer.invoke('http:get', { url }),
  httpPost: (url: string, body?: any) => ipcRenderer.invoke('http:post', { url, body }),
  openFile: (filters?: { name: string; extensions: string[] }[]) =>
    ipcRenderer.invoke('dialog:openFile', { filters }),
  readDefaultConfig: () => ipcRenderer.invoke('config:readDefault'),
  getVersion: () => ipcRenderer.invoke('app:getVersion'),
  clusterStart: () => ipcRenderer.invoke('cluster:start'),
  clusterStop: () => ipcRenderer.invoke('cluster:stop')
})
