<template>
  <div
    ref="wrapRef"
    class="swimlane-timeline-wrap"
    @mousemove="onWrapMouseMove"
    @mouseleave="hideTooltip"
  >
    <!-- Top Compact Legend Strip -->
    <div class="swimlane-legend-bar">
      <div class="legend-left">
        <span class="mode-pill" :class="mode === 'plan' ? 'is-plan' : 'is-runtime'">
          {{ mode === 'plan' ? '计划时间线' : '运行时间线' }}
        </span>
        <span class="meta-stat" v-if="swimlaneRows.length > 0">
          <strong>{{ swimlaneRows.length }}</strong> 个节点
        </span>
        <span class="meta-stat" v-if="mode === 'plan' && planStepBlocks.length > 0">
          <strong>{{ planStepBlocks.length }}</strong> 个步骤
        </span>
        <span class="meta-stat" v-if="mode === 'runtime'">
          已记录 <strong>{{ runtimeStepBlocks.filter(b => !b.isSkipped).length }}</strong> 项
          <template v-if="runtimeTotalSec > 0">
            · 时间轴 <strong>{{ runtimeTotalSec.toFixed(1) }}s</strong>
          </template>
        </span>
        <span
          v-if="swimlanePlanRevSummary && swimlanePlanRevSummary.isRevised"
          class="sl-plan-rev-badge"
          :class="{ 'is-revised': swimlanePlanRevSummary.isRevised }"
          :title="swimlanePlanRevSummary.tooltip"
        >
          Rev #{{ swimlanePlanRevSummary.planRevision }} · Snapshot #{{ swimlanePlanRevSummary.snapshotSeq }}
          <template v-if="swimlanePlanRevSummary.takeoverLabel">
            · 重绑定 → {{ swimlanePlanRevSummary.takeoverLabel }}
          </template>
          <template v-if="swimlanePlanRevSummary.prunedCount > 0">
            · 裁撤可选 {{ swimlanePlanRevSummary.prunedCount }} 项
          </template>
        </span>
      </div>

      <div class="legend-right">
        <div class="legend-items">
          <span class="lg-item"><i class="lg-swatch cmd"></i>控制指令</span>
          <span class="lg-item"><i class="lg-swatch assert"></i>断言</span>
          <span class="lg-item"><i class="lg-swatch fault"></i>故障</span>
          <span class="lg-item" v-if="mode === 'plan'"><i class="lg-swatch sample"></i>采样区间</span>
          <span class="lg-item" v-if="mode === 'runtime'"><i class="lg-swatch fault-band"></i>故障区间</span>
          <span class="lg-item"><i class="lg-swatch event"></i><UiIcon name="bolt" :size="11" /> 事件 / ⑂ 分支</span>
        </div>

        <div class="swimlane-actions">
          <div class="sl-zoom-group" role="group" aria-label="时间轴横向缩放">
            <button
              type="button"
              class="sl-zoom-btn"
              :disabled="swimlaneRows.length === 0 || swimlaneZoom <= SWIMLANE_ZOOM_MIN + 0.001"
              title="收缩时间轴比例 (鼠标滚轮)"
              @click="stepSwimlaneZoom(-1)"
            >
              −
            </button>
            <button
              type="button"
              class="sl-zoom-btn sl-zoom-pct"
              :disabled="swimlaneRows.length === 0"
              title="当前时间轴横向展开倍率（滚轮缩放 100%~800%，点击在 100%/250% 间切换）"
              @click="setSwimlaneZoom(swimlaneZoom > 1.05 ? 1.0 : 2.5)"
            >
              {{ Math.round(swimlaneZoom * 100) }}%
            </button>
            <button
              type="button"
              class="sl-zoom-btn"
              :disabled="swimlaneRows.length === 0 || swimlaneZoom >= SWIMLANE_ZOOM_MAX - 0.001"
              title="横向拉开时间轴以展开完整步骤文字 (鼠标滚轮)"
              @click="stepSwimlaneZoom(1)"
            >
              +
            </button>
            <button
              type="button"
              class="sl-zoom-btn sl-zoom-reset"
              :disabled="swimlaneRows.length === 0"
              title="恢复 100% 全景时间轴"
              @click="resetSwimlaneView"
            >
              复位
            </button>
          </div>

          <template v-if="mode === 'runtime'">
            <button
              type="button"
              class="sl-pill-toggle"
              :class="{ active: compactIdleLanes && !hideIdleLanes }"
              :disabled="hideIdleLanes"
              title="将当前尚无执行步骤的节点压缩为 34px 紧凑等待泳道，有步骤执行时自动展开"
              @click="compactIdleLanes = !compactIdleLanes"
            >
              紧凑行高
            </button>
            <button
              type="button"
              class="sl-pill-toggle"
              :class="{ active: hideIdleLanes }"
              title="暂时隐藏当前无本地步骤的节点泳道（至少保留活跃泳道）"
              @click="hideIdleLanes = !hideIdleLanes"
            >
              仅看活跃节点<template v-if="hideIdleLanes && hiddenIdleLaneCount > 0"> ({{ hiddenIdleLaneCount }})</template>
            </button>
          </template>

          <button
            type="button"
            class="sl-export-btn"
            :disabled="swimlaneRows.length === 0"
            title="导出 2x 高清白底论文泳道插图 (.png)"
            @click="exportSwimlanePng"
          >
            <UiIcon name="download" :size="12" /> 导出 PNG
          </button>
          <button
            type="button"
            class="sl-export-btn"
            :disabled="swimlaneRows.length === 0"
            title="导出矢量白底跨节点泳道图 (.svg)"
            @click="exportSwimlaneSvg"
          >
            <UiIcon name="download" :size="12" /> SVG
          </button>
        </div>
      </div>
    </div>

    <!-- Main Scrollable SVG Canvas -->
    <div
      v-if="swimlaneRows.length > 0"
      ref="scrollBoxRef"
      class="swimlane-scroll-box"
      :class="{ 'is-panning': isPanning }"
      @mousedown="onScrollBoxMouseDown"
      @wheel="onScrollBoxWheel"
      @scroll="onScrollBoxScroll"
      @dblclick="onScrollBoxDblClick"
    >
      <svg
        ref="svgRef"
        class="swimlane-svg"
        :width="renderedSvgWidth"
        :height="renderedSvgHeight"
        :viewBox="`0 0 ${svgWidth} ${svgHeight}`"
      >
        <defs>
          <marker
            id="sl-arrow-amber"
            viewBox="0 0 10 10"
            refX="8"
            refY="5"
            markerWidth="6"
            markerHeight="6"
            orient="auto-start-reverse"
          >
            <path d="M 0 1.5 L 9 5 L 0 8.5 z" fill="#D97706" />
          </marker>
          <marker
            id="sl-arrow-purple"
            viewBox="0 0 10 10"
            refX="8"
            refY="5"
            markerWidth="6"
            markerHeight="6"
            orient="auto-start-reverse"
          >
            <path d="M 0 1.5 L 9 5 L 0 8.5 z" fill="#7C3AED" />
          </marker>
        </defs>

        <!-- Overall Canvas Background -->
        <rect x="0" y="0" :width="svgWidth" :height="svgHeight" fill="#FFFFFF" />

        <!-- Top Header Background -->
        <rect
          x="0"
          y="0"
          :width="svgWidth"
          :height="HEADER_H"
          fill="#F8FAFC"
        />
        <line
          x1="0"
          :y1="HEADER_H"
          :x2="svgWidth"
          :y2="HEADER_H"
          stroke="#CBD5E1"
          stroke-width="1"
        />

        <!-- Left Node Header Label rendered in sticky overlay below -->

        <!-- ==================== PLAN MODE HEADER & STAGE BANDS ==================== -->
        <template v-if="mode === 'plan'">
          <g v-for="band in planStageBands" :key="'stg-bg-' + band.stage">
            <!-- Subtle Stage Tint -->
            <rect
              :x="band.x"
              :y="0"
              :width="band.width"
              :height="HEADER_H"
              :fill="band.headerFill"
            />
            <rect
              :x="band.x"
              :y="HEADER_H"
              :width="band.width"
              :height="svgHeight - HEADER_H"
              :fill="band.bodyFill"
            />
            <line
              :x1="band.x"
              y1="0"
              :x2="band.x"
              :y2="svgHeight"
              stroke="#CBD5E1"
              stroke-width="1"
            />
            <text
              :x="band.x + band.width / 2"
              :y="HEADER_H / 2 + 4"
              text-anchor="middle"
              font-size="12"
              font-weight="700"
              :fill="band.headerText"
            >
              {{ band.stage }} ({{ band.stepCount }} 项)
            </text>
          </g>
        </template>

        <!-- ==================== RUNTIME MODE HEADER & TIME GRID ==================== -->
        <template v-else>
          <!-- Stage Span Markers in Runtime Header -->
          <g v-for="sb in runtimeStageSpans" :key="'rt-stg-' + sb.stage">
            <rect
              :x="sb.x1"
              y="3"
              :width="Math.max(32, sb.x2 - sb.x1)"
              height="17"
              rx="4"
              :fill="sb.fill"
              :stroke="sb.stroke"
              stroke-width="0.8"
            />
            <text
              v-if="sb.x2 - sb.x1 >= 52"
              :x="(sb.x1 + sb.x2) / 2"
              y="14.5"
              text-anchor="middle"
              font-size="10"
              font-weight="600"
              :fill="sb.text"
            >
              {{ sb.stage }}
            </text>
          </g>

          <!-- Elapsed Time Grid & Ticks -->
          <g v-for="(tk, ti) in runtimeTimeTicks" :key="'rt-tk-' + ti">
            <line
              :x1="tk.x"
              :y1="HEADER_H"
              :x2="tk.x"
              :y2="svgHeight"
              stroke="#E2E8F0"
              stroke-width="1"
              stroke-dasharray="3,3"
            />
            <line
              :x1="tk.x"
              :y1="HEADER_H - 5"
              :x2="tk.x"
              :y2="HEADER_H"
              stroke="#94A3B8"
              stroke-width="1"
            />
            <text
              :x="tk.x"
              :y="HEADER_H - 8"
              :text-anchor="tk.anchor"
              font-size="10.5"
              font-weight="600"
              fill="#475569"
            >
              {{ tk.label }}
            </text>
          </g>
        </template>

        <!-- ==================== NODE SWIMLANE ROWS ==================== -->
        <g
          v-for="(row, rIdx) in swimlaneRows"
          :key="'row-' + row.nodeName"
          class="swimlane-row"
          :class="{ 'is-compact-idle': row.isCompact }"
          :data-node="row.nodeName"
        >
          <!-- Row Alternating Background -->
          <rect
            :x="NODE_LABEL_W"
            :y="row.y"
            :width="svgWidth - NODE_LABEL_W"
            :height="row.height"
            :fill="
              row.isCompact
                ? 'rgba(248, 250, 252, 0.82)'
                : rIdx % 2 === 1
                  ? 'rgba(248, 250, 252, 0.65)'
                  : 'transparent'
            "
          />

          <text
            v-if="row.isCompact"
            :x="NODE_LABEL_W + 16"
            :y="row.y + row.height / 2 + 3.5"
            font-size="10"
            fill="#94A3B8"
          >
            无本地步骤
          </text>

          <!-- Row Bottom Divider -->
          <line
            x1="0"
            :y1="row.y + row.height"
            :x2="svgWidth"
            :y2="row.y + row.height"
            stroke="#E2E8F0"
            stroke-width="1"
          />

          <!-- Plan Mode: Continuous Sampling Coverage Bars inside Row -->
          <template v-if="mode === 'plan'">
            <g
              v-for="sb in row.samplingBars"
              :key="'sb-' + row.nodeName + '-' + sb.stage"
              class="swimlane-sampling-bar"
              @mouseenter="showTooltip($event, sb.tooltipTitle, sb.tooltipLines, 'info')"
              @mouseleave="hideTooltip"
            >
              <rect
                :x="sb.x"
                :y="row.y + 5"
                :width="sb.width"
                height="16"
                rx="4"
                fill="#EFF6FF"
                stroke="#60A5FA"
                stroke-width="1"
                stroke-dasharray="4,2"
              />
              <text
                :x="sb.x + 8"
                :y="row.y + 16"
                font-size="10"
                font-weight="600"
                fill="#1D4ED8"
              >
                {{ sb.label }}
              </text>
            </g>
          </template>

          <!-- Runtime Mode: Fault Active Duration Bands inside Row -->
          <template v-else>
            <g
              v-for="(fb, fbi) in row.faultBands"
              :key="'fb-' + row.nodeName + '-' + fbi"
              class="swimlane-fault-band"
              @mouseenter="showTooltip($event, fb.title, fb.lines, 'fault')"
              @mouseleave="hideTooltip"
            >
              <rect
                :x="fb.x1"
                :y="row.y + 4"
                :width="Math.max(8, fb.x2 - fb.x1)"
                :height="row.height - 8"
                rx="5"
                fill="rgba(234, 88, 12, 0.12)"
                stroke="rgba(234, 88, 12, 0.48)"
                stroke-width="1.1"
                stroke-dasharray="4,2"
              />
              <text
                v-if="fb.x2 - fb.x1 >= 74"
                :x="(fb.x1 + fb.x2) / 2"
                :y="row.y + row.height - 7"
                text-anchor="middle"
                font-size="9.5"
                font-weight="600"
                fill="#C2410C"
              >
                {{ fb.badge }}
              </text>
            </g>
          </template>
        </g>



        <!-- ==================== PLAN MODE OVERLAYS & STEP BLOCKS ==================== -->
        <template v-if="mode === 'plan'">
          <!-- Parallel Group Vertical Dashed Frames -->
          <g
            v-for="pg in planParallelFrames"
            :key="'pg-' + pg.id"
            class="swimlane-parallel-frame"
          >
            <rect
              :x="pg.x"
              :y="pg.y"
              :width="pg.width"
              :height="pg.height"
              rx="7"
              fill="rgba(29, 111, 226, 0.035)"
              stroke="#3B82F6"
              stroke-width="1.2"
              stroke-dasharray="5,3"
            />
            <rect
              :x="pg.x + 6"
              :y="pg.y - 9"
              width="38"
              height="16"
              rx="4"
              fill="#DBEAFE"
              stroke="#3B82F6"
              stroke-width="1"
            />
            <text
              :x="pg.x + 25"
              :y="pg.y + 2"
              text-anchor="middle"
              font-size="9.5"
              font-weight="700"
              fill="#1D4ED8"
            >
              并发
            </text>
          </g>

          <!-- Cross-Step Time Window Dependency Curves -->
          <g
            v-for="tw in planTimeWindowLinks"
            :key="'tw-' + tw.fromId + '-' + tw.toId"
            class="swimlane-timewindow-link"
          >
            <path
              :d="tw.pathD"
              fill="none"
              stroke="#D97706"
              stroke-width="1.6"
              marker-end="url(#sl-arrow-amber)"
            />
            <rect
              :x="tw.badgeX - tw.badgeW / 2"
              :y="tw.badgeY - 8"
              :width="tw.badgeW"
              height="16"
              rx="4"
              fill="#FEF3C7"
              stroke="#F59E0B"
              stroke-width="1"
            />
            <text
              :x="tw.badgeX"
              :y="tw.badgeY + 3"
              text-anchor="middle"
              font-size="9.5"
              font-weight="700"
              fill="#B45309"
            >
              {{ tw.label }}
            </text>
          </g>

          <!-- Background Event Watcher Dashed Trigger Arrows -->
          <g
            v-for="wl in planWatcherLinks"
            :key="'wl-' + wl.id"
            class="swimlane-watcher-link"
          >
            <path
              :d="wl.pathD"
              fill="none"
              stroke="#7C3AED"
              stroke-width="1.5"
              stroke-dasharray="4,3"
              marker-end="url(#sl-arrow-purple)"
            />
          </g>

          <!-- Plan Step & Watcher Blocks -->
          <g
            v-for="blk in planStepBlocks"
            :key="'pblk-' + blk.key"
            class="swimlane-step-block"
            :class="[
              'tone-' + blk.tone,
              { 'is-selected': effectiveSelectedId === blk.emitStepId }
            ]"
            :data-step-id="blk.emitStepId"
            @click="handleSelectBlock(blk.emitStepId, undefined, blk.nodeName)"
            @mouseenter="showTooltip($event, blk.tooltipTitle, blk.tooltipLines, blk.tone)"
            @mouseleave="hideTooltip"
          >
            <rect
              :x="blk.x"
              :y="blk.y"
              :width="blk.width"
              :height="blk.height"
              rx="6"
              :fill="blk.fill"
              :stroke="blk.stroke"
              :stroke-width="effectiveSelectedId === blk.emitStepId ? 2 : 1.25"
              :stroke-dasharray="blk.dashed ? '4,2' : undefined"
            />
            <!-- Left Color Accent Bar -->
            <rect
              :x="blk.x"
              :y="blk.y"
              width="4"
              :height="blk.height"
              rx="2"
              :fill="blk.accent"
            />
            <!-- Top Line: Step ID & Title -->
            <text
              :x="blk.x + 10"
              :y="blk.y + 15"
              font-size="11"
              font-weight="700"
              :fill="blk.titleColor"
            >
              {{ blk.topText }}
            </text>
            <!-- Bottom Line: Tag / Timing / Mode -->
            <text
              :x="blk.x + 10"
              :y="blk.y + 30"
              font-size="9.5"
              font-weight="500"
              :fill="blk.subColor"
            >
              {{ blk.subText }}
            </text>
          </g>
        </template>

        <!-- ==================== RUNTIME MODE STEP BLOCKS & LIVE CURSOR ==================== -->
        <template v-else>
          <!-- Live Running Current Playhead Line -->
          <g v-if="activeRun?.running && livePlayheadX > NODE_LABEL_W">
            <line
              :x1="livePlayheadX"
              :y1="HEADER_H"
              :x2="livePlayheadX"
              :y2="svgHeight"
              stroke="#1D6FE2"
              stroke-width="1.5"
              stroke-dasharray="4,2"
            />
            <circle :cx="livePlayheadX" :cy="HEADER_H" r="3.5" fill="#1D6FE2" />
          </g>

          <!-- Runtime Step Blocks (Executed, Running, Events, Branches & Skipped Ghosts) -->
          <g
            v-for="rblk in runtimeStepBlocks"
            :key="'rblk-' + rblk.key"
            class="swimlane-step-block"
            :class="[
              'tone-' + rblk.tone,
              {
                'is-running': rblk.isRunning,
                'is-skipped': rblk.isSkipped,
                'is-selected': effectiveSelectedId === rblk.stepId
              }
            ]"
            :data-step-id="rblk.stepId"
            @click="handleSelectBlock(rblk.stepId, rblk.startMs / 1000, rblk.nodeName)"
            @mouseenter="showTooltip($event, rblk.tooltipTitle, rblk.tooltipLines, rblk.tone)"
            @mouseleave="hideTooltip"
          >
            <rect
              :x="rblk.x"
              :y="rblk.y"
              :width="rblk.width"
              :height="rblk.height"
              rx="5"
              :fill="rblk.fill"
              :stroke="rblk.stroke"
              :stroke-width="rblk.isRunning || effectiveSelectedId === rblk.stepId ? 2 : 1.2"
              :stroke-dasharray="rblk.isSkipped ? '4,3' : undefined"
            />
            <rect
              v-if="!rblk.isSkipped"
              :x="rblk.x"
              :y="rblk.y"
              width="3.5"
              :height="rblk.height"
              rx="2"
              :fill="rblk.accent"
            />
            <text
              :x="rblk.x + 8"
              :y="rblk.y + 14"
              font-size="10.5"
              font-weight="700"
              :fill="rblk.titleColor"
            >
              {{ rblk.label }}
            </text>
            <text
              :x="rblk.x + 8"
              :y="rblk.y + 26"
              font-size="9.2"
              :fill="rblk.subColor"
            >
              {{ rblk.subLabel }}
            </text>
            <!-- True physical duration bar along bottom edge when card expanded for text readability -->
            <rect
              v-if="!rblk.isSkipped && rblk.naturalW < rblk.width - 6"
              :x="rblk.x + 3.5"
              :y="rblk.y + rblk.height - 3"
              :width="Math.max(5, Math.min(rblk.width - 5, rblk.naturalW))"
              height="2"
              rx="1"
              :fill="rblk.accent"
              opacity="0.45"
            />
          </g>
        </template>

        <!-- ==================== STICKY LEFT NODE HEADER COLUMN ==================== -->
        <g class="swimlane-sticky-left" :transform="`translate(${scrollLeftPx}, 0)`">
          <rect x="0" y="0" :width="NODE_LABEL_W" :height="HEADER_H" fill="#F8FAFC" />
          <line x1="0" :y1="HEADER_H" :x2="NODE_LABEL_W" :y2="HEADER_H" stroke="#CBD5E1" stroke-width="1" />
          <text
            :x="NODE_LABEL_W / 2"
            :y="HEADER_H / 2 + 4"
            text-anchor="middle"
            font-size="11.5"
            font-weight="700"
            fill="#334155"
          >
            节点
          </text>

          <g v-for="(row, rIdx) in swimlaneRows" :key="'sticky-lbl-' + row.nodeName">
            <rect
              x="0"
              :y="row.y"
              :width="NODE_LABEL_W"
              :height="row.height"
              :fill="row.isCompact ? '#F8FAFC' : rIdx % 2 === 1 ? '#F8FAFC' : '#FFFFFF'"
            />
            <rect
              x="0"
              :y="row.y"
              width="3"
              :height="row.height"
              :fill="nodeRoleAccent(row.nodeName)"
              :opacity="row.isCompact ? 0.5 : 0.85"
            />
            <template v-if="row.isCompact">
              <text
                x="13"
                :y="row.y + row.height / 2 + 4"
                font-size="11.2"
                font-weight="600"
                fill="#64748B"
              >
                {{ sanitizeDisplayText(row.nodeName) }}
              </text>
            </template>
            <template v-else>
              <text
                x="13"
                :y="row.y + row.height / 2 - 3"
                font-size="12"
                font-weight="600"
                fill="#0F172A"
              >
                {{ sanitizeDisplayText(row.nodeName) }}
              </text>
              <text
                x="13"
                :y="row.y + row.height / 2 + 12"
                font-size="10"
                fill="#64748B"
              >
                {{ nodeRoleTag(row.nodeName) }}
              </text>
            </template>
            <line
              x1="0"
              :y1="row.y + row.height"
              :x2="NODE_LABEL_W"
              :y2="row.y + row.height"
              stroke="#E2E8F0"
              stroke-width="1"
            />
          </g>

          <line
            :x1="NODE_LABEL_W"
            y1="0"
            :x2="NODE_LABEL_W"
            :y2="svgHeight"
            :stroke="scrollLeftPx > 2 ? '#94A3B8' : '#CBD5E1'"
            stroke-width="1.2"
          />
        </g>
      </svg>
    </div>

    <!-- Empty State -->
    <div v-else class="swimlane-empty">
      <span>{{ mode === 'plan' ? '当前流程图暂无可展示的参测节点步骤' : '等待测试步骤启动并上报跨节点时序记录...' }}</span>
    </div>

    <!-- Crisp Light-Theme Hover Tooltip -->
    <div
      v-if="tooltip.visible"
      class="swimlane-tooltip"
      :class="'tt-' + tooltip.tone"
      :style="{ left: tooltip.x + 'px', top: tooltip.y + 'px' }"
    >
      <div class="tt-title">{{ tooltip.title }}</div>
      <div v-for="(ln, idx) in tooltip.lines" :key="idx" class="tt-line">
        {{ ln }}
      </div>
    </div>
  </div>
</template>

<script setup lang="ts">
import { ref, computed, nextTick, onMounted, onUnmounted } from 'vue'
import { useTestPlatformStore } from '@/stores/testPlatform'
import UiIcon from '@/components/common/UiIcon.vue'
import type {
  SwimlaneTimelineProps,
  FlowGraphNode,
  StageName,
  StepLogRecord,
  AssertionResultRecord,
  PlanRevisionEventRecord
} from '@/types/platform'
import {
  sanitizeDisplayText,
  shortMetricDisplayName,
  isFaultActionText,
  formatHumanAssertionExpression,
  formatHumanAssertionDetail,
  getNodeColor,
  getNodeCategoryLabel
} from '@/utils/displayFormatters'
import { pushToast } from '@/utils/uxFeedback'

const store = useTestPlatformStore()

const props = defineProps<SwimlaneTimelineProps & { selectedStepId?: string }>()
const emit = defineEmits<{
  (e: 'select-step', stepId: string): void
  (
    e: 'select-step-detail',
    payload: { stepId: string; relStartSec?: number; nodeName?: string }
  ): void
}>()

const GLOBAL_ORCH_LANE = '全局编排判定'
const DEFAULT_STAGES: StageName[] = ['环境准备', '测试执行', '环境清理']

const NODE_LABEL_W = 144
const HEADER_H = 40
const PLAN_COL_W = 168
const PLAN_COL_GAP = 22
const PLAN_STAGE_PAD_X = 18
const BLOCK_H = 38
const TRACK_STEP_Y = 44
const BASE_ROW_H = 68
const COMPACT_IDLE_ROW_H = 34

const wrapRef = ref<HTMLElement | null>(null)
const scrollBoxRef = ref<HTMLElement | null>(null)
const svgRef = ref<SVGSVGElement | null>(null)
const containerWidth = ref(960)
const selectedId = ref('')
const compactIdleLanes = ref(true)
const hideIdleLanes = ref(false)
const nowMs = ref(Date.now())

const SWIMLANE_ZOOM_MIN = 1.0
const SWIMLANE_ZOOM_MAX = 8.0
const PAN_DRAG_THRESHOLD_PX = 4
const swimlaneZoom = ref(1.0)
const scrollLeftPx = ref(0)
const isPanning = ref(false)

let panPointerActive = false
let panMoved = false
let suppressNextBlockClick = false
let panStartX = 0
let panStartY = 0
let panOriginScrollLeft = 0
let panOriginScrollTop = 0
let suppressResetTimer: ReturnType<typeof setTimeout> | null = null

function clampSwimlaneZoom(val: number): number {
  const clamped = Math.min(SWIMLANE_ZOOM_MAX, Math.max(SWIMLANE_ZOOM_MIN, val))
  return Math.round(clamped * 100) / 100
}

function onScrollBoxScroll() {
  if (!scrollBoxRef.value) return
  scrollLeftPx.value = Math.max(0, Math.round(scrollBoxRef.value.scrollLeft))
}

function applySwimlaneZoomAnchored(nextZoomRaw: number, clientX?: number) {
  const oldZoom = swimlaneZoom.value
  const nextZoom = clampSwimlaneZoom(nextZoomRaw)
  if (Math.abs(nextZoom - oldZoom) < 0.001) return

  const box = scrollBoxRef.value
  if (!box) {
    swimlaneZoom.value = nextZoom
    return
  }

  const rect = box.getBoundingClientRect()
  const cursorViewportX = clientX !== undefined ? clientX - rect.left : Math.max(NODE_LABEL_W + 40, rect.width / 2)
  const plotOffsetOld = Math.max(0, box.scrollLeft + cursorViewportX - NODE_LABEL_W)
  const ratio = nextZoom / Math.max(0.1, oldZoom)
  const plotOffsetNew = plotOffsetOld * ratio

  swimlaneZoom.value = nextZoom
  nextTick(() => {
    if (!scrollBoxRef.value) return
    const nextScroll = nextZoom <= 1.01 ? 0 : Math.max(0, Math.round(NODE_LABEL_W + plotOffsetNew - cursorViewportX))
    scrollBoxRef.value.scrollLeft = nextScroll
    scrollLeftPx.value = Math.max(0, Math.round(scrollBoxRef.value.scrollLeft))
  })
}

function stepSwimlaneZoom(direction: number) {
  const factor = direction > 0 ? 1.35 : 1 / 1.35
  const target = direction < 0 && swimlaneZoom.value <= 1.38 ? 1.0 : swimlaneZoom.value * factor
  applySwimlaneZoomAnchored(target)
}

function setSwimlaneZoom(target: number) {
  applySwimlaneZoomAnchored(target)
}

function resetSwimlaneView() {
  swimlaneZoom.value = 1.0
  scrollLeftPx.value = 0
  nextTick(() => {
    if (!scrollBoxRef.value) return
    scrollBoxRef.value.scrollLeft = 0
    scrollBoxRef.value.scrollTop = 0
    scrollLeftPx.value = 0
  })
}

function onScrollBoxDblClick(ev: MouseEvent) {
  const box = scrollBoxRef.value
  if (!box) return
  const rect = box.getBoundingClientRect()
  if (ev.clientX - rect.left <= NODE_LABEL_W) return
  const target = swimlaneZoom.value > 1.3 ? 1.0 : 2.6
  applySwimlaneZoomAnchored(target, ev.clientX)
}

function onScrollBoxWheel(ev: WheelEvent) {
  const box = scrollBoxRef.value
  if (!box) return
  const rect = box.getBoundingClientRect()
  const localX = ev.clientX - rect.left
  const localY = ev.clientY - rect.top
  if (localX <= NODE_LABEL_W && !ev.ctrlKey && !ev.metaKey) return

  const hasVerticalOverflow = box.scrollHeight > box.clientHeight + 4
  const overHeaderRuler = localY <= HEADER_H + 6
  const explicitZoomModifier = ev.ctrlKey || ev.metaKey || ev.altKey || ev.shiftKey

  // Zoom horizontal time axis directly on wheel when over time ruler, when no vertical scroll exists, or with modifier/pinch
  if (!explicitZoomModifier && !overHeaderRuler && hasVerticalOverflow) {
    return
  }
  if (Math.abs(ev.deltaY) < 0.5) return
  ev.preventDefault()
  const factor = ev.deltaY < 0 ? 1.18 : 1 / 1.18
  const next = ev.deltaY > 0 && swimlaneZoom.value <= 1.19 ? 1.0 : swimlaneZoom.value * factor
  applySwimlaneZoomAnchored(next, ev.clientX)
}

function detachPanListeners() {
  window.removeEventListener('mousemove', onPanMouseMove)
  window.removeEventListener('mouseup', onPanMouseUp)
}

function onScrollBoxMouseDown(ev: MouseEvent) {
  if (ev.button !== 0 && ev.button !== 1) return
  const box = scrollBoxRef.value
  if (!box) return

  // Ignore clicks on native scrollbar gutter outside clientWidth/clientHeight
  const rect = box.getBoundingClientRect()
  if (ev.clientX - rect.left > box.clientWidth || ev.clientY - rect.top > box.clientHeight) {
    return
  }

  if (ev.button === 1) {
    ev.preventDefault()
  }

  panPointerActive = true
  panMoved = false
  panStartX = ev.clientX
  panStartY = ev.clientY
  panOriginScrollLeft = box.scrollLeft
  panOriginScrollTop = box.scrollTop

  detachPanListeners()
  window.addEventListener('mousemove', onPanMouseMove)
  window.addEventListener('mouseup', onPanMouseUp)
}

function onPanMouseMove(ev: MouseEvent) {
  if (!panPointerActive) return
  const box = scrollBoxRef.value
  if (!box) return

  const dx = ev.clientX - panStartX
  const dy = ev.clientY - panStartY
  if (!panMoved && Math.hypot(dx, dy) >= PAN_DRAG_THRESHOLD_PX) {
    panMoved = true
    isPanning.value = true
    hideTooltip()
  }
  if (panMoved) {
    ev.preventDefault()
    box.scrollLeft = Math.max(0, panOriginScrollLeft - dx)
    box.scrollTop = Math.max(0, panOriginScrollTop - dy)
    scrollLeftPx.value = Math.max(0, Math.round(box.scrollLeft))
  }
}

function onPanMouseUp() {
  detachPanListeners()
  const didPan = panMoved
  panPointerActive = false
  panMoved = false
  isPanning.value = false

  if (didPan) {
    suppressNextBlockClick = true
    if (suppressResetTimer) clearTimeout(suppressResetTimer)
    suppressResetTimer = setTimeout(() => {
      suppressNextBlockClick = false
      suppressResetTimer = null
    }, 80)
  }
}

const effectiveSelectedId = computed(() =>
  props.selectedStepId !== undefined ? props.selectedStepId : selectedId.value
)

let tickTimer: ReturnType<typeof setInterval> | null = null
let resizeObs: ResizeObserver | null = null

onMounted(() => {
  if (wrapRef.value) {
    containerWidth.value = Math.max(760, wrapRef.value.clientWidth - 4)
    if (typeof ResizeObserver !== 'undefined') {
      resizeObs = new ResizeObserver((entries) => {
        const w = entries[0]?.contentRect?.width
        if (w && w > 300) {
          containerWidth.value = Math.max(760, Math.floor(w - 4))
        }
      })
      resizeObs.observe(wrapRef.value)
    }
  }
  tickTimer = setInterval(() => {
    if (props.activeRun?.running) {
      nowMs.value = Date.now()
    }
  }, 150)
})

onUnmounted(() => {
  detachPanListeners()
  if (suppressResetTimer) {
    clearTimeout(suppressResetTimer)
    suppressResetTimer = null
  }
  if (tickTimer) {
    clearInterval(tickTimer)
    tickTimer = null
  }
  if (resizeObs) {
    resizeObs.disconnect()
    resizeObs = null
  }
})

function handleSelectBlock(stepId: string, relStartSec?: number, nodeName?: string) {
  if (suppressNextBlockClick) {
    suppressNextBlockClick = false
    return
  }
  if (!stepId) return
  selectedId.value = selectedId.value === stepId ? '' : stepId
  emit('select-step', stepId)
  emit('select-step-detail', {
    stepId,
    relStartSec,
    nodeName
  })
}

function buildExportTimestamp(): string {
  const d = new Date()
  const pad = (n: number) => String(n).padStart(2, '0')
  return `${d.getFullYear()}${pad(d.getMonth() + 1)}${pad(d.getDate())}_${pad(d.getHours())}${pad(
    d.getMinutes()
  )}${pad(d.getSeconds())}`
}

function serializeSwimlaneSvg(): { svgText: string; width: number; height: number } | null {
  const svgEl = svgRef.value
  if (!svgEl) return null
  const w = Math.max(100, Math.round(svgWidth.value))
  const h = Math.max(80, Math.round(svgHeight.value))
  const clone = svgEl.cloneNode(true) as SVGSVGElement
  const stickyG = clone.querySelector('.swimlane-sticky-left')
  if (stickyG) stickyG.setAttribute('transform', 'translate(0, 0)')
  clone.setAttribute('xmlns', 'http://www.w3.org/2000/svg')
  clone.setAttribute('width', String(w))
  clone.setAttribute('height', String(h))
  clone.setAttribute('viewBox', `0 0 ${w} ${h}`)
  clone.setAttribute(
    'style',
    "background:#FFFFFF;font-family:'Inter','PingFang SC','Microsoft YaHei','Segoe UI',system-ui,sans-serif;"
  )
  const serializer = new XMLSerializer()
  return {
    svgText: serializer.serializeToString(clone),
    width: w,
    height: h
  }
}

function triggerBlobDownload(blob: Blob, filename: string) {
  const url = URL.createObjectURL(blob)
  const link = document.createElement('a')
  link.href = url
  link.download = filename
  document.body.appendChild(link)
  link.click()
  document.body.removeChild(link)
  setTimeout(() => URL.revokeObjectURL(url), 1500)
}

function exportSwimlaneSvg() {
  const payload = serializeSwimlaneSvg()
  if (!payload) return
  const filename = `swimlane_${props.mode}_${buildExportTimestamp()}.svg`
  const blob = new Blob(['<?xml version="1.0" encoding="UTF-8"?>\n' + payload.svgText], {
    type: 'image/svg+xml;charset=utf-8'
  })
  triggerBlobDownload(blob, filename)
  pushToast({
    title: '已导出跨节点泳道图',
    detail: `${filename}（白底矢量 SVG）`,
    tone: 'success'
  })
}

function exportSwimlanePng() {
  const payload = serializeSwimlaneSvg()
  if (!payload) return
  const filename = `swimlane_${props.mode}_${buildExportTimestamp()}.png`
  const svgBlob = new Blob([payload.svgText], {
    type: 'image/svg+xml;charset=utf-8'
  })
  const url = URL.createObjectURL(svgBlob)
  const img = new Image()
  img.onload = () => {
    try {
      const scale = 2
      const canvas = document.createElement('canvas')
      canvas.width = payload.width * scale
      canvas.height = payload.height * scale
      const ctx = canvas.getContext('2d')
      if (!ctx) {
        URL.revokeObjectURL(url)
        return
      }
      ctx.fillStyle = '#FFFFFF'
      ctx.fillRect(0, 0, canvas.width, canvas.height)
      ctx.scale(scale, scale)
      ctx.drawImage(img, 0, 0, payload.width, payload.height)
      URL.revokeObjectURL(url)

      canvas.toBlob((pngBlob) => {
        if (!pngBlob) return
        triggerBlobDownload(pngBlob, filename)
        pushToast({
          title: '已导出跨节点泳道图',
          detail: `${filename}（2x 高清白底 PNG）`,
          tone: 'success'
        })
      }, 'image/png')
    } catch {
      URL.revokeObjectURL(url)
      pushToast({
        title: '导出泳道 PNG 失败',
        detail: '可尝试导出矢量 SVG 格式',
        tone: 'error'
      })
    }
  }
  img.onerror = () => {
    URL.revokeObjectURL(url)
    pushToast({
      title: '导出泳道 PNG 失败',
      detail: '浏览器画布栅格化异常，请尝试导出 SVG',
      tone: 'error'
    })
  }
  img.src = url
}

// ==================== TOOLTIP STATE ====================
const tooltip = ref<{
  visible: boolean
  x: number
  y: number
  title: string
  lines: string[]
  tone: string
}>({
  visible: false,
  x: 0,
  y: 0,
  title: '',
  lines: [],
  tone: 'cmd'
})

function positionTooltipFromEvent(ev: MouseEvent) {
  const wrap = wrapRef.value
  if (!wrap) return
  const rect = wrap.getBoundingClientRect()
  const maxX = Math.max(40, rect.width - 310)
  const maxY = Math.max(30, rect.height - 130)
  tooltip.value.x = Math.min(maxX, Math.max(10, ev.clientX - rect.left + 14))
  tooltip.value.y = Math.min(maxY, Math.max(10, ev.clientY - rect.top + 14))
}

function showTooltip(ev: MouseEvent, title: string, lines: string[], tone = 'cmd') {
  if (isPanning.value) return
  tooltip.value.title = sanitizeDisplayText(title)
  tooltip.value.lines = lines.filter(Boolean).map(l => sanitizeDisplayText(l))
  tooltip.value.tone = tone
  tooltip.value.visible = true
  positionTooltipFromEvent(ev)
}

function onWrapMouseMove(ev: MouseEvent) {
  if (tooltip.value.visible) {
    positionTooltipFromEvent(ev)
  }
}

function hideTooltip() {
  tooltip.value.visible = false
}

// ==================== NODE HELPERS ====================
function extractNodeFromPath(rawPath?: string): string {
  if (!rawPath) return ''
  const m = rawPath.match(/(?:\/root)?\/([^/\s"']+)\/(?:被测软件|测试站组件)/)
  if (m && m[1] !== 'root') return m[1]
  const mRoot = rawPath.match(/\/root\/([^/\s"']+)/)
  return mRoot ? mRoot[1] : ''
}

function sortParticipatingNodes(nodeSet: Set<string>, includeGlobal: boolean): string[] {
  const ordered: string[] = []
  const configuredOrder = store.nodes.map(n => n.name)
  for (const name of configuredOrder) {
    if (nodeSet.has(name)) ordered.push(name)
  }
  const extra = Array.from(nodeSet).filter(
    name => name !== GLOBAL_ORCH_LANE && !configuredOrder.includes(name)
  )
  extra.sort((a, b) => a.localeCompare(b, 'zh-CN'))
  ordered.push(...extra)
  if (includeGlobal || nodeSet.has(GLOBAL_ORCH_LANE)) {
    ordered.push(GLOBAL_ORCH_LANE)
  }
  return ordered
}

function nodeRoleAccent(nodeName: string): string {
  if (nodeName === GLOBAL_ORCH_LANE) return '#64748B'
  const nodeObj = store.nodes.find(n => n.name === nodeName)
  if (nodeObj && !nodeObj.online) return '#EF4444'
  return '#CBD5E1'
}

function nodeRoleTag(nodeName: string): string {
  if (nodeName === GLOBAL_ORCH_LANE) return '全局编排调度'
  const nodeObj = store.nodes.find(n => n.name === nodeName) || null
  return getNodeCategoryLabel(nodeName, nodeObj)
}

function estimateTextWidthPx(text: string, cjkPx = 10.8, asciiPx = 6.2): number {
  let w = 0
  for (const ch of text) {
    w += ch.charCodeAt(0) > 255 ? cjkPx : asciiPx
  }
  return w
}

function truncateByPx(text: string, maxPx: number, cjkPx = 10.8, asciiPx = 6.2): string {
  const clean = sanitizeDisplayText(text).trim()
  if (!clean) return ''
  if (estimateTextWidthPx(clean, cjkPx, asciiPx) <= maxPx) return clean
  const budget = Math.max(18, maxPx - asciiPx * 1.4)
  let acc = 0
  let out = ''
  for (const ch of clean) {
    const cw = ch.charCodeAt(0) > 255 ? cjkPx : asciiPx
    if (acc + cw > budget && out.length >= 3) break
    out += ch
    acc += cw
  }
  return out + '…'
}

function stripRedundantLanePrefix(text: string, lane: string): string {
  let clean = sanitizeDisplayText(text).trim()
  if (!lane) return clean
  const escaped = lane.replace(/[.*+?^${}()|[\]\\]/g, '\\$&')
  clean = clean.replace(new RegExp(`^${escaped}\\s*[:：]\\s*`), '')
  // Also strip repeated ", <lane>: " in compound same-node assertions
  clean = clean.replace(new RegExp(`,\\s*${escaped}\\s*[:：]\\s*`, 'g'), ', ')
  return clean
}

function truncateText(text: string, maxChars: number): string {
  return truncateByPx(text, maxChars * 8.6, 10.8, 6.2)
}

function isFaultFlowNode(n: FlowGraphNode): boolean {
  if (n.kind === 'fault' || n.spec?.category === 'fault') return true
  return isFaultActionText(`${n.spec?.path || ''} ${n.label || ''}`)
}

function isFaultStepLog(s: StepLogRecord): boolean {
  if (s.action_type === 'fault') return true
  return isFaultActionText(`${s.target_path || ''} ${s.step_name || ''}`)
}

function shortPlanNodeAction(n: FlowGraphNode): string {
  const spec = n.spec || {}
  if (n.kind === 'assertion') {
    const expr = spec.condition_text || n.label.replace(/^断言\s*/, '')
    return formatHumanAssertionExpression(expr)
  }
  if (n.kind === 'condition') {
    const expr = spec.condition_text || n.label
    return `如果 ${formatHumanAssertionExpression(expr)}`
  }
  if (n.kind === 'wait' || spec.action === 'wait' || spec.action === 'wait_until') {
    if (spec.action === 'wait_until') {
      const field = shortMetricDisplayName(spec.path || '') || '条件'
      return `等待 ${field} ${spec.op || '>='} ${spec.expected ?? ''}`
    }
    const dur = spec.duration_ms ?? n.label
    return typeof dur === 'number' ? `等待 ${dur}ms` : sanitizeDisplayText(n.label)
  }
  if (spec.path) {
    const last = shortMetricDisplayName(spec.path)
    if (last) return last
  }
  return sanitizeDisplayText(n.label.replace(/^(?:调用|注入故障):\s*/, ''))
}

function resolvePlanNodeLane(n: FlowGraphNode): string {
  const direct = (n.node_name || n.spec?.node_name || '').trim()
  if (direct && direct !== '中心控制端' && direct !== '事件监听器') {
    return direct
  }
  if (n.kind !== 'condition' && n.kind !== 'wait') {
    const fromPath = extractNodeFromPath(n.spec?.path || n.spec?.condition_text || '')
    if (fromPath) return fromPath
  }
  return GLOBAL_ORCH_LANE
}

// ==================== TONE PALETTE ====================
interface BlockPalette {
  fill: string
  stroke: string
  accent: string
  titleColor: string
  subColor: string
}

function getTonePalette(tone: string): BlockPalette {
  switch (tone) {
    case 'fault':
      return {
        fill: '#FFF7ED',
        stroke: '#EA580C',
        accent: '#EA580C',
        titleColor: '#9A3412',
        subColor: '#C2410C'
      }
    case 'assert':
    case 'pass':
      return {
        fill: '#F0FDF4',
        stroke: '#16A34A',
        accent: '#16A34A',
        titleColor: '#14532D',
        subColor: '#15803D'
      }
    case 'fail':
      return {
        fill: '#FEF2F2',
        stroke: '#DC2626',
        accent: '#DC2626',
        titleColor: '#991B1B',
        subColor: '#B91C1C'
      }
    case 'event':
    case 'condition':
      return {
        fill: '#F5F3FF',
        stroke: '#7C3AED',
        accent: '#7C3AED',
        titleColor: '#4C1D95',
        subColor: '#6D28D9'
      }
    case 'wait':
      return {
        fill: '#F0F9FF',
        stroke: '#2563EB',
        accent: '#2563EB',
        titleColor: '#1E3A8A',
        subColor: '#1D4ED8'
      }
    case 'running':
      return {
        fill: '#EFF6FF',
        stroke: '#1D6FE2',
        accent: '#1D6FE2',
        titleColor: '#1E3A8A',
        subColor: '#1D4ED8'
      }
    case 'skipped':
      return {
        fill: '#F8FAFC',
        stroke: '#94A3B8',
        accent: '#94A3B8',
        titleColor: '#64748B',
        subColor: '#94A3B8'
      }
    default:
      return {
        fill: '#FFFFFF',
        stroke: '#3B82F6',
        accent: '#1D6FE2',
        titleColor: '#1E293B',
        subColor: '#475569'
      }
  }
}

// ==================== PLAN MODE COMPUTATION ====================
interface SamplingBarRender {
  stage: StageName
  x: number
  width: number
  label: string
  tooltipTitle: string
  tooltipLines: string[]
}

interface PlanBlockRender {
  key: string
  id: string
  emitStepId: string
  stage: StageName
  nodeName: string
  col: number
  track: number
  x: number
  y: number
  width: number
  height: number
  tone: string
  dashed?: boolean
  fill: string
  stroke: string
  accent: string
  titleColor: string
  subColor: string
  topText: string
  subText: string
  tooltipTitle: string
  tooltipLines: string[]
  parentParallelId?: string
  parentParallelName?: string
  timeWindow?: {
    after_step_id?: string
    at_least_ms: number
    at_most_ms: number
  }
}

const planComputed = computed(() => {
  const fg = props.flowGraph
  if (props.mode !== 'plan' || !fg) {
    return null
  }

  const actionableNodes = (fg.nodes || []).filter(
    n => n.kind !== 'stage_header' && n.kind !== 'join'
  )
  const samplingRules = Array.isArray(fg.sampling_rules) ? fg.sampling_rules : []
  const watchers = Array.isArray(fg.event_watchers) ? fg.event_watchers : []

  const nodeSet = new Set<string>()
  let needGlobalLane = false

  for (const n of actionableNodes) {
    const lane = resolvePlanNodeLane(n)
    if (lane === GLOBAL_ORCH_LANE) needGlobalLane = true
    else nodeSet.add(lane)
  }

  for (const sr of samplingRules) {
    if (Array.isArray(sr.nodes)) {
      for (const nm of sr.nodes) {
        if (nm) nodeSet.add(nm)
      }
    }
    const paths = Array.isArray(sr.paths) ? sr.paths : Array.isArray(sr.metrics) ? sr.metrics : []
    for (const p of paths) {
      const nm = extractNodeFromPath(typeof p === 'string' ? p : p?.path)
      if (nm) nodeSet.add(nm)
    }
  }

  for (const ew of watchers) {
    const srcNode = extractNodeFromPath(ew.path || ew.condition_text)
    if (srcNode) nodeSet.add(srcNode)
    for (const act of ew.actions || []) {
      const actNode = act.node_name || extractNodeFromPath(act.path)
      if (actNode) nodeSet.add(actNode)
    }
  }

  const orderedNodes = sortParticipatingNodes(nodeSet, needGlobalLane)
  if (orderedNodes.length === 0) {
    return {
      rows: [],
      stageBands: [],
      blocks: [] as PlanBlockRender[],
      parallelFrames: [],
      timeWindowLinks: [],
      watcherLinks: [],
      svgWidth: containerWidth.value,
      svgHeight: 160
    }
  }

  // Assign topological columns per stage
  const nodeById = new Map<string, FlowGraphNode>()
  for (const n of fg.nodes || []) nodeById.set(n.id, n)

  // Build adjacency skipping join / stage_header nodes
  const rawNext = new Map<string, string[]>()
  for (const e of fg.edges || []) {
    if (!rawNext.has(e.from)) rawNext.set(e.from, [])
    rawNext.get(e.from)!.push(e.to)
  }

  function resolveEffectiveTargets(fromId: string, stage: StageName): string[] {
    const out: string[] = []
    const queue = [...(rawNext.get(fromId) || [])]
    const visited = new Set<string>()
    while (queue.length > 0) {
      const cur = queue.shift()!
      if (visited.has(cur)) continue
      visited.add(cur)
      const target = nodeById.get(cur)
      if (!target || target.stage !== stage) continue
      if (target.kind === 'join' || target.kind === 'stage_header') {
        queue.push(...(rawNext.get(cur) || []))
      } else {
        out.push(cur)
      }
    }
    return out
  }

  interface DraftPlanItem {
    key: string
    id: string
    emitStepId: string
    stage: StageName
    nodeName: string
    col: number
    tone: string
    dashed?: boolean
    topRaw: string
    subRaw: string
    tooltipTitle: string
    tooltipLines: string[]
    parentParallelId?: string
    parentParallelName?: string
    timeWindow?: {
      after_step_id?: string
      at_least_ms: number
      at_most_ms: number
    }
    watcherSourceFor?: string[]
  }

  const orderedStages: StageName[] = (() => {
    if (Array.isArray(fg.phase_order) && fg.phase_order.length > 0) {
      return fg.phase_order
    }
    const hdrs = (fg.nodes || [])
      .filter(n => n.kind === 'stage_header' && n.stage)
      .map(n => n.stage)
    if (hdrs.length > 0) return Array.from(new Set(hdrs))
    return DEFAULT_STAGES
  })()

  const draftItems: DraftPlanItem[] = []
  const stageColCounts: Record<string, number> = {}
  const stageActionCounts: Record<string, number> = {}
  for (const stg of orderedStages) {
    stageColCounts[stg] = 1
    stageActionCounts[stg] = 0
  }

  for (const stg of orderedStages) {
    const stgNodes = actionableNodes
      .filter(n => n.stage === stg)
      .sort((a, b) => (a.y - b.y) || (a.x - b.x))
    const stgWatchers = watchers.filter(w => w.stage === stg)
    stageActionCounts[stg] = stgNodes.length + stgWatchers.length

    // Group parallel siblings into canonical group keys so they share identical column
    const groupKeyOf = (n: FlowGraphNode) =>
      n.parent_parallel_id ? `PAR::${n.parent_parallel_id}` : `NODE::${n.id}`

    const groupOrder: string[] = []
    const groupMembers = new Map<string, FlowGraphNode[]>()
    for (const n of stgNodes) {
      const gk = groupKeyOf(n)
      if (!groupMembers.has(gk)) {
        groupMembers.set(gk, [])
        groupOrder.push(gk)
      }
      groupMembers.get(gk)!.push(n)
    }

    const groupCol = new Map<string, number>()
    for (let idx = 0; idx < groupOrder.length; idx++) {
      groupCol.set(groupOrder[idx], 0)
    }

    // Relax topological ranks over DAG edges
    for (let pass = 0; pass < groupOrder.length + 2; pass++) {
      let changed = false
      for (const n of stgNodes) {
        const gFrom = groupKeyOf(n)
        const baseC = groupCol.get(gFrom) || 0
        for (const tid of resolveEffectiveTargets(n.id, stg)) {
          const tn = nodeById.get(tid)
          if (!tn) continue
          const gTo = groupKeyOf(tn)
          if (gTo === gFrom) continue
          const curTo = groupCol.get(gTo) || 0
          if (curTo < baseC + 1) {
            groupCol.set(gTo, baseC + 1)
            changed = true
          }
        }
      }
      if (!changed) break
    }

    // Fallback sequential ordering if edges were omitted between unconnected items
    if ((fg.edges || []).length === 0 && groupOrder.length > 1) {
      groupOrder.forEach((gk, idx) => groupCol.set(gk, idx))
    }

    let maxCol = 0
    for (const c of groupCol.values()) {
      if (c > maxCol) maxCol = c
    }

    for (const n of stgNodes) {
      const col = groupCol.get(groupKeyOf(n)) || 0
      const lane = resolvePlanNodeLane(n)
      const spec = n.spec || {}
      const isFault = isFaultFlowNode(n)
      let tone = 'cmd'
      if (isFault) tone = 'fault'
      else if (n.kind === 'assertion') tone = 'assert'
      else if (n.kind === 'condition') tone = 'condition'
      else if (n.kind === 'wait' || spec.action === 'wait' || spec.action === 'wait_until') tone = 'wait'

      const actionDesc = shortPlanNodeAction(n)
      const prefixIcon =
        tone === 'assert'
          ? '✓ '
          : tone === 'fault'
            ? '⚠ '
            : tone === 'condition'
              ? '⑂ '
              : tone === 'wait'
                ? '⏱ '
                : ''
      const topRaw = `${prefixIcon}[${n.id}] ${actionDesc}`

      // Sub-line tags: fault duration / assertion mode / branch / time window
      const tags: string[] = []
      if (n.parent_if_branch) {
        tags.push(n.parent_if_branch === 'then' ? '分支:满足' : '分支:不满足')
      }
      if (isFault) {
        const dur = spec.args?.duration_ms ?? spec.duration_ms
        tags.push(dur ? `故障扰动 · ${dur}ms` : '故障扰动注入')
      } else if (n.kind === 'assertion') {
        if (spec.mode === 'within_hold') {
          tags.push(`限时 ${spec.within_ms || 5000}ms · 保持 ${spec.hold_ms || 2000}ms`)
        } else if (spec.mode === 'within') {
          tags.push(`限时 ${spec.within_ms || 5000}ms`)
          if (spec.hold_ms) tags.push(`保持 ${spec.hold_ms}ms`)
        } else if (spec.mode === 'hold') {
          tags.push(`持续保持 ${spec.hold_ms || 2000}ms`)
        } else {
          tags.push('即时核查')
        }
        if (spec.extended_observe_ms) tags.push(`扩展观察 ${spec.extended_observe_ms}ms`)
      } else if (tone === 'wait') {
        if (spec.timeout_ms) tags.push(`上限 ${spec.timeout_ms}ms`)
        else if (spec.duration_ms) tags.push(`时长 ${spec.duration_ms}ms`)
        else tags.push('同步等待')
      } else if (tone === 'condition') {
        tags.push('运行期条件分支')
      } else {
        tags.push('控制指令')
      }
      if (spec.time_window) {
        tags.push(`窗口 [${spec.time_window.at_least_ms}~${spec.time_window.at_most_ms}ms]`)
      }

      const ttLines: string[] = [
        `所属阶段：${stg} · 参测节点：${lane}`,
        `动作内容：${actionDesc}`
      ]
      if (tags.length > 0) ttLines.push(`属性约束：${tags.join(' ｜ ')}`)
      if (spec.time_window?.after_step_id) {
        ttLines.push(
          `前置锚点：自 [${spec.time_window.after_step_id}] 完成后 ${spec.time_window.at_least_ms}~${spec.time_window.at_most_ms} ms`
        )
      }

      draftItems.push({
        key: n.id,
        id: n.id,
        emitStepId: n.id,
        stage: stg,
        nodeName: lane,
        col,
        tone,
        topRaw,
        subRaw: tags.join(' · '),
        tooltipTitle: `[${n.id}] ${sanitizeDisplayText(n.label)}`,
        tooltipLines: ttLines,
        parentParallelId: n.parent_parallel_id,
        parentParallelName: n.parent_parallel_name,
        timeWindow: spec.time_window
      })
    }

    // Add Background Event Watchers in their dedicated columns at end of stage
    let watcherCol = stgNodes.length > 0 ? maxCol + 1 : 0
    for (const ew of stgWatchers) {
      const srcLane =
        extractNodeFromPath(ew.path || ew.condition_text) ||
        orderedNodes[0] ||
        GLOBAL_ORCH_LANE
      const condHuman = formatHumanAssertionExpression(ew.condition_text)
      const targetKeys: string[] = []

      const actCol = (ew.actions || []).some(
        a => (a.node_name || extractNodeFromPath(a.path) || srcLane) === srcLane
      )
        ? watcherCol + 1
        : watcherCol

      for (const act of ew.actions || []) {
        const actLane = act.node_name || extractNodeFromPath(act.path) || srcLane
        const actKey = `EW_ACT::${ew.watcher_id}::${act.step_id}`
        targetKeys.push(actKey)
        const actShort =
          shortMetricDisplayName(act.path || '') ||
          sanitizeDisplayText((act.name || act.step_id).replace(/^调用:\s*/, ''))
        draftItems.push({
          key: actKey,
          id: act.step_id,
          emitStepId: ew.watcher_id,
          stage: stg,
          nodeName: actLane,
          col: actCol,
          tone: 'event',
          dashed: true,
          topRaw: `⚡ [${act.step_id}] ${actShort}`,
          subRaw: `由 [${ew.watcher_id}] 异步触发`,
          tooltipTitle: `异步响应动作 [${act.step_id}]`,
          tooltipLines: [
            `触发来源：后台事件监听器 [${ew.watcher_id}]`,
            `目标节点：${actLane}`,
            `执行动作：${actShort}`
          ]
        })
      }

      draftItems.push({
        key: `EW_SRC::${ew.watcher_id}`,
        id: ew.watcher_id,
        emitStepId: ew.watcher_id,
        stage: stg,
        nodeName: srcLane,
        col: watcherCol,
        tone: 'event',
        dashed: true,
        topRaw: `⚡ 当 [${ew.watcher_id}] 触发`,
        subRaw: `${condHuman}${ew.delay_ms ? ` · 延迟${ew.delay_ms}ms` : ''}`,
        tooltipTitle: `⚡ 后台事件监听 [${ew.watcher_id}]`,
        tooltipLines: [
          `监听节点：${srcLane}（${stg}阶段全程后台监听）`,
          `触发条件：${condHuman}`,
          `触发参数：延迟 ${ew.delay_ms ?? 0}ms · 最多触发 ${ew.max_triggers ?? 1} 次`
        ],
        watcherSourceFor: targetKeys
      })

      watcherCol = actCol + 1
      if (watcherCol - 1 > maxCol) maxCol = watcherCol - 1
    }

    stageColCounts[stg] = Math.max(1, stgNodes.length === 0 && stgWatchers.length === 0 ? 1 : maxCol + 1)
  }

  // Compute horizontal geometry of stage bands (stretching proportionally if viewport is wider)
  const rawStageWidths = orderedStages.map(
    stg => PLAN_STAGE_PAD_X * 2 + stageColCounts[stg] * PLAN_COL_W + (stageColCounts[stg] - 1) * PLAN_COL_GAP
  )
  const minTotalPlotW = rawStageWidths.reduce((acc, w) => acc + w, 0)
  const baseAvailW = Math.max(minTotalPlotW, containerWidth.value - NODE_LABEL_W)
  const availPlotW = Math.round(baseAvailW * swimlaneZoom.value)
  const scaleX = availPlotW / Math.max(1, minTotalPlotW)

  const stagePalette: Record<
    string,
    { headerFill: string; bodyFill: string; headerText: string }
  > = {
    环境准备: {
      headerFill: '#F1F5F9',
      bodyFill: 'rgba(241, 245, 249, 0.25)',
      headerText: '#334155'
    },
    测试执行: {
      headerFill: '#EFF6FF',
      bodyFill: 'rgba(239, 246, 255, 0.22)',
      headerText: '#1D4ED8'
    },
    环境清理: {
      headerFill: '#F0FDF4',
      bodyFill: 'rgba(240, 253, 244, 0.22)',
      headerText: '#15803D'
    }
  }

  let curStageX = NODE_LABEL_W
  const stageBands = orderedStages.map((stg, idx) => {
    const width = Math.round(rawStageWidths[idx] * scaleX)
    const pal = stagePalette[stg] || stagePalette['测试执行']
    const band = {
      stage: stg,
      x: curStageX,
      width,
      cols: stageColCounts[stg],
      colWidth: Math.min(540, Math.round(PLAN_COL_W * scaleX)),
      stepCount: stageActionCounts[stg],
      ...pal
    }
    curStageX += width
    return band
  })
  const totalSvgWidth = curStageX

  const stageBandMap = new Map(stageBands.map(b => [b.stage, b]))

  // Sampling coverage per (nodeName, stage)
  const samplingByNodeStage = new Map<string, SamplingBarRender[]>()
  for (const nodeName of orderedNodes) {
    const bars: SamplingBarRender[] = []
    for (const sr of samplingRules) {
      const stg = (sr.stage as StageName) || '测试执行'
      const band = stageBandMap.get(stg)
      if (!band) continue

      const allPaths: string[] = (Array.isArray(sr.paths) ? sr.paths : Array.isArray(sr.metrics) ? sr.metrics : [])
        .map((p: any) => (typeof p === 'string' ? p : p?.path || ''))
        .filter(Boolean)
      const nodePaths = allPaths.filter(
        p => p.startsWith(`/root/${nodeName}/`) || p.startsWith(`/${nodeName}/`)
      )
      const explicitlyListed = Array.isArray(sr.nodes) && sr.nodes.includes(nodeName)

      if (nodePaths.length > 0 || explicitlyListed) {
        const count = nodePaths.length
        const interval = sr.interval_ms ?? 500
        const metricNames = nodePaths.map(p => shortMetricDisplayName(p))
        bars.push({
          stage: stg,
          x: band.x + 8,
          width: Math.max(60, band.width - 16),
          label: count > 0 ? `持续采样 ${interval}ms · ${count}项` : `持续采样 ${interval}ms`,
          tooltipTitle: `${nodeName} · ${stg}阶段后台持续采样`,
          tooltipLines: [
            `采样周期：每 ${interval} ms 采集一次${count > 0 ? `（共 ${count} 项指标）` : ''}`,
            ...(metricNames.length > 0 ? [`采集指标：${metricNames.join('、')}`] : [])
          ]
        })
      }
    }
    samplingByNodeStage.set(nodeName, bars)
  }

  // Assign sub-tracks if multiple items share identical (nodeName, stage, col)
  const cellTrackCounter = new Map<string, number>()
  const maxTracksPerNode = new Map<string, number>()
  for (const nm of orderedNodes) maxTracksPerNode.set(nm, 1)

  const itemTracks = new Map<string, number>()
  for (const item of draftItems) {
    const cellKey = `${item.nodeName}::${item.stage}::${item.col}`
    const trk = cellTrackCounter.get(cellKey) || 0
    itemTracks.set(item.key, trk)
    cellTrackCounter.set(cellKey, trk + 1)
    if (trk + 1 > (maxTracksPerNode.get(item.nodeName) || 1)) {
      maxTracksPerNode.set(item.nodeName, trk + 1)
    }
  }

  // Build Row Y layout
  let curRowY = HEADER_H
  const rows = orderedNodes.map((nodeName) => {
    const hasSampling = (samplingByNodeStage.get(nodeName)?.length || 0) > 0
    const tracks = maxTracksPerNode.get(nodeName) || 1
    const topOffset = hasSampling ? 26 : 12
    const height = Math.max(BASE_ROW_H, topOffset + tracks * TRACK_STEP_Y + 8)
    const row = {
      nodeName,
      y: curRowY,
      height,
      topOffset,
      isCompact: false,
      samplingBars: samplingByNodeStage.get(nodeName) || [],
      faultBands: [] as any[]
    }
    curRowY += height
    return row
  })
  const totalSvgHeight = curRowY
  const rowMap = new Map(rows.map(r => [r.nodeName, r]))

  // Position every Plan Block
  const blocks: PlanBlockRender[] = []
  const blockById = new Map<string, PlanBlockRender>()
  const blockByKey = new Map<string, PlanBlockRender>()

  for (const item of draftItems) {
    const band = stageBandMap.get(item.stage)
    const row = rowMap.get(item.nodeName)
    if (!band || !row) continue

    const colSpanW =
      band.cols > 1
        ? (band.width - PLAN_STAGE_PAD_X * 2 - band.colWidth) / (band.cols - 1)
        : 0
    const x = Math.round(band.x + PLAN_STAGE_PAD_X + item.col * colSpanW)
    const trk = itemTracks.get(item.key) || 0
    const y = Math.round(row.y + row.topOffset + trk * TRACK_STEP_Y)
    const width = band.colWidth
    const pal = getTonePalette(item.tone)
    const availTextPx = Math.max(72, width - 18)

    const rendered: PlanBlockRender = {
      key: item.key,
      id: item.id,
      emitStepId: item.emitStepId,
      stage: item.stage,
      nodeName: item.nodeName,
      col: item.col,
      track: trk,
      x,
      y,
      width,
      height: BLOCK_H,
      tone: item.tone,
      dashed: item.dashed,
      ...pal,
      topText: truncateByPx(item.topRaw, availTextPx, 11.2, 6.5),
      subText: truncateByPx(item.subRaw, availTextPx, 9.8, 5.6),
      tooltipTitle: item.tooltipTitle,
      tooltipLines: item.tooltipLines,
      parentParallelId: item.parentParallelId,
      parentParallelName: item.parentParallelName,
      timeWindow: item.timeWindow
    }
    blocks.push(rendered)
    blockByKey.set(item.key, rendered)
    if (!item.key.startsWith('EW_ACT::')) {
      blockById.set(item.id, rendered)
    }
  }

  // Parallel Group Vertical Frames
  const parGroups = new Map<string, PlanBlockRender[]>()
  for (const b of blocks) {
    if (!b.parentParallelId) continue
    if (!parGroups.has(b.parentParallelId)) parGroups.set(b.parentParallelId, [])
    parGroups.get(b.parentParallelId)!.push(b)
  }
  const parallelFrames = Array.from(parGroups.entries()).map(([pid, list]) => {
    const minX = Math.min(...list.map(b => b.x)) - 6
    const maxX = Math.max(...list.map(b => b.x + b.width)) + 6
    const minY = Math.min(...list.map(b => b.y)) - 6
    const maxY = Math.max(...list.map(b => b.y + b.height)) + 6
    return {
      id: pid,
      x: minX,
      y: minY,
      width: maxX - minX,
      height: maxY - minY
    }
  })

  // Time Window Cross-Step Dependency Arrows
  const timeWindowLinks: Array<{
    fromId: string
    toId: string
    pathD: string
    badgeX: number
    badgeY: number
    badgeW: number
    label: string
  }> = []

  for (const b of blocks) {
    const tw = b.timeWindow
    if (!tw || !tw.after_step_id) continue
    const anchor = blockById.get(tw.after_step_id)
    if (!anchor) continue

    const x1 = anchor.x + anchor.width
    const y1 = anchor.y + anchor.height / 2
    const x2 = b.x
    const y2 = b.y + b.height / 2
    const midX = (x1 + x2) / 2
    const pathD =
      x2 >= x1 + 8
        ? `M ${x1} ${y1} C ${midX} ${y1}, ${midX} ${y2}, ${x2 - 2} ${y2}`
        : `M ${x1} ${y1} C ${x1 + 26} ${y1}, ${x2 - 26} ${y2}, ${x2 - 2} ${y2}`

    const label = `[${tw.at_least_ms}~${tw.at_most_ms} ms]`
    timeWindowLinks.push({
      fromId: anchor.id,
      toId: b.id,
      pathD,
      badgeX: Math.round((x1 + x2) / 2),
      badgeY: Math.round((y1 + y2) / 2 - 10),
      badgeW: Math.max(76, label.length * 6.4 + 12),
      label
    })
  }

  // Event Watcher Dashed Trigger Arrows
  const watcherLinks: Array<{ id: string; pathD: string }> = []
  for (const item of draftItems) {
    if (!item.watcherSourceFor || item.watcherSourceFor.length === 0) continue
    const srcBlk = blockByKey.get(item.key)
    if (!srcBlk) continue
    for (const targetKey of item.watcherSourceFor) {
      const dstBlk = blockByKey.get(targetKey)
      if (!dstBlk) continue
      const sameCol = srcBlk.x === dstBlk.x
      const x1 = sameCol ? srcBlk.x + srcBlk.width / 2 : srcBlk.x + srcBlk.width
      const y1 = sameCol
        ? (dstBlk.y > srcBlk.y ? srcBlk.y + srcBlk.height : srcBlk.y)
        : srcBlk.y + srcBlk.height / 2
      const x2 = sameCol ? dstBlk.x + dstBlk.width / 2 : dstBlk.x - 2
      const y2 = sameCol
        ? (dstBlk.y > srcBlk.y ? dstBlk.y - 2 : dstBlk.y + dstBlk.height + 2)
        : dstBlk.y + dstBlk.height / 2
      const midX = (x1 + x2) / 2
      const pathD = sameCol
        ? `M ${x1} ${y1} L ${x2} ${y2}`
        : `M ${x1} ${y1} C ${midX} ${y1}, ${midX} ${y2}, ${x2} ${y2}`
      watcherLinks.push({
        id: `${item.key}->${targetKey}`,
        pathD
      })
    }
  }

  return {
    rows,
    stageBands,
    blocks,
    parallelFrames,
    timeWindowLinks,
    watcherLinks,
    svgWidth: totalSvgWidth,
    svgHeight: totalSvgHeight
  }
})

// ==================== RUNTIME MODE COMPUTATION ====================
interface RuntimeBlockRender {
  key: string
  stepId: string
  nodeName: string
  stage: string
  startMs: number
  endMs: number
  x: number
  y: number
  width: number
  naturalW: number
  height: number
  tone: string
  isRunning: boolean
  isSkipped: boolean
  fill: string
  stroke: string
  accent: string
  titleColor: string
  subColor: string
  label: string
  subLabel: string
  tooltipTitle: string
  tooltipLines: string[]
}

const runtimeComputed = computed(() => {
  if (props.mode !== 'runtime') return null

  const logs = props.stepLogs || []
  const asserts = props.assertions || []
  const fg = props.flowGraph
  const ar = props.activeRun
  const rs = props.runSummary

  const fgNodeMap = new Map<string, FlowGraphNode>()
  const fgWatcherMap = new Map<string, string>()
  if (fg) {
    for (const n of fg.nodes || []) fgNodeMap.set(n.id, n)
    for (const ew of fg.event_watchers || []) {
      const wNode = extractNodeFromPath(ew.path || ew.condition_text)
      if (wNode) fgWatcherMap.set(ew.watcher_id, wNode)
    }
  }

  // Determine run start epoch baseline
  let baseMs = 0
  if (ar?.start_epoch_ms && ar.start_epoch_ms > 0) {
    baseMs = ar.start_epoch_ms
  } else if (rs?.start_epoch_ms && rs.start_epoch_ms > 0) {
    baseMs = rs.start_epoch_ms
  } else {
    let earliest = Infinity
    for (const l of logs) {
      if (l.start_epoch_ms > 0 && l.start_epoch_ms < earliest) earliest = l.start_epoch_ms
    }
    for (const a of asserts) {
      const aStart = (a.timestamp_ms || 0) - (a.elapsed_ms || 0)
      if (aStart > 0 && aStart < earliest) earliest = aStart
    }
    baseMs = Number.isFinite(earliest) ? earliest : 0
  }

  function resolveRuntimeLane(
    rawNodeName: string | undefined,
    stepId: string,
    pathOrExpr?: string
  ): string {
    const clean = (rawNodeName || '').trim()
    if (
      clean &&
      clean !== '中心控制端' &&
      clean !== '事件监听器' &&
      clean !== '中心评估指标'
    ) {
      return clean
    }
    const fnode = fgNodeMap.get(stepId)
    if (fnode) {
      const lane = resolvePlanNodeLane(fnode)
      if (lane) return lane
    }
    const fromWatcher = fgWatcherMap.get(stepId)
    if (fromWatcher) return fromWatcher
    const fromPath = extractNodeFromPath(pathOrExpr)
    if (fromPath) return fromPath
    return GLOBAL_ORCH_LANE
  }

  // Index assertions by assertion_id
  const assertionsById = new Map<string, AssertionResultRecord>()
  for (const a of asserts) {
    if (a.assertion_id) assertionsById.set(a.assertion_id, a)
  }

  interface RawRuntimeItem {
    key: string
    stepId: string
    nodeName: string
    stage: string
    startMs: number
    endMs: number
    tone: string
    isRunning: boolean
    isSkipped: boolean
    shortTitle: string
    subLabel: string
    tooltipTitle: string
    tooltipLines: string[]
  }

  const rawItems: RawRuntimeItem[] = []
  const executedStepIds = new Set<string>()
  const nodeSet = new Set<string>()
  let needGlobalLane = false

  const registerLane = (lane: string) => {
    if (lane === GLOBAL_ORCH_LANE) needGlobalLane = true
    else nodeSet.add(lane)
  }

  // 1. Executed Step Logs
  logs.forEach((s, idx) => {
    executedStepIds.add(s.step_id)
    const matchedAssert = assertionsById.get(s.step_id)
    const lane = resolveRuntimeLane(
      s.node_name,
      s.step_id,
      s.target_path || matchedAssert?.expression
    )
    registerLane(lane)

    const startRel = baseMs > 0 && s.start_epoch_ms > 0 ? Math.max(0, s.start_epoch_ms - baseMs) : 0
    const dur = Math.max(0, s.duration_ms || (s.end_epoch_ms > s.start_epoch_ms ? s.end_epoch_ms - s.start_epoch_ms : 0))
    const endRel = Math.max(startRel, baseMs > 0 && s.end_epoch_ms >= s.start_epoch_ms ? s.end_epoch_ms - baseMs : startRel + dur)

    const isEvent = s.action_type === 'event_triggered'
    const isBranch = s.action_type === 'if_branch'
    const isFault = isFaultStepLog(s)
    const isAssert = Boolean(matchedAssert) || s.action_type === 'assertion'

    let tone = 'cmd'
    if (!s.ok || (matchedAssert && !matchedAssert.passed)) tone = 'fail'
    else if (isEvent || isBranch) tone = 'event'
    else if (isFault) tone = 'fault'
    else if (isAssert) tone = 'assert'
    else if (s.action_type === 'wait' || s.action_type === 'wait_until') tone = 'wait'

    const prefix = isEvent ? '⚡ ' : isBranch ? '⑂ ' : isAssert ? (s.ok ? '✓ ' : '✗ ') : isFault ? '⚠ ' : ''
    let cleanTitle = ''
    if (matchedAssert) {
      cleanTitle = stripRedundantLanePrefix(formatHumanAssertionExpression(matchedAssert.expression), lane)
    } else if (s.target_path) {
      cleanTitle = shortMetricDisplayName(s.target_path)
    } else {
      cleanTitle = sanitizeDisplayText((s.step_name || s.step_id).replace(/^(?:调用|注入故障):\s*/, ''))
    }

    const durLabel = dur >= 1000 ? `${(dur / 1000).toFixed(2)}s` : `${Math.round(dur)}ms`
    const subLabel = isEvent
      ? `异步触发 · +${(startRel / 1000).toFixed(1)}s`
      : isBranch
        ? sanitizeDisplayText(s.message.replace(/^\[|\]$/g, '')) || '分支判定'
        : `${(startRel / 1000).toFixed(1)}s · ${durLabel}`

    const ttLines = [
      `阶段：${s.stage || '-'} · 节点：${lane}`,
      `执行区间：+${(startRel / 1000).toFixed(2)}s ~ +${(endRel / 1000).toFixed(2)}s（耗时 ${durLabel}）`,
      matchedAssert
        ? formatHumanAssertionDetail(matchedAssert)
        : `返回结果：${sanitizeDisplayText(s.message || (s.ok ? '执行成功' : '执行失败'))}`
    ]

    rawItems.push({
      key: `log-${s.step_id}-${s.action_type}-${idx}`,
      stepId: s.step_id,
      nodeName: lane,
      stage: s.stage || '测试执行',
      startMs: startRel,
      endMs: endRel,
      tone,
      isRunning: false,
      isSkipped: false,
      shortTitle: `${prefix}[${s.step_id}] ${cleanTitle}`,
      subLabel,
      tooltipTitle: `${prefix}[${s.step_id}] ${cleanTitle}`,
      tooltipLines: ttLines
    })
  })

  // 2. Assertions not already represented in stepLogs
  asserts.forEach((a, idx) => {
    if (executedStepIds.has(a.assertion_id)) return
    executedStepIds.add(a.assertion_id)
    const lane = resolveRuntimeLane('', a.assertion_id, a.expression)
    registerLane(lane)

    const elapsed = Math.max(0, a.elapsed_ms || 0)
    const endRel = baseMs > 0 && a.timestamp_ms > 0 ? Math.max(0, a.timestamp_ms - baseMs) : elapsed
    const startRel = Math.max(0, endRel - elapsed)
    const exprHumanFull = formatHumanAssertionExpression(a.expression)
    const exprHuman = stripRedundantLanePrefix(exprHumanFull, lane)
    const detailHuman = formatHumanAssertionDetail(a)
    const prefix = a.passed ? '✓ ' : '✗ '
    const durLabel = elapsed >= 1000 ? `${(elapsed / 1000).toFixed(2)}s` : `${Math.round(elapsed)}ms`

    rawItems.push({
      key: `assert-${a.assertion_id}-${idx}`,
      stepId: a.assertion_id,
      nodeName: lane,
      stage: a.stage || '测试执行',
      startMs: startRel,
      endMs: endRel,
      tone: a.passed ? 'assert' : 'fail',
      isRunning: false,
      isSkipped: false,
      shortTitle: `${prefix}[${a.assertion_id}] ${exprHuman}`,
      subLabel: `${(startRel / 1000).toFixed(1)}s · ${durLabel}`,
      tooltipTitle: `${prefix}断言 [${a.assertion_id}]`,
      tooltipLines: [
        `阶段：${a.stage || '-'} · 节点：${lane}`,
        `核查条件：${exprHumanFull}`,
        `${detailHuman}（耗时 ${durLabel}）`
      ]
    })
  })

  // Live elapsed clock
  let maxElapsedMs = Math.max(
    props.durationMs || 0,
    rs?.duration_ms || 0,
    ar?.running && baseMs > 0 ? Math.max(0, nowMs.value - baseMs) : (ar?.duration_ms || 0)
  )
  for (const it of rawItems) {
    if (it.endMs > maxElapsedMs) maxElapsedMs = it.endMs
  }

  // 3. Currently Running Steps from activeRun.step_statuses
  if (ar?.running && ar.step_statuses) {
    for (const [stepId, st] of Object.entries(ar.step_statuses)) {
      if (!st || st.status !== 'running' || executedStepIds.has(stepId)) continue
      const fnode = fgNodeMap.get(stepId)
      const lane = fnode ? resolvePlanNodeLane(fnode) : GLOBAL_ORCH_LANE
      registerLane(lane)

      const startRel =
        baseMs > 0 && st.updated_ms >= baseMs
          ? st.updated_ms - baseMs
          : Math.max(0, maxElapsedMs - 300)
      const endRel = Math.max(startRel + 250, maxElapsedMs)
      if (endRel > maxElapsedMs) maxElapsedMs = endRel

      const title = fnode ? shortPlanNodeAction(fnode) : stepId
      const liveDur = Math.max(0, endRel - startRel)
      rawItems.push({
        key: `running-${stepId}`,
        stepId,
        nodeName: lane,
        stage: fnode?.stage || ar.current_stage || '测试执行',
        startMs: startRel,
        endMs: endRel,
        tone: 'running',
        isRunning: true,
        isSkipped: false,
        shortTitle: `▶ [${stepId}] ${title}`,
        subLabel: `执行中 · ${(liveDur / 1000).toFixed(1)}s`,
        tooltipTitle: `正在执行 [${stepId}]`,
        tooltipLines: [
          `阶段：${fnode?.stage || ar.current_stage || '-'} · 节点：${lane}`,
          `动作：${title}`,
          `已持续：${(liveDur / 1000).toFixed(2)}s`
        ]
      })
    }
  }

  // 4. Fault Active Duration Bands per node swimlane
  interface RuntimeFaultBand {
    nodeName: string
    startMs: number
    endMs: number
    x1: number
    x2: number
    badge: string
    title: string
    lines: string[]
  }
  const rawFaultBands: Array<Omit<RuntimeFaultBand, 'x1' | 'x2'>> = []

  logs.forEach((s, idx) => {
    if (!isFaultStepLog(s)) return
    const lane = resolveRuntimeLane(s.node_name, s.step_id, s.target_path)
    registerLane(lane)
    const startRel = baseMs > 0 && s.start_epoch_ms > 0 ? Math.max(0, s.start_epoch_ms - baseMs) : 0

    // Infer planned auto-recovery duration_ms
    let plannedDur = 3500
    if (s.output_json) {
      try {
        const parsed = JSON.parse(s.output_json)
        if (Number(parsed?.duration_ms) > 0) plannedDur = Number(parsed.duration_ms)
        else if (Number(parsed?.data?.duration_ms) > 0) plannedDur = Number(parsed.data.duration_ms)
      } catch {
        const m = s.output_json.match(/duration_ms["\s:=]+(\d+)/)
        if (m) plannedDur = Number(m[1])
      }
    }
    const fnode = fgNodeMap.get(s.step_id)
    if (plannedDur === 3500 && Number(fnode?.spec?.args?.duration_ms) > 0) {
      plannedDur = Number(fnode!.spec!.args.duration_ms)
    }

    let endRel = startRel + plannedDur
    let clearedManually = false
    for (let j = idx + 1; j < logs.length; j++) {
      const nxt = logs[j]
      const clearRelPath = String(store.clusterConfig?.fault_clear_action?.relative_command_path || '').trim()
      const nxtPath = String(nxt.target_path || '')
      const nxtName = String(nxt.step_name || '')
      const isClear =
        (clearRelPath !== '' && nxtPath.includes(clearRelPath)) ||
        (nxtPath.includes('清除') && nxtPath.includes('故障')) ||
        (nxtName.includes('清除') && nxtName.includes('故障')) ||
        nxtPath.toLowerCase().includes('clear_fault')
      const nxtLane = resolveRuntimeLane(nxt.node_name, nxt.step_id, nxt.target_path)
      if (isClear && nxtLane === lane && baseMs > 0 && nxt.start_epoch_ms >= s.start_epoch_ms) {
        const clearRel = nxt.start_epoch_ms - baseMs
        if (clearRel < endRel) {
          endRel = clearRel
          clearedManually = true
        }
        break
      }
    }

    if (ar?.running) {
      endRel = Math.min(endRel, Math.max(startRel + 250, maxElapsedMs))
    }
    if (endRel > maxElapsedMs) maxElapsedMs = endRel

    const actName = shortMetricDisplayName(s.target_path || '') || sanitizeDisplayText(s.step_name)
    rawFaultBands.push({
      nodeName: lane,
      startMs: startRel,
      endMs: endRel,
      badge: `故障窗口 ${((endRel - startRel) / 1000).toFixed(1)}s`,
      title: `${lane} · 故障生效窗口 [${s.step_id}]`,
      lines: [
        `扰动动作：${actName}`,
        `生效区间：+${(startRel / 1000).toFixed(2)}s ~ +${(endRel / 1000).toFixed(2)}s`,
        clearedManually ? '恢复方式：显式清除指令恢复' : `恢复方式：定时自动恢复 (${plannedDur}ms)`
      ]
    })
  })

  // 5. Skipped / Unexecuted Ghost Boxes when flowGraph matches the run
  if (fg && (fg.nodes || []).length > 0) {
    const fgActionNodes = fg.nodes.filter(n => n.kind !== 'stage_header' && n.kind !== 'join')
    const sharesIds =
      fg.case_name === (ar?.case_name || rs?.case_name) ||
      fgActionNodes.some(n => executedStepIds.has(n.id))

    if (sharesIds) {
      for (const n of fgActionNodes) {
        const lane = resolvePlanNodeLane(n)
        registerLane(lane)
      }

      const decisions = ar?.branch_decisions || {}
      const runEndedIncomplete =
        !ar?.running &&
        Boolean(ar?.verdict || rs?.verdict) &&
        ['CANCELLED', 'ENV_ERROR', 'FAIL'].includes((ar?.verdict || rs?.verdict || '').toUpperCase())

      // Map executed end times for placing ghost boxes right after their predecessor
      const endMsByStepId = new Map<string, number>()
      for (const it of rawItems) {
        endMsByStepId.set(it.stepId, it.endMs)
      }

      fgActionNodes.forEach((n, idx) => {
        if (executedStepIds.has(n.id)) return
        if (ar?.running && ar.step_statuses?.[n.id]?.status === 'running') return

        let skipReason = ''
        if (n.parent_if_id) {
          const dec = decisions[n.parent_if_id]
          if (dec && dec.branch !== n.parent_if_branch) {
            skipReason = `互斥分支未命中 (${n.parent_if_id} 走 ${dec.edge_label})`
          } else if (!ar?.running && executedStepIds.size > 0) {
            // Historical replay where sibling branch executed
            const siblingExecuted = fgActionNodes.some(
              sib =>
                sib.parent_if_id === n.parent_if_id &&
                sib.parent_if_branch !== n.parent_if_branch &&
                executedStepIds.has(sib.id)
            )
            if (siblingExecuted) {
              skipReason = '互斥条件分支已跳过'
            }
          }
        }
        if (!skipReason && runEndedIncomplete && executedStepIds.size > 0) {
          skipReason = '前置终止未执行'
        }
        if (!skipReason) return

        const lane = resolvePlanNodeLane(n)
        let anchorMs = maxElapsedMs * 0.85
        if (n.parent_if_id && endMsByStepId.has(n.parent_if_id)) {
          anchorMs = endMsByStepId.get(n.parent_if_id)! + 80
        } else {
          for (let p = idx - 1; p >= 0; p--) {
            const prevId = fgActionNodes[p].id
            if (endMsByStepId.has(prevId)) {
              anchorMs = endMsByStepId.get(prevId)! + 120
              break
            }
          }
        }
        if (anchorMs + 200 > maxElapsedMs) {
          maxElapsedMs = anchorMs + 200
        }

        const actionDesc = shortPlanNodeAction(n)
        rawItems.push({
          key: `skip-${n.id}`,
          stepId: n.id,
          nodeName: lane,
          stage: n.stage,
          startMs: anchorMs,
          endMs: anchorMs + 100,
          tone: 'skipped',
          isRunning: false,
          isSkipped: true,
          shortTitle: `[${n.id}] ${actionDesc}`,
          subLabel: '未执行/已跳过',
          tooltipTitle: `[${n.id}] 未执行/已跳过`,
          tooltipLines: [
            `阶段：${n.stage} · 节点：${lane}`,
            `跳过原因：${skipReason}`,
            `原定动作：${actionDesc}`
          ]
        })
      })
    }
  }

  const orderedNodes = sortParticipatingNodes(nodeSet, needGlobalLane)
  const totalSpanMs = Math.max(1000, maxElapsedMs * 1.04)
  const plotLeft = NODE_LABEL_W + 14
  const basePlotW = Math.max(360, Math.max(760, containerWidth.value) - plotLeft - 22)
  const plotW = Math.round(basePlotW * swimlaneZoom.value)
  const plotRight = plotLeft + plotW
  const totalSvgWidth = plotRight + 22

  const msToX = (ms: number) =>
    plotLeft + Math.max(0, Math.min(1, ms / totalSpanMs)) * plotW

  // Semantic Zoom + Two-Pass Placement:
  // Pass 1 packs overlapping events onto clean sub-tracks using a compact readable base width;
  // Pass 2 expands each card into unused rightward space on its own sub-track so short steps
  // immediately display readable titles even at 100%, and unfold 100% full text as you zoom in!
  const BASE_READABLE_MIN_W = Math.round(118 + Math.min(140, (swimlaneZoom.value - 1) * 65))
  const MAX_AUTO_EXPAND_W = Math.round(255 + (swimlaneZoom.value - 1) * 320)

  const itemsByNode = new Map<string, RawRuntimeItem[]>()
  for (const nm of orderedNodes) itemsByNode.set(nm, [])
  for (const it of rawItems) {
    if (!itemsByNode.has(it.nodeName)) itemsByNode.set(it.nodeName, [])
    itemsByNode.get(it.nodeName)!.push(it)
  }

  interface PlacedRuntimeBox {
    item: RawRuntimeItem
    x: number
    width: number
    naturalW: number
    idealW: number
    track: number
  }

  const placedPerNode = new Map<string, PlacedRuntimeBox[]>()
  const tracksCountByNode = new Map<string, number>()

  for (const nm of orderedNodes) {
    const list = (itemsByNode.get(nm) || []).sort(
      (a, b) => a.startMs - b.startMs || (a.isSkipped ? 1 : -1)
    )
    const trackEnds: number[] = []
    const placed: PlacedRuntimeBox[] = []

    for (const it of list) {
      const x1 = Math.round(msToX(it.startMs))
      const naturalW = Math.max(4, Math.round(msToX(it.endMs) - x1))
      const idealW = Math.ceil(
        Math.max(
          estimateTextWidthPx(it.shortTitle, 10.8, 6.3),
          estimateTextWidthPx(it.subLabel, 9.4, 5.4)
        ) + 20
      )
      const basePackW = Math.max(naturalW, Math.min(idealW, BASE_READABLE_MIN_W))
      const clampedPackW = Math.min(basePackW, Math.max(76, plotRight - x1))
      const finalX = Math.max(plotLeft, Math.min(x1, plotRight - clampedPackW))

      let chosenTrack = -1
      for (let t = 0; t < trackEnds.length; t++) {
        if (finalX >= trackEnds[t] + 6) {
          chosenTrack = t
          trackEnds[t] = finalX + clampedPackW
          break
        }
      }
      if (chosenTrack < 0) {
        chosenTrack = trackEnds.length
        trackEnds.push(finalX + clampedPackW)
      }
      placed.push({
        item: it,
        x: finalX,
        width: clampedPackW,
        naturalW,
        idealW,
        track: chosenTrack
      })
    }

    // Pass 2: Expand cards rightward into empty lane space on their assigned sub-track
    const byTrack = new Map<number, PlacedRuntimeBox[]>()
    for (const pl of placed) {
      if (!byTrack.has(pl.track)) byTrack.set(pl.track, [])
      byTrack.get(pl.track)!.push(pl)
    }
    for (const trackItems of byTrack.values()) {
      trackItems.sort((a, b) => a.x - b.x)
      for (let i = 0; i < trackItems.length; i++) {
        const cur = trackItems[i]
        const nextX = i + 1 < trackItems.length ? trackItems[i + 1].x - 8 : plotRight
        const freeW = Math.max(cur.width, nextX - cur.x)
        const targetW = Math.min(cur.idealW, MAX_AUTO_EXPAND_W)
        cur.width = Math.max(cur.width, Math.min(freeW, targetW))
      }
    }

    placedPerNode.set(nm, placed)
    tracksCountByNode.set(nm, Math.max(1, trackEnds.length))
  }

  // Determine active vs idle lanes in runtime mode
  const laneIdleMap = new Map<string, boolean>()
  let totalIdleLanes = 0
  for (const nm of orderedNodes) {
    const placed = placedPerNode.get(nm) || []
    const hasExecutedOrRunning = placed.some(pl => !pl.item.isSkipped)
    const hasAnyBlocksOrFaults =
      placed.length > 0 || rawFaultBands.some(fb => fb.nodeName === nm)
    const isIdle = !hasExecutedOrRunning && !hasAnyBlocksOrFaults
    laneIdleMap.set(nm, isIdle)
    if (isIdle) totalIdleLanes++
  }

  let visibleNodes = orderedNodes
  let hiddenIdleCount = 0
  if (hideIdleLanes.value && orderedNodes.length > 0) {
    const activeOnly = orderedNodes.filter(nm => !laneIdleMap.get(nm))
    if (activeOnly.length >= 1) {
      visibleNodes = activeOnly
      hiddenIdleCount = orderedNodes.length - activeOnly.length
    } else {
      // Ensure at least 1 .swimlane-row always renders for E2E & visual continuity
      visibleNodes = orderedNodes.slice(0, 1)
      hiddenIdleCount = Math.max(0, orderedNodes.length - 1)
    }
  }

  // Build Row Geometry
  let curY = HEADER_H
  const rows = visibleNodes.map((nodeName) => {
    const isIdle = Boolean(laneIdleMap.get(nodeName))
    const isCompact = isIdle && compactIdleLanes.value
    const tracks = tracksCountByNode.get(nodeName) || 1
    const topOffset = isCompact ? 0 : 10
    const height = isCompact ? COMPACT_IDLE_ROW_H : Math.max(60, topOffset + tracks * 40 + 8)
    const fBands = rawFaultBands
      .filter(fb => fb.nodeName === nodeName)
      .map(fb => ({
        ...fb,
        x1: Math.round(msToX(fb.startMs)),
        x2: Math.round(Math.max(msToX(fb.startMs) + 10, msToX(fb.endMs)))
      }))
    const row = {
      nodeName,
      y: curY,
      height,
      topOffset,
      isCompact,
      samplingBars: [] as SamplingBarRender[],
      faultBands: fBands
    }
    curY += height
    return row
  })
  const totalSvgHeight = curY
  const rowMap = new Map(rows.map(r => [r.nodeName, r]))

  // Build Rendered Blocks
  const blocks: RuntimeBlockRender[] = []
  for (const nm of visibleNodes) {
    const row = rowMap.get(nm)
    if (!row) continue
    for (const pl of placedPerNode.get(nm) || []) {
      const pal = getTonePalette(pl.item.tone)
      const y = row.y + row.topOffset + pl.track * 40
      const availPx = Math.max(44, pl.width - 16)
      blocks.push({
        key: pl.item.key,
        stepId: pl.item.stepId,
        nodeName: nm,
        stage: pl.item.stage,
        startMs: pl.item.startMs,
        endMs: pl.item.endMs,
        x: pl.x,
        y,
        width: pl.width,
        naturalW: pl.naturalW,
        height: 34,
        tone: pl.item.tone,
        isRunning: pl.item.isRunning,
        isSkipped: pl.item.isSkipped,
        ...pal,
        label: truncateByPx(pl.item.shortTitle, availPx, 10.8, 6.25),
        subLabel: truncateByPx(pl.item.subLabel, availPx, 9.4, 5.45),
        tooltipTitle: pl.item.tooltipTitle,
        tooltipLines: pl.item.tooltipLines
      })
    }
  }

  // Runtime Time Ticks (dynamically subdivide as horizontal zoom increases)
  const tickCount = Math.min(30, Math.max(6, Math.round(6 * Math.pow(swimlaneZoom.value, 0.85))))
  const stepMs = totalSpanMs / tickCount
  const decimals = stepMs < 450 ? 2 : 1
  const timeTicks = Array.from({ length: tickCount + 1 }, (_, i) => {
    const ratio = i / tickCount
    const ms = ratio * totalSpanMs
    return {
      x: Math.round(plotLeft + ratio * plotW),
      label: `${(ms / 1000).toFixed(decimals)}s`,
      anchor: i === 0 ? 'start' : i === tickCount ? 'end' : 'middle'
    }
  })

  // Runtime Stage Span Pills in Header
  const stagePalette: Record<string, { fill: string; stroke: string; text: string }> = {
    环境准备: { fill: '#F1F5F9', stroke: '#CBD5E1', text: '#334155' },
    测试执行: { fill: '#EFF6FF', stroke: '#93C5FD', text: '#1D4ED8' },
    环境清理: { fill: '#F0FDF4', stroke: '#86EFAC', text: '#15803D' }
  }
  const runtimeStages: string[] = (() => {
    if (Array.isArray(ar?.phase_order) && ar!.phase_order!.length > 0) {
      return ar!.phase_order!
    }
    if (Array.isArray(props.flowGraph?.phase_order) && props.flowGraph!.phase_order!.length > 0) {
      return props.flowGraph!.phase_order!
    }
    const seen: string[] = []
    for (const it of rawItems) {
      if (!it.isSkipped && it.stage && !seen.includes(it.stage)) seen.push(it.stage)
    }
    if (seen.some(s => !DEFAULT_STAGES.includes(s))) {
      return [
        '环境准备',
        ...seen.filter(s => s !== '环境准备' && s !== '环境清理'),
        '环境清理'
      ]
    }
    return DEFAULT_STAGES
  })()

  const stageSpans: Array<{
    stage: string
    x1: number
    x2: number
    fill: string
    stroke: string
    text: string
  }> = []
  for (const stg of runtimeStages) {
    const stgItems = rawItems.filter(it => !it.isSkipped && it.stage === stg)
    if (stgItems.length === 0) continue
    const minS = Math.min(...stgItems.map(it => it.startMs))
    const maxE = Math.max(...stgItems.map(it => it.endMs))
    const pal = stagePalette[stg] || stagePalette['测试执行']
    stageSpans.push({
      stage: stg,
      x1: Math.round(msToX(minS)),
      x2: Math.round(Math.max(msToX(minS) + 36, msToX(maxE))),
      ...pal
    })
  }

  const livePlayheadX =
    ar?.running && baseMs > 0
      ? Math.round(msToX(Math.max(0, nowMs.value - baseMs)))
      : 0

  return {
    rows,
    blocks,
    timeTicks,
    stageSpans,
    livePlayheadX,
    totalSec: maxElapsedMs / 1000,
    totalIdleLanes,
    hiddenIdleCount,
    svgWidth: totalSvgWidth,
    svgHeight: totalSvgHeight
  }
})

// ==================== UNIFIED TEMPLATE BINDINGS ====================
const swimlaneRows = computed(() =>
  props.mode === 'plan'
    ? (planComputed.value?.rows || [])
    : (runtimeComputed.value?.rows || [])
)

const svgWidth = computed(() =>
  props.mode === 'plan'
    ? (planComputed.value?.svgWidth || containerWidth.value)
    : (runtimeComputed.value?.svgWidth || containerWidth.value)
)

const svgHeight = computed(() =>
  props.mode === 'plan'
    ? (planComputed.value?.svgHeight || 180)
    : (runtimeComputed.value?.svgHeight || 180)
)

const renderedSvgWidth = computed(() => Math.max(100, Math.round(svgWidth.value)))
const renderedSvgHeight = computed(() => Math.max(80, Math.round(svgHeight.value)))

const planStageBands = computed(() => planComputed.value?.stageBands || [])
const planStepBlocks = computed(() => planComputed.value?.blocks || [])
const planParallelFrames = computed(() => planComputed.value?.parallelFrames || [])
const planTimeWindowLinks = computed(() => planComputed.value?.timeWindowLinks || [])
const planWatcherLinks = computed(() => planComputed.value?.watcherLinks || [])

const runtimeStepBlocks = computed(() => runtimeComputed.value?.blocks || [])
const runtimeTimeTicks = computed(() => runtimeComputed.value?.timeTicks || [])
const runtimeStageSpans = computed(() => runtimeComputed.value?.stageSpans || [])
const livePlayheadX = computed(() => runtimeComputed.value?.livePlayheadX || 0)
const runtimeTotalSec = computed(() => runtimeComputed.value?.totalSec || 0)
const hiddenIdleLaneCount = computed(() => runtimeComputed.value?.hiddenIdleCount || 0)

const effectivePlanRevisions = computed<PlanRevisionEventRecord[]>(() => {
  if (Array.isArray(props.planRevisions) && props.planRevisions.length > 0) {
    return props.planRevisions
  }
  const targetRunId = props.activeRun?.run_id || props.runSummary?.run_id || ''
  if (!targetRunId) return []
  return store.livePlanRevisions.filter(r => !r.run_id || r.run_id === targetRunId)
})

const swimlanePlanRevSummary = computed(() => {
  if (props.mode !== 'runtime') return null
  const revs = effectivePlanRevisions.value
  const latest = revs.length > 0 ? revs[revs.length - 1] : null
  const revNum = Number(
    latest?.plan_revision ||
      props.activeRun?.plan_revision ||
      props.runSummary?.plan_revision ||
      0
  )
  const snapNum = Number(
    latest?.snapshot_seq ||
      props.activeRun?.snapshot_seq ||
      props.activeRun?.final_snapshot_seq ||
      props.runSummary?.final_snapshot_seq ||
      1
  )
  if (revs.length === 0 && revNum <= 1 && snapNum <= 1) return null

  const takeoverNodes = Array.from(
    new Set(revs.map(r => r.takeover_node).filter((x): x is string => Boolean(x)))
  )
  const cancelledCount = revs.reduce((acc, r) => acc + (r.cancelled_shards?.length || 0), 0)
  const prunedCount = revs.reduce((acc, r) => acc + (r.pruned_items?.length || 0), 0)
  const isRevised = revs.length > 0 || snapNum > 1
  const tooltipParts = [
    `计划修订版本: Rev #${revNum > 0 ? revNum : 1}`,
    `映射快照序号: Snapshot #${snapNum > 0 ? snapNum : 1}`
  ]
  if (takeoverNodes.length > 0) {
    tooltipParts.push(`动态角色重绑定目标: ${takeoverNodes.map(n => sanitizeDisplayText(n)).join('、')}`)
  }
  if (cancelledCount > 0) {
    tooltipParts.push(`已在线撤回未触发分片: ${cancelledCount} 项`)
  }
  if (prunedCount > 0) {
    tooltipParts.push(`因时间窗口不足成对裁撤可选扰动子项: ${prunedCount} 项`)
  }

  return {
    planRevision: revNum > 0 ? revNum : 1,
    snapshotSeq: snapNum > 0 ? snapNum : 1,
    takeoverLabel:
      takeoverNodes.length > 0
        ? takeoverNodes.map(n => sanitizeDisplayText(n)).join('、')
        : '',
    cancelledCount,
    prunedCount,
    isRevised,
    tooltip: tooltipParts.join(' ｜ ')
  }
})
</script>

<style scoped>
.swimlane-timeline-wrap {
  position: relative;
  display: flex;
  flex-direction: column;
  width: 100%;
  height: 100%;
  min-height: 170px;
  background: #FFFFFF;
  border: 1px solid var(--border);
  border-radius: var(--radius);
  overflow: hidden;
}

.swimlane-legend-bar {
  display: flex;
  align-items: center;
  justify-content: space-between;
  flex-wrap: wrap;
  gap: 8px;
  padding: 6px 12px;
  background: #F8FAFC;
  border-bottom: 1px solid var(--border);
  font-size: 11.5px;
  color: var(--text-secondary);
  flex-shrink: 0;
}

.legend-left {
  display: flex;
  align-items: center;
  flex-wrap: wrap;
  gap: 10px;
}

.sl-plan-rev-badge {
  display: inline-flex;
  align-items: center;
  padding: 1px 8px;
  border-radius: 10px;
  font-family: var(--font-mono);
  font-size: 10.5px;
  font-weight: 700;
  background: #F1F5F9;
  color: #334155;
  border: 1px solid #CBD5E1;
}

.sl-plan-rev-badge.is-revised {
  background: #FEF3C7;
  color: #B45309;
  border-color: #F59E0B;
}

.mode-pill {
  display: inline-flex;
  align-items: center;
  padding: 1px 8px;
  border-radius: 10px;
  font-size: 11px;
  font-weight: 700;
}
.mode-pill.is-plan {
  background: #EFF6FF;
  color: #1D4ED8;
  border: 1px solid #BFDBFE;
}
.mode-pill.is-runtime {
  background: #F0FDF4;
  color: #15803D;
  border: 1px solid #BBF7D0;
}

.meta-stat strong {
  color: var(--text-bright);
  font-weight: 700;
}

.legend-right {
  display: flex;
  align-items: center;
  flex-wrap: wrap;
  gap: 10px;
}

.legend-items {
  display: flex;
  align-items: center;
  flex-wrap: wrap;
  gap: 10px;
  font-size: 11px;
  color: var(--text-secondary);
}

.swimlane-actions {
  display: inline-flex;
  align-items: center;
  flex-wrap: wrap;
  gap: 5px;
  padding-left: 8px;
  border-left: 1px solid var(--border);
}

.sl-zoom-group {
  display: inline-flex;
  align-items: center;
  border: 1px solid var(--border-light);
  border-radius: 5px;
  background: #FFFFFF;
  overflow: hidden;
}

.sl-zoom-btn {
  padding: 2px 7px;
  border: none;
  border-right: 1px solid var(--border);
  background: #FFFFFF;
  color: var(--text-primary);
  font-size: 11px;
  font-weight: 600;
  line-height: 1.35;
  cursor: pointer;
  transition: background 0.14s ease, color 0.14s ease;
  user-select: none;
}

.sl-zoom-btn:last-child {
  border-right: none;
}

.sl-zoom-btn.sl-zoom-pct {
  min-width: 44px;
  text-align: center;
  font-family: var(--font-mono);
  font-size: 10.5px;
}

.sl-zoom-btn:hover:not(:disabled) {
  background: #EFF6FF;
  color: var(--accent);
}

.sl-zoom-btn:disabled {
  opacity: 0.45;
  cursor: not-allowed;
}

.sl-pill-toggle {
  padding: 2px 8px;
  border-radius: 11px;
  border: 1px solid var(--border-light);
  background: #FFFFFF;
  color: var(--text-secondary);
  font-size: 11px;
  font-weight: 600;
  cursor: pointer;
  transition: all 0.14s ease;
}
.sl-pill-toggle:hover:not(:disabled) {
  border-color: var(--accent);
  color: var(--accent);
}
.sl-pill-toggle.active {
  background: #EFF6FF;
  border-color: #93C5FD;
  color: #1D4ED8;
}
.sl-pill-toggle:disabled {
  opacity: 0.5;
  cursor: not-allowed;
}

.sl-export-btn {
  padding: 2px 8px;
  border-radius: 4px;
  border: 1px solid var(--border-light);
  background: #FFFFFF;
  color: var(--text-primary);
  font-size: 11px;
  font-weight: 600;
  cursor: pointer;
  transition: all 0.14s ease;
}
.sl-export-btn:hover:not(:disabled) {
  background: #EFF6FF;
  border-color: var(--accent);
  color: var(--accent);
}
.sl-export-btn:disabled {
  opacity: 0.45;
  cursor: not-allowed;
}

.lg-item {
  display: inline-flex;
  align-items: center;
  gap: 5px;
}

.lg-swatch {
  display: inline-block;
  width: 11px;
  height: 11px;
  border-radius: 3px;
}
.lg-swatch.cmd {
  background: #FFFFFF;
  border: 1.5px solid #3B82F6;
}
.lg-swatch.assert {
  background: #F0FDF4;
  border: 1.5px solid #16A34A;
}
.lg-swatch.fault {
  background: #FFF7ED;
  border: 1.5px solid #EA580C;
}
.lg-swatch.sample {
  background: #EFF6FF;
  border: 1.2px dashed #60A5FA;
}
.lg-swatch.fault-band {
  background: rgba(234, 88, 12, 0.18);
  border: 1.2px dashed #EA580C;
}
.lg-swatch.event {
  background: #F5F3FF;
  border: 1.5px solid #7C3AED;
}

.swimlane-scroll-box {
  flex: 1;
  min-height: 0;
  overflow: auto;
  background: #FFFFFF;
  cursor: grab;
  user-select: none;
}

.swimlane-scroll-box.is-panning,
.swimlane-scroll-box.is-panning .swimlane-step-block {
  cursor: grabbing !important;
}

.swimlane-svg {
  display: block;
  user-select: none;
}

.swimlane-step-block {
  cursor: pointer;
  transition: opacity 0.14s ease;
}
.swimlane-step-block:hover rect:first-child {
  filter: brightness(0.97);
}
.swimlane-step-block.is-skipped {
  opacity: 0.85;
}

.swimlane-empty {
  flex: 1;
  display: flex;
  align-items: center;
  justify-content: center;
  padding: 28px;
  color: var(--text-dim);
  font-size: 12.5px;
  background: #FAFBFC;
}

.swimlane-tooltip {
  position: absolute;
  z-index: var(--z-floating, 60);
  max-width: 320px;
  padding: 8px 11px;
  background: #FFFFFF;
  border: 1px solid #CBD5E1;
  border-left: 3.5px solid #1D6FE2;
  border-radius: 6px;
  box-shadow: var(--shadow-md);
  pointer-events: none;
  font-size: 11.5px;
  line-height: 1.45;
  color: var(--text-primary);
}
.swimlane-tooltip.tt-fault {
  border-left-color: #EA580C;
}
.swimlane-tooltip.tt-assert,
.swimlane-tooltip.tt-pass {
  border-left-color: #16A34A;
}
.swimlane-tooltip.tt-fail {
  border-left-color: #DC2626;
}
.swimlane-tooltip.tt-event,
.swimlane-tooltip.tt-condition {
  border-left-color: #7C3AED;
}
.swimlane-tooltip.tt-skipped {
  border-left-color: #94A3B8;
}

.tt-title {
  font-weight: 700;
  color: var(--text-bright);
  margin-bottom: 3px;
  word-break: break-word;
}

.tt-line {
  color: var(--text-secondary);
  font-size: 11px;
  word-break: break-word;
}
</style>

<style scoped>
.mode-pill {
  background: transparent !important;
  border: none !important;
  color: #0F172A !important;
  padding: 0 !important;
  font-size: 12.5px !important;
  font-weight: 600 !important;
}
.swimlane-legend-bar {
  background: #FFFFFF !important;
  border-bottom: 1px solid #E2E8F0 !important;
}

/* === V3 Visual Polish === */
.swimlane-legend-bar {
  padding: 8px 14px;
  border-bottom: 1px solid var(--border, #E2E8F0);
  background: #F8FAFC;
}
.swimlane-scroll-box {
  background: #FFFFFF;
}
</style>
