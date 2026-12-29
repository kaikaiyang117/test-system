import type {
  AssertionResultRecord,
  ManagedNodeStatus,
  MetricSeriesMeta,
  ResourcePathSuggestion,
  StepLogRecord,
  TestRunSummary,
  ActiveRunState
} from '@/types/platform'

const NODE_COLOR_PALETTE = [
  '#1D6FE2',
  '#15803D',
  '#2563EB',
  '#0D9488',
  '#D97706',
  '#7C3AED',
  '#0284C7',
  '#059669'
]

export function getNodeColor(nodeName: string, nodeObj?: ManagedNodeStatus | null): string {
  const cfgColor = nodeObj?.config?.lane_color || nodeObj?.lane_color
  if (typeof cfgColor === 'string' && cfgColor.trim()) return cfgColor.trim()
  let h = 0
  for (let i = 0; i < nodeName.length; i++) {
    h = (h * 31 + nodeName.charCodeAt(i)) >>> 0
  }
  return NODE_COLOR_PALETTE[h % NODE_COLOR_PALETTE.length]
}

export function getNodeCategoryLabel(nodeName: string, nodeObj?: ManagedNodeStatus | null): string {
  const cfgLbl = nodeObj?.config?.category_label || nodeObj?.category_label
  if (typeof cfgLbl === 'string' && cfgLbl.trim()) return cfgLbl.trim()
  if (nodeObj?.type === 'SIM') return '仿真节点'
  if (nodeObj?.type === 'VIS') return '指挥节点'
  if (nodeObj?.type === 'RPI') return '执行节点'
  if (nodeName === '全局编排判定') return '全局条件判定'
  return '业务节点'
}

export function pickDefaultNodeName(nodeOptions: string[], preferred?: string): string {
  if (preferred && nodeOptions.includes(preferred)) return preferred
  return nodeOptions[0] || ''
}

export function canonicalizeResourcePath(raw: string | null | undefined): string {
  const s = (raw || '').trim()
  if (!s) return ''
  if (s.startsWith('/root/')) return s
  if (s.startsWith('/') && !s.startsWith('/测试站组件/') && !s.startsWith('/被测软件/')) {
    return `/root${s}`
  }
  return s
}

export function toShortDslGlobalPath(raw: string | null | undefined): string {
  const s = (raw || '').trim()
  if (s.startsWith('/root/')) return s.slice(5)
  return s
}

export function toNodeLocalDslPath(raw: string | null | undefined): string {
  const s = (raw || '').trim()
  if (s.startsWith('/root/')) {
    const rest = s.slice(6)
    const slash = rest.indexOf('/')
    return slash >= 0 ? rest.slice(slash) : `/${rest}`
  }
  if (s.startsWith('/测试站组件/') || s.startsWith('/被测软件/')) return s
  if (s.startsWith('/')) {
    const rest = s.slice(1)
    const slash = rest.indexOf('/')
    return slash >= 0 ? rest.slice(slash) : s
  }
  return s
}

export function pickDefaultSuggestionPath(
  suggestions: ResourcePathSuggestion[],
  nodeName: string,
  kind: 'command' | 'fault' | 'readable' | 'reference'
): string {
  const nodePrefix = nodeName ? `/root/${nodeName}/` : '/root/'
  if (kind === 'fault') {
    const hit =
      suggestions.find(s => s.nodeName === nodeName && s.resourceType === 'Command' && isFaultActionText(s.path)) ||
      suggestions.find(s => s.resourceType === 'Command' && isFaultActionText(s.path))
    return hit?.path || `${nodePrefix}测试站组件/网络链路控制/暂停业务进程`
  }
  if (kind === 'command') {
    const hit =
      suggestions.find(s => s.nodeName === nodeName && s.resourceType === 'Command' && !isFaultActionText(s.path)) ||
      suggestions.find(s => s.resourceType === 'Command' && !isFaultActionText(s.path)) ||
      suggestions.find(s => s.resourceType === 'Command')
    return hit?.path || `${nodePrefix}测试站组件/网络链路控制/清除全部故障`
  }
  if (kind === 'reference') {
    const hit =
      suggestions.find(s => s.nodeName !== nodeName && s.resourceType === 'Attribute' && s.dataType === 'Double') ||
      suggestions.find(s => s.resourceType === 'Attribute')
    return hit?.path || '/root/<参考节点>/<参考属性>'
  }
  // readable
  const businessHit = suggestions.find(
    s =>
      s.nodeName === nodeName &&
      s.resourceType === 'Attribute' &&
      !isResourceOverheadMetric(s.path) &&
      !s.path.includes('网络链路控制') &&
      !s.path.includes('故障注入控制') &&
      !s.path.includes('指令执行记录')
  )
  const anyAttr = suggestions.find(s => s.nodeName === nodeName && s.resourceType === 'Attribute')
  return businessHit?.path || anyAttr?.path || `${nodePrefix}被测软件/宿主与进程状态/主机CPU占用率`
}

/**
 * 仅用于 UI 界面展示层的文本规范化辅助函数，绝不修改发往后端 API 或 .tdsl 脚本中的真实路径。
 */
export function sanitizeDisplayText(raw: string | null | undefined): string {
  if (!raw) return ''
  return String(raw)
}

export function isFaultClearOrRecoveryText(text: string | null | undefined): boolean {
  const p = text || ''
  return (
    p.includes('清除全部故障') ||
    p.includes('恢复业务容器') ||
    p.includes('恢复业务进程') ||
    p.includes('恢复服务单元') ||
    p.includes('启动业务容器') ||
    p.includes('启动业务进程') ||
    p.includes('启动服务单元')
  )
}

export function isFaultActionText(text: string | null | undefined): boolean {
  const p = text || ''
  if (!p || isFaultClearOrRecoveryText(p)) return false
  return (
    p.includes('网络链路控制/注入') ||
    p.includes('故障注入控制/注入') ||
    p.includes('故障注入') ||
    p.includes('注入故障') ||
    p.includes('注入网卡') ||
    p.includes('暂停业务容器') ||
    p.includes('重启业务容器') ||
    p.includes('停止业务容器') ||
    p.includes('暂停业务进程') ||
    p.includes('重启业务进程') ||
    p.includes('停止业务进程') ||
    p.includes('暂停服务单元') ||
    p.includes('停止服务单元') ||
    p.includes('重启服务单元')
  )
}

export function shortMetricDisplayName(metricPath: string): string {
  if (!metricPath) return ''
  const parts = metricPath.split('/').filter(Boolean)
  const last = parts[parts.length - 1] || metricPath
  return sanitizeDisplayText(last)
}

export function inferMetricUnit(metricPath: string, fallbackUnit = ''): string {
  if (fallbackUnit) return fallbackUnit
  const p = metricPath || ''
  if (p.includes('占用率') || p.includes('百分比') || p.endsWith('%') || p.includes('丢包率')) return '%'
  if (p.endsWith('MB') || p.includes('内存MB') || p.includes('可用内存')) return 'MB'
  if (p.endsWith('ms') || p.includes('耗时ms') || p.includes('延迟ms')) return 'ms'
  if (p.includes('误差') || p.endsWith('真值m') || p.endsWith('坐标m') || /[^a-zA-Z]m$/.test(p)) return 'm'
  if (p.includes('故障数') || p.includes('节点数')) return '个'
  if (p.includes('#rowCount') || p.includes('行数')) return '行'
  if (p.includes('置信度')) return ''
  return ''
}

export function isResourceOverheadMetric(metricPath: string): boolean {
  const p = metricPath || ''
  return (
    p.includes('主机CPU') ||
    p.includes('主机内存') ||
    p.includes('容器CPU') ||
    p.includes('容器内存') ||
    p.includes('进程CPU') ||
    p.includes('进程内存') ||
    p.includes('可用内存') ||
    p.includes('业务容器CPU') ||
    p.includes('业务容器内存') ||
    p.includes('业务进程CPU') ||
    p.includes('业务进程内存')
  )
}

export function seriesKeyOf(s: { node_name: string; metric_path: string }): string {
  return `${s.node_name}::${s.metric_path}`
}

export interface SmartDefaultSeriesOptions {
  metricRules?: Record<string, any>[]
  assertions?: Array<{ expression?: string }>
}

function collectReferencedPriorityPaths(opts?: SmartDefaultSeriesOptions): Set<string> {
  const out = new Set<string>()
  if (Array.isArray(opts?.metricRules)) {
    for (const r of opts!.metricRules!) {
      if (!r || typeof r !== 'object') continue
      for (const k of ['derived_sample_path', 'truth_x_path', 'truth_y_path']) {
        if (typeof r[k] === 'string' && r[k].startsWith('/root/')) out.add(r[k])
      }
      if (Array.isArray(r.candidate_sources)) {
        for (const cs of r.candidate_sources) {
          for (const k of ['x_path', 'y_path', 'valid_path']) {
            if (typeof cs?.[k] === 'string' && cs[k].startsWith('/root/')) out.add(cs[k])
          }
        }
      }
    }
  }
  if (Array.isArray(opts?.assertions)) {
    for (const a of opts!.assertions!) {
      const expr = a?.expression || ''
      const matches = expr.match(/(?:\/root\/[^\s=!<>()&|[\]:;,"']+|\/[^/\s=!<>()&|[\]:;,"']+\/(?:被测软件|测试站组件)\/[^\s=!<>()&|[\]:;,"']+)/g)
      if (matches) {
        for (const m of matches) {
          const canon = canonicalizeResourcePath(m)
          if (!isResourceOverheadMetric(canon) && !canon.includes('当前激活故障数')) {
            out.add(canon)
          }
        }
      }
    }
  }
  return out
}

/**
 * 智能默认曲线勾选策略（严格控制最多 2~3 条，绝不画 8~11 条毛线团，且绝不默认将内存 MB 与 CPU % 混在同一左轴）：
 * 1. 优先派生核心误差指标及当前集群 metric_rules / 断言引用的业务数值指标（最多 2 条 + 1 条 当前激活故障数）；
 * 2. 其次普通业务状态遥测曲线（非主机/实例 CPU 与内存、非激活故障数）最多 2 条 + 1 条 当前激活故障数；
 * 3. 若仅有主机/实例监控序列与故障数，默认仅选最多 2 个节点的业务实例 CPU 占用率（或主机 CPU 占用率）+ 1 条 当前激活故障数。
 */
export function buildSmartDefaultSeriesMap(
  seriesList: MetricSeriesMeta[],
  options?: SmartDefaultSeriesOptions
): Record<string, boolean> {
  const result: Record<string, boolean> = {}
  for (const s of seriesList) {
    result[seriesKeyOf(s)] = false
  }
  if (seriesList.length === 0) return result

  const priorityPaths = collectReferencedPriorityPaths(options)
  const faultSeries = seriesList.filter(s => s.metric_path.includes('当前激活故障数'))
  const derivedSeries = seriesList.filter(
    s =>
      s.node_name === '中心评估指标' ||
      s.metric_path.includes('定位误差') ||
      s.metric_path.includes('跟踪误差') ||
      (priorityPaths.has(s.metric_path) && !isResourceOverheadMetric(s.metric_path))
  )
  const businessSeries = seriesList.filter(
    s =>
      !s.metric_path.includes('当前激活故障数') &&
      !isResourceOverheadMetric(s.metric_path) &&
      !derivedSeries.includes(s)
  )

  const picked: MetricSeriesMeta[] = []

  if (derivedSeries.length > 0) {
    picked.push(...derivedSeries.slice(0, 2))
    if (faultSeries.length > 0 && picked.length < 3) {
      picked.push(faultSeries[0])
    }
  } else if (businessSeries.length > 0) {
    picked.push(...businessSeries.slice(0, 2))
    if (faultSeries.length > 0 && picked.length < 3) {
      picked.push(faultSeries[0])
    }
  } else {
    // 仅有进程/容器/主机监控与故障数：只挑 CPU%，严禁混勾内存 MB！
    const instanceCpu = seriesList.filter(
      s =>
        s.metric_path.includes('容器CPU') ||
        s.metric_path.includes('业务容器CPU') ||
        s.metric_path.includes('业务进程CPU') ||
        s.metric_path.includes('进程CPU')
    )
    const hostCpu = seriesList.filter(s => s.metric_path.includes('主机CPU占用率'))
    const cpuCandidates = instanceCpu.length > 0 ? instanceCpu : hostCpu
    picked.push(...cpuCandidates.slice(0, 2))
    if (faultSeries.length > 0 && picked.length < 3) {
      picked.push(faultSeries[0])
    }
  }

  // 保底：如果极端情况一条都没命中，只勾第 1 条
  if (picked.length === 0 && seriesList.length > 0) {
    picked.push(seriesList[0])
  }

  for (const s of picked.slice(0, 3)) {
    result[seriesKeyOf(s)] = true
  }
  return result
}

/**
 * 将底层断言表达式转换为人类易读描述：
 * 例如 `/root/node_1/业务状态/业务服务在线 == 1 && /root/node_1/业务状态/协议桥接状态 == "在线已连接"`
 * -> `node_1：业务服务在线 = 1，协议桥接状态 = "在线已连接"`
 */
export function formatHumanAssertionExpression(expr: string): string {
  if (!expr || !expr.trim()) return '状态核查条件'
  const raw = expr.trim()

  // 按 && 或 || 拆分（保留逻辑连接词语义）
  const hasOr = raw.includes('||') && !raw.includes('&&')
  const parts = hasOr ? raw.split(/\s*\|\|\s*/) : raw.split(/\s*&&\s*/)

  interface ParsedClause {
    node: string
    field: string
    op: string
    val: string
  }

  const parsed: ParsedClause[] = []
  for (const part of parts) {
    const cleanPart = part.replace(/^\(+|\)+$/g, '').trim()
    const absMatch = cleanPart.match(/^abs_diff\(\s*([^,]+?)\s*,\s*([^)]+?)\s*\)\s*(<=|<|>=|>|==)\s*(.+)$/)
    if (absMatch) {
      const lhsCanon = canonicalizeResourcePath(absMatch[1].trim())
      const rhsCanon = canonicalizeResourcePath(absMatch[2].trim())
      const lhsM = lhsCanon.match(/^\/root\/([^/\s]+)\/(.+)$/)
      const rhsM = rhsCanon.match(/^\/root\/([^/\s]+)\/(.+)$/)
      const lhsNode = lhsM ? lhsM[1] : ''
      const lhsField = lhsM ? (lhsM[2].split('/').filter(Boolean).pop() || lhsM[2]) : absMatch[1].trim()
      const rhsField = rhsM ? (rhsM[2].split('/').filter(Boolean).pop() || rhsM[2]) : absMatch[2].trim()
      parsed.push({
        node: sanitizeDisplayText(lhsNode),
        field: sanitizeDisplayText(`${lhsField} 与 ${rhsField} 误差`),
        op: absMatch[3],
        val: sanitizeDisplayText(absMatch[4].trim())
      })
      continue
    }
    const m = cleanPart.match(/^(?:\/root)?\/([^/\s]+)\/(.+?)\s*(==|!=|>=|<=|>|<|\bcontains\b)\s*(.+)$/)
    if (m) {
      const node = m[1]
      const subPath = m[2]
      const segs = subPath.split('/').filter(Boolean)
      let field = segs[segs.length - 1] || subPath
      field = field.replace('.#rowCount', ' 行数')
      const op = m[3] === '==' ? '=' : m[3] === 'contains' ? '包含' : m[3]
      const val = sanitizeDisplayText(m[4].trim())
      parsed.push({
        node: sanitizeDisplayText(node),
        field: sanitizeDisplayText(field),
        op,
        val
      })
    } else {
      parsed.push({
        node: '',
        field: sanitizeDisplayText(cleanPart.replace(/\s*==\s*/g, ' = ')),
        op: '',
        val: ''
      })
    }
  }

  if (parsed.length === 0) return sanitizeDisplayText(raw)

  // 按节点聚合连续子句
  const nonEmptyNodes = parsed.map(p => p.node).filter(Boolean)
  const uniqueNodes = Array.from(new Set(nonEmptyNodes))
  const joiner = hasOr ? ' 或 ' : '，'

  if (uniqueNodes.length === 1 && parsed.every(p => p.node === uniqueNodes[0])) {
    const items = parsed.map(p => (p.op ? `${p.field} ${p.op} ${p.val}` : p.field))
    return `${uniqueNodes[0]}：${items.join(joiner)}`
  }

  return parsed
    .map(p => {
      if (!p.node) return p.field
      return p.op ? `${p.node} · ${p.field} ${p.op} ${p.val}` : `${p.node} · ${p.field}`
    })
    .join(hasOr ? ' 或 ' : '；')
}

/**
 * 清洗 C++ 内部求值调试串（如 `✓ 复合条件满足: (条件满足 (1 == 1)) && (条件满足 (在线已连接 == 在线已连接))`）
 */
export function formatHumanAssertionDetail(a: Pick<AssertionResultRecord, 'passed' | 'actual_value' | 'expected_value' | 'detail'>): string {
  const detail = (a.detail || '').trim()

  if (a.passed) {
    // 提取 `(实际值 == 期望值)` 或 `条件满足 (x op y)` 中的左值作为实测值列表
    const matches = Array.from(detail.matchAll(/条件满足\s*\(([^()]+?)\s*(?:==|!=|>=|<=|>|<)\s*([^()]+?)\)/g))
    if (matches.length > 0) {
      const vals = matches.map(m => sanitizeDisplayText(m[1].trim().replace(/^"|"$/g, '')))
      return `核查通过（实测值：${vals.join('，')}）`
    }
    if (a.actual_value && a.actual_value !== '-' && a.actual_value !== '') {
      return `核查通过（实测值：${sanitizeDisplayText(a.actual_value)}）`
    }
    return '核查通过'
  }

  // 未通过情形：优先提取不满足子句
  const failMatches = Array.from(detail.matchAll(/(?:不满足|未满足|失败)[^()]*\(([^()]+?)\s*(==|!=|>=|<=|>|<)\s*([^()]+?)\)/g))
  if (failMatches.length > 0) {
    const items = failMatches.map(
      m => `实测 ${sanitizeDisplayText(m[1].trim())}（期望 ${m[2]} ${sanitizeDisplayText(m[3].trim())}）`
    )
    return `核查未通过：${items.join('；')}`
  }

  if (a.actual_value || a.expected_value) {
    return `核查未通过（实测值：${sanitizeDisplayText(a.actual_value || '空')}，期望值：${sanitizeDisplayText(a.expected_value || '-')}）`
  }

  return sanitizeDisplayText(detail.replace(/^[✗×✓]\s*/, '')) || '核查未达标'
}

/**
 * 提取本次运行涉及的参测节点列表（去重，排除纯中心虚拟项）
 */
export function extractParticipatingNodes(
  stepLogs: StepLogRecord[],
  seriesList: MetricSeriesMeta[] = []
): string[] {
  const set = new Set<string>()
  const skip = new Set(['', '中心控制端', '中心评估指标', '事件监听器'])
  for (const s of stepLogs) {
    if (s.node_name && !skip.has(s.node_name)) set.add(s.node_name)
  }
  for (const m of seriesList) {
    if (m.node_name && !skip.has(m.node_name)) set.add(m.node_name)
  }
  return Array.from(set)
}

/**
 * 提取施测扰动一句话中文摘要
 */
export function summarizePerturbations(stepLogs: StepLogRecord[]): string {
  const faultSteps = stepLogs.filter(s => {
    const p = `${s.target_path || ''} ${s.step_name || ''}`
    if (p.includes('清除全部故障') || p.includes('清理')) return false
    return (
      s.action_type === 'fault' ||
      p.includes('注入网卡') ||
      p.includes('断连') ||
      p.includes('丢包') ||
      p.includes('卸载') ||
      p.includes('暂停业务') ||
      p.includes('停止基础服务') ||
      p.includes('网络链路控制/注入') ||
      p.includes('故障注入控制/注入')
    )
  })

  if (faultSteps.length === 0) {
    return '常态运行（无外部故障或弱网扰动注入）'
  }

  const byAction = new Map<string, Set<string>>()
  for (const f of faultSteps) {
    let label = f.step_name || ''
    if (f.target_path) {
      const segs = f.target_path.split('/').filter(Boolean)
      label = segs[segs.length - 1] || label
    }
    label = sanitizeDisplayText(label.replace(/^调用:\s*/, '').trim()) || '故障扰动注入'
    if (!byAction.has(label)) byAction.set(label, new Set())
    if (f.node_name) byAction.get(label)!.add(f.node_name)
  }

  const phrases: string[] = []
  for (const [act, nodes] of byAction.entries()) {
    const nodeStr = nodes.size > 0 ? ` (${Array.from(nodes).join('、')})` : ''
    phrases.push(`${act}${nodeStr}`)
  }
  return phrases.join('；')
}

export interface ThreeLayerVerdictStep {
  layer: 1 | 2 | 3
  title: string
  status: 'pass' | 'fail' | 'warn' | 'skipped' | 'running'
  badgeText: string
  detailText: string
}

/**
 * 三层递进判定结论路径：
 * ① 施测与观测有效性 -> ② 被测业务功能正确性 -> ③ 被测业务响应时效性
 */
export function buildThreeLayerVerdictSteps(
  run: Partial<TestRunSummary & ActiveRunState>,
  sampleCount = 0
): ThreeLayerVerdictStep[] {
  const v = (run.verdict || '').toUpperCase()
  const cat = (run.verdict_category || '').toUpperCase()
  const code = (run.verdict_code || '').toUpperCase()
  const isRunning = Boolean(run.running || v === 'RUNNING')

  const passedSteps = run.passed_steps ?? 0
  const totalSteps = run.total_steps ?? 0
  const passedAssertions = run.passed_assertions ?? 0
  const totalAssertions = run.total_assertions ?? 0

  if (isRunning) {
    return [
      {
        layer: 1,
        title: '步骤执行',
        status: 'running',
        badgeText: '运行中',
        detailText: `已完成步骤 ${passedSteps}/${totalSteps} · 实时样本 ${sampleCount} 点`
      },
      {
        layer: 2,
        title: '功能断言',
        status: 'running',
        badgeText: '检查中',
        detailText: `已核查断言 ${passedAssertions}/${totalAssertions}`
      },
      {
        layer: 3,
        title: '响应时限',
        status: 'running',
        badgeText: '待检查',
        detailText: '等待限时条件判定结束'
      }
    ]
  }

  const isSysException =
    cat === 'TEST_SYSTEM_EXCEPTION' || v === 'ENV_ERROR' || v === 'CANCELLED' ||
    ['ENV_SETUP_FAILED', 'NODE_OFFLINE', 'TIMELINE_CONFLICT', 'USER_CANCELLED'].includes(code)

  if (isSysException) {
    const codeMap: Record<string, string> = {
      ENV_SETUP_FAILED: '环境初始化失败，测试提前终止',
      NODE_OFFLINE: '节点连接中断，测试提前终止',
      TIMELINE_CONFLICT: '时间窗口约束冲突，测试未完成',
      USER_CANCELLED: '已手动停止并执行环境清理'
    }
    return [
      {
        layer: 1,
        title: '步骤执行',
        status: code === 'USER_CANCELLED' ? 'warn' : 'fail',
        badgeText: code === 'USER_CANCELLED' ? '人工终止' : '环境异常',
        detailText: codeMap[code] || '环境或通道异常，未进入业务判定'
      },
      {
        layer: 2,
        title: '功能断言',
        status: 'skipped',
        badgeText: '未执行',
        detailText: '因环境异常跳过业务断言检查'
      },
      {
        layer: 3,
        title: '响应时限',
        status: 'skipped',
        badgeText: '未执行',
        detailText: '前置检查未完成，跳过时限检查'
      }
    ]
  }

  // 第一层通过
  const layer1: ThreeLayerVerdictStep = {
    layer: 1,
    title: '步骤执行',
    status: 'pass',
    badgeText: '有效',
    detailText: `步骤完成 ${passedSteps}/${totalSteps} · 采样 ${sampleCount} 点`
  }

  const isFuncFail =
    code === 'FAIL_FUNCTIONAL' ||
    (v === 'FAIL' && code !== 'FAIL_TIMEOUT_LATE')

  if (isFuncFail) {
    return [
      layer1,
      {
        layer: 2,
        title: '功能断言',
        status: 'fail',
        badgeText: '未通过',
        detailText: `断言通过 ${passedAssertions}/${totalAssertions}，存在未通过的断言项`
      },
      {
        layer: 3,
        title: '响应时限',
        status: 'skipped',
        badgeText: '未执行',
        detailText: '断言未通过，跳过时限检查'
      }
    ]
  }

  const layer2: ThreeLayerVerdictStep = {
    layer: 2,
    title: '功能断言',
    status: 'pass',
    badgeText: '通过',
    detailText: `断言全部通过 (${passedAssertions}/${totalAssertions})`
  }

  if (code === 'FAIL_TIMEOUT_LATE') {
    return [
      layer1,
      layer2,
      {
        layer: 3,
        title: '响应时限',
        status: 'warn',
        badgeText: '超时恢复',
        detailText: '状态已恢复，但超出规定响应时限'
      }
    ]
  }

  return [
    layer1,
    layer2,
    {
      layer: 3,
      title: '响应时限',
      status: 'pass',
      badgeText: '合规',
      detailText: '各项响应耗时均在设定时限内'
    }
  ]
}

export interface MetricBenchmarkInfo {
  benchmarkLabel: string
  statusText: string
  tone: 'pass' | 'warn' | 'fail' | 'neutral'
}

export interface BenchmarkThresholdConfig {
  rmseMaxM: number
  maeMaxM: number
  peakErrorMaxM: number
  spatialUnit?: string
  detectMaxMs: number
  recoveryMaxMs: number
  enabled: boolean
}

export const DEFAULT_BENCHMARK_CONFIG: BenchmarkThresholdConfig = {
  rmseMaxM: 25,
  maeMaxM: 20,
  peakErrorMaxM: 35,
  spatialUnit: 'm',
  detectMaxMs: 5000,
  recoveryMaxMs: 20000,
  enabled: true
}

const BENCHMARK_STORAGE_KEY = 'thesis.benchmarkThresholds'

function isFinitePositiveNumber(raw: unknown): boolean {
  const num = Number(raw)
  return Number.isFinite(num) && num > 0
}

function normalizePositiveNumber(raw: unknown, fallback: number): number {
  const num = Number(raw)
  return Number.isFinite(num) && num > 0 ? num : fallback
}

export function deriveProfileDefaultBenchmarkConfig(
  metricRules?: Record<string, any>[]
): BenchmarkThresholdConfig {
  let rmseMaxM = DEFAULT_BENCHMARK_CONFIG.rmseMaxM
  let maeMaxM = DEFAULT_BENCHMARK_CONFIG.maeMaxM
  let peakErrorMaxM = DEFAULT_BENCHMARK_CONFIG.peakErrorMaxM
  let spatialUnit = DEFAULT_BENCHMARK_CONFIG.spatialUnit || 'm'
  let detectMaxMs = DEFAULT_BENCHMARK_CONFIG.detectMaxMs
  let recoveryMaxMs = DEFAULT_BENCHMARK_CONFIG.recoveryMaxMs

  if (Array.isArray(metricRules)) {
    const validRules = metricRules.filter(r => r && typeof r === 'object')
    const spatial2dRule = validRules.find(
      r => r.type === 'spatial_error_2d' && isFinitePositiveNumber(r.threshold)
    )
    const escortRule = validRules.find(
      r =>
        r.type === 'escort_formation_error' &&
        (isFinitePositiveNumber(r.threshold) || isFinitePositiveNumber(r.position_threshold_m))
    )
    const otherSpatialRule = validRules.find(
      r =>
        r.type !== 'fault_recovery_latency' &&
        r.unit !== 'ms' &&
        isFinitePositiveNumber(r.threshold)
    )
    const spatialRule = spatial2dRule || escortRule || otherSpatialRule
    if (spatialRule) {
      const rawTh = isFinitePositiveNumber(spatialRule.threshold)
        ? spatialRule.threshold
        : spatialRule.position_threshold_m
      const th = Number(rawTh)
      if (Number.isFinite(th) && th > 0) {
        rmseMaxM = th
        maeMaxM = Number((th * 0.8).toFixed(1))
        peakErrorMaxM = Number((th * 1.4).toFixed(1))
      }
      spatialUnit =
        typeof spatialRule.unit === 'string' && spatialRule.unit.trim()
          ? spatialRule.unit.trim()
          : 'm'
    }

    const latencyRule = validRules.find(r => r.type === 'fault_recovery_latency')
    if (latencyRule) {
      detectMaxMs = isFinitePositiveNumber(latencyRule.detect_threshold_ms)
        ? Number(latencyRule.detect_threshold_ms)
        : 5000
      const rawRecovery = isFinitePositiveNumber(latencyRule.recovery_threshold_ms)
        ? latencyRule.recovery_threshold_ms
        : latencyRule.threshold
      recoveryMaxMs = isFinitePositiveNumber(rawRecovery) ? Number(rawRecovery) : 20000
    }
  }

  return {
    rmseMaxM,
    maeMaxM,
    peakErrorMaxM,
    spatialUnit,
    detectMaxMs,
    recoveryMaxMs,
    enabled: true
  }
}

export function loadBenchmarkConfig(
  profileId?: string,
  metricRules?: Record<string, any>[]
): BenchmarkThresholdConfig {
  const defaults = deriveProfileDefaultBenchmarkConfig(metricRules)
  try {
    if (typeof window === 'undefined' || !window.localStorage) {
      return { ...defaults }
    }
    const trimmedProfile = typeof profileId === 'string' ? profileId.trim() : ''
    let raw: string | null = null
    if (trimmedProfile) {
      raw = window.localStorage.getItem(`${BENCHMARK_STORAGE_KEY}.${trimmedProfile}`)
    }
    if (raw === null && (!trimmedProfile || trimmedProfile === 'maritime-crms-8node')) {
      raw = window.localStorage.getItem(BENCHMARK_STORAGE_KEY)
    }
    if (!raw) return { ...defaults }
    const parsed = JSON.parse(raw) as Partial<BenchmarkThresholdConfig>
    return {
      rmseMaxM: normalizePositiveNumber(parsed.rmseMaxM, defaults.rmseMaxM),
      maeMaxM: normalizePositiveNumber(parsed.maeMaxM, defaults.maeMaxM),
      peakErrorMaxM: normalizePositiveNumber(parsed.peakErrorMaxM, defaults.peakErrorMaxM),
      spatialUnit:
        typeof parsed.spatialUnit === 'string' && parsed.spatialUnit.trim()
          ? parsed.spatialUnit.trim()
          : defaults.spatialUnit || 'm',
      detectMaxMs: normalizePositiveNumber(parsed.detectMaxMs, defaults.detectMaxMs),
      recoveryMaxMs: normalizePositiveNumber(parsed.recoveryMaxMs, defaults.recoveryMaxMs),
      enabled: typeof parsed.enabled === 'boolean' ? parsed.enabled : defaults.enabled
    }
  } catch {
    return { ...defaults }
  }
}

export function saveBenchmarkConfig(
  cfg: BenchmarkThresholdConfig,
  profileId?: string,
  metricRules?: Record<string, any>[]
): void {
  try {
    if (typeof window === 'undefined' || !window.localStorage) return
    const defaults = deriveProfileDefaultBenchmarkConfig(metricRules)
    const trimmedProfile = typeof profileId === 'string' ? profileId.trim() : ''
    const storageKey = trimmedProfile
      ? `${BENCHMARK_STORAGE_KEY}.${trimmedProfile}`
      : BENCHMARK_STORAGE_KEY
    const normalized: BenchmarkThresholdConfig = {
      rmseMaxM: normalizePositiveNumber(cfg.rmseMaxM, defaults.rmseMaxM),
      maeMaxM: normalizePositiveNumber(cfg.maeMaxM, defaults.maeMaxM),
      peakErrorMaxM: normalizePositiveNumber(cfg.peakErrorMaxM, defaults.peakErrorMaxM),
      spatialUnit:
        typeof cfg.spatialUnit === 'string' && cfg.spatialUnit.trim()
          ? cfg.spatialUnit.trim()
          : defaults.spatialUnit || 'm',
      detectMaxMs: normalizePositiveNumber(cfg.detectMaxMs, defaults.detectMaxMs),
      recoveryMaxMs: normalizePositiveNumber(cfg.recoveryMaxMs, defaults.recoveryMaxMs),
      enabled: Boolean(cfg.enabled)
    }
    window.localStorage.setItem(storageKey, JSON.stringify(normalized))
  } catch {
    // ignore storage quota errors
  }
}

/**
 * 为定量评估指标匹配可配置参考基线阈值与达标说明
 */
export function matchMetricBenchmark(
  metricName: string,
  val: number,
  unit: string,
  customCfg?: BenchmarkThresholdConfig
): MetricBenchmarkInfo {
  const name = metricName || ''
  if (!Number.isFinite(val)) {
    return { benchmarkLabel: '统计参考项', statusText: '无数值', tone: 'neutral' }
  }

  const cfg = customCfg ?? loadBenchmarkConfig()
  if (cfg.enabled === false) {
    return {
      benchmarkLabel: '实测统计值',
      statusText: '客观记录',
      tone: 'neutral'
    }
  }

  const spUnit = (cfg.spatialUnit || unit || 'm').trim() || 'm'

  if (name.includes('RMSE') || name.includes('均方根')) {
    const ok = val <= cfg.rmseMaxM
    return {
      benchmarkLabel: `参考基线 ≤ ${cfg.rmseMaxM} ${spUnit}`,
      statusText: ok ? '符合基线' : '超出基线',
      tone: ok ? 'pass' : 'fail'
    }
  }
  if (
    name.includes('MAE') ||
    name.includes('平均绝对误差') ||
    name.includes('平均定位误差') ||
    name.includes('平均误差')
  ) {
    const ok = val <= cfg.maeMaxM
    return {
      benchmarkLabel: `参考基线 ≤ ${cfg.maeMaxM} ${spUnit}`,
      statusText: ok ? '符合基线' : '超出基线',
      tone: ok ? 'pass' : 'fail'
    }
  }
  if (
    name.includes('最大定位误差') ||
    name.includes('最大误差') ||
    name.includes('峰值误差')
  ) {
    const ok = val <= cfg.peakErrorMaxM
    return {
      benchmarkLabel: `参考基线 ≤ ${cfg.peakErrorMaxM} ${spUnit}`,
      statusText: ok ? '符合基线' : '超出基线',
      tone: ok ? 'pass' : 'warn'
    }
  }
  if (name.includes('恢复耗时') || name.includes('接管耗时') || name.includes('重收敛耗时')) {
    const ms = unit === 's' ? val * 1000 : val
    const ok = ms <= cfg.recoveryMaxMs
    return {
      benchmarkLabel: `参考时限 ≤ ${cfg.recoveryMaxMs} ms`,
      statusText: ok ? '符合基线' : '超出基线',
      tone: ok ? 'pass' : 'warn'
    }
  }
  if (name.includes('检出耗时') || name.includes('发现耗时')) {
    const ms = unit === 's' ? val * 1000 : val
    const ok = ms <= cfg.detectMaxMs
    return {
      benchmarkLabel: `参考时限 ≤ ${cfg.detectMaxMs} ms`,
      statusText: ok ? '符合基线' : '超出基线',
      tone: ok ? 'pass' : 'warn'
    }
  }

  return {
    benchmarkLabel: '过程统计指标',
    statusText: '已记录',
    tone: 'neutral'
  }
}

export function extractStandardCaseCode(raw: string): string | null {
  const m = (raw || '').trim().match(/^([a-zA-Z]{2,6}\d{1,3})(?:_|-|\s|:|$)/)
  return m ? m[1].toUpperCase() : null
}

/**
 * 判断运行记录是否归属“正式业务批次”（排除开发期阶段单测记录，兼容各集群配置正式用例）
 */
export function isFormalBusinessRun(
  r: TestRunSummary,
  knownTestcases?: Array<{ id: string; case_name?: string }>
): boolean {
  const name = (r.case_name || '').trim()
  const devPrefixes = ['阶段一', '阶段二', '阶段三', '阶段四', '阶段五', '单测_', 'smoke_', 'test_lock', '语法错误']
  if (devPrefixes.some(p => name.includes(p))) return false
  if (extractStandardCaseCode(name) || /^[a-zA-Z]{2,6}\d{1,3}/i.test(name)) return true
  if (
    Array.isArray(knownTestcases) &&
    knownTestcases.some(
      tc =>
        (tc.id && (name === tc.id || name.startsWith(tc.id))) ||
        (tc.case_name && tc.case_name.trim() === name)
    )
  ) {
    return true
  }
  return (r.total_steps ?? 0) >= 2
}


const CONCISE_CASE_MAP: Record<string, { code: string; title: string }> = {
  tc01_cluster_baseline_health: { code: 'TC-01', title: '集群基线健康检查' },
  tc02_full_coop_mission_normal: { code: 'TC-02', title: '协同围控常规流程测试' },
  tc03_usv2_disconnect_backup_takeover: { code: 'TC-03', title: '伴随艇掉线替补接管测试' },
  tc04_basic_service_unload_reload: { code: 'TC-04', title: '业务服务在线热重启测试' },
  tc05_weak_network_delay_loss: { code: 'TC-05', title: '弱网环境航迹保持测试' },
  tc06_timeline_event_driven_guard: { code: 'TC-06', title: '时序窗口事件触发测试' },
  sc01_cluster_lifecycle_and_migration: { code: 'SC-01', title: '融合服务跨节点迁移验证' },
  sc02_offline_replay_cross_deployment: { code: 'SC-02', title: '多源离线报文回放验证' },
  sc03_closed_loop_full_coop_1x: { code: 'SC-03', title: '等速闭环协同围控验证' },
  sc04_runtime_fault_takeover_and_compound_netem: { code: 'SC-04', title: '复合弱网动态接管验证' }
}

export function extractCaseCodeAndTitle(
  rawName?: string | null,
  caseId?: string | null
): { code: string; title: string; isScenario: boolean } {
  const cid = (caseId || '').trim().replace(/\.tdsl$/i, '')
  if (cid && CONCISE_CASE_MAP[cid]) {
    const hit = CONCISE_CASE_MAP[cid]
    return { code: hit.code, title: hit.title, isScenario: hit.code.startsWith('SC') }
  }
  const name = sanitizeDisplayText(rawName || '').trim()
  for (const v of Object.values(CONCISE_CASE_MAP)) {
    if (name === v.title || name === `${v.code} ${v.title}`) {
      return { code: v.code, title: v.title, isScenario: v.code.startsWith('SC') }
    }
  }
  const m = cid.match(/^([a-zA-Z]{2,4})(\d{1,3})/)
  const code = m ? `${m[1].toUpperCase()}-${m[2].padStart(2, '0')}` : ''
  const shortTitle = name ? (name.length > 16 ? name.slice(0, 16) + '…' : name) : (cid || '未命名脚本')
  return { code, title: shortTitle, isScenario: code.startsWith('SC') }
}

export function formatConciseCaseTitle(rawName?: string | null, caseId?: string | null): string {
  const { code, title } = extractCaseCodeAndTitle(rawName, caseId)
  return code ? `${code} ${title}` : title
}
