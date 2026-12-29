import type { TreeNode, CallHistoryRecord } from '@/types/tree'

export const DEFAULT_CENTER_HOST =
  typeof window !== 'undefined' &&
  window.location?.hostname &&
  (window.location.protocol === 'http:' || window.location.protocol === 'https:')
    ? window.location.hostname
    : '127.0.0.1'
export const CENTER_HTTP_PORT = 10088
export const CENTER_WS_PORT = 10089

export function buildCenterHttpBase(host: string): string {
  return `http://${host}:${CENTER_HTTP_PORT}`
}

export function buildCenterWsUrl(host: string): string {
  return `ws://${host}:${CENTER_WS_PORT}`
}

async function requestGet(url: string, timeoutMs = 120000): Promise<any> {
  if (window.electronAPI?.httpGet) {
    const res = await window.electronAPI.httpGet(url, timeoutMs)
    if (res.error) throw new Error(res.error)
    return res.data
  }
  const resp = await fetch(url, { signal: AbortSignal.timeout(timeoutMs) })
  if (!resp.ok) {
    const txt = await resp.text()
    throw new Error(txt || `HTTP ${resp.status}`)
  }
  return resp.json()
}

async function requestPost(url: string, body: any = {}, timeoutMs = 120000): Promise<any> {
  if (window.electronAPI?.httpPost) {
    const res = await window.electronAPI.httpPost(url, body, timeoutMs)
    if (res.error) throw new Error(res.error)
    return res.data
  }
  const resp = await fetch(url, {
    method: 'POST',
    headers: { 'Content-Type': 'application/json' },
    body: JSON.stringify(body),
    signal: AbortSignal.timeout(timeoutMs)
  })
  const data = await resp.json().catch(() => ({}))
  if (!resp.ok && data?.error) {
    throw new Error(data.error)
  }
  return data
}

export async function fetchCenterStatus(host: string) {
  return requestGet(`${buildCenterHttpBase(host)}/api/status`)
}

export async function fetchProfiles(host: string) {
  return requestGet(`${buildCenterHttpBase(host)}/api/profiles`)
}

export async function fetchProfileDetail(host: string, profileId?: string) {
  const q = profileId ? `?profile_id=${encodeURIComponent(profileId)}` : ''
  return requestGet(`${buildCenterHttpBase(host)}/api/profiles/detail${q}`)
}

export async function activateProfile(host: string, profileId: string) {
  return requestPost(`${buildCenterHttpBase(host)}/api/profiles/activate`, {
    profile_id: profileId
  })
}

export async function saveProfile(host: string, payload: Record<string, any>) {
  return requestPost(`${buildCenterHttpBase(host)}/api/profiles/save`, payload)
}

export async function deleteProfile(host: string, profileId: string, removeFiles = false) {
  return requestPost(`${buildCenterHttpBase(host)}/api/profiles/delete`, {
    profile_id: profileId,
    remove_files: removeFiles
  })
}

export async function fetchClusterConfig(host: string) {
  return requestGet(`${buildCenterHttpBase(host)}/api/cluster`)
}

export async function fetchGlobalOrNodeTree(host: string, nodeName?: string, forceRefresh = false): Promise<TreeNode> {
  const base = `${buildCenterHttpBase(host)}/api/tree`
  if (!nodeName || nodeName === 'ALL') {
    return requestGet(base)
  }
  const q = new URLSearchParams({ node: nodeName })
  if (forceRefresh) q.set('refresh', '1')
  return requestGet(`${base}?${q.toString()}`)
}

export async function fetchSingleTableRows(
  host: string,
  nodeName: string,
  tablePath: string,
  limit = 100
): Promise<{
  ok: boolean
  columns?: Record<string, string>
  rowCount?: number
  lastUpdatedMs?: number
  latestCursor?: number
  rows?: Record<string, any>[]
}> {
  const q = new URLSearchParams({
    node: nodeName,
    path: tablePath,
    limit: String(limit)
  })
  return requestGet(`${buildCenterHttpBase(host)}/api/tree/table?${q.toString()}`)
}

export async function forwardManualCommand(
  host: string,
  nodeName: string,
  path: string,
  args: Record<string, any>,
  timeoutMs?: number
) {
  const payload: Record<string, any> = {
    node_name: nodeName,
    path,
    args
  }
  if (timeoutMs && timeoutMs > 0) {
    payload.timeout_ms = timeoutMs
  }
  const reqTimeout = timeoutMs && timeoutMs > 0 ? Math.max(timeoutMs + 10000, 120000) : 120000
  return requestPost(`${buildCenterHttpBase(host)}/api/manual/command`, payload, reqTimeout)
}

export async function fetchCommandHistory(host: string, pathOrNode = '', limit = 80): Promise<CallHistoryRecord[]> {
  const q = new URLSearchParams({ limit: String(limit) })
  if (pathOrNode) q.set('path', pathOrNode)
  const res = await requestGet(`${buildCenterHttpBase(host)}/api/agents/callHistory?${q.toString()}`)
  return (res.history || []) as CallHistoryRecord[]
}

export async function fetchTestcaseList(host: string): Promise<{ id: string; filename: string; case_name?: string }[]> {
  const res = await requestGet(`${buildCenterHttpBase(host)}/api/testcases`)
  return res.testcases || []
}

export async function fetchTestcaseDetail(host: string, id: string) {
  return requestGet(`${buildCenterHttpBase(host)}/api/testcases/detail?id=${encodeURIComponent(id)}`)
}

export async function saveTestcase(host: string, id: string, dslText: string) {
  return requestPost(`${buildCenterHttpBase(host)}/api/testcases/save`, {
    id,
    dsl_text: dslText
  })
}

export async function compileDslScript(host: string, dslText: string) {
  return requestPost(`${buildCenterHttpBase(host)}/api/compiler/parse`, {
    dsl_text: dslText
  })
}

export async function convertFlowGraphToDsl(host: string, flowGraph: any) {
  return requestPost(`${buildCenterHttpBase(host)}/api/compiler/to-dsl`, {
    flow_graph: flowGraph
  })
}

export async function startTestRun(
  host: string,
  dslText: string,
  singleStep: boolean,
  breakpoints: string[]
) {
  return requestPost(`${buildCenterHttpBase(host)}/api/runs/start`, {
    dsl_text: dslText,
    single_step: singleStep,
    breakpoints
  })
}

export async function cancelTestRun(host: string) {
  return requestPost(`${buildCenterHttpBase(host)}/api/runs/cancel`, {})
}

export async function sendDebugAction(host: string, action: string, breakpoints?: string[]) {
  return requestPost(`${buildCenterHttpBase(host)}/api/debug/control`, {
    action,
    ...(breakpoints ? { breakpoints } : {})
  })
}

export async function fetchRunList(host: string, limit = 50, profileId?: string) {
  const q = new URLSearchParams({ limit: String(limit) })
  if (profileId) q.set('profile_id', profileId)
  const res = await requestGet(`${buildCenterHttpBase(host)}/api/runs?${q.toString()}`)
  return res.runs || []
}

export async function fetchRunDetail(host: string, runId: string) {
  return requestGet(`${buildCenterHttpBase(host)}/api/runs/detail?run_id=${encodeURIComponent(runId)}`)
}

export async function fetchRunSamples(host: string, runId: string, limit = 6000) {
  const res = await requestGet(
    `${buildCenterHttpBase(host)}/api/runs/samples?run_id=${encodeURIComponent(runId)}&limit=${limit}`
  )
  return res.samples || []
}


export async function fetchSubtreeCatalog(host: string, profileId?: string) {
  const q = profileId ? `?profile_id=${encodeURIComponent(profileId)}` : ''
  return requestGet(`${buildCenterHttpBase(host)}/api/subtrees${q}`)
}

export async function fetchNodeDescriptor(host: string, nodeName: string, profileId?: string) {
  const q = new URLSearchParams({ node: nodeName })
  if (profileId) q.set('profile_id', profileId)
  return requestGet(`${buildCenterHttpBase(host)}/api/cluster/node-descriptor?${q.toString()}`)
}

export async function probeManagedNode(host: string, payload: Record<string, any>) {
  return requestPost(`${buildCenterHttpBase(host)}/api/cluster/probe-node`, payload, 25000)
}

export async function previewStnPlan(host: string, payload: { dsl_text?: string; flow_graph?: any; spec?: any }) {
  return requestPost(`${buildCenterHttpBase(host)}/api/compiler/plan-preview`, payload, 25000)
}
