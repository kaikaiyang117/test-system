<template>
  <Teleport to="body">
    <div
      class="modal-backdrop"
      v-if="visible"
      role="dialog"
      aria-modal="true"
      aria-labelledby="call-history-modal-title"
      @click.self="$emit('close')"
    >
      <div class="modal-panel" ref="modalPanelRef" tabindex="-1">
        <div class="modal-header">
          <div class="modal-header-left">
            <h3 id="call-history-modal-title" class="modal-title">施测指令执行与耗时记录</h3>
            <span class="modal-platform-badge">
              {{ nodeFilter === 'ALL' || !nodeFilter ? '全部节点' : nodeFilter }}
            </span>
            <span class="modal-count tabular-nums">{{ records.length }} 条</span>
          </div>
          <div class="modal-header-right">
            <button type="button" class="modal-btn" @click="loadHistory">刷新</button>
            <button type="button" class="modal-btn" @click="$emit('close')" title="关闭 (Esc)">关闭</button>
          </div>
        </div>

        <div class="modal-body">
          <div v-if="loading" class="modal-empty">正在从中心编排控制端加载记录...</div>
          <div v-else-if="records.length === 0" class="modal-empty">暂无施测指令调用记录</div>
          <table v-else class="hist-table">
            <thead>
              <tr>
                <th>时间</th>
                <th>受控节点</th>
                <th>施测资源路径</th>
                <th>耗时 (ms)</th>
                <th>状态与输出摘要</th>
              </tr>
            </thead>
            <tbody>
              <tr v-for="(r, idx) in records" :key="idx">
                <td class="mono">{{ fmtTime(r.timestamp) }}</td>
                <td class="node-col">{{ r.node_name || r.agentName }}</td>
                <td class="mono">{{ sanitizeDisplayText(r.resource_path || r.agentPath) }}</td>
                <td class="mono">{{ (r.duration_ms ?? 0).toFixed(2) }}</td>
                <td :class="r.success ? 'ok' : 'fail'">
                  {{ r.success ? '✓ ' : '✗ ' }}{{ sanitizeDisplayText(r.message || '') }}
                </td>
              </tr>
            </tbody>
          </table>
        </div>
      </div>
    </div>
  </Teleport>
</template>

<script setup lang="ts">
import { ref, watch } from 'vue'
import type { CallHistoryRecord } from '@/types/tree'
import { fetchCommandHistory } from '@/services/centerApi'
import { useTestPlatformStore } from '@/stores/testPlatform'
import { sanitizeDisplayText } from '@/utils/displayFormatters'
import { useDismissibleLayer } from '@/utils/useDismissibleLayer'

const props = defineProps<{
  visible: boolean
  nodeFilter: string
}>()

const emit = defineEmits<{ close: [] }>()

const store = useTestPlatformStore()
const loading = ref(false)
const records = ref<CallHistoryRecord[]>([])
const modalPanelRef = ref<HTMLElement | null>(null)

useDismissibleLayer(() => props.visible, {
  onClose: () => emit('close'),
  initialFocus: () => modalPanelRef.value
})

async function loadHistory() {
  loading.value = true
  try {
    const filter = props.nodeFilter === 'ALL' ? '' : props.nodeFilter
    records.value = await fetchCommandHistory(store.centerHost, filter, 100)
  } finally {
    loading.value = false
  }
}

watch(
  () => props.visible,
  (v) => {
    if (v) loadHistory()
  }
)

function fmtTime(ms: number): string {
  if (!ms) return '-'
  return new Date(ms).toLocaleTimeString('zh-CN', { hour12: false })
}
</script>

<style scoped>
.modal-backdrop {
  position: fixed;
  inset: 0;
  background: rgba(15, 23, 42, 0.38);
  display: flex;
  align-items: center;
  justify-content: center;
  z-index: var(--z-modal, 1000);
}

.modal-panel {
  width: 880px;
  max-width: 92vw;
  height: 540px;
  background: #FFFFFF;
  border: 1px solid var(--border);
  border-radius: var(--radius-lg);
  box-shadow: var(--shadow-lg);
  display: flex;
  flex-direction: column;
  overflow: hidden;
}

.modal-header {
  padding: 11px 16px;
  background: #F8FAFC;
  border-bottom: 1px solid var(--border);
  display: flex;
  justify-content: space-between;
  align-items: center;
}

.modal-header-left,
.modal-header-right {
  display: flex;
  align-items: center;
  gap: 8px;
}

.modal-title {
  font-size: 14.5px;
  font-weight: 700;
  color: var(--text-bright);
}

.modal-platform-badge {
  font-size: 11.5px;
  font-weight: 600;
  padding: 2px 9px;
  border-radius: 999px;
  background: #EFF6FF;
  color: #1D6FE2;
  border: 1px solid #BFDBFE;
}

.modal-count {
  font-size: 12px;
  color: var(--text-dim);
}

.modal-btn {
  padding: 4px 11px;
  font-size: 12px;
  font-weight: 500;
  background: #FFFFFF;
  border: 1px solid var(--border-light);
  color: var(--text-primary);
  border-radius: var(--radius-sm);
  cursor: pointer;
  transition: all 0.15s ease;
}

.modal-btn:hover {
  border-color: var(--accent);
  color: var(--accent);
  background: #EFF6FF;
}

.modal-body {
  flex: 1;
  overflow: auto;
  background: #FFFFFF;
}

.modal-empty {
  padding: 44px;
  text-align: center;
  color: var(--text-dim);
  font-size: 13px;
}

.hist-table {
  width: 100%;
  border-collapse: collapse;
  font-size: 12px;
}

.hist-table th {
  position: sticky;
  top: 0;
  background: var(--bg-grid-header);
  color: var(--text-bright);
  font-weight: 600;
  text-align: left;
  padding: 7px 12px;
  border-bottom: 1px solid var(--border-light);
  z-index: 1;
}

.hist-table td {
  padding: 6px 12px;
  border-bottom: 1px solid var(--border);
  color: var(--text-primary);
}

.hist-table tbody tr:nth-child(even) td {
  background: var(--bg-grid-row-alt);
}

.hist-table tbody tr:hover td {
  background: var(--bg-hover);
}

.node-col {
  font-weight: 600;
  color: var(--text-bright);
  white-space: nowrap;
}

.mono {
  font-family: var(--font-mono);
  font-size: 11.5px;
}

.ok {
  color: var(--color-online);
  font-weight: 500;
}

.fail {
  color: var(--color-offline);
  font-weight: 500;
}
</style>
