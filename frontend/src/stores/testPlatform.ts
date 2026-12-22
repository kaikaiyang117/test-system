import { defineStore } from 'pinia'
import { ref, computed } from 'vue'
import type { TreeNode } from '@/types/tree'
import type {
  WorkspaceTab,
  ManagedNodeStatus,
  CompilerDiagnostic,
  FlowGraphSpec,
  ActiveRunState,
  TestRunSummary,
  StepLogRecord,
  AssertionResultRecord,
  MetricSeriesMeta,
  MetricSamplePoint
} from '@/types/platform'
import * as api from '@/services/centerApi'

export const useTestPlatformStore = defineStore('testPlatform', () => {
  const centerHost = ref(api.DEFAULT_CENTER_HOST)
  const centerOnline = ref(false)
  const wsConnected = ref(false)
  const activeTab = ref<WorkspaceTab>('topology')
  const showRightTree = ref(true)
  const statusBanner = ref('正在连接中心控制节点...')

  // 8 Managed Nodes & Resource Tree
  const nodes = ref<ManagedNodeStatus[]>([])
  const selectedNodeName = ref<string>('1号无人艇')
  const currentTree = ref<TreeNode | null>(null)
  const selectedTreePath = ref<string>('')
  const selectedTreeNode = ref<TreeNode | null>(null)
  const treeLoading = ref(false)

  // Test Script & Flowchart Editor
  const testcaseList = ref<{ id: string; filename: string }[]>([])
  const currentTestcaseId = ref<string>('tc01_cluster_baseline_health')
  const dslText = ref<string>('')
  const flowGraph = ref<FlowGraphSpec>({
    case_name: '未命名测试用例',
    sampling_rules: [],
    nodes: [],
    edges: []
  })
  const diagnostics = ref<CompilerDiagnostic[]>([])
  const breakpoints = ref<Set<string>>(new Set())

  // Active Run & Single-step Debug State
  const activeRun = ref<ActiveRunState>({})

  // Historical Test Reports & Multi-Node Sampling Curves
  const runHistory = ref<TestRunSummary[]>([])
  const selectedReportRunId = ref<string>('')
  const reportRunSummary = ref<TestRunSummary | null>(null)
  const reportStepLogs = ref<StepLogRecord[]>([])
  const reportAssertions = ref<AssertionResultRecord[]>([])
  const reportMetricSeries = ref<MetricSeriesMeta[]>([])
  const reportSamples = ref<MetricSamplePoint[]>([])

  let ws: WebSocket | null = null
  let pollTimer: ReturnType<typeof setInterval> | null = null
  let reconnectTimer: ReturnType<typeof setTimeout> | null = null

  const onlineNodeCount = computed(() => nodes.value.filter(n => n.online).length)
  const selectedManagedNode = computed(() =>
    nodes.value.find(n => n.name === selectedNodeName.value) || null
  )

  async function refreshClusterStatus() {
    try {
      const st = await api.fetchCenterStatus(centerHost.value)
      centerOnline.value = true
      nodes.value = st.nodes || []
      if (st.active_run && Object.keys(st.active_run).length > 0) {
        activeRun.value = st.active_run
      }
      statusBanner.value = `中心控制节点在线 (HTTP 10088) · 受控节点在线 ${onlineNodeCount.value}/${nodes.value.length}`
    } catch (err: any) {
      centerOnline.value = false
      statusBanner.value = `无法连接中心控制节点 (${centerHost.value}:10088): ${err.message}`
    }
  }

  async function loadResourceTree(forceRefresh = false) {
    if (!centerOnline.value) return
    treeLoading.value = true
    try {
      const target = selectedNodeName.value === 'ALL' ? undefined : selectedNodeName.value
      currentTree.value = await api.fetchGlobalOrNodeTree(centerHost.value, target, forceRefresh)
    } catch (err: any) {
      console.warn('Load tree failed:', err)
    } finally {
      treeLoading.value = false
    }
  }

  async function selectNode(name: string, forceRefresh = false) {
    selectedNodeName.value = name
    selectedTreeNode.value = null
    selectedTreePath.value = ''
    await loadResourceTree(forceRefresh)
  }

  function selectResourceItem(node: TreeNode, path: string) {
    selectedTreeNode.value = node
    selectedTreePath.value = node.path || path
  }

  async function loadTestcaseList() {
    try {
      testcaseList.value = await api.fetchTestcaseList(centerHost.value)
      if (testcaseList.value.length > 0 && !testcaseList.value.some(t => t.id === currentTestcaseId.value)) {
        currentTestcaseId.value = testcaseList.value[0].id
      }
    } catch (err) {
      console.warn('Load testcases failed:', err)
    }
  }

  async function loadTestcase(id: string) {
    currentTestcaseId.value = id
    const res = await api.fetchTestcaseDetail(centerHost.value, id)
    dslText.value = res.dsl_text || ''
    if (res.compile) {
      diagnostics.value = res.compile.diagnostics || []
      flowGraph.value = res.compile.flow_graph || { case_name: id, sampling_rules: [], nodes: [], edges: [] }
    }
  }

  async function syncDslToFlow() {
    const res = await api.compileDslScript(centerHost.value, dslText.value)
    diagnostics.value = res.diagnostics || []
    if (res.flow_graph) {
      flowGraph.value = res.flow_graph
    }
    return res
  }

  async function syncFlowToDsl() {
    const res = await api.convertFlowGraphToDsl(centerHost.value, flowGraph.value)
    dslText.value = res.dsl_text || dslText.value
    diagnostics.value = res.diagnostics || []
    if (res.flow_graph) {
      flowGraph.value = res.flow_graph
    }
    return res
  }

  async function saveCurrentTestcase(customId?: string) {
    const targetId = (customId || currentTestcaseId.value || 'custom_testcase').trim()
    const res = await api.saveTestcase(centerHost.value, targetId, dslText.value)
    currentTestcaseId.value = targetId
    if (res.compile) {
      diagnostics.value = res.compile.diagnostics || []
      flowGraph.value = res.compile.flow_graph || flowGraph.value
    }
    await loadTestcaseList()
    statusBanner.value = `已保存测试脚本与流程图: ${targetId}.tdsl`
    return res
  }

  function toggleBreakpoint(stepId: string) {
    const next = new Set(breakpoints.value)
    if (next.has(stepId)) next.delete(stepId)
    else next.add(stepId)
    breakpoints.value = next
    if (activeRun.value.running) {
      api.sendDebugAction(centerHost.value, 'set_breakpoints', Array.from(next)).catch(() => {})
    }
  }

  async function launchTestRun(singleStep: boolean) {
    const check = await syncDslToFlow()
    if (!check.ok) {
      statusBanner.value = '测试脚本存在语法或节点配置错误，请先修正后再启动'
      throw new Error(statusBanner.value)
    }
    const res = await api.startTestRun(
      centerHost.value,
      dslText.value,
      singleStep,
      Array.from(breakpoints.value)
    )
    statusBanner.value = `已启动测试运行: ${res.run_id} (${singleStep ? '单步调试模式' : '连续执行模式'})`
    await refreshClusterStatus()
    return res
  }

  async function cancelCurrentRun() {
    await api.cancelTestRun(centerHost.value)
    statusBanner.value = '已向中心控制节点发送取消任务与环境清理指令'
  }

  async function controlDebug(action: 'enable_step' | 'disable_step' | 'pause' | 'step_next' | 'resume') {
    await api.sendDebugAction(centerHost.value, action)
  }

  async function loadRunHistory() {
    try {
      runHistory.value = await api.fetchRunList(centerHost.value, 60)
      if (runHistory.value.length > 0 && !selectedReportRunId.value) {
        await selectReportRun(runHistory.value[0].run_id)
      }
    } catch (err) {
      console.warn('Load run history failed:', err)
    }
  }

  async function selectReportRun(runId: string) {
    selectedReportRunId.value = runId
    const detail = await api.fetchRunDetail(centerHost.value, runId)
    reportRunSummary.value = detail.run || null
    reportStepLogs.value = detail.step_logs || []
    reportAssertions.value = detail.assertion_results || []
    reportMetricSeries.value = detail.metric_series || []
    reportSamples.value = await api.fetchRunSamples(centerHost.value, runId, 6000)
  }

  function connectWebSocket() {
    disconnectWebSocket()
    try {
      const url = api.buildCenterWsUrl(centerHost.value)
      ws = new WebSocket(url)
      ws.onopen = () => {
        wsConnected.value = true
      }
      ws.onmessage = (ev) => {
        try {
          const msg = JSON.parse(ev.data)
          handleWsMessage(msg.event, msg.data)
        } catch {
          // ignore malformed frame
        }
      }
      ws.onclose = () => {
        wsConnected.value = false
        reconnectTimer = setTimeout(() => connectWebSocket(), 3000)
      }
      ws.onerror = () => {
        wsConnected.value = false
      }
    } catch {
      wsConnected.value = false
    }
  }

  function disconnectWebSocket() {
    if (reconnectTimer) {
      clearTimeout(reconnectTimer)
      reconnectTimer = null
    }
    if (ws) {
      ws.onclose = null
      ws.close()
      ws = null
    }
    wsConnected.value = false
  }

  function handleWsMessage(event: string, data: any) {
    if (event === 'node_status' && Array.isArray(data)) {
      nodes.value = data
    } else if (event === 'node_heartbeat' && data?.node_name) {
      const item = nodes.value.find(n => n.name === data.node_name)
      if (item) {
        item.online = true
        item.last_heartbeat_ms = data.timestamp_ms || Date.now()
        if (data.host_metrics) item.host_metrics = data.host_metrics
      }
    } else if (event === 'run_progress' && data) {
      activeRun.value = { ...activeRun.value, ...data }
    } else if (event === 'step_paused' || event === 'debug_state') {
      activeRun.value = {
        ...activeRun.value,
        debug: data
      }
    } else if (event === 'run_finished' && data) {
      activeRun.value = data
      statusBanner.value = `测试运行结束 [${data.verdict}]: ${data.summary || ''}`
      loadRunHistory()
      if (data.run_id) {
        selectReportRun(data.run_id).catch(() => {})
      }
      loadResourceTree(false)
    } else if (event === 'manual_cmd_result') {
      loadResourceTree(false)
    }
  }

  async function initializePlatform() {
    await refreshClusterStatus()
    connectWebSocket()
    await Promise.all([
      loadResourceTree(false),
      loadTestcaseList(),
      loadRunHistory()
    ])
    if (currentTestcaseId.value) {
      await loadTestcase(currentTestcaseId.value).catch(() => {})
    }
    if (pollTimer) clearInterval(pollTimer)
    pollTimer = setInterval(async () => {
      await refreshClusterStatus()
      if (!activeRun.value.running) {
        await loadResourceTree(false)
      }
    }, 5000)
  }

  function disposePlatform() {
    if (pollTimer) {
      clearInterval(pollTimer)
      pollTimer = null
    }
    disconnectWebSocket()
  }

  function appendDslSnippet(snippet: string) {
    if (!dslText.value.endsWith('\n')) dslText.value += '\n'
    dslText.value += snippet + '\n'
    activeTab.value = 'editor'
    syncDslToFlow().catch(() => {})
  }

  return {
    centerHost,
    centerOnline,
    wsConnected,
    activeTab,
    showRightTree,
    statusBanner,
    nodes,
    onlineNodeCount,
    selectedNodeName,
    selectedManagedNode,
    currentTree,
    selectedTreePath,
    selectedTreeNode,
    treeLoading,
    testcaseList,
    currentTestcaseId,
    dslText,
    flowGraph,
    diagnostics,
    breakpoints,
    activeRun,
    runHistory,
    selectedReportRunId,
    reportRunSummary,
    reportStepLogs,
    reportAssertions,
    reportMetricSeries,
    reportSamples,
    initializePlatform,
    disposePlatform,
    refreshClusterStatus,
    loadResourceTree,
    selectNode,
    selectResourceItem,
    loadTestcase,
    syncDslToFlow,
    syncFlowToDsl,
    saveCurrentTestcase,
    toggleBreakpoint,
    launchTestRun,
    cancelCurrentRun,
    controlDebug,
    loadRunHistory,
    selectReportRun,
    appendDslSnippet
  }
})
