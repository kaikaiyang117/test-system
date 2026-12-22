<template>
  <Teleport to="body">
    <div class="modal-backdrop" v-if="visible" @click.self="$emit('close')">
      <div class="modal-panel">
        <div class="modal-header">
          <div class="modal-header-left">
            <h3 class="modal-title">命令执行与耗时记录</h3>
            <span class="modal-platform-badge">{{ nodeFilter || '全部节点' }}</span>
            <span class="modal-count">{{ records.length }} 条</span>
          </div>
          <div class="modal-header-right">
            <button class="modal-btn" @click="loadHistory">刷新</button>
            <button class="modal-btn" @click="$emit('close')">关闭</button>
          </div>
        </div>

        <div class="modal-body">
          <div v-if="loading" class="modal-empty">正在从中心控制节点加载记录...</div>
          <div v-else-if="records.length === 0" class="modal-empty">暂无命令调用记录</div>
          <table v-else class="hist-table">
            <thead>
              <tr>
                <th>时间</th>
                <th>受控节点</th>
                <th>命令路径</th>
                <th>耗时 (ms)</th>
                <th>状态与输出摘要</th>
              </tr>
            </thead>
            <tbody>
              <tr v-for="(r, idx) in records" :key="idx">
                <td class="mono">{{ fmtTime(r.timestamp) }}</td>
                <td>{{ r.node_name || r.agentName }}</td>
                <td class="mono">{{ r.resource_path || r.agentPath }}</td>
                <td class="mono">{{ (r.duration_ms ?? 0).toFixed(2) }}</td>
                <td :class="r.success ? 'ok' : 'fail'">
                  {{ r.success ? '✓ ' : '✗ ' }}{{ r.message || '' }}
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

const props = defineProps<{
  visible: boolean
  nodeFilter: string
}>()

defineEmits<{ close: [] }>()

const store = useTestPlatformStore()
const loading = ref(false)
const records = ref<CallHistoryRecord[]>([])

async function loadHistory() {
  loading.value = true
  try {
    const filter = props.nodeFilter === 'ALL' ? '' : props.nodeFilter
    records.value = await fetchCommandHistory(store.centerHost, filter, 100)
  } finally {
    loading.value = false
  }
}

watch(() => props.visible, (v) => {
  if (v) loadHistory()
})

function fmtTime(ms: number): string {
  if (!ms) return '-'
  return new Date(ms).toLocaleTimeString('zh-CN', { hour12: false })
}
</script>

<style scoped>
.modal-backdrop {
  position: fixed;
  inset: 0;
  background: rgba(0, 10, 28, 0.76);
  display: flex;
  align-items: center;
  justify-content: center;
  z-index: 1000;
}
.modal-panel {
  width: 860px;
  max-width: 92vw;
  height: 540px;
  background: var(--bg-panel);
  border: 1px solid var(--border-light);
  border-radius: var(--radius-lg);
  display: flex;
  flex-direction: column;
}
.modal-header {
  padding: 10px 14px;
  background: var(--bg-secondary);
  border-bottom: 1px solid var(--border);
  display: flex;
  justify-content: space-between;
  align-items: center;
}
.modal-header-left, .modal-header-right { display: flex; align-items: center; gap: 8px; }
.modal-title { font-size: 14px; color: var(--text-bright); }
.modal-platform-badge {
  font-size: 11px;
  padding: 2px 8px;
  border-radius: 10px;
  background: rgba(77, 202, 210, 0.15);
  color: var(--accent);
}
.modal-count { font-size: 12px; color: var(--text-dim); }
.modal-btn {
  padding: 4px 10px;
  font-size: 12px;
  background: var(--bg-primary);
  border: 1px solid var(--border-light);
  color: var(--text-primary);
  border-radius: var(--radius-sm);
  cursor: pointer;
}
.modal-body { flex: 1; overflow: auto; }
.modal-empty { padding: 40px; text-align: center; color: var(--text-dim); }
.hist-table { width: 100%; border-collapse: collapse; font-size: 12px; }
.hist-table th {
  position: sticky;
  top: 0;
  background: var(--bg-grid-header);
  color: var(--text-bright);
  text-align: left;
  padding: 6px 10px;
}
.hist-table td { padding: 5px 10px; border-bottom: 1px solid var(--border); }
.mono { font-family: var(--font-mono); font-size: 11.5px; }
.ok { color: var(--color-online); }
.fail { color: #FF7070; }
</style>
