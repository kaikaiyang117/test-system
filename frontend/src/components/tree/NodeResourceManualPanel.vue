<template>
  <aside class="resource-dock">
    <div class="dock-hdr">
      <strong>节点资源树与手动操作</strong>
      <div class="dock-hdr-btns">
        <button class="dk-btn" @click="showHistory = true">耗时记录</button>
        <button class="dk-btn" @click="store.loadResourceTree(true)">刷新</button>
      </div>
    </div>

    <!-- Node Selector -->
    <div class="node-picker">
      <select v-model="pickedNode" @change="onPickNode" class="node-select">
        <option value="ALL">全局汇总资源树 (8 个受控节点)</option>
        <option v-for="n in store.nodes" :key="n.name" :value="n.name">
          {{ n.online ? '●' : '○' }} {{ n.name }} ({{ n.ip }})
        </option>
      </select>
    </div>

    <!-- Recursive Resource Tree -->
    <div class="tree-scroll">
      <ul class="tree-root" v-if="store.currentTree">
        <RecursiveTreeNode
          :node="store.currentTree"
          :depth="0"
          :selected-path="store.selectedTreePath"
          parent-path=""
          @select="onSelectNode"
          @open-datatable="onOpenTable"
        />
      </ul>
      <div v-else class="tree-empty">正在加载资源树...</div>
    </div>

    <!-- Bottom Manual Command & Path Inspector -->
    <div class="manual-box" v-if="store.selectedTreeNode">
      <div class="mb-path-row">
        <span class="mb-type" :class="store.selectedTreeNode.resourceType">
          {{ store.selectedTreeNode.resourceType }}
        </span>
        <input readonly :value="store.selectedTreePath" class="mb-path-input" />
        <button class="dk-btn" @click="copyPath">复制</button>
        <button class="dk-btn" @click="insertToEditor">入脚本</button>
      </div>

      <!-- Command Execution Form Forwarded Through Center -->
      <template v-if="store.selectedTreeNode.resourceType === 'Command'">
        <div class="cmd-desc" v-if="store.selectedTreeNode.description">
          {{ store.selectedTreeNode.description }}
        </div>
        <div class="cmd-params" v-if="paramSpecs.length > 0">
          <div v-for="p in paramSpecs" :key="p.name" class="param-field">
            <label :title="p.description || p.name">{{ p.name }} <em>({{ p.type }})</em></label>
            <input v-model="cmdArgs[p.name]" :placeholder="String(p.default ?? '')" />
          </div>
        </div>
        <button
          class="exec-cmd-btn"
          :disabled="cmdBusy"
          @click="executeManualCommand"
        >
          {{ cmdBusy ? '中心转发执行中...' : '经中心控制节点转发执行' }}
        </button>
        <div v-if="cmdFeedback" class="cmd-feedback" :class="{ ok: cmdOk, err: !cmdOk }">
          {{ cmdFeedback }}
        </div>
      </template>

      <!-- Attribute Preview -->
      <template v-else-if="store.selectedTreeNode.resourceType === 'Attribute'">
        <div class="attr-preview">
          <span>当前实时值:</span>
          <strong class="mono">{{ store.selectedTreeNode.data?.value }}</strong>
        </div>
      </template>

      <!-- DataTable Quick Open -->
      <template v-else-if="store.selectedTreeNode.resourceType === 'DataTable'">
        <button class="exec-cmd-btn" @click="onOpenTable(store.selectedTreeNode)">
          打开数据表视图 ({{ store.selectedTreeNode.rowCount ?? 0 }} 行)
        </button>
      </template>
    </div>

    <!-- Modals -->
    <DataTableSheet
      :visible="sheetVisible"
      :title="sheetTitle"
      :table-type="sheetType"
      :columns="sheetColumns"
      :rows="sheetRows"
      @close="sheetVisible = false"
    />

    <CallHistoryModal
      :visible="showHistory"
      :node-filter="pickedNode"
      @close="showHistory = false"
    />
  </aside>
</template>

<script setup lang="ts">
import { ref, computed, watch } from 'vue'
import { useTestPlatformStore } from '@/stores/testPlatform'
import type { TreeNode, CommandParamSpec, ResourceNodeType, VariantValue } from '@/types/tree'
import { forwardManualCommand } from '@/services/centerApi'
import RecursiveTreeNode from './RecursiveTreeNode.vue'
import DataTableSheet from './DataTableSheet.vue'
import CallHistoryModal from './CallHistoryModal.vue'

const store = useTestPlatformStore()
const pickedNode = ref(store.selectedNodeName)
const showHistory = ref(false)

const cmdArgs = ref<Record<string, string>>({})
const cmdBusy = ref(false)
const cmdOk = ref(true)
const cmdFeedback = ref('')

// DataTable modal state
const sheetVisible = ref(false)
const sheetTitle = ref('')
const sheetType = ref<ResourceNodeType>('DataTable')
const sheetColumns = ref<string[]>([])
const sheetRows = ref<Record<string, VariantValue>[]>([])

watch(() => store.selectedNodeName, (v) => {
  pickedNode.value = v
})

const paramSpecs = computed<CommandParamSpec[]>(() => {
  const n = store.selectedTreeNode
  if (!n || n.resourceType !== 'Command') return []
  if (n.paramDefs && n.paramDefs.length > 0) return n.paramDefs
  if (n.params) {
    return Object.entries(n.params).map(([name, type]) => ({ name, type, default: '' }))
  }
  return []
})

watch(() => store.selectedTreeNode, (n) => {
  cmdFeedback.value = ''
  const init: Record<string, string> = {}
  if (n?.resourceType === 'Command') {
    for (const p of paramSpecs.value) {
      init[p.name] = p.default !== null && p.default !== undefined ? String(p.default) : ''
    }
  }
  cmdArgs.value = init
})

async function onPickNode() {
  await store.selectNode(pickedNode.value, true)
}

function onSelectNode(node: TreeNode, path: string) {
  store.selectResourceItem(node, path)
}

function onOpenTable(node: TreeNode) {
  sheetTitle.value = node.path || node.resourceName
  sheetType.value = node.resourceType
  sheetColumns.value = node.columns ? Object.keys(node.columns) : []
  sheetRows.value = node.rows || []
  sheetVisible.value = true
}

function copyPath() {
  if (store.selectedTreePath) {
    navigator.clipboard?.writeText(store.selectedTreePath).catch(() => {})
    store.statusBanner = `已复制资源路径: ${store.selectedTreePath}`
  }
}

function insertToEditor() {
  if (!store.selectedTreePath || !store.selectedTreeNode) return
  const owner = store.selectedTreeNode.platform || (pickedNode.value !== 'ALL' ? pickedNode.value : '1号无人艇')
  if (store.selectedTreeNode.resourceType === 'Command') {
    store.appendDslSnippet(`  步骤 S_CMD [${owner}] 调用 ${store.selectedTreePath} {}`)
  } else {
    store.appendDslSnippet(`  步骤 S_CHK [${owner}] 断言 ${store.selectedTreePath} == 1 限时 5000ms`)
  }
}

async function executeManualCommand() {
  if (!store.selectedTreeNode || !store.selectedTreePath) return
  cmdBusy.value = true
  cmdFeedback.value = ''
  try {
    const typedArgs: Record<string, any> = {}
    for (const p of paramSpecs.value) {
      const raw = cmdArgs.value[p.name] ?? ''
      if (p.type === 'Int') typedArgs[p.name] = parseInt(raw || '0', 10)
      else if (p.type === 'Double') typedArgs[p.name] = parseFloat(raw || '0')
      else if (p.type === 'Bool') typedArgs[p.name] = raw === 'true' || raw === '1'
      else typedArgs[p.name] = raw
    }

    const owner = store.selectedTreeNode.platform || (pickedNode.value !== 'ALL' ? pickedNode.value : '')
    const res = await forwardManualCommand(store.centerHost, owner, store.selectedTreePath, typedArgs)
    cmdOk.value = Boolean(res.ok)
    const dur = res.duration_ms !== undefined ? ` (${Number(res.duration_ms).toFixed(2)} ms)` : ''
    cmdFeedback.value = `${res.ok ? '✓' : '✗'} ${res.message || ''}${dur}`
    await store.loadResourceTree(false)
  } catch (err: any) {
    cmdOk.value = false
    cmdFeedback.value = `✗ 请求失败: ${err.message}`
  } finally {
    cmdBusy.value = false
  }
}
</script>

<style scoped>
.resource-dock {
  width: 370px;
  background: var(--bg-panel);
  border-left: 1px solid var(--border-light);
  display: flex;
  flex-direction: column;
  flex-shrink: 0;
}

.dock-hdr {
  padding: 8px 12px;
  background: var(--bg-secondary);
  border-bottom: 1px solid var(--border);
  display: flex;
  justify-content: space-between;
  align-items: center;
  font-size: 13px;
  color: var(--text-bright);
}

.dock-hdr-btns { display: flex; gap: 5px; }

.dk-btn {
  padding: 2px 8px;
  font-size: 11px;
  background: var(--bg-primary);
  border: 1px solid var(--border-light);
  color: var(--text-primary);
  border-radius: 3px;
  cursor: pointer;
}
.dk-btn:hover { border-color: var(--accent); color: var(--text-bright); }

.node-picker {
  padding: 7px 10px;
  border-bottom: 1px solid var(--border);
}

.node-select {
  width: 100%;
  height: 28px;
  background: var(--bg-input);
  border: 1px solid var(--border-light);
  color: var(--text-bright);
  border-radius: var(--radius-sm);
  padding: 0 8px;
  font-size: 12px;
}

.tree-scroll {
  flex: 1;
  overflow: auto;
  padding: 6px;
}

.tree-root {
  list-style: none;
  padding: 0;
}

.tree-empty {
  padding: 32px;
  text-align: center;
  color: var(--text-dim);
  font-size: 12.5px;
}

.manual-box {
  border-top: 1px solid var(--border-light);
  background: var(--bg-secondary);
  padding: 9px 10px;
  display: flex;
  flex-direction: column;
  gap: 7px;
  max-height: 270px;
  overflow-y: auto;
}

.mb-path-row {
  display: flex;
  align-items: center;
  gap: 5px;
}

.mb-type {
  font-size: 10.5px;
  padding: 1px 6px;
  border-radius: 3px;
  background: var(--bg-primary);
  font-weight: 700;
}
.mb-type.Command { color: var(--type-command); }
.mb-type.Attribute { color: var(--type-attribute); }
.mb-type.DataTable { color: var(--type-datatable); }

.mb-path-input {
  flex: 1;
  min-width: 0;
  height: 24px;
  background: var(--bg-input);
  border: 1px solid var(--border);
  color: var(--text-secondary);
  font-family: var(--font-mono);
  font-size: 11px;
  padding: 0 6px;
}

.cmd-desc {
  font-size: 11.5px;
  color: var(--text-dim);
}

.cmd-params {
  display: flex;
  flex-direction: column;
  gap: 5px;
}

.param-field {
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 8px;
  font-size: 11.5px;
}

.param-field label {
  color: var(--text-secondary);
  white-space: nowrap;
}

.param-field em {
  color: var(--text-dim);
  font-style: normal;
  font-size: 10.5px;
}

.param-field input {
  width: 185px;
  height: 24px;
  background: var(--bg-input);
  border: 1px solid var(--border-light);
  color: var(--text-bright);
  padding: 0 6px;
  font-family: var(--font-mono);
  font-size: 11.5px;
  border-radius: 2px;
}

.exec-cmd-btn {
  height: 30px;
  background: rgba(0, 204, 102, 0.2);
  border: 1px solid #00CC66;
  color: #58FF9A;
  font-weight: 700;
  font-size: 12px;
  border-radius: var(--radius-sm);
  cursor: pointer;
}
.exec-cmd-btn:hover:not(:disabled) {
  background: rgba(0, 204, 102, 0.32);
}

.cmd-feedback {
  font-size: 11.5px;
  font-family: var(--font-mono);
  padding: 4px 6px;
  border-radius: 3px;
  word-break: break-all;
}
.cmd-feedback.ok { background: rgba(0, 204, 102, 0.12); color: var(--color-online); }
.cmd-feedback.err { background: rgba(204, 51, 51, 0.18); color: #FF8080; }

.attr-preview {
  display: flex;
  justify-content: space-between;
  font-size: 12px;
  padding: 4px 2px;
}
.mono { font-family: var(--font-mono); color: var(--type-attribute); }
</style>
