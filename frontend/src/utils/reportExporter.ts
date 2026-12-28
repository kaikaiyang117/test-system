import type {
  TestRunSummary,
  ComputedMetricRecord,
  AssertionResultRecord,
  StepLogRecord,
  MetricSamplePoint,
  MetricSeriesMeta,
  TestItemOutcomeRecord
} from '@/types/platform'
import {
  sanitizeDisplayText,
  formatHumanAssertionExpression,
  formatHumanAssertionDetail,
  extractParticipatingNodes,
  summarizePerturbations,
  buildThreeLayerVerdictSteps,
  matchMetricBenchmark,
  loadBenchmarkConfig,
  type BenchmarkThresholdConfig
} from '@/utils/displayFormatters'
import { pushToast } from '@/utils/uxFeedback'

export interface ExecStatusDisplayInfo {
  code: string
  label: string
  tone: 'pass' | 'adjust' | 'warn' | 'sys' | 'neutral'
  isExecuted: boolean
}

export function resolveExecStatusDisplay(rawStatus?: string): ExecStatusDisplayInfo {
  const code = (rawStatus || '').trim().toUpperCase()
  switch (code) {
    case 'EXECUTED_AS_PLANNED':
      return { code, label: '已按计划执行', tone: 'pass', isExecuted: true }
    case 'EXECUTED_AFTER_ADJUST':
      return { code, label: '动态调整后执行', tone: 'adjust', isExecuted: true }
    case 'CANCELLED_WINDOW_INSUFFICIENT':
      return { code, label: '因时间窗口不足取消', tone: 'warn', isExecuted: false }
    case 'CANCELLED_PRECOND_UNMET':
      return { code, label: '因前置条件未满足取消', tone: 'warn', isExecuted: false }
    case 'EXECUTION_UNKNOWN':
      return { code, label: '执行结果未知', tone: 'sys', isExecuted: false }
    case 'STIMULUS_FAILED':
      return { code, label: '施测执行失败', tone: 'sys', isExecuted: false }
    default:
      return {
        code: code || 'UNKNOWN',
        label: rawStatus ? sanitizeDisplayText(rawStatus) : '未知状态',
        tone: 'neutral',
        isExecuted: false
      }
  }
}

export interface TimingOutcomeDisplayInfo {
  code: string
  label: string
  tone: 'pass' | 'late' | 'fail' | 'warn' | 'neutral'
}

export function resolveTimingOutcomeDisplay(rawOutcome?: string): TimingOutcomeDisplayInfo {
  const code = (rawOutcome || '').trim().toUpperCase()
  switch (code) {
    case 'PASS_ON_TIME':
      return { code, label: '按时达标', tone: 'pass' }
    case 'FAIL_TIMEOUT_LATE':
    case 'TIMEOUT_LATE_RECOVERY':
      return { code, label: '超时晚恢复违约', tone: 'late' }
    case 'FAIL_FUNCTIONAL':
      return { code, label: '被测业务功能失败', tone: 'fail' }
    case 'INCONCLUSIVE_TIMING':
      return { code, label: '时效证据不足', tone: 'warn' }
    case 'STIMULUS_NOT_EFFECTIVE':
      return { code, label: '施测激励未生效', tone: 'warn' }
    case 'INSUFFICIENT_OBSERVATION':
      return { code, label: '观测证据不足', tone: 'warn' }
    case 'ITEM_NOT_EXECUTED':
      return { code, label: '未进入业务核验', tone: 'neutral' }
    default:
      return {
        code: code || 'UNKNOWN',
        label: rawOutcome ? sanitizeDisplayText(rawOutcome) : '未评定',
        tone: 'neutral'
      }
  }
}

export function formatDispatchModeLabel(rawMode?: string): string {
  const m = (rawMode || '').trim().toLowerCase()
  if (m === 'predispatch') return '预分发本地定时 (predispatch)'
  if (m === 'central_rpc') return '中心在线直发 (central_rpc)'
  return rawMode ? sanitizeDisplayText(rawMode) : '预分发本地定时'
}

export interface VerdictDisplayInfo {
  verdictLabel: string
  verdictTone: 'pass' | 'fail' | 'warn' | 'late' | 'running'
  categoryLabel: string
  categoryTone: 'sut' | 'sys' | 'running'
  codeLabel: string
  codeTone: 'pass' | 'fail' | 'warn' | 'late' | 'running'
  hasLayeredFields: boolean
}

export function resolveVerdictDisplay(run: {
  verdict?: string
  verdict_category?: string
  verdict_code?: string
}): VerdictDisplayInfo {
  const v = (run.verdict || '').toUpperCase()
  const cat = (run.verdict_category || '').toUpperCase()
  const code = (run.verdict_code || '').toUpperCase()
  const hasLayeredFields = Boolean(cat || code)

  let verdictLabel = v || '未知'
  let verdictTone: VerdictDisplayInfo['verdictTone'] = 'warn'
  if (v === 'PASS') {
    verdictLabel = '通过'
    verdictTone = 'pass'
  } else if (v === 'FAIL') {
    verdictLabel = '未通过'
    verdictTone = 'fail'
  } else if (v === 'INCONCLUSIVE') {
    verdictLabel = '证据不足'
    verdictTone = 'warn'
  } else if (v === 'ENV_ERROR') {
    verdictLabel = '环境异常'
    verdictTone = 'warn'
  } else if (v === 'CANCELLED') {
    verdictLabel = '已取消'
    verdictTone = 'warn'
  } else if (v === 'RUNNING') {
    verdictLabel = '正在执行'
    verdictTone = 'running'
  }

  let categoryLabel = '被测业务判定'
  let categoryTone: VerdictDisplayInfo['categoryTone'] = 'sut'
  if (cat === 'TEST_SYSTEM_EXCEPTION') {
    categoryLabel = '测试系统异常'
    categoryTone = 'sys'
  } else if (cat === 'SUT_VERDICT') {
    categoryLabel = '被测业务结论'
    categoryTone = 'sut'
  } else if (cat === 'INCONCLUSIVE' || cat === 'VALIDITY_INCONCLUSIVE') {
    categoryLabel = '施测与观测有效性'
    categoryTone = 'sys'
  } else if (cat) {
    categoryLabel = run.verdict_category || cat
    categoryTone = cat.includes('SYS') || cat.includes('ENV') || cat.includes('VALID') ? 'sys' : 'sut'
  } else if (v === 'RUNNING') {
    categoryLabel = '实时运行中'
    categoryTone = 'running'
  } else if (
    v === 'ENV_ERROR' ||
    v === 'CANCELLED' ||
    code === 'STIMULUS_NOT_EFFECTIVE' ||
    code === 'INSUFFICIENT_OBSERVATION'
  ) {
    categoryLabel = '测试执行侧'
    categoryTone = 'sys'
  } else {
    categoryLabel = '被测业务侧'
    categoryTone = 'sut'
  }

  let codeLabel = verdictLabel
  let codeTone: VerdictDisplayInfo['codeTone'] = verdictTone

  switch (code) {
    case 'ENV_SETUP_FAILED':
      codeLabel = '环境准备失败'
      codeTone = 'warn'
      break
    case 'NODE_OFFLINE':
      codeLabel = '受控节点掉线'
      codeTone = 'warn'
      break
    case 'TIMELINE_CONFLICT':
      codeLabel = '时序约束超界'
      codeTone = 'warn'
      break
    case 'USER_CANCELLED':
      codeLabel = '人工取消终止'
      codeTone = 'warn'
      break
    case 'PASS_ON_TIME':
      codeLabel = '功能与时效达标'
      codeTone = 'pass'
      break
    case 'FAIL_TIMEOUT_LATE':
    case 'TIMEOUT_LATE_RECOVERY':
      codeLabel = '超时晚恢复违约'
      codeTone = 'late'
      break
    case 'FAIL_FUNCTIONAL':
      codeLabel = '业务功能未达标'
      codeTone = 'fail'
      break
    case 'INCONCLUSIVE_TIMING':
      codeLabel = '时效证据不足'
      codeTone = 'warn'
      break
    case 'STIMULUS_NOT_EFFECTIVE':
      codeLabel = '施测激励未生效'
      codeTone = 'warn'
      break
    case 'INSUFFICIENT_OBSERVATION':
      codeLabel = '观测证据不足'
      codeTone = 'warn'
      break
    case 'ITEM_NOT_EXECUTED':
      codeLabel = '未进入业务核验'
      codeTone = 'warn'
      break
    default:
      if (code) {
        codeLabel = run.verdict_code || code
      }
      break
  }

  return {
    verdictLabel,
    verdictTone,
    categoryLabel,
    categoryTone,
    codeLabel,
    codeTone,
    hasLayeredFields
  }
}

function escapeMdCell(raw: string | number | boolean | null | undefined): string {
  if (raw === null || raw === undefined) return '-'
  return (
    String(raw)
      .replace(/\r?\n/g, ' ')
      .replace(/\|/g, '\\|')
      .trim() || '-'
  )
}

function escapeCsvField(raw: string | number | null | undefined): string {
  if (raw === null || raw === undefined) return ''
  const s = String(raw)
  if (s.includes(',') || s.includes('"') || s.includes('\n') || s.includes('\r')) {
    return `"${s.replace(/"/g, '""')}"`
  }
  return s
}

function formatFullTime(epochMs?: number): string {
  if (!epochMs || epochMs <= 0) return '-'
  const d = new Date(epochMs)
  const pad = (n: number, w = 2) => String(n).padStart(w, '0')
  return (
    `${d.getFullYear()}-${pad(d.getMonth() + 1)}-${pad(d.getDate())} ` +
    `${pad(d.getHours())}:${pad(d.getMinutes())}:${pad(d.getSeconds())}.${pad(d.getMilliseconds(), 3)}`
  )
}

function assertionModeText(mode: string): string {
  if (mode === 'within') return '限时响应'
  if (mode === 'hold') return '持续保持'
  return '即时核查'
}

function formatMetricNumber(val: number): string {
  if (!Number.isFinite(val)) return '-'
  if (Number.isInteger(val)) return String(val)
  return Math.abs(val) >= 100 ? val.toFixed(2) : val.toFixed(3)
}

/**
 * 清洗底层求值嵌套括号调试串与原始路径噪声，输出面向工程验收的可读文本
 */
function cleanEngineeringText(raw: string | null | undefined): string {
  if (!raw) return ''
  let txt = sanitizeDisplayText(raw)
    .replace(/^[✓✗×]\s*/, '')
    .replace(/复合条件(?:满足|不满足)\s*[:：]\s*/g, '')
    .replace(/\(+\s*条件满足\s*\(([^()]+)\)\s*\)+/g, '$1')
    .replace(/条件满足\s*\(([^()]+)\)/g, '$1')
    .replace(/\(+\s*条件(?:不满足|未满足)\s*\(([^()]+)\)\s*\)+/g, '未满足: $1')
    .replace(/条件(?:不满足|未满足)\s*\(([^()]+)\)/g, '未满足: $1')

  // 将残余的 /root/<节点>/<分组>/<字段> 路径转化为 <节点>·<字段>
  txt = txt.replace(/\/root\/([^/\s]+)\/([^\s,;)]+)/g, (_m, node, rest) => {
    const segs = String(rest).split('/').filter(Boolean)
    const leaf = (segs[segs.length - 1] || rest).replace('.#rowCount', ' 行数')
    return `${sanitizeDisplayText(node)}·${sanitizeDisplayText(leaf)}`
  })

  return txt.replace(/\s*&&\s*/g, '；').replace(/\s+/g, ' ').trim()
}

function formatStepActionLabel(actionType: string): string {
  const map: Record<string, string> = {
    command: '业务控制指令',
    fault: '故障扰动注入',
    wait: '延时等待',
    wait_until: '状态条件等待',
    if_branch: '条件分支决策',
    event_triggered: '状态事件触发'
  }
  return map[actionType] || sanitizeDisplayText(actionType || '测试步骤')
}

function formatHumanStepOperation(step: StepLogRecord): string {
  const rawName = (step.step_name || '').trim()
  if (rawName && !rawName.startsWith('/root/')) {
    return cleanEngineeringText(rawName.replace(/^调用:\s*/, ''))
  }
  if (step.target_path) {
    const segs = step.target_path.split('/').filter(Boolean)
    const leaf = segs[segs.length - 1] || step.target_path
    return cleanEngineeringText(leaf)
  }
  return cleanEngineeringText(step.step_id || '执行测试步骤')
}

function formatHumanStepFeedback(step: StepLogRecord): string {
  const cleaned = cleanEngineeringText(step.message)
  if (cleaned) return cleaned
  return step.ok ? '执行完成' : '执行异常'
}

function triggerBrowserDownload(filename: string, content: string, mimeType: string): void {
  const blob = new Blob([content], { type: mimeType })
  const url = URL.createObjectURL(blob)
  const link = document.createElement('a')
  link.href = url
  link.download = filename
  link.style.display = 'none'
  document.body.appendChild(link)
  link.click()
  document.body.removeChild(link)
  setTimeout(() => URL.revokeObjectURL(url), 1500)
}

export interface ReportExportPayload {
  run: TestRunSummary
  computedMetrics: ComputedMetricRecord[]
  assertions: AssertionResultRecord[]
  stepLogs: StepLogRecord[]
  testItemOutcomes?: TestItemOutcomeRecord[]
  test_item_outcomes?: TestItemOutcomeRecord[]
  sampleCount?: number
  metricSeries?: MetricSeriesMeta[]
  batchRemark?: string
  benchmarkConfig?: BenchmarkThresholdConfig
  hasSimNode?: boolean
}

function formatMsNumberMd(val?: number): string {
  if (val === undefined || val === null || !Number.isFinite(val)) return '-'
  return Number.isInteger(val) ? String(val) : val.toFixed(1)
}

export function buildRunReportMarkdown(payload: ReportExportPayload): string {
  const {
    run,
    computedMetrics,
    assertions,
    stepLogs,
    sampleCount,
    metricSeries,
    batchRemark,
    benchmarkConfig
  } = payload
  const showSimSync = payload.hasSimNode !== false
  const itemOutcomes = payload.testItemOutcomes ?? payload.test_item_outcomes ?? []
  const vd = resolveVerdictDisplay(run)
  const caseTitle = sanitizeDisplayText(run.case_name || '未命名测试用例')
  const participatingNodes = extractParticipatingNodes(stepLogs, metricSeries || []).map(n =>
    sanitizeDisplayText(n)
  )
  const perturbationText = summarizePerturbations(stepLogs)
  const threeLayers = buildThreeLayerVerdictSteps(run, sampleCount ?? 0)
  const resolvedBenchCfg = benchmarkConfig ?? loadBenchmarkConfig(run.profile_id)

  const lines: string[] = []

  lines.push(`# 测试评定报告：${caseTitle}`)
  lines.push('')
  lines.push('## 1. 测试概况与三层递进判定结论')
  lines.push('')
  lines.push('### 1.1 运行批次概况')
  lines.push('')
  lines.push('| 评定要素 | 记录内容 |')
  lines.push('| --- | --- |')
  lines.push(`| 运行批次编号 | \`${escapeMdCell(run.run_id)}\` |`)
  if (batchRemark && batchRemark.trim()) {
    lines.push(`| 批次备注标签 | **${escapeMdCell(batchRemark.trim())}** |`)
  }
  lines.push(`| 测试用例名称 | ${escapeMdCell(caseTitle)} |`)
  lines.push(`| 总体评定结论 | **${escapeMdCell(vd.codeLabel)}**（${escapeMdCell(vd.categoryLabel)}） |`)
  lines.push(`| 开始时间 | ${formatFullTime(run.start_epoch_ms)} |`)
  lines.push(`| 结束时间 | ${formatFullTime(run.end_epoch_ms)} |`)
  lines.push(`| 总执行耗时 | ${((run.duration_ms || 0) / 1000).toFixed(2)} s（${(run.duration_ms || 0).toFixed(1)} ms） |`)
  lines.push(
    `| 参测受控节点 | ${
      participatingNodes.length > 0
        ? `共 ${participatingNodes.length} 个节点（${escapeMdCell(participatingNodes.join('、'))}）`
        : '未记录受控节点'
    } |`
  )
  lines.push(`| 施测扰动概况 | ${escapeMdCell(perturbationText)} |`)
  lines.push(
    `| 执行与核查统计 | 步骤通过 ${run.passed_steps ?? 0}/${run.total_steps ?? 0} · 业务断言通过 ${
      run.passed_assertions ?? 0
    }/${run.total_assertions ?? 0}${sampleCount !== undefined ? ` · 过程采样 ${sampleCount} 点` : ''} |`
  )
  if (
    run.dispatch_mode !== undefined ||
    run.max_clock_skew_ms !== undefined ||
    run.final_snapshot_seq !== undefined ||
    run.sim_step_sync_ok !== undefined
  ) {
    const benchParts: string[] = []
    if (run.dispatch_mode) {
      benchParts.push(`分发模式：${formatDispatchModeLabel(run.dispatch_mode)}`)
    }
    if (run.max_clock_skew_ms !== undefined && Number.isFinite(Number(run.max_clock_skew_ms))) {
      benchParts.push(
        `最大时钟残差：±${Number(run.max_clock_skew_ms).toFixed(2)} ms${
          run.clock_drift_exceeded ? '（漂移超限）' : ''
        }`
      )
    }
    if (run.final_snapshot_seq !== undefined) {
      benchParts.push(`映射快照序号：Snapshot #${run.final_snapshot_seq}`)
    }
    if (run.sim_step_sync_ok !== undefined && (showSimSync || run.sim_step_sync_ok === false)) {
      benchParts.push(`等速步进同步：${run.sim_step_sync_ok ? '同步正常' : '步进失步'}`)
    }
    if (benchParts.length > 0) {
      lines.push(`| 时钟与分发基准 | ${escapeMdCell(benchParts.join(' · '))} |`)
    }
  }
  if (run.summary) {
    lines.push(`| 评定结论说明 | ${escapeMdCell(cleanEngineeringText(run.summary))} |`)
  }
  lines.push('')

  lines.push('### 1.2 三层递进判定结论')
  lines.push('')
  lines.push('| 递进判定层级 | 层级评定结论 | 判定依据与归因说明 |')
  lines.push('| --- | --- | --- |')
  for (const step of threeLayers) {
    lines.push(
      `| ${escapeMdCell(step.title)} | **${escapeMdCell(step.badgeText)}** | ${escapeMdCell(
        sanitizeDisplayText(step.detailText)
      )} |`
    )
  }
  lines.push('')

  lines.push('## 2. 核心定量评估指标与达标对标')
  lines.push('')
  if (computedMetrics.length > 0) {
    lines.push('| 指标名称 | 实测数值 | 单位 | 参考考核标准 | 达标评定 | 统计与配对说明 |')
    lines.push('| --- | --- | --- | --- | --- | --- |')
    for (const m of computedMetrics) {
      const bm = matchMetricBenchmark(m.metric_name, m.metric_value, m.unit, resolvedBenchCfg)
      lines.push(
        `| ${escapeMdCell(sanitizeDisplayText(m.metric_name))} | **${formatMetricNumber(
          m.metric_value
        )}** | ${escapeMdCell(m.unit)} | ${escapeMdCell(bm.benchmarkLabel)} | **${escapeMdCell(
          bm.statusText
        )}** | ${escapeMdCell(cleanEngineeringText(m.detail || '自动配对统计指标'))} |`
      )
    }
  } else {
    lines.push('> 本次测试批次未生成专项定量评估指标记录。')
  }
  lines.push('')

  lines.push(`## 3. 分阶段业务断言核查汇总（共 ${assertions.length} 项）`)
  lines.push('')
  if (assertions.length > 0) {
    const defaultStages = ['环境准备', '测试执行', '环境清理']
    const discoveredStages: string[] = []
    for (const a of assertions) {
      const st = a.stage || '测试执行'
      if (!discoveredStages.includes(st)) discoveredStages.push(st)
    }
    const canonicalStages = discoveredStages.some(s => !defaultStages.includes(s))
      ? [
          '环境准备',
          ...discoveredStages.filter(s => s !== '环境准备' && s !== '环境清理'),
          '环境清理'
        ]
      : defaultStages
    const stageSummaryParts: string[] = []
    for (const stg of canonicalStages) {
      const list = assertions.filter(a => (a.stage || '测试执行') === stg)
      if (list.length > 0) {
        const passCnt = list.filter(a => a.passed).length
        stageSummaryParts.push(`**${stg}**（通过 ${passCnt}/${list.length} 项）`)
      }
    }
    if (stageSummaryParts.length > 0) {
      lines.push(`- 阶段核查统计：${stageSummaryParts.join(' → ')}`)
      lines.push('')
    }

    lines.push('| 序号 | 所属阶段 | 核查项 | 判定模式 | 业务状态核查条件 | 耗时 (ms) | 核查结果 | 实测评估结论 |')
    lines.push('| --- | --- | --- | --- | --- | --- | --- | --- |')
    assertions.forEach((a, idx) => {
      const humanExpr = formatHumanAssertionExpression(a.expression)
      const humanDetail = cleanEngineeringText(formatHumanAssertionDetail(a))
      const humanName = cleanEngineeringText(a.name || a.assertion_id || `核查项 ${idx + 1}`)
      lines.push(
        `| ${idx + 1} | ${escapeMdCell(a.stage || '测试执行')} | ${escapeMdCell(humanName)} | ${escapeMdCell(
          assertionModeText(a.mode)
        )} | ${escapeMdCell(humanExpr)} | ${(a.elapsed_ms || 0).toFixed(1)} | **${
          a.passed ? '通过' : '未达标'
        }** | ${escapeMdCell(humanDetail)} |`
      )
    })
  } else {
    lines.push('> 本次测试批次无业务断言核查记录。')
  }
  lines.push('')

  lines.push(`## 4. 跨节点测试步骤执行时序记录（共 ${stepLogs.length} 步）`)
  lines.push('')
  if (stepLogs.length > 0) {
    lines.push('| 序号 | 所属阶段 | 步骤编号 | 参测节点 | 动作类别 | 执行操作描述 | 相对时刻 (s) | 耗时 (ms) | 状态 | 执行结果说明 |')
    lines.push('| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |')
    const baseMs = run.start_epoch_ms || stepLogs[0]?.start_epoch_ms || 0
    stepLogs.forEach((s, idx) => {
      const relSec =
        baseMs > 0 && s.start_epoch_ms >= baseMs
          ? `+${((s.start_epoch_ms - baseMs) / 1000).toFixed(2)}`
          : '+0.00'
      lines.push(
        `| ${idx + 1} | ${escapeMdCell(s.stage || '测试执行')} | \`${escapeMdCell(s.step_id)}\` | ${escapeMdCell(
          sanitizeDisplayText(s.node_name || '中心控制端')
        )} | ${escapeMdCell(formatStepActionLabel(s.action_type))} | ${escapeMdCell(
          formatHumanStepOperation(s)
        )} | ${relSec} | ${(s.duration_ms || 0).toFixed(2)} | ${
          s.ok ? '完成' : '失败'
        } | ${escapeMdCell(formatHumanStepFeedback(s))} |`
      )
    })
  } else {
    lines.push('> 本次测试批次无步骤执行记录。')
  }
  lines.push('')

  if (itemOutcomes.length > 0) {
    lines.push('## 测试子项 6 态执行状态与双端误差区间三维判定')
    lines.push('')
    lines.push(
      '| 子项标识 | 子项名称 | 执行状态 (6态) | 施测有效 | 功能达标 | 观测耗时 s(ms) | 真实响应区间 [Δt_min, Δt_max](ms) | 业务时限 δ_biz(ms) | 时效判定结论 | 判定说明 |'
    )
    lines.push('| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |')
    for (const item of itemOutcomes) {
      const execDisp = resolveExecStatusDisplay(item.exec_status)
      const timingDisp = resolveTimingOutcomeDisplay(item.timing_outcome)
      const idCell = `\`${escapeMdCell(item.item_id)}\`${item.optional_flag ? ' (可选)' : ''}`
      const nameCell = escapeMdCell(sanitizeDisplayText(item.item_name || item.item_id))
      const execCell = `**${escapeMdCell(execDisp.label)}** (\`${escapeMdCell(execDisp.code)}\`)`
      const stimCell = item.stimulus_valid ? '有效' : '无效'
      const funcCell = item.functional_pass
        ? item.late_recovered
          ? '达标 (晚恢复)'
          : '达标'
        : execDisp.isExecuted
          ? '未达标'
          : '未核验'
      const obsCell =
        execDisp.isExecuted || item.dt_observed_ms > 0 ? formatMsNumberMd(item.dt_observed_ms) : '-'
      const intervalCell =
        execDisp.isExecuted || item.dt_max_ms > 0
          ? `[${formatMsNumberMd(item.dt_min_ms)}, ${formatMsNumberMd(item.dt_max_ms)}]`
          : '-'
      const deadlineCell = item.biz_deadline_ms > 0 ? formatMsNumberMd(item.biz_deadline_ms) : '-'
      const timingCell = `**${escapeMdCell(timingDisp.label)}** (\`${escapeMdCell(timingDisp.code)}\`)`
      const detailCell = escapeMdCell(cleanEngineeringText(item.detail || timingDisp.label))
      lines.push(
        `| ${idCell} | ${nameCell} | ${execCell} | ${stimCell} | ${funcCell} | ${obsCell} | ${intervalCell} | ${deadlineCell} | ${timingCell} | ${detailCell} |`
      )
    }
    lines.push('')
  }

  return lines.join('\n')
}

export function exportRunReportMarkdown(payload: ReportExportPayload): string {
  const safeId = (payload.run.run_id || 'test_run').replace(/[^a-zA-Z0-9_-]/g, '_')
  const filename = `${safeId}_report.md`
  const md = buildRunReportMarkdown(payload)
  triggerBrowserDownload(filename, md, 'text/markdown;charset=utf-8')
  pushToast({
    title: '已导出测试评定报告 (.md)',
    detail: filename,
    tone: 'success'
  })
  return filename
}

export function buildRunSamplesCsv(samples: MetricSamplePoint[]): string {
  const header = 'timestamp_ms,elapsed_run_ms,node_name,metric_path,numeric_value,value_text'
  const rows = samples.map((s) => {
    const numStr =
      s.numeric_value !== null && s.numeric_value !== undefined && Number.isFinite(Number(s.numeric_value))
        ? String(s.numeric_value)
        : ''
    return [
      escapeCsvField(s.timestamp_ms),
      escapeCsvField(s.elapsed_run_ms),
      escapeCsvField(s.node_name),
      escapeCsvField(s.metric_path),
      escapeCsvField(numStr),
      escapeCsvField(s.value_text)
    ].join(',')
  })
  // Prefix UTF-8 BOM (\uFEFF) so Excel & Python pandas/matplotlib open Chinese node/metric names cleanly
  return '\uFEFF' + [header, ...rows].join('\r\n') + '\r\n'
}

export function exportRunSamplesCsv(runId: string, samples: MetricSamplePoint[]): string {
  const safeId = (runId || 'test_run').replace(/[^a-zA-Z0-9_-]/g, '_')
  const filename = `${safeId}_samples.csv`
  const csv = buildRunSamplesCsv(samples)
  triggerBrowserDownload(filename, csv, 'text/csv;charset=utf-8')
  pushToast({
    title: '已导出采样序列 (.csv)',
    detail: `${filename}（共 ${samples.length} 行，UTF-8 BOM）`,
    tone: 'success'
  })
  return filename
}

export interface BatchComparisonSidePayload {
  run: TestRunSummary
  computedMetrics: ComputedMetricRecord[]
  assertions: AssertionResultRecord[]
  stepLogs: StepLogRecord[]
  metricSeries?: MetricSeriesMeta[]
  sampleCount?: number
  remark?: string
}

export interface BatchComparisonExportPayload {
  batchA: BatchComparisonSidePayload
  batchB: BatchComparisonSidePayload
  benchmarkConfig?: BenchmarkThresholdConfig
  hasSimNode?: boolean
}

function formatPassRateMd(passed?: number, total?: number): string {
  if (passed === undefined || total === undefined) return '-'
  if (total <= 0) return '0/0 (100.0%)'
  return `${passed}/${total} (${((passed / total) * 100).toFixed(1)}%)`
}

function formatPassRateDeltaMd(pA?: number, tA?: number, pB?: number, tB?: number): string {
  if (pA === undefined || tA === undefined || pB === undefined || tB === undefined) return '-'
  const rA = tA > 0 ? (pA / tA) * 100 : 100
  const rB = tB > 0 ? (pB / tB) * 100 : 100
  const diff = rB - rA
  if (Math.abs(diff) < 0.05) return '通过率持平 (0.0%)'
  const sign = diff > 0 ? '+' : ''
  return `Δ = ${sign}${diff.toFixed(1)} 个百分点`
}

export function buildBatchComparisonMarkdown(payload: BatchComparisonExportPayload): string {
  const { batchA, batchB, benchmarkConfig } = payload
  const resolvedBenchCfg =
    benchmarkConfig ?? loadBenchmarkConfig(batchB.run.profile_id || batchA.run.profile_id)
  const vdA = resolveVerdictDisplay(batchA.run)
  const vdB = resolveVerdictDisplay(batchB.run)

  const caseA = sanitizeDisplayText(batchA.run.case_name || '未命名用例')
  const caseB = sanitizeDisplayText(batchB.run.case_name || '未命名用例')
  const remarkA = (batchA.remark || '').trim()
  const remarkB = (batchB.remark || '').trim()

  const nodesA = extractParticipatingNodes(batchA.stepLogs, batchA.metricSeries || []).map(n =>
    sanitizeDisplayText(n)
  )
  const nodesB = extractParticipatingNodes(batchB.stepLogs, batchB.metricSeries || []).map(n =>
    sanitizeDisplayText(n)
  )

  const pertA = summarizePerturbations(batchA.stepLogs)
  const pertB = summarizePerturbations(batchB.stepLogs)

  const durASec = (batchA.run.duration_ms || 0) / 1000
  const durBSec = (batchB.run.duration_ms || 0) / 1000
  const durDiff = durBSec - durASec
  const durSign = durDiff > 0 ? '+' : ''
  const durPct = durASec > 0 ? ` (${durSign}${((durDiff / durASec) * 100).toFixed(1)}%)` : ''
  const durDiffText = `Δ = ${durSign}${durDiff.toFixed(2)} s${durPct}`

  const layersA = buildThreeLayerVerdictSteps(batchA.run, batchA.sampleCount ?? 0)
  const layersB = buildThreeLayerVerdictSteps(batchB.run, batchB.sampleCount ?? 0)

  const lines: string[] = []
  lines.push('# 跨批次对比评定报告')
  lines.push('')
  lines.push('## 1. 对比批次概况与施测条件对照')
  lines.push('')
  lines.push('| 对比维度 | 基准批次 A | 对比批次 B | 差异 / 对比说明 |')
  lines.push('| --- | --- | --- | --- |')
  lines.push(
    `| 运行批次编号 | \`${escapeMdCell(batchA.run.run_id)}\` | \`${escapeMdCell(batchB.run.run_id)}\` | 跨批次对照样本 |`
  )
  lines.push(
    `| 批次备注标签 | ${remarkA ? `**${escapeMdCell(remarkA)}**` : '无备注'} | ${
      remarkB ? `**${escapeMdCell(remarkB)}**` : '无备注'
    } | ${remarkA || remarkB ? '实验方案 / 工况标签对照' : '-'} |`
  )
  lines.push(
    `| 测试用例名称 | ${escapeMdCell(caseA)} | ${escapeMdCell(caseB)} | ${
      batchA.run.case_name === batchB.run.case_name ? '同一用例跨批次回归' : '不同测试场景对照'
    } |`
  )
  lines.push(
    `| 总体评定结论 | **${escapeMdCell(vdA.codeLabel)}**（${escapeMdCell(
      vdA.categoryLabel
    )}） | **${escapeMdCell(vdB.codeLabel)}**（${escapeMdCell(vdB.categoryLabel)}） | ${
      vdA.codeLabel === vdB.codeLabel
        ? '总体结论一致'
        : `${escapeMdCell(vdA.codeLabel)} → ${escapeMdCell(vdB.codeLabel)}`
    } |`
  )
  lines.push(
    `| 开始执行时间 | ${formatFullTime(batchA.run.start_epoch_ms)} | ${formatFullTime(
      batchB.run.start_epoch_ms
    )} | 运行批次时间戳 |`
  )
  lines.push(
    `| 总执行耗时 | ${durASec.toFixed(2)} s | ${durBSec.toFixed(2)} s | ${escapeMdCell(durDiffText)} |`
  )
  lines.push(
    `| 步骤执行通过率 | ${formatPassRateMd(
      batchA.run.passed_steps,
      batchA.run.total_steps
    )} | ${formatPassRateMd(
      batchB.run.passed_steps,
      batchB.run.total_steps
    )} | ${formatPassRateDeltaMd(
      batchA.run.passed_steps,
      batchA.run.total_steps,
      batchB.run.passed_steps,
      batchB.run.total_steps
    )} |`
  )
  lines.push(
    `| 业务断言通过率 | ${formatPassRateMd(
      batchA.run.passed_assertions,
      batchA.run.total_assertions
    )} | ${formatPassRateMd(
      batchB.run.passed_assertions,
      batchB.run.total_assertions
    )} | ${formatPassRateDeltaMd(
      batchA.run.passed_assertions,
      batchA.run.total_assertions,
      batchB.run.passed_assertions,
      batchB.run.total_assertions
    )} |`
  )
  lines.push(
    `| 参测受控节点 | ${
      nodesA.length > 0 ? `${nodesA.length} 个（${escapeMdCell(nodesA.join('、'))}）` : '未记录'
    } | ${
      nodesB.length > 0 ? `${nodesB.length} 个（${escapeMdCell(nodesB.join('、'))}）` : '未记录'
    } | 受控节点参与范围 |`
  )
  lines.push(
    `| 施测扰动概况 | ${escapeMdCell(pertA)} | ${escapeMdCell(pertB)} | 故障与弱网扰动对比 |`
  )
  lines.push('')

  lines.push('## 2. 三层递进判定结论对比')
  lines.push('')
  lines.push('| 递进判定层级 | 基准批次 A | 对比批次 B | 层级结论变化 |')
  lines.push('| --- | --- | --- | --- |')
  for (let idx = 0; idx < 3; idx++) {
    const sA = layersA[idx]
    const sB = layersB[idx]
    const title = sA?.title || sB?.title || `第 ${idx + 1} 层判定`
    const cellA = sA ? `**${escapeMdCell(sA.badgeText)}**（${escapeMdCell(sanitizeDisplayText(sA.detailText))}）` : '-'
    const cellB = sB ? `**${escapeMdCell(sB.badgeText)}**（${escapeMdCell(sanitizeDisplayText(sB.detailText))}）` : '-'
    const diffCell =
      sA && sB
        ? sA.badgeText === sB.badgeText
          ? '层级结论一致'
          : `**${escapeMdCell(sA.badgeText)} → ${escapeMdCell(sB.badgeText)}**`
        : '-'
    lines.push(`| ${escapeMdCell(title)} | ${cellA} | ${cellB} | ${diffCell} |`)
  }
  lines.push('')

  lines.push('## 3. 核心定量评估指标对齐对比表（Δ = 对比批次 B − 基准批次 A）')
  lines.push('')
  const mapA = new Map<string, ComputedMetricRecord>()
  const mapB = new Map<string, ComputedMetricRecord>()
  const orderedNames: string[] = []
  for (const m of batchA.computedMetrics || []) {
    if (!mapA.has(m.metric_name)) {
      mapA.set(m.metric_name, m)
      orderedNames.push(m.metric_name)
    }
  }
  for (const m of batchB.computedMetrics || []) {
    if (!mapB.has(m.metric_name)) {
      mapB.set(m.metric_name, m)
      if (!mapA.has(m.metric_name)) orderedNames.push(m.metric_name)
    }
  }

  if (orderedNames.length > 0) {
    lines.push('| 指标名称 | 单位 | 参考考核基线 | 基准批次 A | 对比批次 B | 差值 (Δ = B - A) | 变化幅度 (%) | 变化解读 |')
    lines.push('| --- | --- | --- | --- | --- | --- | --- | --- |')
    for (const name of orderedNames) {
      const recA = mapA.get(name)
      const recB = mapB.get(name)
      const unit = recB?.unit || recA?.unit || ''
      const refVal = recB?.metric_value ?? recA?.metric_value ?? 0
      const bm = matchMetricBenchmark(name, refVal, unit, resolvedBenchCfg)

      const hasA = recA !== undefined && Number.isFinite(recA.metric_value)
      const hasB = recB !== undefined && Number.isFinite(recB.metric_value)
      const valAText = hasA ? formatMetricNumber(recA!.metric_value) : '未采集'
      const valBText = hasB ? formatMetricNumber(recB!.metric_value) : '未采集'

      let deltaText = '-'
      let pctText = '-'
      let trendText = '单侧采集'

      if (hasA && hasB) {
        const vA = recA!.metric_value
        const vB = recB!.metric_value
        const delta = vB - vA
        const sign = delta > 0 ? '+' : ''
        deltaText = `${sign}${formatMetricNumber(delta)} ${unit}`.trim()
        if (Math.abs(vA) > 1e-9) {
          const pct = (delta / Math.abs(vA)) * 100
          pctText = `${pct > 0 ? '+' : ''}${pct.toFixed(1)}%`
        } else {
          pctText = Math.abs(delta) < 1e-9 ? '0.0%' : '—'
        }

        const lowerIsBetter =
          name.includes('RMSE') ||
          name.includes('MAE') ||
          name.includes('误差') ||
          name.includes('耗时')
        if (Math.abs(delta) < 1e-6) {
          trendText = '基本持平'
        } else if (lowerIsBetter) {
          trendText = delta < 0 ? '指标改善 (下降)' : '开销/误差增加'
        } else {
          trendText = delta > 0 ? '数值上升' : '数值下降'
        }
      }

      lines.push(
        `| ${escapeMdCell(sanitizeDisplayText(name))} | ${escapeMdCell(unit || '-')} | ${escapeMdCell(
          bm.benchmarkLabel
        )} | **${escapeMdCell(valAText)}** | **${escapeMdCell(valBText)}** | ${escapeMdCell(
          deltaText
        )} | ${escapeMdCell(pctText)} | ${escapeMdCell(trendText)} |`
      )
    }
  } else {
    lines.push('> 当前所选两个测试运行批次均未包含专项定量评估指标记录。')
  }
  lines.push('')

  return lines.join('\n')
}

export function exportBatchComparisonMarkdown(payload: BatchComparisonExportPayload): string {
  const safeIdA = (payload.batchA.run.run_id || 'batch_a').replace(/[^a-zA-Z0-9_-]/g, '_')
  const safeIdB = (payload.batchB.run.run_id || 'batch_b').replace(/[^a-zA-Z0-9_-]/g, '_')
  const filename = `${safeIdA}_vs_${safeIdB}_comparison.md`
  const md = buildBatchComparisonMarkdown(payload)
  triggerBrowserDownload(filename, md, 'text/markdown;charset=utf-8')
  pushToast({
    title: '已导出跨批次对比报告 (.md)',
    detail: filename,
    tone: 'success'
  })
  return filename
}
