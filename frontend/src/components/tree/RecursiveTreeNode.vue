<template>
  <li class="tree-node">
    <div class="tree-node-row"
         :class="{ selected: isSelected, 'has-children': hasVisibleChildren }"
         :style="{ paddingLeft: depth * 16 + 4 + 'px' }"
         @click="handleClick"
         @dblclick="handleDoubleClick">
      <!-- Toggle -->
      <span class="tree-toggle"
            :class="{ expanded: expanded, empty: !hasVisibleChildren }"
            @click.stop="toggleExpand">
        <svg v-if="hasVisibleChildren" viewBox="0 0 24 24" width="12" height="12" fill="none" stroke="currentColor" stroke-width="2">
          <polyline points="9 18 15 12 9 6"/>
        </svg>
      </span>

      <!-- Icon -->
      <span class="tree-node-icon" :style="{ color: iconColor }">
        <svg v-if="node.resourceType === 'ResourceObject'" viewBox="0 0 24 24" width="14" height="14" fill="none" stroke="currentColor" stroke-width="2">
          <path d="M22 19a2 2 0 0 1-2 2H4a2 2 0 0 1-2-2V5a2 2 0 0 1 2-2h5l2 3h9a2 2 0 0 1 2 2z"/>
        </svg>
        <svg v-else-if="node.resourceType === 'DataTable'" viewBox="0 0 24 24" width="14" height="14" fill="none" stroke="currentColor" stroke-width="2">
          <rect x="3" y="3" width="18" height="18" rx="2"/><line x1="3" y1="9" x2="21" y2="9"/><line x1="9" y1="21" x2="9" y2="9"/>
        </svg>
        <svg v-else-if="node.resourceType === 'AppendOnlyDataTable'" viewBox="0 0 24 24" width="14" height="14" fill="none" stroke="currentColor" stroke-width="2">
          <rect x="3" y="4" width="18" height="16" rx="2"/>
          <line x1="7" y1="8" x2="17" y2="8"/>
          <line x1="7" y1="12" x2="15" y2="12"/>
          <line x1="7" y1="16" x2="12" y2="16"/>
          <path d="M17 14v6"/>
          <path d="M14 17h6"/>
        </svg>
        <svg v-else-if="node.resourceType === 'StatusDataTable'" viewBox="0 0 24 24" width="14" height="14" fill="none" stroke="currentColor" stroke-width="2">
          <rect x="3" y="4" width="18" height="16" rx="2"/>
          <path d="M7 14l3 3 7-8"/>
          <line x1="7" y1="8" x2="17" y2="8"/>
        </svg>
        <svg v-else-if="node.resourceType === 'Attribute'" viewBox="0 0 24 24" width="14" height="14" fill="none" stroke="currentColor" stroke-width="2">
          <path d="M20 10v8a2 2 0 0 1-2 2H6a2 2 0 0 1-2-2v-8"/>
          <path d="M4 10l8-6 8 6"/>
          <path d="M9 15h6"/>
          <path d="M9 18h4"/>
        </svg>
        <svg v-else-if="node.resourceType === 'Command'" viewBox="0 0 24 24" width="14" height="14" fill="none" stroke="currentColor" stroke-width="2">
          <polyline points="4 17 10 11 4 5"/>
          <line x1="12" y1="19" x2="20" y2="19"/>
        </svg>
        <svg v-else-if="node.resourceType === 'RefNode'" viewBox="0 0 24 24" width="14" height="14" fill="none" stroke="currentColor" stroke-width="2">
          <path d="M10 13a5 5 0 0 0 7.1 0l2-2a5 5 0 0 0-7.1-7.1l-1.1 1.1"/>
          <path d="M14 11a5 5 0 0 0-7.1 0l-2 2A5 5 0 0 0 12 20.1l1.1-1.1"/>
        </svg>
        <svg v-else viewBox="0 0 24 24" width="14" height="14" fill="none" stroke="currentColor" stroke-width="2">
          <circle cx="12" cy="12" r="9"/>
          <path d="M12 8v4l3 3"/>
        </svg>
      </span>

      <!-- Label -->
      <span class="tree-node-label" :class="{ bold: node.resourceType === 'ResourceObject' }">
        {{ node.resourceName }}
      </span>

      <!-- Badges -->
      <span class="tree-badge" v-if="isTableType(node.resourceType) && node.rowCount !== undefined">
        {{ node.rowCount }} rows
      </span>
      <span class="tree-badge" v-if="node.resourceType === 'ResourceObject' && hasVisibleChildren">
        {{ visibleChildren.length }}
      </span>
      <span class="tree-badge" v-if="node.resourceType === 'Command'" :class="'cmd-' + cmdStatusClass">
        {{ node.execStatus ?? 'idle' }}
      </span>

      <!-- Inline value for Attribute -->
      <span class="tree-value" v-if="node.resourceType === 'Attribute' && node.data !== undefined">
        {{ displayValue }}
      </span>
    </div>

    <!-- Children -->
    <ul class="tree-children" v-if="hasVisibleChildren" :class="{ expanded: expanded }">
      <RecursiveTreeNode
        v-for="child in visibleChildren"
        :key="child.resourceName"
        :node="child"
        :depth="depth + 1"
        :selected-path="selectedPath"
        :parent-path="nodePath"
        @select="(node, path) => $emit('select', node, path)"
        @open-datatable="(node) => $emit('open-datatable', node)"
      />
    </ul>
  </li>
</template>

<script setup lang="ts">
import { ref, computed } from 'vue'
import type { TreeNode } from '@/types/tree'
import { unwrapVariant } from '@/services/variant'

const props = defineProps<{
  node: TreeNode
  depth: number
  selectedPath: string
  parentPath?: string
}>()

const emit = defineEmits<{
  select: [node: TreeNode, path: string]
  'open-datatable': [node: TreeNode]
}>()

const expanded = ref(props.depth === 0 || props.depth === 1)

const nodePath = computed(() =>
  props.parentPath
    ? props.parentPath + '/' + props.node.resourceName
    : '/' + props.node.resourceName
)

function collectVisibleChildren(node: TreeNode): TreeNode[] {
  if (!node.children) return []
  const filtered: TreeNode[] = []
  for (const child of node.children) {
    const layer = child.layer ?? ''
    if (layer === '应用基础智能体' || layer === '基础智能体') {
      if (child.children) {
        filtered.push(...collectVisibleChildren(child))
      }
      continue
    }
    filtered.push(child)
  }
  return filtered
}

const visibleChildren = computed(() => collectVisibleChildren(props.node))
const hasVisibleChildren = computed(() => visibleChildren.value.length > 0)
const isSelected = computed(() => props.selectedPath === nodePath.value)

const displayValue = computed(() => {
  const raw = unwrapVariant(props.node.data ?? null)
  return raw.length > 40 ? raw.substring(0, 37) + '...' : raw
})

const iconColor = computed(() => {
  switch (props.node.resourceType) {
    case 'ResourceObject': return 'var(--type-resourceobject)'
    case 'Attribute': return 'var(--type-attribute)'
    case 'DataTable': case 'AppendOnlyDataTable': case 'StatusDataTable': return 'var(--type-datatable)'
    case 'Command': return 'var(--type-command)'
    case 'RefNode': return 'var(--type-refnode)'
    default: return 'var(--text-dim)'
  }
})

const cmdStatusClass = computed(() => {
  const s = props.node.execStatus ?? 'idle'
  if (s === '执行成功') return 'success'
  if (s === '执行失败') return 'error'
  if (s === '执行中') return 'running'
  if (s === '待执行') return 'pending'
  return 'idle'
})

const TABLE_TYPES = new Set(['DataTable', 'AppendOnlyDataTable', 'StatusDataTable'])
function isTableType(type: string): boolean {
  return TABLE_TYPES.has(type)
}

function toggleExpand() {
  if (hasVisibleChildren.value) {
    expanded.value = !expanded.value
  }
}

function handleClick() {
  if (isTableType(props.node.resourceType)) {
    emit('open-datatable', props.node)
  }
  emit('select', props.node, nodePath.value)
}

function handleDoubleClick() {
  if (props.node.resourceType === 'ResourceObject') {
    toggleExpand()
  }
}
</script>

<script lang="ts">
export default { name: 'RecursiveTreeNode' }
</script>

<style scoped>
.tree-node {
  list-style: none;
  padding: 0;
}

.tree-node-row {
  display: flex;
  align-items: center;
  height: 28px;
  padding-right: 6px;
  border-radius: var(--radius-sm);
  gap: 3px;
  cursor: default;
  user-select: none;
}

.tree-node-row:hover {
  background: var(--bg-hover);
}

.tree-node-row.selected {
  background: var(--bg-selected);
  outline: 1px solid var(--accent);
  outline-offset: -1px;
}

.tree-toggle {
  width: 14px;
  height: 14px;
  display: inline-flex;
  align-items: center;
  justify-content: center;
  color: var(--text-dim);
  cursor: pointer;
  flex-shrink: 0;
  transition: transform 0.15s;
}

.tree-toggle.expanded {
  transform: rotate(90deg);
}

.tree-toggle.empty {
  visibility: hidden;
}

.tree-node-icon {
  flex-shrink: 0;
  width: 16px;
  display: flex;
  align-items: center;
  justify-content: center;
}

.tree-node-label {
  font-size: 13px;
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: nowrap;
  color: var(--text-primary);
}

.tree-node-label.bold {
  font-weight: 600;
}

.tree-value {
  font-size: 12px;
  color: var(--type-attribute);
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: nowrap;
  margin-left: 4px;
  opacity: 0.85;
}

.tree-badge {
  font-size: 11px;
  color: var(--text-dim);
  margin-left: auto;
  flex-shrink: 0;
  white-space: nowrap;
}

.tree-badge.cmd-idle { color: #999; }
.tree-badge.cmd-success { color: var(--color-online); }
.tree-badge.cmd-error { color: var(--color-offline); }
.tree-badge.cmd-running { color: var(--accent); }
.tree-badge.cmd-pending { color: var(--color-unknown); }

.tree-children {
  display: none;
}

.tree-children.expanded {
  display: block;
}
</style>
