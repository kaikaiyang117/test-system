<template>
  <div class="debug-strip" v-if="hasRunContext">
    <div class="stage-pipeline">
      <span class="run-title">{{ store.activeRun.case_name || '当前测试运行' }}</span>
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
          等待放行: [{{ debugState?.step_id }}] {{ debugState?.step_name }}
        </span>
      </template>
      <template v-else-if="store.activeRun.running">
        <span class="running-badge">正在执行</span>
        <span class="step-text">
          阶段: {{ store.activeRun.current_stage }}
          <template v-if="store.activeRun.current_step_id">
            · 步骤 {{ store.activeRun.current_step_id }}
          </template>
        </span>
      </template>
      <template v-else>
        <span class="verdict-badge" :class="'tone-' + verdictInfo.codeTone">
          {{ verdictInfo.codeLabel }}
        </span>
        <span class="step-text">{{ store.activeRun.summary }}</span>
      </template>
    </div>

    <div class="debug-actions" v-if="store.activeRun.running">
      <button
        class="dbg-btn"
        v-if="store.activeTab !== 'reports'"
        @click="openLiveCurve"
        title="切换到实时运行监控页面查看滚动采样曲线"
      >
        实时曲线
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
        @click="store.cancelCurrentRun()"
        title="取消当前测试并立即执行故障恢复与环境清理阶段"
      >
        取消并清理
      </button>
    </div>
    <div class="debug-actions" v-else-if="store.activeRun.run_id">
      <button class="dbg-btn" @click="viewReport">查看本次测试报告</button>
    </div>
  </div>
</template>

<script setup lang="ts">
import { computed } from 'vue'
import { useTestPlatformStore } from '@/stores/testPlatform'
import { resolveVerdictDisplay } from '@/utils/reportExporter'

const store = useTestPlatformStore()
const stages = ['环境准备', '测试执行', '环境清理']

const hasRunContext = computed(() => Boolean(store.activeRun?.run_id))
const debugState = computed(() => store.activeRun?.debug)
const isPaused = computed(() => Boolean(store.activeRun?.running && debugState.value?.is_paused))
const verdictInfo = computed(() => resolveVerdictDisplay(store.activeRun))

function stageStatus(stg: string): string {
  return store.activeRun.stage_statuses?.[stg] || 'pending'
}

function openLiveCurve() {
  store.switchToLiveMonitor()
  store.activeTab = 'reports'
}

function viewReport() {
  if (store.activeRun.run_id) {
    store.selectReportRun(store.activeRun.run_id)
    store.activeTab = 'reports'
  }
}
</script>

<style scoped>
.debug-strip {
  height: 38px;
  background: #001B30;
  border-bottom: 1px solid var(--border-light);
  display: flex;
  align-items: center;
  justify-content: space-between;
  padding: 0 14px;
  gap: 12px;
  flex-shrink: 0;
  font-size: 12px;
}

.stage-pipeline {
  display: flex;
  align-items: center;
  gap: 8px;
}

.run-title {
  font-weight: 700;
  color: var(--text-bright);
  margin-right: 4px;
}

.stage-pill {
  display: inline-flex;
  align-items: center;
  gap: 5px;
  padding: 2px 9px;
  border-radius: 12px;
  border: 1px solid var(--border-light);
  color: var(--text-dim);
  background: var(--bg-panel);
}

.stage-pill .stg-dot {
  width: 6px;
  height: 6px;
  border-radius: 50%;
  background: currentColor;
}

.stage-pill.running {
  color: var(--accent);
  border-color: var(--accent);
  background: rgba(77, 202, 210, 0.12);
}

.stage-pill.passed {
  color: var(--color-online);
  border-color: rgba(0, 204, 102, 0.5);
}

.stage-pill.failed {
  color: var(--color-offline);
  border-color: rgba(204, 51, 51, 0.5);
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
  background: rgba(255, 165, 0, 0.2);
  color: #FFA500;
  border: 1px solid #FFA500;
  padding: 1px 7px;
  border-radius: 3px;
  font-weight: 700;
}

.running-badge {
  background: rgba(77, 202, 210, 0.18);
  color: var(--accent);
  border: 1px solid var(--accent);
  padding: 1px 7px;
  border-radius: 3px;
  font-weight: 700;
}

.verdict-badge {
  padding: 1px 8px;
  border-radius: 3px;
  font-weight: 700;
  flex-shrink: 0;
}
.verdict-badge.tone-pass { background: rgba(0, 204, 102, 0.2); color: var(--color-online); }
.verdict-badge.tone-fail { background: rgba(204, 51, 51, 0.25); color: #FF6B6B; }
.verdict-badge.tone-late { background: rgba(255, 122, 45, 0.24); color: #FFA94D; }
.verdict-badge.tone-warn { background: rgba(255, 165, 0, 0.2); color: #FFA500; }
.verdict-badge.tone-running { background: rgba(77, 202, 210, 0.2); color: #7CE8FF; }

.debug-actions {
  display: flex;
  align-items: center;
  gap: 6px;
}

.dbg-btn {
  padding: 3px 10px;
  border-radius: var(--radius);
  border: 1px solid var(--border-light);
  background: var(--bg-secondary);
  color: var(--text-bright);
  font-size: 12px;
  cursor: pointer;
}
.dbg-btn:hover { border-color: var(--accent); }
.dbg-btn.primary { background: #FFA500; color: #001528; border-color: #FFA500; font-weight: 700; }
.dbg-btn.accent { background: var(--accent); color: #001528; border-color: var(--accent); font-weight: 700; }
.dbg-btn.danger { background: rgba(204, 51, 51, 0.25); color: #FF8080; border-color: #CC3333; }
</style>
