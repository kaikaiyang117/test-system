<template>
  <li class="tree-node" role="none">
    <div
      class="tree-node-row"
      role="treeitem"
      tabindex="0"
      :aria-expanded="hasVisibleChildren ? expanded : undefined"
      :aria-selected="isSelected"
      :class="{ selected: isSelected, 'has-children': hasVisibleChildren }"
      :style="{ paddingLeft: depth * 15 + 4 + 'px' }"
      @click="handleClick"
      @dblclick="handleDoubleClick"
      @keydown="handleRowKeyDown"
    >
      <!-- Toggle (preserve .tree-toggle, .expanded, .empty for E2E) -->
      <span
        class="tree-toggle"
        :class="{ expanded: expanded, empty: !hasVisibleChildren }"
        @click.stop="toggleExpand"
      >
        <svg
          v-if="hasVisibleChildren"
          viewBox="0 0 24 24"
          width="12"
          height="12"
          fill="none"
          stroke="currentColor"
          stroke-width="2.2"
        >
          <polyline points="9 18 15 12 9 6" />
        </svg>
      </span>

      <!-- Icon -->
      <span class="tree-node-icon" :style="{ color: iconColor }">
        <svg
          v-if="node.resourceType === 'ResourceObject'"
          viewBox="0 0 24 24"
          width="14"
          height="14"
          fill="none"
          stroke="currentColor"
          stroke-width="2"
        >
          <path d="M22 19a2 2 0 0 1-2 2H4a2 2 0 0 1-2-2V5a2 2 0 0 1 2-2h5l2 3h9a2 2 0 0 1 2 2z" />
        </svg>
        <svg
          v-else-if="node.resourceType === 'DataTable'"
          viewBox="0 0 24 24"
          width="14"
          height="14"
          fill="none"
          stroke="currentColor"
          stroke-width="2"
        >
          <rect x="3" y="3" width="18" height="18" rx="2" />
          <line x1="3" y1="9" x2="21" y2="9" />
          <line x1="9" y1="21" x2="9" y2="9" />
        </svg>
        <svg
          v-else-if="node.resourceType === 'AppendOnlyDataTable'"
          viewBox="0 0 24 24"
          width="14"
          height="14"
          fill="none"
          stroke="currentColor"
          stroke-width="2"
        >
          <rect x="3" y="4" width="18" height="16" rx="2" />
          <line x1="7" y1="8" x2="17" y2="8" />
          <line x1="7" y1="12" x2="15" y2="12" />
          <line x1="7" y1="16" x2="12" y2="16" />
          <path d="M17 14v6" />
          <path d="M14 17h6" />
        </svg>
        <svg
          v-else-if="node.resourceType === 'StatusDataTable'"
          viewBox="0 0 24 24"
          width="14"
          height="14"
          fill="none"
          stroke="currentColor"
          stroke-width="2"
        >
          <rect x="3" y="4" width="18" height="16" rx="2" />
          <path d="M7 14l3 3 7-8" />
          <line x1="7" y1="8" x2="17" y2="8" />
        </svg>
        <svg
          v-else-if="node.resourceType === 'Attribute'"
          viewBox="0 0 24 24"
          width="14"
          height="14"
          fill="none"
          stroke="currentColor"
          stroke-width="2"
        >
          <path d="M20 10v8a2 2 0 0 1-2 2H6a2 2 0 0 1-2-2v-8" />
          <path d="M4 10l8-6 8 6" />
          <path d="M9 15h6" />
          <path d="M9 18h4" />
        </svg>
        <svg
          v-else-if="node.resourceType === 'Command'"
          viewBox="0 0 24 24"
          width="14"
          height="14"
          fill="none"
          stroke="currentColor"
          stroke-width="2"
        >
          <polyline points="4 17 10 11 4 5" />
          <line x1="12" y1="19" x2="20" y2="19" />
        </svg>
        <svg
          v-else-if="node.resourceType === 'RefNode'"
          viewBox="0 0 24 24"
          width="14"
          height="14"
          fill="none"
          stroke="currentColor"
          stroke-width="2"
        >
          <path d="M10 13a5 5 0 0 0 7.1 0l2-2a5 5 0 0 0-7.1-7.1l-1.1 1.1" />
          <path d="M14 11a5 5 0 0 0-7.1 0l-2 2A5 5 0 0 0 12 20.1l1.1-1.1" />
        </svg>
        <svg
          v-else
          viewBox="0 0 24 24"
          width="14"
          height="14"
          fill="none"
          stroke="currentColor"
          stroke-width="2"
        >
          <circle cx="12" cy="12" r="9" />
          <path d="M12 8v4l3 3" />
        </svg>
      </span>

      <!-- Sanitized Label (Display ONLY, never modifies nodePath) -->
      <span
        class="tree-node-label"
        :class="{ bold: node.resourceType === 'ResourceObject' }"
        :title="sanitizedLabel"
      >
        {{ sanitizedLabel }}
      </span>

      <!-- Compact Resource Type Tag -->
      <span v-if="compactTypeTag" class="tree-type-tag" :class="typeTagClass">
        {{ compactTypeTag }}
      </span>

      <!-- Inline value for Attribute (preserve .tree-value for E2E) -->
      <span
        class="tree-value"
        v-if="node.resourceType === 'Attribute' && node.data !== undefined"
        :title="displayValue"
      >
        {{ displayValue }}
      </span>

      <!-- Right Meta Badges -->
      <span
        class="tree-badge table-rows"
        v-if="isTableType(node.resourceType) && node.rowCount !== undefined"
      >
        {{ node.rowCount }} 行
      </span>
      <span
        class="tree-badge dir-count"
        v-if="node.resourceType === 'ResourceObject' && hasVisibleChildren"
      >
        {{ visibleChildren.length }}
      </span>
      <span
        class="tree-badge"
        v-if="node.resourceType === 'Command' && node.execStatus && node.execStatus !== 'idle'"
        :class="'cmd-' + cmdStatusClass"
      >
        {{ node.execStatus }}
      </span>
    </div>

    <!-- Children -->
    <ul class="tree-children" role="group" v-if="hasVisibleChildren" :class="{ expanded: expanded }">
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
import { sanitizeDisplayText } from '@/utils/displayFormatters'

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

// Preserve raw backend path untouched
const nodePath = computed(() =>
  props.parentPath
    ? props.parentPath + '/' + props.node.resourceName
    : '/' + props.node.resourceName
)

const sanitizedLabel = computed(() => sanitizeDisplayText(props.node.resourceName))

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

const TABLE_TYPES = new Set(['DataTable', 'AppendOnlyDataTable', 'StatusDataTable'])
function isTableType(type: string): boolean {
  return TABLE_TYPES.has(type)
}

const compactTypeTag = computed(() => {
  const t = props.node.resourceType
  if (t === 'Attribute') return props.node.readOnly === false ? '[可写属性]' : '[只读属性]'
  if (isTableType(t)) return '[数据表]'
  if (t === 'Command') return '[施测指令]'
  return ''
})

const typeTagClass = computed(() => {
  const t = props.node.resourceType
  if (t === 'Attribute') return props.node.readOnly === false ? 'tag-attr-rw' : 'tag-attr-ro'
  if (isTableType(t)) return 'tag-table'
  if (t === 'Command') return 'tag-cmd'
  return ''
})

const displayValue = computed(() => {
  const raw = sanitizeDisplayText(unwrapVariant(props.node.data ?? null))
  return raw.length > 40 ? raw.substring(0, 37) + '...' : raw
})

const iconColor = computed(() => {
  switch (props.node.resourceType) {
    case 'ResourceObject':
      return 'var(--type-resourceobject)'
    case 'Attribute':
      return 'var(--type-attribute)'
    case 'DataTable':
    case 'AppendOnlyDataTable':
    case 'StatusDataTable':
      return 'var(--type-datatable)'
    case 'Command':
      return 'var(--type-command)'
    case 'RefNode':
      return 'var(--type-refnode)'
    default:
      return 'var(--text-dim)'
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

function handleRowKeyDown(ev: KeyboardEvent) {
  if (ev.key === 'Enter' || ev.key === ' ') {
    ev.preventDefault()
    ev.stopPropagation()
    handleClick()
    if (props.node.resourceType === 'ResourceObject' && hasVisibleChildren.value && ev.key === 'Enter') {
      toggleExpand()
    }
  } else if (ev.key === 'ArrowRight' && hasVisibleChildren.value && !expanded.value) {
    ev.preventDefault()
    ev.stopPropagation()
    expanded.value = true
  } else if (ev.key === 'ArrowLeft' && hasVisibleChildren.value && expanded.value) {
    ev.preventDefault()
    ev.stopPropagation()
    expanded.value = false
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
  margin: 0;
}

.tree-node-row {
  display: flex;
  align-items: center;
  height: 28px;
  padding-right: 6px;
  border-radius: var(--radius-sm);
  gap: 4px;
  cursor: pointer;
  user-select: none;
  color: var(--text-primary);
}

.tree-node-row:hover {
  background: var(--bg-hover);
}

.tree-node-row.selected {
  background: var(--bg-selected);
  outline: 1px solid #93C5FD;
  outline-offset: -1px;
}

.tree-toggle {
  position: relative;
  width: 18px;
  height: 22px;
  margin-left: -2px;
  display: inline-flex;
  align-items: center;
  justify-content: center;
  color: var(--text-dim);
  cursor: pointer;
  flex-shrink: 0;
  border-radius: 3px;
  transition: transform 0.15s ease, color 0.15s ease, background-color 0.15s ease;
}

.tree-toggle:hover {
  color: var(--accent);
  background: rgba(29, 111, 226, 0.08);
}

.tree-toggle.expanded {
  transform: rotate(90deg);
}

.tree-toggle.empty {
  visibility: hidden;
}

.tree-node-icon {
  flex-shrink: 0;
  width: 15px;
  display: flex;
  align-items: center;
  justify-content: center;
}

.tree-node-label {
  font-size: 12.5px;
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: nowrap;
  color: var(--text-primary);
}

.tree-node-label.bold {
  font-weight: 600;
  color: var(--text-bright);
}

.tree-type-tag {
  font-size: 10px;
  font-weight: 600;
  padding: 0 4px;
  border-radius: 3px;
  flex-shrink: 0;
  line-height: 16px;
}

.tree-type-tag.tag-attr-ro {
  color: #B45309;
  background: #FEF3C7;
}

.tree-type-tag.tag-attr-rw {
  color: #0369A1;
  background: #E0F2FE;
}

.tree-type-tag.tag-table {
  color: #1D6FE2;
  background: #EFF6FF;
}

.tree-type-tag.tag-cmd {
  color: #15803D;
  background: #F0FDF4;
}

.tree-value {
  font-family: var(--font-mono);
  font-size: 11.5px;
  font-weight: 600;
  color: #B45309;
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: nowrap;
  margin-left: auto;
  max-width: 115px;
}

.tree-badge {
  font-size: 10.5px;
  color: var(--text-dim);
  margin-left: auto;
  flex-shrink: 0;
  white-space: nowrap;
}

.tree-badge.dir-count {
  background: #F1F5F9;
  color: #64748B;
  padding: 0 6px;
  border-radius: 999px;
  font-family: var(--font-mono);
}

.tree-badge.table-rows {
  background: #EFF6FF;
  color: #1D6FE2;
  padding: 0 6px;
  border-radius: 999px;
  font-weight: 600;
}

.tree-badge.cmd-idle {
  color: var(--text-dim);
}

.tree-badge.cmd-success {
  color: var(--color-online);
  font-weight: 600;
}

.tree-badge.cmd-error {
  color: var(--color-offline);
  font-weight: 600;
}

.tree-badge.cmd-running {
  color: var(--accent);
  font-weight: 600;
}

.tree-badge.cmd-pending {
  color: var(--color-unknown);
  font-weight: 600;
}

.tree-children {
  display: none;
  padding: 0;
  margin: 0;
}

.tree-children.expanded {
  display: block;
}
</style>
