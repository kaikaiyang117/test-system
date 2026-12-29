<template>
  <section
    class="wb-bottom-drawer"
    :class="{ collapsed }"
    :style="{ height: collapsed ? '32px' : heightPx + 'px' }"
  >
    <!-- Drawer Header Tabs -->
    <header class="wbd-header">
      <div class="wbd-tabs" role="tablist" aria-label="编排诊断与运行期遥测面板">
        <button
          type="button"
          class="wbd-tab"
          :class="{ active: activeTab === 'diagnostics' }"
          @click="selectDrawerTab('diagnostics')"
        >
          <span>语法检查</span>
          <span v-if="diagnostics.length > 0" class="wbd-badge is-err">{{ diagnostics.length }}</span>
          <span v-else class="wbd-ok-dot"></span>
        </button>

        <button
          type="button"
          class="wbd-tab"
          :class="{ active: activeTab === 'timing' }"
          @click="selectDrawerTab('timing')"
        >
          <span>时间约束</span>
          <span v-if="timeWindowSteps.length > 0" class="wbd-badge">{{ timeWindowSteps.length }}</span>
        </button>

        <button
          type="button"
          class="wbd-tab"
          :class="{ active: activeTab === 'curves' }"
          @click="selectDrawerTab('curves')"
        >
          <span>实时曲线</span>
          <span class="wbd-badge tabular-nums" :class="{ 'is-live': Boolean(store.activeRun.running) }">
            {{ activeSamples.length }} 点
          </span>
        </button>

        <button
          type="button"
          class="wbd-tab"
          :class="{ active: activeTab === 'events' }"
          @click="selectDrawerTab('events')"
        >
          <span>执行日志</span>
          <span class="wbd-badge tabular-nums">
            {{ activeStepLogs.length }}
          </span>
          <span v-if="activePlanRevisions.length > 0" class="wbd-rev-pill">
            Rev #{{ store.activeRun.plan_revision || activePlanRevisions.length }}
          </span>
        </button>
      </div>

      <div class="wbd-actions">
        <!-- Compact E2E-compatible .live-run-card streaming indicator -->
        <div
          v-if="hasRunData"
          class="live-run-card"
          :class="{ active: true, running: Boolean(store.activeRun.running) }"
        >
          <span class="live-dot" :class="{ pulse: Boolean(store.activeRun.running) }"></span>
          <span class="lrc-state">{{ store.activeRun.running ? '采集中' : '已结束' }}</span>
          <span class="lrc-sep">·</span>
          <span class="lrc-count tabular-nums">实时点 {{ activeSamples.length }}</span>
        </div>

        <button
          type="button"
          class="wbd-collapse-btn"
          @click="$emit('update:collapsed', !collapsed)"
          :title="collapsed ? '展开底部诊断与遥测抽屉' : '折叠底部诊断与遥测抽屉'"
        >
          {{ collapsed ? '展开' : '收起' }}
        </button>
      </div>
    </header>

    <!-- Drawer Body -->
    <div v-if="!collapsed" class="wbd-body">
      <!-- TAB 1: Pure Syntax Diagnostics -->
      <div v-if="activeTab === 'diagnostics'" class="single-tab-col">
        <div class="diag-col" style="border-right: none">
          <div class="sub-hdr">
            <strong>脚本静态检查</strong>
            <span v-if="diagnostics.length === 0" class="ok-txt">正常</span>
            <span v-else class="err-txt">{{ diagnostics.length }} 项问题</span>
          </div>
          <div v-if="diagnostics.length > 0" class="scroll-list">
            <div
              v-for="(d, idx) in diagnostics"
              :key="idx"
              class="diag-item"
              :class="d.severity"
              @click="$emit('jump-line', d.line, d.column || 1)"
            >
              <span class="di-ln mono">L{{ d.line }}</span>
              <span class="di-sev">{{ d.severity === 'error' ? '错误' : '告警' }}</span>
              <span class="di-msg">{{ sanitizeDisplayText(d.message) }}</span>
            </div>
          </div>
          <div v-else class="empty-ok-box">
            脚本语法、节点引用、资源路径全部检查通过。
          </div>
        </div>
      </div>

      <!-- TAB 2: Pure Temporal Window Constraints -->
      <div v-else-if="activeTab === 'timing'" class="single-tab-col">
        <div class="stn-col">
          <div class="sub-hdr">
            <strong>时间窗口约束</strong>
            <span v-if="stnSolveTimeMs !== null" class="mono dim-txt">
              求解耗时 {{ stnSolveTimeMs.toFixed(2) }} ms
            </span>
          </div>
          <div class="scroll-list">
            <div v-if="timeWindowSteps.length > 0" class="stn-table-wrap">
              <table class="stn-tbl">
                <thead>
                  <tr>
                    <th>步骤</th>
                    <th>节点 / 阶段</th>
                    <th>前置基准</th>
                    <th>允许时间窗 [min, max]</th>
                  </tr>
                </thead>
                <tbody>
                  <tr
                    v-for="tw in timeWindowSteps"
                    :key="tw.id"
                    class="stn-row"
                    @click="$emit('select-step', tw.id)"
                  >
                    <td class="mono"><strong>[{{ tw.id }}]</strong></td>
                    <td>{{ tw.node_name || tw.stage }}</td>
                    <td class="mono">{{ tw.after_step_id ? `after ${tw.after_step_id}` : '阶段起点' }}</td>
                    <td class="mono">[{{ tw.at_least_ms }}ms, {{ tw.at_most_ms }}ms]</td>
                  </tr>
                </tbody>
              </table>
            </div>
            <div v-else class="empty-ok-box">
              当前用例未设置跨步骤时间窗口约束。
            </div>
          </div>
        </div>
      </div>

      <!-- TAB 2: Live Rolling SVG Telemetry Curves -->
      <div v-else-if="activeTab === 'curves'" class="curves-pane">
        <div class="curves-toolbar">
          <div class="series-chips">
            <button
              type="button"
              class="mini-chip reset"
              @click="applySmartDefaultSeries"
              title="自动勾选 1~3 条最具代表性的核心观测指标"
            >
              重置选线
            </button>
            <label
              v-for="(s, idx) in activeMetricSeries"
              :key="seriesKey(s)"
              class="series-chk"
              :class="{ on: Boolean(enabledMap[seriesKey(s)]) }"
              :style="{ borderColor: enabledMap[seriesKey(s)] ? colorAt(idx) : 'var(--border)' }"
            >
              <input
                type="checkbox"
                :checked="Boolean(enabledMap[seriesKey(s)])"
                @change="toggleSeries(seriesKey(s))"
              />
              <span class="sc-dot" :style="{ background: colorAt(idx) }"></span>
              <span>[{{ sanitizeDisplayText(s.node_name) }}] {{ shortPath(s.metric_path) }} ({{ s.sample_count }})</span>
            </label>
          </div>

          <div class="window-btns">
            <button type="button" class="win-btn" :class="{ active: windowSec === 30 }" @click="windowSec = 30">30s</button>
            <button type="button" class="win-btn" :class="{ active: windowSec === 60 }" @click="windowSec = 60">60s</button>
            <button type="button" class="win-btn" :class="{ active: windowSec === 0 }" @click="windowSec = 0">全程</button>
          </div>
        </div>

        <div v-if="plottedSeries.length > 0" class="svg-curve-box">
          <svg viewBox="0 0 1320 124" class="live-curve-svg">
            <line x1="48" y1="14" x2="1304" y2="14" stroke="#E2E8F0" stroke-dasharray="3,3" />
            <line x1="48" y1="60" x2="1304" y2="60" stroke="#E2E8F0" stroke-dasharray="3,3" />
            <line x1="48" y1="106" x2="1304" y2="106" stroke="#CBD5E1" />
            <text x="44" y="18" text-anchor="end" font-size="10" fill="#64748B">{{ yMaxLabel }}</text>
            <text x="44" y="108" text-anchor="end" font-size="10" fill="#64748B">{{ yMinLabel }}</text>
            <text x="50" y="120" font-size="10" fill="#64748B">+{{ (xMinMs / 1000).toFixed(1) }}s</text>
            <text x="1302" y="120" text-anchor="end" font-size="10" fill="#64748B">+{{ (xMaxMs / 1000).toFixed(1) }}s</text>

            <polyline
              v-for="ln in plottedSeries"
              :key="ln.key"
              fill="none"
              :stroke="ln.color"
              stroke-width="2"
              :points="ln.pointsAttr"
            />
          </svg>
        </div>
        <div v-else class="empty-ok-box">
          运行测试后将在此实时显示采样曲线。
        </div>
      </div>

      <!-- TAB 3: Streaming Step Execution Logs, Dynamic Replan & Assertion Stream -->
      <div v-else class="events-split">
        <div class="ev-col">
          <div class="sub-hdr">
            <strong>步骤记录 ({{ activeStepLogs.length }})</strong>
            <span v-if="activePlanRevisions.length > 0" class="rev-txt">
              动态重规划 {{ activePlanRevisions.length }} 次
            </span>
          </div>
          <div class="scroll-list">
            <div
              v-for="(rv, rIdx) in activePlanRevisions"
              :key="'rev-' + rIdx"
              class="replan-row"
            >
              <span class="rp-tag mono">Rev #{{ rv.plan_revision }}</span>
              <span>
                {{ rv.reason || '运行期动态重绑定' }}
                <template v-if="rv.old_node && rv.takeover_node">
                  ({{ rv.old_node }} → <strong>{{ rv.takeover_node }}</strong>)
                </template>
              </span>
            </div>

            <div
              v-for="(sl, sIdx) in reversedStepLogs"
              :key="'sl-' + sIdx"
              class="step-log-row"
              :class="sl.ok ? 'ok' : 'err'"
              @click="$emit('select-step', sl.step_id)"
            >
              <span class="sl-id mono">[{{ sl.step_id }}]</span>
              <span class="sl-node">{{ sl.node_name }}</span>
              <span class="sl-msg">{{ sanitizeDisplayText(sl.step_name || sl.message) }}</span>
              <span class="sl-dur mono">{{ sl.duration_ms }}ms</span>
            </div>
            <div v-if="activeStepLogs.length === 0" class="empty-ok-box">暂无步骤执行记录</div>
          </div>
        </div>

        <div class="ev-col">
          <div class="sub-hdr">
            <strong>断言结果 ({{ activeAssertions.length }})</strong>
          </div>
          <div class="scroll-list">
            <div
              v-for="(ar, aIdx) in reversedAssertions"
              :key="'ar-' + aIdx"
              class="assert-row"
              :class="ar.passed ? 'ok' : 'err'"
              @click="$emit('select-step', ar.assertion_id)"
            >
              <span class="ar-badge">{{ ar.passed ? '通过' : '失配' }}</span>
              <span class="sl-id mono">[{{ ar.assertion_id }}]</span>
              <span class="sl-msg">{{ sanitizeDisplayText(ar.name || ar.expression) }}</span>
              <span class="sl-dur mono">实测 {{ sanitizeDisplayText(ar.actual_value) }} ({{ ar.elapsed_ms }}ms)</span>
            </div>
            <div v-if="activeAssertions.length === 0" class="empty-ok-box">暂无断言记录</div>
          </div>
        </div>
      </div>
    </div>
  </section>
</template>

<script setup lang="ts">
import { ref, computed, watch } from 'vue'
import { useTestPlatformStore } from '@/stores/testPlatform'
import { sanitizeDisplayText } from '@/utils/displayFormatters'
import type { CompilerDiagnostic, MetricSeriesMeta } from '@/types/platform'

const PALETTE = ['#1D6FE2', '#15803D', '#D97706', '#7C3AED', '#DC2626', '#0891B2']

const props = defineProps<{
  collapsed: boolean
  heightPx: number
  diagnostics: CompilerDiagnostic[]
  stnFeasible: boolean | null
  stnSolveTimeMs: number | null
}>()

const emit = defineEmits<{
  'update:collapsed': [val: boolean]
  'jump-line': [line: number, col: number]
  'select-step': [stepId: string]
}>()

const store = useTestPlatformStore()
const activeTab = ref<'diagnostics' | 'timing' | 'curves' | 'events'>('diagnostics')
const windowSec = ref<number>(60)
const enabledMap = ref<Record<string, boolean>>({})

// Auto-switch to live curves or events when a test run starts!
watch(
  () => Boolean(store.activeRun.running),
  (running, wasRunning) => {
    if (running && !wasRunning) {
      activeTab.value = 'curves'
      if (props.collapsed) {
        emit('update:collapsed', false)
      }
    }
  }
)

function selectDrawerTab(tab: 'diagnostics' | 'timing' | 'curves' | 'events') {
  activeTab.value = tab
  if (props.collapsed) {
    emit('update:collapsed', false)
  }
}

const hasRunData = computed(() =>
  Boolean(store.activeRun.running || store.liveSamples.length > 0 || store.reportSamples.length > 0)
)

const activeSamples = computed(() =>
  store.activeRun.running || store.liveSamples.length > 0 ? store.liveSamples : store.reportSamples
)

const activeMetricSeries = computed<MetricSeriesMeta[]>(() =>
  store.activeRun.running || store.liveMetricSeries.length > 0
    ? store.liveMetricSeries
    : store.reportMetricSeries
)

const activeStepLogs = computed(() =>
  store.activeRun.running || store.liveStepLogs.length > 0 ? store.liveStepLogs : store.reportStepLogs
)

const activeAssertions = computed(() =>
  store.activeRun.running || store.liveAssertions.length > 0 ? store.liveAssertions : store.reportAssertions
)

const activePlanRevisions = computed(() => store.livePlanRevisions || [])

const reversedStepLogs = computed(() => [...activeStepLogs.value].reverse())
const reversedAssertions = computed(() => [...activeAssertions.value].reverse())

const timeWindowSteps = computed(() => {
  const out: Array<{
    id: string
    node_name?: string
    stage: string
    at_least_ms: number
    at_most_ms: number
    after_step_id?: string
  }> = []
  for (const n of store.flowGraph.nodes || []) {
    const tw = n.spec?.time_window
    if (tw) {
      out.push({
        id: n.id,
        node_name: n.node_name,
        stage: n.stage,
        at_least_ms: Number(tw.at_least_ms || 0),
        at_most_ms: Number(tw.at_most_ms || 0),
        after_step_id: tw.after_step_id
      })
    }
  }
  return out
})

function seriesKey(s: MetricSeriesMeta): string {
  return `${s.node_name}::${s.metric_path}`
}

function colorAt(idx: number): string {
  return PALETTE[idx % PALETTE.length]
}

function shortPath(p: string): string {
  const segs = (p || '').split('/').filter(Boolean)
  return segs.length > 0 ? segs[segs.length - 1] : p
}

function applySmartDefaultSeries() {
  const next: Record<string, boolean> = {}
  const list = activeMetricSeries.value
  const prioritized = [...list].sort((a, b) => {
    const aScore = a.node_name === '中心评估指标' ? 2 : (/CPU|内存|故障/.test(a.metric_path) ? 0 : 1)
    const bScore = b.node_name === '中心评估指标' ? 2 : (/CPU|内存|故障/.test(b.metric_path) ? 0 : 1)
    return bScore - aScore
  })
  for (const s of prioritized.slice(0, 3)) {
    next[seriesKey(s)] = true
  }
  enabledMap.value = next
}

watch(
  () => store.activeRun.run_id,
  () => {
    enabledMap.value = {}
    if (activeMetricSeries.value.length > 0) {
      applySmartDefaultSeries()
    }
  }
)

watch(
  activeMetricSeries,
  (list) => {
    if (list.length > 0 && !list.some((s) => Boolean(enabledMap.value[seriesKey(s)]))) {
      applySmartDefaultSeries()
    }
  },
  { immediate: true, deep: true }
)

function toggleSeries(k: string) {
  enabledMap.value = {
    ...enabledMap.value,
    [k]: !enabledMap.value[k]
  }
}

const numericWindowPoints = computed(() => {
  const pts = activeSamples.value.filter((p) => p.numeric_value !== null && Number.isFinite(p.numeric_value))
  if (pts.length === 0) return []
  const maxT = Math.max(...pts.map((p) => p.elapsed_run_ms))
  const minT = windowSec.value > 0 ? Math.max(0, maxT - windowSec.value * 1000) : 0
  return pts.filter((p) => p.elapsed_run_ms >= minT)
})

const xMinMs = computed(() => {
  const pts = numericWindowPoints.value
  return pts.length > 0 ? Math.min(...pts.map((p) => p.elapsed_run_ms)) : 0
})

const xMaxMs = computed(() => {
  const pts = numericWindowPoints.value
  return pts.length > 0 ? Math.max(xMinMs.value + 1000, ...pts.map((p) => p.elapsed_run_ms)) : 10000
})

const activeYBounds = computed(() => {
  const activeKeys = new Set(Object.entries(enabledMap.value).filter(([, v]) => v).map(([k]) => k))
  const vals = numericWindowPoints.value
    .filter((p) => activeKeys.has(`${p.node_name}::${p.metric_path}`))
    .map((p) => Number(p.numeric_value))
  if (vals.length === 0) return { min: 0, max: 100 }
  let min = Math.min(...vals)
  let max = Math.max(...vals)
  if (Math.abs(max - min) < 1e-6) {
    min -= 1
    max += 1
  }
  return { min, max }
})

const yMinLabel = computed(() => activeYBounds.value.min.toFixed(1))
const yMaxLabel = computed(() => activeYBounds.value.max.toFixed(1))

const plottedSeries = computed(() => {
  const spanX = Math.max(1, xMaxMs.value - xMinMs.value)
  const { min: minY, max: maxY } = activeYBounds.value
  const spanY = Math.max(1e-6, maxY - minY)

  const out: Array<{ key: string; color: string; pointsAttr: string }> = []
  activeMetricSeries.value.forEach((s, idx) => {
    const k = seriesKey(s)
    if (!enabledMap.value[k]) return
    const pts = numericWindowPoints.value.filter(
      (p) => p.node_name === s.node_name && p.metric_path === s.metric_path
    )
    if (pts.length === 0) return
    const coords = pts
      .map((p) => {
        const x = 48 + ((p.elapsed_run_ms - xMinMs.value) / spanX) * 1254
        const y = 106 - ((Number(p.numeric_value) - minY) / spanY) * 92
        return `${x.toFixed(1)},${y.toFixed(1)}`
      })
      .join(' ')
    out.push({ key: k, color: colorAt(idx), pointsAttr: coords })
  })
  return out
})
</script>

<style scoped>
.wb-bottom-drawer {
  background: #FFFFFF;
  border-top: 1px solid var(--border);
  display: flex;
  flex-direction: column;
  flex-shrink: 0;
  overflow: hidden;
}

.wbd-header {
  height: 32px;
  min-height: 32px;
  padding: 0 10px;
  background: #F8FAFC;
  border-bottom: 1px solid var(--border);
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 8px;
}

.wbd-tabs {
  display: flex;
  align-items: center;
  gap: 4px;
}

.wbd-tab {
  display: inline-flex;
  align-items: center;
  gap: 5px;
  height: 24px;
  padding: 0 9px;
  border-radius: 5px;
  border: 1px solid transparent;
  background: transparent;
  color: var(--text-secondary);
  font-size: 11.5px;
  font-weight: 600;
  cursor: pointer;
}

.wbd-tab:hover {
  background: #EFF4FA;
  color: var(--text-bright);
}

.wbd-tab.active {
  background: #FFFFFF;
  border-color: var(--border-light);
  color: #1D4ED8;
  box-shadow: 0 1px 2px rgba(15, 23, 42, 0.04);
}

.wbd-badge {
  font-size: 10.5px;
  padding: 0 5px;
  border-radius: 8px;
  background: #E2E8F0;
  color: #475569;
}

.wbd-badge.is-ok {
  background: #DCFCE7;
  color: #15803D;
}

.wbd-badge.is-err {
  background: #FEE2E2;
  color: #B91C1C;
}

.wbd-badge.is-live {
  background: #DBEAFE;
  color: #1D4ED8;
}

.wbd-rev-pill {
  font-size: 10px;
  font-weight: 700;
  padding: 0 5px;
  border-radius: 4px;
  background: #EDE9FE;
  color: #6D28D9;
}

.wbd-actions {
  display: flex;
  align-items: center;
  gap: 8px;
}

.live-run-card {
  display: inline-flex;
  align-items: center;
  gap: 5px;
  font-size: 11px;
  padding: 2px 8px;
  border-radius: 10px;
  background: #F1F5F9;
  color: var(--text-secondary);
}

.live-run-card.running {
  background: #EFF6FF;
  color: #1D4ED8;
}

.live-dot {
  width: 6px;
  height: 6px;
  border-radius: 50%;
  background: #94A3B8;
}

.live-dot.pulse {
  background: #1D6FE2;
}

.wbd-collapse-btn {
  border: 1px solid var(--border-light);
  background: #FFFFFF;
  color: var(--text-secondary);
  font-size: 11px;
  padding: 2px 8px;
  border-radius: 4px;
  cursor: pointer;
}

.wbd-body {
  flex: 1;
  min-height: 0;
  overflow: hidden;
  display: flex;
}

.diag-stn-split,
.events-split {
  flex: 1;
  display: grid;
  grid-template-columns: 1fr 1fr;
  min-height: 0;
}

.diag-col,
.stn-col,
.ev-col {
  display: flex;
  flex-direction: column;
  min-height: 0;
  border-right: 1px solid var(--border);
}

.stn-col,
.ev-col:last-child {
  border-right: none;
}

.sub-hdr {
  padding: 5px 10px;
  font-size: 11.5px;
  background: #F8FAFC;
  border-bottom: 1px solid var(--border);
  display: flex;
  justify-content: space-between;
  align-items: center;
}

.ok-txt { color: #15803D; font-weight: 600; }
.err-txt { color: #B91C1C; font-weight: 600; }
.dim-txt { color: var(--text-dim); font-size: 11px; }
.rev-txt { color: #6D28D9; font-weight: 700; }

.scroll-list {
  flex: 1;
  overflow-y: auto;
  padding: 6px 8px;
  display: flex;
  flex-direction: column;
  gap: 4px;
}

.diag-item,
.step-log-row,
.assert-row {
  display: flex;
  align-items: center;
  gap: 7px;
  padding: 4px 7px;
  border-radius: 4px;
  font-size: 11.5px;
  cursor: pointer;
  border: 1px solid var(--border);
  background: #FFFFFF;
}

.diag-item.error,
.step-log-row.err,
.assert-row.err {
  background: #FEF2F2;
  border-color: #FECACA;
}

.diag-item.warning {
  background: #FFFBEB;
  border-color: #FDE68A;
}

.di-ln, .sl-id {
  font-weight: 700;
  color: #1D4ED8;
  flex-shrink: 0;
}

.di-sev, .ar-badge {
  font-size: 10.5px;
  font-weight: 700;
  padding: 0 5px;
  border-radius: 3px;
  flex-shrink: 0;
}

.assert-row.ok .ar-badge { background: #DCFCE7; color: #15803D; }
.assert-row.err .ar-badge { background: #FEE2E2; color: #B91C1C; }

.di-msg, .sl-msg {
  flex: 1;
  min-width: 0;
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: nowrap;
}

.sl-node {
  font-weight: 600;
  color: var(--text-secondary);
  flex-shrink: 0;
}

.sl-dur {
  color: var(--text-dim);
  font-size: 11px;
  flex-shrink: 0;
}

.replan-row {
  display: flex;
  align-items: center;
  gap: 7px;
  padding: 4px 8px;
  border-radius: 4px;
  background: #F5F3FF;
  border: 1px solid #DDD6FE;
  color: #5B21B6;
  font-size: 11.5px;
}

.rp-tag {
  font-weight: 700;
  background: #EDE9FE;
  padding: 1px 5px;
  border-radius: 3px;
}

.stn-tbl {
  width: 100%;
  border-collapse: collapse;
  font-size: 11.5px;
}

.stn-tbl th {
  text-align: left;
  padding: 4px 6px;
  color: var(--text-secondary);
  border-bottom: 1px solid var(--border);
}

.stn-tbl td {
  padding: 4px 6px;
  border-bottom: 1px solid #F1F5F9;
}

.stn-row {
  cursor: pointer;
}

.stn-row:hover {
  background: #EFF6FF;
}

.empty-ok-box {
  padding: 14px 12px;
  color: var(--text-dim);
  font-size: 12px;
  line-height: 1.5;
}

.curves-pane {
  flex: 1;
  display: flex;
  flex-direction: column;
  min-height: 0;
}

.curves-toolbar {
  padding: 4px 10px;
  border-bottom: 1px solid var(--border);
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 8px;
  background: #F8FAFC;
}

.series-chips {
  display: flex;
  align-items: center;
  gap: 5px;
  overflow-x: auto;
  flex: 1;
}

.mini-chip.reset {
  padding: 2px 7px;
  font-size: 11px;
  font-weight: 600;
  border-radius: 4px;
  border: 1px solid #93C5FD;
  background: #EFF6FF;
  color: #1D4ED8;
  cursor: pointer;
  flex-shrink: 0;
}

.series-chk {
  display: inline-flex;
  align-items: center;
  gap: 4px;
  padding: 2px 7px;
  border-radius: 10px;
  border: 1px solid var(--border);
  background: #FFFFFF;
  font-size: 11px;
  white-space: nowrap;
  cursor: pointer;
}

.series-chk input {
  display: none;
}

.series-chk.on {
  background: #F8FAFC;
  font-weight: 600;
}

.sc-dot {
  width: 7px;
  height: 7px;
  border-radius: 50%;
}

.window-btns {
  display: flex;
  gap: 3px;
  flex-shrink: 0;
}

.win-btn {
  padding: 2px 7px;
  font-size: 11px;
  border-radius: 4px;
  border: 1px solid var(--border);
  background: #FFFFFF;
  cursor: pointer;
}

.win-btn.active {
  background: #1D6FE2;
  border-color: #1D6FE2;
  color: #FFFFFF;
}

.svg-curve-box {
  flex: 1;
  min-height: 0;
  padding: 4px 8px;
}

.live-curve-svg {
  width: 100%;
  height: 100%;
  display: block;
}
</style>

<style scoped>
.wbd-badge:empty {
  display: none;
}
.wbd-badge {
  background: #F1F5F9 !important;
  color: #475569 !important;
  font-weight: 500 !important;
}
.wbd-badge.is-err {
  background: #FEE2E2 !important;
  color: #B91C1C !important;
}
.wbd-collapse-btn {
  border: none !important;
  background: transparent !important;
  color: #64748B !important;
}
.wbd-collapse-btn:hover {
  background: #EEF2F6 !important;
  color: #0F172A !important;
}
</style>

<style scoped>
.single-tab-col {
  flex: 1;
  display: flex;
  flex-direction: column;
  min-height: 0;
}
.wbd-tab.active {
  color: #1D4ED8 !important;
  border-color: #BFDBFE !important;
  background: #EFF6FF !important;
}
.wbd-ok-dot {
  width: 6px;
  height: 6px;
  border-radius: 50%;
  background: #10B981;
}
</style>
