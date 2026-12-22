<template>
  <div class="attribute-node">
    <div class="attr-icon">
      <svg viewBox="0 0 24 24" width="14" height="14" fill="none" stroke="currentColor" stroke-width="2">
        <polygon points="12 2 22 8.5 22 15.5 12 22 2 15.5 2 8.5"/>
      </svg>
    </div>
    <span class="attr-name">{{ node.resourceName }}</span>
    <span class="attr-sep">=</span>
    <span class="attr-value" :style="valueStyle">{{ displayValue }}</span>
    <span class="attr-type" v-if="node.dataType">{{ node.dataType }}</span>
  </div>
</template>

<script setup lang="ts">
import { computed } from 'vue'
import type { TreeNode } from '@/types/tree'
import { unwrapVariant } from '@/services/variant'

const props = defineProps<{ node: TreeNode }>()

const displayValue = computed(() => unwrapVariant(props.node.data ?? null))

const valueStyle = computed(() => {
  const v = displayValue.value
  if (v === 'NOT_RUNNING' || v === '未运行' || v === 'STOPPED' || v === 'NOT_LISTENING' || v === '未监听' || v === '不可用' || v === '未构建') {
    return { color: 'var(--color-offline)' }
  }
  if (v === 'RUNNING' || v === 'ACTIVE' || v === 'LISTENING' || v === 'AVAILABLE') {
    return { color: 'var(--color-online)' }
  }
  if (v === '待执行') {
    return { color: 'var(--color-unknown)' }
  }
  if (v === '执行成功') {
    return { color: 'var(--color-online)' }
  }
  if (v === '执行失败') {
    return { color: 'var(--color-offline)' }
  }
  return {}
})
</script>

<style scoped>
.attribute-node {
  display: flex;
  align-items: center;
  height: 30px;
  padding: 0 8px 0 16px;
  gap: 6px;
  border-bottom: 1px solid rgba(2, 54, 86, 0.4);
  font-size: 13px;
}

.attribute-node:hover {
  background: var(--bg-hover);
}

.attr-icon {
  color: var(--type-attribute);
  flex-shrink: 0;
  display: flex;
  align-items: center;
}

.attr-name {
  color: var(--text-dim);
  flex-shrink: 0;
}

.attr-sep {
  color: var(--text-dim);
  flex-shrink: 0;
}

.attr-value {
  font-family: var(--font-mono);
  font-size: 12px;
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: nowrap;
}

.attr-type {
  margin-left: auto;
  font-size: 10px;
  color: var(--text-dim);
  background: var(--bg-secondary);
  padding: 1px 6px;
  border-radius: var(--radius-lg);
  flex-shrink: 0;
}
</style>
