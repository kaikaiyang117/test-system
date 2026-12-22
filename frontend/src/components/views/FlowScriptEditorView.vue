<template>
  <div class="editor-view" tabindex="-1" @keydown="onEditorKeyDown">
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
        <button class="ed-btn" @click="openAddEndModal">+ 添加流程节点</button>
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
          <div class="pane-title-col">
            <strong>测试执行流程图 ({{ store.flowGraph.case_name }})</strong>
            <span class="pane-tip">单击选中 · 双击节点编辑 · Delete 删除 · 圆点切换断点</span>
          </div>
          <div class="node-action-bar">
            <span v-if="selectedNode" class="sel-pill">
              已选: [{{ selectedNode.id }}]
            </span>
            <button
              class="mini-btn"
              :disabled="!canEditSelected"
              @click="openEditSelectedModal"
              title="编辑当前选中节点属性 (或直接双击画布节点)"
            >
              编辑节点
            </button>
            <button
              class="mini-btn"
              @click="openInsertAfterModal"
              title="在当前选中节点下方插入下一步骤"
            >
              在下方插入下一步
            </button>
            <button
              class="mini-btn danger"
              :disabled="!canDeleteSelected"
              @click="deleteSelectedNode"
              title="删除当前选中流程节点 (快捷键 Delete)"
            >
              删除选中节点
            </button>
          </div>
        </div>

        <div class="flow-scroll" @click.self="selectedNodeId = ''">
          <svg
            ref="flowSvgEl"
            class="flow-svg"
            :viewBox="`0 0 ${svgWidth} ${svgHeight}`"
            :style="{ minHeight: svgHeight + 'px' }"
            @mousedown.self="selectedNodeId = ''"
            @mousemove="onDragMove"
            @mouseup="onDragEnd"
            @mouseleave="onDragEnd"
          >
            <defs>
              <marker id="flowArrow" viewBox="0 0 10 10" refX="8.5" refY="5" markerWidth="6" markerHeight="6" orient="auto">
                <path d="M 0 1.5 L 9 5 L 0 8.5 z" fill="#5D9EC7" />
              </marker>
              <marker id="flowArrowTaken" viewBox="0 0 10 10" refX="8.5" refY="5" markerWidth="6.5" markerHeight="6.5" orient="auto">
                <path d="M 0 1.5 L 9 5 L 0 8.5 z" fill="#00E676" />
              </marker>
              <marker id="flowArrowSkipped" viewBox="0 0 10 10" refX="8.5" refY="5" markerWidth="5.5" markerHeight="5.5" orient="auto">
                <path d="M 0 1.5 L 9 5 L 0 8.5 z" fill="#446882" />
              </marker>
            </defs>

            <!-- Directed Edges & Branch Labels ('满足' / '不满足') -->
            <g v-for="(e, idx) in renderedEdges" :key="'e-' + idx">
              <path
                :d="e.path"
                fill="none"
                :stroke="e.state === 'taken' ? '#00E676' : e.state === 'skipped' ? '#3E607A' : '#5D9EC7'"
                :stroke-width="e.state === 'taken' ? 2.6 : 1.5"
                :stroke-dasharray="e.state === 'skipped' ? '4,4' : 'none'"
                :opacity="e.state === 'skipped' ? 0.42 : 0.95"
                :marker-end="
                  e.state === 'taken'
                    ? 'url(#flowArrowTaken)'
                    : e.state === 'skipped'
                      ? 'url(#flowArrowSkipped)'
                      : 'url(#flowArrow)'
                "
              />
              <g v-if="e.label" :transform="`translate(${e.labelX}, ${e.labelY})`">
                <rect
                  :x="-e.badgeHalfW"
                  y="-10"
                  :width="e.badgeHalfW * 2"
                  height="19"
                  rx="9.5"
                  :fill="edgeLabelFill(e.label, e.state)"
                  :stroke="edgeLabelStroke(e.label, e.state)"
                  :stroke-width="e.state === 'taken' ? 1.6 : 1"
                />
                <text
                  x="0"
                  y="3.5"
                  text-anchor="middle"
                  font-size="10.5"
                  font-weight="700"
                  :fill="edgeLabelTextColor(e.label, e.state)"
                >
                  {{ e.state === 'taken' ? '✓ ' + e.label : e.label }}
                </text>
              </g>
            </g>

            <!-- Flow Nodes -->
            <g
              v-for="fn in store.flowGraph.nodes"
              :key="fn.id"
              :transform="`translate(${fn.x}, ${fn.y})`"
              class="flow-node-g"
              :class="{
                'is-selected': selectedNodeId === fn.id,
                'is-dimmed': nodeBranchState(fn) === 'skipped'
              }"
              @mousedown.stop="onNodeMouseDown($event, fn)"
              @click.stop="onNodeClick(fn)"
              @dblclick.stop="onNodeDblClick(fn)"
            >
              <title>{{ nodeTooltip(fn) }}</title>

              <!-- Outer Selection Ring -->
              <polygon
                v-if="selectedNodeId === fn.id && fn.kind === 'condition'"
                points="0,-40 136,0 0,40 -136,0"
                fill="none"
                stroke="#4DCAD2"
                stroke-width="1.6"
                stroke-dasharray="4,3"
              />
              <rect
                v-else-if="selectedNodeId === fn.id"
                :x="-boxHalfW(fn) - 5"
                :y="-boxHalfH(fn) - 5"
                :width="(boxHalfW(fn) + 5) * 2"
                :height="(boxHalfH(fn) + 5) * 2"
                :rx="fn.kind === 'stage_header' || fn.kind === 'join' ? 18 : 8"
                fill="none"
                stroke="#4DCAD2"
                stroke-width="1.6"
                stroke-dasharray="4,3"
              />

              <!-- 1. Diamond Condition Node (kind === 'condition') -->
              <template v-if="fn.kind === 'condition'">
                <polygon
                  points="0,-35 128,0 0,35 -128,0"
                  :fill="nodeFill(fn)"
                  :stroke="nodeStroke(fn)"
                  :stroke-width="nodeStrokeWidth(fn)"
                />
                <!-- Breakpoint toggle circle -->
                <g
                  class="bp-toggle"
                  @mousedown.stop
                  @dblclick.stop
                  @click.stop="store.toggleBreakpoint(fn.id)"
                >
                  <title>点击切换条件节点单步断点 ({{ fn.id }})</title>
                  <circle
                    cx="-96"
                    cy="0"
                    r="5.8"
                    :fill="store.breakpoints.has(fn.id) ? '#FF4444' : '#001B30'"
                    stroke="#FF6B6B"
                    stroke-width="1.3"
                  />
                </g>
                <text x="0" y="-9" text-anchor="middle" font-size="10.5" font-weight="700" fill="#FFD166">
                  ◇ [{{ fn.id }}] {{ conditionDecisionBadge(fn.id) }}
                </text>
                <text x="0" y="9" text-anchor="middle" font-size="11" fill="#E8F6FF">
                  {{ truncateLabel(fn.label, 25) }}
                </text>
              </template>

              <!-- 2. Branch Join Capsule Node (kind === 'join') -->
              <template v-else-if="fn.kind === 'join'">
                <rect
                  :x="-boxHalfW(fn)"
                  :y="-boxHalfH(fn)"
                  :width="boxHalfW(fn) * 2"
                  :height="boxHalfH(fn) * 2"
                  rx="14"
                  :fill="nodeFill(fn)"
                  :stroke="nodeStroke(fn)"
                  :stroke-width="nodeStrokeWidth(fn)"
                />
                <text x="0" y="4" text-anchor="middle" font-size="11" font-weight="600" fill="#A6D8F5">
                  ⑂ {{ fn.label }}
                </text>
              </template>

              <!-- 3. Stage Header & Standard Action / Assertion / Fault / Wait Nodes -->
              <template v-else>
                <rect
                  :x="-boxHalfW(fn)"
                  :y="-boxHalfH(fn)"
                  :width="boxHalfW(fn) * 2"
                  :height="boxHalfH(fn) * 2"
                  :rx="fn.kind === 'stage_header' ? 14 : 5"
                  :fill="nodeFill(fn)"
                  :stroke="nodeStroke(fn)"
                  :stroke-width="nodeStrokeWidth(fn)"
                />

                <!-- Breakpoint toggle circle (for executable nodes) -->
                <g
                  v-if="fn.kind !== 'stage_header'"
                  class="bp-toggle"
                  @mousedown.stop
                  @dblclick.stop
                  @click.stop="store.toggleBreakpoint(fn.id)"
                >
                  <title>点击切换单步断点 ({{ fn.id }})</title>
                  <circle
                    :cx="-boxHalfW(fn) + 13"
                    cy="0"
                    r="6"
                    :fill="store.breakpoints.has(fn.id) ? '#FF4444' : '#001B30'"
                    stroke="#FF6B6B"
                    stroke-width="1.3"
                  />
                </g>

                <text
                  v-if="fn.kind === 'stage_header'"
                  x="0"
                  y="5"
                  text-anchor="middle"
                  font-size="13"
                  font-weight="700"
                  fill="#FFFFFF"
                >
                  {{ fn.label }}
                </text>

                <template v-else>
                  <text :x="-boxHalfW(fn) + 26" y="-5" font-size="11" font-weight="700" fill="#4DCAD2">
                    [{{ fn.id }}] {{ fn.node_name }}
                  </text>
                  <text
                    :x="boxHalfW(fn) - 10"
                    y="-6"
                    text-anchor="end"
                    font-size="10"
                    :fill="kindBadgeColor(fn.kind)"
                  >
                    {{ kindLabel(fn.kind) }} · {{ stepExecStatusText(fn.id) }}
                  </text>
                  <text :x="-boxHalfW(fn) + 26" y="13" font-size="11.5" fill="#E6F4FF">
                    {{ truncateLabel(fn.label, 30) }}
                  </text>
                </template>
              </template>
            </g>
          </svg>
        </div>
      </section>

      <!-- Right: Custom Zero-CDN TestFlowDSL Code Editor + ANTLR4 Diagnostics -->
      <section class="script-pane">
        <div class="pane-hdr">
          <strong>测试流程脚本 (.tdsl · ANTLR4 语法与语义检查)</strong>
          <div class="snippet-bar">
            <button class="mini-btn" @click="insertSelectedTreePath" :disabled="!store.selectedTreePath">
              填入选中资源路径
            </button>
            <button class="mini-btn" @click="insertConditionTemplate">+ 条件分支模板</button>
            <button class="mini-btn" @click="insertAssertionTemplate">+ 断言模板</button>
            <button class="mini-btn" @click="insertFaultTemplate">+ 故障模板</button>
          </div>
        </div>

        <DslCodeEditor
          ref="dslEditorRef"
          v-model="store.dslText"
          :diagnostics="store.diagnostics"
          :suggestions="store.globalResourcePaths"
          @blur="store.syncDslToFlow()"
        />

        <div class="diag-panel">
          <div class="diag-hdr">
            <span>语法与开测前静态语义检查结果 (点击行可跳转定位)</span>
            <span v-if="store.diagnostics.length === 0" class="diag-ok">✓ 检查通过，无错误</span>
            <span v-else class="diag-cnt">共 {{ store.diagnostics.length }} 条提示</span>
          </div>
          <div class="diag-list" v-if="store.diagnostics.length > 0">
            <div
              v-for="(d, i) in store.diagnostics"
              :key="i"
              class="diag-row"
              :class="d.severity"
              @click="jumpToDiagnostic(d)"
            >
              <span class="diag-line">
                第 {{ d.line }} 行<template v-if="d.column">:{{ d.column }}</template>
              </span>
              <span class="diag-sev">{{ d.severity === 'error' ? '错误' : '提示' }}</span>
              <span class="diag-msg">{{ d.message }}</span>
            </div>
          </div>
        </div>
      </section>
    </div>

    <!-- Interactive Node Edit / Insert Modal -->
    <StepEditModal
      :visible="modalVisible"
      :mode="modalMode"
      :target-node="modalTargetNode"
      :existing-ids="allNodeIds"
      :node-options="store.knownNodeNames"
      :path-suggestions="store.globalResourcePaths"
      :selected-tree-path="store.selectedTreePath"
      @close="modalVisible = false"
      @submit="handleModalSubmit"
    />
  </div>
</template>

<script setup lang="ts">
import { ref, computed, watch } from 'vue'
import { useTestPlatformStore } from '@/stores/testPlatform'
import type { FlowGraphNode, CompilerDiagnostic } from '@/types/platform'
import DslCodeEditor from '@/components/editor/DslCodeEditor.vue'
import StepEditModal from '@/components/editor/StepEditModal.vue'

const store = useTestPlatformStore()
const selectedId = ref(store.currentTestcaseId)
const saveAsId = ref(store.currentTestcaseId)
const flowSvgEl = ref<SVGSVGElement | null>(null)
const dslEditorRef = ref<InstanceType<typeof DslCodeEditor> | null>(null)

// Canvas node selection & StepEditModal state
const selectedNodeId = ref<string>('')
const modalVisible = ref(false)
const modalMode = ref<'edit' | 'insert_after' | 'add'>('add')
const modalTargetNode = ref<FlowGraphNode | null>(null)

watch(() => store.currentTestcaseId, (v) => {
  selectedId.value = v
  saveAsId.value = v
})

const nodeByIdMap = computed(() => {
  const m = new Map<string, FlowGraphNode>()
  for (const n of store.flowGraph.nodes) {
    m.set(n.id, n)
  }
  return m
})

const allNodeIds = computed(() =>
  store.flowGraph.nodes
    .filter(n => n.kind !== 'stage_header' && n.kind !== 'join')
    .map(n => n.id)
)

const selectedNode = computed(() =>
  selectedNodeId.value ? (nodeByIdMap.value.get(selectedNodeId.value) || null) : null
)

const canEditSelected = computed(() => {
  const n = selectedNode.value
  return Boolean(n && n.kind !== 'stage_header' && n.kind !== 'join')
})

const canDeleteSelected = computed(() => {
  const n = selectedNode.value
  return Boolean(n && n.kind !== 'stage_header' && n.kind !== 'join')
})

async function onSelectCase() {
  if (selectedId.value) {
    selectedNodeId.value = ''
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
  if (fn.kind === 'condition') return 128
  if (fn.kind === 'join') return 68
  if (fn.kind === 'stage_header') return 94
  return 116
}

function boxHalfH(fn: FlowGraphNode): number {
  if (fn.kind === 'condition') return 35
  if (fn.kind === 'join') return 14
  return 24
}

const svgWidth = computed(() => {
  let maxX = 840
  for (const n of store.flowGraph.nodes) {
    maxX = Math.max(maxX, n.x + 180)
  }
  return maxX
})

const svgHeight = computed(() => {
  let maxY = 580
  for (const n of store.flowGraph.nodes) {
    maxY = Math.max(maxY, n.y + 85)
  }
  return maxY
})

// Evaluate whether a node lies on an actively hit branch, an untaken branch, or neutral
function nodeBranchState(fn: FlowGraphNode): 'taken' | 'skipped' | 'neutral' {
  const decisions = store.activeRun.branch_decisions
  if (!decisions || Object.keys(decisions).length === 0) return 'neutral'

  if (fn.kind === 'condition' && decisions[fn.id]) {
    if (!fn.parent_if_id) return 'taken'
  }
  if (fn.kind === 'join' && fn.condition_id && decisions[fn.condition_id]) {
    if (!fn.parent_if_id) return 'taken'
  }

  let curIfId = fn.parent_if_id
  let curBranch = fn.parent_if_branch
  let sawTaken = false

  let guard = 0
  while (curIfId && guard++ < 12) {
    const dec = decisions[curIfId]
    if (!dec) return 'neutral'
    if (dec.branch !== curBranch) return 'skipped'
    sawTaken = true
    const parentCond = nodeByIdMap.value.get(curIfId)
    curIfId = parentCond?.parent_if_id
    curBranch = parentCond?.parent_if_branch
  }

  if (sawTaken) return 'taken'
  if (fn.kind === 'condition' && decisions[fn.id]) return 'taken'
  if (fn.kind === 'join' && fn.condition_id && decisions[fn.condition_id]) return 'taken'
  return 'neutral'
}

interface RenderedEdge {
  path: string
  label?: string
  labelX: number
  labelY: number
  badgeHalfW: number
  state: 'taken' | 'skipped' | 'neutral'
}

const renderedEdges = computed<RenderedEdge[]>(() => {
  const map = nodeByIdMap.value
  const decisions = store.activeRun.branch_decisions || {}
  const list: RenderedEdge[] = []

  for (const e of store.flowGraph.edges) {
    const a = map.get(e.from)
    const b = map.get(e.to)
    if (!a || !b) continue

    let x1 = a.x
    let y1 = a.y + boxHalfH(a)
    if (a.kind === 'condition' && e.label === '满足') {
      x1 = a.x - 74
      y1 = a.y + 15
    } else if (a.kind === 'condition' && e.label === '不满足') {
      x1 = a.x + 74
      y1 = a.y + 15
    }

    const x2 = b.x
    const y2 = b.y - boxHalfH(b) - 2
    const midY = (y1 + y2) / 2
    const path = `M ${x1} ${y1} C ${x1} ${midY}, ${x2} ${midY}, ${x2} ${y2}`

    // Bezier midpoint at t = 0.5
    const labelX = 0.125 * x1 + 0.375 * x1 + 0.375 * x2 + 0.125 * x2
    const labelY = 0.125 * y1 + 0.375 * midY + 0.375 * midY + 0.125 * y2

    let state: 'taken' | 'skipped' | 'neutral' = 'neutral'
    if (a.kind === 'condition' && decisions[a.id]) {
      const parentSt = a.parent_if_id ? nodeBranchState(a) : 'taken'
      if (parentSt === 'skipped') {
        state = 'skipped'
      } else {
        const dec = decisions[a.id]
        const isMatch =
          e.label === dec.edge_label ||
          (dec.branch === 'then' && e.label === '满足') ||
          (dec.branch === 'else' && e.label === '不满足')
        state = isMatch ? 'taken' : 'skipped'
      }
    } else {
      const stA = nodeBranchState(a)
      const stB = nodeBranchState(b)
      if (stA === 'skipped' || stB === 'skipped') state = 'skipped'
      else if (stA === 'taken' && (stB === 'taken' || b.kind === 'join')) state = 'taken'
    }

    const textLen = e.label ? (state === 'taken' ? e.label.length + 1.4 : e.label.length) : 0
    const badgeHalfW = Math.max(22, Math.round(textLen * 6.5 + 8))

    list.push({
      path,
      label: e.label,
      labelX: Math.round(labelX),
      labelY: Math.round(labelY),
      badgeHalfW,
      state
    })
  }

  return list
})

function edgeLabelFill(label: string, state: 'taken' | 'skipped' | 'neutral'): string {
  if (state === 'taken') return '#053B25'
  if (state === 'skipped') return '#0A1E30'
  return label === '满足' ? '#072E24' : '#2E1F0F'
}

function edgeLabelStroke(label: string, state: 'taken' | 'skipped' | 'neutral'): string {
  if (state === 'taken') return '#00E676'
  if (state === 'skipped') return '#345269'
  return label === '满足' ? '#2ECC71' : '#F39C12'
}

function edgeLabelTextColor(label: string, state: 'taken' | 'skipped' | 'neutral'): string {
  if (state === 'taken') return '#69FFAB'
  if (state === 'skipped') return '#61829B'
  return label === '满足' ? '#7DCEA0' : '#F8C471'
}

function conditionDecisionBadge(condId: string): string {
  const dec = store.activeRun.branch_decisions?.[condId]
  if (!dec) return '条件分支'
  return `已命中: ${dec.edge_label}`
}

// SVG Coordinate Conversion & Dragging with Movement Threshold
const draggingNode = ref<FlowGraphNode | null>(null)
let dragStartMouseX = 0
let dragStartMouseY = 0
let dragStartNodeX = 0
let dragStartNodeY = 0
let dragMoved = false

function clientToSvgPoint(ev: MouseEvent): { x: number; y: number } {
  const svg = flowSvgEl.value
  if (!svg) return { x: ev.clientX, y: ev.clientY }
  const rect = svg.getBoundingClientRect()
  if (rect.width <= 0 || rect.height <= 0) return { x: ev.clientX, y: ev.clientY }
  const scaleX = svgWidth.value / rect.width
  const scaleY = svgHeight.value / rect.height
  return {
    x: (ev.clientX - rect.left) * scaleX,
    y: (ev.clientY - rect.top) * scaleY
  }
}

function onNodeMouseDown(ev: MouseEvent, fn: FlowGraphNode) {
  selectedNodeId.value = fn.id
  if (fn.kind === 'stage_header' || fn.kind === 'join') return
  const pt = clientToSvgPoint(ev)
  draggingNode.value = fn
  dragStartMouseX = pt.x
  dragStartMouseY = pt.y
  dragStartNodeX = fn.x
  dragStartNodeY = fn.y
  dragMoved = false
}

function onDragMove(ev: MouseEvent) {
  if (!draggingNode.value) return
  const pt = clientToSvgPoint(ev)
  const dx = pt.x - dragStartMouseX
  const dy = pt.y - dragStartMouseY
  if (!dragMoved && Math.hypot(dx, dy) < 5) return
  dragMoved = true
  draggingNode.value.x = Math.max(135, Math.round(dragStartNodeX + dx))
  draggingNode.value.y = Math.max(45, Math.round(dragStartNodeY + dy))
}

function onDragEnd() {
  draggingNode.value = null
}

function onNodeClick(fn: FlowGraphNode) {
  selectedNodeId.value = fn.id
}

function onNodeDblClick(fn: FlowGraphNode) {
  if (fn.kind === 'stage_header' || fn.kind === 'join') return
  draggingNode.value = null
  selectedNodeId.value = fn.id
  modalMode.value = 'edit'
  modalTargetNode.value = fn
  modalVisible.value = true
}

function openAddEndModal() {
  modalMode.value = 'add'
  modalTargetNode.value = selectedNode.value
  modalVisible.value = true
}

function openEditSelectedModal() {
  if (!canEditSelected.value || !selectedNode.value) return
  modalMode.value = 'edit'
  modalTargetNode.value = selectedNode.value
  modalVisible.value = true
}

function openInsertAfterModal() {
  if (selectedNode.value) {
    modalMode.value = 'insert_after'
    modalTargetNode.value = selectedNode.value
  } else {
    modalMode.value = 'add'
    modalTargetNode.value = null
  }
  modalVisible.value = true
}

async function deleteSelectedNode() {
  const target = selectedNode.value
  if (!target || target.kind === 'stage_header' || target.kind === 'join') return

  const removeIds = new Set<string>([target.id])
  if (target.kind === 'condition') {
    removeIds.add(target.join_id || `JOIN_${target.id}`)
    // Recursively collect child nodes belonging to this condition block
    let added = true
    while (added) {
      added = false
      for (const n of store.flowGraph.nodes) {
        if (n.parent_if_id && removeIds.has(n.parent_if_id) && !removeIds.has(n.id)) {
          removeIds.add(n.id)
          if (n.kind === 'condition') {
            removeIds.add(n.join_id || `JOIN_${n.id}`)
          }
          added = true
        }
      }
    }
  }

  store.flowGraph.nodes = store.flowGraph.nodes.filter(n => !removeIds.has(n.id))
  store.flowGraph.edges = store.flowGraph.edges.filter(
    e => !removeIds.has(e.from) && !removeIds.has(e.to)
  )
  for (const rid of removeIds) {
    store.removeBreakpoint(rid)
  }
  selectedNodeId.value = ''
  await store.syncFlowToDsl()
}

function onEditorKeyDown(ev: KeyboardEvent) {
  if (modalVisible.value) return
  if (ev.key !== 'Delete' && ev.key !== 'Backspace') return
  const activeTag = (document.activeElement?.tagName || '').toUpperCase()
  if (['INPUT', 'TEXTAREA', 'SELECT'].includes(activeTag)) return
  if (canDeleteSelected.value) {
    ev.preventDefault()
    deleteSelectedNode()
  }
}

async function handleModalSubmit(payload: {
  node: FlowGraphNode
  branchPlacement: 'main' | 'then' | 'else'
}) {
  const { node: edited, branchPlacement } = payload

  if (modalMode.value === 'edit' && modalTargetNode.value) {
    const oldId = modalTargetNode.value.id
    const idx = store.flowGraph.nodes.findIndex(n => n.id === oldId)
    if (idx >= 0) {
      // If stage changed during edit, place at bottom of new stage
      if (edited.stage !== modalTargetNode.value.stage) {
        const stgNodes = store.flowGraph.nodes.filter(n => n.stage === edited.stage)
        const maxY = stgNodes.reduce((acc, n) => Math.max(acc, n.y), 80)
        for (const n of store.flowGraph.nodes) {
          if (n.y > maxY) n.y += 84
        }
        edited.y = maxY + 42
        delete edited.parent_if_id
        delete edited.parent_if_branch
      }
      store.flowGraph.nodes[idx] = edited
      // If a condition node ID was renamed, update child parent_if_id references
      if (edited.kind === 'condition' && oldId !== edited.id) {
        for (const n of store.flowGraph.nodes) {
          if (n.parent_if_id === oldId) n.parent_if_id = edited.id
          if (n.kind === 'join' && n.condition_id === oldId) {
            n.id = `JOIN_${edited.id}`
            n.condition_id = edited.id
          }
        }
      }
    }
  } else if (modalMode.value === 'insert_after' && modalTargetNode.value) {
    const anchor = modalTargetNode.value
    edited.stage = anchor.stage
    let insertAfterY = anchor.y

    if (anchor.kind === 'condition') {
      if (branchPlacement === 'then' || branchPlacement === 'else') {
        edited.parent_if_id = anchor.id
        edited.parent_if_branch = branchPlacement
        edited.x = branchPlacement === 'then' ? anchor.x - 160 : anchor.x + 160
        insertAfterY = anchor.y + 10
      } else {
        // Insert after the condition's JOIN node on the enclosing scope
        const joinNode = store.flowGraph.nodes.find(
          n => n.id === (anchor.join_id || `JOIN_${anchor.id}`)
        )
        insertAfterY = joinNode ? joinNode.y : anchor.y + 120
        if (anchor.parent_if_id) {
          edited.parent_if_id = anchor.parent_if_id
          edited.parent_if_branch = anchor.parent_if_branch
        } else {
          delete edited.parent_if_id
          delete edited.parent_if_branch
        }
      }
    } else if (anchor.kind === 'join') {
      if (anchor.parent_if_id) {
        edited.parent_if_id = anchor.parent_if_id
        edited.parent_if_branch = anchor.parent_if_branch
      }
      insertAfterY = anchor.y
    } else {
      if (anchor.parent_if_id) {
        edited.parent_if_id = anchor.parent_if_id
        edited.parent_if_branch = anchor.parent_if_branch
      }
      insertAfterY = anchor.y
    }

    for (const n of store.flowGraph.nodes) {
      if (n.y > insertAfterY) {
        n.y += 84
      }
    }
    edited.y = insertAfterY + 42
    store.flowGraph.nodes.push(edited)
  } else {
    // Append at bottom of target stage
    const stageNodes = store.flowGraph.nodes.filter(n => n.stage === edited.stage)
    const maxY = stageNodes.reduce((acc, n) => Math.max(acc, n.y), 100)
    for (const n of store.flowGraph.nodes) {
      if (n.y > maxY) n.y += 84
    }
    edited.x = 420
    edited.y = maxY + 48
    delete edited.parent_if_id
    delete edited.parent_if_branch
    store.flowGraph.nodes.push(edited)
  }

  modalVisible.value = false
  selectedNodeId.value = edited.id
  await store.syncFlowToDsl()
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
  if (fn.kind === 'join') return '#002E4D'
  if (store.activeRun.debug?.is_paused && store.activeRun.debug?.step_id === fn.id) return '#4D3200'
  const st = store.activeRun.step_statuses?.[fn.id]?.status
  if (st === 'running') return '#004B7A'
  if (st === 'passed') return '#0B3B28'
  if (st === 'failed') return '#4A1820'
  if (fn.kind === 'condition') return '#16284C'
  return '#002540'
}

function nodeStroke(fn: FlowGraphNode): string {
  if (fn.kind === 'stage_header') return '#4DCAD2'
  if (store.activeRun.debug?.is_paused && store.activeRun.debug?.step_id === fn.id) return '#FFA500'
  const bState = nodeBranchState(fn)
  const st = store.activeRun.step_statuses?.[fn.id]?.status
  if (st === 'running') return '#4DCAD2'
  if (st === 'failed') return '#FF5555'
  if (bState === 'taken' || st === 'passed') return '#00E676'
  if (fn.kind === 'condition') return '#F4D03F'
  if (fn.kind === 'join') return '#3A7CA5'
  if (fn.kind === 'fault') return '#E67E22'
  if (fn.kind === 'assertion') return '#58D68D'
  return '#07598A'
}

function nodeStrokeWidth(fn: FlowGraphNode): number {
  if (isCurrentOrPaused(fn.id)) return 2.8
  if (nodeBranchState(fn) === 'taken') return 2.3
  return 1.4
}

function nodeTooltip(fn: FlowGraphNode): string {
  if (fn.kind === 'condition') {
    const dec = store.activeRun.branch_decisions?.[fn.id]
    const decStr = dec ? `\n运行期求值: ${dec.edge_label} (${dec.detail})` : ''
    return `[${fn.id}] 条件分支: ${fn.label}${decStr}\n(双击可编辑条件表达式)`
  }
  const detail = store.activeRun.step_statuses?.[fn.id]?.detail
  return `[${fn.id}] ${fn.label}${detail ? '\n' + detail : ''}`
}

function kindLabel(k: string): string {
  if (k === 'assertion') return '断言'
  if (k === 'fault') return '故障'
  if (k === 'wait') return '等待'
  if (k === 'condition') return '分支'
  return '操作'
}

function kindBadgeColor(k: string): string {
  if (k === 'assertion') return '#58D68D'
  if (k === 'fault') return '#F5B041'
  if (k === 'condition') return '#FFD166'
  return '#8CC2E8'
}

function truncateLabel(s: string, maxLen: number): string {
  if (!s) return ''
  return s.length > maxLen ? s.slice(0, maxLen - 1) + '…' : s
}

function jumpToDiagnostic(d: CompilerDiagnostic) {
  dslEditorRef.value?.jumpToLine(d.line, d.column || 1)
}

function insertSelectedTreePath() {
  if (!store.selectedTreePath) return
  const n = store.selectedTreeNode
  const owner = n?.platform || (store.selectedNodeName !== 'ALL' ? store.selectedNodeName : '1号无人艇')
  if (n?.resourceType === 'Command') {
    store.appendDslSnippet(`  步骤 S_NEW [${owner}] 调用 ${store.selectedTreePath} {}`)
  } else {
    store.appendDslSnippet(`  步骤 A_NEW [${owner}] 断言 ${store.selectedTreePath} == 1 限时 5000ms`)
  }
}

function insertConditionTemplate() {
  store.appendDslSnippet(
    `  如果 IF_CHK (/root/1号无人艇/CRMS业务状态/业务服务在线 == 1) {\n` +
    `    步骤 T_OK [1号无人艇] 断言 /root/1号无人艇/故障注入控制/当前激活故障数 == 0\n` +
    `  } 否则 {\n` +
    `    步骤 T_FIX [1号无人艇] 调用 /root/1号无人艇/故障注入控制/清除全部故障 {}\n` +
    `  }`
  )
}

function insertAssertionTemplate() {
  store.appendDslSnippet(`  步骤 A_CHK [1号无人艇] 断言 /root/1号无人艇/CRMS业务状态/业务服务在线 == 1 限时 5000ms`)
}

function insertFaultTemplate() {
  store.appendDslSnippet(
    `  步骤 F_NET [1号无人艇] 注入故障 /root/1号无人艇/故障注入控制/注入网卡延迟与丢包 { delay_ms: 100, jitter_ms: 15, loss_pct: 5.0, duration_ms: 4000 }`
  )
}
</script>

<style scoped>
.editor-view {
  flex: 1;
  display: flex;
  flex-direction: column;
  overflow: hidden;
  outline: none;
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
  padding: 6px 12px;
  background: var(--bg-panel);
  border-bottom: 1px solid var(--border);
  display: flex;
  align-items: center;
  justify-content: space-between;
  flex-wrap: wrap;
  gap: 6px;
  font-size: 12.5px;
  color: var(--text-bright);
}

.pane-title-col {
  display: flex;
  flex-direction: column;
  gap: 1px;
}

.pane-tip {
  font-size: 10.5px;
  color: var(--text-dim);
}

.node-action-bar {
  display: flex;
  align-items: center;
  gap: 5px;
  flex-wrap: wrap;
}

.sel-pill {
  font-family: var(--font-mono);
  font-size: 11px;
  color: #8BE9FD;
  background: rgba(77, 202, 210, 0.14);
  border: 1px solid rgba(77, 202, 210, 0.35);
  padding: 1px 7px;
  border-radius: 10px;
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
  cursor: pointer;
  transition: opacity 0.2s ease;
}

.flow-node-g.is-dimmed {
  opacity: 0.44;
}

.bp-toggle {
  cursor: pointer;
}

.snippet-bar {
  display: flex;
  gap: 5px;
  flex-wrap: wrap;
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
.mini-btn:hover:not(:disabled) {
  border-color: var(--accent);
  color: #FFFFFF;
}
.mini-btn.danger {
  color: #FF8888;
  border-color: rgba(255, 85, 85, 0.45);
}
.mini-btn.danger:hover:not(:disabled) {
  border-color: #FF5555;
  background: rgba(204, 51, 51, 0.22);
}
.mini-btn:disabled { opacity: 0.38; cursor: not-allowed; }

.diag-panel {
  height: 118px;
  background: var(--bg-tertiary);
  border-top: 1px solid var(--border-light);
  display: flex;
  flex-direction: column;
  flex-shrink: 0;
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
  padding: 3px 4px;
  border-radius: 3px;
  cursor: pointer;
}
.diag-row:hover {
  background: rgba(77, 202, 210, 0.12);
}
.diag-row.error { color: #FF7070; }
.diag-row.warning { color: #FFBE55; }
.diag-line { flex-shrink: 0; text-decoration: underline; }
.diag-sev { flex-shrink: 0; font-weight: 700; }
</style>
