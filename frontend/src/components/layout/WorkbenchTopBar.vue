<template>
  <header class="wb-topbar">
    <!-- Left: Minimal Brand + Neutral Cluster Selector + Subtle Node Status -->
    <div class="tb-left">
      <div class="brand-compact">
        <div class="brand-mark" aria-hidden="true">
          <svg viewBox="0 0 24 24" width="14" height="14" fill="none" stroke="currentColor" stroke-width="2.2">
            <circle cx="12" cy="12" r="2.8" />
            <circle cx="5.5" cy="6.5" r="1.8" />
            <circle cx="18.5" cy="6.5" r="1.8" />
            <circle cx="5.5" cy="17.5" r="1.8" />
            <circle cx="18.5" cy="17.5" r="1.8" />
            <line x1="9.8" y1="10.2" x2="6.9" y2="7.7" />
            <line x1="14.2" y1="10.2" x2="17.1" y2="7.7" />
            <line x1="9.8" y1="13.8" x2="6.9" y2="16.3" />
            <line x1="14.2" y1="13.8" x2="17.1" y2="16.3" />
          </svg>
        </div>
        <span class="brand-title">测试工作台</span>
      </div>

      <span class="tb-vsep" aria-hidden="true"></span>

      <!-- Neutral Cluster Profile Dropdown -->
      <div ref="profileMenuRef" class="profile-switcher-wrap">
        <button
          type="button"
          class="profile-switch-btn"
          :disabled="Boolean(store.activeRun.running) || profileBusy"
          aria-haspopup="menu"
          :aria-expanded="profileMenuOpen"
          @click="toggleProfileMenu"
        >
          <span class="prof-name">{{ profileBusy ? '切换中…' : activeProfileLabel }}</span>
          <span class="prof-caret" aria-hidden="true">▾</span>
        </button>

        <div v-if="profileMenuOpen" class="profile-dropdown-panel" role="menu">
          <div class="pdp-hdr">选择目标集群</div>
          <div class="pdp-list">
            <button
              v-for="prof in store.profiles"
              :key="prof.id"
              type="button"
              class="pdp-item"
              :class="{ active: prof.id === store.activeProfileId }"
              :disabled="Boolean(store.activeRun.running) || profileBusy"
              @click="handleSelectProfile(prof)"
            >
              <div class="pdp-item-top">
                <span class="pdp-dot" :class="{ on: prof.id === store.activeProfileId }"></span>
                <span class="pdp-title">{{ prof.name }}</span>
                <span class="pdp-cnt">{{ prof.node_count ?? 0 }} 节点</span>
              </div>
              <div v-if="prof.description" class="pdp-desc">{{ prof.description }}</div>
            </button>
          </div>
          <div class="pdp-footer">
            <button type="button" class="pdp-action-btn" @click="openConfigDrawer('edit')">
              编辑当前集群…
            </button>
            <button type="button" class="pdp-action-btn is-create" @click="openConfigDrawer('create')">
              + 新建集群配置…
            </button>
          </div>
        </div>
      </div>

      <!-- Subtle Online Status & Collapsible Center Endpoint Popover -->
      <div ref="hostPopRef" class="endpoint-wrap">
        <button
          type="button"
          class="endpoint-trigger"
          @click="hostPopOpen = !hostPopOpen"
          :title="`中心服务地址: ${store.centerHost}:10088（点击可修改）`"
        >
          <span class="status-dot" :class="{ online: store.centerOnline }"></span>
          <span class="node-counter tabular-nums">
            <strong>{{ store.onlineNodeCount }}</strong>/{{ store.nodes.length }} 在线
          </span>
        </button>

        <div v-if="hostPopOpen" class="host-popover">
          <label for="topbar-center-host-input">中心服务地址</label>
          <div class="hp-row">
            <input
              id="topbar-center-host-input"
              v-model="hostInput"
              class="host-input"
              placeholder="127.0.0.1"
              @keydown.enter="applyHost"
            />
            <button type="button" class="tb-btn small" @click="applyHost">连接</button>
          </div>
        </div>
      </div>
    </div>

    <!-- Center: Clean Unboxed Run & Single-Step Controls -->
    <div class="tb-center">
      <template v-if="isRunning">
        <div class="exec-bar-live">
          <span class="live-status-text" :class="{ paused: isPaused }">
            <i class="live-dot"></i>
            {{ isPaused ? '已暂停' : '运行中' }}
          </span>

          <span class="exec-timer text-mono tabular-nums">{{ elapsedSecText }}s</span>

          <div class="phase-breadcrumb" :title="dynamicPhases.join(' → ')">
            <template v-for="(ph, idx) in dynamicPhases" :key="ph">
              <span v-if="idx > 0" class="ph-sep">/</span>
              <span class="ph-item" :class="'st-' + resolvePhaseStatus(ph)">{{ ph }}</span>
            </template>
          </div>

          <span v-if="store.livePlanRevisions.length > 0" class="rev-text text-mono">
            已动态调整 #{{ store.livePlanRevisions.length }}
          </span>

          <span v-if="activeStepSummary" class="exec-step-hint text-mono">
            {{ activeStepSummary }}
          </span>

          <div class="exec-btns">
            <button
              v-if="!isPaused"
              type="button"
              class="tb-run-btn"
              @click="store.controlDebug('pause')"
            >
              暂停
            </button>
            <button
              v-if="isPaused"
              type="button"
              class="tb-run-btn primary"
              @click="store.controlDebug('step_next')"
            >
              下一步
            </button>
            <button
              v-if="isPaused || store.activeRun.debug?.step_mode"
              type="button"
              class="tb-run-btn"
              @click="store.controlDebug('resume')"
            >
              继续运行
            </button>
            <button
              type="button"
              class="tb-run-btn danger-text"
              @click="handleSafeCancel"
            >
              停止
            </button>
          </div>
        </div>
      </template>

      <template v-else>
        <div class="exec-bar-idle">
          <button
            type="button"
            class="case-focus-btn"
            @click="store.activeTab = 'editor'"
            :title="fullCaseTitle"
          >
            <span class="cfb-name">{{ conciseCaseTitle }}</span>
            <span v-if="store.editorDirty" class="cfb-dirty-dot" title="有未保存修改"></span>
          </button>

          <button
            type="button"
            class="tb-run-btn primary"
            :disabled="launching"
            @click="handleQuickLaunch(false)"
            title="运行当前测试用例 (Ctrl+Enter)"
          >
            <UiIcon name="play" :size="10" /> {{ launching ? '启动中…' : '连续执行' }}
          </button>

          <button
            type="button"
            class="tb-run-btn"
            :disabled="launching"
            @click="handleQuickLaunch(true)"
            title="以单步断点模式运行"
          >
            <UiIcon name="step" :size="11" /> 单步
          </button>

          <template v-if="store.activeRun.run_id && store.activeRun.verdict">
            <span class="tb-vsep" aria-hidden="true"></span>
            <button
              type="button"
              class="last-result-link"
              :class="'tone-' + finishedVerdict.codeTone"
              @click="jumpToFinishedReport"
              title="点击查看本次测试报告"
            >
              <i class="res-dot"></i>
              <span>上次：{{ finishedVerdict.codeLabel }}</span>
              <span v-if="store.activeTab !== 'reports'" class="res-arrow">→</span>
            </button>
          </template>
        </div>
      </template>
    </div>

    <!-- Right: Restrained Ghost Buttons -->
    <div class="tb-right">
      <template v-if="hasElectronExternalTool">
        <button
          v-for="tool in store.activeExternalTools"
          :key="tool.id"
          type="button"
          class="tb-ghost-btn"
          @click="handleLaunchExternalTool(tool.id, tool.label)"
          :disabled="busyToolId === tool.id"
        >
          {{ busyToolId === tool.id ? '启动中…' : tool.label }}
        </button>
      </template>

      <button
        v-if="hasElectronClusterCtrl"
        type="button"
        class="tb-ghost-btn"
        @click="handleRestartCluster"
        :disabled="clusterBusy"
      >
        {{ clusterBusy ? '重启中…' : '重启节点服务' }}
      </button>

      <button
        type="button"
        class="tb-ghost-btn"
        :class="{ active: store.showRightTree }"
        @click="store.showRightTree = !store.showRightTree"
      >
        节点资源
      </button>

      <button
        type="button"
        class="tb-ghost-btn help-guide-btn"
        @click="openShortcutsHelp()"
        title="快捷键说明 (F1)"
      >
        <UiIcon name="help" :size="14" /> <span class="help-btn-text">帮助</span>
      </button>
    </div>
  </header>
</template>

<script setup lang="ts">
import { ref, computed, watch, onMounted, onUnmounted } from 'vue'
import { useTestPlatformStore } from '@/stores/testPlatform'
import { resolveVerdictDisplay } from '@/utils/reportExporter'
import { sanitizeDisplayText, formatConciseCaseTitle } from '@/utils/displayFormatters'
import { openShortcutsHelp, pushToast, requestConfirm } from '@/utils/uxFeedback'
import { useDismissibleLayer } from '@/utils/useDismissibleLayer'
import UiIcon from '@/components/common/UiIcon.vue'
import type { ClusterProfileMeta } from '@/types/platform'

const store = useTestPlatformStore()
const hostInput = ref(store.centerHost)
const hostPopOpen = ref(false)
const hostPopRef = ref<HTMLElement | null>(null)
const clusterBusy = ref(false)
const busyToolId = ref('')
const profileBusy = ref(false)
const profileMenuOpen = ref(false)
const profileMenuRef = ref<HTMLElement | null>(null)
const launching = ref(false)
const nowTickMs = ref(Date.now())
let tickTimer: ReturnType<typeof setInterval> | null = null

onMounted(() => {
  tickTimer = setInterval(() => {
    if (store.activeRun.running) {
      nowTickMs.value = Date.now()
    }
  }, 250)
})

onUnmounted(() => {
  if (tickTimer) clearInterval(tickTimer)
})

watch(
  () => store.centerHost,
  (val) => {
    hostInput.value = val
  }
)

useDismissibleLayer(hostPopOpen, {
  onClose: () => {
    hostPopOpen.value = false
  },
  outsideContainerRef: hostPopRef,
  restoreFocus: false
})

const hasElectronClusterCtrl = computed(() => Boolean(window.electronAPI?.clusterStart))
const hasElectronExternalTool = computed(
  () => Boolean(window.electronAPI?.launchExternalTool || window.electronAPI?.openSimGui)
)

const activeProfileLabel = computed(() => {
  if (store.activeProfile?.name) return store.activeProfile.name
  return store.activeProfileId
})

const isRunning = computed(() => Boolean(store.activeRun.running))
const isPaused = computed(() => Boolean(store.activeRun.running && store.activeRun.debug?.is_paused))

const dynamicPhases = computed<string[]>(() => {
  const runPhases = store.activeRun.phase_order
  if (Array.isArray(runPhases) && runPhases.length > 0) return runPhases
  const flowPhases = store.flowPhaseOrder
  if (Array.isArray(flowPhases) && flowPhases.length > 0) return flowPhases
  const stMap = store.activeRun.stage_statuses ? Object.keys(store.activeRun.stage_statuses) : []
  if (stMap.length > 0) return stMap
  return ['环境准备', '测试执行', '环境清理']
})

function resolvePhaseStatus(phaseName: string): string {
  const st = store.activeRun.stage_statuses?.[phaseName]
  if (st) return st
  if (store.activeRun.current_stage === phaseName) return 'running'
  return 'pending'
}

const elapsedSecText = computed(() => {
  const start = Number(store.activeRun.start_epoch_ms || 0)
  if (!start) return '0.0'
  const end = store.activeRun.running
    ? Math.max(start, nowTickMs.value)
    : Number(store.activeRun.end_epoch_ms || start)
  return ((end - start) / 1000).toFixed(1)
})

const activeStepSummary = computed(() => {
  if (isPaused.value && store.activeRun.debug?.step_id) {
    return store.activeRun.debug.step_id
  }
  return store.activeRun.current_step_id || ''
})

const finishedVerdict = computed(() => resolveVerdictDisplay(store.activeRun))

const fullCaseTitle = computed(() =>
  sanitizeDisplayText(store.flowGraph.case_name || store.currentTestcaseId || '未命名用例')
)

const conciseCaseTitle = computed(() =>
  formatConciseCaseTitle(store.flowGraph.case_name, store.currentTestcaseId)
)

function toggleProfileMenu() {
  if (store.activeRun.running || profileBusy.value) return
  profileMenuOpen.value = !profileMenuOpen.value
}

useDismissibleLayer(profileMenuOpen, {
  onClose: () => {
    profileMenuOpen.value = false
  },
  outsideContainerRef: profileMenuRef,
  restoreFocus: false
})

function openConfigDrawer(mode: 'edit' | 'create') {
  profileMenuOpen.value = false
  store.openClusterConfigDrawer(mode, store.activeProfileId)
}

async function handleSelectProfile(prof: ClusterProfileMeta) {
  profileMenuOpen.value = false
  if (prof.id === store.activeProfileId || store.activeRun.running) return
  profileBusy.value = true
  try {
    await store.switchProfile(prof.id)
    if (hasElectronClusterCtrl.value && window.electronAPI?.clusterStart) {
      const shouldStart = await requestConfirm({
        title: `已切换至「${prof.name}」`,
        message: `是否立即启动该集群的 ${prof.node_count ?? store.nodes.length} 个本地节点服务？`,
        tone: 'primary',
        confirmText: '立即启动'
      })
      if (shouldStart) {
        await handleRestartCluster()
        return
      }
    }
    pushToast({
      title: `已切换至「${prof.name}」`,
      detail: '已加载目标集群配置。',
      tone: 'info',
      durationMs: 3200
    })
  } catch (err: any) {
    pushToast({
      title: '切换集群失败',
      detail: err?.message || String(err),
      tone: 'error'
    })
  } finally {
    profileBusy.value = false
  }
}

async function applyHost() {
  const nextHost = hostInput.value.trim() || '127.0.0.1'
  hostInput.value = nextHost
  hostPopOpen.value = false
  if (nextHost !== store.centerHost) {
    store.centerHost = nextHost
    await store.initializePlatform()
  }
}

async function handleQuickLaunch(singleStep: boolean) {
  if (store.activeRun.running || launching.value) return
  launching.value = true
  try {
    await store.syncDslToFlow()
    const hasErr = store.diagnostics.some((d) => d.severity === 'error')
    if (hasErr) {
      store.activeTab = 'editor'
      pushToast({
        title: '脚本存在语法或路径错误',
        detail: `共 ${store.diagnostics.length} 处问题，请修正后再运行。`,
        tone: 'error'
      })
      return
    }
    store.activeTab = 'monitor'
    const res = await store.launchTestRun(singleStep)
    if (res && res.ok === false) {
      pushToast({
        title: '无法启动测试',
        detail: res.error || '请检查节点在线状态或时间约束设置',
        tone: 'error'
      })
    }
  } catch (err: any) {
    pushToast({
      title: '启动失败',
      detail: err?.message || String(err),
      tone: 'error'
    })
  } finally {
    launching.value = false
  }
}

async function handleSafeCancel() {
  const confirmed = await requestConfirm({
    title: '停止当前测试？',
    message: '停止后将跳过剩余步骤，自动执行环境清理。',
    tone: 'danger',
    confirmText: '停止测试'
  })
  if (confirmed) {
    await store.cancelCurrentRun()
  }
}

async function jumpToFinishedReport() {
  if (store.activeRun.run_id) {
    await store.selectReportRun(store.activeRun.run_id)
  }
  store.activeTab = 'reports'
}

async function handleRestartCluster() {
  if (!window.electronAPI?.clusterStart) return
  clusterBusy.value = true
  try {
    const res = await window.electronAPI.clusterStart({ profileId: store.activeProfileId })
    await new Promise((r) => setTimeout(r, 1200))
    await store.initializePlatform()
    pushToast({
      title: res?.ok !== false ? '节点服务已启动' : '启动异常',
      detail: res?.output || '',
      tone: res?.ok !== false ? 'success' : 'error'
    })
  } finally {
    clusterBusy.value = false
  }
}

async function handleLaunchExternalTool(toolId: string, label: string) {
  busyToolId.value = toolId
  try {
    let res: { ok: boolean; output: string } | undefined
    if (window.electronAPI?.launchExternalTool) {
      res = await window.electronAPI.launchExternalTool({
        profileId: store.activeProfileId,
        toolId
      })
    } else if (toolId === 'sim-3d-viewer' && window.electronAPI?.openSimGui) {
      res = await window.electronAPI.openSimGui()
    }
    if (res) {
      pushToast({
        title: res.ok ? `${label}已打开` : `打开${label}失败`,
        detail: res.output,
        tone: res.ok ? 'success' : 'error'
      })
    }
  } finally {
    busyToolId.value = ''
  }
}
</script>

<style scoped>
.wb-topbar {
  height: 44px;
  min-height: 44px;
  background: #FFFFFF;
  border-bottom: 1px solid #E2E8F0;
  display: flex;
  align-items: center;
  justify-content: space-between;
  padding: 0 12px;
  gap: 12px;
  flex-shrink: 0;
  z-index: var(--z-topbar, 140);
}

.tb-left,
.tb-center,
.tb-right {
  display: flex;
  align-items: center;
  gap: 8px;
  min-width: 0;
}

.tb-center {
  flex: 1;
  justify-content: center;
}

.tb-vsep {
  width: 1px;
  height: 16px;
  background: #E2E8F0;
  flex-shrink: 0;
}

.brand-compact {
  display: flex;
  align-items: center;
  gap: 7px;
  flex-shrink: 0;
}

.brand-mark {
  width: 24px;
  height: 24px;
  background: #1E293B;
  color: #FFFFFF;
  border-radius: 6px;
  display: flex;
  align-items: center;
  justify-content: center;
}

.brand-title {
  font-size: 13px;
  font-weight: 600;
  color: #0F172A;
  white-space: nowrap;
}

.profile-switcher-wrap,
.endpoint-wrap {
  position: relative;
}

.profile-switch-btn {
  display: inline-flex;
  align-items: center;
  gap: 6px;
  height: 28px;
  padding: 0 10px;
  border-radius: 6px;
  border: 1px solid #E2E8F0;
  background: #FFFFFF;
  color: #0F172A;
  font-size: 12.5px;
  font-weight: 500;
  cursor: pointer;
  white-space: nowrap;
  transition: border-color 0.12s ease, background 0.12s ease;
}

.profile-switch-btn:hover:not(:disabled) {
  background: #F8FAFC;
  border-color: #CBD5E1;
}

.prof-caret {
  color: #64748B;
  font-size: 11px;
}

.profile-dropdown-panel {
  position: absolute;
  top: calc(100% + 6px);
  left: 0;
  width: 296px;
  background: #FFFFFF;
  border: 1px solid #E2E8F0;
  border-radius: 8px;
  box-shadow: 0 10px 25px rgba(15, 23, 42, 0.1);
  z-index: var(--z-popover, 220);
  overflow: hidden;
}

.pdp-hdr {
  padding: 8px 12px;
  font-size: 11.5px;
  font-weight: 600;
  color: #64748B;
  border-bottom: 1px solid #F1F5F9;
}

.pdp-list {
  max-height: 240px;
  overflow-y: auto;
  padding: 4px;
}

.pdp-item {
  width: 100%;
  text-align: left;
  padding: 7px 9px;
  border: none;
  border-radius: 6px;
  background: transparent;
  cursor: pointer;
  display: flex;
  flex-direction: column;
  gap: 2px;
}

.pdp-item:hover:not(:disabled) {
  background: #F8FAFC;
}

.pdp-item.active {
  background: #F1F5F9;
}

.pdp-item-top {
  display: flex;
  align-items: center;
  gap: 7px;
  font-size: 12.5px;
}

.pdp-dot {
  width: 6px;
  height: 6px;
  border-radius: 50%;
  background: #CBD5E1;
}

.pdp-dot.on {
  background: #1D6FE2;
}

.pdp-title {
  flex: 1;
  font-weight: 500;
  color: #0F172A;
}

.pdp-cnt {
  font-size: 11px;
  color: #64748B;
}

.pdp-desc {
  font-size: 11px;
  color: #64748B;
  padding-left: 13px;
}

.pdp-footer {
  border-top: 1px solid #F1F5F9;
  padding: 5px;
  display: flex;
  flex-direction: column;
  gap: 2px;
}

.pdp-action-btn {
  text-align: left;
  width: 100%;
  padding: 6px 9px;
  border-radius: 5px;
  border: none;
  background: transparent;
  color: #334155;
  font-size: 12px;
  font-weight: 500;
  cursor: pointer;
}

.pdp-action-btn:hover {
  background: #F1F5F9;
}

.pdp-action-btn.is-create {
  color: #1D6FE2;
}

.endpoint-trigger {
  display: inline-flex;
  align-items: center;
  gap: 6px;
  height: 28px;
  padding: 0 8px;
  border: none;
  border-radius: 6px;
  background: transparent;
  color: #475569;
  font-size: 12px;
  cursor: pointer;
}

.endpoint-trigger:hover {
  background: #F8FAFC;
  color: #0F172A;
}

.status-dot {
  width: 6px;
  height: 6px;
  border-radius: 50%;
  background: #DC2626;
}

.status-dot.online {
  background: #16A34A;
}

.node-counter strong {
  font-weight: 600;
  color: #0F172A;
}

.host-popover {
  position: absolute;
  top: calc(100% + 6px);
  left: 0;
  width: 220px;
  padding: 10px;
  background: #FFFFFF;
  border: 1px solid #E2E8F0;
  border-radius: 8px;
  box-shadow: 0 10px 25px rgba(15, 23, 42, 0.1);
  z-index: var(--z-popover, 220);
  display: flex;
  flex-direction: column;
  gap: 6px;
}

.host-popover label {
  font-size: 11.5px;
  font-weight: 500;
  color: #64748B;
}

.hp-row {
  display: flex;
  gap: 6px;
}

.host-input {
  flex: 1;
  min-width: 0;
  height: 28px;
  padding: 0 8px;
  border: 1px solid #CBD5E1;
  border-radius: 5px;
  font-family: var(--font-mono);
  font-size: 12px;
}

/* Center Execution Controls (Flat, Unboxed) */
.exec-bar-idle,
.exec-bar-live {
  display: inline-flex;
  align-items: center;
  gap: 8px;
  min-width: 0;
}

.case-focus-btn {
  display: inline-flex;
  align-items: center;
  gap: 6px;
  height: 28px;
  padding: 0 10px;
  border-radius: 6px;
  border: 1px solid #BFDBFE;
  background: #EFF6FF;
  color: #1E40AF;
  font-size: 12.5px;
  font-weight: 500;
  cursor: pointer;
}

.case-focus-btn:hover {
  background: #F1F5F9;
  border-color: #CBD5E1;
}

.cfb-dirty-dot {
  width: 6px;
  height: 6px;
  border-radius: 50%;
  background: #D97706;
}

.live-status-text {
  display: inline-flex;
  align-items: center;
  gap: 6px;
  font-size: 12px;
  font-weight: 600;
  color: #1D6FE2;
  white-space: nowrap;
}

.live-status-text.paused {
  color: #B45309;
}

.live-dot {
  width: 6px;
  height: 6px;
  border-radius: 50%;
  background: currentColor;
}

.exec-timer {
  font-size: 12px;
  font-weight: 600;
  color: #0F172A;
}

.phase-breadcrumb {
  display: inline-flex;
  align-items: center;
  gap: 5px;
  font-size: 12px;
  color: #94A3B8;
  max-width: 320px;
  overflow: hidden;
  white-space: nowrap;
}

.ph-sep {
  color: #CBD5E1;
}

.ph-item {
  color: #64748B;
}

.ph-item.st-running {
  color: #0F172A;
  font-weight: 600;
}

.ph-item.st-passed,
.ph-item.st-completed,
.ph-item.st-ok {
  color: #15803D;
}

.ph-item.st-failed,
.ph-item.st-error {
  color: #B91C1C;
}

.rev-text {
  font-size: 11.5px;
  color: #475569;
}

.exec-step-hint {
  font-size: 11.5px;
  color: #64748B;
}

.exec-btns {
  display: inline-flex;
  align-items: center;
  gap: 6px;
}

.tb-run-btn {
  display: inline-flex;
  align-items: center;
  gap: 5px;
  height: 28px;
  padding: 0 11px;
  border-radius: 6px;
  border: 1px solid #E2E8F0;
  background: #FFFFFF;
  color: #1E293B;
  font-size: 12px;
  font-weight: 500;
  cursor: pointer;
  white-space: nowrap;
  transition: all 0.12s ease;
}

.tb-run-btn:hover:not(:disabled) {
  background: #F8FAFC;
  border-color: #CBD5E1;
}

.tb-run-btn:disabled {
  opacity: 0.55;
  cursor: not-allowed;
}

.tb-run-btn.primary {
  background: #1D6FE2;
  border-color: #1D6FE2;
  color: #FFFFFF;
  font-weight: 500;
}

.tb-run-btn.primary:hover:not(:disabled) {
  background: #1D4ED8;
  border-color: #1D4ED8;
}

.tb-run-btn.danger-text {
  color: #DC2626;
  border-color: #E2E8F0;
}

.tb-run-btn.danger-text:hover {
  background: #FEF2F2;
  border-color: #FCA5A5;
}

.last-result-link {
  display: inline-flex;
  align-items: center;
  gap: 5px;
  height: 26px;
  padding: 0 6px;
  border: none;
  border-radius: 5px;
  background: transparent;
  font-size: 12px;
  color: #475569;
  cursor: pointer;
}

.last-result-link:hover {
  background: #F8FAFC;
  color: #0F172A;
}

.res-dot {
  width: 6px;
  height: 6px;
  border-radius: 50%;
  background: #94A3B8;
}

.last-result-link.tone-pass .res-dot { background: #16A34A; }
.last-result-link.tone-fail .res-dot { background: #DC2626; }
.last-result-link.tone-warn .res-dot,
.last-result-link.tone-late .res-dot { background: #D97706; }

.res-arrow {
  color: #94A3B8;
}

.tb-ghost-btn {
  display: inline-flex;
  align-items: center;
  gap: 5px;
  height: 28px;
  padding: 0 9px;
  border-radius: 6px;
  border: 1px solid transparent;
  background: transparent;
  color: #475569;
  font-size: 12px;
  font-weight: 500;
  cursor: pointer;
  white-space: nowrap;
  transition: all 0.12s ease;
}

.tb-ghost-btn:hover:not(:disabled) {
  background: #F1F5F9;
  color: #0F172A;
}

.tb-ghost-btn.active {
  background: #F1F5F9;
  color: #0F172A;
  border-color: #E2E8F0;
}

.tb-btn.small {
  height: 28px;
  padding: 0 10px;
  border-radius: 5px;
  border: 1px solid #1D6FE2;
  background: #1D6FE2;
  color: #FFFFFF;
  font-size: 12px;
  cursor: pointer;
}
</style>
