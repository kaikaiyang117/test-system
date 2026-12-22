<template>
  <div class="editor-view">
    <!-- Top Action Toolbar -->
    <div class="editor-toolbar">
      <div class="tb-group">
        <label class="tb-lbl">测试用例:</label>
        <select v-model="selectedId" class="tb-select" @change="onSelectCase">
          <option v-for="tc in store.testcaseList" :key="tc.id" :value="tc.id">
            {{ tc.id }}
          </option>
        </select>
        <input
          v-model="saveAsId"
          class="tb-input"
          placeholder="保存文件名 (不含后缀)"
        />
        <button class="ed-btn" @click="handleSave">保存脚本与流程图</button>
      </div>

      <div class="tb-group">
        <button class="ed-btn" @click="store.syncDslToFlow()">脚本 → 流程图</button>
        <button class="ed-btn" @click="store.syncFlowToDsl()">流程图 → 脚本</button>
        <button class="ed-btn" @click="showAddModal = true">+ 添加流程节点</button>
      </div>

      <div class="tb-group">
        <button
          class="ed-btn run-btn"
          :disabled="Boolean(store.activeRun.running)"
          @click="handleRun(false)"
        >
          ▶ 连续执行测试
        </button>
        <button
          class="ed-btn step-btn"
          :disabled="Boolean(store.activeRun.running)"
          @click="handleRun(true)"
        >
          ⏯ 单步调试运行
        </button>
      </div>
    </div>

    <!-- Split Workspace: Left Visual Flowchart <-> Right Script Editor -->
    <div class="editor-split">
      <!-- Left: Interactive Flowchart Canvas -->
      <section class="flow-pane">
        <div class="pane-hdr">
          <strong>测试执行流程图 ({{ store.flowGraph.case_name }})</strong>
          <span class="pane-tip">拖拽节点调整顺序后可转回脚本 · 点击左侧圆点设置/取消断点</span>
        </div>
        <div class="flow-scroll">
          <svg
            class="flow-svg"
            :viewBox="`0 0 ${svgWidth} ${svgHeight}`"
            :style="{ minHeight: svgHeight + 'px' }"
            @mousemove="onDragMove"
            @mouseup="onDragEnd"
            @mouseleave="onDragEnd"
          >
            <defs>
              <marker id="flowArrow" viewBox="0 0 10 10" refX="8.5" refY="5" markerWidth="6" markerHeight="6" orient="auto">
                <path d="M 0 1.5 L 9 5 L 0 8.5 z" fill="#5D9EC7" />
              </marker>
            </defs>

            <!-- Directed Edges -->
            <path
              v-for="(e, idx) in renderedEdges"
              :key="'e-' + idx"
              :d="e.path"
              fill="none"
              stroke="#5D9EC7"
              stroke-width="1.5"
              marker-end="url(#flowArrow)"
            />

            <!-- Flow Nodes -->
            <g
              v-for="fn in store.flowGraph.nodes"
              :key="fn.id"
              :transform="`translate(${fn.x - boxHalfW(fn)}, ${fn.y - 24})`"
              class="flow-node-g"
              @mousedown="onDragStart($event, fn)"
            >
              <rect
                :width="boxHalfW(fn) * 2"
                height="48"
                :rx="fn.kind === 'stage_header' ? 14 : 5"
                :fill="nodeFill(fn)"
                :stroke="nodeStroke(fn)"
                :stroke-width="isCurrentOrPaused(fn.id) ? 2.6 : 1.4"
              />

              <!-- Breakpoint toggle circle (for executable nodes) -->
              <g
                v-if="fn.kind !== 'stage_header'"
                class="bp-toggle"
                @mousedown.stop
                @click.stop="store.toggleBreakpoint(fn.id)"
              >
                <title>点击切换单步断点 ({{ fn.id }})</title>
                <circle
                  cx="13"
                  cy="24"
                  r="6"
                  :fill="store.breakpoints.has(fn.id) ? '#FF4444' : '#001B30'"
                  stroke="#FF6B6B"
                  stroke-width="1.3"
                />
              </g>

              <!-- Node ID & Target Node Badge -->
              <text
                v-if="fn.kind === 'stage_header'"
                :x="boxHalfW(fn)"
                y="29"
                text-anchor="middle"
                font-size="13"
                font-weight="700"
                fill="#FFFFFF"
              >
                {{ fn.label }}
              </text>

              <template v-else>
                <text x="26" y="19" font-size="11" font-weight="700" fill="#4DCAD2">
                  [{{ fn.id }}] {{ fn.node_name }}
                </text>
                <text :x="boxHalfW(fn) * 2 - 10" y="18" text-anchor="end" font-size="10" :fill="kindBadgeColor(fn.kind)">
                  {{ kindLabel(fn.kind) }} · {{ stepExecStatusText(fn.id) }}
                </text>
                <text x="26" y="36" font-size="11.5" fill="#E6F4FF">
                  {{ truncateLabel(fn.label, 30) }}
                </text>
              </template>
            </g>
          </svg>
        </div>
      </section>

      <!-- Right: Test Script (.tdsl) Code Editor + ANTLR4 Diagnostics -->
      <section class="script-pane">
        <div class="pane-hdr">
          <strong>测试流程脚本 (.tdsl · ANTLR4 语法检查)</strong>
          <div class="snippet-bar">
            <button class="mini-btn" @click="insertSelectedTreePath" :disabled="!store.selectedTreePath">
              填入选中资源路径
            </button>
            <button class="mini-btn" @click="insertAssertionTemplate">+ 断言模板</button>
            <button class="mini-btn" @click="insertFaultTemplate">+ 故障模板</button>
          </div>
        </div>

        <textarea
          v-model="store.dslText"
          class="dsl-textarea"
          spellcheck="false"
          @blur="store.syncDslToFlow()"
        ></textarea>

        <div class="diag-panel">
          <div class="diag-hdr">
            <span>语法与节点配置检查结果</span>
            <span v-if="store.diagnostics.length === 0" class="diag-ok">✓ 检查通过，无错误</span>
            <span v-else class="diag-cnt">共 {{ store.diagnostics.length }} 条提示</span>
          </div>
          <div class="diag-list" v-if="store.diagnostics.length > 0">
            <div
              v-for="(d, i) in store.diagnostics"
              :key="i"
              class="diag-row"
              :class="d.severity"
            >
              <span class="diag-line">第 {{ d.line }} 行</span>
              <span class="diag-sev">{{ d.severity === 'error' ? '错误' : '提示' }}</span>
              <span class="diag-msg">{{ d.message }}</span>
            </div>
          </div>
        </div>
      </section>
    </div>

    <!-- Visual Step Builder Modal -->
    <div class="modal-mask" v-if="showAddModal" @click.self="showAddModal = false">
      <div class="add-modal">
        <h3>添加测试流程步骤节点</h3>
        <div class="form-row">
          <label>所属阶段</label>
          <select v-model="newStep.stage">
            <option value="环境准备">环境准备</option>
            <option value="测试执行">测试执行</option>
            <option value="环境清理">环境清理</option>
          </select>
        </div>
        <div class="form-row">
          <label>目标受控节点</label>
          <select v-model="newStep.nodeName">
            <option v-for="n in store.nodes" :key="n.name" :value="n.name">{{ n.name }}</option>
          </select>
        </div>
        <div class="form-row">
          <label>步骤类型</label>
          <select v-model="newStep.kind">
            <option value="call">调用资源命令</option>
            <option value="fault">注入进程或网络故障</option>
            <option value="assert">断言检查 (即时 / 限时 / 保持)</option>
            <option value="wait">定时等待</option>
          </select>
        </div>
        <div class="form-row" v-if="newStep.kind !== 'wait'">
          <label>资源路径</label>
          <input v-model="newStep.path" placeholder="/root/1号无人艇/..." />
        </div>
        <div class="form-row" v-if="newStep.kind === 'call' || newStep.kind === 'fault'">
          <label>参数 JSON</label>
          <input v-model="newStep.argsJson" placeholder='{ "duration_ms": 5000 }' />
        </div>
        <template v-if="newStep.kind === 'assert'">
          <div class="form-row">
            <label>比较运算符与期望值</label>
            <div class="inline-pair">
              <select v-model="newStep.op">
                <option value="==">==</option>
                <option value="!=">!=</option>
                <option value=">=">&gt;=</option>
                <option value="<=">&lt;=</option>
                <option value=">">&gt;</option>
                <option value="<">&lt;</option>
              </select>
              <input v-model="newStep.expected" placeholder="1 或 &quot;running&quot;" />
            </div>
          </div>
          <div class="form-row">
            <label>时间约束</label>
            <div class="inline-pair">
              <select v-model="newStep.timingMode">
                <option value="immediate">即时数值比对</option>
                <option value="within">限时响应超时 (ms)</option>
                <option value="hold">持续保持稳定 (ms)</option>
              </select>
              <input v-if="newStep.timingMode !== 'immediate'" type="number" v-model.number="newStep.timingMs" />
            </div>
          </div>
        </template>
        <div class="form-row" v-if="newStep.kind === 'wait'">
          <label>等待时长 (ms)</label>
          <input type="number" v-model.number="newStep.waitMs" />
        </div>

        <div class="modal-btns">
          <button class="ed-btn" @click="showAddModal = false">取消</button>
          <button class="ed-btn run-btn" @click="confirmAddVisualStep">添加到流程图与脚本</button>
        </div>
      </div>
    </div>
  </div>
</template>

<script setup lang="ts">
import { ref, computed, watch } from 'vue'
import { useTestPlatformStore } from '@/stores/testPlatform'
import type { FlowGraphNode } from '@/types/platform'

const store = useTestPlatformStore()
const selectedId = ref(store.currentTestcaseId)
const saveAsId = ref(store.currentTestcaseId)
const showAddModal = ref(false)

const newStep = ref({
  stage: '测试执行' as '环境准备' | '测试执行' | '环境清理',
  nodeName: '1号无人艇',
  kind: 'assert' as 'call' | 'fault' | 'assert' | 'wait',
  path: '/root/1号无人艇/CRMS业务状态/业务服务在线',
  argsJson: '{}',
  op: '==',
  expected: '1',
  timingMode: 'within',
  timingMs: 5000,
  waitMs: 2000
})

watch(() => store.currentTestcaseId, (v) => {
  selectedId.value = v
  saveAsId.value = v
})

watch(() => store.selectedTreePath, (p) => {
  if (p) newStep.value.path = p
})

async function onSelectCase() {
  if (selectedId.value) {
    await store.loadTestcase(selectedId.value)
  }
}

async function handleSave() {
  await store.saveCurrentTestcase(saveAsId.value)
}

async function handleRun(singleStep: boolean) {
  try {
    await store.launchTestRun(singleStep)
  } catch {
    // statusBanner already updated
  }
}

function boxHalfW(fn: FlowGraphNode): number {
  return fn.kind === 'stage_header' ? 92 : 112
}

const svgWidth = computed(() => {
  let maxX = 760
  for (const n of store.flowGraph.nodes) {
    maxX = Math.max(maxX, n.x + 160)
  }
  return maxX
})

const svgHeight = computed(() => {
  let maxY = 560
  for (const n of store.flowGraph.nodes) {
    maxY = Math.max(maxY, n.y + 80)
  }
  return maxY
})

const renderedEdges = computed(() => {
  const map = new Map<string, FlowGraphNode>()
  for (const n of store.flowGraph.nodes) map.set(n.id, n)
  return store.flowGraph.edges
    .map(e => {
      const a = map.get(e.from)
      const b = map.get(e.to)
      if (!a || !b) return null
      const x1 = a.x
      const y1 = a.y + 24
      const x2 = b.x
      const y2 = b.y - 26
      const midY = (y1 + y2) / 2
      return {
        path: `M ${x1} ${y1} C ${x1} ${midY}, ${x2} ${midY}, ${x2} ${y2}`
      }
    })
    .filter(Boolean) as { path: string }[]
})

// Dragging flow nodes & converting reordered layout back to DSL
const draggingNode = ref<FlowGraphNode | null>(null)
let dragOffsetX = 0
let dragOffsetY = 0

function onDragStart(ev: MouseEvent, fn: FlowGraphNode) {
  if (fn.kind === 'stage_header') return
  draggingNode.value = fn
  dragOffsetX = ev.clientX - fn.x
  dragOffsetY = ev.clientY - fn.y
}

function onDragMove(ev: MouseEvent) {
  if (!draggingNode.value) return
  draggingNode.value.x = Math.max(120, ev.clientX - dragOffsetX)
  draggingNode.value.y = Math.max(40, ev.clientY - dragOffsetY)
}

function onDragEnd() {
  if (draggingNode.value) {
    draggingNode.value = null
  }
}

function isCurrentOrPaused(id: string): boolean {
  return store.activeRun.current_step_id === id || store.activeRun.debug?.step_id === id
}

function stepExecStatusText(id: string): string {
  if (store.activeRun.debug?.is_paused && store.activeRun.debug?.step_id === id) return '断点暂停'
  const st = store.activeRun.step_statuses?.[id]?.status
  if (st === 'running') return '执行中'
  if (st === 'passed') return '已通过'
  if (st === 'failed') return '未通过'
  return '待执行'
}

function nodeFill(fn: FlowGraphNode): string {
  if (fn.kind === 'stage_header') return '#003F6B'
  if (store.activeRun.debug?.is_paused && store.activeRun.debug?.step_id === fn.id) return '#4D3200'
  const st = store.activeRun.step_statuses?.[fn.id]?.status
  if (st === 'running') return '#004B7A'
  if (st === 'passed') return '#0B3B28'
  if (st === 'failed') return '#4A1820'
  return '#002540'
}

function nodeStroke(fn: FlowGraphNode): string {
  if (fn.kind === 'stage_header') return '#4DCAD2'
  if (store.activeRun.debug?.is_paused && store.activeRun.debug?.step_id === fn.id) return '#FFA500'
  const st = store.activeRun.step_statuses?.[fn.id]?.status
  if (st === 'running') return '#4DCAD2'
  if (st === 'passed') return '#00CC66'
  if (st === 'failed') return '#FF5555'
  if (fn.kind === 'fault') return '#E67E22'
  if (fn.kind === 'assertion') return '#58D68D'
  return '#07598A'
}

function kindLabel(k: string): string {
  if (k === 'assertion') return '断言'
  if (k === 'fault') return '故障'
  if (k === 'wait') return '等待'
  return '操作'
}

function kindBadgeColor(k: string): string {
  if (k === 'assertion') return '#58D68D'
  if (k === 'fault') return '#F5B041'
  return '#8CC2E8'
}

function truncateLabel(s: string, maxLen: number): string {
  return s.length > maxLen ? s.slice(0, maxLen - 1) + '…' : s
}

function insertSelectedTreePath() {
  if (!store.selectedTreePath) return
  const n = store.selectedTreeNode
  const owner = n?.platform || store.selectedNodeName || '1号无人艇'
  if (n?.resourceType === 'Command') {
    store.appendDslSnippet(`  步骤 S_NEW [${owner}] 调用 ${store.selectedTreePath} {}`)
  } else {
    store.appendDslSnippet(`  步骤 A_NEW [${owner}] 断言 ${store.selectedTreePath} == 1 限时 5000ms`)
  }
}

function insertAssertionTemplate() {
  store.appendDslSnippet(`  步骤 A_CHK [1号无人艇] 断言 /root/1号无人艇/CRMS业务状态/业务服务在线 == 1 限时 5000ms`)
}

function insertFaultTemplate() {
  store.appendDslSnippet(
    `  步骤 F_NET [1号无人艇] 注入故障 /root/1号无人艇/故障注入控制/注入网卡延迟与丢包 { delay_ms: 100, jitter_ms: 15, loss_pct: 5.0, duration_ms: 4000 }`
  )
}

async function confirmAddVisualStep() {
  const s = newStep.value
  const id = 'N' + Math.floor(100 + Math.random() * 899)
  let spec: Record<string, any>
  let kind: FlowGraphNode['kind'] = 'step'
  let label = ''

  if (s.kind === 'wait') {
    kind = 'wait'
    label = `等待 ${s.waitMs}ms`
    spec = { step_id: id, name: label, node_name: s.nodeName, type: 'step', action: 'wait', duration_ms: s.waitMs }
  } else if (s.kind === 'assert') {
    kind = 'assertion'
    let expVal: any = s.expected
    if (s.expected === 'true') expVal = true
    else if (s.expected === 'false') expVal = false
    else if (!isNaN(Number(s.expected)) && s.expected.trim() !== '') expVal = Number(s.expected)
    else expVal = s.expected.replace(/^"|"$/g, '')

    label = `断言 ${s.path.split('/').pop()} ${s.op} ${s.expected}`
    spec = {
      step_id: id,
      assertion_id: id,
      name: label,
      node_name: s.nodeName,
      type: 'assertion',
      mode: s.timingMode,
      path: s.path,
      op: s.op,
      expected: expVal,
      within_ms: s.timingMs,
      hold_ms: s.timingMs
    }
  } else {
    kind = s.kind === 'fault' ? 'fault' : 'step'
    let parsedArgs = {}
    try { parsedArgs = JSON.parse(s.argsJson || '{}') } catch { parsedArgs = {} }
    label = `${s.kind === 'fault' ? '注入故障' : '调用'}: ${s.path.split('/').pop()}`
    spec = {
      step_id: id,
      name: label,
      node_name: s.nodeName,
      type: 'step',
      action: 'command',
      category: s.kind === 'fault' ? 'fault' : 'command',
      path: s.path,
      args: parsedArgs
    }
  }

  // Place at bottom of chosen stage
  const stageNodes = store.flowGraph.nodes.filter(n => n.stage === s.stage)
  const maxY = stageNodes.reduce((acc, n) => Math.max(acc, n.y), 100)
  // Shift subsequent stages downward so ordering stays clean
  for (const n of store.flowGraph.nodes) {
    if (n.y > maxY) n.y += 84
  }
  store.flowGraph.nodes.push({
    id,
    kind,
    stage: s.stage,
    node_name: s.nodeName,
    label,
    x: 380,
    y: maxY + 80,
    spec
  })

  showAddModal.value = false
  await store.syncFlowToDsl()
}
</script>

<style scoped>
.editor-view {
  flex: 1;
  display: flex;
  flex-direction: column;
  overflow: hidden;
}

.editor-toolbar {
  padding: 8px 12px;
  background: var(--bg-secondary);
  border-bottom: 1px solid var(--border-light);
  display: flex;
  align-items: center;
  justify-content: space-between;
  flex-wrap: wrap;
  gap: 8px;
}

.tb-group {
  display: flex;
  align-items: center;
  gap: 6px;
}

.tb-lbl {
  font-size: 12px;
  color: var(--text-secondary);
}

.tb-select, .tb-input {
  height: 28px;
  background: var(--bg-input);
  border: 1px solid var(--border-light);
  color: var(--text-bright);
  padding: 0 8px;
  border-radius: var(--radius-sm);
  font-size: 12px;
}

.tb-input { width: 170px; font-family: var(--font-mono); }

.ed-btn {
  height: 28px;
  padding: 0 11px;
  border: 1px solid var(--border-light);
  background: var(--bg-panel);
  color: var(--text-primary);
  border-radius: var(--radius-sm);
  font-size: 12px;
  cursor: pointer;
}
.ed-btn:hover:not(:disabled) { border-color: var(--accent); color: var(--text-bright); }
.ed-btn:disabled { opacity: 0.45; cursor: not-allowed; }
.ed-btn.run-btn { background: rgba(0, 204, 102, 0.22); border-color: #00CC66; color: #58FF9A; font-weight: 700; }
.ed-btn.step-btn { background: rgba(255, 165, 0, 0.2); border-color: #FFA500; color: #FFD070; font-weight: 700; }

.editor-split {
  flex: 1;
  display: flex;
  min-height: 0;
}

.flow-pane, .script-pane {
  flex: 1;
  min-width: 0;
  display: flex;
  flex-direction: column;
  border-right: 1px solid var(--border-light);
}

.pane-hdr {
  padding: 7px 12px;
  background: var(--bg-panel);
  border-bottom: 1px solid var(--border);
  display: flex;
  align-items: center;
  justify-content: space-between;
  font-size: 12.5px;
  color: var(--text-bright);
}

.pane-tip {
  font-size: 11px;
  color: var(--text-dim);
}

.flow-scroll {
  flex: 1;
  overflow: auto;
  background: radial-gradient(circle at 20px 20px, rgba(77, 202, 210, 0.07) 1px, transparent 1px);
  background-size: 20px 20px;
}

.flow-svg {
  width: 100%;
  display: block;
  user-select: none;
}

.flow-node-g {
  cursor: grab;
}
.flow-node-g:active {
  cursor: grabbing;
}

.bp-toggle {
  cursor: pointer;
}

.snippet-bar {
  display: flex;
  gap: 5px;
}

.mini-btn {
  padding: 2px 8px;
  font-size: 11px;
  background: var(--bg-secondary);
  border: 1px solid var(--border-light);
  color: var(--accent);
  border-radius: 3px;
  cursor: pointer;
}
.mini-btn:disabled { opacity: 0.4; cursor: not-allowed; }

.dsl-textarea {
  flex: 1;
  width: 100%;
  background: #00172A;
  color: #D8EEFF;
  border: none;
  padding: 12px;
  font-family: var(--font-mono);
  font-size: 12.5px;
  line-height: 1.55;
  resize: none;
  outline: none;
}

.diag-panel {
  height: 115px;
  background: var(--bg-tertiary);
  border-top: 1px solid var(--border-light);
  display: flex;
  flex-direction: column;
}

.diag-hdr {
  padding: 5px 12px;
  font-size: 11.5px;
  border-bottom: 1px solid var(--border);
  display: flex;
  justify-content: space-between;
}

.diag-ok { color: var(--color-online); font-weight: 600; }
.diag-cnt { color: #FFA500; }

.diag-list {
  flex: 1;
  overflow-y: auto;
  padding: 4px 12px;
  font-size: 11.5px;
  font-family: var(--font-mono);
}

.diag-row {
  display: flex;
  gap: 10px;
  padding: 2px 0;
}
.diag-row.error { color: #FF7070; }
.diag-row.warning { color: #FFBE55; }

.modal-mask {
  position: fixed;
  inset: 0;
  background: rgba(0, 10, 25, 0.72);
  display: flex;
  align-items: center;
  justify-content: center;
  z-index: 1000;
}

.add-modal {
  width: 480px;
  background: var(--bg-panel);
  border: 1px solid var(--accent);
  border-radius: var(--radius-lg);
  padding: 16px;
  display: flex;
  flex-direction: column;
  gap: 10px;
}

.add-modal h3 {
  font-size: 14px;
  color: var(--text-bright);
  margin-bottom: 4px;
}

.form-row {
  display: flex;
  flex-direction: column;
  gap: 4px;
  font-size: 12px;
}

.form-row input, .form-row select {
  height: 30px;
  background: var(--bg-input);
  border: 1px solid var(--border-light);
  color: var(--text-bright);
  padding: 0 8px;
  border-radius: var(--radius-sm);
  font-family: var(--font-mono);
}

.inline-pair {
  display: flex;
  gap: 8px;
}
.inline-pair input { flex: 1; }

.modal-btns {
  display: flex;
  justify-content: flex-end;
  gap: 8px;
  margin-top: 6px;
}
</style>
