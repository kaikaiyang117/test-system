<template>
  <div class="step1-workspace">
    <!-- Sleek Single-Row Cluster Header -->
    <header class="topo-flat-header">
      <div class="tfh-left">
        <h2 class="tfh-title">集群节点</h2>
        <div class="tfh-stats tabular-nums">
          <span class="tfh-stat">
            <i class="st-dot" :class="allNodesOnline ? 'ok' : 'warn'"></i>
            <span>{{ store.onlineNodeCount }}/{{ store.nodes.length }} 在线</span>
          </span>
          <span class="tfh-dot">·</span>
          <span class="tfh-stat">
            <span>{{ runningBusinessContainerCount }}/{{ totalBusinessNodeCount }} 服务运行</span>
          </span>
          <template v-if="simNode">
            <span class="tfh-dot">·</span>
            <span class="tfh-stat">
              <span>{{ simNode.name }}：{{ simNodeStatusLabel }}</span>
            </span>
          </template>
          <template v-if="totalClusterFaults > 0">
            <span class="tfh-dot">·</span>
            <span class="tfh-stat is-fault">
              <i class="st-dot warn"></i>
              <span>{{ totalClusterFaults }} 项激活故障</span>
            </span>
          </template>
        </div>
      </div>

      <div class="tfh-right">
        <!-- Environment Actions Consolidated Dropdown -->
        <div ref="envMenuRef" class="env-menu-wrap">
          <button
            type="button"
            class="asm-btn"
            :disabled="Boolean(assemblyBusy) || probingAll"
            @click="envMenuOpen = !envMenuOpen"
          >
            <span>{{ assemblyBusy ? '环境操作执行中…' : '环境操作' }}</span>
            <span class="caret">▾</span>
          </button>

          <div v-if="envMenuOpen" class="env-dropdown" role="menu">
            <template v-if="store.assemblyPresets.length > 0">
              <div class="ed-group-lbl">环境初始化预设</div>
              <button
                v-for="preset in store.assemblyPresets"
                :key="preset.id"
                type="button"
                class="ed-item"
                @click="envMenuOpen = false; runAssemblyPreset(preset)"
              >
                {{ preset.label }}
              </button>
              <div class="ed-divider"></div>
            </template>
            <button
              type="button"
              class="ed-item"
              @click="envMenuOpen = false; clearAllOnlineNodeFaults()"
            >
              清除全部故障
            </button>
            <button
              type="button"
              class="ed-item"
              @click="envMenuOpen = false; probeAllClusterNodes()"
            >
              检查全部节点连接
            </button>
            <button
              type="button"
              class="ed-item"
              @click="envMenuOpen = false; refreshTopologyAndTree()"
            >
              刷新状态
            </button>
          </div>
        </div>

        <button
          type="button"
          class="asm-btn"
          :disabled="Boolean(store.activeRun.running)"
          @click="store.openClusterConfigDrawer('edit', store.activeProfileId)"
        >
          节点配置
        </button>

        <button
          type="button"
          class="cta-next-btn"
          @click="store.activeTab = 'editor'"
        >
          去编排 →
        </button>
      </div>
    </header>

    <!-- Live Multi-Step Assembly / Fault-Clear Progress Bar -->
    <div v-if="assemblyBusy" class="assembly-progress-strip">
      <div class="ap-main">
        <span class="btn-spinner"></span>
        <template v-if="activeAssemblyPreset">
          <strong class="ap-title">
            {{ activeAssemblyPreset.label }}
          </strong>
          <span class="ap-hint">
            {{ activeAssemblyPreset.progress_hint || '正在重置受控节点状态与协同配置' }} · 已耗时 {{ assemblyElapsedSec.toFixed(1) }}s...
          </span>
          <span class="ap-phase-pill">{{ assemblyStageSubHint }}</span>
        </template>
        <template v-else-if="assemblyBusy === 'CLEAR'">
          <strong class="ap-title">全节点故障恢复</strong>
          <span class="ap-hint">
            正在并发清除节点残留故障: {{ clearCompletedCount }} / {{ clearTotalCount }} 已完成
          </span>
        </template>
      </div>
      <div class="ap-track">
        <div
          v-if="assemblyBusy === 'CLEAR'"
          class="ap-fill"
          :style="{ width: clearProgressPct + '%' }"
        ></div>
        <div v-else class="ap-fill indeterminate"></div>
      </div>
    </div>

    <!-- Inline Assembly Feedback Banner -->
    <div
      v-if="assemblyFeedback"
      class="assembly-feedback-bar"
      :class="assemblyFeedback.ok ? 'is-ok' : 'is-err'"
    >
      <span class="fb-text">{{ assemblyFeedback.text }}</span>
      <button class="fb-close" @click="assemblyFeedback = null" aria-label="关闭提示">×</button>
    </div>

    <!-- Main Left (Star Topology + Health Table) & Right Integrated Resource Tree Split -->
    <div ref="step1BodyRef" class="step1-body">
      <div ref="leftColRef" class="topology-main-col">
        <!-- Star Topology SVG Card -->
        <div class="topo-canvas-card" :style="{ flex: `0 0 calc(${effectiveTopoTopRatio}% - 5px)` }">
          <div class="card-hdr">
            <div class="hdr-titles"><strong>连接拓扑</strong></div>
            <div class="topo-hdr-actions">
              <div class="topo-zoom-group" role="group" aria-label="星型拓扑视图缩放与平移复位">
                <button
                  type="button"
                  class="tz-btn"
                  :disabled="topoZoom <= TOPO_ZOOM_MIN + 0.001"
                  title="缩小拓扑视图 (Ctrl + 滚轮)"
                  @click="stepTopoZoom(-0.1)"
                >
                  −
                </button>
                <button
                  type="button"
                  class="tz-btn tz-pct"
                  title="当前缩放比例，点击恢复 100%"
                  @click="setTopoZoom(1)"
                >
                  {{ Math.round(topoZoom * 100) }}%
                </button>
                <button
                  type="button"
                  class="tz-btn"
                  :disabled="topoZoom >= TOPO_ZOOM_MAX - 0.001"
                  title="放大拓扑视图 (Ctrl + 滚轮)"
                  @click="stepTopoZoom(0.1)"
                >
                  +
                </button>
                <button
                  type="button"
                  class="tz-btn tz-reset"
                  title="复位拓扑画布缩放与平移位置"
                  @click="resetTopoView"
                >
                  复位
                </button>
              </div>
              
            </div>
          </div>

          <svg
            ref="starSvgRef"
            class="star-svg"
            :class="{ 'is-panning': isTopoPanning }"
            viewBox="0 0 920 420"
            @mousedown="onStarSvgMouseDown"
            @wheel="onStarSvgWheel"
          >
            <defs>
              <radialGradient id="hubGlowLight" cx="50%" cy="50%" r="50%">
                <stop offset="0%" stop-color="rgba(29, 111, 226, 0.14)" />
                <stop offset="100%" stop-color="rgba(29, 111, 226, 0)" />
              </radialGradient>
            </defs>

            <g class="star-viewport-g" :transform="starViewportTransform">
              <!-- Subtle Orbit Guide -->
              <ellipse
                cx="460"
                cy="210"
                rx="315"
                ry="148"
                fill="none"
                stroke="#E2E8F0"
                stroke-width="1.2"
                stroke-dasharray="5,5"
              />

              <!-- Star Control Links (No port text clutter) -->
              <g v-for="pos in positionedNodes" :key="'link-' + pos.node.name">
                <line
                  x1="460"
                  y1="210"
                  :x2="pos.x"
                  :y2="pos.y"
                  :stroke="linkStrokeColor(pos.node)"
                  :stroke-width="store.selectedNodeName === pos.node.name ? 1.8 : 1.15"
                  :stroke-dasharray="pos.node.online ? 'none' : '5,4'"
                />
              </g>

              <!-- Center Orchestration Hub (Restrained Architectural Style) -->
              <g
                class="hub-group"
                tabindex="0"
                role="button"
                aria-label="测试中心，点击检视全局汇总资源树"
                @click="handleSelectTopoNode('ALL', false)"
                @keydown.enter.prevent="handleSelectTopoNode('ALL', false)"
                @keydown.space.prevent="handleSelectTopoNode('ALL', false)"
              >
                <rect
                  x="378"
                  y="180"
                  width="164"
                  height="60"
                  rx="8"
                  :fill="store.selectedNodeName === 'ALL' ? '#EFF6FF' : '#F8FAFC'"
                  :stroke="store.selectedNodeName === 'ALL' ? '#2563EB' : '#94A3B8'"
                  :stroke-width="store.selectedNodeName === 'ALL' ? 1.75 : 1.3"
                />
                <circle cx="425" cy="202" r="3.5" fill="#2563EB" />
                <text x="466" y="206" text-anchor="middle" font-size="13" font-weight="700" fill="#0F172A">
                  测试中心
                </text>
                <text x="460" y="225" text-anchor="middle" font-size="10.8" font-weight="500" fill="#64748B">
                  全局编排调度
                </text>
              </g>

              <!-- 8 Controlled Nodes -->
              <g
                v-for="pos in positionedNodes"
                :key="pos.node.name"
                class="managed-node"
                tabindex="0"
                role="button"
                :aria-label="`${pos.node.name} (${pos.node.online ? '在线' : '离线'})，点击检视节点资源树`"
                @click="handleSelectTopoNode(pos.node.name, true)"
                @keydown.enter.prevent="handleSelectTopoNode(pos.node.name, true)"
                @keydown.space.prevent="handleSelectTopoNode(pos.node.name, true)"
              >
                <rect
                  :x="pos.x - 92"
                  :y="pos.y - 33"
                  width="184"
                  height="66"
                  rx="7"
                  :fill="store.selectedNodeName === pos.node.name ? '#F8FAFF' : '#FFFFFF'"
                  :stroke="nodeStrokeColor(pos.node, pos.faults)"
                  :stroke-width="store.selectedNodeName === pos.node.name ? 1.75 : 1.1"
                />


                <!-- Online Indicator -->
                <circle
                  :cx="pos.x - 73"
                  :cy="pos.y - 14"
                  r="4.5"
                  :fill="pos.node.online ? '#16A34A' : '#DC2626'"
                />

                <!-- Node Name -->
                <text :x="pos.x - 62" :y="pos.y - 10" font-size="12.5" font-weight="700" fill="#0F172A">
                  {{ pos.node.name }}
                </text>

                <!-- Role Badge Pill -->
                <rect
                  :x="pos.x + 28"
                  :y="pos.y - 23"
                  width="56"
                  height="17"
                  rx="4"
                  :fill="typeBgColor(pos.node)"
                />
                <text
                  :x="pos.x + 56"
                  :y="pos.y - 11"
                  text-anchor="middle"
                  font-size="10.2"
                  font-weight="600"
                  :fill="typeTextColor(pos.node)"
                >
                  {{ typeBadge(pos.node) }}
                </text>

                <!-- Business Network IP -->
                <text :x="pos.x - 76" :y="pos.y + 7" font-size="10.5" fill="#475569">
                  {{ pos.node.ip }}
                </text>

                <!-- Container CPU% & Memory MB -->
                <text :x="pos.x - 76" :y="pos.y + 23" font-size="10.5" fill="#64748B">
                  CPU {{ fmtNodeCpu(pos.node) }} · 内存 {{ fmtNodeMem(pos.node) }}
                </text>

                <!-- Orange Active Fault Badge (only when active faults > 0) -->
                <g v-if="pos.faults > 0">
                  <rect
                    :x="pos.x + 24"
                    :y="pos.y - 42"
                    width="64"
                    height="17"
                    rx="8.5"
                    fill="#FFF7ED"
                    stroke="#EA580C"
                    stroke-width="1.2"
                  />
                  <text
                    :x="pos.x + 56"
                    :y="pos.y - 30"
                    text-anchor="middle"
                    font-size="10.2"
                    font-weight="700"
                    fill="#C2410C"
                  >
                    故障 ×{{ pos.faults }}
                  </text>
                </g>
              </g>
            </g>
          </svg>
        </div>

        <PaneSplitter
          direction="horizontal"
          title="上下拖拽调节拓扑视图与节点健康状态表的高度比例（双击恢复默认）"
          @drag-start="onTopoRowSplitStart"
          @drag-move="onTopoRowSplitMove"
          @reset="resetTopoTopRatio"
        />

        <!-- Bottom Controlled Node Health Table -->
        <div class="node-table-card">
          <div class="card-hdr">
            <div class="hdr-titles">
              <strong>节点列表</strong></div>
          </div>
          <div class="table-wrap">
            <table class="node-grid">
              <thead>
                <tr>
                  <th>节点名称</th>
                  <th>分类</th>
                  <th>节点职责</th>
                  <th>地址</th>
                  <th>运行状态</th>
                  <th>CPU / 内存占用</th>
                  <th>连接</th>
                </tr>
              </thead>
              <tbody>
                <tr
                  v-for="n in store.nodes"
                  :key="n.name"
                  tabindex="0"
                  :class="{ selected: store.selectedNodeName === n.name }"
                  @click="store.selectNode(n.name, true)"
                  @keydown.enter.prevent="store.selectNode(n.name, true)"
                  @keydown.space.prevent="store.selectNode(n.name, true)"
                >
                  <td class="bold nowrap-cell">
                    <span>{{ n.name }}</span>
                    <span v-if="activeFaultMap[n.name] > 0" class="row-fault-tag">
                      激活故障 {{ activeFaultMap[n.name] }}
                    </span>
                  </td>
                  <td class="nowrap-cell">
                    <span
                      class="role-tag"
                      :style="{ background: typeBgColor(n), color: typeTextColor(n) }"
                    >
                      {{ typeBadge(n) }}
                    </span>
                  </td>
                  <td class="ellipsis-cell" :title="sanitizeDisplayText(n.role)">{{ sanitizeDisplayText(n.role) }}</td>
                  <td class="mono nowrap-cell">{{ n.ip }}</td>
                  <td class="svc-cell ellipsis-cell" :title="formatServiceStatus(n)">{{ formatServiceStatus(n) }}</td>
                  <td class="mono nowrap-cell">{{ fmtNodeCpu(n) }} / {{ fmtNodeMem(n) }}</td>
                  <td class="nowrap-cell">
                    <span class="calm-conn" :class="{ on: n.online }">
                      <i class="st-dot" :class="n.online ? 'ok' : 'off'"></i>
                      {{ n.online ? '在线' : '离线' }}
                    </span>
                  </td>
                </tr>
              </tbody>
            </table>
          </div>
        </div>
      </div>


    </div>
  </div>
</template>

<script setup lang="ts">
import { ref, computed, onUnmounted } from 'vue'
import { useTestPlatformStore } from '@/stores/testPlatform'
import { forwardManualCommand, probeManagedNode } from '@/services/centerApi'
import { unwrapVariant } from '@/services/variant'
import { sanitizeDisplayText } from '@/utils/displayFormatters'
import { requestConfirm, pushToast } from '@/utils/uxFeedback'
import { useDismissibleLayer } from '@/utils/useDismissibleLayer'
import type { ManagedNodeStatus, AssemblyPresetConfig } from '@/types/platform'
import type { TreeNode } from '@/types/tree'
import PaneSplitter from '@/components/common/PaneSplitter.vue'
import { clampSize, useElementSize, usePersistedPaneSize } from '@/utils/resizableLayout'

const store = useTestPlatformStore()

const envMenuOpen = ref(false)
const envMenuRef = ref<HTMLElement | null>(null)
useDismissibleLayer(envMenuOpen, {
  onClose: () => { envMenuOpen.value = false },
  outsideContainerRef: envMenuRef,
  restoreFocus: false
})
const probingAll = ref(false)

async function probeAllClusterNodes() {
  if (probingAll.value || store.nodes.length === 0) return
  probingAll.value = true
  try {
    const results = await Promise.all(
      store.nodes.map((n) =>
        probeManagedNode(store.centerHost, {
          node_name: n.name,
          profile_id: store.activeProfileId
        }).catch((e) => ({ ok: false, node_name: n.name, summary: String(e) }))
      )
    )
    const onlineCnt = results.filter((r: any) => Boolean(r.online ?? r.agent_online)).length
    const totalAttrs = results.reduce((acc: number, r: any) => acc + Number(r.sut_attr_count ?? r.resolved_attribute_count ?? 0), 0)
    const totalCmds = results.reduce((acc: number, r: any) => acc + Number(r.station_cmd_count ?? r.resolved_command_count ?? 0), 0)
    const warnNodes = results.filter((r: any) => Array.isArray(r.warnings) && r.warnings.length > 0)
    const msg = `已完成 ${results.length} 个受控节点挂载探测：在线代理 ${onlineCnt}/${results.length}，汇聚只读属性 ${totalAttrs} 项、受控指令 ${totalCmds} 项${warnNodes.length > 0 ? `（${warnNodes.length} 个节点存在待关注提示）` : '，双目录子树全部就绪'}`
    assemblyFeedback.value = { ok: onlineCnt === results.length, text: msg }
    pushToast({
      title: '全集群节点与子树挂载探测完成',
      detail: msg,
      tone: onlineCnt === results.length ? 'success' : 'warn'
    })
  } finally {
    probingAll.value = false
  }
}
const step1BodyRef = ref<HTMLElement | null>(null)
const leftColRef = ref<HTMLElement | null>(null)
const starSvgRef = ref<SVGSVGElement | null>(null)

const { width: step1BodyWidth } = useElementSize(step1BodyRef, 1440, 820)
const { height: leftColHeight } = useElementSize(leftColRef, 1020, 760)

const TOPO_VIEWBOX_W = 920
const TOPO_VIEWBOX_H = 420
const TOPO_CENTER_X = 460
const TOPO_CENTER_Y = 210
const TOPO_ZOOM_MIN = 0.65
const TOPO_ZOOM_MAX = 1.8
const TOPO_PAN_THRESHOLD_PX = 4

const topoPanX = ref(0)
const topoPanY = ref(0)
const topoZoom = ref(1.0)
const isTopoPanning = ref(false)

let topoPointerActive = false
let topoPanMoved = false
let suppressNextTopoClick = false
let topoDragStartX = 0
let topoDragStartY = 0
let topoOriginPanX = 0
let topoOriginPanY = 0
let topoPxPerUnit = 1
let topoSuppressTimer: ReturnType<typeof setTimeout> | null = null

const starViewportTransform = computed(() => {
  const z = topoZoom.value
  const tx = Number((topoPanX.value + TOPO_CENTER_X * (1 - z)).toFixed(2))
  const ty = Number((topoPanY.value + TOPO_CENTER_Y * (1 - z)).toFixed(2))
  return `translate(${tx}, ${ty}) scale(${z})`
})

function clampTopoZoom(val: number): number {
  const clamped = Math.min(TOPO_ZOOM_MAX, Math.max(TOPO_ZOOM_MIN, val))
  return Math.round(clamped * 100) / 100
}

function measureStarSvgMetrics() {
  const svgEl = starSvgRef.value
  if (!svgEl) {
    return { rect: null as DOMRect | null, pxPerUnit: 1, padX: 0, padY: 0 }
  }
  const rect = svgEl.getBoundingClientRect()
  const pxPerUnit = Math.max(
    0.05,
    Math.min(rect.width / TOPO_VIEWBOX_W, rect.height / TOPO_VIEWBOX_H)
  )
  const padX = (rect.width - TOPO_VIEWBOX_W * pxPerUnit) / 2
  const padY = (rect.height - TOPO_VIEWBOX_H * pxPerUnit) / 2
  return { rect, pxPerUnit, padX, padY }
}

function applyTopoZoomAnchored(nextZoomRaw: number, clientX?: number, clientY?: number) {
  const oldZoom = topoZoom.value
  const nextZoom = clampTopoZoom(nextZoomRaw)
  if (Math.abs(nextZoom - oldZoom) < 0.001) return

  if (clientX !== undefined && clientY !== undefined) {
    const { rect, pxPerUnit, padX, padY } = measureStarSvgMetrics()
    if (rect) {
      const vx = (clientX - rect.left - padX) / pxPerUnit
      const vy = (clientY - rect.top - padY) / pxPerUnit
      const wx = (vx - topoPanX.value - TOPO_CENTER_X * (1 - oldZoom)) / oldZoom
      const wy = (vy - topoPanY.value - TOPO_CENTER_Y * (1 - oldZoom)) / oldZoom
      topoPanX.value = vx - wx * nextZoom - TOPO_CENTER_X * (1 - nextZoom)
      topoPanY.value = vy - wy * nextZoom - TOPO_CENTER_Y * (1 - nextZoom)
    }
  }

  topoZoom.value = nextZoom
}

function stepTopoZoom(delta: number) {
  applyTopoZoomAnchored(topoZoom.value + delta)
}

function setTopoZoom(target: number) {
  applyTopoZoomAnchored(target)
}

function resetTopoView() {
  topoPanX.value = 0
  topoPanY.value = 0
  topoZoom.value = 1.0
}

function onStarSvgWheel(ev: WheelEvent) {
  if (!ev.ctrlKey && !ev.metaKey) return
  ev.preventDefault()
  const delta = ev.deltaY < 0 ? 0.1 : -0.1
  applyTopoZoomAnchored(topoZoom.value + delta, ev.clientX, ev.clientY)
}

function detachTopoPanListeners() {
  window.removeEventListener('mousemove', onTopoMouseMove)
  window.removeEventListener('mouseup', onTopoMouseUp)
}

function onStarSvgMouseDown(ev: MouseEvent) {
  if (ev.button !== 0 && ev.button !== 1) return
  if (ev.button === 1) {
    ev.preventDefault()
  }

  const { pxPerUnit } = measureStarSvgMetrics()
  topoPointerActive = true
  topoPanMoved = false
  topoDragStartX = ev.clientX
  topoDragStartY = ev.clientY
  topoOriginPanX = topoPanX.value
  topoOriginPanY = topoPanY.value
  topoPxPerUnit = pxPerUnit

  detachTopoPanListeners()
  window.addEventListener('mousemove', onTopoMouseMove)
  window.addEventListener('mouseup', onTopoMouseUp)
}

function onTopoMouseMove(ev: MouseEvent) {
  if (!topoPointerActive) return
  const dxPx = ev.clientX - topoDragStartX
  const dyPx = ev.clientY - topoDragStartY

  if (!topoPanMoved && Math.hypot(dxPx, dyPx) >= TOPO_PAN_THRESHOLD_PX) {
    topoPanMoved = true
    isTopoPanning.value = true
  }
  if (topoPanMoved) {
    ev.preventDefault()
    topoPanX.value = topoOriginPanX + dxPx / topoPxPerUnit
    topoPanY.value = topoOriginPanY + dyPx / topoPxPerUnit
  }
}

function onTopoMouseUp() {
  detachTopoPanListeners()
  const didPan = topoPanMoved
  topoPointerActive = false
  topoPanMoved = false
  isTopoPanning.value = false

  if (didPan) {
    suppressNextTopoClick = true
    if (topoSuppressTimer) clearTimeout(topoSuppressTimer)
    topoSuppressTimer = setTimeout(() => {
      suppressNextTopoClick = false
      topoSuppressTimer = null
    }, 80)
  }
}

function handleSelectTopoNode(nodeName: string, expandTree: boolean) {
  if (suppressNextTopoClick) {
    suppressNextTopoClick = false
    return
  }
  store.selectNode(nodeName, expandTree)
}

const {
  size: rightTreeWidth,
  setSize: setRightTreeWidth,
  resetSize: resetRightTreeWidth
} = usePersistedPaneSize('layout.step1.treeWidth', 368, 250, 780)

const {
  size: topoTopRatio,
  setSize: setTopoTopRatio,
  resetSize: resetTopoTopRatio
} = usePersistedPaneSize('layout.step1.topoTopPct', 56, 24, 78)

const effectiveRightTreeWidth = computed(() =>
  clampSize(
    rightTreeWidth.value,
    250,
    Math.max(250, Math.min(780, Math.round(step1BodyWidth.value - 380)))
  )
)

const effectiveTopoTopRatio = computed(() => {
  const totalH = Math.max(340, leftColHeight.value)
  const minPct = Math.min(46, Math.max(24, (165 / totalH) * 100))
  const maxPct = Math.max(54, Math.min(78, ((totalH - 145) / totalH) * 100))
  return clampSize(topoTopRatio.value, minPct, maxPct)
})

let treeSplitOrigin = 368
function onTreeSplitStart() {
  treeSplitOrigin = effectiveRightTreeWidth.value
}
function onTreeSplitMove(offsetPx: number) {
  const bodyW = step1BodyRef.value?.clientWidth || step1BodyWidth.value || 1440
  setRightTreeWidth(treeSplitOrigin - offsetPx, Math.max(250, bodyW - 380))
}

let topoRowSplitOrigin = 56
function onTopoRowSplitStart() {
  topoRowSplitOrigin = effectiveTopoTopRatio.value
}
function onTopoRowSplitMove(offsetPx: number) {
  const colH = leftColRef.value?.clientHeight || leftColHeight.value || 720
  const deltaPct = (offsetPx / Math.max(240, colH)) * 100
  setTopoTopRatio(topoRowSplitOrigin + deltaPct)
}

const assemblyBusy = ref<string>('')
const activeAssemblyPreset = computed<AssemblyPresetConfig | null>(
  () => store.assemblyPresets.find((p) => p.id === assemblyBusy.value) || null
)
const assemblyFeedback = ref<{ ok: boolean; text: string } | null>(null)
const assemblyElapsedSec = ref(0)
const clearCompletedCount = ref(0)
const clearTotalCount = ref(0)
let assemblyTickTimer: ReturnType<typeof setInterval> | null = null

function startAssemblyTimer() {
  stopAssemblyTimer()
  const startedAt = Date.now()
  assemblyElapsedSec.value = 0
  assemblyTickTimer = setInterval(() => {
    assemblyElapsedSec.value = Math.max(0, (Date.now() - startedAt) / 1000)
  }, 100)
}

function stopAssemblyTimer() {
  if (assemblyTickTimer) {
    clearInterval(assemblyTickTimer)
    assemblyTickTimer = null
  }
}

onUnmounted(() => {
  stopAssemblyTimer()
  detachTopoPanListeners()
  if (topoSuppressTimer) {
    clearTimeout(topoSuppressTimer)
    topoSuppressTimer = null
  }
})

const assemblyStageSubHint = computed(() => {
  if (assemblyElapsedSec.value < 1.5) return '阶段 1/3 · 下发重置指令与停止旧态'
  if (assemblyElapsedSec.value < 4.5) return '阶段 2/3：下发节点预设角色与装配参数'
  return '阶段 3/3 · 校验业务服务在线与资源树同步'
})

const clearProgressPct = computed(() => {
  if (clearTotalCount.value <= 0) return 0
  return Math.min(100, Math.round((clearCompletedCount.value / clearTotalCount.value) * 100))
})

function lookupTreeAttr(root: TreeNode | null, targetPath: string): string | null {
  if (!root) return null
  const walk = (node: TreeNode, parentPath: string): string | null => {
    const rawName = node.resourceName || node.name || ''
    const curPath = node.path
      ? node.path
      : parentPath
        ? `${parentPath}/${rawName}`
        : `/${rawName}`
    if (curPath === targetPath && node.resourceType === 'Attribute' && node.data !== undefined) {
      return unwrapVariant(node.data)
    }
    if (Array.isArray(node.children)) {
      for (const ch of node.children) {
        const found = walk(ch, curPath === '/' ? '' : curPath)
        if (found !== null) return found
      }
    }
    return null
  }
  return walk(root, '')
}

function readGlobalOrCurrentAttr(path: string): string | null {
  return lookupTreeAttr(store.globalTree, path) ?? lookupTreeAttr(store.currentTree, path)
}

const activeFaultMap = computed<Record<string, number>>(() => {
  const map: Record<string, number> = {}
  for (const n of store.nodes) {
    const raw =
      readGlobalOrCurrentAttr(`/root/${n.name}/测试站组件/网络链路控制/当前激活故障数`) ??
      readGlobalOrCurrentAttr(`/root/${n.name}/故障注入控制/当前激活故障数`) ??
      findNodeSubAttrByLeaf(n.name, '当前激活故障数')
    const num = raw !== null ? Number(raw) : 0
    map[n.name] = Number.isFinite(num) && num > 0 ? Math.round(num) : 0
  }
  return map
})

const totalClusterFaults = computed(() =>
  Object.values(activeFaultMap.value).reduce((acc, v) => acc + v, 0)
)

const allNodesOnline = computed(
  () => store.nodes.length > 0 && store.onlineNodeCount === store.nodes.length
)

function findNodeSubAttrByLeaf(nodeName: string, leafName: string): string | null {
  const roots = [store.globalTree, store.currentTree]
  for (const r of roots) {
    if (!r) continue
    const prefix = `/root/${nodeName}/`
    const walk = (node: TreeNode, parentPath: string): string | null => {
      const rawName = node.resourceName || node.name || ''
      const curPath = node.path
        ? node.path
        : parentPath
          ? `${parentPath}/${rawName}`
          : `/${rawName}`
      if (
        curPath.startsWith(prefix) &&
        rawName === leafName &&
        node.resourceType === 'Attribute' &&
        node.data !== undefined
      ) {
        return unwrapVariant(node.data)
      }
      if (Array.isArray(node.children)) {
        for (const ch of node.children) {
          const hit = walk(ch, curPath === '/' ? '' : curPath)
          if (hit !== null) return hit
        }
      }
      return null
    }
    const found = walk(r, '')
    if (found !== null) return found
  }
  return null
}

function resolveNodeInstanceState(n: ManagedNodeStatus): string {
  const hmProc = n.host_metrics?.process_state
  if (hmProc && hmProc !== 'not_applicable') return hmProc
  const hmCont = n.host_metrics?.crms_container_state
  if (hmCont && hmCont !== 'not_applicable') return hmCont
  for (const leaf of ['业务进程状态', '业务容器运行状态', '容器运行状态', '服务单元状态', '仿真进程状态']) {
    const val = findNodeSubAttrByLeaf(n.name, leaf)
    if (val && val !== 'not_applicable') return val
  }
  return ''
}

const simNode = computed(
  () => store.nodes.find((n) => n.type === 'SIM') || null
)
const simNodeOnline = computed(() => Boolean(simNode.value?.online))

const businessNodes = computed(() =>
  simNode.value ? store.nodes.filter((n) => n.type !== 'SIM') : store.nodes
)
const totalBusinessNodeCount = computed(() => businessNodes.value.length)
const runningBusinessContainerCount = computed(
  () => businessNodes.value.filter((n) => n.online && resolveNodeInstanceState(n) === 'running').length
)
const allBusinessContainersRunning = computed(
  () =>
    businessNodes.value.length > 0 &&
    runningBusinessContainerCount.value === businessNodes.value.length
)

const simNodeStatusLabel = computed(() => {
  if (!simNode.value) return '未加载'
  if (!simNode.value.online) return '离线'
  const proc =
    findNodeSubAttrByLeaf(simNode.value.name, '仿真进程状态') ??
    resolveNodeInstanceState(simNode.value)
  if (proc === 'running') return '运行中'
  return '就绪'
})

const positionedNodes = computed(() => {
  const list = store.nodes
  const count = list.length || 1
  const cx = 460
  const cy = 210
  const rx = 318
  const ry = 148
  return list.map((node, idx) => {
    const angle = -Math.PI / 2 + (2 * Math.PI * idx) / count
    return {
      node,
      faults: activeFaultMap.value[node.name] || 0,
      x: Math.round(cx + rx * Math.cos(angle)),
      y: Math.round(cy + ry * Math.sin(angle))
    }
  })
})

function resolveCustomHexColor(n: ManagedNodeStatus): string {
  const raw = (n.lane_color || n.config?.lane_color || '').trim()
  return /^#[0-9a-fA-F]{6}$/.test(raw) ? raw : '#1D6FE2'
}

function hexToSoftBg(hex: string): string {
  const r = parseInt(hex.slice(1, 3), 16)
  const g = parseInt(hex.slice(3, 5), 16)
  const b = parseInt(hex.slice(5, 7), 16)
  const mix = (c: number) => Math.round(c * 0.14 + 255 * 0.86)
  return `rgb(${mix(r)}, ${mix(g)}, ${mix(b)})`
}

function typeBadge(n: ManagedNodeStatus): string {
  const cat = (n.category_label || n.config?.category_label || '').trim().replace(/节点$/, '')
  if (cat) return cat.slice(0, 4)
  const t = n.type || 'RPI'
  if (t === 'VIS') return '岸基指挥'
  if (t === 'SIM') return '环境仿真'
  return '业务节点'
}

function typeBgColor(_n: ManagedNodeStatus): string {
  return '#F1F5F9'
}

function typeTextColor(_n: ManagedNodeStatus): string {
  return '#475569'
}

function linkStrokeColor(n: ManagedNodeStatus): string {
  if (!n.online) return '#E2E8F0'
  if (store.selectedNodeName === n.name) return '#2563EB'
  return '#CBD5E1'
}

function nodeStrokeColor(n: ManagedNodeStatus, faults: number): string {
  if (!n.online) return '#EF4444'
  if (store.selectedNodeName === n.name) return '#2563EB'
  if (faults > 0) return '#F59E0B'
  return '#CBD5E1'
}

function fmtNodeCpu(n: ManagedNodeStatus): string {
  const hm = n.host_metrics
  if (!hm) return '-'
  const instCpu = hm.process_cpu_percent ?? hm.container_cpu_percent
  const val = n.type !== 'SIM' && instCpu !== undefined ? instCpu : hm.cpu_percent
  if (val === undefined || val === null) return '-'
  return `${val.toFixed(1)}%`
}

function fmtNodeMem(n: ManagedNodeStatus): string {
  const hm = n.host_metrics
  if (!hm) return '-'
  const instMem = hm.process_mem_mb ?? hm.container_mem_mb
  const instState = hm.process_state ?? hm.crms_container_state
  if (
    n.type !== 'SIM' &&
    instMem !== undefined &&
    instState !== 'not_applicable'
  ) {
    return `${instMem.toFixed(1)} MB`
  }
  if (hm.mem_percent !== undefined && hm.mem_percent !== null) {
    return `${hm.mem_percent.toFixed(1)}%`
  }
  return '-'
}

function formatServiceStatus(n: ManagedNodeStatus): string {
  if (!n.online) return '节点离线'
  if (n.type === 'SIM') {
    const proc =
      findNodeSubAttrByLeaf(n.name, '仿真进程状态') ??
      resolveNodeInstanceState(n)
    return proc === 'running' ? '仿真引擎运行中' : '仿真守护就绪'
  }
  const rawState = resolveNodeInstanceState(n)
  const svcOnline =
    findNodeSubAttrByLeaf(n.name, '业务服务在线') ??
    findNodeSubAttrByLeaf(n.name, '服务在线')
  if (rawState === 'running') {
    if (svcOnline === '1' || svcOnline === 'true') return sanitizeDisplayText('运行中 · 服务正常')
    return sanitizeDisplayText('运行中 (running)')
  }
  if (rawState === 'paused') {
    return '业务实例已暂停 (paused)'
  }
  if (!rawState || rawState === 'not_applicable') return '-'
  return sanitizeDisplayText(rawState)
}

async function refreshTopologyAndTree() {
  await Promise.all([
    store.refreshClusterStatus(),
    store.loadResourceTree(true),
    store.loadGlobalTree()
  ])
}

async function runAssemblyPreset(preset: AssemblyPresetConfig) {
  const label = preset.label || preset.id
  const schemeDesc = preset.description || `即将执行环境装配预设「${label}」`
  const activeRunWarning = store.activeRun.running
    ? `\n⚠ 警告：当前存在正在执行的测试任务（${sanitizeDisplayText(store.activeRun.case_name || store.activeRun.run_id || '运行中任务')}），此时重置集群将中断或干扰当前测试结论！`
    : ''
  const impactBase = preset.impact_detail || `受影响节点：当前受控集群 (${store.nodes.length} 个节点)。`

  const confirmed = await requestConfirm({
    title: preset.confirm_title || `确认执行「${label}」环境装配？`,
    message: schemeDesc,
    impactDetail: `${impactBase}${activeRunWarning}`,
    tone: store.activeRun.running ? 'danger' : 'warn',
    confirmText: preset.confirm_text || `确认执行 ${label}`
  })
  if (!confirmed) return

  assemblyBusy.value = preset.id
  assemblyFeedback.value = null
  startAssemblyTimer()
  try {
    const res = await forwardManualCommand(
      store.centerHost,
      preset.target_node,
      preset.command_path,
      preset.args || {},
      preset.timeout_ms || 90000
    )
    const ok = Boolean(res?.ok)
    const dur = res?.duration_ms !== undefined ? ` (${Number(res.duration_ms).toFixed(0)} ms)` : ''
    const detail = sanitizeDisplayText(res?.message || (ok ? '集群环境已重置就绪' : '执行未通过'))
    assemblyFeedback.value = {
      ok,
      text: `${ok ? '✓' : '✗'} ${label}: ${detail}${dur}`
    }
    await refreshTopologyAndTree()
    pushToast({
      title: ok ? `${label} 装配完成` : `${label} 执行未通过`,
      detail: `${detail}${dur}`,
      tone: ok ? 'success' : 'error'
    })
  } catch (err: any) {
    const errMsg = sanitizeDisplayText(err?.message || String(err))
    assemblyFeedback.value = {
      ok: false,
      text: `✗ ${label} 请求失败: ${errMsg}`
    }
    pushToast({
      title: `${label} 请求失败`,
      detail: errMsg,
      tone: 'error'
    })
  } finally {
    stopAssemblyTimer()
    assemblyBusy.value = ''
  }
}

async function clearAllOnlineNodeFaults() {
  const onlineList = store.nodes.filter((n) => n.online)
  if (onlineList.length === 0) {
    assemblyFeedback.value = {
      ok: false,
      text: '✗ 当前无在线受控节点，无法下发故障清除指令'
    }
    pushToast({
      title: '无法清除残留故障',
      detail: '当前无在线受控节点，请先确认测试集群在线状态',
      tone: 'error'
    })
    return
  }

  const activeRunWarning = store.activeRun.running
    ? `\n⚠ 警告：当前正在执行测试任务（${sanitizeDisplayText(store.activeRun.case_name || store.activeRun.run_id || '运行中任务')}），立即清除故障可能解除当前用例正在考察的故障注入场景！`
    : ''

  const confirmed = await requestConfirm({
    title: '确认在全部在线节点清除残留故障？',
    message: '中心控制端将向所有在线受控节点并发下发故障恢复指令，立即移除网卡延迟、丢包、断连等已注入故障规则。',
    impactDetail: `受影响节点：当前在线的 ${onlineList.length} 个受控节点（当前检测到激活故障 ${totalClusterFaults.value} 项）。${activeRunWarning}`,
    tone: store.activeRun.running ? 'danger' : 'warn',
    confirmText: '确认清除全部故障'
  })
  if (!confirmed) return

  const relClearPath = store.faultClearRelativePath.replace(/^\/+/, '')
  assemblyBusy.value = 'CLEAR'
  assemblyFeedback.value = null
  clearCompletedCount.value = 0
  clearTotalCount.value = onlineList.length
  try {
    const results = await Promise.allSettled(
      onlineList.map((n) =>
        forwardManualCommand(
          store.centerHost,
          n.name,
          `/root/${n.name}/${relClearPath}`,
          {}
        ).finally(() => {
          clearCompletedCount.value = Math.min(
            clearTotalCount.value,
            clearCompletedCount.value + 1
          )
        })
      )
    )
    let okCount = 0
    for (const r of results) {
      if (r.status === 'fulfilled' && r.value?.ok !== false) {
        okCount += 1
      }
    }
    const allOk = okCount === onlineList.length
    const summaryText = allOk
      ? `已在全部 ${okCount} 个在线受控节点清除残留故障`
      : `已完成 ${okCount}/${onlineList.length} 个在线节点故障清除，请核查其余节点状态`
    assemblyFeedback.value = {
      ok: allOk,
      text: `${allOk ? '✓ ' : ''}${summaryText}`
    }
    await refreshTopologyAndTree()
    pushToast({
      title: allOk ? '全节点故障清除完成' : '部分节点故障清除未完成',
      detail: summaryText,
      tone: allOk ? 'success' : 'warn'
    })
  } catch (err: any) {
    const errMsg = sanitizeDisplayText(err?.message || String(err))
    assemblyFeedback.value = {
      ok: false,
      text: `✗ 清除残留故障异常: ${errMsg}`
    }
    pushToast({
      title: '清除残留故障异常',
      detail: errMsg,
      tone: 'error'
    })
  } finally {
    assemblyBusy.value = ''
  }
}
</script>

<style scoped>
.step1-workspace {
  flex: 1;
  min-height: 0;
  display: flex;
  flex-direction: column;
  overflow: hidden;
  background: var(--bg-primary);
}

.assembly-topbar {
  background: #FFFFFF;
  border-bottom: 1px solid var(--border);
  padding: 8px 14px;
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 12px;
  flex-shrink: 0;
  flex-wrap: wrap;
}

.assembly-metrics {
  display: flex;
  align-items: center;
  gap: 8px;
  flex-wrap: wrap;
}

.readiness-pill {
  display: inline-flex;
  align-items: center;
  gap: 6px;
  padding: 4px 10px;
  border-radius: 6px;
  background: #F8FAFC;
  border: 1px solid var(--border);
  font-size: 12px;
  color: var(--text-secondary);
}

.readiness-pill.ready {
  background: #F0FDF4;
  border-color: #BBF7D0;
}

.readiness-pill.fault-warn {
  background: #FFF7ED;
  border-color: #FDBA74;
  color: #C2410C;
}

.rp-dot {
  width: 7px;
  height: 7px;
  border-radius: 50%;
  background: #D97706;
}

.readiness-pill.ready .rp-dot {
  background: #16A34A;
}

.rp-label {
  color: var(--text-secondary);
}

.readiness-pill.fault-warn .rp-label {
  color: #C2410C;
}

.rp-val {
  font-family: var(--font-mono);
  font-weight: 700;
  color: var(--text-bright);
}

.readiness-pill.ready .rp-val {
  color: #15803D;
}

.readiness-pill.fault-warn .rp-val {
  color: #C2410C;
}

.assembly-actions {
  display: flex;
  align-items: center;
  gap: 8px;
  flex-wrap: wrap;
}

.asm-btn {
  display: inline-flex;
  align-items: center;
  gap: 6px;
  height: 31px;
  padding: 0 11px;
  border-radius: var(--radius);
  border: 1px solid var(--border-light);
  background: #FFFFFF;
  color: var(--text-primary);
  font-size: 12px;
  font-weight: 600;
  cursor: pointer;
  transition: all 0.15s ease;
  white-space: nowrap;
}

.asm-btn:hover:not(:disabled) {
  border-color: var(--accent);
  color: var(--accent);
  background: #EFF6FF;
}

.asm-btn.warn-outline {
  border-color: #FDBA74;
  color: #C2410C;
  background: #FFF7ED;
}

.asm-btn.warn-outline:hover:not(:disabled) {
  border-color: #EA580C;
  background: #FFEDD5;
}

.asm-btn:disabled {
  opacity: 0.6;
  cursor: not-allowed;
}

.btn-spinner {
  width: 12px;
  height: 12px;
  border: 2px solid #CBD5E1;
  border-top-color: var(--accent);
  border-radius: 50%;
  animation: spin 0.75s linear infinite;
}

@keyframes spin {
  to {
    transform: rotate(360deg);
  }
}

.asm-sep {
  width: 1px;
  height: 20px;
  background: var(--border);
}

.cta-next-btn {
  height: 31px;
  padding: 0 14px;
  border-radius: var(--radius);
  border: 1px solid #1D6FE2;
  background: #1D6FE2;
  color: #FFFFFF;
  font-size: 12.5px;
  font-weight: 700;
  cursor: pointer;
  box-shadow: 0 1px 3px rgba(29, 111, 226, 0.22);
  transition: background 0.15s ease;
  white-space: nowrap;
}

.cta-next-btn:hover {
  background: #1D4ED8;
  border-color: #1D4ED8;
}

.assembly-progress-strip {
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 14px;
  padding: 7px 14px;
  background: #EFF6FF;
  border-bottom: 1px solid #BFDBFE;
  font-size: 12px;
  color: #1E3A8A;
  flex-shrink: 0;
}

.ap-main {
  display: flex;
  align-items: center;
  gap: 8px;
  min-width: 0;
  flex-wrap: wrap;
}

.ap-title {
  font-weight: 700;
  color: #1D4ED8;
}

.ap-hint {
  color: #1E40AF;
  font-family: var(--font-mono);
  font-size: 11.5px;
}

.ap-phase-pill {
  padding: 1px 8px;
  border-radius: 999px;
  background: #DBEAFE;
  border: 1px solid #93C5FD;
  color: #1D4ED8;
  font-size: 11px;
  font-weight: 600;
}

.ap-track {
  width: 150px;
  height: 6px;
  background: #DBEAFE;
  border-radius: 999px;
  overflow: hidden;
  flex-shrink: 0;
}

.ap-fill {
  height: 100%;
  background: #1D6FE2;
  border-radius: 999px;
  transition: width 0.18s ease;
}

.ap-fill.indeterminate {
  width: 45%;
  animation: apSlide 1.2s ease-in-out infinite;
}

@keyframes apSlide {
  0% {
    transform: translateX(-100%);
  }
  100% {
    transform: translateX(230%);
  }
}

.assembly-feedback-bar {
  display: flex;
  align-items: center;
  justify-content: space-between;
  padding: 6px 14px;
  font-size: 12px;
  font-weight: 500;
  border-bottom: 1px solid var(--border);
  flex-shrink: 0;
}

.assembly-feedback-bar.is-ok {
  background: #F0FDF4;
  color: #15803D;
  border-bottom-color: #BBF7D0;
}

.assembly-feedback-bar.is-err {
  background: #FEF2F2;
  color: #B91C1C;
  border-bottom-color: #FECACA;
}

.fb-close {
  border: none;
  background: transparent;
  color: inherit;
  font-size: 16px;
  line-height: 1;
  cursor: pointer;
  padding: 0 4px;
}

.step1-body {
  flex: 1;
  min-height: 0;
  display: flex;
  overflow: hidden;
}

.topology-main-col {
  flex: 1;
  min-width: 340px;
  display: flex;
  flex-direction: column;
  padding: 10px;
  gap: 2px;
  overflow: hidden;
}

.right-tree-shell {
  height: 100%;
  flex-shrink: 0;
  background: #FFFFFF;
  display: flex;
  flex-direction: column;
  overflow: hidden;
}

.topo-canvas-card {
  min-height: 160px;
  background: #FFFFFF;
  border: 1px solid var(--border);
  border-radius: var(--radius-lg);
  box-shadow: var(--shadow-sm);
  display: flex;
  flex-direction: column;
  overflow: hidden;
}

.node-table-card {
  flex: 1 1 0;
  min-height: 140px;
  background: #FFFFFF;
  border: 1px solid var(--border);
  border-radius: var(--radius-lg);
  box-shadow: var(--shadow-sm);
  display: flex;
  flex-direction: column;
  overflow: hidden;
}

.card-hdr {
  padding: 8px 14px;
  background: #F8FAFC;
  border-bottom: 1px solid var(--border);
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 10px;
  font-size: 13px;
  color: var(--text-bright);
  flex-shrink: 0;
}

.hdr-titles {
  display: flex;
  align-items: center;
  flex-wrap: wrap;
  gap: 8px;
}

.sub-hint {
  font-size: 11.5px;
  color: var(--text-dim);
  font-weight: 400;
}

.topo-hdr-actions {
  display: inline-flex;
  align-items: center;
  gap: 8px;
  flex-shrink: 0;
}

.topo-zoom-group {
  display: inline-flex;
  align-items: center;
  border: 1px solid var(--border-light);
  border-radius: var(--radius-sm);
  background: #FFFFFF;
  overflow: hidden;
}

.tz-btn {
  padding: 3px 8px;
  border: none;
  border-right: 1px solid var(--border);
  background: #FFFFFF;
  color: var(--text-primary);
  font-size: 11.5px;
  font-weight: 600;
  line-height: 1.35;
  cursor: pointer;
  transition: background 0.14s ease, color 0.14s ease;
  user-select: none;
  white-space: nowrap;
}

.tz-btn:last-child {
  border-right: none;
}

.tz-btn.tz-pct {
  min-width: 46px;
  text-align: center;
  font-family: var(--font-mono);
  font-size: 11px;
}

.tz-btn:hover:not(:disabled) {
  background: #EFF6FF;
  color: var(--accent);
}

.tz-btn:disabled {
  opacity: 0.45;
  cursor: not-allowed;
}

.refresh-btn {
  padding: 4px 10px;
  border: 1px solid var(--border-light);
  background: #FFFFFF;
  color: var(--text-primary);
  border-radius: var(--radius-sm);
  font-size: 12px;
  font-weight: 500;
  cursor: pointer;
  white-space: nowrap;
}

.refresh-btn:hover {
  border-color: var(--accent);
  color: var(--accent);
  background: #EFF6FF;
}

.star-svg {
  width: 100%;
  height: 100%;
  user-select: none;
  background: #FFFFFF;
  cursor: grab;
}

.star-svg.is-panning,
.star-svg.is-panning .managed-node,
.star-svg.is-panning .hub-group {
  cursor: grabbing !important;
}

.managed-node,
.hub-group {
  cursor: pointer;
}

.managed-node:hover rect:first-of-type,
.managed-node:focus-visible rect:first-of-type,
.hub-group:focus-visible rect:first-of-type {
  stroke: #1D6FE2;
  stroke-width: 2.4px;
}

.table-wrap {
  flex: 1;
  overflow: auto;
}

.node-grid {
  width: 100%;
  border-collapse: collapse;
  font-size: 12px;
}

.node-grid th {
  position: sticky;
  top: 0;
  background: var(--bg-grid-header);
  color: var(--text-secondary);
  font-weight: 600;
  text-align: left;
  padding: 7px 12px;
  border-bottom: 1px solid var(--border);
  white-space: nowrap;
  z-index: 1;
}

.nowrap-cell {
  white-space: nowrap;
}

.ellipsis-cell {
  max-width: 240px;
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: nowrap;
}

@media (max-height: 660px) {
  .topology-main-col {
    overflow-y: auto;
  }
  .topo-canvas-card {
    min-height: 240px;
  }
  .node-table-card {
    min-height: 200px;
  }
}

@media (max-width: 900px) {
  .step1-body {
    flex-direction: column;
    overflow-y: auto;
  }
  .step1-body > :deep(.pane-splitter.is-vertical) {
    display: none;
  }
  .topology-main-col {
    min-width: 0;
    flex: 0 0 auto;
  }
  .topo-canvas-card {
    flex: 0 0 320px !important;
  }
  .node-table-card {
    flex: 0 0 260px;
  }
  .right-tree-shell {
    width: 100% !important;
    height: 360px;
    border-top: 1px solid var(--border);
  }
}

.node-grid td {
  padding: 6.5px 12px;
  border-bottom: 1px solid var(--border);
  color: var(--text-primary);
  cursor: pointer;
}

.node-grid tbody tr:nth-child(even) td {
  background: var(--bg-grid-row-alt);
}

.node-grid tbody tr:hover td {
  background: var(--bg-hover);
}

.node-grid tbody tr.selected td {
  background: var(--bg-selected);
}

.bold {
  font-weight: 600;
  color: var(--text-bright);
}

.row-fault-tag {
  margin-left: 6px;
  font-size: 10.5px;
  font-weight: 600;
  padding: 1px 6px;
  border-radius: 999px;
  background: #FFF7ED;
  color: #C2410C;
  border: 1px solid #FDBA74;
}

.mono {
  font-family: var(--font-mono);
  font-size: 11.5px;
}

.svc-cell {
  font-size: 12px;
  color: var(--text-secondary);
}

.role-tag {
  display: inline-block;
  padding: 2px 7px;
  border-radius: 4px;
  font-size: 11px;
  font-weight: 600;
}

.role-tag.VIS {
  background: #DCFCE7;
  color: #15803D;
}

.role-tag.SIM {
  background: #FEF3C7;
  color: #B45309;
}

.role-tag.RPI {
  background: #EFF6FF;
  color: #1D6FE2;
}

.online-pill {
  display: inline-block;
  padding: 2px 9px;
  border-radius: 999px;
  font-size: 11px;
  font-weight: 600;
  background: #FEE2E2;
  color: #B91C1C;
}

.online-pill.on {
  background: #DCFCE7;
  color: #15803D;
}
</style>

<style scoped>
.step1-workspace {
  background: #FFFFFF !important;
}
.topo-flat-header {
  height: 42px;
  min-height: 42px;
  padding: 0 16px;
  background: #FFFFFF;
  border-bottom: 1px solid #E2E8F0;
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 12px;
}
.tfh-left,
.tfh-right {
  display: flex;
  align-items: center;
  gap: 10px;
}
.tfh-title {
  font-size: 13.5px;
  font-weight: 600;
  color: #0F172A;
}
.tfh-stats {
  display: inline-flex;
  align-items: center;
  gap: 7px;
  font-size: 12px;
  color: #64748B;
  margin-left: 6px;
}
.tfh-stat {
  display: inline-flex;
  align-items: center;
  gap: 5px;
}
.tfh-stat.is-fault {
  color: #B45309;
  font-weight: 500;
}
.tfh-dot {
  color: #CBD5E1;
}
.st-dot {
  width: 6px;
  height: 6px;
  border-radius: 50%;
  background: #94A3B8;
  display: inline-block;
}
.st-dot.ok { background: #16A34A; }
.st-dot.warn { background: #D97706; }
.st-dot.off { background: #DC2626; }

.env-menu-wrap {
  position: relative;
}
.caret {
  font-size: 10px;
  color: #64748B;
  margin-left: 3px;
}
.env-dropdown {
  position: absolute;
  top: calc(100% + 6px);
  right: 0;
  min-width: 196px;
  background: #FFFFFF;
  border: 1px solid #E2E8F0;
  border-radius: 8px;
  box-shadow: 0 10px 25px rgba(15, 23, 42, 0.1);
  padding: 5px;
  z-index: 120;
  display: flex;
  flex-direction: column;
  gap: 2px;
}
.ed-group-lbl {
  padding: 4px 8px 2px;
  font-size: 11px;
  color: #94A3B8;
  font-weight: 500;
}
.ed-divider {
  height: 1px;
  background: #F1F5F9;
  margin: 3px 0;
}
.ed-item {
  text-align: left;
  padding: 6px 9px;
  border: none;
  border-radius: 5px;
  background: transparent;
  color: #1E293B;
  font-size: 12.5px;
  cursor: pointer;
}
.ed-item:hover {
  background: #F1F5F9;
}

.asm-btn {
  height: 28px !important;
  padding: 0 10px !important;
  border-radius: 6px !important;
  border: 1px solid #E2E8F0 !important;
  background: #FFFFFF !important;
  color: #1E293B !important;
  font-size: 12px !important;
  font-weight: 500 !important;
}
.asm-btn:hover:not(:disabled) {
  background: #F8FAFC !important;
  border-color: #CBD5E1 !important;
}
.cta-next-btn {
  height: 28px !important;
  padding: 0 11px !important;
  border-radius: 6px !important;
  font-size: 12px !important;
  font-weight: 500 !important;
}

/* Flat full-bleed split without box-in-box margins */
.step1-body {
  padding: 0 !important;
  gap: 0 !important;
  background: #FFFFFF !important;
}
.topo-canvas-card,
.health-table-card {
  border: none !important;
  border-radius: 0 !important;
  box-shadow: none !important;
}
.card-hdr {
  padding: 8px 16px !important;
  background: #FFFFFF !important;
  border-bottom: 1px solid #F1F5F9 !important;
}
.card-hdr strong {
  font-size: 12.5px !important;
  font-weight: 600 !important;
  color: #475569 !important;
}
.role-tag {
  font-weight: 500 !important;
  padding: 1px 7px !important;
  border-radius: 4px !important;
}
.calm-conn {
  display: inline-flex;
  align-items: center;
  gap: 5px;
  font-size: 12px;
  color: #64748B;
}
.calm-conn.on {
  color: #0F172A;
}
</style>
