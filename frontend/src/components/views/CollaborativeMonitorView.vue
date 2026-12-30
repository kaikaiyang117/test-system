<template>
  <div class="collab-monitor-view">
    <!-- ==================== TOP LIVE EXECUTION CONTROL BAR ==================== -->
    <header class="monitor-control-bar" v-if="hasAnyRunContext">
      <div class="ctrl-left">
        <div class="case-identity">
          <span
            class="run-state-dot"
            :class="{
              running: isActivelyRunning,
              paused: isPaused,
              finished: !isActivelyRunning
            }"
          ></span>
          <strong class="case-title" :title="sanitizedCaseName">
            {{ sanitizedCaseName }}
          </strong>
          <span class="batch-pill text-mono" v-if="currentRunId">
            {{ currentRunId }}
          </span>
          <span v-if="isHistoryFallback" class="preview-tag">
            历史批次快照
          </span>
        </div>

        <!-- Live Elapsed Timer -->
        <div class="elapsed-timer text-mono" :class="{ active: isActivelyRunning }">
          <span class="timer-lbl">耗时</span>
          <strong>{{ formattedElapsedSec }}s</strong>
        </div>

        <!-- Visual Execution Step Progress Indicator -->
        <div class="exec-progress-box" :class="{ active: isActivelyRunning }">
          <span class="ep-text">
            进度 <strong class="text-mono">{{ progressCompletedSteps }}/{{ progressTotalSteps }}</strong> 步
          </span>
          <div class="ep-track" :title="`步骤完成率 ${progressPercent}%`">
            <div
              class="ep-fill"
              :class="{
                'is-running': isActivelyRunning,
                'is-fail': !isActivelyRunning && verdictDisplay.codeTone === 'fail'
              }"
              :style="{ width: progressPercent + '%' }"
            ></div>
          </div>
        </div>

        <!-- 3-Stage Pipeline Capsules -->
        <div class="stage-capsules">
          <template v-for="(stg, sIdx) in STAGES" :key="stg">
            <span v-if="sIdx > 0" class="stage-arrow">→</span>
            <div class="stage-cap" :class="'st-' + resolveStageStatus(stg)">
              <span class="cap-dot"></span>
              <span>{{ stg }}</span>
            </div>
          </template>
        </div>

        <!-- Active Step or Breakpoint Pause Badge -->
        <div class="active-step-banner">
          <template v-if="isPaused">
            <span class="badge-paused">断点已暂停</span>
            <span class="step-desc" :title="pausedStepLabel">
              等待放行：{{ pausedStepLabel }}
            </span>
          </template>
          <template v-else-if="isActivelyRunning">
            <span class="badge-running">协同执行中</span>
            <span class="step-desc" v-if="currentActiveStepText">
              {{ currentActiveStepText }}
            </span>
          </template>
        </div>
      </div>

      <div class="ctrl-right">
        <!-- Live Debug & Cancel Controls while Running -->
        <template v-if="isActivelyRunning">
          <button
            v-if="!isPaused"
            class="ctrl-btn"
            @click="store.controlDebug('pause')"
            title="在下一个测试步骤执行前暂停"
          >
            暂停下一步
          </button>
          <button
            v-if="isPaused"
            class="ctrl-btn warn-primary"
            @click="store.controlDebug('step_next')"
            title="单步放行当前步骤并在下一步继续暂停"
          >
            单步放行
          </button>
          <button
            v-if="isPaused || debugState?.step_mode"
            class="ctrl-btn primary"
            @click="store.controlDebug('resume')"
            title="退出单步模式并连续执行剩余步骤"
          >
            继续连续执行
          </button>
          <button
            class="ctrl-btn danger"
            @click="handleSafeCancelRun"
            title="取消当前测试并立即触发故障清除与环境清理阶段"
          >
            取消并清理
          </button>
        </template>

        <!-- Finished Run Verdict Badge + Jump to Step 4 Formal Report -->
        <template v-else>
          <div class="verdict-pill-group">
            <span class="v-cat" :class="'cat-' + verdictDisplay.categoryTone">
              {{ verdictDisplay.categoryLabel }}
            </span>
            <span class="v-code" :class="'tone-' + verdictDisplay.codeTone">
              {{ verdictDisplay.codeLabel }}
            </span>
          </div>

          <button
            v-if="isHistoryFallback"
            class="ctrl-btn"
            @click="goToEditor"
          >
            前往业务编排
          </button>

          <button
            class="ctrl-btn primary-cta"
            @click="goToFullEvaluationReport"
          >
            查看完整评定报告 →
          </button>
        </template>
      </div>
    </header>

    <!-- ==================== DYNAMIC PLAN REVISION & SNAPSHOT HIGHLIGHT STRIP ==================== -->
    <section
      v-if="hasAnyRunContext && showPlanRevisionStrip"
      class="dynamic-plan-revision-strip"
      :class="{ 'is-revised': planRevisionBanner.isRevised }"
    >
      <div class="dpr-left">
        <span class="dpr-badge" :class="{ revised: planRevisionBanner.isRevised }">
          {{ planRevisionBanner.isRevised ? '↻ 动态计划在线修订' : '执行计划快照基线' }}
        </span>
        <span class="dpr-ver-pill text-mono">Rev #{{ planRevisionBanner.planRevision }}</span>
        <span class="dpr-snap-pill text-mono">Snapshot #{{ planRevisionBanner.snapshotSeq }}</span>
      </div>

      <div class="dpr-tags">
        <span
          class="dpr-chip"
          :class="planRevisionBanner.rebindText ? 'chip-rebind' : 'chip-muted'"
        >
          角色重绑定：<strong>{{ planRevisionBanner.rebindText || '初始静态映射' }}</strong>
        </span>

        <span
          class="dpr-chip"
          :class="planRevisionBanner.cancelledShards.length > 0 ? 'chip-cancel' : 'chip-muted'"
          :title="planRevisionBanner.cancelledShards.join('、')"
        >
          在线撤回分片：<strong>{{ planRevisionBanner.cancelledShardsText }}</strong>
        </span>

        <span
          class="dpr-chip"
          :class="planRevisionBanner.prunedItems.length > 0 ? 'chip-pruned' : 'chip-muted'"
          :title="planRevisionBanner.prunedItems.join('、')"
        >
          成对裁撤可选扰动：<strong>{{ planRevisionBanner.prunedItemsText }}</strong>
        </span>

        <span
          class="dpr-chip"
          :class="planRevisionBanner.isPostponed ? 'chip-window' : 'chip-muted'"
          :title="planRevisionBanner.windowPostponeDetail"
        >
          时间窗状态：<strong>{{ planRevisionBanner.windowPostponeText }}</strong>
        </span>
      </div>
    </section>

    <!-- Empty Banner when No Run Has Started Yet and No History Selected -->
    <section v-else-if="!hasAnyRunContext" class="empty-monitor-banner">
      <div class="empty-card">
        <div class="empty-icon"><UiIcon name="clock" :size="30" :stroke-width="1.8" /></div>
        <h3>当前尚未启动协同测试任务</h3>
        <p>
          请在「2. 业务编排与预检」中选择或编写测试用例并启动连续执行或单步调试，此处将实时呈现跨节点执行泳道、核心观测指标滚动曲线与断言核查事件流。
        </p>
        <button class="ctrl-btn primary-cta" @click="goToEditor">
          前往业务编排启动测试 →
        </button>
      </div>
    </section>

    <!-- ==================== MAIN SPLIT WORKBENCH ==================== -->
    <div v-if="hasAnyRunContext" ref="monitorBenchRef" class="monitor-workbench">
      <!-- UPPER PANE (Resizable Height): Cross-Node Runtime Swimlane Timeline -->
      <section
        class="upper-swimlane-card"
        :style="{ flex: `0 0 calc(${effectiveUpperHeightPct}% - 4px)` }"
      >
        <div class="card-hdr">
          <div class="hdr-title-group">
            <strong>跨节点协同执行时序泳道</strong>
            <span class="hdr-sub">
              步骤进度 {{ stepProgressText }} · 断言核查 {{ assertionProgressText }}
            </span>
          </div>
          <div class="hdr-right-meta" v-if="selectedStepId">
            <span class="selected-step-chip">
              已定位步骤: <strong>{{ selectedStepId }}</strong>
              <template v-if="selectedStepCurveMarker">
                <span class="chip-time text-mono">@ +{{ selectedStepCurveMarker.relSecText }}s</span>
              </template>
              <button class="chip-clear" @click="clearSelectedStep" title="清除步骤定位高亮">×</button>
            </span>
          </div>
        </div>

        <div class="swimlane-body">
          <MultiNodeSwimlaneTimeline
            mode="runtime"
            :flow-graph="matchedFlowGraph"
            :step-logs="activeStepLogs"
            :assertions="activeAssertions"
            :active-run="effectiveActiveRun"
            :run-summary="displayRunSummary"
            :duration-ms="elapsedDurationMs"
            :plan-revisions="activePlanRevisions"
            :selected-step-id="selectedStepId"
            @select-step-detail="onSelectSwimlaneStepDetail"
          />
        </div>
      </section>

      <PaneSplitter
        direction="horizontal"
        title="上下拖拽调节跨节点执行泳道与下方曲线/事件流的高度比例（双击恢复默认）"
        @drag-start="onUpperSplitStart"
        @drag-move="onUpperSplitMove"
        @reset="resetUpperHeightPct"
      />

      <!-- LOWER PANE (Resizable Left / Right Split) -->
      <div ref="lowerPaneRef" class="lower-split-pane">
        <!-- BOTTOM-LEFT (Resizable): Real-Time Rolling Core Metric Curves -->
        <section
          class="curve-monitor-card"
          :style="{ flex: `0 0 calc(${effectiveLowerLeftPct}% - 4px)` }"
        >
          <div class="card-hdr curve-hdr">
            <div class="hdr-title-group">
              <strong>核心观测指标实时滚动曲线</strong>

              <!-- Compact .live-run-card Summary Bar (E2E Hook Compatible) -->
              <div
                class="live-run-card"
                :class="{
                  active: true,
                  running: Boolean(store.activeRun.running)
                }"
              >
                <span class="live-dot" :class="{ pulse: Boolean(store.activeRun.running) }"></span>
                <span class="lrc-state">
                  {{ store.activeRun.running ? '采样流在线' : '采样已归档' }}
                </span>
                <span class="lrc-sep">·</span>
                <span class="lrc-count tabular-nums">实时点 {{ activeSamples.length }}</span>
              </div>
            </div>

            <div class="curve-toolbar">
              <label class="annot-toggle" title="在曲线背景标注故障生效区间与关键事件时刻">
                <input type="checkbox" v-model="showEventAnnotations" />
                <span>扰动标注</span>
              </label>

              <!-- Rolling Window Controls -->
              <div class="seg-group">
                <button
                  class="seg-btn"
                  :class="{ active: rollingWindowSec === 30 }"
                  @click="rollingWindowSec = 30"
                >
                  滚动 30s
                </button>
                <button
                  class="seg-btn"
                  :class="{ active: rollingWindowSec === 60 }"
                  @click="rollingWindowSec = 60"
                >
                  滚动 60s
                </button>
                <button
                  class="seg-btn"
                  :class="{ active: rollingWindowSec === 0 }"
                  @click="rollingWindowSec = 0"
                >
                  全量时间轴
                </button>
              </div>

              <!-- Y-Axis Scale Mode Switcher -->
              <div class="seg-group">
                <button
                  class="seg-btn"
                  :class="{ active: scaleMode === 'raw' }"
                  @click="scaleMode = 'raw'"
                >
                  原始数值
                </button>
                <button
                  class="seg-btn"
                  :class="{ active: scaleMode === 'normalized' }"
                  @click="scaleMode = 'normalized'"
                >
                  0~1 归一化对比
                </button>
                <button
                  class="seg-btn"
                  :class="{ active: scaleMode === 'dual' }"
                  @click="scaleMode = 'dual'"
                >
                  左右双纵轴
                </button>
              </div>
            </div>
          </div>

          <!-- Smart Default Series Checkboxes & Axis Flip Pills -->
          <div class="series-selector-bar" v-if="activeMetricSeries.length > 0">
            <button
              class="smart-reset-btn"
              @click="applySmartDefaultSelection"
              title="恢复智能精选的 2~3 条核心代表性指标"
            >
              核心精选
            </button>

            <div class="series-pills-scroll">
              <label
                v-for="(s, idx) in activeMetricSeries"
                :key="seriesKeyOf(s)"
                class="series-pill"
                :class="{
                  checked: Boolean(enabledSeries[seriesKeyOf(s)]),
                  derived: s.node_name === '中心评估指标'
                }"
                :style="{
                  borderColor: enabledSeries[seriesKeyOf(s)] ? seriesColor(idx) : 'var(--border)'
                }"
              >
                <input
                  type="checkbox"
                  :checked="Boolean(enabledSeries[seriesKeyOf(s)])"
                  @change="onToggleSeriesCheckbox(seriesKeyOf(s), $event)"
                />
                <span
                  class="sp-dot"
                  :style="{ background: seriesColor(idx) }"
                ></span>
                <span class="sp-label">
                  [{{ sanitizeDisplayText(s.node_name) }}]
                  {{ shortMetricDisplayName(s.metric_path) }}
                  <em>({{ s.sample_count }})</em>
                </span>
                <span
                  v-if="scaleMode === 'dual' && enabledSeries[seriesKeyOf(s)]"
                  class="axis-pill"
                  :class="resolvedSeriesAxisMap[seriesKeyOf(s)] === 'right' ? 'ax-right' : 'ax-left'"
                  title="点击切换该曲线绑定的左/右纵轴"
                  @click.prevent.stop="flipSeriesAxis(seriesKeyOf(s))"
                >
                  {{ resolvedSeriesAxisMap[seriesKeyOf(s)] === 'right' ? '右轴' : '左轴' }}
                </span>
              </label>
            </div>
          </div>

          <!-- Light-Theme Pure SVG Real-Time Curve -->
          <div ref="curveWrapRef" class="curve-canvas-wrap" v-if="plottedLines.length > 0">
            <!-- Early-Run Non-Blocking Sample Guidance Pill -->
            <div v-if="showEarlySampleGuidance" class="early-sample-pill">
              <span class="esp-dot"></span>
              <span>已采集 {{ activeSamples.length }} 点 · 实时曲线持续推进中...</span>
            </div>

            <svg
              ref="curveSvgRef"
              :viewBox="`0 0 ${SVG_W} ${SVG_H}`"
              class="curve-svg"
              @mousemove="onCurveSvgMouseMove"
              @mouseleave="onCurveSvgMouseLeave"
            >
              <!-- Plot Background -->
              <rect
                :x="PLOT_LEFT"
                :y="PLOT_TOP"
                :width="PLOT_W"
                :height="PLOT_H"
                fill="#FFFFFF"
              />

              <!-- Horizontal Grid Lines -->
              <line
                v-for="(tk, gi) in yGridTicks"
                :key="'gy-' + gi"
                :x1="PLOT_LEFT"
                :y1="tk.y"
                :x2="PLOT_RIGHT"
                :y2="tk.y"
                stroke="#E2E8F0"
                stroke-width="1"
                stroke-dasharray="3,3"
              />

              <!-- Fault Active Shaded Bands -->
              <template v-if="showEventAnnotations">
                <g v-for="(fb, fi) in renderedFaultBands" :key="'cfb-' + fi">
                  <rect
                    :x="fb.x1"
                    :y="PLOT_TOP"
                    :width="Math.max(4, fb.x2 - fb.x1)"
                    :height="PLOT_H"
                    fill="rgba(234, 88, 12, 0.10)"
                    stroke="rgba(234, 88, 12, 0.40)"
                    stroke-width="1"
                    stroke-dasharray="3,2"
                  >
                    <title>{{ fb.tooltip }}</title>
                  </rect>
                  <text
                    v-if="fb.x2 - fb.x1 >= 56"
                    :x="(fb.x1 + fb.x2) / 2"
                    :y="PLOT_BOTTOM - 6"
                    text-anchor="middle"
                    font-size="9.5"
                    font-weight="600"
                    fill="#C2410C"
                  >
                    {{ fb.label }}
                  </text>
                </g>
              </template>

              <!-- Axes Spines -->
              <line
                :x1="PLOT_LEFT"
                :y1="PLOT_TOP"
                :x2="PLOT_LEFT"
                :y2="PLOT_BOTTOM"
                stroke="#94A3B8"
                stroke-width="1.2"
              />
              <line
                :x1="PLOT_LEFT"
                :y1="PLOT_BOTTOM"
                :x2="PLOT_RIGHT"
                :y2="PLOT_BOTTOM"
                stroke="#94A3B8"
                stroke-width="1.2"
              />
              <line
                v-if="scaleMode === 'dual'"
                :x1="PLOT_RIGHT"
                :y1="PLOT_TOP"
                :x2="PLOT_RIGHT"
                :y2="PLOT_BOTTOM"
                stroke="#D97706"
                stroke-width="1.2"
              />

              <!-- Left Y-Axis Physical Unit Header & Ticks -->
              <text
                :x="PLOT_LEFT - 6"
                :y="PLOT_TOP - 9"
                text-anchor="end"
                font-size="10.5"
                font-weight="700"
                fill="#334155"
              >
                {{ leftAxisHeader }}
              </text>
              <text
                v-for="(tk, li) in yGridTicks"
                :key="'ly-' + li"
                :x="PLOT_LEFT - 7"
                :y="tk.y + 3.5"
                text-anchor="end"
                font-size="10"
                fill="#475569"
              >
                {{ tk.leftLabel }}
              </text>

              <!-- Right Y-Axis Physical Unit Header & Ticks (Dual Mode) -->
              <template v-if="scaleMode === 'dual'">
                <text
                  :x="PLOT_RIGHT + 6"
                  :y="PLOT_TOP - 9"
                  text-anchor="start"
                  font-size="10.5"
                  font-weight="700"
                  fill="#B45309"
                >
                  {{ rightAxisHeader }}
                </text>
                <text
                  v-for="(tk, ri) in yGridTicks"
                  :key="'ry-' + ri"
                  :x="PLOT_RIGHT + 7"
                  :y="tk.y + 3.5"
                  text-anchor="start"
                  font-size="10"
                  fill="#B45309"
                >
                  {{ tk.rightLabel }}
                </text>
              </template>

              <!-- X-Axis Elapsed Seconds Ticks -->
              <text
                v-for="(xt, xi) in xTicks"
                :key="'xt-' + xi"
                :x="xt.x"
                :y="PLOT_BOTTOM + 16"
                :text-anchor="xt.anchor"
                font-size="10"
                fill="#475569"
              >
                {{ xt.label }}
              </text>

              <!-- Key Event Vertical Dashed Lines -->
              <template v-if="showEventAnnotations">
                <g v-for="(ev, ei) in renderedEventMarkers" :key="'cev-' + ei">
                  <title>{{ ev.tooltip }}</title>
                  <line
                    :x1="ev.cx"
                    :y1="PLOT_TOP"
                    :x2="ev.cx"
                    :y2="PLOT_BOTTOM"
                    :stroke="ev.color"
                    stroke-width="1.15"
                    stroke-dasharray="4,3"
                    opacity="0.85"
                  />
                  <circle :cx="ev.cx" :cy="PLOT_TOP" r="2.5" :fill="ev.color" />
                  <text
                    :x="ev.cx"
                    :y="ev.labelY"
                    :text-anchor="ev.anchor"
                    font-size="9.2"
                    font-weight="600"
                    :fill="ev.color"
                  >
                    {{ ev.label }}
                  </text>
                </g>
              </template>

              <!-- Metric Polylines & Data Dots -->
              <g v-for="ln in plottedLines" :key="ln.key">
                <polyline
                  :points="ln.pointsAttr"
                  fill="none"
                  :stroke="ln.color"
                  stroke-width="2"
                  :stroke-dasharray="ln.dashArray"
                  stroke-linejoin="round"
                  stroke-linecap="round"
                />
                <circle
                  v-for="(pt, pi) in ln.dots"
                  :key="pi"
                  :cx="pt.cx"
                  :cy="pt.cy"
                  r="2.4"
                  :fill="ln.color"
                >
                  <title>{{ pt.tooltip }}</title>
                </circle>
              </g>

              <!-- Synchronized Swimlane Selected Step Reference Marker -->
              <g v-if="selectedStepCurveMarker" class="curve-step-sync-marker">
                <rect
                  :x="Math.max(PLOT_LEFT, selectedStepCurveMarker.cx - 3)"
                  :y="PLOT_TOP"
                  width="6"
                  :height="PLOT_H"
                  fill="rgba(29, 111, 226, 0.11)"
                />
                <line
                  :x1="selectedStepCurveMarker.cx"
                  :y1="PLOT_TOP"
                  :x2="selectedStepCurveMarker.cx"
                  :y2="PLOT_BOTTOM"
                  stroke="#1D4ED8"
                  stroke-width="1.7"
                  stroke-dasharray="5,2.5"
                />
                <circle
                  :cx="selectedStepCurveMarker.cx"
                  :cy="PLOT_BOTTOM"
                  r="3.2"
                  fill="#1D4ED8"
                />
                <rect
                  :x="selectedStepCurveMarker.pillX"
                  :y="PLOT_TOP + 3"
                  :width="selectedStepCurveMarker.pillW"
                  height="17"
                  rx="4"
                  fill="#EFF6FF"
                  stroke="#2563EB"
                  stroke-width="1.1"
                />
                <text
                  :x="selectedStepCurveMarker.pillX + selectedStepCurveMarker.pillW / 2"
                  :y="PLOT_TOP + 14.5"
                  text-anchor="middle"
                  font-size="9.6"
                  font-weight="700"
                  fill="#1D4ED8"
                >
                  {{ selectedStepCurveMarker.label }}
                </text>
              </g>

              <!-- Interactive Multi-Series Hover Crosshair & Active Curve Dots -->
              <g v-if="crosshairState" class="curve-crosshair-layer" pointer-events="none">
                <line
                  :x1="crosshairState.svgX"
                  :y1="PLOT_TOP"
                  :x2="crosshairState.svgX"
                  :y2="PLOT_BOTTOM"
                  stroke="#334155"
                  stroke-width="1.15"
                  stroke-dasharray="4,3"
                />
                <circle
                  v-for="pt in crosshairState.items"
                  :key="'ch-pt-' + pt.key"
                  :cx="pt.cx"
                  :cy="pt.cy"
                  r="4.3"
                  :fill="pt.color"
                  stroke="#FFFFFF"
                  stroke-width="1.8"
                />
              </g>
            </svg>

            <!-- Light Floating Multi-Series Crosshair Readout Card -->
            <div
              v-if="crosshairState"
              class="curve-crosshair-card"
              :style="crosshairCardStyle"
            >
              <div class="ch-hdr">
                <span class="ch-time text-mono">t = +{{ crosshairState.timeSecText }} s</span>
                <span class="ch-sub">多曲线同步读数</span>
              </div>
              <div
                v-for="item in crosshairState.items"
                :key="'ch-row-' + item.key"
                class="ch-row"
              >
                <span class="ch-left">
                  <i class="ch-dot" :style="{ background: item.color }"></i>
                  <span class="ch-name">[{{ item.nodeLabel }}] {{ item.metricLabel }}</span>
                </span>
                <strong class="ch-val text-mono">
                  {{ item.valueText }}<template v-if="item.unit"> {{ item.unit }}</template>
                </strong>
              </div>
            </div>
          </div>

          <div v-else class="empty-curve-box">
            <span>
              {{
                isActivelyRunning
                  ? '正在等待测试执行阶段各参测节点上报周期观测指标...'
                  : activeMetricSeries.length > 0
                    ? '请在上方勾选至少一条观测指标以绘制曲线'
                    : '本次测试阶段未配置周期数值采样规则'
              }}
            </span>
          </div>
        </section>

        <PaneSplitter
          direction="vertical"
          title="左右拖拽调节实时滚动曲线与右侧执行事件流的宽度比例（双击恢复默认）"
          @drag-start="onLowerLeftSplitStart"
          @drag-move="onLowerLeftSplitMove"
          @reset="resetLowerLeftPct"
        />

        <!-- BOTTOM-RIGHT (Remaining Width): Real-Time Chronological Execution & Assertion Event Stream -->
        <section class="event-stream-card">
          <div class="card-hdr">
            <div class="hdr-title-group">
              <strong>实时执行事件流</strong>
              <span class="hdr-sub">共 {{ mergedFeedEntries.length }} 条记录</span>
            </div>
            <button
              class="order-toggle-btn"
              @click="newestFirst = !newestFirst"
              title="切换时间流排列顺序"
            >
              {{ newestFirst ? '最新置顶 ↓' : '时间顺序 ↑' }}
            </button>
          </div>

          <div ref="feedListRef" class="feed-list" v-if="mergedFeedEntries.length > 0">
            <div
              v-for="item in mergedFeedEntries"
              :key="item.key"
              class="feed-item"
              role="button"
              tabindex="0"
              :data-feed-step-id="item.stepId"
              :class="[
                'fi-' + item.tone,
                { highlighted: selectedStepId !== '' && selectedStepId === item.stepId }
              ]"
              @click="onClickFeedEntry(item)"
              @keydown.enter.prevent="onClickFeedEntry(item)"
              @keydown.space.prevent="onClickFeedEntry(item)"
            >
              <div class="fi-top">
                <div class="fi-left-tags">
                  <span class="fi-time text-mono">+{{ item.relSecText }}s</span>
                  <span class="fi-badge" :class="'fb-' + item.tone">
                    {{ item.badgeText }}
                  </span>
                  <span v-if="item.extraTag" class="fi-subtag">
                    {{ item.extraTag }}
                  </span>
                </div>
                <span class="fi-stage">{{ item.stage }}</span>
              </div>

              <div class="fi-title">
                <span class="fi-step-id text-mono">[{{ item.stepId }}]</span>
                <span v-if="item.nodeLabel" class="fi-node">{{ item.nodeLabel }} · </span>
                <span>{{ item.titleText }}</span>
              </div>

              <div class="fi-detail" v-if="item.detailText">
                {{ item.detailText }}
              </div>
            </div>
          </div>

          <div v-else class="empty-feed-box">
            <span>等待施测步骤与跨节点断言核查结果写入事件流...</span>
          </div>
        </section>
      </div>
    </div>
  </div>
</template>

<script setup lang="ts">
import { ref, computed, watch, nextTick, onMounted, onUnmounted } from 'vue'
import { useTestPlatformStore } from '@/stores/testPlatform'
import MultiNodeSwimlaneTimeline from '@/components/common/MultiNodeSwimlaneTimeline.vue'
import type {
  StageName,
  FlowGraphSpec,
  ActiveRunState,
  TestRunSummary,
  StepLogRecord,
  AssertionResultRecord,
  MetricSeriesMeta,
  MetricSamplePoint,
  PlanRevisionEventRecord
} from '@/types/platform'
import {
  sanitizeDisplayText,
  shortMetricDisplayName,
  inferMetricUnit,
  isFaultActionText,
  isFaultClearOrRecoveryText,
  seriesKeyOf,
  buildSmartDefaultSeriesMap,
  formatHumanAssertionExpression,
  formatHumanAssertionDetail
} from '@/utils/displayFormatters'
import { resolveVerdictDisplay } from '@/utils/reportExporter'
import PaneSplitter from '@/components/common/PaneSplitter.vue'
import UiIcon from '@/components/common/UiIcon.vue'
import { clampSize, useElementSize, usePersistedPaneSize } from '@/utils/resizableLayout'
import { requestConfirm, pushToast } from '@/utils/uxFeedback'

const DEFAULT_STAGES: StageName[] = ['环境准备', '测试执行', '环境清理']

const LIGHT_CURVE_PALETTE = [
  '#1D6FE2',
  '#16A34A',
  '#D97706',
  '#DC2626',
  '#7C3AED',
  '#14B8A6',
  '#DB2777',
  '#2563EB'
]

const PLOT_LEFT = 58
const PLOT_TOP = 30

type ScaleMode = 'raw' | 'normalized' | 'dual'

const store = useTestPlatformStore()

const rollingWindowSec = ref<number>(30)
const scaleMode = ref<ScaleMode>('dual')
const showEventAnnotations = ref(true)
const newestFirst = ref(true)
const selectedStepId = ref('')
const selectedStepRelSecHint = ref<number | null>(null)
const monitorBenchRef = ref<HTMLElement | null>(null)
const lowerPaneRef = ref<HTMLElement | null>(null)
const curveWrapRef = ref<HTMLElement | null>(null)
const curveSvgRef = ref<SVGSVGElement | null>(null)
const feedListRef = ref<HTMLElement | null>(null)

const { height: monitorBenchHeight } = useElementSize(monitorBenchRef, 1440, 740)
const { width: lowerPaneWidth } = useElementSize(lowerPaneRef, 1380, 360)
const { width: curveWrapWidth, height: curveWrapHeight } = useElementSize(curveWrapRef, 796, 234)

// True 1:1 responsive SVG pixel viewport (ResizeObserver contentRect already excludes padding)
const SVG_W = computed(() => Math.max(260, Math.round(curveWrapWidth.value)))
const SVG_H = computed(() => Math.max(96, Math.round(curveWrapHeight.value)))
const PLOT_RIGHT = computed(() => SVG_W.value - 54)
const PLOT_BOTTOM = computed(() => SVG_H.value - 24)
const PLOT_W = computed(() => Math.max(140, PLOT_RIGHT.value - PLOT_LEFT))
const PLOT_H = computed(() => Math.max(54, PLOT_BOTTOM.value - PLOT_TOP))

const hoverRatio = ref<number | null>(null)
const hoverPointerBox = ref<{ relX: number; relY: number; wrapW: number; wrapH: number } | null>(
  null
)

const {
  size: upperHeightPct,
  setSize: setUpperHeightPct,
  resetSize: resetUpperHeightPct
} = usePersistedPaneSize('layout.step3.upperPct', 46, 20, 78)

const {
  size: lowerLeftPct,
  setSize: setLowerLeftPct,
  resetSize: resetLowerLeftPct
} = usePersistedPaneSize('layout.step3.lowerLeftPct', 62, 26, 78)

const effectiveUpperHeightPct = computed(() => {
  const totalH = Math.max(360, monitorBenchHeight.value)
  const minPct = Math.min(44, Math.max(20, (150 / totalH) * 100))
  const maxPct = Math.max(36, Math.min(76, ((totalH - 235) / totalH) * 100))
  return clampSize(upperHeightPct.value, Math.min(minPct, maxPct), maxPct)
})

const effectiveLowerLeftPct = computed(() => {
  const totalW = Math.max(540, lowerPaneWidth.value)
  const minPct = Math.min(48, Math.max(26, (280 / totalW) * 100))
  const maxPct = Math.max(52, Math.min(78, ((totalW - 230) / totalW) * 100))
  return clampSize(lowerLeftPct.value, minPct, maxPct)
})

let upperSplitOrigin = 46
function onUpperSplitStart() {
  upperSplitOrigin = effectiveUpperHeightPct.value
}
function onUpperSplitMove(offsetPx: number) {
  const h = monitorBenchRef.value?.clientHeight || monitorBenchHeight.value || 740
  setUpperHeightPct(upperSplitOrigin + (offsetPx / Math.max(260, h)) * 100)
}

let lowerLeftOrigin = 62
function onLowerLeftSplitStart() {
  lowerLeftOrigin = effectiveLowerLeftPct.value
}
function onLowerLeftSplitMove(offsetPx: number) {
  const w = lowerPaneRef.value?.clientWidth || lowerPaneWidth.value || 1380
  setLowerLeftPct(lowerLeftOrigin + (offsetPx / Math.max(360, w)) * 100)
}

const enabledSeries = ref<Record<string, boolean>>({})
const manualAxisOverrides = ref<Record<string, 'left' | 'right'>>({})
const userCustomizedSeries = ref(false)

const nowTickMs = ref(Date.now())
let timerHandle: ReturnType<typeof setInterval> | null = null

onMounted(() => {
  if (store.activeRun.running) {
    store.switchToLiveMonitor()
  }
  timerHandle = setInterval(() => {
    if (store.activeRun.running) {
      nowTickMs.value = Date.now()
    }
  }, 100)
})

onUnmounted(() => {
  if (timerHandle) {
    clearInterval(timerHandle)
    timerHandle = null
  }
})

// ==================== RUN CONTEXT & FALLBACK RESOLUTION ====================
const isActivelyRunning = computed(() => Boolean(store.activeRun.running))
const debugState = computed(() => store.activeRun.debug)
const isPaused = computed(() => Boolean(isActivelyRunning.value && debugState.value?.is_paused))

const hasPrimaryActiveRun = computed(() =>
  Boolean(store.activeRun.run_id || store.liveRunId)
)

const isHistoryFallback = computed(
  () => !hasPrimaryActiveRun.value && Boolean(store.reportRunSummary?.run_id)
)

const hasAnyRunContext = computed(
  () => hasPrimaryActiveRun.value || Boolean(store.reportRunSummary?.run_id)
)

const currentRunId = computed(() => {
  if (hasPrimaryActiveRun.value) {
    return store.activeRun.run_id || store.liveRunId
  }
  return store.reportRunSummary?.run_id || ''
})

// When an active run just finished, testPlatform.ts seamlessly fetches full report detail (including derived RMSE/error curves).
// Merge/prefer authoritative report arrays if they belong to the exact same finished run_id!
const finishedReportMatchesActive = computed(
  () =>
    !isActivelyRunning.value &&
    Boolean(currentRunId.value) &&
    store.reportRunSummary?.run_id === currentRunId.value
)

const activeStepLogs = computed<StepLogRecord[]>(() => {
  if (isHistoryFallback.value) return store.reportStepLogs
  if (finishedReportMatchesActive.value && store.reportStepLogs.length >= store.liveStepLogs.length) {
    return store.reportStepLogs
  }
  return store.liveStepLogs
})

const activeAssertions = computed<AssertionResultRecord[]>(() => {
  if (isHistoryFallback.value) return store.reportAssertions
  if (
    finishedReportMatchesActive.value &&
    store.reportAssertions.length >= store.liveAssertions.length
  ) {
    return store.reportAssertions
  }
  return store.liveAssertions
})

const activeMetricSeries = computed<MetricSeriesMeta[]>(() => {
  if (isHistoryFallback.value) return store.reportMetricSeries
  if (
    finishedReportMatchesActive.value &&
    store.reportMetricSeries.length >= store.liveMetricSeries.length
  ) {
    return store.reportMetricSeries
  }
  return store.liveMetricSeries
})

const activeSamples = computed<MetricSamplePoint[]>(() => {
  if (isHistoryFallback.value) return store.reportSamples
  if (finishedReportMatchesActive.value && store.reportSamples.length >= store.liveSamples.length) {
    return store.reportSamples
  }
  return store.liveSamples
})

const displayRunSummary = computed<TestRunSummary | null>(() => {
  if (isHistoryFallback.value) return store.reportRunSummary
  if (finishedReportMatchesActive.value && store.reportRunSummary) {
    return store.reportRunSummary
  }
  const ar = store.activeRun
  if (!ar.run_id) return null
  const runId = ar.run_id
  const startMs = ar.start_epoch_ms || nowTickMs.value
  const endMs = ar.end_epoch_ms || (ar.running ? nowTickMs.value : startMs)
  const statuses = Object.values(ar.step_statuses || {})
  return {
    run_id: runId,
    case_name: ar.case_name || store.flowGraph.case_name || '协同测试任务',
    verdict: ar.running ? 'RUNNING' : (ar.verdict || 'PASS'),
    verdict_category: ar.verdict_category,
    verdict_code: ar.verdict_code,
    summary: ar.summary || '',
    start_epoch_ms: startMs,
    end_epoch_ms: ar.running ? 0 : endMs,
    duration_ms: ar.duration_ms ?? Math.max(0, endMs - startMs),
    total_steps: ar.total_steps ?? Math.max(statuses.length, activeStepLogs.value.length),
    passed_steps:
      ar.passed_steps ??
      Math.max(
        statuses.filter(s => s.status === 'passed').length,
        activeStepLogs.value.filter(s => s.ok).length
      ),
    total_assertions: ar.total_assertions ?? activeAssertions.value.length,
    passed_assertions:
      ar.passed_assertions ?? activeAssertions.value.filter(a => a.passed).length,
    dispatch_mode: ar.dispatch_mode,
    plan_revision: ar.plan_revision,
    final_snapshot_seq: ar.snapshot_seq ?? ar.final_snapshot_seq,
    max_clock_skew_ms: ar.max_clock_skew_ms,
    clock_drift_exceeded: ar.clock_drift_exceeded,
    sim_step_sync_ok: ar.sim_step_sync_ok
  }
})

const activePlanRevisions = computed<PlanRevisionEventRecord[]>(() => {
  const rid = currentRunId.value
  if (!rid) return store.livePlanRevisions
  return store.livePlanRevisions.filter(r => !r.run_id || r.run_id === rid)
})

const historicalReportItemsForCurrentRun = computed(() => {
  if (
    (isHistoryFallback.value || finishedReportMatchesActive.value) &&
    store.reportRunSummary?.run_id === currentRunId.value
  ) {
    return store.reportTestItemOutcomes
  }
  return []
})

const historicalWindowSummariesForCurrentRun = computed(() => {
  if (
    (isHistoryFallback.value || finishedReportMatchesActive.value) &&
    store.reportRunSummary?.run_id === currentRunId.value
  ) {
    return store.reportTableWindowSummary
  }
  return []
})

const planRevisionBanner = computed(() => {
  const revs = activePlanRevisions.value
  const latest = revs.length > 0 ? revs[revs.length - 1] : null
  const planRevision = Math.max(
    1,
    Number(
      latest?.plan_revision ||
        (hasPrimaryActiveRun.value ? store.activeRun.plan_revision : 0) ||
        displayRunSummary.value?.plan_revision ||
        1
    )
  )
  const snapshotSeq = Math.max(
    1,
    Number(
      latest?.snapshot_seq ||
        (hasPrimaryActiveRun.value
          ? store.activeRun.snapshot_seq || store.activeRun.final_snapshot_seq
          : 0) ||
        displayRunSummary.value?.final_snapshot_seq ||
        1
    )
  )

  const cancelledSet = new Set<string>()
  const prunedSet = new Set<string>()
  const postponedSet = new Set<string>()
  let rebindText = ''
  let latestDeltaMs: number | undefined
  let latestReason = ''

  for (const r of revs) {
    for (const s of r.cancelled_shards || []) {
      if (s) cancelledSet.add(sanitizeDisplayText(s))
    }
    for (const p of r.pruned_items || []) {
      if (p) prunedSet.add(sanitizeDisplayText(p))
    }
    for (const ps of r.postponed_steps || []) {
      if (ps) postponedSet.add(sanitizeDisplayText(ps))
    }
    if (r.takeover_node) {
      const targetNodeClean = sanitizeDisplayText(r.takeover_node)
      const oldClean = r.old_node ? `${sanitizeDisplayText(r.old_node)} → ` : ''
      const paramPrefix = r.target_param ? `${sanitizeDisplayText(r.target_param)} = ` : ''
      rebindText = `${paramPrefix}${oldClean}${targetNodeClean}`
    }
    if (r.postponed_delta_ms !== undefined && Number.isFinite(r.postponed_delta_ms)) {
      latestDeltaMs = r.postponed_delta_ms
    }
    if (r.reason) {
      latestReason = sanitizeDisplayText(r.reason)
    }
  }

  // Fallback synthesis from persisted SQLite report outcomes & table window snapshots when replaying a finished run
  const histOutcomes = historicalReportItemsForCurrentRun.value
  let hasAdjustedOutcome = false
  for (const item of histOutcomes) {
    const st = (item.exec_status || '').toUpperCase()
    if (st === 'CANCELLED_WINDOW_INSUFFICIENT') {
      prunedSet.add(sanitizeDisplayText(item.item_id || item.item_name))
    } else if (st === 'EXECUTED_AFTER_ADJUST') {
      hasAdjustedOutcome = true
      postponedSet.add(sanitizeDisplayText(item.item_id || item.item_name))
    }
  }

  if (!rebindText && snapshotSeq > 1) {
    const reboundNodes = Array.from(
      new Set(
        historicalWindowSummariesForCurrentRun.value
          .filter(row => Number(row?.snapshot_seq || 1) > 1 && row?.node_name)
          .map(row => sanitizeDisplayText(String(row.node_name)))
      )
    )
    if (reboundNodes.length > 0) {
      rebindText = `切换至 ${reboundNodes.join('、')}`
    }
  }

  const cancelledShards = Array.from(cancelledSet)
  const prunedItems = Array.from(prunedSet)
  const postponedSteps = Array.from(postponedSet)
  const isRevised =
    revs.length > 0 ||
    snapshotSeq > 1 ||
    hasAdjustedOutcome ||
    prunedItems.length > 0 ||
    cancelledShards.length > 0

  const cancelledShardsText =
    cancelledShards.length > 0
      ? `${cancelledShards.length} 项 (${cancelledShards.slice(0, 3).join('、')}${
          cancelledShards.length > 3 ? '…' : ''
        })`
      : isRevised
        ? '未触发旧分片已安全撤回'
        : '0 项'

  const prunedItemsText =
    prunedItems.length > 0
      ? `已成对裁撤 ${prunedItems.length} 项 (${prunedItems.slice(0, 3).join('、')}${
          prunedItems.length > 3 ? '…' : ''
        })`
      : '无裁撤'

  const isPostponed =
    isRevised &&
    (postponedSteps.length > 0 ||
      (latestDeltaMs !== undefined && latestDeltaMs > 0) ||
      hasAdjustedOutcome ||
      revs.length > 0)

  let windowPostponeText = '按初始基准窗口推进'
  if (isPostponed) {
    if (latestDeltaMs !== undefined && latestDeltaMs > 0) {
      windowPostponeText = `活动子图重算顺延 +${Math.round(latestDeltaMs)} ms`
    } else if (postponedSteps.length > 0) {
      windowPostponeText = `时间窗已顺延 (${postponedSteps.slice(0, 2).join('、')}${
        postponedSteps.length > 2 ? '…' : ''
      })`
    } else {
      windowPostponeText = '活动约束子图已在线重算顺延'
    }
  }

  return {
    planRevision,
    snapshotSeq,
    isRevised,
    rebindText,
    cancelledShards,
    cancelledShardsText,
    prunedItems,
    prunedItemsText,
    isPostponed,
    windowPostponeText,
    windowPostponeDetail: latestReason || windowPostponeText
  }
})

const showPlanRevisionStrip = computed(
  () =>
    store.livePlanRevisions.length > 0 ||
    activePlanRevisions.value.length > 0 ||
    Number(store.activeRun.plan_revision || 0) > 1 ||
    Number(store.activeRun.snapshot_seq || store.activeRun.final_snapshot_seq || 0) > 1 ||
    planRevisionBanner.value.snapshotSeq > 1 ||
    planRevisionBanner.value.isRevised
)

const effectiveActiveRun = computed<ActiveRunState | null>(() =>
  hasPrimaryActiveRun.value ? store.activeRun : null
)

const rawCaseName = computed(
  () =>
    (hasPrimaryActiveRun.value ? store.activeRun.case_name : store.reportRunSummary?.case_name) ||
    displayRunSummary.value?.case_name ||
    '协同测试任务'
)

const sanitizedCaseName = computed(() => sanitizeDisplayText(rawCaseName.value))

const matchedFlowGraph = computed<FlowGraphSpec | null>(() => {
  const fg = store.flowGraph
  if (!fg || !Array.isArray(fg.nodes) || fg.nodes.length === 0) return null
  if (fg.case_name && fg.case_name === rawCaseName.value) return fg
  return null
})

const elapsedDurationMs = computed(() => {
  if (isActivelyRunning.value && store.activeRun.start_epoch_ms) {
    return Math.max(0, nowTickMs.value - store.activeRun.start_epoch_ms)
  }
  return displayRunSummary.value?.duration_ms || store.activeRun.duration_ms || 0
})

const formattedElapsedSec = computed(() => {
  const sec = elapsedDurationMs.value / 1000
  return sec < 10 ? `0${sec.toFixed(1)}` : sec.toFixed(1)
})

const verdictDisplay = computed(() =>
  resolveVerdictDisplay(
    hasPrimaryActiveRun.value && store.activeRun.verdict
      ? store.activeRun
      : (displayRunSummary.value || { verdict: 'UNKNOWN' })
  )
)

const STAGES = computed<StageName[]>(() => {
  if (hasPrimaryActiveRun.value && Array.isArray(store.activeRun.phase_order) && store.activeRun.phase_order.length > 0) {
    return store.activeRun.phase_order
  }
  if (Array.isArray(matchedFlowGraph.value?.phase_order) && matchedFlowGraph.value!.phase_order!.length > 0) {
    return matchedFlowGraph.value!.phase_order!
  }
  if (hasPrimaryActiveRun.value && store.activeRun.stage_statuses) {
    const keys = Object.keys(store.activeRun.stage_statuses)
    if (keys.length > 0) return keys
  }
  const seen: string[] = []
  for (const s of activeStepLogs.value) {
    if (s.stage && !seen.includes(s.stage)) seen.push(s.stage)
  }
  for (const a of activeAssertions.value) {
    if (a.stage && !seen.includes(a.stage)) seen.push(a.stage)
  }
  const customBiz = seen.filter(s => !DEFAULT_STAGES.includes(s))
  if (customBiz.length > 0) {
    const out: string[] = ['环境准备']
    for (const st of seen) {
      if (st !== '环境准备' && st !== '环境清理' && !out.includes(st)) out.push(st)
    }
    out.push('环境清理')
    return out
  }
  return DEFAULT_STAGES
})

function resolveStageStatus(stg: StageName): 'pending' | 'running' | 'passed' | 'failed' {
  const explicit = store.activeRun.stage_statuses?.[stg]
  if (hasPrimaryActiveRun.value && explicit) {
    if (explicit === 'running' || explicit === 'passed' || explicit === 'failed') {
      return explicit
    }
    return 'pending'
  }
  // Infer for historical fallback
  const stgLogs = activeStepLogs.value.filter(s => s.stage === stg)
  const stgAsserts = activeAssertions.value.filter(a => a.stage === stg)
  if (stgLogs.some(s => !s.ok) || stgAsserts.some(a => !a.passed)) return 'failed'
  if (stgLogs.length > 0 || stgAsserts.length > 0) return 'passed'
  if (displayRunSummary.value?.verdict === 'PASS') return 'passed'
  return 'pending'
}

const pausedStepLabel = computed(() => {
  const id = debugState.value?.step_id || ''
  const name = sanitizeDisplayText(debugState.value?.step_name || '')
  return id ? `[${id}] ${name}` : name
})

const currentActiveStepText = computed(() => {
  const sid = store.activeRun.current_step_id
  const stg = store.activeRun.current_stage
  if (sid) {
    const fnode = matchedFlowGraph.value?.nodes.find(n => n.id === sid)
    const label = fnode ? sanitizeDisplayText(fnode.label) : ''
    return label ? `[${sid}] ${label}` : `步骤 [${sid}]`
  }
  return stg ? `当前阶段：${stg}` : ''
})

const plannedExecutableStepCount = computed(() => {
  const fg = matchedFlowGraph.value || (hasPrimaryActiveRun.value ? store.flowGraph : null)
  if (!fg || !Array.isArray(fg.nodes)) return 0
  return fg.nodes.filter(n => n.kind !== 'stage_header' && n.kind !== 'join').length
})

const progressTotalSteps = computed(() => {
  const sumTotal = displayRunSummary.value?.total_steps ?? 0
  if (sumTotal > 0) return sumTotal
  if (plannedExecutableStepCount.value > 0) return plannedExecutableStepCount.value
  return activeStepLogs.value.length
})

const progressCompletedSteps = computed(() => {
  const sum = displayRunSummary.value
  const statuses = Object.values(store.activeRun.step_statuses || {})
  const finishedFromStatuses = statuses.filter(
    s => s && (s.status === 'passed' || s.status === 'failed' || s.status === 'skipped')
  ).length
  const passedCount = sum?.passed_steps ?? 0
  const distinctLogged = new Set(activeStepLogs.value.map(s => s.step_id)).size
  const rawDone = hasPrimaryActiveRun.value
    ? Math.max(passedCount, finishedFromStatuses)
    : Math.max(passedCount, distinctLogged)
  return progressTotalSteps.value > 0 ? Math.min(progressTotalSteps.value, rawDone) : rawDone
})

const progressPercent = computed(() => {
  if (progressTotalSteps.value <= 0) {
    return isActivelyRunning.value ? 6 : 0
  }
  const pct = Math.round((progressCompletedSteps.value / progressTotalSteps.value) * 100)
  return Math.max(0, Math.min(100, pct))
})

const stepProgressText = computed(() => {
  return `${progressCompletedSteps.value}/${progressTotalSteps.value}`
})

const assertionProgressText = computed(() => {
  const sum = displayRunSummary.value
  if (!sum) return '0/0'
  return `${sum.passed_assertions ?? 0}/${sum.total_assertions ?? 0}`
})

async function handleSafeCancelRun() {
  const accepted = await requestConfirm({
    title: '确认取消当前协同测试？',
    message: '将立即中止后续业务步骤并执行环境清理与故障自动恢复。',
    impactDetail: currentRunId.value
      ? `当前运行批次：${currentRunId.value}（${sanitizedCaseName.value}）`
      : undefined,
    tone: 'danger',
    confirmText: '确认取消并清理'
  })
  if (!accepted) return
  await store.cancelCurrentRun()
  pushToast({
    title: '已发送取消并清理指令',
    detail: '中心控制端正在中止后续业务步骤并自动清除已注入故障。',
    tone: 'warn'
  })
}

function goToEditor() {
  store.activeTab = 'editor'
}

async function goToFullEvaluationReport() {
  const targetId = store.activeRun.run_id || displayRunSummary.value?.run_id
  if (targetId) {
    await store.selectReportRun(targetId)
  }
  store.activeTab = 'reports'
}

function clearSelectedStep() {
  selectedStepId.value = ''
  selectedStepRelSecHint.value = null
}

function scrollEventStreamToStep(stepId: string) {
  if (!stepId) return
  nextTick(() => {
    const container = feedListRef.value
    if (!container) return
    const items = Array.from(container.querySelectorAll<HTMLElement>('.feed-item'))
    const target = items.find(el => el.dataset.feedStepId === stepId)
    if (target) {
      target.scrollIntoView({ behavior: 'smooth', block: 'nearest' })
    }
  })
}

function ensureStepVisibleInCurveWindow(relSec?: number | null) {
  if (relSec === undefined || relSec === null || !Number.isFinite(relSec)) return
  const relMs = relSec * 1000
  if (rollingWindowSec.value > 0 && relMs < xWindow.value.minMs) {
    rollingWindowSec.value = 0
  }
}

function onSelectSwimlaneStepDetail(payload: {
  stepId: string
  relStartSec?: number
  nodeName?: string
}) {
  const { stepId, relStartSec } = payload
  if (!stepId) return
  if (selectedStepId.value === stepId) {
    clearSelectedStep()
    return
  }
  selectedStepId.value = stepId
  selectedStepRelSecHint.value =
    typeof relStartSec === 'number' && Number.isFinite(relStartSec) ? relStartSec : null
  ensureStepVisibleInCurveWindow(selectedStepRelSecHint.value)
  scrollEventStreamToStep(stepId)
}

function onClickFeedEntry(item: { stepId: string; relSecText: string }) {
  if (selectedStepId.value === item.stepId) {
    clearSelectedStep()
    return
  }
  selectedStepId.value = item.stepId
  const parsed = Number(item.relSecText)
  selectedStepRelSecHint.value = Number.isFinite(parsed) ? parsed : null
  ensureStepVisibleInCurveWindow(selectedStepRelSecHint.value)
}

// ==================== SMART DEFAULT SERIES & CURVE ENGINE ====================
function seriesColor(idx: number): string {
  return LIGHT_CURVE_PALETTE[idx % LIGHT_CURVE_PALETTE.length]
}

function buildMonitorDefaultSeries(list: typeof activeMetricSeries.value) {
  return buildSmartDefaultSeriesMap(list, {
    metricRules: Array.isArray(store.clusterConfig?.metric_rules) ? store.clusterConfig.metric_rules : [],
    assertions: activeAssertions.value
  })
}

function applySmartDefaultSelection() {
  userCustomizedSeries.value = false
  enabledSeries.value = buildMonitorDefaultSeries(activeMetricSeries.value)
  manualAxisOverrides.value = {}
}

watch(currentRunId, () => {
  userCustomizedSeries.value = false
  manualAxisOverrides.value = {}
  selectedStepId.value = ''
  selectedStepRelSecHint.value = null
  hoverRatio.value = null
  enabledSeries.value = buildMonitorDefaultSeries(activeMetricSeries.value)
})

watch(
  activeMetricSeries,
  (list) => {
    if (!userCustomizedSeries.value) {
      enabledSeries.value = buildMonitorDefaultSeries(list)
      return
    }
    // Preserve user manual choices; default newly arriving series to false
    const next = { ...enabledSeries.value }
    let changed = false
    for (const s of list) {
      const k = seriesKeyOf(s)
      if (next[k] === undefined) {
        next[k] = false
        changed = true
      }
    }
    if (changed) {
      enabledSeries.value = next
    }
  },
  { immediate: true, deep: true }
)

function onToggleSeriesCheckbox(key: string, ev: Event) {
  const checked = (ev.target as HTMLInputElement).checked
  userCustomizedSeries.value = true
  enabledSeries.value = {
    ...enabledSeries.value,
    [key]: checked
  }
}

function flipSeriesAxis(key: string) {
  const cur = resolvedSeriesAxisMap.value[key] || 'left'
  manualAxisOverrides.value = {
    ...manualAxisOverrides.value,
    [key]: cur === 'left' ? 'right' : 'left'
  }
}

const numericSamples = computed(() =>
  activeSamples.value.filter(
    s =>
      s.numeric_value !== null &&
      s.numeric_value !== undefined &&
      Number.isFinite(Number(s.numeric_value))
  )
)

const baseRunStartMs = computed(() => {
  if (displayRunSummary.value?.start_epoch_ms && displayRunSummary.value.start_epoch_ms > 0) {
    return displayRunSummary.value.start_epoch_ms
  }
  let earliest = Infinity
  for (const s of activeSamples.value) {
    if (s.timestamp_ms > 0 && s.timestamp_ms < earliest) earliest = s.timestamp_ms
  }
  for (const l of activeStepLogs.value) {
    if (l.start_epoch_ms > 0 && l.start_epoch_ms < earliest) earliest = l.start_epoch_ms
  }
  return Number.isFinite(earliest) ? earliest : 0
})

const xWindow = computed(() => {
  let maxMs = 1000
  for (const s of numericSamples.value) {
    if (s.elapsed_run_ms > maxMs) maxMs = s.elapsed_run_ms
  }
  const base = baseRunStartMs.value
  if (base > 0) {
    for (const st of activeStepLogs.value) {
      const relEnd = (st.end_epoch_ms || st.start_epoch_ms) - base
      if (relEnd > maxMs) maxMs = relEnd
    }
  }
  if (isActivelyRunning.value && elapsedDurationMs.value > maxMs) {
    maxMs = elapsedDurationMs.value
  }

  if (rollingWindowSec.value > 0) {
    const winMs = rollingWindowSec.value * 1000
    if (maxMs > winMs) {
      return { minMs: maxMs - winMs, maxMs }
    }
    return { minMs: 0, maxMs: Math.max(5000, maxMs) }
  }
  return { minMs: 0, maxMs: Math.max(1000, maxMs) }
})

const visiblePointsBySeries = computed(() => {
  const { minMs, maxMs } = xWindow.value
  const map = new Map<string, MetricSamplePoint[]>()
  for (const s of numericSamples.value) {
    if (s.elapsed_run_ms < minMs || s.elapsed_run_ms > maxMs) continue
    const k = seriesKeyOf(s)
    if (!enabledSeries.value[k]) continue
    const arr = map.get(k)
    if (arr) arr.push(s)
    else map.set(k, [s])
  }
  return map
})

const seriesStatsMap = computed(() => {
  const stats = new Map<string, { min: number; max: number; absMax: number }>()
  for (const [k, pts] of visiblePointsBySeries.value.entries()) {
    let minV = Infinity
    let maxV = -Infinity
    for (const p of pts) {
      const v = Number(p.numeric_value)
      if (v < minV) minV = v
      if (v > maxV) maxV = v
    }
    if (Number.isFinite(minV) && Number.isFinite(maxV)) {
      stats.set(k, {
        min: minV,
        max: maxV,
        absMax: Math.max(Math.abs(minV), Math.abs(maxV))
      })
    }
  }
  return stats
})

// Unit-aware + Magnitude-aware Dual-Axis Assignment
const resolvedSeriesAxisMap = computed<Record<string, 'left' | 'right'>>(() => {
  const out: Record<string, 'left' | 'right'> = {}
  const enabledList = activeMetricSeries.value.filter(s => enabledSeries.value[seriesKeyOf(s)])
  const distinctUnits = Array.from(
    new Set(enabledList.map(s => inferMetricUnit(s.metric_path)).filter(Boolean))
  )

  const entries = Array.from(seriesStatsMap.value.entries())
  const hasLarge = entries.some(([, st]) => st.absMax > 100)
  const hasSmall = entries.some(([, st]) => st.absMax <= 100)
  const hasMid = entries.some(([, st]) => st.absMax > 1.5 && st.absMax <= 100)
  const hasBool = entries.some(([, st]) => st.absMax <= 1.5)

  const primaryUnit = distinctUnits[0] || ''

  for (const s of activeMetricSeries.value) {
    const k = seriesKeyOf(s)
    if (manualAxisOverrides.value[k]) {
      out[k] = manualAxisOverrides.value[k]
      continue
    }
    const unit = inferMetricUnit(s.metric_path)
    if (distinctUnits.length >= 2 && unit) {
      out[k] = unit === primaryUnit ? 'left' : 'right'
      continue
    }
    const st = seriesStatsMap.value.get(k)
    if (!st) {
      out[k] = 'left'
      continue
    }
    if (hasLarge && hasSmall) {
      out[k] = st.absMax > 100 ? 'left' : 'right'
    } else if (!hasLarge && hasMid && hasBool) {
      out[k] = st.absMax > 1.5 ? 'left' : 'right'
    } else {
      out[k] = 'left'
    }
  }
  return out
})

function inferAxisUnitText(side?: 'left' | 'right'): string {
  const units = new Set<string>()
  for (const s of activeMetricSeries.value) {
    const k = seriesKeyOf(s)
    if (!enabledSeries.value[k]) continue
    if (side && (resolvedSeriesAxisMap.value[k] || 'left') !== side) continue
    const u = inferMetricUnit(s.metric_path)
    if (u) units.add(u)
  }
  if (units.size === 0) return ''
  return Array.from(units).join('/')
}

const leftAxisHeader = computed(() => {
  if (scaleMode.value === 'normalized') return '归一化 [0~1]'
  if (scaleMode.value === 'raw') {
    const u = inferAxisUnitText()
    return u ? `数值 (${u})` : '数值'
  }
  const u = inferAxisUnitText('left')
  return u ? `左轴 (${u})` : '左轴'
})

const rightAxisHeader = computed(() => {
  const u = inferAxisUnitText('right')
  return u ? `右轴 (${u})` : '右轴'
})

function padBounds(minV: number, maxV: number, fallbackMax = 100): { min: number; max: number } {
  if (!Number.isFinite(minV) || !Number.isFinite(maxV)) return { min: 0, max: fallbackMax }
  if (Math.abs(maxV - minV) < 1e-6) {
    if (minV === 0) return { min: -0.1, max: 1.1 }
    if (minV === 1) return { min: -0.05, max: 1.15 }
    const delta = Math.max(1, Math.abs(minV) * 0.1)
    return { min: minV - delta, max: maxV + delta }
  }
  const pad = (maxV - minV) * 0.08
  return { min: minV - pad, max: maxV + pad }
}

const rawBounds = computed(() => {
  let minV = Infinity
  let maxV = -Infinity
  for (const st of seriesStatsMap.value.values()) {
    if (st.min < minV) minV = st.min
    if (st.max > maxV) maxV = st.max
  }
  return padBounds(minV, maxV, 100)
})

const dualAxisBounds = computed(() => {
  let lMin = Infinity
  let lMax = -Infinity
  let rMin = Infinity
  let rMax = -Infinity

  for (const [k, st] of seriesStatsMap.value.entries()) {
    const side = resolvedSeriesAxisMap.value[k] || 'left'
    if (side === 'right') {
      if (st.min < rMin) rMin = st.min
      if (st.max > rMax) rMax = st.max
    } else {
      if (st.min < lMin) lMin = st.min
      if (st.max > lMax) lMax = st.max
    }
  }

  return {
    left: padBounds(lMin, lMax, 100),
    hasLeft: Number.isFinite(lMin),
    right: padBounds(rMin, rMax, 10),
    hasRight: Number.isFinite(rMin)
  }
})

function fmtAxisNum(v: number): string {
  const abs = Math.abs(v)
  if (abs >= 1000) return v.toFixed(0)
  if (abs >= 10) return v.toFixed(1)
  return v.toFixed(2)
}

const yGridTicks = computed(() => {
  const ratios = [1, 0.75, 0.5, 0.25, 0]
  const pb = PLOT_BOTTOM.value
  const ph = PLOT_H.value
  return ratios.map((r) => {
    const y = Math.round((pb - r * ph) * 10) / 10
    if (scaleMode.value === 'normalized') {
      return { y, leftLabel: r.toFixed(2), rightLabel: '' }
    }
    if (scaleMode.value === 'raw') {
      const val = rawBounds.value.min + r * (rawBounds.value.max - rawBounds.value.min)
      return { y, leftLabel: fmtAxisNum(val), rightLabel: '' }
    }
    const db = dualAxisBounds.value
    const lVal = db.left.min + r * (db.left.max - db.left.min)
    const rVal = db.right.min + r * (db.right.max - db.right.min)
    return {
      y,
      leftLabel: db.hasLeft ? fmtAxisNum(lVal) : '-',
      rightLabel: db.hasRight ? fmtAxisNum(rVal) : '-'
    }
  })
})

const xTicks = computed(() => {
  const { minMs, maxMs } = xWindow.value
  const span = Math.max(1, maxMs - minMs)
  const pw = PLOT_W.value
  return [0, 0.25, 0.5, 0.75, 1].map((r, idx) => {
    const tMs = minMs + r * span
    return {
      x: Math.round((PLOT_LEFT + r * pw) * 10) / 10,
      label: `${(tMs / 1000).toFixed(1)}s`,
      anchor: idx === 0 ? 'start' : idx === 4 ? 'end' : 'middle'
    }
  })
})

function elapsedToX(ms: number): number {
  const { minMs, maxMs } = xWindow.value
  const span = Math.max(1, maxMs - minMs)
  const ratio = (ms - minMs) / span
  return PLOT_LEFT + Math.max(0, Math.min(1, ratio)) * PLOT_W.value
}

const plottedLines = computed(() => {
  const mode = scaleMode.value
  const rawB = rawBounds.value
  const dualB = dualAxisBounds.value
  let enabledOrder = 0

  return activeMetricSeries.value
    .map((meta, idx) => {
      const k = seriesKeyOf(meta)
      if (!enabledSeries.value[k]) return null
      const pts = visiblePointsBySeries.value.get(k)
      if (!pts || pts.length === 0) return null
      const curOrder = enabledOrder++
      const isDerived = meta.node_name === '中心评估指标'
      const dashArray = isDerived ? '6,3' : curOrder >= 3 ? (curOrder % 2 === 1 ? '4,2.5' : '7,2.5,1.8,2.5') : 'none'

      const stride = pts.length > 500 ? Math.ceil(pts.length / 500) : 1
      const sampled = stride === 1 ? pts : pts.filter((_, i) => i % stride === 0 || i === pts.length - 1)
      const st = seriesStatsMap.value.get(k) || { min: 0, max: 1, absMax: 1 }
      const side = resolvedSeriesAxisMap.value[k] || 'left'
      const unit = inferMetricUnit(meta.metric_path)

      const dots = sampled.map((p) => {
        const v = Number(p.numeric_value)
        const cx = Math.round(elapsedToX(p.elapsed_run_ms) * 10) / 10
        let normRatio = 0.5

        if (mode === 'normalized') {
          const span = st.max - st.min
          normRatio =
            Math.abs(span) < 1e-6
              ? (v === 0 ? 0.08 : v === 1 ? 0.92 : 0.5)
              : 0.05 + ((v - st.min) / span) * 0.9
        } else if (mode === 'raw') {
          const span = rawB.max - rawB.min || 1
          normRatio = (v - rawB.min) / span
        } else {
          const b = side === 'right' ? dualB.right : dualB.left
          const span = b.max - b.min || 1
          normRatio = (v - b.min) / span
        }

        const clamped = Math.max(0, Math.min(1, normRatio))
        const cy = Math.round((PLOT_BOTTOM.value - clamped * PLOT_H.value) * 10) / 10

        return {
          cx,
          cy,
          elapsedMs: p.elapsed_run_ms,
          rawValue: v,
          tooltip: `[${sanitizeDisplayText(meta.node_name)}] ${shortMetricDisplayName(meta.metric_path)} @ +${(
            p.elapsed_run_ms / 1000
          ).toFixed(2)}s = ${v}${unit ? ' ' + unit : ''}`
        }
      })

      return {
        key: k,
        color: seriesColor(idx),
        dashArray,
        nodeLabel: sanitizeDisplayText(meta.node_name),
        metricLabel: shortMetricDisplayName(meta.metric_path),
        unit,
        pointsAttr: dots.map(d => `${d.cx},${d.cy}`).join(' '),
        dots
      }
    })
    .filter((item): item is NonNullable<typeof item> => item !== null)
})

const showEarlySampleGuidance = computed(() => {
  if (!isActivelyRunning.value || plottedLines.value.length === 0) return false
  return plottedLines.value.every(ln => ln.dots.length < 4)
})

function fmtCrosshairNum(v: number): string {
  if (!Number.isFinite(v)) return '-'
  if (Number.isInteger(v)) return String(v)
  const abs = Math.abs(v)
  if (abs >= 1000) return v.toFixed(1)
  if (abs >= 10) return v.toFixed(2)
  return v.toFixed(3).replace(/\.?0+$/, '')
}

function clientToCurveSvgX(svgEl: SVGSVGElement, clientX: number, clientY: number): number | null {
  const ctm = svgEl.getScreenCTM()
  if (ctm) {
    const pt = svgEl.createSVGPoint()
    pt.x = clientX
    pt.y = clientY
    return pt.matrixTransform(ctm.inverse()).x
  }
  const rect = svgEl.getBoundingClientRect()
  if (rect.width <= 0) return null
  return ((clientX - rect.left) / rect.width) * SVG_W.value
}

function onCurveSvgMouseMove(ev: MouseEvent) {
  const svgEl = curveSvgRef.value
  const wrapEl = curveWrapRef.value
  if (!svgEl || !wrapEl || plottedLines.value.length === 0) {
    hoverRatio.value = null
    return
  }
  const svgX = clientToCurveSvgX(svgEl, ev.clientX, ev.clientY)
  const pr = PLOT_RIGHT.value
  if (svgX === null || svgX < PLOT_LEFT - 5 || svgX > pr + 5) {
    hoverRatio.value = null
    return
  }
  const clamped = Math.max(PLOT_LEFT, Math.min(pr, svgX))
  hoverRatio.value = (clamped - PLOT_LEFT) / PLOT_W.value

  const wrapRect = wrapEl.getBoundingClientRect()
  hoverPointerBox.value = {
    relX: ev.clientX - wrapRect.left,
    relY: ev.clientY - wrapRect.top,
    wrapW: wrapRect.width,
    wrapH: wrapRect.height
  }
}

function onCurveSvgMouseLeave() {
  hoverRatio.value = null
}

const crosshairState = computed(() => {
  if (hoverRatio.value === null || plottedLines.value.length === 0) return null
  const ratio = Math.max(0, Math.min(1, hoverRatio.value))
  const svgX = Math.round((PLOT_LEFT + ratio * PLOT_W.value) * 10) / 10
  const { minMs, maxMs } = xWindow.value
  const hoverMs = minMs + ratio * Math.max(1, maxMs - minMs)

  const items = plottedLines.value
    .map((ln) => {
      if (ln.dots.length === 0) return null
      let nearest = ln.dots[0]
      let bestDist = Math.abs(nearest.elapsedMs - hoverMs)
      for (let i = 1; i < ln.dots.length; i++) {
        const d = Math.abs(ln.dots[i].elapsedMs - hoverMs)
        if (d < bestDist) {
          bestDist = d
          nearest = ln.dots[i]
        }
      }
      return {
        key: ln.key,
        color: ln.color,
        nodeLabel: ln.nodeLabel,
        metricLabel: ln.metricLabel,
        unit: ln.unit,
        cx: nearest.cx,
        cy: nearest.cy,
        valueText: fmtCrosshairNum(nearest.rawValue)
      }
    })
    .filter((it): it is NonNullable<typeof it> => it !== null)

  if (items.length === 0) return null
  return {
    svgX,
    timeSecText: (hoverMs / 1000).toFixed(2),
    items
  }
})

const crosshairCardStyle = computed<Record<string, string>>(() => {
  const box = hoverPointerBox.value
  if (!box) {
    return { left: '72px', top: '12px' }
  }
  const cardW = 236
  const placeLeft = box.relX > box.wrapW * 0.54
  const leftPx = placeLeft
    ? Math.max(8, box.relX - cardW - 14)
    : Math.min(Math.max(8, box.wrapW - cardW - 8), box.relX + 14)
  const topPx = Math.max(8, Math.min(Math.max(8, box.wrapH - 115), box.relY - 16))
  return {
    left: `${Math.round(leftPx)}px`,
    top: `${Math.round(topPx)}px`
  }
})

const selectedStepCurveMarker = computed(() => {
  const sid = selectedStepId.value
  if (!sid) return null

  let relMs: number | null = null
  if (selectedStepRelSecHint.value !== null && Number.isFinite(selectedStepRelSecHint.value)) {
    relMs = Math.max(0, selectedStepRelSecHint.value * 1000)
  } else {
    const base = baseRunStartMs.value
    const matchedLog = activeStepLogs.value.find(s => s.step_id === sid)
    if (matchedLog && base > 0) {
      const ts = matchedLog.start_epoch_ms || matchedLog.end_epoch_ms
      if (ts >= base) relMs = ts - base
    }
    if (relMs === null) {
      const matchedAssert = activeAssertions.value.find(a => a.assertion_id === sid)
      if (matchedAssert && base > 0 && matchedAssert.timestamp_ms > 0) {
        const startTs = matchedAssert.timestamp_ms - (matchedAssert.elapsed_ms || 0)
        relMs = Math.max(0, startTs - base)
      }
    }
  }

  if (relMs === null || !Number.isFinite(relMs)) return null
  const cx = Math.round(elapsedToX(relMs) * 10) / 10
  const relSecText = (relMs / 1000).toFixed(1)
  const label = `定位步骤 [${sid}] @ +${relSecText}s`
  const pillW = Math.max(122, Math.round(label.length * 7.2 + 16))
  const pillX = Math.round(
    Math.max(PLOT_LEFT + 2, Math.min(PLOT_RIGHT.value - pillW - 2, cx - pillW / 2))
  )

  return {
    stepId: sid,
    relSecText,
    cx,
    label,
    pillW,
    pillX
  }
})

// Fault Shaded Bands & Key Event Markers on Curve
function isFaultInjectionLog(s: StepLogRecord): boolean {
  if (s.action_type === 'fault') return true
  return isFaultActionText(`${s.target_path || ''} ${s.step_name || ''}`)
}

const renderedFaultBands = computed(() => {
  const base = baseRunStartMs.value
  if (base <= 0) return []
  const { minMs, maxMs } = xWindow.value
  const logs = activeStepLogs.value
  const out: Array<{ x1: number; x2: number; label: string; tooltip: string }> = []

  logs.forEach((s, idx) => {
    if (!isFaultInjectionLog(s)) return
    const startMs = Math.max(0, (s.start_epoch_ms || s.end_epoch_ms) - base)
    let dur = 3500
    if (s.output_json) {
      try {
        const obj = JSON.parse(s.output_json)
        if (Number(obj?.duration_ms) > 0) dur = Number(obj.duration_ms)
      } catch {
        // ignore
      }
    }
    const fnode = matchedFlowGraph.value?.nodes.find(n => n.id === s.step_id)
    if (dur === 3500 && Number(fnode?.spec?.args?.duration_ms) > 0) {
      dur = Number(fnode!.spec!.args.duration_ms)
    }

    let endMs = startMs + dur
    for (let j = idx + 1; j < logs.length; j++) {
      const nxt = logs[j]
      const isClear = isFaultClearOrRecoveryText(`${nxt.target_path || ''} ${nxt.step_name || ''}`)
      if (isClear && (!nxt.node_name || nxt.node_name === s.node_name)) {
        const clearMs = Math.max(startMs, nxt.start_epoch_ms - base)
        if (clearMs < endMs) endMs = clearMs
        break
      }
    }
    if (isActivelyRunning.value) {
      endMs = Math.min(endMs, Math.max(startMs + 200, elapsedDurationMs.value))
    }
    if (endMs < minMs || startMs > maxMs) return

    const actLabel = shortMetricDisplayName(s.target_path || '') || '故障扰动'
    out.push({
      x1: Math.round(elapsedToX(Math.max(minMs, startMs))),
      x2: Math.round(elapsedToX(Math.min(maxMs, endMs))),
      label: `${sanitizeDisplayText(s.node_name)} · ${actLabel}`,
      tooltip: `[${s.step_id}] ${sanitizeDisplayText(s.node_name)} ${actLabel} (+${(
        startMs / 1000
      ).toFixed(1)}s ~ +${(endMs / 1000).toFixed(1)}s)`
    })
  })
  return out
})

const renderedEventMarkers = computed(() => {
  const base = baseRunStartMs.value
  if (base <= 0) return []
  const { minMs, maxMs } = xWindow.value
  const markers: Array<{
    cx: number
    labelY: number
    anchor: 'start' | 'middle' | 'end'
    color: string
    label: string
    tooltip: string
  }> = []

  const keyLogs = activeStepLogs.value.filter(
    s =>
      s.action_type === 'event_triggered' ||
      s.action_type === 'if_branch' ||
      isFaultInjectionLog(s) ||
      (s.target_path || '').includes('下发协同任务请求') ||
      (s.target_path || '').includes('停止基础服务') ||
      (s.target_path || '').includes('启动基础服务')
  )

  keyLogs.slice(-8).forEach((s, i) => {
    const relMs = Math.max(0, (s.start_epoch_ms || s.end_epoch_ms) - base)
    if (relMs < minMs || relMs > maxMs) return
    const cx = Math.round(elapsedToX(relMs))
    const color =
      s.action_type === 'event_triggered' || s.action_type === 'if_branch'
        ? '#7C3AED'
        : isFaultInjectionLog(s)
          ? '#EA580C'
          : '#2563EB'
    const shortAct =
      s.action_type === 'event_triggered'
        ? `⚡ ${s.step_id}`
        : s.action_type === 'if_branch'
          ? `⑂ ${s.step_id}`
          : `[${s.step_id}] ${shortMetricDisplayName(s.target_path || s.step_name)}`
    markers.push({
      cx,
      labelY: i % 2 === 0 ? PLOT_TOP - 4 : PLOT_TOP + 11,
      anchor: cx < PLOT_LEFT + 60 ? 'start' : cx > PLOT_RIGHT.value - 60 ? 'end' : 'middle',
      color,
      label: shortAct.slice(0, 14),
      tooltip: `${shortAct} @ +${(relMs / 1000).toFixed(2)}s`
    })
  })

  return markers
})

// ==================== CHRONOLOGICAL EXECUTION & ASSERTION EVENT STREAM ====================
interface FeedEntry {
  key: string
  stepId: string
  timestampMs: number
  relSecText: string
  stage: string
  tone: 'step' | 'event' | 'branch' | 'pass' | 'fail'
  badgeText: string
  extraTag?: string
  nodeLabel: string
  titleText: string
  detailText: string
}

function cleanHumanStepMessage(s: StepLogRecord): string {
  const raw = (s.message || '').trim()
  if (!raw) return ''
  // Strip any raw JSON dump if message happens to contain braces
  if (raw.startsWith('{') && raw.endsWith('}')) {
    return s.ok ? '指令已执行完成' : '指令执行异常'
  }
  const cleaned = sanitizeDisplayText(
    raw
      .replace(/^\[分支命中:\s*([^\]]+)\]\s*/, '命中「$1」分支：')
      .replace(/\/root\/([^/\s]+)\/[^\s=()]+/g, (_, node) => node)
  )
  const durStr =
    s.duration_ms > 0
      ? `（耗时 ${s.duration_ms >= 1000 ? (s.duration_ms / 1000).toFixed(2) + 's' : Math.round(s.duration_ms) + 'ms'}）`
      : ''
  return `${cleaned}${durStr}`
}

const mergedFeedEntries = computed<FeedEntry[]>(() => {
  const base = baseRunStartMs.value
  const list: FeedEntry[] = []

  // 1. Step Logs
  activeStepLogs.value.forEach((s, idx) => {
    const ts = s.end_epoch_ms || s.start_epoch_ms || 0
    const startTs = s.start_epoch_ms || ts
    const relSec = base > 0 && startTs >= base ? (startTs - base) / 1000 : 0

    let tone: FeedEntry['tone'] = 'step'
    let badgeText = '步骤完成'
    let extraTag: string | undefined

    if (s.action_type === 'event_triggered') {
      tone = 'event'
      badgeText = '⚡ 事件触发'
    } else if (s.action_type === 'if_branch') {
      tone = 'branch'
      badgeText = '⑂ 条件分支'
    } else if (!s.ok) {
      tone = 'fail'
      badgeText = '✗ 步骤异常'
    } else if (isFaultInjectionLog(s)) {
      extraTag = '故障扰动'
    }

    const nodeClean =
      s.node_name && s.node_name !== '中心控制端' && s.node_name !== '事件监听器'
        ? sanitizeDisplayText(s.node_name)
        : ''

    let titleText = ''
    if (s.action_type === 'event_triggered') {
      titleText = sanitizeDisplayText(s.step_name || `后台状态监听触发 (${s.step_id})`)
    } else if (s.action_type === 'if_branch') {
      titleText = sanitizeDisplayText(s.step_name.replace('->', ' → '))
    } else if (s.target_path) {
      titleText = shortMetricDisplayName(s.target_path)
    } else {
      titleText = sanitizeDisplayText((s.step_name || s.step_id).replace(/^调用:\s*/, ''))
    }

    list.push({
      key: `step-${s.step_id}-${s.action_type}-${idx}`,
      stepId: s.step_id,
      timestampMs: ts,
      relSecText: relSec.toFixed(1),
      stage: s.stage || '测试执行',
      tone,
      badgeText,
      extraTag,
      nodeLabel: nodeClean,
      titleText,
      detailText: cleanHumanStepMessage(s)
    })
  })

  // 2. Assertions
  activeAssertions.value.forEach((a, idx) => {
    const ts = a.timestamp_ms || 0
    const relSec = base > 0 && ts >= base ? (ts - base) / 1000 : 0
    const modeLabel =
      a.mode === 'within' ? '限时响应' : a.mode === 'hold' ? '持续保持' : '即时核查'
    const durText =
      a.elapsed_ms >= 1000
        ? `${(a.elapsed_ms / 1000).toFixed(2)}s`
        : `${Math.round(a.elapsed_ms || 0)}ms`

    list.push({
      key: `assert-${a.assertion_id}-${idx}`,
      stepId: a.assertion_id,
      timestampMs: ts,
      relSecText: relSec.toFixed(1),
      stage: a.stage || '测试执行',
      tone: a.passed ? 'pass' : 'fail',
      badgeText: a.passed ? '✓ 断言达标' : '✗ 断言违约',
      extraTag: modeLabel,
      nodeLabel: '',
      titleText: formatHumanAssertionExpression(a.expression || a.name),
      detailText: `${formatHumanAssertionDetail(a)} · 核查耗时 ${durText}`
    })
  })

  // 3. Dynamic Plan Revisions (WebSocket plan_revision_updated)
  activePlanRevisions.value.forEach((rev, idx) => {
    const ts = rev.timestamp_ms || base
    const relSec = base > 0 && ts >= base ? (ts - base) / 1000 : 0
    const detailParts: string[] = []
    if (rev.takeover_node) {
      const prefix = rev.target_param ? `${sanitizeDisplayText(rev.target_param)} → ` : '重绑定至 '
      detailParts.push(`角色映射更新: ${prefix}${sanitizeDisplayText(rev.takeover_node)}`)
    }
    if (rev.cancelled_shards && rev.cancelled_shards.length > 0) {
      detailParts.push(`在线撤回分片: ${rev.cancelled_shards.map(s => sanitizeDisplayText(s)).join('、')}`)
    }
    if (rev.pruned_items && rev.pruned_items.length > 0) {
      detailParts.push(`窗口不足裁撤可选扰动: ${rev.pruned_items.map(s => sanitizeDisplayText(s)).join('、')}`)
    }
    if (rev.reason) {
      detailParts.push(sanitizeDisplayText(rev.reason))
    }

    list.push({
      key: `plan-rev-${rev.plan_revision}-${rev.snapshot_seq}-${idx}`,
      stepId: `REV#${rev.plan_revision}`,
      timestampMs: ts,
      relSecText: relSec.toFixed(1),
      stage: '测试执行',
      tone: 'branch',
      badgeText: '↻ 动态计划修订',
      extraTag: `Snapshot #${rev.snapshot_seq}`,
      nodeLabel: rev.takeover_node ? sanitizeDisplayText(rev.takeover_node) : '',
      titleText: `计划版本升至 Rev #${rev.plan_revision}（映射快照 #${rev.snapshot_seq}）`,
      detailText: detailParts.join(' · ') || '活动约束子图已在线重算并顺延时间窗口'
    })
  })

  list.sort((a, b) =>
    newestFirst.value
      ? b.timestampMs - a.timestampMs
      : a.timestampMs - b.timestampMs
  )
  return list
})
</script>

<style scoped>
.collab-monitor-view {
  display: flex;
  flex-direction: column;
  height: 100%;
  min-height: 0;
  padding: 10px 12px;
  gap: 8px;
  background: var(--bg-primary);
  color: var(--text-primary);
  overflow: hidden;
}

/* ==================== DYNAMIC PLAN REVISION STRIP ==================== */
.dynamic-plan-revision-strip {
  display: flex;
  align-items: center;
  justify-content: space-between;
  flex-wrap: wrap;
  gap: 8px;
  padding: 6px 12px;
  background: #F8FAFC;
  border: 1px solid var(--border);
  border-left: 3.5px solid #3B82F6;
  border-radius: var(--radius);
  font-size: 11.5px;
  flex-shrink: 0;
}

.dynamic-plan-revision-strip.is-revised {
  background: #FFFBEB;
  border-color: #FCD34D;
  border-left-color: #D97706;
}

.dpr-left {
  display: flex;
  align-items: center;
  gap: 6px;
  flex-wrap: wrap;
}

.dpr-badge {
  padding: 1.5px 8px;
  border-radius: 10px;
  font-size: 11px;
  font-weight: 700;
  background: #EFF6FF;
  color: #1D4ED8;
  border: 1px solid #BFDBFE;
}

.dpr-badge.revised {
  background: #FEF3C7;
  color: #B45309;
  border-color: #F59E0B;
}

.dpr-ver-pill,
.dpr-snap-pill {
  padding: 1px 7px;
  border-radius: 4px;
  font-size: 11px;
  font-weight: 700;
  background: #FFFFFF;
  border: 1px solid #CBD5E1;
  color: #0F172A;
}

.dynamic-plan-revision-strip.is-revised .dpr-ver-pill {
  border-color: #F59E0B;
  color: #92400E;
}

.dynamic-plan-revision-strip.is-revised .dpr-snap-pill {
  border-color: #818CF8;
  background: #EEF2FF;
  color: #3730A3;
}

.dpr-tags {
  display: flex;
  align-items: center;
  flex-wrap: wrap;
  gap: 6px;
}

.dpr-chip {
  display: inline-flex;
  align-items: center;
  gap: 3px;
  padding: 1.5px 8px;
  border-radius: 4px;
  font-size: 11px;
  border: 1px solid #E2E8F0;
  background: #FFFFFF;
  color: var(--text-secondary);
}

.dpr-chip strong {
  color: var(--text-bright);
  font-weight: 700;
}

.dpr-chip.chip-rebind {
  background: #EEF2FF;
  border-color: #C7D2FE;
  color: #3730A3;
}

.dpr-chip.chip-rebind strong {
  color: #312E81;
}

.dpr-chip.chip-cancel {
  background: #EFF6FF;
  border-color: #BFDBFE;
  color: #1E40AF;
}

.dpr-chip.chip-cancel strong {
  color: #1D4ED8;
}

.dpr-chip.chip-pruned {
  background: #FEF3C7;
  border-color: #FCD34D;
  color: #92400E;
}

.dpr-chip.chip-pruned strong {
  color: #B45309;
}

.dpr-chip.chip-window {
  background: #F0FDF4;
  border-color: #86EFAC;
  color: #166534;
}

.dpr-chip.chip-window strong {
  color: #15803D;
}

/* ==================== TOP CONTROL BAR ==================== */
.monitor-control-bar {
  display: flex;
  align-items: center;
  justify-content: space-between;
  flex-wrap: wrap;
  gap: 10px;
  padding: 8px 14px;
  background: #FFFFFF;
  border: 1px solid var(--border);
  border-radius: var(--radius);
  box-shadow: var(--shadow-sm);
  flex-shrink: 0;
}

.ctrl-left {
  display: flex;
  align-items: center;
  flex-wrap: wrap;
  gap: 12px;
  min-width: 0;
}

.case-identity {
  display: flex;
  align-items: center;
  gap: 8px;
}

.run-state-dot {
  width: 9px;
  height: 9px;
  border-radius: 50%;
  background: #94A3B8;
  flex-shrink: 0;
}
.run-state-dot.running {
  background: #1D6FE2;
  box-shadow: 0 0 0 3px rgba(29, 111, 226, 0.18);
  animation: dotPulse 1.4s infinite ease-in-out;
}
.run-state-dot.paused {
  background: #D97706;
  box-shadow: 0 0 0 3px rgba(217, 119, 6, 0.2);
}
.run-state-dot.finished {
  background: #16A34A;
}

@keyframes dotPulse {
  0%, 100% { transform: scale(1); opacity: 1; }
  50% { transform: scale(1.18); opacity: 0.72; }
}

.case-title {
  font-size: 14px;
  font-weight: 700;
  color: var(--text-bright);
  max-width: 300px;
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: nowrap;
}

.batch-pill {
  padding: 1px 7px;
  font-size: 11px;
  color: var(--text-secondary);
  background: #F1F5F9;
  border: 1px solid var(--border);
  border-radius: 4px;
}

.preview-tag {
  padding: 1px 7px;
  font-size: 11px;
  font-weight: 600;
  color: #475569;
  background: #F8FAFC;
  border: 1px solid #CBD5E1;
  border-radius: 4px;
}

.elapsed-timer {
  display: inline-flex;
  align-items: center;
  gap: 5px;
  padding: 2px 9px;
  background: #F8FAFC;
  border: 1px solid var(--border);
  border-radius: 5px;
  font-size: 12px;
  color: var(--text-secondary);
}
.elapsed-timer.active {
  background: #EFF6FF;
  border-color: #BFDBFE;
  color: #1D4ED8;
}
.elapsed-timer strong {
  font-size: 13px;
  color: var(--text-bright);
}
.elapsed-timer.active strong {
  color: #1D4ED8;
}
.timer-lbl {
  font-size: 11px;
}

.exec-progress-box {
  display: inline-flex;
  align-items: center;
  gap: 8px;
  padding: 2px 10px;
  background: #F8FAFC;
  border: 1px solid var(--border);
  border-radius: 5px;
  font-size: 12px;
  color: var(--text-secondary);
}
.exec-progress-box.active {
  background: #F0F9FF;
  border-color: #BAE6FD;
  color: #1E3A8A;
}
.ep-text strong {
  color: var(--text-bright);
  font-size: 12.5px;
}
.exec-progress-box.active .ep-text strong {
  color: #1D4ED8;
}
.ep-track {
  width: 64px;
  height: 6px;
  border-radius: 999px;
  background: #E2E8F0;
  overflow: hidden;
  flex-shrink: 0;
}
.ep-fill {
  height: 100%;
  border-radius: 999px;
  background: #16A34A;
  transition: width 0.24s ease;
}
.ep-fill.is-running {
  background: linear-gradient(90deg, #1D6FE2 0%, #38BDF8 100%);
}
.ep-fill.is-fail {
  background: #DC2626;
}

.stage-capsules {
  display: flex;
  align-items: center;
  gap: 5px;
}

.stage-arrow {
  color: #94A3B8;
  font-size: 11px;
}

.stage-cap {
  display: inline-flex;
  align-items: center;
  gap: 5px;
  padding: 2px 9px;
  border-radius: 12px;
  font-size: 11.5px;
  font-weight: 600;
  background: #F8FAFC;
  border: 1px solid var(--border);
  color: var(--text-dim);
}
.stage-cap .cap-dot {
  width: 6px;
  height: 6px;
  border-radius: 50%;
  background: currentColor;
}
.stage-cap.st-running {
  background: #EFF6FF;
  border-color: #60A5FA;
  color: #1D4ED8;
}
.stage-cap.st-passed {
  background: #F0FDF4;
  border-color: #86EFAC;
  color: #15803D;
}
.stage-cap.st-failed {
  background: #FEF2F2;
  border-color: #FCA5A5;
  color: #DC2626;
}

.active-step-banner {
  display: flex;
  align-items: center;
  gap: 7px;
  font-size: 12px;
  min-width: 0;
}

.badge-paused {
  padding: 2px 7px;
  border-radius: 4px;
  background: #FEF3C7;
  border: 1px solid #F59E0B;
  color: #B45309;
  font-size: 11px;
  font-weight: 700;
  flex-shrink: 0;
}

.badge-running {
  padding: 2px 7px;
  border-radius: 4px;
  background: #EFF6FF;
  border: 1px solid #93C5FD;
  color: #1D4ED8;
  font-size: 11px;
  font-weight: 700;
  flex-shrink: 0;
}

.step-desc {
  color: var(--text-secondary);
  max-width: 240px;
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: nowrap;
}

.ctrl-right {
  display: flex;
  align-items: center;
  gap: 8px;
}

.ctrl-btn {
  padding: 5px 12px;
  border-radius: var(--radius);
  border: 1px solid var(--border-light);
  background: #FFFFFF;
  color: var(--text-primary);
  font-size: 12px;
  font-weight: 600;
  cursor: pointer;
  transition: all 0.14s ease;
}
.ctrl-btn:hover {
  background: var(--bg-hover);
  border-color: var(--accent);
}
.ctrl-btn.primary,
.ctrl-btn.primary-cta {
  background: #1D6FE2;
  border-color: #1D6FE2;
  color: #FFFFFF;
}
.ctrl-btn.primary:hover,
.ctrl-btn.primary-cta:hover {
  background: #1558B8;
}
.ctrl-btn.warn-primary {
  background: #D97706;
  border-color: #D97706;
  color: #FFFFFF;
}
.ctrl-btn.warn-primary:hover {
  background: #B45309;
}
.ctrl-btn.danger {
  background: #FEF2F2;
  border-color: #FCA5A5;
  color: #DC2626;
}
.ctrl-btn.danger:hover {
  background: #FEE2E2;
  border-color: #DC2626;
}

.verdict-pill-group {
  display: inline-flex;
  align-items: center;
  border-radius: 5px;
  overflow: hidden;
  border: 1px solid var(--border);
  font-size: 11.5px;
  font-weight: 700;
}
.v-cat {
  padding: 3px 8px;
  background: #F1F5F9;
  color: #475569;
}
.v-cat.cat-sys {
  background: #FEF3C7;
  color: #B45309;
}
.v-code {
  padding: 3px 9px;
}
.v-code.tone-pass {
  background: #DCFCE7;
  color: #15803D;
}
.v-code.tone-fail {
  background: #FEE2E2;
  color: #B91C1C;
}
.v-code.tone-late,
.v-code.tone-warn {
  background: #FFEDD5;
  color: #C2410C;
}
.v-code.tone-running {
  background: #DBEAFE;
  color: #1D4ED8;
}

/* ==================== EMPTY BANNER ==================== */
.empty-monitor-banner {
  flex: 1;
  display: flex;
  align-items: center;
  justify-content: center;
  padding: 24px;
}

.empty-card {
  max-width: 520px;
  padding: 32px 36px;
  background: #FFFFFF;
  border: 1px solid var(--border);
  border-radius: var(--radius-lg);
  box-shadow: var(--shadow-sm);
  text-align: center;
}
.empty-icon {
  font-size: 30px;
  margin-bottom: 10px;
}
.empty-card h3 {
  font-size: 16px;
  color: var(--text-bright);
  margin-bottom: 8px;
}
.empty-card p {
  font-size: 13px;
  line-height: 1.6;
  color: var(--text-secondary);
  margin-bottom: 18px;
}

/* ==================== WORKBENCH PANES ==================== */
.monitor-workbench {
  flex: 1;
  min-height: 0;
  display: flex;
  flex-direction: column;
  gap: 2px;
}

.upper-swimlane-card {
  min-height: 150px;
  display: flex;
  flex-direction: column;
  background: #FFFFFF;
  border: 1px solid var(--border);
  border-radius: var(--radius);
  box-shadow: var(--shadow-sm);
  overflow: hidden;
}

.lower-split-pane {
  flex: 1 1 0;
  min-height: 150px;
  min-width: 0;
  display: flex;
  gap: 2px;
}

@media (max-height: 780px) {
  .collab-monitor-view {
    overflow-y: auto;
  }
  .monitor-workbench {
    flex: 0 0 auto;
    overflow: visible;
  }
  .upper-swimlane-card {
    flex: 0 0 250px !important;
    height: 250px;
  }
  .lower-split-pane {
    flex: 0 0 300px;
    height: 300px;
  }
  .curve-canvas-wrap {
    min-height: 165px;
  }
}

@media (max-width: 900px) {
  .collab-monitor-view {
    overflow-y: auto;
  }
  .monitor-workbench {
    flex: 0 0 auto;
    overflow: visible;
  }
  .upper-swimlane-card {
    flex: 0 0 270px !important;
    height: 270px;
  }
  .lower-split-pane {
    flex-direction: column;
    flex: 0 0 auto;
    height: auto;
    gap: 8px;
  }
  .lower-split-pane :deep(.pane-splitter.is-vertical) {
    display: none;
  }
  .curve-monitor-card {
    flex: 0 0 290px !important;
    height: 290px;
    width: 100%;
  }
  .curve-canvas-wrap {
    min-height: 165px;
  }
  .event-stream-card {
    flex: 0 0 260px !important;
    height: 260px;
    width: 100%;
  }
}

.curve-monitor-card {
  min-width: 260px;
  display: flex;
  flex-direction: column;
  background: #FFFFFF;
  border: 1px solid var(--border);
  border-radius: var(--radius);
  box-shadow: var(--shadow-sm);
  overflow: hidden;
}

.event-stream-card {
  flex: 1 1 0;
  min-width: 220px;
  display: flex;
  flex-direction: column;
  background: #FFFFFF;
  border: 1px solid var(--border);
  border-radius: var(--radius);
  box-shadow: var(--shadow-sm);
  overflow: hidden;
}

.card-hdr {
  display: flex;
  align-items: center;
  justify-content: space-between;
  flex-wrap: wrap;
  gap: 8px;
  padding: 7px 12px;
  background: #FFFFFF;
  border-bottom: 1px solid var(--border);
  flex-shrink: 0;
}

.hdr-title-group {
  display: flex;
  align-items: center;
  gap: 10px;
  flex-wrap: wrap;
}
.hdr-title-group strong {
  font-size: 13px;
  color: var(--text-bright);
}
.hdr-sub {
  font-size: 11.5px;
  color: var(--text-dim);
}

.selected-step-chip {
  display: inline-flex;
  align-items: center;
  gap: 5px;
  padding: 1px 8px;
  background: #EFF6FF;
  border: 1px solid #BFDBFE;
  border-radius: 12px;
  font-size: 11px;
  color: #1D4ED8;
}
.chip-time {
  font-size: 10.5px;
  color: #2563EB;
}
.chip-clear {
  border: none;
  background: transparent;
  color: #1D4ED8;
  font-size: 13px;
  cursor: pointer;
  line-height: 1;
}

.swimlane-body {
  flex: 1;
  min-height: 0;
  padding: 6px 8px;
  display: flex;
  flex-direction: column;
}
.swimlane-body :deep(.swimlane-timeline-wrap) {
  border: none;
}

/* ==================== CURVE CONTROLS & LIVE-RUN-CARD ==================== */
.live-run-card {
  display: inline-flex;
  align-items: center;
  gap: 6px;
  padding: 2px 9px;
  border-radius: 12px;
  font-size: 11.5px;
  background: #F8FAFC;
  border: 1px solid var(--border);
  color: var(--text-secondary);
}
.live-run-card.active {
  background: #F0F9FF;
  border-color: #BAE6FD;
  color: #1D4ED8;
}
.live-run-card.running {
  background: #EFF6FF;
  border-color: #93C5FD;
  color: #1D4ED8;
}

.live-dot {
  width: 7px;
  height: 7px;
  border-radius: 50%;
  background: #16A34A;
}
.live-dot.pulse {
  background: #1D6FE2;
  animation: dotPulse 1.3s infinite ease-in-out;
}
.lrc-count {
  font-weight: 700;
}
.lrc-sep {
  color: #94A3B8;
}

.curve-toolbar {
  display: flex;
  align-items: center;
  flex-wrap: wrap;
  gap: 6px;
}

.annot-toggle {
  display: inline-flex;
  align-items: center;
  gap: 4px;
  font-size: 11.5px;
  color: var(--text-secondary);
  cursor: pointer;
  margin-right: 2px;
}

.seg-group {
  display: inline-flex;
  background: #F1F5F9;
  border: 1px solid var(--border);
  border-radius: 5px;
  padding: 1px;
}

.seg-btn {
  padding: 2px 8px;
  border: none;
  background: transparent;
  color: var(--text-secondary);
  font-size: 11px;
  font-weight: 600;
  border-radius: 4px;
  cursor: pointer;
}
.seg-btn:hover {
  color: var(--text-bright);
}
.seg-btn.active {
  background: #FFFFFF;
  color: var(--accent);
  box-shadow: 0 1px 2px rgba(15, 23, 42, 0.06);
}

.series-selector-bar {
  display: flex;
  align-items: center;
  gap: 6px;
  padding: 5px 10px;
  background: #F8FAFC;
  border-bottom: 1px solid var(--border);
  flex-shrink: 0;
}

.smart-reset-btn {
  padding: 2px 8px;
  border-radius: 4px;
  border: 1px solid #BFDBFE;
  background: #EFF6FF;
  color: #1D4ED8;
  font-size: 11px;
  font-weight: 600;
  cursor: pointer;
  flex-shrink: 0;
}
.smart-reset-btn:hover {
  background: #DBEAFE;
}

.series-pills-scroll {
  display: flex;
  align-items: center;
  flex-wrap: wrap;
  gap: 5px;
  max-height: 54px;
  overflow-y: auto;
}

.series-pill {
  display: inline-flex;
  align-items: center;
  gap: 4px;
  padding: 1.5px 7px;
  border-radius: 4px;
  border: 1px solid var(--border);
  background: #FFFFFF;
  font-size: 11px;
  color: var(--text-secondary);
  cursor: pointer;
  user-select: none;
}
.series-pill.checked {
  background: #F8FAFC;
  color: var(--text-bright);
  font-weight: 600;
}
.series-pill.derived {
  background: #FFFBEB;
}
.series-pill input {
  margin: 0;
  width: 12px;
  height: 12px;
}
.sp-dot {
  width: 7px;
  height: 7px;
  border-radius: 50%;
  flex-shrink: 0;
}
.sp-label em {
  font-style: normal;
  color: var(--text-dim);
  font-weight: 400;
}

.axis-pill {
  padding: 0 5px;
  border-radius: 3px;
  font-size: 10px;
  font-weight: 700;
  cursor: pointer;
}
.axis-pill.ax-left {
  background: #EFF6FF;
  color: #1D4ED8;
  border: 1px solid #BFDBFE;
}
.axis-pill.ax-right {
  background: #FEF3C7;
  color: #B45309;
  border: 1px solid #FDE68A;
}

.curve-canvas-wrap {
  position: relative;
  flex: 1;
  min-height: 0;
  padding: 4px 8px 6px;
  display: flex;
  align-items: center;
  justify-content: center;
  background: #FFFFFF;
}

.early-sample-pill {
  position: absolute;
  top: 8px;
  right: 14px;
  z-index: 15;
  display: inline-flex;
  align-items: center;
  gap: 6px;
  padding: 3px 10px;
  border-radius: 12px;
  background: rgba(239, 246, 255, 0.94);
  border: 1px solid #93C5FD;
  color: #1D4ED8;
  font-size: 11px;
  font-weight: 600;
  box-shadow: 0 1px 4px rgba(15, 23, 42, 0.06);
  pointer-events: none;
}

.esp-dot {
  width: 6px;
  height: 6px;
  border-radius: 50%;
  background: #1D6FE2;
  animation: dotPulse 1.2s infinite ease-in-out;
}

.curve-crosshair-card {
  position: absolute;
  z-index: 24;
  min-width: 215px;
  max-width: 270px;
  padding: 8px 11px;
  background: rgba(255, 255, 255, 0.96);
  backdrop-filter: blur(10px);
  border: 1px solid rgba(15, 23, 42, 0.10);
  border-radius: 8px;
  box-shadow: 0 6px 20px -4px rgba(15, 23, 42, 0.12);
  pointer-events: none;
  font-size: 11px;
  color: var(--text-primary);
}

.ch-hdr {
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 8px;
  padding-bottom: 4px;
  margin-bottom: 4px;
  border-bottom: 1px solid #E2E8F0;
}

.ch-time {
  font-weight: 700;
  font-size: 11.5px;
  color: #0F172A;
}

.ch-sub {
  font-size: 10px;
  color: #64748B;
}

.ch-row {
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 8px;
  padding: 1.5px 0;
}

.ch-left {
  display: inline-flex;
  align-items: center;
  gap: 5px;
  min-width: 0;
}

.ch-dot {
  width: 7px;
  height: 7px;
  border-radius: 50%;
  flex-shrink: 0;
}

.ch-name {
  color: #334155;
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: nowrap;
}

.ch-val {
  color: #0F172A;
  font-weight: 700;
  flex-shrink: 0;
}

.curve-svg {
  width: 100%;
  height: 100%;
  max-height: 100%;
  display: block;
  cursor: crosshair;
}

.empty-curve-box,
.empty-feed-box {
  flex: 1;
  display: flex;
  align-items: center;
  justify-content: center;
  padding: 20px;
  font-size: 12.5px;
  color: var(--text-dim);
  background: #FAFBFC;
  text-align: center;
}

/* ==================== CHRONOLOGICAL EVENT STREAM ==================== */
.order-toggle-btn {
  padding: 2px 8px;
  border-radius: 4px;
  border: 1px solid var(--border);
  background: #F8FAFC;
  color: var(--text-secondary);
  font-size: 11px;
  cursor: pointer;
}
.order-toggle-btn:hover {
  border-color: var(--accent);
  color: var(--accent);
}

.feed-list {
  flex: 1;
  min-height: 0;
  overflow-y: auto;
  padding: 8px 10px;
  display: flex;
  flex-direction: column;
  gap: 6px;
  background: #FAFBFC;
}

.feed-item {
  padding: 8px 11px;
  background: #FFFFFF;
  border: 1px solid #E2E8F0;
  border-radius: 8px;
  cursor: pointer;
  transition: border-color 0.14s ease, background 0.14s ease, box-shadow 0.14s ease;
}
.feed-item:hover {
  background: #F8FAFC;
  border-color: #CBD5E1;
}
.feed-item.highlighted {
  background: #EFF6FF;
  border-color: #3B82F6;
  box-shadow: 0 0 0 1px rgba(59, 130, 246, 0.18);
}
.feed-item.fi-fail {
  border-color: #FECACA;
  background: #FEF2F2;
}

.fi-top {
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 6px;
  margin-bottom: 3px;
}

.fi-left-tags {
  display: flex;
  align-items: center;
  gap: 6px;
  flex-wrap: wrap;
}

.fi-time {
  font-size: 11px;
  font-weight: 700;
  color: var(--text-secondary);
}

.fi-badge {
  padding: 1px 6px;
  border-radius: 4px;
  font-size: 10.5px;
  font-weight: 700;
}
.fi-badge.fb-step {
  background: #EFF6FF;
  color: #1D4ED8;
}
.fi-badge.fb-event,
.fi-badge.fb-branch {
  background: #F5F3FF;
  color: #6D28D9;
}
.fi-badge.fb-pass {
  background: #DCFCE7;
  color: #15803D;
}
.fi-badge.fb-fail {
  background: #FEE2E2;
  color: #B91C1C;
}

.fi-subtag {
  padding: 0 5px;
  border-radius: 3px;
  font-size: 10px;
  font-weight: 600;
  background: #FFF7ED;
  color: #C2410C;
  border: 1px solid #FED7AA;
}

.fi-stage {
  font-size: 10.5px;
  color: var(--text-dim);
}

.fi-title {
  font-size: 12px;
  font-weight: 600;
  color: var(--text-bright);
  line-height: 1.4;
  word-break: break-word;
}

.fi-step-id {
  color: var(--accent);
  margin-right: 4px;
}

.fi-node {
  color: #334155;
}

.fi-detail {
  margin-top: 2px;
  font-size: 11.2px;
  color: var(--text-secondary);
  line-height: 1.4;
  word-break: break-word;
}

/* === V3 Visual Polish === */
.mon-card,
.monitor-panel,
.stage-card {
  border-radius: 10px;
  border-color: var(--border, #E2E8F0);
  box-shadow: var(--shadow-xs);
}
</style>
