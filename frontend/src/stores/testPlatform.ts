import { defineStore } from 'pinia'
import { ref, computed } from 'vue'
import type { TreeNode } from '@/types/tree'
import type {
  WorkspaceTab,
  ManagedNodeStatus,
  AssemblyPresetConfig,
  ClusterProfileMeta,
  CompilerDiagnostic,
  FlowGraphSpec,
  ActiveRunState,
  TestRunSummary,
  TestRunDetailResponse,
  TestItemOutcomeRecord,
  PlanRevisionEventRecord,
  ComputedMetricRecord,
  StepLogRecord,
  AssertionResultRecord,
  MetricSeriesMeta,
  MetricSamplePoint,
  ResourcePathSuggestion
} from '@/types/platform'
import * as api from '@/services/centerApi'
import { resolveVerdictDisplay } from '@/utils/reportExporter'

const TABLE_RESOURCE_TYPES = new Set([
  'DataTable',
  'AppendOnlyDataTable',
  'StatusDataTable'
])

function extractSuggestionsFromTree(root: TreeNode | null): ResourcePathSuggestion[] {
  if (!root) return []
  const list: ResourcePathSuggestion[] = []
  const seen = new Set<string>()

  const pushUnique = (item: ResourcePathSuggestion) => {
    if (!item.path || !item.path.startsWith('/root/') || seen.has(item.path)) return
    seen.add(item.path)
    list.push(item)
  }

  const walk = (node: TreeNode, parentPath: string, inheritedOwner: string) => {
    const rawName = node.resourceName || node.name || ''
    const curPath = node.path
      ? node.path
      : parentPath
        ? `${parentPath}/${rawName}`
        : `/${rawName}`

    let owner = node.platform || inheritedOwner
    if (!owner && curPath.startsWith('/root/')) {
      const seg = curPath.slice(6).split('/')[0]
      if (seg) owner = seg
    }

    const rtype = node.resourceType
    if (rtype === 'Attribute') {
      pushUnique({
        path: curPath,
        resourceType: 'Attribute',
        nodeName: owner,
        label: rawName,
        detail: `${node.dataType || 'Attribute'}${node.readOnly !== false ? ' · 只读属性' : ' · 可写属性'}`,
        readOnly: node.readOnly,
        dataType: node.dataType
      })
    } else if (rtype === 'Command') {
      pushUnique({
        path: curPath,
        resourceType: 'Command',
        nodeName: owner,
        label: rawName,
        detail: node.description || '可执行命令',
        paramDefs: node.paramDefs,
        params: node.params
      })
    } else if (TABLE_RESOURCE_TYPES.has(rtype)) {
      const rowsNote = node.rowCount !== undefined ? ` (${node.rowCount} 行)` : ''
      pushUnique({
        path: curPath,
        resourceType: rtype,
        nodeName: owner,
        label: rawName,
        detail: `结构化数据表${rowsNote}`
      })
      pushUnique({
        path: `${curPath}.#rowCount`,
        resourceType: 'TableQuery',
        nodeName: owner,
        label: `${rawName}.#rowCount`,
        detail: '数据表总行数查询'
      })
      if (node.columns) {
        const cols = Object.keys(node.columns).slice(0, 4)
        for (const col of cols) {
          pushUnique({
            path: `${curPath}[0].${col}`,
            resourceType: 'TableQuery',
            nodeName: owner,
            label: `${rawName}[0].${col}`,
            detail: `首行字段 (${node.columns[col]})`
          })
        }
      }
    }

    if (Array.isArray(node.children)) {
      for (const ch of node.children) {
        walk(ch, curPath === '/' ? '' : curPath, owner)
      }
    }
  }

  walk(root, '', '')
  return list
}

function buildOfflineFallbackSuggestions(nodeNames: string[]): ResourcePathSuggestion[] {
  if (nodeNames.length === 0) return []
  const out: ResourcePathSuggestion[] = []
  for (const n of nodeNames) {
    out.push(
      {
        path: `/root/${n}/被测软件/宿主与进程状态/主机CPU占用率`,
        resourceType: 'Attribute',
        nodeName: n,
        label: '主机CPU占用率',
        detail: 'Double · 只读属性'
      },
      {
        path: `/root/${n}/测试站组件/网络链路控制/当前激活故障数`,
        resourceType: 'Attribute',
        nodeName: n,
        label: '当前激活故障数',
        detail: 'Int · 只读属性'
      },
      {
        path: `/root/${n}/测试站组件/网络链路控制/注入网卡延迟与丢包`,
        resourceType: 'Command',
        nodeName: n,
        label: '注入网卡延迟与丢包',
        detail: '受控业务网卡 tc netem 故障注入'
      },
      {
        path: `/root/${n}/测试站组件/网络链路控制/清除全部故障`,
        resourceType: 'Command',
        nodeName: n,
        label: '清除全部故障',
        detail: '立即清除节点激活故障'
      }
    )
  }
  return out
}

export const useTestPlatformStore = defineStore('testPlatform', () => {
  const centerHost = ref(api.DEFAULT_CENTER_HOST)
  const centerOnline = ref(false)
  const wsConnected = ref(false)
  const activeTab = ref<WorkspaceTab>('topology')
  const showRightTree = ref(false)
  const statusBanner = ref('正在连接中心编排控制端...')

  // Multi-Cluster Profile Workspace & Config Drawer State
  const workspaceEntered = ref<boolean>(false)
  const profiles = ref<ClusterProfileMeta[]>([])
  const activeProfileId = ref<string>('')
  const defaultProfileId = ref<string>('')
  const activeProfile = computed<ClusterProfileMeta | null>(
    () => profiles.value.find(p => p.id === activeProfileId.value) || null
  )
  const clusterConfigDrawerOpen = ref(false)
  const clusterConfigDrawerMode = ref<'edit' | 'create'>('edit')
  const clusterConfigDrawerTargetId = ref<string>('')

  function openClusterConfigDrawer(mode: 'edit' | 'create' = 'edit', targetProfileId?: string) {
    clusterConfigDrawerMode.value = mode
    clusterConfigDrawerTargetId.value = targetProfileId || activeProfileId.value
    clusterConfigDrawerOpen.value = true
  }

  function closeClusterConfigDrawer() {
    clusterConfigDrawerOpen.value = false
  }

  // Managed Nodes, Cluster Config & Resource Tree
  const clusterConfig = ref<Record<string, any>>({})
  const assemblyPresets = computed<AssemblyPresetConfig[]>(() =>
    Array.isArray(clusterConfig.value?.assembly_presets) ? clusterConfig.value.assembly_presets : []
  )
  const faultClearRelativePath = computed<string>(
    () => clusterConfig.value?.fault_clear_action?.relative_command_path || '测试站组件/网络链路控制/清除全部故障'
  )
  const nodes = ref<ManagedNodeStatus[]>([])
  const selectedNodeName = ref<string>('')
  const currentTree = ref<TreeNode | null>(null)
  const globalTree = ref<TreeNode | null>(null)
  const selectedTreePath = ref<string>('')
  const selectedTreeNode = ref<TreeNode | null>(null)
  const treeLoading = ref(false)

  // Test Script & Flowchart Editor
  const testcaseList = ref<{ id: string; filename: string; case_name?: string }[]>([])
  const currentTestcaseId = ref<string>('')
  const dslText = ref<string>('')
  const savedDslSnapshot = ref<string>('')
  const editorDirty = computed(() => dslText.value !== savedDslSnapshot.value)
  const flowGraph = ref<FlowGraphSpec>({
    case_name: '未命名测试用例',
    parameters: [],
    sampling_rules: [],
    event_watchers: [],
    nodes: [],
    edges: []
  })
  const diagnostics = ref<CompilerDiagnostic[]>([])
  const breakpoints = ref<Set<string>>(new Set())

  // Active Run & Single-step Debug State
  const activeRun = ref<ActiveRunState>({})

  // Live Streaming Curve & Run Telemetry (WebSocket 10089)
  const reportDataSource = ref<'live' | 'history'>('history')
  const liveRunId = ref<string>('')
  const liveSamples = ref<MetricSamplePoint[]>([])
  const liveMetricSeries = ref<MetricSeriesMeta[]>([])
  const liveStepLogs = ref<StepLogRecord[]>([])
  const liveAssertions = ref<AssertionResultRecord[]>([])
  const livePlanRevisions = ref<PlanRevisionEventRecord[]>([])
  const liveStepStartTimes = new Map<string, number>()
  const liveCompletedStepIds = new Set<string>()
  let liveDetailSyncTimer: ReturnType<typeof setTimeout> | null = null

  // Historical Test Reports & Multi-Node Sampling Curves
  const runHistory = ref<TestRunSummary[]>([])
  const selectedReportRunId = ref<string>('')
  const reportRunSummary = ref<TestRunSummary | null>(null)
  const reportComputedMetrics = ref<ComputedMetricRecord[]>([])
  const reportStepLogs = ref<StepLogRecord[]>([])
  const reportAssertions = ref<AssertionResultRecord[]>([])
  const reportMetricSeries = ref<MetricSeriesMeta[]>([])
  const reportSamples = ref<MetricSamplePoint[]>([])
  const reportTestItemOutcomes = ref<TestItemOutcomeRecord[]>([])
  const reportTableWindowSummary = ref<Record<string, any>[]>([])
  const selectedRunDetail = ref<TestRunDetailResponse | null>(null)

  let ws: WebSocket | null = null
  let pollTimer: ReturnType<typeof setInterval> | null = null
  let reconnectTimer: ReturnType<typeof setTimeout> | null = null

  const onlineNodeCount = computed(() => nodes.value.filter(n => n.online).length)
  const selectedManagedNode = computed(() =>
    nodes.value.find(n => n.name === selectedNodeName.value) || null
  )

  const knownNodeNames = computed(() => nodes.value.map(n => n.name))

  const globalResourcePaths = computed<ResourcePathSuggestion[]>(() => {
    const fromGlobal = extractSuggestionsFromTree(globalTree.value)
    const fromCurrent = extractSuggestionsFromTree(currentTree.value)
    if (fromGlobal.length === 0 && fromCurrent.length === 0) {
      return buildOfflineFallbackSuggestions(knownNodeNames.value)
    }
    const merged = new Map<string, ResourcePathSuggestion>()
    for (const item of fromGlobal) merged.set(item.path, item)
    for (const item of fromCurrent) {
      if (!merged.has(item.path)) merged.set(item.path, item)
    }
    return Array.from(merged.values())
  })

  function ensureLiveRunContext(runId?: string, autoSwitchSource = true) {
    if (!runId) return
    if (liveRunId.value !== runId) {
      liveRunId.value = runId
      liveSamples.value = []
      liveMetricSeries.value = []
      liveStepLogs.value = []
      liveAssertions.value = []
      livePlanRevisions.value = []
      liveStepStartTimes.clear()
      liveCompletedStepIds.clear()
      if (autoSwitchSource) {
        reportDataSource.value = 'live'
      }
    }
  }

  function scheduleLiveDetailSync(runId?: string) {
    if (!runId || !centerOnline.value) return
    if (liveDetailSyncTimer) return
    liveDetailSyncTimer = setTimeout(async () => {
      liveDetailSyncTimer = null
      if (!runId || liveRunId.value !== runId) return
      try {
        const detail = await api.fetchRunDetail(centerHost.value, runId)
        if (liveRunId.value !== runId) return
        if (Array.isArray(detail.step_logs) && detail.step_logs.length > 0) {
          // Merge SQLite authoritative logs while keeping any WS-only event markers not yet flushed
          const sqlKeys = new Set(detail.step_logs.map((s: StepLogRecord) => `${s.step_id}::${s.action_type}`))
          const extraEvents = liveStepLogs.value.filter(
            s => s.action_type === 'event_triggered' && !sqlKeys.has(`${s.step_id}::${s.action_type}`)
          )
          liveStepLogs.value = [...detail.step_logs, ...extraEvents]
        }
        if (Array.isArray(detail.assertion_results) && detail.assertion_results.length >= liveAssertions.value.length) {
          liveAssertions.value = detail.assertion_results
        }
      } catch {
        // Ignore transient SQLite read error during active run
      }
    }, 650)
  }

  function recordLiveStepProgress(nextRun: ActiveRunState) {
    const statuses = nextRun.step_statuses
    if (!statuses) return
    const now = Date.now()
    let newlyCompleted = false

    for (const [stepId, stObj] of Object.entries(statuses)) {
      if (!stObj) continue
      if (stObj.status === 'running' && !liveStepStartTimes.has(stepId)) {
        liveStepStartTimes.set(stepId, stObj.updated_ms || now)
      } else if ((stObj.status === 'passed' || stObj.status === 'failed') && !liveCompletedStepIds.has(stepId)) {
        liveCompletedStepIds.add(stepId)
        newlyCompleted = true

        const fnode = flowGraph.value.nodes.find(n => n.id === stepId)
        if (fnode && fnode.kind !== 'assertion' && fnode.kind !== 'join' && fnode.kind !== 'stage_header') {
          const endMs = stObj.updated_ms || now
          const startMs = liveStepStartTimes.get(stepId) || Math.max(nextRun.start_epoch_ms || endMs, endMs - 20)
          const spec = fnode.spec || {}
          let actionType = spec.action || 'command'
          if (fnode.kind === 'fault' || spec.category === 'fault') actionType = 'fault'
          else if (fnode.kind === 'condition' || spec.type === 'if_branch') actionType = 'if_branch'

          const exists = liveStepLogs.value.some(l => l.step_id === stepId)
          if (!exists) {
            liveStepLogs.value.push({
              stage: fnode.stage || nextRun.current_stage || '测试执行',
              step_id: stepId,
              step_name: fnode.label || stepId,
              node_name: fnode.node_name || '中心控制端',
              action_type: actionType,
              target_path: spec.path || '',
              ok: stObj.status === 'passed',
              message: stObj.detail || (stObj.status === 'passed' ? '步骤执行成功' : '步骤执行失败'),
              start_epoch_ms: startMs,
              end_epoch_ms: endMs,
              duration_ms: Math.max(0, endMs - startMs),
              output_json: spec.args ? JSON.stringify(spec.args) : '{}'
            })
          }
        }
      }
    }

    if (newlyCompleted && nextRun.run_id) {
      scheduleLiveDetailSync(nextRun.run_id)
    }
  }

  async function loadProfiles() {
    try {
      const res = await api.fetchProfiles(centerHost.value)
      if (Array.isArray(res?.profiles)) {
        profiles.value = res.profiles
      }
      if (res?.active_profile_id) {
        activeProfileId.value = res.active_profile_id
      }
      if (res?.default_profile_id) {
        defaultProfileId.value = res.default_profile_id
      }
    } catch (err) {
      console.warn('Load profiles failed:', err)
    }
  }

  async function loadClusterConfig() {
    try {
      const res = await api.fetchClusterConfig(centerHost.value)
      if (res?.active_profile_id) {
        activeProfileId.value = res.active_profile_id
      }
      if (res?.config && typeof res.config === 'object') {
        clusterConfig.value = res.config
      }
      if (Array.isArray(res?.nodes) && nodes.value.length === 0) {
        nodes.value = res.nodes
        if (!selectedNodeName.value && nodes.value.length > 0) {
          selectedNodeName.value = nodes.value[0].name
        }
      }
    } catch (err) {
      console.warn('Load cluster config failed:', err)
    }
  }

  async function reloadWorkspaceForActiveProfile() {
    selectedNodeName.value = ''
    selectedTreeNode.value = null
    selectedTreePath.value = ''
    currentTree.value = null
    globalTree.value = null
    currentTestcaseId.value = ''
    selectedReportRunId.value = ''
    reportRunSummary.value = null
    reportComputedMetrics.value = []
    reportStepLogs.value = []
    reportAssertions.value = []
    reportMetricSeries.value = []
    reportSamples.value = []
    reportTestItemOutcomes.value = []
    reportTableWindowSummary.value = []
    selectedRunDetail.value = null

    await Promise.all([loadProfiles(), loadClusterConfig(), refreshClusterStatus()])
    await Promise.all([
      loadGlobalTree(),
      loadResourceTree(false),
      loadTestcaseList(),
      loadRunHistory()
    ])
    if (currentTestcaseId.value) {
      await loadTestcase(currentTestcaseId.value).catch(() => {})
    } else {
      dslText.value = ''
      savedDslSnapshot.value = ''
      diagnostics.value = []
      flowGraph.value = normalizeFlowGraph(null, '未命名测试用例')
    }
  }

  async function switchProfile(profileId: string) {
    if (!profileId || profileId === activeProfileId.value) return
    const res = await api.activateProfile(centerHost.value, profileId)
    if (res?.active_profile_id) {
      activeProfileId.value = res.active_profile_id
    }
    await reloadWorkspaceForActiveProfile()
    return res
  }

  async function refreshClusterStatus() {
    try {
      const st = await api.fetchCenterStatus(centerHost.value)
      centerOnline.value = true
      nodes.value = st.nodes || []
      if (nodes.value.length > 0) {
        if (
          !selectedNodeName.value ||
          (selectedNodeName.value !== 'ALL' && !nodes.value.some(n => n.name === selectedNodeName.value))
        ) {
          selectedNodeName.value = nodes.value[0].name
        }
      }
      if (st.active_run && Object.keys(st.active_run).length > 0) {
        const prevDecisions = activeRun.value.branch_decisions || {}
        const incoming = st.active_run as ActiveRunState
        if (incoming.running && incoming.run_id) {
          ensureLiveRunContext(incoming.run_id, false)
        }
        activeRun.value = {
          ...incoming,
          branch_decisions:
            incoming.run_id === activeRun.value.run_id
              ? { ...prevDecisions, ...(incoming.branch_decisions || {}) }
              : (incoming.branch_decisions || {})
        }
      }
      statusBanner.value = `中心编排控制端在线 · 受控节点在线 ${onlineNodeCount.value}/${nodes.value.length}`
    } catch (err: any) {
      centerOnline.value = false
      statusBanner.value = `无法连接中心编排控制端 (${centerHost.value}): ${err.message}`
    }
  }

  async function loadGlobalTree() {
    if (!centerOnline.value) return
    try {
      globalTree.value = await api.fetchGlobalOrNodeTree(centerHost.value)
    } catch (err) {
      console.warn('Load global tree failed:', err)
    }
  }

  async function loadResourceTree(forceRefresh = false) {
    if (!centerOnline.value) return
    treeLoading.value = true
    try {
      const isAll = selectedNodeName.value === 'ALL'
      const target = isAll ? undefined : selectedNodeName.value
      const treeData = await api.fetchGlobalOrNodeTree(centerHost.value, target, forceRefresh)
      currentTree.value = treeData
      if (isAll) {
        globalTree.value = treeData
      } else if (!globalTree.value || forceRefresh) {
        loadGlobalTree().catch(() => {})
      }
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
      const list = await api.fetchTestcaseList(centerHost.value)
      list.sort((a, b) => a.id.localeCompare(b.id))
      testcaseList.value = list
      if (testcaseList.value.length > 0 && !testcaseList.value.some(t => t.id === currentTestcaseId.value)) {
        currentTestcaseId.value = testcaseList.value[0].id
      }
    } catch (err) {
      console.warn('Load testcases failed:', err)
    }
  }

  const flowPhaseOrder = computed<string[]>(() => {
    if (Array.isArray(flowGraph.value.phase_order) && flowGraph.value.phase_order.length > 0) {
      return flowGraph.value.phase_order
    }
    const hdrStages = flowGraph.value.nodes
      .filter(n => n.kind === 'stage_header' && n.stage)
      .map(n => n.stage)
    if (hdrStages.length > 0) {
      return Array.from(new Set(hdrStages))
    }
    return ['环境准备', '测试执行', '环境清理']
  })

  function normalizeFlowGraph(
    raw: Partial<FlowGraphSpec> | null | undefined,
    fallbackCaseName = '未命名测试用例'
  ): FlowGraphSpec {
    return {
      case_name: raw?.case_name || fallbackCaseName,
      ...(raw?._compiled_params && typeof raw._compiled_params === 'object'
        ? { _compiled_params: raw._compiled_params }
        : {}),
      ...(Array.isArray(raw?.roles) ? { roles: raw.roles } : {}),
      parameters: Array.isArray(raw?.parameters) ? raw.parameters : [],
      ...(Array.isArray(raw?.phase_order) ? { phase_order: raw.phase_order } : {}),
      ...(Array.isArray(raw?.phases) ? { phases: raw.phases } : {}),
      ...(raw?.stage_budgets && typeof raw.stage_budgets === 'object' ? { stage_budgets: raw.stage_budgets } : {}),
      sampling_rules: Array.isArray(raw?.sampling_rules) ? raw.sampling_rules : [],
      ...(raw?.table_subscriptions && typeof raw.table_subscriptions === 'object'
        ? { table_subscriptions: raw.table_subscriptions }
        : {}),
      ...(Array.isArray(raw?.subscriptions_v2) ? { subscriptions_v2: raw.subscriptions_v2 } : {}),
      ...(Array.isArray(raw?.rebind_rules) ? { rebind_rules: raw.rebind_rules } : {}),
      event_watchers: Array.isArray(raw?.event_watchers) ? raw.event_watchers : [],
      nodes: Array.isArray(raw?.nodes) ? raw.nodes : [],
      edges: Array.isArray(raw?.edges) ? raw.edges : []
    }
  }

  function markDslSaved() {
    savedDslSnapshot.value = dslText.value
  }

  async function loadTestcase(id: string) {
    currentTestcaseId.value = id
    const res = await api.fetchTestcaseDetail(centerHost.value, id)
    dslText.value = res.dsl_text || ''
    savedDslSnapshot.value = dslText.value
    if (res.compile) {
      diagnostics.value = res.compile.diagnostics || []
      flowGraph.value = normalizeFlowGraph(res.compile.flow_graph, id)
    }
  }

  async function syncDslToFlow() {
    const res = await api.compileDslScript(centerHost.value, dslText.value)
    diagnostics.value = res.diagnostics || []
    if (res.flow_graph) {
      const isSyntaxAbort = !res.ok && res.flow_graph.case_name === '语法错误待修正'
      if (!isSyntaxAbort || flowGraph.value.nodes.length === 0) {
        flowGraph.value = normalizeFlowGraph(res.flow_graph, flowGraph.value.case_name)
      }
    }
    return res
  }

  async function syncFlowToDsl() {
    const res = await api.convertFlowGraphToDsl(centerHost.value, flowGraph.value)
    diagnostics.value = res.diagnostics || []
    const isSyntaxAbort = !res.ok && res.flow_graph?.case_name === '语法错误待修正'
    if (!isSyntaxAbort) {
      dslText.value = res.dsl_text || dslText.value
      if (res.flow_graph) {
        flowGraph.value = normalizeFlowGraph(res.flow_graph, flowGraph.value.case_name)
      }
    }
    return res
  }

  async function saveCurrentTestcase(customId?: string) {
    const targetId = (customId || currentTestcaseId.value || 'custom_testcase').trim()
    const res = await api.saveTestcase(centerHost.value, targetId, dslText.value)
    currentTestcaseId.value = targetId
    if (res.compile) {
      diagnostics.value = res.compile.diagnostics || []
      if (res.compile.flow_graph) {
        const isSyntaxAbort = !res.compile.ok && res.compile.flow_graph.case_name === '语法错误待修正'
        if (!isSyntaxAbort) {
          flowGraph.value = normalizeFlowGraph(res.compile.flow_graph, flowGraph.value.case_name)
        }
      }
    }
    await loadTestcaseList()
    savedDslSnapshot.value = dslText.value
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

  function removeBreakpoint(stepId: string) {
    if (!breakpoints.value.has(stepId)) return
    const next = new Set(breakpoints.value)
    next.delete(stepId)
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
    if (res?.run_id) {
      ensureLiveRunContext(res.run_id, true)
      livePlanRevisions.value = []
      const orderedPhases = flowPhaseOrder.value
      const initStageStatuses: Record<string, string> = {}
      orderedPhases.forEach((ph, idx) => {
        initStageStatuses[ph] = idx === 0 ? 'running' : 'pending'
      })
      activeRun.value = {
        run_id: res.run_id,
        case_name: res.case_name || flowGraph.value.case_name,
        dispatch_mode: res.dispatch_mode,
        phase_order: orderedPhases,
        plan_revision: Number(res.plan_revision || 1),
        snapshot_seq: 1,
        running: true,
        current_stage: orderedPhases[0] || '环境准备',
        verdict: 'RUNNING',
        start_epoch_ms: Date.now(),
        step_statuses: {},
        branch_decisions: {},
        stage_statuses: initStageStatuses
      }
    }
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
      runHistory.value = await api.fetchRunList(centerHost.value, 200)
      if (runHistory.value.length === 0) {
        selectedReportRunId.value = ''
        reportRunSummary.value = null
        reportComputedMetrics.value = []
        reportStepLogs.value = []
        reportAssertions.value = []
        reportMetricSeries.value = []
        reportSamples.value = []
        reportTestItemOutcomes.value = []
        reportTableWindowSummary.value = []
        selectedRunDetail.value = null
      } else if (
        (!selectedReportRunId.value || !runHistory.value.some(r => r.run_id === selectedReportRunId.value)) &&
        !activeRun.value.running
      ) {
        await selectReportRun(runHistory.value[0].run_id)
      }
    } catch (err) {
      console.warn('Load run history failed:', err)
    }
  }

  async function selectReportRun(runId: string) {
    selectedReportRunId.value = runId
    reportDataSource.value = 'history'
    const detail = (await api.fetchRunDetail(centerHost.value, runId)) as TestRunDetailResponse
    reportRunSummary.value = detail.run || null
    reportComputedMetrics.value = Array.isArray(detail.computed_metrics) ? detail.computed_metrics : []
    reportStepLogs.value = detail.step_logs || []
    reportAssertions.value = detail.assertion_results || []
    reportMetricSeries.value = detail.metric_series || []
    reportTestItemOutcomes.value = Array.isArray(detail.test_item_outcomes) ? detail.test_item_outcomes : []
    reportTableWindowSummary.value = Array.isArray(detail.table_window_summary) ? detail.table_window_summary : []
    selectedRunDetail.value = {
      run: reportRunSummary.value,
      computed_metrics: reportComputedMetrics.value,
      step_logs: reportStepLogs.value,
      assertion_results: reportAssertions.value,
      metric_series: reportMetricSeries.value,
      test_item_outcomes: reportTestItemOutcomes.value,
      table_window_summary: reportTableWindowSummary.value
    }
    reportSamples.value = await api.fetchRunSamples(centerHost.value, runId, 20000)
  }

  function switchToLiveMonitor() {
    if (activeRun.value.run_id) {
      ensureLiveRunContext(activeRun.value.run_id, true)
      reportDataSource.value = 'live'
    }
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
          handleWsMessage(msg.event || msg.type, msg.data ?? msg, msg.timestamp_ms)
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

  function handleWsMessage(event: string, data: any, frameTs?: number) {
    if (event === 'node_status' && Array.isArray(data)) {
      nodes.value = data
    } else if (event === 'node_heartbeat' && data?.node_name) {
      const item = nodes.value.find(n => n.name === data.node_name)
      if (item) {
        item.online = true
        item.last_heartbeat_ms = data.timestamp_ms || frameTs || Date.now()
        if (data.host_metrics) item.host_metrics = data.host_metrics
      }
    } else if (event === 'run_progress' && data) {
      if (data.run_id) {
        ensureLiveRunContext(data.run_id, Boolean(data.running))
      }
      const prevDecisions =
        data.run_id && data.run_id === activeRun.value.run_id
          ? (activeRun.value.branch_decisions || {})
          : {}
      const mergedRun: ActiveRunState = {
        ...activeRun.value,
        ...data,
        branch_decisions: {
          ...prevDecisions,
          ...(data.branch_decisions || {})
        }
      }
      activeRun.value = mergedRun
      recordLiveStepProgress(mergedRun)
    } else if (event === 'branch_selected' && data?.step_id) {
      if (data.run_id) {
        ensureLiveRunContext(data.run_id, true)
      }
      const prevDecisions = activeRun.value.branch_decisions || {}
      const edgeLabel = data.edge_label || (data.condition_met ? '满足' : '不满足')
      activeRun.value = {
        ...activeRun.value,
        branch_decisions: {
          ...prevDecisions,
          [data.step_id]: {
            condition_met: Boolean(data.condition_met),
            branch: data.branch === 'else' ? 'else' : 'then',
            edge_label: edgeLabel,
            detail: data.detail || ''
          }
        }
      }
      const ts = frameTs || Date.now()
      const existingIdx = liveStepLogs.value.findIndex(
        s => s.step_id === data.step_id && s.action_type === 'if_branch'
      )
      const branchLog: StepLogRecord = {
        stage: data.stage || activeRun.value.current_stage || '测试执行',
        step_id: data.step_id,
        step_name: `条件分支 ${data.step_id} -> ${edgeLabel}`,
        node_name: '中心控制端',
        action_type: 'if_branch',
        target_path: '',
        ok: true,
        message: `[分支命中: ${edgeLabel}] ${data.detail || ''}`,
        start_epoch_ms: ts,
        end_epoch_ms: ts,
        duration_ms: 0,
        output_json: JSON.stringify(data)
      }
      if (existingIdx >= 0) {
        liveStepLogs.value[existingIdx] = branchLog
      } else {
        liveStepLogs.value.push(branchLog)
      }
    } else if (event === 'event_triggered' && data) {
      const rid = data.run_id || activeRun.value.run_id
      if (rid) ensureLiveRunContext(rid, false)
      const ts = Number(data.timestamp_ms || frameTs || Date.now())
      const wid = data.watcher_id || data.step_id || `EVT_${liveStepLogs.value.length + 1}`
      const msg = data.detail || data.message || data.condition_text || '后台状态监听条件命中'
      const prevStatuses = activeRun.value.step_statuses || {}
      activeRun.value = {
        ...activeRun.value,
        step_statuses: {
          ...prevStatuses,
          [wid]: {
            status: 'passed',
            detail: msg,
            updated_ms: ts
          }
        }
      }
      liveStepLogs.value.push({
        stage: data.stage || activeRun.value.current_stage || '测试执行',
        step_id: wid,
        step_name: data.name || `事件触发 (${wid})`,
        node_name: data.node_name || '事件监听器',
        action_type: 'event_triggered',
        target_path: data.path || '',
        ok: true,
        message: msg,
        start_epoch_ms: ts,
        end_epoch_ms: ts,
        duration_ms: Number(data.delay_ms || 0),
        output_json: JSON.stringify(data)
      })
      statusBanner.value = `事件触发 [${wid}]: ${msg}`
      if (rid) scheduleLiveDetailSync(rid)
    } else if (event === 'plan_revision_updated' && data) {
      const rid = data.run_id || activeRun.value.run_id || liveRunId.value
      if (rid) ensureLiveRunContext(rid, false)

      const normalizeList = (rawList: any): string[] => {
        if (!Array.isArray(rawList)) return []
        return rawList
          .map((item: any) => {
            if (typeof item === 'string') return item.trim()
            if (item && typeof item === 'object') {
              return String(
                item.item_id ||
                  item.pair_id ||
                  item.test_item ||
                  item.shard_id ||
                  item.step_id ||
                  item.item_name ||
                  ''
              ).trim()
            }
            return ''
          })
          .filter(Boolean)
      }

      const revNum = Number(
        data.plan_revision ?? data.new_plan_revision ?? (activeRun.value.plan_revision || 1)
      )
      const snapNum = Number(
        data.snapshot_seq ?? data.final_snapshot_seq ?? (activeRun.value.snapshot_seq || 1)
      )
      const autoReason =
        data.replan_total_ms !== undefined && Number.isFinite(Number(data.replan_total_ms))
          ? `活动约束子图在线重算完成（耗时 ${Number(data.replan_total_ms).toFixed(2)} ms）`
          : undefined
      const rec: PlanRevisionEventRecord = {
        run_id: rid || undefined,
        plan_revision: Number.isFinite(revNum) && revNum > 0 ? revNum : 1,
        snapshot_seq: Number.isFinite(snapNum) && snapNum > 0 ? snapNum : 1,
        target_param: data.target_param || data.rebound_param || undefined,
        old_node: data.old_node || data.fault_node || data.previous_node || undefined,
        takeover_node: data.takeover_node || data.new_node || undefined,
        cancelled_shards: normalizeList(data.cancelled_shards),
        pruned_items: normalizeList(
          data.pruned_items ?? data.pruned_optional_groups ?? data.cancelled_items
        ),
        postponed_steps: normalizeList(data.postponed_steps),
        postponed_delta_ms:
          data.postponed_delta_ms !== undefined && Number.isFinite(Number(data.postponed_delta_ms))
            ? Number(data.postponed_delta_ms)
            : undefined,
        reason: data.reason || data.detail || data.message || autoReason,
        timestamp_ms: Number(
          data.timestamp_ms || data.updated_at_epoch_ms || frameTs || Date.now()
        )
      }

      const existingIdx = livePlanRevisions.value.findIndex(
        x =>
          x.plan_revision === rec.plan_revision &&
          x.snapshot_seq === rec.snapshot_seq &&
          (x.takeover_node || '') === (rec.takeover_node || '')
      )
      if (existingIdx >= 0) {
        livePlanRevisions.value[existingIdx] = rec
      } else {
        livePlanRevisions.value = [...livePlanRevisions.value, rec]
      }

      activeRun.value = {
        ...activeRun.value,
        plan_revision: rec.plan_revision,
        snapshot_seq: rec.snapshot_seq
      }
      statusBanner.value = `动态计划修订 [Rev #${rec.plan_revision} · Snapshot #${rec.snapshot_seq}]${
        rec.takeover_node ? ` → 重绑定目标节点 ${rec.takeover_node}` : ''
      }`
      if (rid) scheduleLiveDetailSync(rid)
    } else if (event === 'table_delta_batch' && data) {
      const snapNum = Number(data.snapshot_seq || 0)
      if (
        snapNum > 1 &&
        (!data.run_id || !activeRun.value.run_id || data.run_id === activeRun.value.run_id)
      ) {
        activeRun.value = {
          ...activeRun.value,
          snapshot_seq: Math.max(Number(activeRun.value.snapshot_seq || 1), snapNum)
        }
      }
    } else if (event === 'assertion_result' && data) {
      const rid = data.run_id || activeRun.value.run_id
      if (rid) ensureLiveRunContext(rid, false)
      liveAssertions.value.push({
        stage: data.stage || activeRun.value.current_stage || '测试执行',
        assertion_id: data.assertion_id || data.step_id || 'A',
        name: data.name || data.assertion_id || '断言',
        mode: data.mode || 'immediate',
        expression: data.expression || '',
        passed: Boolean(data.passed),
        late_recovered: data.late_recovered !== undefined ? Boolean(data.late_recovered) : undefined,
        outcome: data.outcome ? String(data.outcome) : undefined,
        actual_value: String(data.actual_value ?? ''),
        expected_value: String(data.expected_value ?? ''),
        elapsed_ms: Number(data.elapsed_ms ?? 0),
        detail: data.detail || '',
        timestamp_ms: Number(data.timestamp_ms || frameTs || Date.now())
      })
    } else if (event === 'sample_batch' && data) {
      const rawBatch = Array.isArray(data.samples) ? data.samples : (Array.isArray(data) ? data : [])
      if (rawBatch.length === 0) return

      const firstRunId = rawBatch[0]?.run_id || activeRun.value.run_id || liveRunId.value
      if (firstRunId && (!activeRun.value.run_id || firstRunId === activeRun.value.run_id)) {
        ensureLiveRunContext(firstRunId, Boolean(activeRun.value.running))
      }

      const seriesCountDelta = new Map<string, { node_name: string; metric_path: string; add: number }>()
      const startEpoch = activeRun.value.start_epoch_ms || 0
      const appended: MetricSamplePoint[] = []

      for (const item of rawBatch) {
        if (!item || !item.metric_path) continue
        if (liveRunId.value && item.run_id && item.run_id !== liveRunId.value) continue

        const nodeName = item.node_name || data.node_name || '未知节点'
        const ts = Number(item.timestamp_ms || frameTs || Date.now())
        const elapsed =
          item.elapsed_run_ms !== undefined && item.elapsed_run_ms !== null
            ? Number(item.elapsed_run_ms)
            : startEpoch > 0 && ts >= startEpoch
              ? ts - startEpoch
              : 0
        const hasNum =
          item.numeric_value !== null &&
          item.numeric_value !== undefined &&
          Number.isFinite(Number(item.numeric_value))

        appended.push({
          node_name: nodeName,
          metric_path: item.metric_path,
          timestamp_ms: ts,
          elapsed_run_ms: elapsed,
          value_text: String(item.value_text ?? (hasNum ? item.numeric_value : '')),
          numeric_value: hasNum ? Number(item.numeric_value) : null
        })

        const skey = `${nodeName}::${item.metric_path}`
        const cur = seriesCountDelta.get(skey)
        if (cur) cur.add += 1
        else seriesCountDelta.set(skey, { node_name: nodeName, metric_path: item.metric_path, add: 1 })
      }

      if (appended.length > 0) {
        const combined = [...liveSamples.value, ...appended]
        liveSamples.value = combined.length > 15000 ? combined.slice(combined.length - 15000) : combined

        const nextSeries = [...liveMetricSeries.value]
        for (const delta of seriesCountDelta.values()) {
          const found = nextSeries.find(
            s => s.node_name === delta.node_name && s.metric_path === delta.metric_path
          )
          if (found) {
            found.sample_count += delta.add
          } else {
            nextSeries.push({
              node_name: delta.node_name,
              metric_path: delta.metric_path,
              sample_count: delta.add
            })
          }
        }
        liveMetricSeries.value = nextSeries
      }
    } else if (event === 'step_paused' || event === 'debug_state') {
      activeRun.value = {
        ...activeRun.value,
        debug: data
      }
    } else if (event === 'run_finished' && data) {
      const prevDecisions =
        data.run_id && data.run_id === activeRun.value.run_id
          ? (activeRun.value.branch_decisions || {})
          : {}
      activeRun.value = {
        ...activeRun.value,
        ...data,
        running: false,
        branch_decisions: {
          ...prevDecisions,
          ...(data.branch_decisions || {})
        }
      }
      const vd = resolveVerdictDisplay(data)
      statusBanner.value = `测试运行结束 [${vd.codeLabel}]: ${data.summary || ''}`
      loadRunHistory()
      if (data.run_id) {
        // Seamlessly load full SQLite report detail & derived error curves after run finishes
        selectReportRun(data.run_id).catch(() => {})
      }
      loadResourceTree(false)
      loadGlobalTree()
    } else if (event === 'manual_cmd_result') {
      loadResourceTree(false)
      loadGlobalTree()
    } else if (event === 'profile_switched' && data?.profile_id) {
      if (data.profile_id !== activeProfileId.value) {
        activeProfileId.value = data.profile_id
        reloadWorkspaceForActiveProfile().catch(() => {})
      } else {
        Promise.all([loadProfiles(), loadClusterConfig(), refreshClusterStatus(), loadTestcaseList(), loadRunHistory()]).catch(() => {})
      }
    } else if (event === 'profile_updated') {
      Promise.all([loadProfiles(), loadClusterConfig(), refreshClusterStatus(), loadTestcaseList()]).catch(() => {})
    }
  }

  function ensurePollLoop() {
    if (pollTimer) clearInterval(pollTimer)
    pollTimer = setInterval(async () => {
      await refreshClusterStatus()
      if (!workspaceEntered.value) {
        if (centerOnline.value) {
          await loadProfiles()
        }
        return
      }
      if (Object.keys(clusterConfig.value).length === 0) {
        await loadClusterConfig()
      }
      if (!activeRun.value.running) {
        await Promise.all([loadResourceTree(false), loadGlobalTree()])
      }
    }, 5000)
  }

  async function refreshLauncherState() {
    await Promise.all([loadProfiles(), refreshClusterStatus()])
  }

  async function initializeLauncher() {
    await refreshLauncherState()
    ensurePollLoop()
  }

  async function enterWorkspace(
    profileId: string,
    opts?: { jumpToMonitor?: boolean; startLocalNodes?: boolean }
  ) {
    const pid = (profileId || '').trim()
    if (!pid) throw new Error('请选择有效的目标集群配置档')

    if (pid !== activeProfileId.value && !activeRun.value.running) {
      const res = await api.activateProfile(centerHost.value, pid)
      if (res?.active_profile_id) {
        activeProfileId.value = res.active_profile_id
      }
    }

    if (opts?.startLocalNodes && window.electronAPI?.clusterStart) {
      await window.electronAPI.clusterStart({ profileId: pid })
      await new Promise((r) => setTimeout(r, 1200))
    }

    connectWebSocket()
    await reloadWorkspaceForActiveProfile()
    activeTab.value = opts?.jumpToMonitor ? 'monitor' : 'topology'
    showRightTree.value = !opts?.jumpToMonitor
    workspaceEntered.value = true
    ensurePollLoop()
  }

  async function leaveWorkspace() {
    workspaceEntered.value = false
    await refreshLauncherState()
  }

  async function initializePlatform() {
    await Promise.all([loadProfiles(), refreshClusterStatus(), loadClusterConfig()])
    connectWebSocket()
    await Promise.all([
      loadGlobalTree(),
      loadResourceTree(false),
      loadTestcaseList(),
      loadRunHistory()
    ])
    if (currentTestcaseId.value) {
      await loadTestcase(currentTestcaseId.value).catch(() => {})
    }
    ensurePollLoop()
  }

  function disposePlatform() {
    if (pollTimer) {
      clearInterval(pollTimer)
      pollTimer = null
    }
    if (liveDetailSyncTimer) {
      clearTimeout(liveDetailSyncTimer)
      liveDetailSyncTimer = null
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
    workspaceEntered,
    profiles,
    activeProfileId,
    defaultProfileId,
    activeProfile,
    clusterConfigDrawerOpen,
    clusterConfigDrawerMode,
    clusterConfigDrawerTargetId,
    openClusterConfigDrawer,
    closeClusterConfigDrawer,
    loadProfiles,
    reloadWorkspaceForActiveProfile,
    switchProfile,
    clusterConfig,
    assemblyPresets,
    faultClearRelativePath,
    nodes,
    knownNodeNames,
    onlineNodeCount,
    selectedNodeName,
    selectedManagedNode,
    currentTree,
    globalTree,
    globalResourcePaths,
    selectedTreePath,
    selectedTreeNode,
    treeLoading,
    testcaseList,
    currentTestcaseId,
    dslText,
    savedDslSnapshot,
    editorDirty,
    flowGraph,
    flowPhaseOrder,
    diagnostics,
    breakpoints,
    activeRun,
    reportDataSource,
    liveRunId,
    liveSamples,
    liveMetricSeries,
    liveStepLogs,
    liveAssertions,
    livePlanRevisions,
    runHistory,
    selectedReportRunId,
    reportRunSummary,
    reportComputedMetrics,
    reportStepLogs,
    reportAssertions,
    reportMetricSeries,
    reportSamples,
    reportTestItemOutcomes,
    reportTableWindowSummary,
    selectedRunDetail,
    refreshLauncherState,
    initializeLauncher,
    enterWorkspace,
    leaveWorkspace,
    initializePlatform,
    disposePlatform,
    refreshClusterStatus,
    loadClusterConfig,
    loadGlobalTree,
    loadResourceTree,
    selectNode,
    selectResourceItem,
    markDslSaved,
    loadTestcaseList,
    loadTestcase,
    syncDslToFlow,
    syncFlowToDsl,
    saveCurrentTestcase,
    toggleBreakpoint,
    removeBreakpoint,
    launchTestRun,
    cancelCurrentRun,
    controlDebug,
    loadRunHistory,
    selectReportRun,
    switchToLiveMonitor,
    appendDslSnippet
  }
})
