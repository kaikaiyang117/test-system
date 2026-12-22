<template>
  <Teleport to="body">
    <div class="sheet-overlay" v-if="visible" @click.self="$emit('close')">
      <div class="sheet-panel" :class="{ 'sheet-open': visible }">
        <div class="sheet-header">
          <div class="sheet-header-left">
            <svg v-if="tableType === 'AppendOnlyDataTable'" viewBox="0 0 24 24" width="16" height="16" fill="none" stroke="currentColor" stroke-width="2">
              <rect x="3" y="4" width="18" height="16" rx="2"/>
              <line x1="3" y1="10" x2="21" y2="10"/>
              <line x1="9" y1="20" x2="9" y2="10"/>
              <line x1="16" y1="14" x2="16" y2="18"/>
              <line x1="14" y1="16" x2="18" y2="16"/>
            </svg>
            <svg v-else-if="tableType === 'StatusDataTable'" viewBox="0 0 24 24" width="16" height="16" fill="none" stroke="currentColor" stroke-width="2">
              <rect x="3" y="4" width="18" height="16" rx="2"/>
              <line x1="3" y1="10" x2="21" y2="10"/>
              <line x1="9" y1="20" x2="9" y2="10"/>
              <path d="m14 16 2 2 4-5"/>
            </svg>
            <svg v-else viewBox="0 0 24 24" width="16" height="16" fill="none" stroke="currentColor" stroke-width="2">
              <rect x="3" y="3" width="18" height="18" rx="2"/>
              <line x1="3" y1="9" x2="21" y2="9"/>
              <line x1="9" y1="21" x2="9" y2="9"/>
            </svg>
            <h3 class="sheet-title">{{ title }}</h3>
            <span class="sheet-type">{{ tableTypeLabel }}</span>
            <span class="sheet-badge">{{ rows.length }} rows</span>
          </div>
          <button class="sheet-close" @click="$emit('close')">
            <svg viewBox="0 0 24 24" width="16" height="16" fill="none" stroke="currentColor" stroke-width="2">
              <line x1="18" y1="6" x2="6" y2="18"/><line x1="6" y1="6" x2="18" y2="18"/>
            </svg>
          </button>
        </div>

        <div class="sheet-toolbar">
          <div class="dt-search-box">
            <svg viewBox="0 0 24 24" width="12" height="12" fill="none" stroke="currentColor" stroke-width="2">
              <circle cx="11" cy="11" r="8"/><line x1="21" y1="21" x2="16.65" y2="16.65"/>
            </svg>
            <input type="text" v-model="filterText" placeholder="搜索..." class="dt-search-input"/>
            <button v-if="filterText" class="dt-search-clear" @click="filterText = ''">
              <svg viewBox="0 0 24 24" width="10" height="10" fill="none" stroke="currentColor" stroke-width="2">
                <line x1="18" y1="6" x2="6" y2="18"/><line x1="6" y1="6" x2="18" y2="18"/>
              </svg>
            </button>
          </div>
          <span class="dt-filter-count" v-if="filterText">{{ filteredRows.length }} / {{ rows.length }}</span>
        </div>

        <div class="sheet-scroll" ref="scrollRef">
          <table class="dt-grid" v-if="filteredRows.length > 0">
            <thead>
              <tr>
                <th v-for="col in columns" :key="col" @click="toggleSort(col)" class="dt-sortable">
                  {{ col }}
                  <span v-if="sortColumn === col" class="dt-sorted">{{ sortDir === 'asc' ? '▲' : '▼' }}</span>
                </th>
              </tr>
            </thead>
            <tbody>
              <tr v-for="(row, i) in sortedRows" :key="i" :class="{ 'dt-row-alt': i % 2 === 1 }">
                <td v-for="col in columns" :key="col">
                  <span v-html="highlightMatch(getCellValue(row, col))"></span>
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

const props = defineProps<{
  visible: boolean
  title: string
  tableType?: ResourceNodeType
  columns: string[]
  rows: Record<string, VariantValue>[]
}>()

defineEmits<{ close: [] }>()

const filterText = ref('')
const sortColumn = ref('')
const sortDir = ref<'asc' | 'desc'>('asc')
const scrollRef = ref<HTMLDivElement>()

const tableTypeLabel = computed(() => {
  switch (props.tableType) {
    case 'AppendOnlyDataTable': return 'AppendOnlyDataTable'
    case 'StatusDataTable': return 'StatusDataTable'
    case 'DataTable': return 'DataTable'
    default: return 'DataTable'
  }
})

const filteredRows = computed(() => {
  const q = filterText.value.toLowerCase().trim()
  if (!q) return props.rows
  return props.rows.filter(row =>
    props.columns.some(col => {
      const val = getCellValue(row, col).toLowerCase()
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
    const na = parseFloat(va), nb = parseFloat(vb)
    if (!isNaN(na) && !isNaN(nb)) {
      return sortDir.value === 'asc' ? na - nb : nb - na
    }
    return sortDir.value === 'asc' ? va.localeCompare(vb) : vb.localeCompare(va)
  })
  return rows
})

function getCellValue(row: Record<string, any>, col: string): string {
  const val = row[col]
  if (val && typeof val === 'object' && val.typePtr) {
    return unwrapVariant(val)
  }
  if (val === null || val === undefined) return '-'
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

watch(() => props.visible, (v) => {
  if (v) {
    filterText.value = ''
    sortColumn.value = ''
  }
})
</script>

<style scoped>
.sheet-overlay {
  position: fixed;
  inset: 0;
  background: rgba(0, 13, 26, 0.85);
  display: flex;
  align-items: stretch;
  justify-content: flex-end;
  z-index: 100;
}

.sheet-panel {
  width: 640px;
  max-width: 90vw;
  background: var(--bg-panel);
  border-left: 1px solid var(--border);
  display: flex;
  flex-direction: column;
  animation: sheetIn 0.25s ease;
}

@keyframes sheetIn {
  from { transform: translateX(100%); }
  to { transform: translateX(0); }
}

.sheet-header {
  display: flex;
  align-items: center;
  justify-content: space-between;
  padding: 12px 14px;
  background: var(--bg-secondary);
  border-bottom: 1px solid var(--border);
  flex-shrink: 0;
}

.sheet-header-left {
  display: flex;
  align-items: center;
  gap: 8px;
  color: var(--text-bright);
}

.sheet-title {
  font-size: 15px;
  font-weight: 600;
  color: var(--text-bright);
}

.sheet-type {
  font-size: 11px;
  color: var(--accent);
  background: rgba(77, 202, 210, 0.12);
  border: 1px solid rgba(77, 202, 210, 0.28);
  padding: 2px 7px;
  border-radius: var(--radius);
  font-family: var(--font-mono);
  white-space: nowrap;
}

.sheet-badge {
  font-size: 11px;
  color: var(--text-dim);
  background: var(--bg-primary);
  padding: 2px 8px;
  border-radius: var(--radius-lg);
}

.sheet-close {
  width: 30px;
  height: 30px;
  border: none;
  background: transparent;
  color: var(--text-dim);
  cursor: pointer;
  border-radius: var(--radius);
  display: flex;
  align-items: center;
  justify-content: center;
}

.sheet-close:hover {
  background: var(--bg-hover);
  color: var(--text-bright);
}

.sheet-toolbar {
  display: flex;
  align-items: center;
  gap: 8px;
  padding: 8px 14px;
  border-bottom: 1px solid var(--border);
  flex-shrink: 0;
  background: var(--bg-panel);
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
  left: 8px;
  color: var(--text-dim);
  pointer-events: none;
}

.dt-search-input {
  width: 100%;
  height: 28px;
  padding: 0 28px 0 26px;
  border: 1px solid var(--border);
  border-radius: var(--radius);
  background: var(--bg-input);
  color: var(--text-primary);
  font-family: var(--font-main);
  font-size: 12px;
  outline: none;
}

.dt-search-input:focus {
  border-color: var(--accent);
}

.dt-search-clear {
  position: absolute;
  right: 4px;
  width: 18px;
  height: 18px;
  border: none;
  background: transparent;
  color: var(--text-dim);
  cursor: pointer;
  display: flex;
  align-items: center;
  justify-content: center;
}

.dt-search-clear:hover { color: var(--accent); }

.dt-filter-count {
  font-size: 11px;
  color: var(--text-dim);
  flex-shrink: 0;
  white-space: nowrap;
}

.sheet-scroll {
  flex: 1;
  overflow: auto;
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
  padding: 6px 10px;
  text-align: left;
  border-bottom: 2px solid var(--border);
  white-space: nowrap;
}

.dt-sortable {
  cursor: pointer;
  user-select: none;
}

.dt-sortable:hover { background: var(--bg-hover); }

.dt-sorted { color: var(--accent) !important; }

.dt-grid td {
  padding: 4px 10px;
  border-bottom: 1px solid var(--border);
  color: var(--text-primary);
  white-space: nowrap;
  max-width: 280px;
  overflow: hidden;
  text-overflow: ellipsis;
}

.dt-grid tbody tr:hover td { background: var(--bg-hover); }

.dt-row-alt td { background: var(--bg-grid-row-alt); }

.dt-highlight {
  background: rgba(255, 165, 0, 0.4);
  color: var(--text-bright);
  border-radius: 1px;
}

.dt-empty {
  padding: 40px;
  text-align: center;
  color: var(--text-dim);
  font-size: 13px;
}
</style>
