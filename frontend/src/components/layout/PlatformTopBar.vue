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
        @click="store.activeTab = 'topology'"
      >
        <span class="step-label">1. 环境与资源装配</span>
      </button>

      <span class="step-connector" aria-hidden="true">→</span>

      <button
        class="nav-tab"
        :class="{ active: store.activeTab === 'editor' }"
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
        @click="switchReports"
      >
        <span class="step-label">4. 测试评定报告</span>
      </button>
    </nav>

    <div class="topbar-right">
      <div class="center-endpoint">
        <span class="status-dot" :class="{ online: store.centerOnline }"></span>
        <span class="ep-label">中心端</span>
        <input
          v-model="hostInput"
          class="host-input"
          @keydown.enter="applyHost"
          @blur="applyHostIfChanged"
          title="中心编排控制端地址 (回车切换)"
        />
      </div>

      <span class="node-counter">
        在线节点 <strong>{{ store.onlineNodeCount }}</strong> / {{ store.nodes.length }}
      </span>

      <button
        v-if="hasElectronClusterCtrl"
        class="tb-btn"
        @click="handleRestartCluster"
        :disabled="clusterBusy"
        title="在本机拉起中心编排控制端与 8 个受控节点服务"
      >
        {{ clusterBusy ? '启动中...' : '拉起测试集群' }}
      </button>

      <button
        type="button"
        class="tb-btn help-guide-btn"
        @click="openShortcutsHelp()"
        title="查看系统操作指南与键盘快捷键 (F1 / ?)"
      >
        ? 操作指南
      </button>
    </div>
  </header>
</template>

<script setup lang="ts">
import { ref, computed, watch } from 'vue'
import { useTestPlatformStore } from '@/stores/testPlatform'
import { openShortcutsHelp } from '@/utils/uxFeedback'

const store = useTestPlatformStore()
const hostInput = ref(store.centerHost)
const clusterBusy = ref(false)

watch(
  () => store.centerHost,
  (val) => {
    hostInput.value = val
  }
)

const hasElectronClusterCtrl = computed(() => Boolean(window.electronAPI?.clusterStart))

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
    await window.electronAPI.clusterStart()
    await new Promise((r) => setTimeout(r, 1500))
    await store.initializePlatform()
  } finally {
    clusterBusy.value = false
  }
}
</script>

<style scoped>
.topbar {
  height: var(--topbar-h, 52px);
  background: #FFFFFF;
  border-bottom: 1px solid var(--border);
  box-shadow: var(--shadow-sm);
  display: flex;
  align-items: center;
  justify-content: space-between;
  padding: 0 14px;
  gap: 12px;
  flex-shrink: 0;
  z-index: 20;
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
  font-size: 14.5px;
  font-weight: 700;
  color: var(--text-bright);
  letter-spacing: 0.2px;
  white-space: nowrap;
}

.topbar-tabs {
  display: flex;
  align-items: center;
  gap: 5px;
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
  padding: 6px 12px;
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
  gap: 8px;
  flex-shrink: 0;
}

.center-endpoint {
  display: flex;
  align-items: center;
  gap: 6px;
  background: #F8FAFC;
  border: 1px solid var(--border);
  padding: 4px 9px;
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
  width: 92px;
  background: transparent;
  border: none;
  color: var(--text-bright);
  font-family: var(--font-mono);
  font-size: 12px;
  font-weight: 600;
  outline: none;
}

.host-input:focus {
  color: var(--accent);
}

.node-counter {
  font-size: 12px;
  color: var(--text-secondary);
  background: #F8FAFC;
  padding: 4px 10px;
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
  padding: 5px 11px;
  border: 1px solid var(--border-light);
  background: #FFFFFF;
  color: var(--text-primary);
  border-radius: var(--radius);
  font-size: 12px;
  font-weight: 600;
  cursor: pointer;
  transition: all 0.15s ease;
  white-space: nowrap;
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
