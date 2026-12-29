<template>
  <aside ref="dockRef" class="resource-dock">
    <div class="dock-hdr">
      <strong>节点资源</strong>
      <div class="dock-hdr-btns">
        <button class="dk-btn" @click="showHistory = true" title="查看中心端指令转发耗时记录">记录</button>
        <button class="dk-btn" @click="store.loadResourceTree(true)" title="强制刷新当前节点资源树">刷新</button>
        <button class="dk-btn" @click="store.showRightTree = false" title="收起右侧资源检视器">✕</button>
      </div>
    </div>

    <!-- Node Selector -->
    <div class="node-picker">
      <select v-model="pickedNode" @change="onPickNode" class="node-select" aria-label="切换资源树目标受控节点">
        <option value="ALL">全部节点 ({{ store.nodes.length }})</option>
        <option v-for="n in store.nodes" :key="n.name" :value="n.name">
          {{ n.online ? '●' : '○' }} {{ n.name }} ({{ n.ip }})
        </option>
      </select>
    </div>

    <!-- Dual-Directory Filter & Instant Keyword Search -->
    <div class="tree-filter-bar">
      <div class="domain-pills" role="tablist" aria-label="双目录资源域筛选">
        <button
          type="button"
          class="dom-pill"
          :class="{ active: domainFilter === 'all' }"
          @click="domainFilter = 'all'"
        >
          全部
        </button>
        <button
          type="button"
          class="dom-pill sut"
          :class="{ active: domainFilter === 'sut' }"
          @click="domainFilter = 'sut'"
          title="仅显示只读 /被测软件 状态观测目录"
        >
          状态数据
        </button>
        <button
          type="button"
          class="dom-pill station"
          :class="{ active: domainFilter === 'station' }"
          @click="domainFilter = 'station'"
          title="仅显示受控 /测试站组件 激励与故障控制目录"
        >
          控制指令
        </button>
      </div>
      <div class="tree-search-wrap">
        <input
          v-model.trim="treeKeyword"
          type="text"
          class="tree-search-input"
          placeholder="搜索状态属性、数据表或指令…"
        />
        <button
          v-if="treeKeyword"
          type="button"
          class="tree-search-clear"
          @click="treeKeyword = ''"
          title="清空搜索"
        >
          ×
        </button>
      </div>
    </div>

    <!-- Recursive Resource Tree -->
    <div class="tree-scroll">
      <ul class="tree-root" role="tree" aria-label="节点资源树" v-if="filteredTree">
        <RecursiveTreeNode
          :node="filteredTree"
          :depth="0"
          :selected-path="store.selectedTreePath"
          parent-path=""
          @select="onSelectNode"
          @open-datatable="onOpenTable"
        />
      </ul>
      <div v-else class="tree-empty">
        {{ store.currentTree ? '无匹配的资源节点' : '正在加载节点资源树...' }}
      </div>
    </div>

    <!-- Bottom Manual Command & Path Inspector (Resizable Height) -->
    <PaneSplitter
      v-if="store.selectedTreeNode"
      direction="horizontal"
      title="上下拖拽调节节点资源树与下方施测详情面板的高度比例（双击恢复默认）"
      @drag-start="onManualSplitStart"
      @drag-move="onManualSplitMove"
      @reset="resetManualBoxHeight"
    />
    <div
      class="manual-box"
      v-if="store.selectedTreeNode"
      :style="{ height: effectiveManualBoxHeight + 'px' }"
    >
      <div class="mb-path-row">
        <span class="mb-type" :class="typeBadgeClass(store.selectedTreeNode)">
          {{ formatCompactTypeTag(store.selectedTreeNode) }}
        </span>
        <input
          readonly
          :value="sanitizeDisplayText(store.selectedTreePath)"
          :title="sanitizeDisplayText(store.selectedTreePath)"
          class="mb-path-input"
        />
        <button class="dk-btn" @click="copyPath" title="复制该资源路径">复制</button>
        <button class="dk-btn" @click="insertToEditor" title="插入到当前脚本">插入</button>
      </div>

      <!-- Command Execution Form Forwarded Through Center -->
      <template v-if="store.selectedTreeNode.resourceType === 'Command'">
        <div class="cmd-desc" v-if="store.selectedTreeNode.description">
          {{ sanitizeDisplayText(store.selectedTreeNode.description) }}
        </div>
        <div class="cmd-params" v-if="paramSpecs.length > 0">
          <div v-for="p in paramSpecs" :key="p.name" class="param-field">
            <label :for="'manual-cmd-param-' + p.name" :title="sanitizeDisplayText(p.description || p.name)">
              {{ p.name }} <em>({{ p.type }})</em>
            </label>
            <input :id="'manual-cmd-param-' + p.name" v-model="cmdArgs[p.name]" :placeholder="String(p.default ?? '')" />
          </div>
        </div>
        <button
          class="exec-cmd-btn"
          :disabled="cmdBusy"
          @click="executeManualCommand"
        >
          {{ cmdBusy ? '执行中…' : '执行' }}
        </button>
        <div v-if="cmdFeedback" class="cmd-feedback" :class="{ ok: cmdOk, err: !cmdOk }">
          {{ cmdFeedback }}
        </div>
      </template>

      <!-- Attribute Preview -->
      <template v-else-if="store.selectedTreeNode.resourceType === 'Attribute'">
        <div class="attr-preview">
          <span class="attr-lbl">当前实时值</span>
          <strong class="mono">{{ selectedAttrDisplayValue }}</strong>
        </div>
      </template>

      <!-- DataTable Quick Open -->
      <template v-else-if="isTableType(store.selectedTreeNode.resourceType)">
        <button class="exec-cmd-btn secondary-action" @click="onOpenTable(store.selectedTreeNode)">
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
import { forwardManualCommand, fetchSingleTableRows } from '@/services/centerApi'
import { unwrapVariant } from '@/services/variant'
import {
  sanitizeDisplayText,
  toShortDslGlobalPath,
  toNodeLocalDslPath
} from '@/utils/displayFormatters'
import RecursiveTreeNode from './RecursiveTreeNode.vue'
import DataTableSheet from './DataTableSheet.vue'
import CallHistoryModal from './CallHistoryModal.vue'
import PaneSplitter from '@/components/common/PaneSplitter.vue'
import { clampSize, useElementSize, usePersistedPaneSize } from '@/utils/resizableLayout'

const store = useTestPlatformStore()
const pickedNode = ref(store.selectedNodeName)
const domainFilter = ref<'all' | 'sut' | 'station'>('all')
const treeKeyword = ref('')

function filterTreeBranch(node: TreeNode, parentPath: string, kwLower: string, dom: 'all' | 'sut' | 'station'): TreeNode | null {
  const rawName = node.resourceName || node.name || ''
  const curPath = node.path ? node.path : parentPath ? `${parentPath}/${rawName}` : `/${rawName}`

  if (dom === 'sut' && curPath.includes('/测试站组件')) return null
  if (dom === 'station' && curPath.includes('/被测软件')) return null

  const selfMatchesKw = !kwLower || rawName.toLowerCase().includes(kwLower) || curPath.toLowerCase().includes(kwLower)
  if (!Array.isArray(node.children) || node.children.length === 0) {
    if (dom === 'sut' && !curPath.includes('/被测软件')) return null
    if (dom === 'station' && !curPath.includes('/测试站组件')) return null
    return selfMatchesKw ? node : null
  }

  const nextChildren: TreeNode[] = []
  for (const ch of node.children) {
    const kept = filterTreeBranch(ch, curPath === '/' ? '' : curPath, kwLower, dom)
    if (kept) nextChildren.push(kept)
  }

  if (nextChildren.length > 0) {
    return { ...node, children: nextChildren }
  }
  if (selfMatchesKw && (dom === 'all' || (dom === 'sut' && curPath.includes('/被测软件')) || (dom === 'station' && curPath.includes('/测试站组件')))) {
    return { ...node, children: [] }
  }
  return null
}

const filteredTree = computed<TreeNode | null>(() => {
  if (!store.currentTree) return null
  const kw = treeKeyword.value.toLowerCase()
  if (domainFilter.value === 'all' && !kw) return store.currentTree
  return filterTreeBranch(store.currentTree, '', kw, domainFilter.value)
})
const showHistory = ref(false)
const dockRef = ref<HTMLElement | null>(null)

const { height: dockHeight } = useElementSize(dockRef, 368, 760)

const {
  size: manualBoxHeight,
  setSize: setManualBoxHeight,
  resetSize: resetManualBoxHeight
} = usePersistedPaneSize('layout.tree.manualHeight', 225, 110, 500)

const effectiveManualBoxHeight = computed(() =>
  clampSize(manualBoxHeight.value, 110, Math.max(115, Math.min(500, Math.round(dockHeight.value * 0.52))))
)

let manualSplitOrigin = 225
function onManualSplitStart() {
  manualSplitOrigin = effectiveManualBoxHeight.value
}
function onManualSplitMove(offsetPx: number) {
  setManualBoxHeight(manualSplitOrigin - offsetPx, Math.max(115, Math.round(dockHeight.value * 0.52)))
}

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

const TABLE_TYPES = new Set<string>(['DataTable', 'AppendOnlyDataTable', 'StatusDataTable'])

function isTableType(type: string): boolean {
  return TABLE_TYPES.has(type)
}

function formatCompactTypeTag(node: TreeNode): string {
  if (node.resourceType === 'Command') return '指令'
  if (node.resourceType === 'Attribute') {
    return '属性'
  }
  if (isTableType(node.resourceType)) return '数据表'
  if (node.resourceType === 'RefNode') return '引用'
  return '目录'
}

function typeBadgeClass(node: TreeNode): string {
  if (node.resourceType === 'Command') return 'is-cmd'
  if (node.resourceType === 'Attribute') {
    return node.readOnly === false ? 'is-attr-rw' : 'is-attr-ro'
  }
  if (isTableType(node.resourceType)) return 'is-table'
  return 'is-dir'
}

const selectedAttrDisplayValue = computed(() => {
  if (!store.selectedTreeNode || store.selectedTreeNode.resourceType !== 'Attribute') return '-'
  return sanitizeDisplayText(unwrapVariant(store.selectedTreeNode.data ?? null))
})

watch(
  () => store.selectedNodeName,
  (v) => {
    pickedNode.value = v
  }
)

const paramSpecs = computed<CommandParamSpec[]>(() => {
  const n = store.selectedTreeNode
  if (!n || n.resourceType !== 'Command') return []
  if (n.paramDefs && n.paramDefs.length > 0) return n.paramDefs
  if (n.params) {
    return Object.entries(n.params).map(([name, type]) => ({ name, type, default: '' }))
  }
  return []
})

watch(
  () => store.selectedTreeNode,
  (n) => {
    cmdFeedback.value = ''
    const init: Record<string, string> = {}
    if (n?.resourceType === 'Command') {
      for (const p of paramSpecs.value) {
        init[p.name] = p.default !== null && p.default !== undefined ? String(p.default) : ''
      }
    }
    cmdArgs.value = init
  }
)

async function onPickNode() {
  await store.selectNode(pickedNode.value, true)
}

function onSelectNode(node: TreeNode, path: string) {
  store.selectResourceItem(node, path)
}

async function onOpenTable(node: TreeNode) {
  const tablePath = node.path || store.selectedTreePath || ''
  sheetTitle.value = sanitizeDisplayText(tablePath || node.resourceName)
  sheetType.value = node.resourceType
  sheetColumns.value = node.columns ? Object.keys(node.columns) : []
  sheetRows.value = node.rows || []
  sheetVisible.value = true

  let ownerNode = node.platform || ''
  if (!ownerNode && tablePath.startsWith('/root/')) {
    const rest = tablePath.slice(6)
    const slash = rest.indexOf('/')
    ownerNode = slash >= 0 ? rest.slice(0, slash) : rest
  }
  if (!ownerNode && pickedNode.value !== 'ALL') {
    ownerNode = pickedNode.value
  }
  if (ownerNode && tablePath) {
    try {
      const detail = await fetchSingleTableRows(store.centerHost, ownerNode, tablePath, 150)
      if (detail?.ok) {
        if (detail.columns && Object.keys(detail.columns).length > 0) {
          sheetColumns.value = Object.keys(detail.columns)
        }
        if (Array.isArray(detail.rows)) {
          sheetRows.value = detail.rows.map((r: Record<string, any>) => {
            const wrapped: Record<string, VariantValue> = {}
            for (const [k, v] of Object.entries(r || {})) {
              wrapped[k] = v && typeof v === 'object' && 'value' in v ? (v as VariantValue) : { value: v }
            }
            return wrapped
          })
        }
      }
    } catch {
      // Fallback to cached rows if node is temporarily unreachable
    }
  }
}

function copyPath() {
  if (store.selectedTreePath) {
    navigator.clipboard?.writeText(store.selectedTreePath).catch(() => {})
    store.statusBanner = `已复制资源路径: ${sanitizeDisplayText(store.selectedTreePath)}`
  }
}

function insertToEditor() {
  if (!store.selectedTreePath || !store.selectedTreeNode) return
  const owner =
    store.selectedTreeNode.platform ||
    (pickedNode.value !== 'ALL' ? pickedNode.value : store.nodes[0]?.name || 'node_1')
  if (store.selectedTreeNode.resourceType === 'Command') {
    store.appendDslSnippet(
      `  task S_CMD on ${owner} {\n` +
      `    exec ${toNodeLocalDslPath(store.selectedTreePath)}\n` +
      `  }`
    )
  } else {
    store.appendDslSnippet(
      `  assert S_CHK (${toShortDslGlobalPath(store.selectedTreePath)} == 1) within 5s`
    )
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

    const owner =
      store.selectedTreeNode.platform || (pickedNode.value !== 'ALL' ? pickedNode.value : '')
    const res = await forwardManualCommand(
      store.centerHost,
      owner,
      store.selectedTreePath,
      typedArgs
    )
    cmdOk.value = Boolean(res.ok)
    const dur = res.duration_ms !== undefined ? ` (${Number(res.duration_ms).toFixed(2)} ms)` : ''
    cmdFeedback.value = `${res.ok ? '✓' : '✗'} ${sanitizeDisplayText(res.message || '')}${dur}`
    await store.loadResourceTree(false)
  } catch (err: any) {
    cmdOk.value = false
    cmdFeedback.value = `✗ 请求失败: ${sanitizeDisplayText(err.message)}`
  } finally {
    cmdBusy.value = false
  }
}
</script>

<style scoped>
.resource-dock {
  width: 100%;
  height: 100%;
  background: #FFFFFF;
  display: flex;
  flex-direction: column;
  flex-shrink: 0;
  overflow: hidden;
}

.dock-hdr {
  padding: 9px 12px;
  background: #F8FAFC;
  border-bottom: 1px solid var(--border);
  display: flex;
  justify-content: space-between;
  align-items: center;
  font-size: 13px;
  color: var(--text-bright);
  flex-shrink: 0;
}

.dock-hdr-btns {
  display: flex;
  gap: 6px;
}

.dk-btn {
  padding: 3px 8px;
  font-size: 11.5px;
  font-weight: 500;
  background: #FFFFFF;
  border: 1px solid var(--border-light);
  color: var(--text-primary);
  border-radius: var(--radius-sm);
  cursor: pointer;
  white-space: nowrap;
  transition: all 0.15s ease;
}

.dk-btn:hover {
  border-color: var(--accent);
  color: var(--accent);
  background: #EFF6FF;
}

.node-picker {
  padding: 8px 10px;
  background: #FFFFFF;
  border-bottom: 1px solid var(--border);
  flex-shrink: 0;
}

.node-select {
  width: 100%;
  height: 30px;
  background: #FFFFFF;
  border: 1px solid var(--border-light);
  color: var(--text-bright);
  border-radius: var(--radius-sm);
  padding: 0 8px;
  font-size: 12px;
  font-weight: 500;
  outline: none;
}

.node-select:focus {
  border-color: var(--accent);
  box-shadow: 0 0 0 2px var(--accent-glow);
}

.tree-scroll {
  flex: 1;
  min-height: 0;
  overflow: auto;
  padding: 6px;
  background: #FFFFFF;
}

.tree-root {
  list-style: none;
  padding: 0;
  margin: 0;
}

.tree-empty {
  padding: 32px 16px;
  text-align: center;
  color: var(--text-dim);
  font-size: 12.5px;
}

.manual-box {
  background: #F8FAFC;
  padding: 10px;
  display: flex;
  flex-direction: column;
  gap: 8px;
  min-height: 105px;
  overflow-y: auto;
  flex-shrink: 0;
}

.mb-path-row {
  display: flex;
  align-items: center;
  gap: 5px;
}

.mb-type {
  font-size: 10.5px;
  padding: 2px 6px;
  border-radius: 4px;
  font-weight: 700;
  white-space: nowrap;
  flex-shrink: 0;
}

.mb-type.is-cmd {
  background: #DCFCE7;
  color: #15803D;
  border: 1px solid #BBF7D0;
}

.mb-type.is-attr-ro {
  background: #FEF3C7;
  color: #B45309;
  border: 1px solid #FDE68A;
}

.mb-type.is-attr-rw {
  background: #E0F2FE;
  color: #0369A1;
  border: 1px solid #BAE6FD;
}

.mb-type.is-table {
  background: #EFF6FF;
  color: #1D6FE2;
  border: 1px solid #BFDBFE;
}

.mb-type.is-dir {
  background: #F1F5F9;
  color: #475569;
  border: 1px solid #CBD5E1;
}

.mb-path-input {
  flex: 1;
  min-width: 0;
  height: 26px;
  background: #FFFFFF;
  border: 1px solid var(--border-light);
  border-radius: var(--radius-sm);
  color: var(--text-primary);
  font-family: var(--font-mono);
  font-size: 11px;
  padding: 0 7px;
  outline: none;
}

.cmd-desc {
  font-size: 11.5px;
  color: var(--text-secondary);
  line-height: 1.4;
}

.cmd-params {
  display: flex;
  flex-direction: column;
  gap: 6px;
}

.param-field {
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 8px;
  font-size: 11.5px;
}

.param-field label {
  color: var(--text-primary);
  font-weight: 500;
  white-space: nowrap;
}

.param-field em {
  color: var(--text-dim);
  font-style: normal;
  font-size: 10.5px;
}

.param-field input {
  width: 185px;
  height: 26px;
  background: #FFFFFF;
  border: 1px solid var(--border-light);
  color: var(--text-bright);
  padding: 0 7px;
  font-family: var(--font-mono);
  font-size: 11.5px;
  border-radius: var(--radius-sm);
  outline: none;
}

.param-field input:focus {
  border-color: var(--accent);
}

.exec-cmd-btn {
  height: 31px;
  background: #1D6FE2;
  border: 1px solid #1D6FE2;
  color: #FFFFFF;
  font-weight: 600;
  font-size: 12px;
  border-radius: var(--radius-sm);
  cursor: pointer;
  transition: background 0.15s ease;
}

.exec-cmd-btn:hover:not(:disabled) {
  background: #1D4ED8;
  border-color: #1D4ED8;
}

.exec-cmd-btn:disabled {
  opacity: 0.6;
  cursor: not-allowed;
}

.exec-cmd-btn.secondary-action {
  background: #EFF6FF;
  border-color: #93C5FD;
  color: #1D4ED8;
}

.exec-cmd-btn.secondary-action:hover {
  background: #DBEAFE;
  border-color: #1D6FE2;
}

.cmd-feedback {
  font-size: 11.5px;
  font-family: var(--font-mono);
  padding: 5px 8px;
  border-radius: 4px;
  word-break: break-all;
}

.cmd-feedback.ok {
  background: #F0FDF4;
  border: 1px solid #BBF7D0;
  color: #15803D;
}

.cmd-feedback.err {
  background: #FEF2F2;
  border: 1px solid #FECACA;
  color: #B91C1C;
}

.attr-preview {
  display: flex;
  justify-content: space-between;
  align-items: center;
  gap: 8px;
  font-size: 12px;
  padding: 5px 8px;
  background: #FFFFFF;
  border: 1px solid var(--border);
  border-radius: var(--radius-sm);
}

.attr-lbl {
  color: var(--text-secondary);
  flex-shrink: 0;
}

.mono {
  font-family: var(--font-mono);
  color: var(--type-attribute);
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: nowrap;
}

.tree-filter-bar {
  padding: 6px 10px 8px;
  background: #F8FAFC;
  border-bottom: 1px solid var(--border);
  display: flex;
  flex-direction: column;
  gap: 6px;
  flex-shrink: 0;
}

.domain-pills {
  display: flex;
  gap: 4px;
}

.dom-pill {
  flex: 1;
  padding: 3px 6px;
  font-size: 11px;
  font-weight: 600;
  border-radius: 4px;
  border: 1px solid var(--border-light);
  background: #FFFFFF;
  color: var(--text-secondary);
  cursor: pointer;
  white-space: nowrap;
}

.dom-pill.active {
  background: #E6F0FD;
  border-color: #93C5FD;
  color: #1D4ED8;
}

.dom-pill.sut.active {
  background: #EFF6FF;
  border-color: #60A5FA;
  color: #1D4ED8;
}

.dom-pill.station.active {
  background: #F0FDF4;
  border-color: #86EFAC;
  color: #15803D;
}

.tree-search-wrap {
  position: relative;
  display: flex;
  align-items: center;
}

.tree-search-input {
  width: 100%;
  height: 26px;
  padding: 0 24px 0 8px;
  font-size: 11.5px;
  border: 1px solid var(--border-light);
  border-radius: 4px;
  background: #FFFFFF;
  color: var(--text-primary);
}

.tree-search-clear {
  position: absolute;
  right: 5px;
  border: none;
  background: transparent;
  color: var(--text-dim);
  font-size: 14px;
  cursor: pointer;
}
</style>

<style scoped>
.dock-hdr {
  background: #FFFFFF !important;
  height: 40px;
  padding: 0 12px !important;
}
.dk-btn {
  border-color: transparent !important;
  background: transparent !important;
  color: #475569 !important;
}
.dk-btn:hover {
  background: #F1F5F9 !important;
  color: #0F172A !important;
}
.tree-filter-bar {
  background: #FFFFFF !important;
  padding: 6px 10px 8px !important;
}
.domain-pills {
  background: #F1F5F9;
  padding: 2px;
  border-radius: 6px;
  gap: 2px !important;
}
.dom-pill {
  border: none !important;
  background: transparent !important;
  color: #64748B !important;
  border-radius: 4px !important;
  padding: 4px 6px !important;
  font-weight: 500 !important;
}
.dom-pill.active,
.dom-pill.sut.active,
.dom-pill.station.active {
  background: #FFFFFF !important;
  color: #0F172A !important;
  font-weight: 600 !important;
  box-shadow: 0 1px 2px rgba(15, 23, 42, 0.06);
}
.mb-type {
  background: #F1F5F9 !important;
  color: #475569 !important;
  border: 1px solid #E2E8F0 !important;
  font-weight: 500 !important;
}
</style>
