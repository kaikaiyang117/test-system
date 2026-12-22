<template>
  <div class="reports-view">
    <!-- Left Historical Run List -->
    <aside class="runs-sidebar">
      <div class="side-hdr">
        <strong>历史测试记录 (SQLite)</strong>
        <button class="mini-refresh" @click="store.loadRunHistory()">刷新</button>
      </div>
      <div class="runs-list">
        <div
          v-for="r in store.runHistory"
          :key="r.run_id"
          class="run-card"
          :class="{ active: store.selectedReportRunId === r.run_id }"
          @click="store.selectReportRun(r.run_id)"
        >
          <div class="rc-top">
            <span class="rc-name">{{ r.case_name }}</span>
            <span class="rc-verdict" :class="r.verdict">{{ verdictText(r.verdict) }}</span>
          </div>
          <div class="rc-meta">
            <span>{{ formatDateTime(r.start_epoch_ms) }}</span>
            <span>耗时 {{ (r.duration_ms / 1000).toFixed(2) }}s</span>
          </div>
          <div class="rc-stats">
            步骤 {{ r.passed_steps }}/{{ r.total_steps }} · 断言 {{ r.passed_assertions }}/{{ r.total_assertions }}
          </div>
        </div>
        <div v-if="store.runHistory.length === 0" class="empty-tip">暂无历史测试记录</div>
      </div>
    </aside>

    <!-- Main Report & Multi-Node Curve Pane -->
    <main class="report-main" v-if="store.reportRunSummary">
      <section class="summary-bar">
        <div>
          <h2 class="rep-title">{{ store.reportRunSummary.case_name }}</h2>
          <p class="rep-sub">
            运行编号: <span class="mono">{{ store.reportRunSummary.run_id }}</span> ·
            {{ store.reportRunSummary.summary }}
          </p>
        </div>
        <span class="big-verdict" :class="store.reportRunSummary.verdict">
          {{ verdictText(store.reportRunSummary.verdict) }}
        </span>
      </section>

      <!-- Multi-Node Sampling Curve Chart -->
      <section class="curve-card">
        <div class="sec-hdr">
          <strong>多节点周期采样数据曲线回放</strong>
          <div class="series-toggles">
            <label
              v-for="(s, idx) in store.reportMetricSeries"
              :key="seriesKey(s)"
              class="series-chk"
              :style="{ borderColor: seriesColor(idx) }"
            >
              <input type="checkbox" v-model="enabledSeries[seriesKey(s)]" />
              <span :style="{ color: seriesColor(idx) }">
                [{{ s.node_name }}] {{ shortMetricName(s.metric_path) }} ({{ s.sample_count }})
              </span>
            </label>
          </div>
        </div>

        <div class="chart-box" v-if="plottedLines.length > 0">
          <svg viewBox="0 0 860 220" class="curve-svg">
            <!-- Grid lines -->
            <line v-for="g in 4" :key="'gy-' + g" x1="56" :y1="20 + (g - 1) * 52" x2="840" :y2="20 + (g - 1) * 52" stroke="#033B5E" stroke-dasharray="3,3" />
            <text x="50" y="24" text-anchor="end" font-size="10" fill="#7AB8E0">{{ yMaxLabel }}</text>
            <text x="50" y="102" text-anchor="end" font-size="10" fill="#7AB8E0">{{ yMidLabel }}</text>
            <text x="50" y="180" text-anchor="end" font-size="10" fill="#7AB8E0">{{ yMinLabel }}</text>

            <text x="56" y="205" font-size="10" fill="#7AB8E0">0.0s</text>
            <text x="448" y="205" text-anchor="middle" font-size="10" fill="#7AB8E0">{{ (maxElapsedMs / 2000).toFixed(1) }}s</text>
            <text x="840" y="205" text-anchor="end" font-size="10" fill="#7AB8E0">{{ (maxElapsedMs / 1000).toFixed(1) }}s</text>

            <!-- Polylines -->
            <g v-for="ln in plottedLines" :key="ln.key">
              <polyline
                :points="ln.pointsAttr"
                fill="none"
                :stroke="ln.color"
                stroke-width="2"
              />
              <circle
                v-for="(pt, pi) in ln.dots"
                :key="pi"
                :cx="pt.cx"
                :cy="pt.cy"
                r="2.8"
                :fill="ln.color"
              >
                <title>{{ ln.label }} @ {{ (pt.t / 1000).toFixed(2) }}s = {{ pt.v }}</title>
              </circle>
            </g>
          </svg>
        </div>
        <div class="empty-chart" v-else>
          该次测试未采集数值型曲线或未勾选曲线指标
        </div>
      </section>

      <!-- Assertion Results Table -->
      <section class="detail-table-card">
        <div class="sec-hdr">
          <strong>断言检查与测试结果判定明细 ({{ store.reportAssertions.length }})</strong>
        </div>
        <div class="tbl-scroll">
          <table class="rep-table">
            <thead>
              <tr>
                <th>阶段</th>
                <th>判定模式</th>
                <th>断言表达式</th>
                <th>实测值</th>
                <th>期望值</th>
                <th>耗时 (ms)</th>
                <th>结果与判定说明</th>
              </tr>
            </thead>
            <tbody>
              <tr v-for="(a, i) in store.reportAssertions" :key="i">
                <td>{{ a.stage }}</td>
                <td><span class="mode-tag">{{ modeText(a.mode) }}</span></td>
                <td class="mono">{{ a.expression }}</td>
                <td class="mono">{{ a.actual_value }}</td>
                <td class="mono">{{ a.expected_value }}</td>
                <td class="mono">{{ a.elapsed_ms.toFixed(1) }}</td>
                <td :class="a.passed ? 'ok-txt' : 'err-txt'">
                  {{ a.passed ? '✓ ' : '✗ ' }}{{ a.detail }}
                </td>
              </tr>
            </tbody>
          </table>
        </div>
      </section>

      <!-- Step Execution Duration Logs Table -->
      <section class="detail-table-card">
        <div class="sec-hdr">
          <strong>多节点步骤执行与命令耗时记录 ({{ store.reportStepLogs.length }})</strong>
        </div>
        <div class="tbl-scroll">
          <table class="rep-table">
            <thead>
              <tr>
                <th>阶段</th>
                <th>步骤编号</th>
                <th>受控节点</th>
                <th>目标资源路径 / 操作</th>
                <th>执行耗时 (ms)</th>
                <th>执行结果说明</th>
              </tr>
            </thead>
            <tbody>
              <tr v-for="(s, i) in store.reportStepLogs" :key="i">
                <td>{{ s.stage }}</td>
                <td class="mono">{{ s.step_id }}</td>
                <td>{{ s.node_name }}</td>
                <td class="mono">{{ s.target_path || s.step_name }}</td>
                <td class="mono">{{ s.duration_ms.toFixed(2) }}</td>
                <td :class="s.ok ? 'ok-txt' : 'err-txt'">
                  {{ s.ok ? '✓ ' : '✗ ' }}{{ s.message }}
                </td>
              </tr>
            </tbody>
          </table>
        </div>
      </section>
    </main>

    <div class="empty-main" v-else>
      请从左侧选择一条测试运行记录以查看报告与多节点采样曲线
    </div>
  </div>
</template>

<script setup lang="ts">
import { ref, computed, watch } from 'vue'
import { useTestPlatformStore } from '@/stores/testPlatform'
import type { MetricSeriesMeta } from '@/types/platform'

const store = useTestPlatformStore()
const palette = ['#4DCAD2', '#00CC66', '#FFA500', '#FF6B8B', '#9B8BFF', '#58D68D', '#F4D03F']
const enabledSeries = ref<Record<string, boolean>>({})

function seriesKey(s: MetricSeriesMeta): string {
  return `${s.node_name}::${s.metric_path}`
}

function seriesColor(idx: number): string {
  return palette[idx % palette.length]
}

function shortMetricName(path: string): string {
  const parts = path.split('/')
  return parts.slice(-2).join('/')
}

watch(
  () => store.reportMetricSeries,
  (list) => {
    const next: Record<string, boolean> = {}
    list.forEach((s) => {
      next[seriesKey(s)] = true
    })
    enabledSeries.value = next
  },
  { immediate: true }
)

const numericSamples = computed(() =>
  store.reportSamples.filter(s => s.numeric_value !== null && s.numeric_value !== undefined)
)

const maxElapsedMs = computed(() => {
  let m = 1000
  for (const s of numericSamples.value) {
    if (s.elapsed_run_ms > m) m = s.elapsed_run_ms
  }
  return m
})

const yBounds = computed(() => {
  let minV = Infinity
  let maxV = -Infinity
  for (const s of numericSamples.value) {
    const k = `${s.node_name}::${s.metric_path}`
    if (!enabledSeries.value[k]) continue
    const v = Number(s.numeric_value)
    if (v < minV) minV = v
    if (v > maxV) maxV = v
  }
  if (!isFinite(minV) || !isFinite(maxV)) return { min: 0, max: 100 }
  if (Math.abs(maxV - minV) < 1e-6) return { min: minV - 1, max: maxV + 1 }
  return { min: minV, max: maxV }
})

const yMaxLabel = computed(() => yBounds.value.max.toFixed(1))
const yMidLabel = computed(() => ((yBounds.value.max + yBounds.value.min) / 2).toFixed(1))
const yMinLabel = computed(() => yBounds.value.min.toFixed(1))

const plottedLines = computed(() => {
  const { min, max } = yBounds.value
  const spanY = max - min || 1
  const spanX = maxElapsedMs.value || 1000

  return store.reportMetricSeries
    .map((meta, idx) => {
      const k = seriesKey(meta)
      if (!enabledSeries.value[k]) return null
      const pts = numericSamples.value.filter(
        p => p.node_name === meta.node_name && p.metric_path === meta.metric_path
      )
      if (pts.length === 0) return null

      const dots = pts.map(p => {
        const v = Number(p.numeric_value)
        const cx = 56 + (p.elapsed_run_ms / spanX) * 784
        const cy = 176 - ((v - min) / spanY) * 156
        return { cx: Math.round(cx * 10) / 10, cy: Math.round(cy * 10) / 10, t: p.elapsed_run_ms, v }
      })
      return {
        key: k,
        label: `[${meta.node_name}] ${shortMetricName(meta.metric_path)}`,
        color: seriesColor(idx),
        pointsAttr: dots.map(d => `${d.cx},${d.cy}`).join(' '),
        dots
      }
    })
    .filter(Boolean) as {
      key: string
      label: string
      color: string
      pointsAttr: string
      dots: { cx: number; cy: number; t: number; v: number }[]
    }[]
})

function verdictText(v: string): string {
  if (v === 'PASS') return '通过'
  if (v === 'FAIL') return '未通过'
  if (v === 'ENV_ERROR') return '环境异常'
  if (v === 'CANCELLED') return '已取消'
  return v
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
</script>

<style scoped>
.reports-view {
  flex: 1;
  display: flex;
  min-height: 0;
  overflow: hidden;
}

.runs-sidebar {
  width: 270px;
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

.mini-refresh {
  padding: 2px 8px;
  font-size: 11px;
  background: var(--bg-primary);
  border: 1px solid var(--border-light);
  color: var(--text-primary);
  border-radius: 3px;
  cursor: pointer;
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
  margin-bottom: 4px;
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
  font-size: 11px;
  padding: 1px 6px;
  border-radius: 3px;
  font-weight: 700;
  flex-shrink: 0;
}
.rc-verdict.PASS, .big-verdict.PASS { background: rgba(0, 204, 102, 0.2); color: var(--color-online); }
.rc-verdict.FAIL, .big-verdict.FAIL { background: rgba(204, 51, 51, 0.25); color: #FF7070; }
.rc-verdict.ENV_ERROR, .rc-verdict.CANCELLED, .big-verdict.ENV_ERROR, .big-verdict.CANCELLED {
  background: rgba(255, 165, 0, 0.2); color: #FFA500;
}

.rc-meta, .rc-stats {
  font-size: 11px;
  color: var(--text-dim);
  display: flex;
  justify-content: space-between;
}

.report-main {
  flex: 1;
  overflow-y: auto;
  padding: 12px;
  display: flex;
  flex-direction: column;
  gap: 12px;
}

.summary-bar {
  background: var(--bg-panel);
  border: 1px solid var(--border-light);
  border-radius: var(--radius);
  padding: 12px 16px;
  display: flex;
  justify-content: space-between;
  align-items: center;
}

.rep-title { font-size: 16px; color: var(--text-bright); margin-bottom: 4px; }
.rep-sub { font-size: 12px; color: var(--text-secondary); }
.big-verdict { font-size: 14px; padding: 5px 14px; border-radius: var(--radius); font-weight: 700; }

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
  padding: 2px 7px;
  border: 1px solid var(--border-light);
  border-radius: 12px;
  background: var(--bg-primary);
  cursor: pointer;
}

.chart-box { padding: 8px 12px; }
.curve-svg { width: 100%; height: 210px; display: block; }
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
