<template>
  <header class="topbar">
    <div class="topbar-brand">
      <div class="brand-badge" aria-hidden="true">
        <svg viewBox="0 0 24 24" width="16" height="16" fill="none" stroke="currentColor" stroke-width="2.2">
          <circle cx="12" cy="12" r="3" />
          <circle cx="5" cy="6" r="2" />
          <circle cx="19" cy="6" r="2" />
          <circle cx="5" cy="18" r="2" />
          <circle cx="19" cy="18" r="2" />
          <line x1="9.7" y1="10.1" x2="6.6" y2="7.4" />
          <line x1="14.3" y1="10.1" x2="17.4" y2="7.4" />
          <line x1="9.7" y1="13.9" x2="6.6" y2="16.6" />
          <line x1="14.3" y1="13.9" x2="17.4" y2="16.6" />
        </svg>
      </div>
      <div class="brand-titles">
        <h1 class="brand-main">无人群分布式软件业务测试编排系统</h1>
      </div>
    </div>

    <nav class="topbar-tabs" aria-label="测试编排四步工作流">
      <button
        class="nav-tab"
        :class="{ active: store.activeTab === 'topology' }"
        :aria-current="store.activeTab === 'topology' ? 'page' : undefined"
        @click="store.activeTab = 'topology'"
      >
        <span class="step-label">1. 环境与资源装配</span>
      </button>

      <span class="step-connector" aria-hidden="true">→</span>

      <button
        class="nav-tab"
        :class="{ active: store.activeTab === 'editor' }"
        :aria-current="store.activeTab === 'editor' ? 'page' : undefined"
        @click="store.activeTab = 'editor'"
      >
        <span class="step-label">2. 业务编排与预检</span>
        <span
          v-if="store.editorDirty"
          class="dirty-amber-dot"
          title="存在未保存的脚本修改"
          aria-label="存在未保存的脚本修改"
        ></span>
      </button>

      <span class="step-connector" aria-hidden="true">→</span>

      <button
        class="nav-tab"
        :class="{ active: store.activeTab === 'monitor', running: Boolean(store.activeRun.running) }"
        :aria-current="store.activeTab === 'monitor' ? 'page' : undefined"
        @click="switchMonitor"
      >
        <span v-if="store.activeRun.running" class="run-pulse-dot" aria-hidden="true"></span>
        <span class="step-label">3. 协同执行监控</span>
        <span v-if="store.activeRun.running && store.activeRun.current_stage" class="stage-micro-pill">
          {{ store.activeRun.current_stage }}
        </span>
      </button>

      <span class="step-connector" aria-hidden="true">→</span>

      <button
        class="nav-tab"
        :class="{ active: store.activeTab === 'reports' }"
        :aria-current="store.activeTab === 'reports' ? 'page' : undefined"
        @click="switchReports"
      >
        <span class="step-label">4. 测试评定报告</span>
      </button>
    </nav>

    <div class="topbar-right">
      <!-- Active SUT Cluster Profile Switcher -->
      <div ref="profileMenuRef" class="profile-switcher-wrap">
        <button
          type="button"
          class="profile-switch-btn"
          :disabled="Boolean(store.activeRun.running) || profileBusy"
          aria-haspopup="menu"
          :aria-expanded="profileMenuOpen"
          @click="toggleProfileMenu"
          :title="
            store.activeRun.running
              ? '测试正在执行中，暂停切换被测集群配置档'
              : `当前被测集群：${activeProfileLabel}（点击切换或新建配置档）`
          "
        >
          <UiIcon name="cluster" :size="13" class="prof-icon" />
          <span class="prof-name">{{ profileBusy ? '切换中...' : activeProfileLabel }}</span>
          <span class="prof-caret" aria-hidden="true">▾</span>
        </button>

        <div v-if="profileMenuOpen" class="profile-dropdown-panel" role="menu">
          <div class="pdp-hdr">切换被测分布式软件簇工作区</div>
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
                <span class="pdp-check">{{ prof.id === store.activeProfileId ? '●' : '○' }}</span>
                <strong class="pdp-title">{{ prof.name }}</strong>
                <span class="pdp-cnt">{{ prof.node_count ?? 0 }} 节点</span>
              </div>
              <div v-if="prof.description" class="pdp-desc">{{ prof.description }}</div>
            </button>
          </div>
          <div class="pdp-footer">
            <button
              type="button"
              class="pdp-action-btn"
              @click="openConfigDrawer('edit')"
            >
              <UiIcon name="settings" :size="13" /> 配置当前集群与节点...
            </button>
            <button
              type="button"
              class="pdp-action-btn is-create"
              @click="openConfigDrawer('create')"
            >
              + 新建 / 配置被测集群...
            </button>
          </div>
        </div>
      </div>

      <div class="center-endpoint">
        <span class="status-dot" :class="{ online: store.centerOnline }"></span>
        <label for="topbar-center-host-input" class="ep-label">中心端</label>
        <input
          id="topbar-center-host-input"
          v-model="hostInput"
          class="host-input"
          @keydown.enter="applyHost"
          @blur="applyHostIfChanged"
          title="中心编排控制端地址 (回车切换)"
        />
      </div>

      <span class="node-counter tabular-nums">
        在线节点 <strong>{{ store.onlineNodeCount }}</strong> / {{ store.nodes.length }}
      </span>

      <template v-if="hasElectronExternalTool">
        <button
          v-for="tool in store.activeExternalTools"
          :key="tool.id"
          class="tb-btn"
          @click="handleLaunchExternalTool(tool.id, tool.label)"
          :disabled="busyToolId === tool.id"
          :title="`打开外部联动工具：${tool.label}`"
        >
          {{ busyToolId === tool.id ? '打开中...' : tool.label }}
        </button>
      </template>

      <button
        v-if="hasElectronClusterCtrl"
        class="tb-btn"
        @click="handleRestartCluster"
        :disabled="clusterBusy"
        :title="clusterStartTooltip"
      >
        {{ clusterBusy ? '启动中...' : '拉起测试集群' }}
      </button>

      <button
        type="button"
        class="tb-btn help-guide-btn"
        @click="openShortcutsHelp()"
        title="查看系统操作指南与键盘快捷键 (F1 / ?)"
      >
        <UiIcon name="help" :size="13" /> <span class="help-btn-text">操作指南</span>
      </button>
    </div>
  </header>
</template>

<script setup lang="ts">
import { ref, computed, watch } from 'vue'
import { useTestPlatformStore } from '@/stores/testPlatform'
import { openShortcutsHelp, pushToast, requestConfirm } from '@/utils/uxFeedback'
import { useDismissibleLayer } from '@/utils/useDismissibleLayer'
import UiIcon from '@/components/common/UiIcon.vue'
import type { ClusterProfileMeta } from '@/types/platform'

const store = useTestPlatformStore()
const hostInput = ref(store.centerHost)
const clusterBusy = ref(false)
const busyToolId = ref<string>('')
const profileBusy = ref(false)
const profileMenuOpen = ref(false)
const profileMenuRef = ref<HTMLElement | null>(null)

watch(
  () => store.centerHost,
  (val) => {
    hostInput.value = val
  }
)

const hasElectronClusterCtrl = computed(() => Boolean(window.electronAPI?.clusterStart))
const hasElectronExternalTool = computed(
  () => Boolean(window.electronAPI?.launchExternalTool || window.electronAPI?.openSimGui)
)

const activeProfileLabel = computed(() => {
  if (store.activeProfile?.name) return store.activeProfile.name
  const cnt = store.nodes.length
  return cnt > 0 ? `${store.activeProfileId} (${cnt}节点)` : store.activeProfileId
})

const clusterStartTooltip = computed(() => {
  const cnt = store.nodes.length || store.activeProfile?.node_count || 0
  const pname = store.activeProfile?.name || store.activeProfileId
  return `在本机拉起中心编排控制端与当前集群「${pname}」的 ${cnt} 个受控节点服务`
})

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
  if (prof.id === store.activeProfileId) return
  if (store.activeRun.running) return

  profileBusy.value = true
  try {
    await store.switchProfile(prof.id)
    store.statusBanner = `已切换被测集群配置档：${prof.name}`

    if (hasElectronClusterCtrl.value && window.electronAPI?.clusterStart) {
      const shouldStart = await requestConfirm({
        title: `已切换至「${prof.name}」，是否立即拉起该集群的本地节点代理？`,
        message: `中心控制节点已加载新配置档（共 ${prof.node_count ?? store.nodes.length} 个受控节点）并隔离历史测试记录。`,
        impactDetail: '确认后将自动停止旧配置档遗留的 test_node 进程，并按新配置档节点清单启动本地受控节点守护服务。',
        tone: 'primary',
        confirmText: '立即拉起节点代理'
      })
      if (shouldStart) {
        await handleRestartCluster()
        return
      }
    }

    pushToast({
      title: `已切换至「${prof.name}」`,
      detail: hasElectronClusterCtrl.value
        ? '可点击顶栏右侧「拉起测试集群」启动对应集群的受控节点守护进程。'
        : `如需重启本机受控节点代理，可执行 scripts/start_cluster.sh --profile ${prof.id}`,
      tone: 'info',
      durationMs: 4800
    })
  } catch (err: any) {
    pushToast({
      title: '切换被测集群失败',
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
  store.centerHost = nextHost
  await store.initializePlatform()
}

async function applyHostIfChanged() {
  const nextHost = hostInput.value.trim() || '127.0.0.1'
  if (nextHost !== store.centerHost) {
    await applyHost()
  } else {
    hostInput.value = store.centerHost
  }
}

function switchMonitor() {
  if (store.activeRun.running) {
    store.switchToLiveMonitor()
  }
  store.activeTab = 'monitor'
}

function switchReports() {
  store.activeTab = 'reports'
  store.loadRunHistory()
}

async function handleRestartCluster() {
  if (!window.electronAPI?.clusterStart) return
  clusterBusy.value = true
  try {
    const res = await window.electronAPI.clusterStart({ profileId: store.activeProfileId })
    await new Promise((r) => setTimeout(r, 1200))
    await store.initializePlatform()
    if (res?.output) {
      store.statusBanner = res.output
    }
    pushToast({
      title: res?.ok !== false ? '测试集群服务已拉起' : '拉起测试集群异常',
      detail: res?.output || `已按配置档 ${store.activeProfileId} 重启受控节点服务`,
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
      store.statusBanner = res.output
      pushToast({
        title: res.ok ? `${label}联动就绪` : `启动${label}失败`,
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
.topbar {
  min-height: var(--topbar-h, 52px);
  background: #FFFFFF;
  border-bottom: 1px solid var(--border);
  box-shadow: var(--shadow-sm);
  display: flex;
  align-items: center;
  justify-content: space-between;
  padding: 4px 14px;
  gap: 10px;
  flex-shrink: 0;
  z-index: var(--z-topbar, 140);
}

.topbar-brand {
  display: flex;
  align-items: center;
  gap: 10px;
  min-width: 0;
}

.brand-badge {
  width: 30px;
  height: 30px;
  background: linear-gradient(135deg, #1D6FE2 0%, #2563EB 100%);
  color: #FFFFFF;
  border-radius: 7px;
  display: flex;
  align-items: center;
  justify-content: center;
  flex-shrink: 0;
  box-shadow: 0 2px 6px rgba(29, 111, 226, 0.22);
}

.brand-titles {
  display: flex;
  align-items: center;
  min-width: 0;
}

.brand-main {
  font-size: 14px;
  font-weight: 700;
  color: var(--text-bright);
  letter-spacing: 0.2px;
  white-space: nowrap;
}

.topbar-tabs {
  display: flex;
  align-items: center;
  gap: 4px;
  background: #F8FAFC;
  padding: 4px 6px;
  border-radius: 8px;
  border: 1px solid var(--border);
}

.step-connector {
  color: #94A3B8;
  font-size: 12px;
  font-weight: 600;
  user-select: none;
  padding: 0 1px;
}

.nav-tab {
  display: inline-flex;
  align-items: center;
  gap: 6px;
  padding: 6px 10px;
  border: 1px solid transparent;
  background: transparent;
  color: var(--text-secondary);
  border-radius: var(--radius);
  font-size: 12.5px;
  font-weight: 600;
  cursor: pointer;
  transition: all 0.15s ease;
  white-space: nowrap;
}

.nav-tab:hover {
  background: #EFF4FA;
  color: var(--text-bright);
}

.nav-tab.active {
  background: #E6F0FD;
  border-color: #93C5FD;
  color: #1D4ED8;
  box-shadow: 0 1px 2px rgba(29, 111, 226, 0.1);
}

.nav-tab.running:not(.active) {
  background: #F0FDF4;
  border-color: #BBF7D0;
  color: #15803D;
}

.run-pulse-dot {
  width: 7px;
  height: 7px;
  border-radius: 50%;
  background: #16A34A;
  box-shadow: 0 0 0 0 rgba(22, 163, 74, 0.55);
  animation: navPulse 1.5s infinite;
  flex-shrink: 0;
}

@keyframes navPulse {
  0% {
    box-shadow: 0 0 0 0 rgba(22, 163, 74, 0.55);
  }
  70% {
    box-shadow: 0 0 0 6px rgba(22, 163, 74, 0);
  }
  100% {
    box-shadow: 0 0 0 0 rgba(22, 163, 74, 0);
  }
}

.stage-micro-pill {
  font-size: 10.5px;
  font-weight: 700;
  padding: 1px 6px;
  border-radius: 10px;
  background: #DBEAFE;
  color: #1D4ED8;
  border: 1px solid #BFDBFE;
}

.dirty-amber-dot {
  width: 7px;
  height: 7px;
  border-radius: 50%;
  background: #D97706;
  box-shadow: 0 0 0 2px rgba(217, 119, 6, 0.22);
  flex-shrink: 0;
}

.help-guide-btn {
  color: var(--text-secondary);
}

.topbar-right {
  display: flex;
  align-items: center;
  gap: 7px;
  flex-shrink: 0;
}

.profile-switcher-wrap {
  position: relative;
}

.profile-switch-btn {
  display: inline-flex;
  align-items: center;
  gap: 6px;
  padding: 5px 10px;
  background: #EFF6FF;
  border: 1px solid #BFDBFE;
  color: #1E40AF;
  border-radius: 999px;
  font-size: 12px;
  font-weight: 600;
  cursor: pointer;
  transition: all 0.15s ease;
  max-width: 225px;
}

.profile-switch-btn:hover:not(:disabled) {
  background: #DBEAFE;
  border-color: #60A5FA;
}

.profile-switch-btn:disabled {
  opacity: 0.65;
  cursor: not-allowed;
}

.prof-icon {
  font-size: 11px;
  color: #2563EB;
  flex-shrink: 0;
}

.prof-name {
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: nowrap;
}

.prof-caret {
  font-size: 10px;
  color: #3B82F6;
  flex-shrink: 0;
}

.profile-dropdown-panel {
  position: absolute;
  top: calc(100% + 6px);
  right: 0;
  width: 340px;
  background: #FFFFFF;
  border: 1px solid #CBD5E1;
  border-radius: 10px;
  box-shadow: 0 12px 28px rgba(15, 23, 42, 0.14);
  z-index: var(--z-popover, 220);
  overflow: hidden;
}

.pdp-hdr {
  padding: 8px 12px;
  font-size: 11.5px;
  font-weight: 700;
  color: #475569;
  background: #F8FAFC;
  border-bottom: 1px solid #E2E8F0;
}

.pdp-list {
  max-height: 280px;
  overflow-y: auto;
  padding: 4px;
}

.pdp-item {
  width: 100%;
  text-align: left;
  padding: 8px 10px;
  border: 1px solid transparent;
  background: transparent;
  border-radius: 7px;
  cursor: pointer;
  display: flex;
  flex-direction: column;
  gap: 3px;
  transition: background 0.12s ease;
}

.pdp-item:hover:not(:disabled) {
  background: #F1F5F9;
}

.pdp-item.active {
  background: #EFF6FF;
  border-color: #BFDBFE;
}

.pdp-item-top {
  display: flex;
  align-items: center;
  gap: 6px;
}

.pdp-check {
  color: #2563EB;
  font-size: 11px;
  flex-shrink: 0;
}

.pdp-title {
  font-size: 12.5px;
  color: #0F172A;
  flex: 1;
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: nowrap;
}

.pdp-cnt {
  font-size: 11px;
  font-weight: 600;
  color: #1D4ED8;
  background: #DBEAFE;
  padding: 1px 7px;
  border-radius: 999px;
  flex-shrink: 0;
}

.pdp-desc {
  font-size: 11px;
  color: #64748B;
  padding-left: 17px;
  line-height: 1.35;
}

.pdp-footer {
  border-top: 1px solid #E2E8F0;
  background: #F8FAFC;
  padding: 6px;
  display: flex;
  flex-direction: column;
  gap: 4px;
}

.pdp-action-btn {
  width: 100%;
  text-align: left;
  padding: 7px 10px;
  border: 1px solid #E2E8F0;
  background: #FFFFFF;
  color: #1E293B;
  border-radius: 6px;
  font-size: 12px;
  font-weight: 600;
  cursor: pointer;
  transition: all 0.12s ease;
}

.pdp-action-btn:hover {
  border-color: #93C5FD;
  background: #EFF6FF;
  color: #1D4ED8;
}

.pdp-action-btn.is-create {
  color: #1D4ED8;
  border-color: #BFDBFE;
}

.center-endpoint {
  display: flex;
  align-items: center;
  gap: 6px;
  background: #F8FAFC;
  border: 1px solid var(--border);
  padding: 4px 8px;
  border-radius: 999px;
  font-size: 12px;
}

.status-dot {
  width: 8px;
  height: 8px;
  border-radius: 50%;
  background: var(--color-offline);
  flex-shrink: 0;
}

.status-dot.online {
  background: var(--color-online);
  box-shadow: 0 0 0 2px rgba(22, 163, 74, 0.18);
}

.ep-label {
  color: var(--text-dim);
  font-weight: 500;
  white-space: nowrap;
}

.host-input {
  width: 86px;
  background: transparent;
  border: none;
  color: var(--text-bright);
  font-family: var(--font-mono);
  font-size: 12px;
  font-weight: 600;
  outline: none;
}

.host-input:focus,
.host-input:focus-visible {
  outline: none;
  color: var(--accent);
  box-shadow: 0 1.5px 0 0 var(--accent);
}

.node-counter {
  font-size: 12px;
  color: var(--text-secondary);
  background: #F8FAFC;
  padding: 4px 9px;
  border-radius: 999px;
  border: 1px solid var(--border);
  white-space: nowrap;
}

.node-counter strong {
  color: var(--color-online);
  font-family: var(--font-mono);
  font-weight: 700;
}

.tb-btn {
  display: inline-flex;
  align-items: center;
  gap: 4px;
  padding: 5px 10px;
  border: 1px solid var(--border-light);
  background: #FFFFFF;
  color: var(--text-primary);
  border-radius: var(--radius);
  font-size: 12px;
  font-weight: 600;
  cursor: pointer;
  transition: background-color 0.15s ease, border-color 0.15s ease, color 0.15s ease;
  white-space: nowrap;
}

@media (max-width: 1420px) {
  .topbar {
    padding: 4px 10px;
    gap: 6px;
  }
  .brand-main {
    font-size: 13px;
    max-width: 195px;
    overflow: hidden;
    text-overflow: ellipsis;
  }
  .nav-tab {
    padding: 5px 8px;
    font-size: 12px;
  }
  .step-connector {
    display: none;
  }
  .profile-switch-btn {
    max-width: 165px;
  }
  .ep-label {
    display: none;
  }
  .host-input {
    width: 76px;
  }
}

@media (max-width: 1180px) {
  .topbar {
    flex-wrap: wrap;
    height: auto;
    padding: 6px 12px;
    row-gap: 6px;
  }
  .topbar-brand {
    flex: 1 1 auto;
  }
  .brand-main {
    max-width: none;
  }
  .topbar-right {
    flex-wrap: wrap;
    justify-content: flex-end;
  }
  .topbar-tabs {
    order: 3;
    width: 100%;
    justify-content: center;
    overflow-x: auto;
  }
}

.tb-btn:hover:not(:disabled) {
  border-color: var(--accent);
  color: var(--accent);
  background: #EFF6FF;
}

.tb-btn:disabled {
  opacity: 0.6;
  cursor: not-allowed;
}
</style>
