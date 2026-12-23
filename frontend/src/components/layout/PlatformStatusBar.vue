<template>
  <footer class="statusbar">
    <div class="sb-left">
      <span class="ws-tag" :class="{ active: store.wsConnected }">
        <span class="ws-dot"></span>
        {{ store.wsConnected ? '实时通道已连接' : '实时通道重连中' }}
      </span>
      <span class="sb-divider" aria-hidden="true">|</span>
      <span class="sb-msg">{{ sanitizeDisplayText(store.statusBanner) }}</span>
    </div>
    <div class="sb-right">
      <span v-if="store.selectedTreePath" class="sb-path">
        选中资源: {{ sanitizeDisplayText(store.selectedTreePath) }}
      </span>
      <span class="sb-bp">断点数量: {{ store.breakpoints.size }}</span>
    </div>
  </footer>
</template>

<script setup lang="ts">
import { useTestPlatformStore } from '@/stores/testPlatform'
import { sanitizeDisplayText } from '@/utils/displayFormatters'

const store = useTestPlatformStore()
</script>

<style scoped>
.statusbar {
  height: var(--statusbar-h, 28px);
  background: #FFFFFF;
  border-top: 1px solid var(--border);
  display: flex;
  align-items: center;
  justify-content: space-between;
  padding: 0 14px;
  font-size: 11.5px;
  color: var(--text-dim);
  flex-shrink: 0;
}

.sb-left,
.sb-right {
  display: flex;
  align-items: center;
  gap: 10px;
  min-width: 0;
}

.sb-right {
  flex-shrink: 0;
  gap: 14px;
}

.ws-tag {
  display: inline-flex;
  align-items: center;
  gap: 5px;
  font-weight: 600;
  color: var(--color-unknown);
  white-space: nowrap;
}

.ws-dot {
  width: 6px;
  height: 6px;
  border-radius: 50%;
  background: currentColor;
}

.ws-tag.active {
  color: var(--color-online);
}

.sb-divider {
  color: var(--border-light);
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
  max-width: 440px;
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: nowrap;
}

.sb-bp {
  color: var(--text-secondary);
  font-weight: 500;
  white-space: nowrap;
}
</style>
