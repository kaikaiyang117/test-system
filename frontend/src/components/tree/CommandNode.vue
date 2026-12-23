<template>
  <div class="command-node">
    <div class="cmd-icon">
      <svg viewBox="0 0 24 24" width="14" height="14" fill="none" stroke="currentColor" stroke-width="2">
        <polygon points="5 3 19 12 5 21 5 3" />
      </svg>
    </div>
    <span class="cmd-name">{{ sanitizeDisplayText(node.resourceName) }}</span>
    <span class="cmd-tag">[施测指令]</span>
    <span class="cmd-status" :class="statusClass">{{ node.execStatus ?? 'idle' }}</span>
  </div>
</template>

<script setup lang="ts">
import { computed } from 'vue'
import type { TreeNode } from '@/types/tree'
import { sanitizeDisplayText } from '@/utils/displayFormatters'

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
  border-bottom: 1px solid var(--border);
  background: #FFFFFF;
  font-size: 12.5px;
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
  font-weight: 500;
  flex: 1;
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: nowrap;
}

.cmd-tag {
  font-size: 10px;
  font-weight: 600;
  color: #15803D;
  background: #F0FDF4;
  padding: 0 4px;
  border-radius: 3px;
  flex-shrink: 0;
}

.cmd-status {
  font-size: 11px;
  padding: 1px 8px;
  border-radius: 999px;
  font-weight: 600;
  flex-shrink: 0;
  border: 1px solid transparent;
}

.cmd-status.idle {
  background: #F1F5F9;
  color: #64748B;
  border-color: #E2E8F0;
}

.cmd-status.running {
  background: #EFF6FF;
  color: #1D6FE2;
  border-color: #BFDBFE;
}

.cmd-status.success {
  background: #F0FDF4;
  color: #15803D;
  border-color: #BBF7D0;
}

.cmd-status.error {
  background: #FEF2F2;
  color: #DC2626;
  border-color: #FECACA;
}

.cmd-status.pending {
  background: #FFFBEB;
  color: #D97706;
  border-color: #FDE68A;
}
</style>
