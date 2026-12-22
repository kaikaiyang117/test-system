<template>
  <header class="topbar">
    <div class="topbar-brand">
      <div class="brand-badge">TEST</div>
      <div class="brand-titles">
        <h1 class="brand-main">无人群分布式软件簇测试控制客户端</h1>
        <span class="brand-sub">星型主从控制 · HTTP 10088 / WS 10089 / TCP 10087</span>
      </div>
    </div>

    <nav class="topbar-tabs">
      <button
        class="nav-tab"
        :class="{ active: store.activeTab === 'topology' }"
        @click="store.activeTab = 'topology'"
      >
        节点拓扑与在线监控
      </button>
      <button
        class="nav-tab"
        :class="{ active: store.activeTab === 'editor' }"
        @click="store.activeTab = 'editor'"
      >
        流程图与测试脚本编辑器
      </button>
      <button
        class="nav-tab"
        :class="{ active: store.activeTab === 'reports' }"
        @click="switchReports"
      >
        测试报告与数据曲线查看
      </button>
    </nav>

    <div class="topbar-right">
      <div class="center-endpoint">
        <span class="status-dot" :class="{ online: store.centerOnline }"></span>
        <span class="ep-label">中心节点:</span>
        <input
          v-model="hostInput"
          class="host-input"
          @keydown.enter="applyHost"
          title="中心控制节点 IP (回车切换)"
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
        title="在本机拉起 1 个中心节点与 8 个受控节点进程"
      >
        {{ clusterBusy ? '启动中...' : '拉起测试集群' }}
      </button>

      <button class="tb-btn" @click="store.showRightTree = !store.showRightTree">
        {{ store.showRightTree ? '收起资源树' : '展开资源树' }}
      </button>
    </div>
  </header>
</template>

<script setup lang="ts">
import { ref, computed } from 'vue'
import { useTestPlatformStore } from '@/stores/testPlatform'

const store = useTestPlatformStore()
const hostInput = ref(store.centerHost)
const clusterBusy = ref(false)

const hasElectronClusterCtrl = computed(() => Boolean(window.electronAPI?.clusterStart))

async function applyHost() {
  store.centerHost = hostInput.value.trim() || '127.0.0.1'
  await store.initializePlatform()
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
    await new Promise(r => setTimeout(r, 1500))
    await store.initializePlatform()
  } finally {
    clusterBusy.value = false
  }
}
</script>

<style scoped>
.topbar {
  height: 50px;
  background: var(--bg-tertiary);
  border-bottom: 1px solid var(--border-light);
  display: flex;
  align-items: center;
  justify-content: space-between;
  padding: 0 14px;
  gap: 12px;
  flex-shrink: 0;
}

.topbar-brand {
  display: flex;
  align-items: center;
  gap: 10px;
}

.brand-badge {
  background: var(--accent);
  color: var(--bg-tertiary);
  font-family: var(--font-mono);
  font-weight: 800;
  font-size: 12px;
  padding: 3px 7px;
  border-radius: var(--radius-sm);
  letter-spacing: 0.8px;
}

.brand-titles {
  display: flex;
  flex-direction: column;
}

.brand-main {
  font-size: 14px;
  font-weight: 700;
  color: var(--text-bright);
}

.brand-sub {
  font-size: 11px;
  color: var(--text-dim);
  font-family: var(--font-mono);
}

.topbar-tabs {
  display: flex;
  gap: 6px;
}

.nav-tab {
  padding: 7px 14px;
  border: 1px solid var(--border-light);
  background: var(--bg-panel);
  color: var(--text-secondary);
  border-radius: var(--radius);
  font-size: 13px;
  font-weight: 600;
  cursor: pointer;
  transition: all 0.15s;
}

.nav-tab:hover {
  background: var(--bg-hover);
  color: var(--text-bright);
}

.nav-tab.active {
  background: var(--bg-selected);
  border-color: var(--accent);
  color: var(--text-bright);
  box-shadow: inset 0 -2px 0 var(--accent);
}

.topbar-right {
  display: flex;
  align-items: center;
  gap: 10px;
}

.center-endpoint {
  display: flex;
  align-items: center;
  gap: 6px;
  background: var(--bg-panel);
  border: 1px solid var(--border);
  padding: 3px 8px;
  border-radius: var(--radius);
  font-size: 12px;
}

.status-dot {
  width: 8px;
  height: 8px;
  border-radius: 50%;
  background: var(--color-offline);
}

.status-dot.online {
  background: var(--color-online);
  box-shadow: 0 0 6px var(--color-online);
}

.ep-label {
  color: var(--text-dim);
}

.host-input {
  width: 105px;
  background: transparent;
  border: none;
  color: var(--text-bright);
  font-family: var(--font-mono);
  font-size: 12px;
  outline: none;
}

.node-counter {
  font-size: 12px;
  color: var(--text-secondary);
  background: var(--bg-panel);
  padding: 4px 9px;
  border-radius: var(--radius);
  border: 1px solid var(--border);
}

.node-counter strong {
  color: var(--color-online);
  font-family: var(--font-mono);
}

.tb-btn {
  padding: 5px 10px;
  border: 1px solid var(--border-light);
  background: var(--bg-secondary);
  color: var(--text-primary);
  border-radius: var(--radius);
  font-size: 12px;
  cursor: pointer;
}

.tb-btn:hover {
  border-color: var(--accent);
  color: var(--text-bright);
}
</style>
