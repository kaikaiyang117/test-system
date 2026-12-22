<template>
  <div class="reports-view">
    <!-- Left Sidebar: Live Monitor Entry + Historical SQLite Run List -->
    <aside class="runs-sidebar">
      <div class="side-hdr">
        <strong>数据源与历史记录</strong>
        <button class="mini-refresh" @click="store.loadRunHistory()">刷新</button>
      </div>

      <!-- Live Running Stream Card -->
      <div class="live-entry-wrap" v-if="hasLiveRunContext">
        <div
          class="live-run-card"
          :class="{
            active: isLiveMode,
            running: Boolean(store.activeRun.running)
          }"
          @click="store.switchToLiveMonitor()"
        >
          <div class="rc-top">
            <span class="live-dot-wrap">
              <span class="live-dot" :class="{ pulse: Boolean(store.activeRun.running) }"></span>
              <strong>实时运行监控</strong>
            </span>
            <span class="rc-verdict" :class="'tone-' + resolveVerdictDisplay(store.activeRun).codeTone">
              {{ store.activeRun.running ? '采样推送中' : resolveVerdictDisplay(store.activeRun).codeLabel }}
            </span>
          </div>
          <div class="rc-name">{{ store.activeRun.case_name || '当前测试任务' }}</div>
          <div class="rc-meta">
            <span>阶段: {{ store.activeRun.current_stage || '-' }}</span>
            <span>实时点 {{ store.liveSamples.length }}</span>
          </div>
        </div>
      </div>

      <div class="side-sub-hdr">SQLite 历史测试报告 ({{ store.runHistory.length }})</div>
      <div class="runs-list">
        <div
          v-for="r in store.runHistory"
          :key="r.run_id"
          class="run-card"
          :class="{ active: !isLiveMode && store.selectedReportRunId === r.run_id }"
          @click="store.selectReportRun(r.run_id)"
        >
          <div class="rc-top">
            <span class="rc-name" :title="r.case_name">{{ r.case_name }}</span>
            <span
              class="rc-verdict"
              :class="'tone-' + resolveVerdictDisplay(r).codeTone"
              :title="r.verdict_code ? `${r.verdict_category || ''} / ${r.verdict_code}` : r.verdict"
            >
              {{ resolveVerdictDisplay(r).codeLabel }}
            </span>
          </div>
          <div class="rc-meta">
            <span>{{ formatDateTime(r.start_epoch_ms) }}</span>
            <span>耗时 {{ ((r.duration_ms || 0) / 1000).toFixed(2) }}s</span>
          </div>
          <div class="rc-stats">
            <span>步骤 {{ r.passed_steps }}/{{ r.total_steps }} · 断言 {{ r.passed_assertions }}/{{ r.total_assertions }}</span>
            <span v-if="r.verdict_category" class="rc-cat-mini">
              {{ resolveVerdictDisplay(r).categoryLabel }}
            </span>
          </div>
        </div>
        <div v-if="store.runHistory.length === 0" class="empty-tip">暂无历史测试记录</div>
      </div>
    </aside>

    <!-- Main Report, Quantitative Metrics & Multi-Node Dual-Axis Curve Pane -->
    <main class="report-main" v-if="displayRunSummary">
      <!-- 1. Top Run Summary, Layered Verdict Badges & One-Click Export Bar -->
      <section class="summary-bar">
        <div class="sum-left">
          <div class="title-row">
            <span v-if="isLiveMode" class="live-tag">
              {{ store.activeRun.running ? '● WS 10089 实时流监控' : '实时缓存快照' }}
            </span>
            <h2 class="rep-title">{{ displayRunSummary.case_name }}</h2>
          </div>
          <p class="rep-sub">
            运行编号: <span class="mono">{{ displayRunSummary.run_id }}</span>
            · 开始: {{ formatDateTime(displayRunSummary.start_epoch_ms) }}
            · 总耗时: <span class="mono">{{ (displayDurationMs / 1000).toFixed(2) }}s</span>
            · 步骤 <span class="mono">{{ displayRunSummary.passed_steps }}/{{ displayRunSummary.total_steps }}</span>
            · 断言 <span class="mono">{{ displayRunSummary.passed_assertions }}/{{ displayRunSummary.total_assertions }}</span>
          </p>
          <p class="rep-summary-txt" v-if="displayRunSummary.summary">
            {{ displayRunSummary.summary }}
          </p>
        </div>

        <div class="sum-right">
          <div class="verdict-stack">
            <span class="cat-badge" :class="'cat-' + currentVerdictInfo.categoryTone">
              {{ currentVerdictInfo.categoryLabel }}
            </span>
            <span
              class="big-verdict"
              :class="'tone-' + currentVerdictInfo.codeTone"
              :title="verdictTooltipText"
            >
              {{ currentVerdictInfo.codeLabel }}
            </span>
          </div>

          <div class="export-btns">
            <button
              class="exp-btn"
              @click="handleExportMarkdown"
              title="导出包含分层判定结论、定量评估指标、断言与步骤耗时明细的 Markdown 测试报告"
            >
              ⬇ 导出报告 (.md)
            </button>
            <button
              class="exp-btn"
              @click="handleExportCsv"
              :disabled="displaySamples.length === 0"
              title="导出带 UTF-8 BOM 的标准多节点原始采样序列 CSV 文件"
            >
              ⬇ 导出采样 (.csv)
            </button>
          </div>
        </div>
      </section>

      <!-- 2. Quantitative Evaluation Metrics Cards (Stage 2 computed_metrics) -->
      <section class="metrics-grid" v-if="displayComputedMetrics.length > 0">
        <div
          v-for="(m, idx) in displayComputedMetrics"
          :key="m.metric_name + '-' + idx"
          class="metric-card"
          :class="metricCardTone(m.metric_name)"
          :title="m.detail"
        >
          <div class="mc-name">{{ m.metric_name }}</div>
          <div class="mc-val-row">
            <span class="mc-val">{{ formatMetricVal(m.metric_value) }}</span>
            <span class="mc-unit" v-if="m.unit">{{ m.unit }}</span>
          </div>
          <div class="mc-detail">{{ m.detail || '自动配对统计指标' }}</div>
        </div>
      </section>
      <div class="live-metrics-hint" v-else-if="isLiveMode && store.activeRun.running">
        测试正在运行中：运行结束后中心节点将自动汇总航迹融合定位 RMSE / MAE 与故障检出、替补接管恢复耗时指标，并无缝刷新完整 SQLite 报告。
      </div>

      <!-- 3. Multi-Node Real-Time / Historical Curve Chart with 3 Scale Modes & Event/Fault Overlays -->
      <section class="curve-card">
        <div class="sec-hdr">
          <div class="hdr-left">
            <strong>
              {{ isLiveMode ? '多节点实时滚动采样曲线 (WS 10089)' : '多节点周期采样与派生误差曲线回放' }}
            </strong>
            <label class="evt-chk" title="根据 step_logs 在横轴绘制关键事件虚线与故障持续区间浅色背景带">
              <input type="checkbox" v-model="showEventAnnotations" />
              <span>事件与故障区间标注</span>
            </label>
          </div>

          <div class="chart-controls">
            <!-- Live Rolling Window Selector -->
            <div class="seg-group" v-if="isLiveMode">
              <button
                class="seg-btn"
                :class="{ active: liveWindowSec === 30 }"
                @click="liveWindowSec = 30"
              >
                滚动 30s
              </button>
              <button
                class="seg-btn"
                :class="{ active: liveWindowSec === 60 }"
                @click="liveWindowSec = 60"
              >
                滚动 60s
              </button>
              <button
                class="seg-btn"
                :class="{ active: liveWindowSec === 0 }"
                @click="liveWindowSec = 0"
              >
                全量时间轴
              </button>
            </div>

            <!-- 3-Mode Scale Switcher -->
            <div class="seg-group">
              <button
                class="seg-btn"
                :class="{ active: scaleMode === 'raw' }"
                @click="scaleMode = 'raw'"
              >
                原始数值
              </button>
              <button
                class="seg-btn"
                :class="{ active: scaleMode === 'normalized' }"
                @click="scaleMode = 'normalized'"
              >
                0~1 归一化对比
              </button>
              <button
                class="seg-btn"
                :class="{ active: scaleMode === 'dual' }"
                @click="scaleMode = 'dual'"
              >
                左右双纵轴
              </button>
            </div>
          </div>
        </div>

        <!-- Series Legend & Checkbox Toggles -->
        <div class="series-bar" v-if="displayMetricSeries.length > 0">
          <div class="series-toggles">
            <label
              v-for="(s, idx) in displayMetricSeries"
              :key="seriesKey(s)"
              class="series-chk"
              :class="{ derived: s.node_name === '中心评估指标' }"
              :style="{ borderColor: enabledSeries[seriesKey(s)] ? seriesColor(idx) : 'var(--border-light)' }"
            >
              <input type="checkbox" v-model="enabledSeries[seriesKey(s)]" />
              <span :style="{ color: seriesColor(idx) }">
                [{{ s.node_name }}] {{ shortMetricName(s.metric_path) }} ({{ s.sample_count }})
              </span>
              <span
                v-if="scaleMode === 'dual' && enabledSeries[seriesKey(s)]"
                class="axis-pill"
                :class="resolvedSeriesAxisMap[seriesKey(s)] === 'right' ? 'ax-right' : 'ax-left'"
                title="点击可手动切换该指标绑定的左/右纵轴"
                @click.prevent.stop="flipSeriesAxis(seriesKey(s))"
              >
                [{{ resolvedSeriesAxisMap[seriesKey(s)] === 'right' ? '右轴' : '左轴' }}]
              </span>
            </label>
          </div>
        </div>

        <div class="chart-box" v-if="plottedLines.length > 0">
          <svg :viewBox="`0 0 ${SVG_W} ${SVG_H}`" class="curve-svg">
            <!-- Horizontal Grid Lines -->
            <line
              v-for="(tk, gi) in yGridTicks"
              :key="'gy-' + gi"
              :x1="PLOT_LEFT"
              :y1="tk.y"
              :x2="PLOT_RIGHT"
              :y2="tk.y"
              stroke="#033B5E"
              stroke-dasharray="3,3"
            />

            <!-- Fault Injection Active Duration Background Bands -->
            <template v-if="showEventAnnotations">
              <g v-for="(fb, fi) in renderedFaultBands" :key="'fb-' + fi">
                <rect
                  :x="fb.x1"
                  :y="PLOT_TOP"
                  :width="Math.max(3, fb.x2 - fb.x1)"
                  :height="PLOT_H"
                  fill="rgba(255, 92, 51, 0.16)"
                  stroke="rgba(255, 118, 75, 0.42)"
                  stroke-width="1"
                  stroke-dasharray="3,2"
                >
                  <title>{{ fb.tooltip }}</title>
                </rect>
                <text
                  v-if="fb.x2 - fb.x1 >= 52"
                  :x="(fb.x1 + fb.x2) / 2"
                  :y="PLOT_BOTTOM - 6"
                  text-anchor="middle"
                  font-size="9.5"
                  fill="#FF9F7A"
                >
                  {{ fb.bandLabel }}
                </text>
              </g>
            </template>

            <!-- Axes Spines -->
            <line :x1="PLOT_LEFT" :y1="PLOT_TOP" :x2="PLOT_LEFT" :y2="PLOT_BOTTOM" stroke="#28648A" stroke-width="1.2" />
            <line :x1="PLOT_LEFT" :y1="PLOT_BOTTOM" :x2="PLOT_RIGHT" :y2="PLOT_BOTTOM" stroke="#28648A" stroke-width="1.2" />
            <line
              v-if="scaleMode === 'dual'"
              :x1="PLOT_RIGHT"
              :y1="PLOT_TOP"
              :x2="PLOT_RIGHT"
              :y2="PLOT_BOTTOM"
              stroke="#8A6D28"
              stroke-width="1.2"
            />

            <!-- Left Y-Axis Header & Tick Values -->
            <text :x="PLOT_LEFT - 6" :y="PLOT_TOP - 8" text-anchor="end" font-size="10" font-weight="700" fill="#7AB8E0">
              {{ leftAxisHeader }}
            </text>
            <text
              v-for="(tk, li) in yGridTicks"
              :key="'ly-' + li"
              :x="PLOT_LEFT - 6"
              :y="tk.y + 3.5"
              text-anchor="end"
              font-size="10"
              fill="#7AB8E0"
            >
              {{ tk.leftLabel }}
            </text>

            <!-- Right Y-Axis Header & Tick Values (Dual-Axis Mode) -->
            <template v-if="scaleMode === 'dual'">
              <text :x="PLOT_RIGHT + 6" :y="PLOT_TOP - 8" text-anchor="start" font-size="10" font-weight="700" fill="#FFD166">
                右轴
              </text>
              <text
                v-for="(tk, ri) in yGridTicks"
                :key="'ry-' + ri"
                :x="PLOT_RIGHT + 6"
                :y="tk.y + 3.5"
                text-anchor="start"
                font-size="10"
                fill="#FFD166"
              >
                {{ tk.rightLabel }}
              </text>
            </template>

            <!-- X-Axis Elapsed Time Ticks -->
            <text
              v-for="(xt, xi) in xTicks"
              :key="'xt-' + xi"
              :x="xt.x"
              :y="PLOT_BOTTOM + 16"
              :text-anchor="xt.anchor"
              font-size="10"
              fill="#7AB8E0"
            >
              {{ xt.label }}
            </text>

            <!-- Key Event Vertical Dashed Markers & Top Staggered Labels -->
            <template v-if="showEventAnnotations">
              <g v-for="(ev, ei) in renderedEventMarkers" :key="'ev-' + ei">
                <title>{{ ev.tooltip }}</title>
                <line
                  :x1="ev.cx"
                  :y1="ev.labelY + 4"
                  :x2="ev.cx"
                  :y2="PLOT_BOTTOM"
                  :stroke="ev.color"
                  stroke-width="1.2"
                  stroke-dasharray="4,3"
                  opacity="0.86"
                />
                <circle :cx="ev.cx" :cy="PLOT_TOP" r="2.6" :fill="ev.color" />
                <text
                  :x="ev.textX"
                  :y="ev.labelY"
                  :text-anchor="ev.anchor"
                  font-size="9.5"
                  font-weight="600"
                  :fill="ev.color"
                >
                  {{ ev.label }}
                </text>
              </g>
            </template>

            <!-- Metric Polylines & Hoverable Data Points -->
            <g v-for="ln in plottedLines" :key="ln.key">
              <polyline
                :points="ln.pointsAttr"
                fill="none"
                :stroke="ln.color"
                stroke-width="2"
                stroke-linejoin="round"
              />
              <circle
                v-for="(pt, pi) in ln.dots"
                :key="pi"
                :cx="pt.cx"
                :cy="pt.cy"
                r="2.6"
                :fill="ln.color"
              >
                <title>{{ pt.tooltip }}</title>
              </circle>
            </g>
          </svg>
        </div>
        <div class="empty-chart" v-else>
          {{
            isLiveMode && store.activeRun.running
              ? '正在等待各受控节点上报周期采样批次 (WebSocket 10089 sample_batch)...'
              : '该次测试未采集数值型曲线或尚未勾选任何曲线指标'
          }}
        </div>
      </section>

      <!-- 4. Assertion Results Table -->
      <section class="detail-table-card">
        <div class="sec-hdr">
          <strong>断言检查与测试结果判定明细 ({{ displayAssertions.length }})</strong>
        </div>
        <div class="tbl-scroll">
          <table class="rep-table">
            <thead>
              <tr>
                <th>阶段</th>
                <th>断言编号</th>
                <th>判定模式</th>
                <th>断言表达式</th>
                <th>实测值</th>
                <th>期望值</th>
                <th>耗时 (ms)</th>
                <th>结果与判定说明</th>
              </tr>
            </thead>
            <tbody>
              <tr v-for="(a, i) in displayAssertions" :key="i">
                <td>{{ a.stage }}</td>
                <td class="mono">{{ a.assertion_id }}</td>
                <td><span class="mode-tag">{{ modeText(a.mode) }}</span></td>
                <td class="mono">{{ a.expression }}</td>
                <td class="mono">{{ a.actual_value }}</td>
                <td class="mono">{{ a.expected_value }}</td>
                <td class="mono">{{ (a.elapsed_ms || 0).toFixed(1) }}</td>
                <td :class="a.passed ? 'ok-txt' : 'err-txt'">
                  {{ a.passed ? '✓ ' : '✗ ' }}{{ a.detail }}
                </td>
              </tr>
              <tr v-if="displayAssertions.length === 0">
                <td colspan="8" class="empty-td">暂无断言判定记录</td>
              </tr>
            </tbody>
          </table>
        </div>
      </section>

      <!-- 5. Step Execution Duration Logs Table -->
      <section class="detail-table-card">
        <div class="sec-hdr">
          <strong>多节点步骤执行与命令耗时记录 ({{ displayStepLogs.length }})</strong>
        </div>
        <div class="tbl-scroll">
          <table class="rep-table">
            <thead>
              <tr>
                <th>阶段</th>
                <th>步骤编号</th>
                <th>受控节点</th>
                <th>动作类型</th>
                <th>目标资源路径 / 操作</th>
                <th>相对时刻 (s)</th>
                <th>执行耗时 (ms)</th>
                <th>执行结果说明</th>
              </tr>
            </thead>
            <tbody>
              <tr v-for="(s, i) in displayStepLogs" :key="i">
                <td>{{ s.stage }}</td>
                <td class="mono">{{ s.step_id }}</td>
                <td>{{ s.node_name }}</td>
                <td><span class="mode-tag">{{ s.action_type }}</span></td>
                <td class="mono">{{ s.target_path || s.step_name }}</td>
                <td class="mono">{{ relativeStepSec(s.start_epoch_ms) }}</td>
                <td class="mono">{{ (s.duration_ms || 0).toFixed(2) }}</td>
                <td :class="s.ok ? 'ok-txt' : 'err-txt'">
                  {{ s.ok ? '✓ ' : '✗ ' }}{{ s.message }}
                </td>
              </tr>
              <tr v-if="displayStepLogs.length === 0">
                <td colspan="8" class="empty-td">暂无步骤执行日志</td>
              </tr>
            </tbody>
          </table>
        </div>
      </section>
    </main>

    <div class="empty-main" v-else>
      请从左侧选择实时运行监控或一条历史测试运行记录以查看报告与多节点采样曲线
    </div>
  </div>
</template>

<script setup lang="ts">
import { ref, computed, watch, onMounted, onUnmounted } from 'vue'
import { useTestPlatformStore } from '@/stores/testPlatform'
import type {
  MetricSeriesMeta,
  MetricSamplePoint,
  TestRunSummary,
  StepLogRecord,
  AssertionResultRecord,
  ComputedMetricRecord
} from '@/types/platform'
import {
  resolveVerdictDisplay,
  exportRunReportMarkdown,
  exportRunSamplesCsv
} from '@/utils/reportExporter'

const SVG_W = 920
const SVG_H = 262
const PLOT_LEFT = 64
const PLOT_RIGHT = 852
const PLOT_TOP = 42
const PLOT_BOTTOM = 228
const PLOT_W = PLOT_RIGHT - PLOT_LEFT
const PLOT_H = PLOT_BOTTOM - PLOT_TOP

type ScaleMode = 'raw' | 'normalized' | 'dual'

const store = useTestPlatformStore()
const palette = [
  '#4DCAD2',
  '#00E676',
  '#FFA500',
  '#FF6B8B',
  '#A78BFA',
  '#38BDF8',
  '#F4D03F',
  '#FB7185',
  '#34D399'
]

const scaleMode = ref<ScaleMode>('dual')
const showEventAnnotations = ref(true)
const liveWindowSec = ref<number>(30)
const enabledSeries = ref<Record<string, boolean>>({})
const manualAxisOverrides = ref<Record<string, 'left' | 'right'>>({})
const nowTickMs = ref(Date.now())
let liveClockTimer: ReturnType<typeof setInterval> | null = null

onMounted(() => {
  if (store.activeRun.running) {
    store.switchToLiveMonitor()
  }
  liveClockTimer = setInterval(() => {
    if (store.activeRun.running) {
      nowTickMs.value = Date.now()
    }
  }, 300)
})

onUnmounted(() => {
  if (liveClockTimer) {
    clearInterval(liveClockTimer)
    liveClockTimer = null
  }
})

watch(
  () => store.activeRun.running,
  (running) => {
    if (running) {
      store.switchToLiveMonitor()
    }
  }
)

const hasLiveRunContext = computed(() =>
  Boolean(store.activeRun.run_id && (store.activeRun.running || store.liveSamples.length > 0))
)

const isLiveMode = computed(() =>
  store.reportDataSource === 'live' && hasLiveRunContext.value
)

const displayRunSummary = computed<TestRunSummary | null>(() => {
  if (isLiveMode.value && store.activeRun.run_id) {
    const ar = store.activeRun
    const startMs = ar.start_epoch_ms || nowTickMs.value
    const endMs = ar.end_epoch_ms || (ar.running ? nowTickMs.value : startMs)
    const dur = ar.duration_ms ?? Math.max(0, endMs - startMs)
    const statuses = Object.values(ar.step_statuses || {})
    const passedCnt = ar.passed_steps ?? statuses.filter(s => s.status === 'passed').length
    const totalCnt = ar.total_steps ?? Math.max(statuses.length, store.liveStepLogs.length)

    return {
      run_id: ar.run_id || 'live_run',
      case_name: ar.case_name || '实时运行任务',
      verdict: ar.running ? 'RUNNING' : (ar.verdict || 'PASS'),
      verdict_category: ar.verdict_category,
      verdict_code: ar.verdict_code,
      summary:
        ar.summary ||
        (ar.running
          ? `当前阶段: ${ar.current_stage || '执行中'}${ar.current_step_id ? ` · 正在执行步骤 ${ar.current_step_id}` : ''}`
          : ''),
      start_epoch_ms: startMs,
      end_epoch_ms: ar.running ? 0 : endMs,
      duration_ms: dur,
      total_steps: totalCnt,
      passed_steps: passedCnt,
      total_assertions: ar.total_assertions ?? store.liveAssertions.length,
      passed_assertions:
        ar.passed_assertions ?? store.liveAssertions.filter(a => a.passed).length
    }
  }
  return store.reportRunSummary
})

const displayDurationMs = computed(() => {
  const r = displayRunSummary.value
  if (!r) return 0
  if (isLiveMode.value && store.activeRun.running && r.start_epoch_ms > 0) {
    return Math.max(0, nowTickMs.value - r.start_epoch_ms)
  }
  return r.duration_ms || 0
})

const displayMetricSeries = computed<MetricSeriesMeta[]>(() =>
  isLiveMode.value ? store.liveMetricSeries : store.reportMetricSeries
)

const displaySamples = computed<MetricSamplePoint[]>(() =>
  isLiveMode.value ? store.liveSamples : store.reportSamples
)

const displayStepLogs = computed<StepLogRecord[]>(() =>
  isLiveMode.value ? store.liveStepLogs : store.reportStepLogs
)

const displayAssertions = computed<AssertionResultRecord[]>(() =>
  isLiveMode.value ? store.liveAssertions : store.reportAssertions
)

const displayComputedMetrics = computed<ComputedMetricRecord[]>(() =>
  isLiveMode.value ? [] : store.reportComputedMetrics
)

const currentVerdictInfo = computed(() =>
  resolveVerdictDisplay(displayRunSummary.value || { verdict: 'UNKNOWN' })
)

const verdictTooltipText = computed(() => {
  const r = displayRunSummary.value
  if (!r) return ''
  const parts = [`verdict: ${r.verdict}`]
  if (r.verdict_category) parts.push(`category: ${r.verdict_category}`)
  if (r.verdict_code) parts.push(`code: ${r.verdict_code}`)
  return parts.join(' | ')
})

function seriesKey(s: { node_name: string; metric_path: string }): string {
  return `${s.node_name}::${s.metric_path}`
}

function seriesColor(idx: number): string {
  return palette[idx % palette.length]
}

function shortMetricName(path: string): string {
  const parts = path.split('/')
  return parts.slice(-2).join('/')
}

// Reset manual overrides only when switching to a different run_id, and auto-enable newly discovered series
const activeDisplayRunId = computed(() => displayRunSummary.value?.run_id || '')

watch(activeDisplayRunId, () => {
  enabledSeries.value = {}
  manualAxisOverrides.value = {}
})

watch(
  displayMetricSeries,
  (list) => {
    const next = { ...enabledSeries.value }
    let changed = false
    for (const s of list) {
      const k = seriesKey(s)
      if (next[k] === undefined) {
        next[k] = true
        changed = true
      }
    }
    if (changed) {
      enabledSeries.value = next
    }
  },
  { immediate: true, deep: true }
)

function flipSeriesAxis(key: string) {
  const cur = resolvedSeriesAxisMap.value[key] || 'left'
  manualAxisOverrides.value = {
    ...manualAxisOverrides.value,
    [key]: cur === 'left' ? 'right' : 'left'
  }
}

const numericSamples = computed(() =>
  displaySamples.value.filter(
    s => s.numeric_value !== null && s.numeric_value !== undefined && Number.isFinite(Number(s.numeric_value))
  )
)

const baseRunStartMs = computed(() => {
  if (displayRunSummary.value?.start_epoch_ms && displayRunSummary.value.start_epoch_ms > 0) {
    return displayRunSummary.value.start_epoch_ms
  }
  let earliest = Infinity
  for (const s of displaySamples.value) {
    if (s.timestamp_ms > 0 && s.timestamp_ms < earliest) earliest = s.timestamp_ms
  }
  for (const l of displayStepLogs.value) {
    if (l.start_epoch_ms > 0 && l.start_epoch_ms < earliest) earliest = l.start_epoch_ms
  }
  return Number.isFinite(earliest) ? earliest : 0
})

// X-Axis Time Window [xMinMs, xMaxMs] supporting live rolling window
const xWindow = computed(() => {
  let maxSampleMs = 1000
  for (const s of numericSamples.value) {
    if (s.elapsed_run_ms > maxSampleMs) maxSampleMs = s.elapsed_run_ms
  }
  const baseStart = baseRunStartMs.value
  if (baseStart > 0) {
    for (const st of displayStepLogs.value) {
      const relEnd = (st.end_epoch_ms || st.start_epoch_ms) - baseStart
      if (relEnd > maxSampleMs) maxSampleMs = relEnd
    }
  }
  if (isLiveMode.value && store.activeRun.running && displayDurationMs.value > maxSampleMs) {
    maxSampleMs = displayDurationMs.value
  }

  if (isLiveMode.value && liveWindowSec.value > 0) {
    const winMs = liveWindowSec.value * 1000
    if (maxSampleMs > winMs) {
      return { minMs: maxSampleMs - winMs, maxMs: maxSampleMs }
    }
    return { minMs: 0, maxMs: Math.max(maxSampleMs, 5000) }
  }

  return { minMs: 0, maxMs: Math.max(1000, maxSampleMs) }
})

// Group visible numeric points by series key
const visiblePointsBySeries = computed(() => {
  const { minMs, maxMs } = xWindow.value
  const map = new Map<string, MetricSamplePoint[]>()
  for (const s of numericSamples.value) {
    if (s.elapsed_run_ms < minMs || s.elapsed_run_ms > maxMs) continue
    const k = seriesKey(s)
    if (!enabledSeries.value[k]) continue
    const arr = map.get(k)
    if (arr) arr.push(s)
    else map.set(k, [s])
  }
  return map
})

// Per-series min/max stats for normalization & automatic dual-axis scale grouping
const seriesStatsMap = computed(() => {
  const stats = new Map<string, { min: number; max: number; absMax: number }>()
  for (const [k, pts] of visiblePointsBySeries.value.entries()) {
    let minV = Infinity
    let maxV = -Infinity
    for (const p of pts) {
      const v = Number(p.numeric_value)
      if (v < minV) minV = v
      if (v > maxV) maxV = v
    }
    if (Number.isFinite(minV) && Number.isFinite(maxV)) {
      stats.set(k, {
        min: minV,
        max: maxV,
        absMax: Math.max(Math.abs(minV), Math.abs(maxV))
      })
    }
  }
  return stats
})

// Automatic Dual-Axis Assignment:
// Primary rule: absMax > 100 -> 'left' (coordinates / latency ms), absMax <= 100 -> 'right' (error m / CPU % / 0-1 status).
// Secondary fallback: if all enabled series are <= 100 and mix > 1.5 with boolean <= 1.5, split > 1.5 left & <= 1.5 right.
const resolvedSeriesAxisMap = computed<Record<string, 'left' | 'right'>>(() => {
  const out: Record<string, 'left' | 'right'> = {}
  const entries = Array.from(seriesStatsMap.value.entries())
  const hasLarge = entries.some(([, st]) => st.absMax > 100)
  const hasSmall = entries.some(([, st]) => st.absMax <= 100)
  const hasMid = entries.some(([, st]) => st.absMax > 1.5 && st.absMax <= 100)
  const hasBool = entries.some(([, st]) => st.absMax <= 1.5)

  for (const s of displayMetricSeries.value) {
    const k = seriesKey(s)
    if (manualAxisOverrides.value[k]) {
      out[k] = manualAxisOverrides.value[k]
      continue
    }
    const st = seriesStatsMap.value.get(k)
    if (!st) {
      out[k] = 'left'
      continue
    }
    if (hasLarge && hasSmall) {
      out[k] = st.absMax > 100 ? 'left' : 'right'
    } else if (!hasLarge && hasMid && hasBool) {
      out[k] = st.absMax > 1.5 ? 'left' : 'right'
    } else {
      out[k] = st.absMax > 100 ? 'left' : 'right'
    }
  }
  return out
})

function padBounds(minV: number, maxV: number, fallbackMax = 100): { min: number; max: number } {
  if (!Number.isFinite(minV) || !Number.isFinite(maxV)) return { min: 0, max: fallbackMax }
  if (Math.abs(maxV - minV) < 1e-6) {
    if (minV === 0) return { min: -0.1, max: 1.1 }
    if (minV === 1) return { min: -0.05, max: 1.15 }
    const delta = Math.max(1, Math.abs(minV) * 0.1)
    return { min: minV - delta, max: maxV + delta }
  }
  const pad = (maxV - minV) * 0.06
  return { min: minV - pad, max: maxV + pad }
}

const rawBounds = computed(() => {
  let minV = Infinity
  let maxV = -Infinity
  for (const st of seriesStatsMap.value.values()) {
    if (st.min < minV) minV = st.min
    if (st.max > maxV) maxV = st.max
  }
  return padBounds(minV, maxV, 100)
})

const dualAxisBounds = computed(() => {
  let lMin = Infinity
  let lMax = -Infinity
  let rMin = Infinity
  let rMax = -Infinity

  for (const [k, st] of seriesStatsMap.value.entries()) {
    const side = resolvedSeriesAxisMap.value[k] || 'left'
    if (side === 'right') {
      if (st.min < rMin) rMin = st.min
      if (st.max > rMax) rMax = st.max
    } else {
      if (st.min < lMin) lMin = st.min
      if (st.max > lMax) lMax = st.max
    }
  }

  return {
    left: padBounds(lMin, lMax, 500),
    hasLeft: Number.isFinite(lMin),
    right: padBounds(rMin, rMax, 10),
    hasRight: Number.isFinite(rMin)
  }
})

function fmtAxisNum(v: number): string {
  const abs = Math.abs(v)
  if (abs >= 1000) return v.toFixed(0)
  if (abs >= 10) return v.toFixed(1)
  return v.toFixed(2)
}

const leftAxisHeader = computed(() => {
  if (scaleMode.value === 'normalized') return '归一化 [0~1]'
  if (scaleMode.value === 'dual') return '左轴'
  return '数值'
})

const yGridTicks = computed(() => {
  const ratios = [1, 0.75, 0.5, 0.25, 0]
  return ratios.map((r) => {
    const y = Math.round((PLOT_BOTTOM - r * PLOT_H) * 10) / 10
    if (scaleMode.value === 'normalized') {
      return { y, leftLabel: r.toFixed(2), rightLabel: '' }
    }
    if (scaleMode.value === 'raw') {
      const val = rawBounds.value.min + r * (rawBounds.value.max - rawBounds.value.min)
      return { y, leftLabel: fmtAxisNum(val), rightLabel: '' }
    }
    const db = dualAxisBounds.value
    const lVal = db.left.min + r * (db.left.max - db.left.min)
    const rVal = db.right.min + r * (db.right.max - db.right.min)
    return {
      y,
      leftLabel: db.hasLeft ? fmtAxisNum(lVal) : '-',
      rightLabel: db.hasRight ? fmtAxisNum(rVal) : '-'
    }
  })
})

const xTicks = computed(() => {
  const { minMs, maxMs } = xWindow.value
  const span = Math.max(1, maxMs - minMs)
  return [0, 0.25, 0.5, 0.75, 1].map((r, idx) => {
    const tMs = minMs + r * span
    return {
      x: Math.round((PLOT_LEFT + r * PLOT_W) * 10) / 10,
      label: `${(tMs / 1000).toFixed(1)}s`,
      anchor: idx === 0 ? 'start' : idx === 4 ? 'end' : 'middle'
    }
  })
})

function elapsedToX(ms: number): number {
  const { minMs, maxMs } = xWindow.value
  const span = Math.max(1, maxMs - minMs)
  const ratio = (ms - minMs) / span
  return PLOT_LEFT + Math.max(0, Math.min(1, ratio)) * PLOT_W
}

const plottedLines = computed(() => {
  const mode = scaleMode.value
  const rawB = rawBounds.value
  const dualB = dualAxisBounds.value

  return displayMetricSeries.value
    .map((meta, idx) => {
      const k = seriesKey(meta)
      if (!enabledSeries.value[k]) return null
      const pts = visiblePointsBySeries.value.get(k)
      if (!pts || pts.length === 0) return null

      // Downsample slightly only if a single series exceeds 600 points in view so SVG stays 60fps
      const stride = pts.length > 600 ? Math.ceil(pts.length / 600) : 1
      const sampledPts = stride === 1 ? pts : pts.filter((_, i) => i % stride === 0 || i === pts.length - 1)
      const st = seriesStatsMap.value.get(k) || { min: 0, max: 1, absMax: 1 }
      const axisSide = resolvedSeriesAxisMap.value[k] || 'left'

      const dots = sampledPts.map((p) => {
        const v = Number(p.numeric_value)
        const cx = Math.round(elapsedToX(p.elapsed_run_ms) * 10) / 10
        let normRatio = 0.5

        if (mode === 'normalized') {
          const span = st.max - st.min
          if (Math.abs(span) < 1e-6) {
            normRatio = v === 0 ? 0.08 : v === 1 ? 0.92 : 0.5
          } else {
            normRatio = 0.05 + ((v - st.min) / span) * 0.9
          }
        } else if (mode === 'raw') {
          const span = rawB.max - rawB.min || 1
          normRatio = (v - rawB.min) / span
        } else {
          const b = axisSide === 'right' ? dualB.right : dualB.left
          const span = b.max - b.min || 1
          normRatio = (v - b.min) / span
        }

        const clamped = Math.max(0, Math.min(1, normRatio))
        const cy = Math.round((PLOT_BOTTOM - clamped * PLOT_H) * 10) / 10
        const axisNote = mode === 'dual' ? ` [${axisSide === 'right' ? '右轴' : '左轴'}]` : ''
        const normNote =
          mode === 'normalized' && Math.abs(st.max - st.min) >= 1e-6
            ? ` (归一化 ${((v - st.min) / (st.max - st.min)).toFixed(2)})`
            : ''

        return {
          cx,
          cy,
          tooltip: `[${meta.node_name}] ${shortMetricName(meta.metric_path)}${axisNote} @ ${(
            p.elapsed_run_ms / 1000
          ).toFixed(2)}s = ${v}${normNote}`
        }
      })

      return {
        key: k,
        color: seriesColor(idx),
        pointsAttr: dots.map(d => `${d.cx},${d.cy}`).join(' '),
        dots
      }
    })
    .filter((item): item is NonNullable<typeof item> => item !== null)
})

// Identify Fault Injection Steps & Compute Active Fault Duration Background Bands
function isFaultInjectionLog(s: StepLogRecord): boolean {
  if (s.action_type === 'fault') return true
  const tp = s.target_path || ''
  const sn = s.step_name || ''
  if (tp.includes('清除全部故障') || sn.includes('清除全部故障')) return false
  return (
    tp.includes('故障注入控制/注入') ||
    tp.includes('暂停业务容器') ||
    tp.includes('故障注入') ||
    sn.includes('注入故障') ||
    sn.includes('暂停业务容器')
  )
}

function inferFaultDurationMs(s: StepLogRecord, startElapsedMs: number): number {
  // 1. Parse output_json or args JSON
  if (s.output_json) {
    try {
      const obj = JSON.parse(s.output_json)
      if (obj && Number(obj.duration_ms) > 0) return Number(obj.duration_ms)
      if (obj?.data && Number(obj.data.duration_ms) > 0) return Number(obj.data.duration_ms)
    } catch {
      // ignore
    }
    const mOut = s.output_json.match(/duration_ms["\s:=]+(\d+)/)
    if (mOut) return Number(mOut[1])
  }

  // 2. Parse message for duration_ms or Xms
  const mMsg = (s.message || '').match(/(?:持续|duration_ms|时长)[^\d]{0,8}(\d+)\s*ms/i) ||
    (s.message || '').match(/(\d{3,6})\s*ms/)
  if (mMsg && Number(mMsg[1]) >= 400) {
    return Number(mMsg[1])
  }

  // 3. Look up step_id in loaded flowGraph
  const fnode = store.flowGraph.nodes.find(n => n.id === s.step_id)
  if (fnode?.spec?.args?.duration_ms && Number(fnode.spec.args.duration_ms) > 0) {
    return Number(fnode.spec.args.duration_ms)
  }

  // 4. Inspect sampled 当前激活故障数 on the same node to detect exact 1 -> 0 transition
  const faultCountSamples = numericSamples.value.filter(
    p =>
      p.node_name === s.node_name &&
      p.metric_path.includes('当前激活故障数') &&
      p.elapsed_run_ms >= startElapsedMs
  )
  if (faultCountSamples.length > 0) {
    let sawActive = false
    for (const fp of faultCountSamples) {
      if (Number(fp.numeric_value) >= 1) sawActive = true
      else if (sawActive && Number(fp.numeric_value) === 0) {
        return Math.max(500, fp.elapsed_run_ms - startElapsedMs)
      }
    }
  }

  return 3500
}

interface FaultInterval {
  stepId: string
  nodeName: string
  startMs: number
  endMs: number
  recoveredByTimer: boolean
  summary: string
}

const faultIntervals = computed<FaultInterval[]>(() => {
  const baseStart = baseRunStartMs.value
  if (baseStart <= 0) return []
  const logs = displayStepLogs.value
  const out: FaultInterval[] = []

  logs.forEach((s, idx) => {
    if (!isFaultInjectionLog(s)) return
    const startMs = Math.max(0, (s.start_epoch_ms || s.end_epoch_ms) - baseStart)
    const plannedDur = inferFaultDurationMs(s, startMs)
    let endMs = startMs + plannedDur
    let recoveredByTimer = true

    // Cap if a subsequent explicit clear-fault or cleanup step occurred earlier
    for (let j = idx + 1; j < logs.length; j++) {
      const nxt = logs[j]
      const isClear =
        (nxt.target_path || '').includes('清除全部故障') ||
        (nxt.step_name || '').includes('清除全部故障')
      if (isClear && (!nxt.node_name || nxt.node_name === s.node_name)) {
        const clearMs = Math.max(startMs, nxt.start_epoch_ms - baseStart)
        if (clearMs < endMs) {
          endMs = clearMs
          recoveredByTimer = false
        }
        break
      }
    }

    if (isLiveMode.value && store.activeRun.running) {
      endMs = Math.min(endMs, Math.max(startMs + 200, displayDurationMs.value))
    }

    out.push({
      stepId: s.step_id,
      nodeName: s.node_name,
      startMs,
      endMs,
      recoveredByTimer,
      summary: s.target_path ? s.target_path.split('/').pop() || s.step_name : s.step_name
    })
  })

  return out
})

const renderedFaultBands = computed(() => {
  const { minMs, maxMs } = xWindow.value
  return faultIntervals.value
    .filter(fb => fb.endMs >= minMs && fb.startMs <= maxMs)
    .map((fb) => {
      const x1 = Math.round(elapsedToX(Math.max(minMs, fb.startMs)) * 10) / 10
      const x2 = Math.round(elapsedToX(Math.min(maxMs, fb.endMs)) * 10) / 10
      const durSec = ((fb.endMs - fb.startMs) / 1000).toFixed(2)
      return {
        x1,
        x2,
        bandLabel: `故障持续 (${fb.nodeName} · ${durSec}s)`,
        tooltip: `[${fb.stepId}] ${fb.nodeName} ${fb.summary}\n故障区间: ${(fb.startMs / 1000).toFixed(2)}s ~ ${(
          fb.endMs / 1000
        ).toFixed(2)}s (持续 ${durSec}s)`
      }
    })
})

interface RawEventMarker {
  elapsedMs: number
  label: string
  color: string
  tooltip: string
}

const renderedEventMarkers = computed(() => {
  const baseStart = baseRunStartMs.value
  if (baseStart <= 0) return []
  const { minMs, maxMs } = xWindow.value
  const rawMarkers: RawEventMarker[] = []
  let sawCleanupStart = false

  for (const s of displayStepLogs.value) {
    const tMs = Math.max(0, (s.start_epoch_ms || s.end_epoch_ms) - baseStart)
    const tp = s.target_path || ''
    const sn = s.step_name || ''
    const shortNode = (s.node_name || '').replace('无人艇', '艇').replace('无人机', '机').replace('节点', '')

    if (isFaultInjectionLog(s)) {
      rawMarkers.push({
        elapsedMs: tMs,
        label: `注入网卡故障(${shortNode || s.step_id})`,
        color: '#FF6B6B',
        tooltip: `[${s.step_id}] ${s.node_name} · ${tp || sn} @ ${(tMs / 1000).toFixed(2)}s\n${s.message}`
      })
    } else if (s.action_type === 'event_triggered') {
      rawMarkers.push({
        elapsedMs: tMs,
        label: `事件触发(${s.step_id})`,
        color: '#FFD166',
        tooltip: `[${s.step_id}] 后台事件触发 @ ${(tMs / 1000).toFixed(2)}s\n${s.message}`
      })
    } else if (s.action_type === 'if_branch') {
      rawMarkers.push({
        elapsedMs: tMs,
        label: `条件分支(${s.step_id})`,
        color: '#C084FC',
        tooltip: `[${s.step_id}] 跨节点条件分支求值 @ ${(tMs / 1000).toFixed(2)}s\n${s.message}`
      })
    } else if (tp.includes('下发协同任务') || sn.includes('协同任务')) {
      rawMarkers.push({
        elapsedMs: tMs,
        label: '下发协同任务',
        color: '#4DCAD2',
        tooltip: `[${s.step_id}] ${s.node_name} 下发协同任务 @ ${(tMs / 1000).toFixed(2)}s\n${s.message}`
      })
    } else if (tp.includes('停止基础服务')) {
      rawMarkers.push({
        elapsedMs: tMs,
        label: `卸载服务(${shortNode})`,
        color: '#FF9F43',
        tooltip: `[${s.step_id}] ${s.node_name} 停止基础服务 @ ${(tMs / 1000).toFixed(2)}s`
      })
    } else if (tp.includes('启动基础服务')) {
      rawMarkers.push({
        elapsedMs: tMs,
        label: `恢复服务(${shortNode})`,
        color: '#2ECC71',
        tooltip: `[${s.step_id}] ${s.node_name} 启动基础服务 @ ${(tMs / 1000).toFixed(2)}s`
      })
    } else if (tp.includes('启动仿真')) {
      rawMarkers.push({
        elapsedMs: tMs,
        label: '启动仿真引擎',
        color: '#63B3FF',
        tooltip: `[${s.step_id}] 启动战场物理仿真 @ ${(tMs / 1000).toFixed(2)}s`
      })
    } else if (s.stage === '环境清理' && !sawCleanupStart) {
      sawCleanupStart = true
      rawMarkers.push({
        elapsedMs: tMs,
        label: '清除故障/环境清理',
        color: '#58D68D',
        tooltip: `[${s.step_id}] 进入环境清理阶段 @ ${(tMs / 1000).toFixed(2)}s`
      })
    } else if (s.stage === '测试执行' && (tp.includes('清除全部故障') || sn.includes('清除全部故障'))) {
      rawMarkers.push({
        elapsedMs: tMs,
        label: `清除故障(${shortNode})`,
        color: '#58D68D',
        tooltip: `[${s.step_id}] ${s.node_name} 清除全部故障 @ ${(tMs / 1000).toFixed(2)}s`
      })
    }
  }

  // Add automatic fault timer expiration recovery markers when no explicit marker sits within 400ms
  for (const fb of faultIntervals.value) {
    if (!fb.recoveredByTimer) continue
    if (isLiveMode.value && store.activeRun.running && fb.endMs >= displayDurationMs.value - 150) continue
    const nearExisting = rawMarkers.some(m => Math.abs(m.elapsedMs - fb.endMs) < 400)
    if (!nearExisting) {
      rawMarkers.push({
        elapsedMs: fb.endMs,
        label: '故障超时自动恢复',
        color: '#58D68D',
        tooltip: `[${fb.stepId}] ${fb.nodeName} 单调时钟到期自动清除故障 @ ${(fb.endMs / 1000).toFixed(2)}s`
      })
    }
  }

  const visible = rawMarkers
    .filter(m => m.elapsedMs >= minMs && m.elapsedMs <= maxMs)
    .sort((a, b) => a.elapsedMs - b.elapsedMs)

  // Stagger top labels across 3 rows so nearby event labels never overlap
  const rowLastRightX = [-999, -999, -999]
  return visible.map((m) => {
    const cx = Math.round(elapsedToX(m.elapsedMs) * 10) / 10
    const approxW = m.label.length * 9 + 10
    let chosenRow = 0
    for (let r = 0; r < 3; r++) {
      if (cx - approxW / 2 > rowLastRightX[r] + 8) {
        chosenRow = r
        break
      }
      if (rowLastRightX[r] < rowLastRightX[chosenRow]) {
        chosenRow = r
      }
    }
    const labelY = 12 + chosenRow * 11
    let anchor: 'start' | 'middle' | 'end' = 'middle'
    let textX = cx
    if (cx < PLOT_LEFT + 44) {
      anchor = 'start'
      textX = cx + 2
      rowLastRightX[chosenRow] = cx + approxW
    } else if (cx > PLOT_RIGHT - 44) {
      anchor = 'end'
      textX = cx - 2
      rowLastRightX[chosenRow] = cx
    } else {
      rowLastRightX[chosenRow] = cx + approxW / 2
    }

    return {
      ...m,
      cx,
      textX,
      anchor,
      labelY
    }
  })
})

function metricCardTone(name: string): string {
  if (name.includes('RMSE') || name.includes('误差')) return 'mc-accuracy'
  if (name.includes('故障') || name.includes('恢复') || name.includes('接管')) return 'mc-recovery'
  return 'mc-general'
}

function formatMetricVal(v: number): string {
  if (!Number.isFinite(v)) return '-'
  if (Number.isInteger(v)) return String(v)
  return Math.abs(v) >= 100 ? v.toFixed(1) : v.toFixed(2)
}

function modeText(m: string): string {
  if (m === 'within') return '限时响应'
  if (m === 'hold') return '持续稳定'
  return '即时比对'
}

function formatDateTime(ms: number): string {
  if (!ms) return '-'
  const d = new Date(ms)
  return d.toLocaleTimeString('zh-CN', { hour12: false })
}

function relativeStepSec(stepStartEpochMs: number): string {
  const base = baseRunStartMs.value
  if (!base || !stepStartEpochMs || stepStartEpochMs < base) return '0.00s'
  return `+${((stepStartEpochMs - base) / 1000).toFixed(2)}s`
}

function handleExportMarkdown() {
  if (!displayRunSummary.value) return
  const fname = exportRunReportMarkdown({
    run: {
      ...displayRunSummary.value,
      duration_ms: displayDurationMs.value
    },
    computedMetrics: displayComputedMetrics.value,
    assertions: displayAssertions.value,
    stepLogs: displayStepLogs.value,
    sampleCount: displaySamples.value.length
  })
  store.statusBanner = `已导出结构化 Markdown 测试报告: ${fname}`
}

function handleExportCsv() {
  if (!displayRunSummary.value) return
  const fname = exportRunSamplesCsv(displayRunSummary.value.run_id, displaySamples.value)
  store.statusBanner = `已导出 UTF-8 BOM 采样时间序列 CSV (${displaySamples.value.length} 行): ${fname}`
}
</script>

<style scoped>
.reports-view {
  flex: 1;
  display: flex;
  min-height: 0;
  overflow: hidden;
}

.runs-sidebar {
  width: 280px;
  background: var(--bg-panel);
  border-right: 1px solid var(--border-light);
  display: flex;
  flex-direction: column;
  flex-shrink: 0;
}

.side-hdr {
  padding: 9px 12px;
  background: var(--bg-secondary);
  border-bottom: 1px solid var(--border);
  display: flex;
  justify-content: space-between;
  align-items: center;
  font-size: 13px;
  color: var(--text-bright);
}

.side-sub-hdr {
  padding: 6px 12px 4px;
  font-size: 11px;
  color: var(--text-dim);
  border-bottom: 1px solid rgba(3, 74, 112, 0.35);
}

.mini-refresh {
  padding: 2px 8px;
  font-size: 11px;
  background: var(--bg-primary);
  border: 1px solid var(--border-light);
  color: var(--text-primary);
  border-radius: 3px;
  cursor: pointer;
}
.mini-refresh:hover { border-color: var(--accent); color: var(--text-bright); }

.live-entry-wrap {
  padding: 6px 6px 2px;
}

.live-run-card {
  padding: 8px 10px;
  border: 1px solid rgba(77, 202, 210, 0.45);
  border-radius: var(--radius);
  background: rgba(0, 58, 96, 0.45);
  cursor: pointer;
  display: flex;
  flex-direction: column;
  gap: 3px;
}
.live-run-card:hover { background: var(--bg-hover); }
.live-run-card.active {
  background: rgba(0, 78, 128, 0.72);
  border-color: var(--accent);
  box-shadow: inset 0 0 0 1px rgba(77, 202, 210, 0.35);
}

.live-dot-wrap {
  display: inline-flex;
  align-items: center;
  gap: 6px;
  font-size: 12px;
  color: #8BE9FD;
}

.live-dot {
  width: 8px;
  height: 8px;
  border-radius: 50%;
  background: #4DCAD2;
}
.live-dot.pulse {
  background: #00E676;
  box-shadow: 0 0 8px #00E676;
}

.runs-list {
  flex: 1;
  overflow-y: auto;
  padding: 6px;
  display: flex;
  flex-direction: column;
  gap: 6px;
}

.run-card {
  padding: 8px 10px;
  border: 1px solid var(--border);
  border-radius: var(--radius);
  background: var(--bg-secondary);
  cursor: pointer;
}
.run-card:hover { background: var(--bg-hover); }
.run-card.active { background: var(--bg-selected); border-color: var(--accent); }

.rc-top {
  display: flex;
  justify-content: space-between;
  align-items: center;
  gap: 6px;
  margin-bottom: 3px;
}

.rc-name {
  font-size: 12.5px;
  font-weight: 600;
  color: var(--text-bright);
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: nowrap;
}

.rc-verdict {
  font-size: 10.5px;
  padding: 1px 6px;
  border-radius: 3px;
  font-weight: 700;
  flex-shrink: 0;
}

.rc-meta, .rc-stats {
  font-size: 11px;
  color: var(--text-dim);
  display: flex;
  justify-content: space-between;
  align-items: center;
}

.rc-cat-mini {
  font-size: 10px;
  color: #7AB8E0;
}

/* Semantic Layered Verdict Tones */
.tone-pass {
  background: rgba(0, 204, 102, 0.22);
  color: #38F28D;
  border: 1px solid rgba(0, 204, 102, 0.45);
}
.tone-fail {
  background: rgba(220, 53, 69, 0.25);
  color: #FF7875;
  border: 1px solid rgba(255, 85, 85, 0.45);
}
.tone-late {
  background: rgba(255, 122, 45, 0.24);
  color: #FFA94D;
  border: 1px solid rgba(255, 145, 65, 0.5);
}
.tone-warn {
  background: rgba(250, 173, 20, 0.22);
  color: #FFD666;
  border: 1px solid rgba(250, 173, 20, 0.45);
}
.tone-running {
  background: rgba(77, 202, 210, 0.22);
  color: #7CE8FF;
  border: 1px solid rgba(77, 202, 210, 0.5);
}

.report-main {
  flex: 1;
  overflow-y: auto;
  padding: 12px;
  display: flex;
  flex-direction: column;
  gap: 11px;
}

.summary-bar {
  background: var(--bg-panel);
  border: 1px solid var(--border-light);
  border-radius: var(--radius);
  padding: 11px 15px;
  display: flex;
  justify-content: space-between;
  align-items: center;
  flex-wrap: wrap;
  gap: 12px;
}

.sum-left {
  flex: 1;
  min-width: 280px;
}

.title-row {
  display: flex;
  align-items: center;
  gap: 8px;
  margin-bottom: 4px;
}

.live-tag {
  font-size: 11px;
  font-weight: 700;
  color: #00E676;
  background: rgba(0, 230, 118, 0.14);
  border: 1px solid rgba(0, 230, 118, 0.4);
  padding: 1px 7px;
  border-radius: 10px;
}

.rep-title { font-size: 15.5px; color: var(--text-bright); margin: 0; }
.rep-sub { font-size: 12px; color: var(--text-secondary); }
.rep-summary-txt { font-size: 11.5px; color: var(--text-dim); margin-top: 3px; }

.sum-right {
  display: flex;
  align-items: center;
  gap: 12px;
  flex-wrap: wrap;
}

.verdict-stack {
  display: flex;
  align-items: center;
  gap: 6px;
}

.cat-badge {
  font-size: 11px;
  padding: 3px 8px;
  border-radius: var(--radius-sm);
  font-weight: 600;
}
.cat-sut {
  background: rgba(77, 202, 210, 0.14);
  color: #8BE9FD;
  border: 1px solid rgba(77, 202, 210, 0.35);
}
.cat-sys {
  background: rgba(255, 165, 0, 0.16);
  color: #FFD070;
  border: 1px solid rgba(255, 165, 0, 0.4);
}
.cat-running {
  background: rgba(0, 230, 118, 0.14);
  color: #69FFAB;
  border: 1px solid rgba(0, 230, 118, 0.35);
}

.big-verdict {
  font-size: 13px;
  padding: 4px 12px;
  border-radius: var(--radius);
  font-weight: 700;
}

.export-btns {
  display: flex;
  gap: 6px;
}

.exp-btn {
  height: 30px;
  padding: 0 11px;
  background: var(--bg-secondary);
  border: 1px solid var(--accent-dim);
  color: var(--text-bright);
  border-radius: var(--radius-sm);
  font-size: 12px;
  font-weight: 600;
  cursor: pointer;
}
.exp-btn:hover:not(:disabled) {
  border-color: var(--accent);
  background: var(--bg-selected);
}
.exp-btn:disabled {
  opacity: 0.42;
  cursor: not-allowed;
}

/* Quantitative Computed Metrics Cards */
.metrics-grid {
  display: grid;
  grid-template-columns: repeat(auto-fit, minmax(175px, 1fr));
  gap: 9px;
}

.metric-card {
  background: var(--bg-panel);
  border: 1px solid var(--border-light);
  border-left: 3px solid var(--accent);
  border-radius: var(--radius);
  padding: 9px 12px;
  display: flex;
  flex-direction: column;
  gap: 3px;
}
.metric-card.mc-accuracy { border-left-color: #4DCAD2; }
.metric-card.mc-recovery { border-left-color: #FFA500; }
.metric-card.mc-general { border-left-color: #58D68D; }

.mc-name {
  font-size: 11.5px;
  color: var(--text-secondary);
  font-weight: 600;
}

.mc-val-row {
  display: flex;
  align-items: baseline;
  gap: 4px;
}

.mc-val {
  font-family: var(--font-mono);
  font-size: 18px;
  font-weight: 800;
  color: var(--text-bright);
}

.mc-unit {
  font-family: var(--font-mono);
  font-size: 11.5px;
  color: var(--accent);
}

.mc-detail {
  font-size: 10.5px;
  color: var(--text-dim);
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: nowrap;
}

.live-metrics-hint {
  padding: 7px 12px;
  background: rgba(77, 202, 210, 0.08);
  border: 1px dashed rgba(77, 202, 210, 0.35);
  border-radius: var(--radius);
  font-size: 11.5px;
  color: var(--text-secondary);
}

/* Curve Card & Controls */
.curve-card, .detail-table-card {
  background: var(--bg-panel);
  border: 1px solid var(--border-light);
  border-radius: var(--radius);
  display: flex;
  flex-direction: column;
}

.sec-hdr {
  padding: 8px 12px;
  background: var(--bg-secondary);
  border-bottom: 1px solid var(--border);
  display: flex;
  align-items: center;
  justify-content: space-between;
  flex-wrap: wrap;
  gap: 8px;
  font-size: 13px;
  color: var(--text-bright);
}

.hdr-left {
  display: flex;
  align-items: center;
  gap: 12px;
  flex-wrap: wrap;
}

.evt-chk {
  display: inline-flex;
  align-items: center;
  gap: 5px;
  font-size: 11.5px;
  font-weight: 400;
  color: var(--text-secondary);
  cursor: pointer;
}

.chart-controls {
  display: flex;
  align-items: center;
  gap: 8px;
  flex-wrap: wrap;
}

.seg-group {
  display: inline-flex;
  border: 1px solid var(--border-light);
  border-radius: var(--radius-sm);
  overflow: hidden;
  background: var(--bg-tertiary);
}

.seg-btn {
  padding: 3px 10px;
  font-size: 11.5px;
  border: none;
  border-right: 1px solid var(--border);
  background: transparent;
  color: var(--text-secondary);
  cursor: pointer;
}
.seg-btn:last-child { border-right: none; }
.seg-btn:hover { color: var(--text-bright); background: var(--bg-hover); }
.seg-btn.active {
  background: var(--bg-selected);
  color: #FFFFFF;
  font-weight: 700;
}

.series-bar {
  padding: 7px 12px;
  border-bottom: 1px solid rgba(2, 54, 86, 0.7);
  background: rgba(0, 26, 46, 0.45);
}

.series-toggles {
  display: flex;
  flex-wrap: wrap;
  gap: 6px;
}

.series-chk {
  display: inline-flex;
  align-items: center;
  gap: 4px;
  font-size: 11px;
  padding: 2px 8px;
  border: 1px solid var(--border-light);
  border-radius: 12px;
  background: var(--bg-primary);
  cursor: pointer;
}

.series-chk.derived {
  background: rgba(77, 202, 210, 0.14);
}

.axis-pill {
  font-family: var(--font-mono);
  font-size: 10px;
  font-weight: 700;
  padding: 0 4px;
  border-radius: 3px;
}
.axis-pill.ax-left {
  color: #7CE8FF;
  background: rgba(77, 202, 210, 0.16);
}
.axis-pill.ax-right {
  color: #FFD166;
  background: rgba(255, 193, 7, 0.16);
}

.chart-box { padding: 8px 10px 6px; }
.curve-svg { width: 100%; height: 252px; display: block; }

.empty-chart, .empty-tip, .empty-main {
  padding: 28px;
  text-align: center;
  color: var(--text-dim);
  font-size: 13px;
}
.empty-main { flex: 1; display: flex; align-items: center; justify-content: center; }

.tbl-scroll { max-height: 240px; overflow: auto; }
.rep-table { width: 100%; border-collapse: collapse; font-size: 12px; }
.rep-table th {
  position: sticky;
  top: 0;
  background: var(--bg-grid-header);
  color: var(--text-bright);
  text-align: left;
  padding: 6px 10px;
}
.rep-table td {
  padding: 5px 10px;
  border-bottom: 1px solid var(--border);
}
.empty-td {
  text-align: center;
  color: var(--text-dim);
  padding: 14px !important;
}

.mono { font-family: var(--font-mono); font-size: 11.5px; }
.mode-tag {
  padding: 1px 6px;
  border-radius: 3px;
  background: var(--bg-secondary);
  color: var(--accent);
  font-size: 11px;
}
.ok-txt { color: var(--color-online); }
.err-txt { color: #FF7070; }
</style>
