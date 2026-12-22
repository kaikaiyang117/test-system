<template>
  <div class="command-node">
    <div class="cmd-icon">
      <svg viewBox="0 0 24 24" width="14" height="14" fill="none" stroke="currentColor" stroke-width="2">
        <polygon points="5 3 19 12 5 21 5 3"/>
      </svg>
    </div>
    <span class="cmd-name">{{ node.resourceName }}</span>
    <span class="cmd-status" :class="statusClass">{{ node.execStatus ?? 'idle' }}</span>
  </div>
</template>

<script setup lang="ts">
import { computed } from 'vue'
import type { TreeNode } from '@/types/tree'

const props = defineProps<{ node: TreeNode }>()

const statusClass = computed(() => {
  const s = props.node.execStatus ?? 'idle'
  if (s === '执行成功') return 'success'
  if (s === '执行失败') return 'error'
  if (s === '执行中') return 'running'
  if (s === '待执行') return 'pending'
  return 'idle'
})
</script>

<style scoped>
.command-node {
  display: flex;
  align-items: center;
  height: 30px;
  padding: 0 8px 0 16px;
  gap: 6px;
  border-bottom: 1px solid rgba(2, 54, 86, 0.4);
  font-size: 13px;
}

.command-node:hover {
  background: var(--bg-hover);
}

.cmd-icon {
  color: var(--type-command);
  flex-shrink: 0;
  display: flex;
  align-items: center;
}

.cmd-name {
  color: var(--text-primary);
  flex: 1;
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: nowrap;
}

.cmd-status {
  font-size: 11px;
  padding: 1px 8px;
  border-radius: var(--radius-lg);
  font-weight: 600;
  flex-shrink: 0;
}

.cmd-status.idle { background: #333; color: #999; }
.cmd-status.running { background: #003A63; color: var(--accent); }
.cmd-status.success { background: #1A3A1A; color: var(--color-online); }
.cmd-status.error { background: #3A1A1A; color: var(--color-offline); }
.cmd-status.pending { background: #3A2A00; color: var(--color-unknown); }
</style>
