<template>
  <div
    class="debug-strip"
    :class="{ 'is-running': Boolean(store.activeRun.running), 'is-paused': isPaused }"
    v-if="Boolean(store.activeRun?.running) && store.activeTab !== 'monitor'"
  >
    <div class="stage-pipeline">
      <span class="run-title">{{ sanitizeDisplayText(store.activeRun.case_name || '当前测试运行') }}</span>
      <div
        v-for="stg in stages"
        :key="stg"
        class="stage-pill"
        :class="stageStatus(stg)"
      >
        <span class="stg-dot"></span>
        <span>{{ stg }}</span>
      </div>
    </div>

    <div class="step-indicator">
      <template v-if="isPaused">
        <span class="paused-badge">断点已暂停</span>
        <span class="step-text">
          等待放行: [{{ debugState?.step_id }}] {{ sanitizeDisplayText(debugState?.step_name || '') }}
        </span>
      </template>
      <template v-else-if="store.activeRun.running">
        <span class="running-badge">正在执行</span>
        <span class="step-text">
          阶段: {{ store.activeRun.current_stage || '准备中' }}
          <template v-if="store.activeRun.current_step_id">
            · 步骤 {{ store.activeRun.current_step_id }}
          </template>
        </span>
      </template>
      <template v-else>
        <span class="verdict-badge" :class="'tone-' + verdictInfo.codeTone">
          {{ verdictInfo.codeLabel }}
        </span>
        <span class="step-text">{{ sanitizeDisplayText(store.activeRun.summary || '') }}</span>
      </template>
    </div>

    <div class="debug-actions" v-if="store.activeRun.running">
      <button
        class="dbg-btn monitor-jump"
        @click="openCollaborativeMonitor"
        title="进入跨节点协同执行监控工作台"
      >
        进入协同监控 →
      </button>
      <button
        class="dbg-btn"
        v-if="!isPaused"
        @click="store.controlDebug('pause')"
        title="在下一个测试步骤执行前暂停"
      >
        暂停下一步
      </button>
      <button
        class="dbg-btn primary"
        v-if="isPaused"
        @click="store.controlDebug('step_next')"
        title="单步放行当前步骤并在下一步继续暂停"
      >
        单步放行
      </button>
      <button
        class="dbg-btn accent"
        v-if="isPaused || debugState?.step_mode"
        @click="store.controlDebug('resume')"
        title="退出单步模式并连续执行剩余步骤"
      >
        继续连续执行
      </button>
      <button
        class="dbg-btn danger"
        @click="handleCancelAndClean"
        title="取消当前测试并立即执行故障恢复与环境清理阶段"
      >
        取消并清理
      </button>
    </div>
    <div class="debug-actions" v-else-if="store.activeRun.run_id">
      <button class="dbg-btn report-jump" @click="viewReport">查看完整评定报告 →</button>
    </div>
  </div>
</template>

<script setup lang="ts">
import { computed } from 'vue'
import { useTestPlatformStore } from '@/stores/testPlatform'
import { resolveVerdictDisplay } from '@/utils/reportExporter'
import { sanitizeDisplayText } from '@/utils/displayFormatters'
import { requestConfirm, pushToast } from '@/utils/uxFeedback'

const store = useTestPlatformStore()
const stages = computed<string[]>(() => {
  if (Array.isArray(store.activeRun?.phase_order) && store.activeRun.phase_order.length > 0) {
    return store.activeRun.phase_order
  }
  const stKeys = Object.keys(store.activeRun?.stage_statuses || {})
  if (stKeys.length > 0) return stKeys
  return store.flowPhaseOrder
})

const hasRunContext = computed(() => Boolean(store.activeRun?.run_id))
const debugState = computed(() => store.activeRun?.debug)
const isPaused = computed(() => Boolean(store.activeRun?.running && debugState.value?.is_paused))
const verdictInfo = computed(() => resolveVerdictDisplay(store.activeRun))

function stageStatus(stg: string): string {
  return store.activeRun.stage_statuses?.[stg] || 'pending'
}

function openCollaborativeMonitor() {
  store.switchToLiveMonitor()
  store.activeTab = 'monitor'
}

async function handleCancelAndClean() {
  const confirmed = await requestConfirm({
    title: '确认取消当前测试运行？',
    message: '中心控制端将立即中止后续测试步骤并切入环境清理阶段，自动清除所有已注入故障。',
    tone: 'danger',
    confirmText: '确认取消并清理'
  })
  if (!confirmed) return
  await store.cancelCurrentRun()
  pushToast({
    title: '已发送取消并清理指令',
    detail: '中心控制端正在执行故障恢复与环境清理阶段',
    tone: 'warn'
  })
}

function viewReport() {
  const runId = store.activeRun.run_id
  if (runId) {
    store.selectReportRun(runId)
    store.activeTab = 'reports'
  }
}
</script>

<style scoped>
.debug-strip {
  min-height: 40px;
  background: #F8FAFC;
  border-bottom: 1px solid var(--border);
  display: flex;
  align-items: center;
  justify-content: space-between;
  flex-wrap: wrap;
  padding: 5px 14px;
  gap: 8px 12px;
  flex-shrink: 0;
  font-size: 12px;
}

.debug-strip.is-running {
  background: #EFF6FF;
  border-bottom-color: #BFDBFE;
}

.debug-strip.is-paused {
  background: #FFFBEB;
  border-bottom-color: #FDE68A;
}

.stage-pipeline {
  display: flex;
  align-items: center;
  gap: 7px;
  flex-shrink: 0;
}

.run-title {
  font-weight: 700;
  color: var(--text-bright);
  margin-right: 4px;
  max-width: 240px;
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: nowrap;
}

.stage-pill {
  display: inline-flex;
  align-items: center;
  gap: 5px;
  padding: 2px 9px;
  border-radius: 999px;
  border: 1px solid #CBD5E1;
  color: var(--text-dim);
  background: #FFFFFF;
  font-weight: 500;
}

.stage-pill .stg-dot {
  width: 6px;
  height: 6px;
  border-radius: 50%;
  background: currentColor;
}

.stage-pill.running {
  color: #1D4ED8;
  border-color: #93C5FD;
  background: #DBEAFE;
  font-weight: 600;
}

.stage-pill.passed {
  color: #15803D;
  border-color: #86EFAC;
  background: #DCFCE7;
  font-weight: 600;
}

.stage-pill.failed {
  color: #B91C1C;
  border-color: #FCA5A5;
  background: #FEE2E2;
  font-weight: 600;
}

.step-indicator {
  display: flex;
  align-items: center;
  gap: 8px;
  flex: 1;
  min-width: 0;
}

.step-text {
  color: var(--text-primary);
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: nowrap;
}

.paused-badge {
  background: #FEF3C7;
  color: #B45309;
  border: 1px solid #F59E0B;
  padding: 2px 8px;
  border-radius: 4px;
  font-weight: 700;
  flex-shrink: 0;
}

.running-badge {
  background: #DBEAFE;
  color: #1D4ED8;
  border: 1px solid #60A5FA;
  padding: 2px 8px;
  border-radius: 4px;
  font-weight: 700;
  flex-shrink: 0;
}

.verdict-badge {
  padding: 2px 8px;
  border-radius: 4px;
  font-weight: 700;
  flex-shrink: 0;
  border: 1px solid transparent;
}

.verdict-badge.tone-pass {
  background: #DCFCE7;
  color: #15803D;
  border-color: #86EFAC;
}

.verdict-badge.tone-fail {
  background: #FEE2E2;
  color: #B91C1C;
  border-color: #FCA5A5;
}

.verdict-badge.tone-late {
  background: #FFEDD5;
  color: #C2410C;
  border-color: #FDBA74;
}

.verdict-badge.tone-warn {
  background: #FEF3C7;
  color: #B45309;
  border-color: #FCD34D;
}

.verdict-badge.tone-running {
  background: #DBEAFE;
  color: #1D4ED8;
  border-color: #93C5FD;
}

.debug-actions {
  display: flex;
  align-items: center;
  gap: 6px;
  flex-shrink: 0;
}

.dbg-btn {
  padding: 4px 10px;
  border-radius: var(--radius-sm);
  border: 1px solid #CBD5E1;
  background: #FFFFFF;
  color: var(--text-primary);
  font-size: 12px;
  font-weight: 600;
  cursor: pointer;
  transition: all 0.15s ease;
  white-space: nowrap;
}

.dbg-btn:hover {
  border-color: var(--accent);
  color: var(--accent);
  background: #F8FAFC;
}

.dbg-btn.monitor-jump {
  background: #FFFFFF;
  color: #1D6FE2;
  border-color: #93C5FD;
}

.dbg-btn.monitor-jump:hover {
  background: #DBEAFE;
  border-color: #1D6FE2;
}

.dbg-btn.primary {
  background: #D97706;
  color: #FFFFFF;
  border-color: #D97706;
}

.dbg-btn.primary:hover {
  background: #B45309;
  border-color: #B45309;
  color: #FFFFFF;
}

.dbg-btn.accent {
  background: #1D6FE2;
  color: #FFFFFF;
  border-color: #1D6FE2;
}

.dbg-btn.accent:hover {
  background: #1D4ED8;
  border-color: #1D4ED8;
  color: #FFFFFF;
}

.dbg-btn.danger {
  background: #FEF2F2;
  color: #DC2626;
  border-color: #FCA5A5;
}

.dbg-btn.danger:hover {
  background: #FEE2E2;
  border-color: #EF4444;
  color: #B91C1C;
}

.dbg-btn.report-jump {
  background: #1D6FE2;
  color: #FFFFFF;
  border-color: #1D6FE2;
}

.dbg-btn.report-jump:hover {
  background: #1D4ED8;
  border-color: #1D4ED8;
  color: #FFFFFF;
}
</style>
