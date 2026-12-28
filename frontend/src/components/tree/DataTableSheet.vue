<template>
  <Teleport to="body">
    <div
      class="sheet-overlay"
      v-if="visible"
      role="dialog"
      aria-modal="true"
      aria-labelledby="datatable-sheet-title"
      @click.self="$emit('close')"
    >
      <div class="sheet-panel" ref="sheetPanelRef" tabindex="-1" :class="{ 'sheet-open': visible }">
        <div class="sheet-header">
          <div class="sheet-header-left">
            <svg
              v-if="tableType === 'AppendOnlyDataTable'"
              viewBox="0 0 24 24"
              width="16"
              height="16"
              fill="none"
              stroke="currentColor"
              stroke-width="2"
            >
              <rect x="3" y="4" width="18" height="16" rx="2" />
              <line x1="3" y1="10" x2="21" y2="10" />
              <line x1="9" y1="20" x2="9" y2="10" />
              <line x1="16" y1="14" x2="16" y2="18" />
              <line x1="14" y1="16" x2="18" y2="16" />
            </svg>
            <svg
              v-else-if="tableType === 'StatusDataTable'"
              viewBox="0 0 24 24"
              width="16"
              height="16"
              fill="none"
              stroke="currentColor"
              stroke-width="2"
            >
              <rect x="3" y="4" width="18" height="16" rx="2" />
              <line x1="3" y1="10" x2="21" y2="10" />
              <line x1="9" y1="20" x2="9" y2="10" />
              <path d="m14 16 2 2 4-5" />
            </svg>
            <svg
              v-else
              viewBox="0 0 24 24"
              width="16"
              height="16"
              fill="none"
              stroke="currentColor"
              stroke-width="2"
            >
              <rect x="3" y="3" width="18" height="18" rx="2" />
              <line x1="3" y1="9" x2="21" y2="9" />
              <line x1="9" y1="21" x2="9" y2="9" />
            </svg>
            <h3 id="datatable-sheet-title" class="sheet-title">{{ sanitizeDisplayText(title) }}</h3>
            <span class="sheet-type">[数据表] {{ tableTypeLabel }}</span>
            <span class="sheet-badge tabular-nums">{{ rows.length }} 行</span>
          </div>
          <button type="button" class="sheet-close" @click="$emit('close')" aria-label="关闭数据表" title="关闭数据表 (Esc)">
            <svg viewBox="0 0 24 24" width="16" height="16" fill="none" stroke="currentColor" stroke-width="2">
              <line x1="18" y1="6" x2="6" y2="18" />
              <line x1="6" y1="6" x2="18" y2="18" />
            </svg>
          </button>
        </div>

        <div class="sheet-toolbar">
          <div class="dt-search-box">
            <svg viewBox="0 0 24 24" width="12" height="12" fill="none" stroke="currentColor" stroke-width="2">
              <circle cx="11" cy="11" r="8" />
              <line x1="21" y1="21" x2="16.65" y2="16.65" />
            </svg>
            <input
              type="text"
              v-model="filterText"
              placeholder="搜索表格内容..."
              aria-label="搜索表格内容"
              class="dt-search-input"
            />
            <button
              v-if="filterText"
              type="button"
              class="dt-search-clear"
              aria-label="清空搜索"
              title="清空搜索"
              @click="filterText = ''"
            >
              <svg viewBox="0 0 24 24" width="10" height="10" fill="none" stroke="currentColor" stroke-width="2">
                <line x1="18" y1="6" x2="6" y2="18" />
                <line x1="6" y1="6" x2="18" y2="18" />
              </svg>
            </button>
          </div>
          <span class="dt-filter-count" v-if="filterText">{{ filteredRows.length }} / {{ rows.length }}</span>
        </div>

        <div class="sheet-scroll" ref="scrollRef">
          <table class="dt-grid" v-if="filteredRows.length > 0">
            <thead>
              <tr>
                <th
                  v-for="col in columns"
                  :key="col"
                  tabindex="0"
                  :aria-sort="sortColumn === col ? (sortDir === 'asc' ? 'ascending' : 'descending') : 'none'"
                  @click="toggleSort(col)"
                  @keydown.enter.prevent="toggleSort(col)"
                  @keydown.space.prevent="toggleSort(col)"
                  class="dt-sortable"
                >
                  {{ sanitizeDisplayText(col) }}
                  <span v-if="sortColumn === col" class="dt-sorted" aria-hidden="true">{{ sortDir === 'asc' ? '▲' : '▼' }}</span>
                </th>
              </tr>
            </thead>
            <tbody>
              <tr v-for="(row, i) in sortedRows" :key="i" :class="{ 'dt-row-alt': i % 2 === 1 }">
                <td v-for="col in columns" :key="col">
                  <span v-html="highlightMatch(sanitizeDisplayText(getCellValue(row, col)))"></span>
                </td>
              </tr>
            </tbody>
          </table>
          <div class="dt-empty" v-else>无匹配数据</div>
        </div>
      </div>
    </div>
  </Teleport>
</template>

<script setup lang="ts">
import { ref, computed, watch } from 'vue'
import type { ResourceNodeType, VariantValue } from '@/types/tree'
import { unwrapVariant } from '@/services/variant'
import { sanitizeDisplayText } from '@/utils/displayFormatters'
import { useDismissibleLayer } from '@/utils/useDismissibleLayer'

const props = defineProps<{
  visible: boolean
  title: string
  tableType?: ResourceNodeType
  columns: string[]
  rows: Record<string, VariantValue>[]
}>()

const emit = defineEmits<{ close: [] }>()

const filterText = ref('')
const sortColumn = ref('')
const sortDir = ref<'asc' | 'desc'>('asc')
const scrollRef = ref<HTMLDivElement>()
const sheetPanelRef = ref<HTMLElement | null>(null)

useDismissibleLayer(() => props.visible, {
  onClose: () => emit('close'),
  initialFocus: () => sheetPanelRef.value
})

const tableTypeLabel = computed(() => {
  switch (props.tableType) {
    case 'AppendOnlyDataTable':
      return '追加记录表'
    case 'StatusDataTable':
      return '状态数据表'
    case 'DataTable':
      return '实时数据表'
    default:
      return '实时数据表'
  }
})

const filteredRows = computed(() => {
  const q = filterText.value.toLowerCase().trim()
  if (!q) return props.rows
  return props.rows.filter((row) =>
    props.columns.some((col) => {
      const val = sanitizeDisplayText(getCellValue(row, col)).toLowerCase()
      return val.includes(q)
    })
  )
})

const sortedRows = computed(() => {
  const rows = [...filteredRows.value]
  if (!sortColumn.value) return rows
  rows.sort((a, b) => {
    const va = unwrapVariant(a[sortColumn.value] ?? null)
    const vb = unwrapVariant(b[sortColumn.value] ?? null)
    const na = parseFloat(va),
      nb = parseFloat(vb)
    if (!isNaN(na) && !isNaN(nb)) {
      return sortDir.value === 'asc' ? na - nb : nb - na
    }
    return sortDir.value === 'asc' ? va.localeCompare(vb) : vb.localeCompare(va)
  })
  return rows
})

function getCellValue(row: Record<string, any>, col: string): string {
  const val = row[col]
  if (val === null || val === undefined) return '-'
  if (typeof val === 'object' && ('typePtr' in val || 'value' in val)) {
    const unwrapped = unwrapVariant(val)
    return unwrapped === 'null' ? '-' : unwrapped
  }
  return String(val)
}

function highlightMatch(text: string): string {
  const q = filterText.value.trim()
  if (!q) return escapeHtml(text)
  const re = new RegExp(`(${q.replace(/[.*+?^${}()|[\]\\]/g, '\\$&')})`, 'gi')
  return escapeHtml(text).replace(re, '<mark class="dt-highlight">$1</mark>')
}

function escapeHtml(s: string): string {
  return s.replace(/&/g, '&amp;').replace(/</g, '&lt;').replace(/>/g, '&gt;')
}

function toggleSort(col: string) {
  if (sortColumn.value === col) {
    sortDir.value = sortDir.value === 'asc' ? 'desc' : 'asc'
  } else {
    sortColumn.value = col
    sortDir.value = 'asc'
  }
}

watch(
  () => props.visible,
  (v) => {
    if (v) {
      filterText.value = ''
      sortColumn.value = ''
    }
  }
)
</script>

<style scoped>
.sheet-overlay {
  position: fixed;
  inset: 0;
  background: rgba(15, 23, 42, 0.38);
  display: flex;
  align-items: stretch;
  justify-content: flex-end;
  z-index: var(--z-sheet, 400);
}

.sheet-panel {
  width: 660px;
  max-width: 90vw;
  background: #FFFFFF;
  border-left: 1px solid var(--border);
  box-shadow: var(--shadow-lg);
  display: flex;
  flex-direction: column;
  animation: sheetIn 0.22s ease;
}

@keyframes sheetIn {
  from {
    transform: translateX(100%);
  }
  to {
    transform: translateX(0);
  }
}

.sheet-header {
  display: flex;
  align-items: center;
  justify-content: space-between;
  padding: 12px 16px;
  background: #F8FAFC;
  border-bottom: 1px solid var(--border);
  flex-shrink: 0;
  gap: 10px;
}

.sheet-header-left {
  display: flex;
  align-items: center;
  gap: 8px;
  color: var(--accent);
  min-width: 0;
}

.sheet-title {
  font-size: 14.5px;
  font-weight: 700;
  color: var(--text-bright);
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: nowrap;
}

.sheet-type {
  font-size: 11px;
  font-weight: 600;
  color: #1D6FE2;
  background: #EFF6FF;
  border: 1px solid #BFDBFE;
  padding: 2px 7px;
  border-radius: var(--radius-sm);
  white-space: nowrap;
  flex-shrink: 0;
}

.sheet-badge {
  font-size: 11px;
  font-weight: 600;
  color: var(--text-secondary);
  background: #F1F5F9;
  border: 1px solid var(--border);
  padding: 2px 8px;
  border-radius: 999px;
  white-space: nowrap;
  flex-shrink: 0;
}

.sheet-close {
  width: 30px;
  height: 30px;
  border: 1px solid transparent;
  background: transparent;
  color: var(--text-dim);
  cursor: pointer;
  border-radius: var(--radius);
  display: flex;
  align-items: center;
  justify-content: center;
  flex-shrink: 0;
}

.sheet-close:hover {
  background: #EFF4FA;
  color: var(--text-bright);
}

.sheet-toolbar {
  display: flex;
  align-items: center;
  gap: 8px;
  padding: 9px 16px;
  border-bottom: 1px solid var(--border);
  flex-shrink: 0;
  background: #FFFFFF;
}

.dt-search-box {
  display: flex;
  align-items: center;
  gap: 4px;
  flex: 1;
  position: relative;
}

.dt-search-box > svg {
  position: absolute;
  left: 9px;
  color: var(--text-dim);
  pointer-events: none;
}

.dt-search-input {
  width: 100%;
  height: 30px;
  padding: 0 28px 0 28px;
  border: 1px solid var(--border-light);
  border-radius: var(--radius);
  background: #FFFFFF;
  color: var(--text-primary);
  font-family: var(--font-main);
  font-size: 12.5px;
  outline: none;
}

.dt-search-input:focus {
  border-color: var(--accent);
  box-shadow: 0 0 0 2px var(--accent-glow);
}

.dt-search-clear {
  position: absolute;
  right: 3px;
  width: 24px;
  height: 24px;
  border: none;
  border-radius: 4px;
  background: transparent;
  color: var(--text-dim);
  cursor: pointer;
  display: flex;
  align-items: center;
  justify-content: center;
}

.dt-search-clear:hover {
  background: var(--bg-hover);
  color: var(--accent);
}

.dt-filter-count {
  font-size: 11.5px;
  color: var(--text-dim);
  flex-shrink: 0;
  white-space: nowrap;
}

.sheet-scroll {
  flex: 1;
  overflow: auto;
  background: #FFFFFF;
}

.dt-grid {
  width: 100%;
  border-collapse: collapse;
  font-size: 12px;
  font-family: var(--font-mono);
}

.dt-grid thead {
  position: sticky;
  top: 0;
  z-index: 1;
}

.dt-grid th {
  background: var(--bg-grid-header);
  color: var(--text-bright);
  font-weight: 600;
  padding: 7px 12px;
  text-align: left;
  border-bottom: 1px solid var(--border-light);
  white-space: nowrap;
}

.dt-sortable {
  cursor: pointer;
  user-select: none;
}

.dt-sortable:hover {
  background: var(--bg-hover);
}

.dt-sorted {
  color: var(--accent) !important;
}

.dt-grid td {
  padding: 6px 12px;
  border-bottom: 1px solid var(--border);
  color: var(--text-primary);
  white-space: nowrap;
  max-width: 280px;
  overflow: hidden;
  text-overflow: ellipsis;
}

.dt-grid tbody tr:hover td {
  background: var(--bg-hover);
}

.dt-row-alt td {
  background: var(--bg-grid-row-alt);
}

:deep(.dt-highlight) {
  background: #FEF08A;
  color: #0F172A;
  border-radius: 2px;
  padding: 0 1px;
}

.dt-empty {
  padding: 44px;
  text-align: center;
  color: var(--text-dim);
  font-size: 13px;
}
</style>
