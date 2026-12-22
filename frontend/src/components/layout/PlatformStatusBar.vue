<template>
  <footer class="statusbar">
    <div class="sb-left">
      <span class="ws-tag" :class="{ active: store.wsConnected }">
        WS 10089: {{ store.wsConnected ? '实时推送已连接' : '重连中' }}
      </span>
      <span class="sb-msg">{{ store.statusBanner }}</span>
    </div>
    <div class="sb-right">
      <span v-if="store.selectedTreePath" class="sb-path">
        当前选中路径: {{ store.selectedTreePath }}
      </span>
      <span>断点数量: {{ store.breakpoints.size }}</span>
    </div>
  </footer>
</template>

<script setup lang="ts">
import { useTestPlatformStore } from '@/stores/testPlatform'
const store = useTestPlatformStore()
</script>

<style scoped>
.statusbar {
  height: 28px;
  background: var(--bg-tertiary);
  border-top: 1px solid var(--border);
  display: flex;
  align-items: center;
  justify-content: space-between;
  padding: 0 12px;
  font-size: 11.5px;
  color: var(--text-dim);
  flex-shrink: 0;
}

.sb-left, .sb-right {
  display: flex;
  align-items: center;
  gap: 14px;
  min-width: 0;
}

.ws-tag {
  font-family: var(--font-mono);
  color: var(--color-unknown);
}

.ws-tag.active {
  color: var(--color-online);
}

.sb-msg {
  color: var(--text-secondary);
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: nowrap;
}

.sb-path {
  font-family: var(--font-mono);
  color: var(--accent);
}
</style>
