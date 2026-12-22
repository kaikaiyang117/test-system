import type {
  TestRunSummary,
  ComputedMetricRecord,
  AssertionResultRecord,
  StepLogRecord,
  MetricSamplePoint
} from '@/types/platform'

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
  } else if (cat) {
    categoryLabel = run.verdict_category || cat
    categoryTone = cat.includes('SYS') || cat.includes('ENV') ? 'sys' : 'sut'
  } else if (v === 'RUNNING') {
    categoryLabel = '实时运行中'
    categoryTone = 'running'
  } else if (v === 'ENV_ERROR' || v === 'CANCELLED') {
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
      codeLabel = '超时晚恢复违约'
      codeTone = 'late'
      break
    case 'FAIL_FUNCTIONAL':
      codeLabel = '业务功能未达标'
      codeTone = 'fail'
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
  return String(raw)
    .replace(/\r?\n/g, ' ')
    .replace(/\|/g, '\\|')
    .trim() || '-'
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
  return `${d.getFullYear()}-${pad(d.getMonth() + 1)}-${pad(d.getDate())} ` +
    `${pad(d.getHours())}:${pad(d.getMinutes())}:${pad(d.getSeconds())}.${pad(d.getMilliseconds(), 3)}`
}

function assertionModeText(mode: string): string {
  if (mode === 'within') return '限时响应 (within)'
  if (mode === 'hold') return '持续保持 (hold)'
  return '即时比对 (immediate)'
}

function formatMetricNumber(val: number): string {
  if (!Number.isFinite(val)) return '-'
  if (Number.isInteger(val)) return String(val)
  return Math.abs(val) >= 100 ? val.toFixed(2) : val.toFixed(3)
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
  sampleCount?: number
}

export function buildRunReportMarkdown(payload: ReportExportPayload): string {
  const { run, computedMetrics, assertions, stepLogs, sampleCount } = payload
  const vd = resolveVerdictDisplay(run)
  const lines: string[] = []

  lines.push(`# 测试运行报告：${run.case_name}`)
  lines.push('')
  lines.push('## 1. 运行摘要与分层判定结论')
  lines.push('')
  lines.push('| 项目 | 内容 |')
  lines.push('| --- | --- |')
  lines.push(`| 运行批次编号 (\`run_id\`) | \`${escapeMdCell(run.run_id)}\` |`)
  lines.push(`| 测试用例名称 | ${escapeMdCell(run.case_name)} |`)
  lines.push(`| 总体测试结论 (\`verdict\`) | **${escapeMdCell(vd.verdictLabel)}** (\`${escapeMdCell(run.verdict)}\`) |`)
  lines.push(
    `| 分层判定类别 (\`verdict_category\`) | ${escapeMdCell(vd.categoryLabel)}` +
    (run.verdict_category ? ` (\`${escapeMdCell(run.verdict_category)}\`)` : ' *(按总体结论自动归类)*') +
    ' |'
  )
  lines.push(
    `| 细分结果判定码 (\`verdict_code\`) | **${escapeMdCell(vd.codeLabel)}**` +
    (run.verdict_code ? ` (\`${escapeMdCell(run.verdict_code)}\`)` : '') +
    ' |'
  )
  lines.push(`| 开始时刻 | ${formatFullTime(run.start_epoch_ms)} (\`${run.start_epoch_ms || 0}\`) |`)
  lines.push(`| 结束时刻 | ${formatFullTime(run.end_epoch_ms)} (\`${run.end_epoch_ms || 0}\`) |`)
  lines.push(`| 总执行耗时 | ${((run.duration_ms || 0) / 1000).toFixed(3)} s (${(run.duration_ms || 0).toFixed(1)} ms) |`)
  lines.push(`| 步骤通过统计 | ${run.passed_steps ?? 0} / ${run.total_steps ?? 0} |`)
  lines.push(`| 断言通过统计 | ${run.passed_assertions ?? 0} / ${run.total_assertions ?? 0} |`)
  if (sampleCount !== undefined) {
    lines.push(`| 周期采样样本点数 | ${sampleCount} |`)
  }
  lines.push(`| 结论摘要说明 | ${escapeMdCell(run.summary)} |`)
  lines.push('')

  lines.push('## 2. 核心定量评估指标 (`computed_metrics`)')
  lines.push('')
  if (computedMetrics.length > 0) {
    lines.push('| 指标名称 | 指标数值 | 单位 | 统计与配对说明 |')
    lines.push('| --- | --- | --- | --- |')
    for (const m of computedMetrics) {
      lines.push(
        `| ${escapeMdCell(m.metric_name)} | ${formatMetricNumber(m.metric_value)} | ${escapeMdCell(m.unit)} | ${escapeMdCell(m.detail)} |`
      )
    }
  } else {
    lines.push('> 本次测试运行未生成专项定量评估指标记录。')
  }
  lines.push('')

  lines.push(`## 3. 断言检查明细 (共 ${assertions.length} 项)`)
  lines.push('')
  if (assertions.length > 0) {
    lines.push('| 序号 | 阶段 | 断言编号 | 判定模式 | 断言表达式 | 实测值 | 期望值 | 耗时 (ms) | 结果 | 判定说明 |')
    lines.push('| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |')
    assertions.forEach((a, idx) => {
      lines.push(
        `| ${idx + 1} | ${escapeMdCell(a.stage)} | \`${escapeMdCell(a.assertion_id)}\` | ${escapeMdCell(assertionModeText(a.mode))} | \`${escapeMdCell(a.expression)}\` | \`${escapeMdCell(a.actual_value)}\` | \`${escapeMdCell(a.expected_value)}\` | ${(a.elapsed_ms || 0).toFixed(1)} | ${a.passed ? '通过' : '未通过'} | ${escapeMdCell(a.detail)} |`
      )
    })
  } else {
    lines.push('> 本次测试运行无断言检查记录。')
  }
  lines.push('')

  lines.push(`## 4. 多节点步骤执行耗时明细 (共 ${stepLogs.length} 步)`)
  lines.push('')
  if (stepLogs.length > 0) {
    lines.push('| 序号 | 阶段 | 步骤编号 | 受控节点 | 动作类型 | 目标路径 / 步骤名称 | 相对起点 (s) | 执行耗时 (ms) | 状态 | 结果说明 |')
    lines.push('| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |')
    const baseMs = run.start_epoch_ms || stepLogs[0]?.start_epoch_ms || 0
    stepLogs.forEach((s, idx) => {
      const relSec = baseMs > 0 && s.start_epoch_ms >= baseMs
        ? ((s.start_epoch_ms - baseMs) / 1000).toFixed(2)
        : '0.00'
      lines.push(
        `| ${idx + 1} | ${escapeMdCell(s.stage)} | \`${escapeMdCell(s.step_id)}\` | ${escapeMdCell(s.node_name)} | \`${escapeMdCell(s.action_type)}\` | \`${escapeMdCell(s.target_path || s.step_name)}\` | ${relSec} | ${(s.duration_ms || 0).toFixed(2)} | ${s.ok ? '成功' : '失败'} | ${escapeMdCell(s.message)} |`
      )
    })
  } else {
    lines.push('> 本次测试运行无步骤执行日志。')
  }
  lines.push('')

  return lines.join('\n')
}

export function exportRunReportMarkdown(payload: ReportExportPayload): string {
  const safeId = (payload.run.run_id || 'test_run').replace(/[^a-zA-Z0-9_-]/g, '_')
  const filename = `${safeId}_report.md`
  const md = buildRunReportMarkdown(payload)
  triggerBrowserDownload(filename, md, 'text/markdown;charset=utf-8')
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
  return filename
}
