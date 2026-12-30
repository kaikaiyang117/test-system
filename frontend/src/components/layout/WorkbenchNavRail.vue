<template>
  <aside class="wb-nav-rail" aria-label="主导航">
    <div class="rail-top">
      <button
        type="button"
        class="rail-item nav-tab"
        :class="{ active: store.activeTab === 'topology' }"
        :aria-current="store.activeTab === 'topology' ? 'page' : undefined"
        @click="store.activeTab = 'topology'"
        title="集群状态"
      >
        <span class="ri-icon"><UiIcon name="cluster" :size="17" /></span>
        <span class="ri-label">集群</span>
      </button>

      <button
        type="button"
        class="rail-item nav-tab"
        :class="{
          active: store.activeTab === 'editor' || store.activeTab === 'monitor',
          running: Boolean(store.activeRun.running)
        }"
        :aria-current="store.activeTab === 'editor' || store.activeTab === 'monitor' ? 'page' : undefined"
        @click="openWorkbench"
        title="脚本编排"
      >
        <span class="ri-icon"><UiIcon name="play" :size="15" /></span>
        <span class="ri-label">编排</span>
        <span
          v-if="store.activeRun.running"
          class="status-micro-dot is-running"
          title="正在运行"
        ></span>
        <span
          v-else-if="store.editorDirty"
          class="status-micro-dot dirty-amber-dot"
          title="有未保存的修改"
        ></span>
      </button>

      <button
        type="button"
        class="rail-item nav-tab"
        :class="{ active: store.activeTab === 'reports' }"
        :aria-current="store.activeTab === 'reports' ? 'page' : undefined"
        @click="openReports"
        title="测试报告"
      >
        <span class="ri-icon"><UiIcon name="chart" :size="17" /></span>
        <span class="ri-label">报告</span>
      </button>
    </div>

    <div class="rail-bottom">
      <button
        type="button"
        class="rail-item"
        :class="{ active: store.showRightTree }"
        @click="store.showRightTree = !store.showRightTree"
        title="打开或关闭右侧节点资源面板"
      >
        <span class="ri-icon">
          <svg viewBox="0 0 24 24" width="16" height="16" fill="none" stroke="currentColor" stroke-width="1.9">
            <rect x="3" y="4" width="18" height="16" rx="2" />
            <line x1="15" y1="4" x2="15" y2="20" />
          </svg>
        </span>
        <span class="ri-label">资源</span>
      </button>

      <button
        type="button"
        class="rail-item"
        :disabled="Boolean(store.activeRun.running)"
        @click="store.openClusterConfigDrawer('edit', store.activeProfileId)"
        title="节点配置"
      >
        <span class="ri-icon"><UiIcon name="settings" :size="16" /></span>
        <span class="ri-label">设置</span>
      </button>
    </div>
  </aside>
</template>

<script setup lang="ts">
import { useTestPlatformStore } from '@/stores/testPlatform'
import UiIcon from '@/components/common/UiIcon.vue'

const store = useTestPlatformStore()

function openWorkbench() {
  if (store.activeRun.running) {
    store.switchToLiveMonitor()
    store.activeTab = 'monitor'
  } else if (store.activeTab !== 'editor' && store.activeTab !== 'monitor') {
    store.activeTab = 'editor'
  }
}

function openReports() {
  store.activeTab = 'reports'
  store.loadRunHistory()
}
</script>

<style scoped>
.wb-nav-rail {
  width: 60px;
  background: #F8FAFC;
  border-right: 1px solid var(--border, #E2E8F0);
  display: flex;
  flex-direction: column;
  justify-content: space-between;
  padding: 10px 7px;
  flex-shrink: 0;
  z-index: 30;
  user-select: none;
}

.rail-top,
.rail-bottom {
  display: flex;
  flex-direction: column;
  gap: 4px;
}

.rail-bottom {
  padding-top: 8px;
  border-top: 1px solid #E2E8F0;
}

.rail-item {
  position: relative;
  display: flex;
  flex-direction: column;
  align-items: center;
  justify-content: center;
  gap: 4px;
  height: 48px;
  border-radius: 8px;
  border: none;
  background: transparent;
  color: #64748B;
  cursor: pointer;
  transition: background 0.12s ease, color 0.12s ease;
}

.rail-item:hover:not(:disabled) {
  background: #EEF2F6;
  color: #0F172A;
}

.rail-item:disabled {
  opacity: 0.45;
  cursor: not-allowed;
}

.rail-item.active {
  background: #EFF6FF;
  color: #1D4ED8;
  box-shadow: none;
}

.rail-item.active::before {
  content: '';
  position: absolute;
  left: 0;
  top: 11px;
  bottom: 11px;
  width: 2.5px;
  border-radius: 0 2px 2px 0;
  background: #1D6FE2;
}

.ri-icon {
  display: inline-flex;
  align-items: center;
  justify-content: center;
  height: 18px;
}

.ri-label {
  font-size: 11px;
  font-weight: 500;
  line-height: 1.1;
  letter-spacing: 0.2px;
}

.rail-item.active .ri-label {
  font-weight: 600;
}

.status-micro-dot {
  position: absolute;
  top: 7px;
  right: 8px;
  width: 6px;
  height: 6px;
  border-radius: 50%;
}

.status-micro-dot.dirty-amber-dot {
  background: #D97706;
}

.status-micro-dot.is-running {
  background: #1D6FE2;
}
</style>
