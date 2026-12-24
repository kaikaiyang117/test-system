export interface ElectronAPI {
  httpGet: (url: string, timeoutMs?: number) => Promise<{ status: number; data: any; error: string | null }>
  httpPost: (url: string, body?: any, timeoutMs?: number) => Promise<{ status: number; data: any; error: string | null }>
  openFile: (filters?: { name: string; extensions: string[] }[]) => Promise<{ filePath: string | null; content: string | null }>
  readDefaultConfig: () => Promise<{ content: string | null; path: string | null; error: string | null }>
  getVersion: () => Promise<string>
  clusterStart: (opts?: { profileId?: string }) => Promise<{ ok: boolean; output: string }>
  clusterStop: () => Promise<{ ok: boolean; output: string }>
  launchExternalTool?: (opts: { profileId: string; toolId: string }) => Promise<{ ok: boolean; output: string }>
  openSimGui?: () => Promise<{ ok: boolean; output: string }>
}

declare global {
  interface Window {
    electronAPI?: ElectronAPI
  }
}
