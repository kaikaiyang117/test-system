<template>
  <div class="editor-view" tabindex="-1" @keydown="onEditorKeyDown">
    <!-- Minimalist Single-Row Editor Toolbar -->
    <div class="editor-toolbar">
      <div class="tb-group">
        <div class="mode-seg-group">
          <button
            type="button"
            class="mode-seg-btn"
            :class="{ active: centerViewMode === 'flowchart' }"
            @click="switchCenterMode('flowchart')"
          >
            流程图
          </button>
          <button
            type="button"
            class="mode-seg-btn"
            :class="{ active: centerViewMode === 'precheck' }"
            @click="switchCenterMode('precheck')"
          >
            时序预览
          </button>
          <button
            type="button"
            class="mode-seg-btn"
            :class="{ active: centerViewMode === 'runtime', 'has-live': Boolean(store.activeRun.running) }"
            @click="switchCenterMode('runtime')"
          >
            <span v-if="store.activeRun.running" class="live-micro-dot"></span>
            实时运行
          </button>
        </div>

        <span class="tb-divider"></span>

        <button type="button" class="ed-ghost-btn" @click="openAddEndModal">+ 步骤</button>
        <button type="button" class="ed-ghost-btn" @click="openAddWatcherModal">+ 触发器</button>
      </div>

      <div class="tb-group">
        <button
          type="button"
          class="ed-ghost-btn"
          @click="handleSave"
          title="保存修改 (Ctrl+S)"
        >
          <span v-if="store.editorDirty" class="save-dirty-dot"></span>
          <span>保存</span>
        </button>

        <div ref="saveAsWrapRef" class="save-as-wrap">
          <button
            type="button"
            class="ed-ghost-btn"
            :class="{ active: showSaveAsPopover }"
            @click="showSaveAsPopover = !showSaveAsPopover"
            title="更多脚本操作"
          >
            更多 ▾
          </button>
          <div v-if="showSaveAsPopover" class="more-menu-popover">
            <button
              type="button"
              class="mm-item"
              @click="store.syncFlowToDsl(); showSaveAsPopover = false"
            >
              按流程图格式化脚本
            </button>
            <div class="mm-saveas">
              <input
                v-model="saveAsId"
                class="tb-input"
                placeholder="另存为新文件名"
                @keydown.enter.prevent="handleSaveAsConfirm"
              />
              <button type="button" class="ed-btn primary-mini" @click="handleSaveAsConfirm">另存</button>
            </div>
          </div>
        </div>

        <span class="tb-divider"></span>

        <!-- VS Code Style Minimalist Layout Toggle Icons -->
        <div class="layout-icon-group" role="group" aria-label="面板显示切换">
          <button
            type="button"
            class="layout-icon-btn"
            :class="{ active: showLeftLibrary }"
            @click="showLeftLibrary = !showLeftLibrary"
            title="切换左侧边栏"
          >
            <svg viewBox="0 0 16 16" width="14" height="14" fill="none" stroke="currentColor" stroke-width="1.4">
              <rect x="1.5" y="2" width="13" height="12" rx="1.5" />
              <line x1="5.5" y1="2" x2="5.5" y2="14" />
            </svg>
          </button>
          <button
            type="button"
            class="layout-icon-btn"
            :class="{ active: !diagCollapsed }"
            @click="diagCollapsed = !diagCollapsed"
            title="切换底部面板"
          >
            <svg viewBox="0 0 16 16" width="14" height="14" fill="none" stroke="currentColor" stroke-width="1.4">
              <rect x="1.5" y="2" width="13" height="12" rx="1.5" />
              <line x1="1.5" y1="10.2" x2="14.5" y2="10.2" />
            </svg>
          </button>
          <button
            type="button"
            class="layout-icon-btn"
            :class="{ active: showScriptPane }"
            @click="showScriptPane = !showScriptPane"
            title="切换右侧脚本编辑器"
          >
            <svg viewBox="0 0 16 16" width="14" height="14" fill="none" stroke="currentColor" stroke-width="1.4">
              <rect x="1.5" y="2" width="13" height="12" rx="1.5" />
              <line x1="10.5" y1="2" x2="10.5" y2="14" />
            </svg>
          </button>
        </div>
      </div>
    </div>

    <!-- Active Session Strip (hidden when already in runtime mode) -->
    <div v-if="store.activeRun.running && centerViewMode !== 'runtime'" class="session-recovery-strip">
      <div class="srs-left">
        <span class="srs-dot"></span>
        <span class="srs-text">
          当前中心控制端存在未结束的测试会话（<strong>{{ activeSessionCaseLabel }}</strong> · {{ activeSessionStageLabel }}）
        </span>
      </div>
      <div class="srs-actions">
        <button class="srs-btn takeover" @click="takeoverActiveSession">
          进入监控台接管 →
        </button>
        <button
          class="srs-btn terminate"
          :disabled="terminatingSession"
          @click="terminateAndUnlockSession"
        >
          {{ terminatingSession ? '正在终止并清理...' : '终止该会话并解锁运行' }}
        </button>
      </div>
    </div>

    <!-- Prominent Run-Failure / Precheck Error Callout Banner -->
    <div v-if="runErrorBanner" class="run-error-banner" role="alert">
      <div class="reb-left">
        <span class="reb-badge">无法启动测试</span>
        <span class="reb-msg">{{ runErrorBanner }}</span>
      </div>
      <div class="reb-actions">
        <button
          v-if="firstErrorDiagnostic"
          class="reb-jump-btn"
          @click="jumpToDiagnostic(firstErrorDiagnostic)"
        >
          定位第 {{ firstErrorDiagnostic.line }} 行错误
        </button>
        <button class="reb-close-btn" title="关闭错误提示条" @click="runErrorBanner = ''">
          ✕
        </button>
      </div>
    </div>

    <!-- Three-Column Business Orchestration & Precheck Workbench -->
    <div ref="workbenchRef" class="editor-workbench">
      <!-- Left Column (Resizable): Testcase Library & Scenario Parameters -->
      <aside
        v-show="showLeftLibrary"
        class="left-library-pane"
        :style="{ width: effectiveLeftPaneWidth + 'px' }"
      >
        <!-- Upper Section: Clean Testcase List -->
        <div class="lib-section">
          <div class="sec-hdr">
            <strong>测试用例</strong>
            <span class="sec-count">{{ store.testcaseList.length }}</span>
          </div>

          <div class="case-card-list">
            <div
              v-for="tc in store.testcaseList"
              :key="'card-' + tc.id"
              class="case-flat-row"
              role="button"
              tabindex="0"
              :class="{ active: selectedId === tc.id }"
              :title="resolveCaseFriendlyTitle(tc.id) + ' (' + tc.id + ')'"
              @click="selectCaseById(tc.id)"
              @keydown.enter.prevent="selectCaseById(tc.id)"
              @keydown.space.prevent="selectCaseById(tc.id)"
            >
              <span class="cfr-title">{{ resolveCaseParts(tc.id).title }}</span>
            </div>
          </div>
        </div>

        <PaneSplitter
          direction="horizontal"
          title="上下拖拽调节测试用例库与场景参数区的高度比例（双击恢复默认）"
          @drag-start="onParamSplitStart"
          @drag-move="onParamSplitMove"
          @reset="resetParamPaneHeight"
        />

        <!-- Lower Section: Visual Role Node Binder (role) & Scenario Threshold Parameters (param) -->
        <div class="param-section" :style="{ height: effectiveParamPaneHeight + 'px' }">
          <div class="sec-hdr">
            <strong>运行参数</strong>
            <div class="param-hdr-actions">
              <button
                v-if="isParametersModified"
                class="mini-btn reset-param-btn"
                title="将角色与参数恢复为用例默认值"
                @click="resetScenarioParameters"
              >
                复位
              </button>
              <button class="mini-btn" @click="addRoleBinding" title="新增参测受控节点角色绑定 (role)">
                + 角色
              </button>
              <button class="mini-btn" @click="addScenarioParameter" title="新增场景阈值或时长参数 (param)">
                + 参数
              </button>
            </div>
          </div>

          <div v-if="paramDrafts.length > 0" class="param-list">
            <!-- Group 1: Visual Role -> Managed Node Bindings -->
            <template v-for="(pm, pIdx) in paramDrafts" :key="'role-' + pIdx">
              <div v-if="isRoleDraftItem(pm)" class="role-bind-card">
                <div class="rbc-top">
                  <span class="role-tag-pill">角色</span>
                  <input
                    v-model.trim="pm.name"
                    class="role-name-inp mono"
                    placeholder="ROLE_NAME"
                    @change="commitScenarioParameters"
                  />
                  <button
                    type="button"
                    class="role-mode-btn"
                    @click="toggleRoleMultiMode(pIdx)"
                    :title="isArrayRoleDraft(pm) ? '切换为单节点角色绑定' : '切换为多节点集合角色绑定 (for NODE in ...)'"
                  >
                    {{ isArrayRoleDraft(pm) ? '多节点组' : '单节点' }}
                  </button>
                  <button class="param-del-btn" title="删除角色" @click="removeScenarioParameter(pIdx)">✕</button>
                </div>

                <!-- Multi-node chip selector -->
                <div v-if="isArrayRoleDraft(pm)" class="role-node-chips">
                  <button
                    v-for="nd in store.nodes"
                    :key="pm.name + '-' + nd.name"
                    type="button"
                    class="rnc-chip"
                    :class="{ selected: roleArrayIncludes(pm, nd.name), offline: !nd.online }"
                    @click="toggleNodeInRoleArray(pIdx, nd.name)"
                  >
                    <span>{{ nd.online ? '●' : '○' }}</span>
                    <span>{{ nd.name }}</span>
                  </button>
                </div>

                <!-- Single-node dropdown selector -->
                <select
                  v-else
                  class="role-node-select"
                  :value="pm.rawValue"
                  @change="onSingleRoleNodeChange(pIdx, ($event.target as HTMLSelectElement).value)"
                >
                  <option v-if="pm.rawValue && !store.knownNodeNames.includes(pm.rawValue)" :value="pm.rawValue">
                    ⚠ {{ pm.rawValue }} (当前集群未注册)
                  </option>
                  <option v-for="nd in store.nodes" :key="nd.name" :value="nd.name">
                    {{ nd.online ? '●' : '○' }} {{ nd.name }} ({{ nd.category_label || nd.type }})
                  </option>
                </select>
              </div>
            </template>

            <!-- Group 2: Scalar / Duration Threshold Parameters -->
            <template v-for="(pm, pIdx) in paramDrafts" :key="'pm-' + pIdx">
              <div v-if="!isRoleDraftItem(pm)" class="param-item-wrap">
                <div class="param-row">
                  <input
                    v-model.trim="pm.name"
                    class="param-key-inp"
                    :class="{ 'is-invalid': Boolean(validateParamName(pm.name, pIdx)) }"
                    placeholder="参数名"
                    @change="commitScenarioParameters"
                  />
                  <input
                    v-model="pm.rawValue"
                    class="param-val-inp"
                    :class="{ 'is-invalid': Boolean(validateParamValue(pm.name, pm.rawValue)) }"
                    placeholder="参数值"
                    @change="commitScenarioParameters"
                  />
                  <button class="param-del-btn" title="删除该参数" @click="removeScenarioParameter(pIdx)">✕</button>
                </div>
                <div v-if="rowValidationError(pm, pIdx)" class="param-err-tip">
                  {{ rowValidationError(pm, pIdx) }}
                </div>
              </div>
            </template>
          </div>
          <div v-else class="param-empty">
            点击「+ 角色」可视化绑定参测节点，或点击「+ 参数」声明阈值常量并通过 <code>${名称}</code> 引用。
          </div>
        </div>
      </aside>

      <PaneSplitter
        v-show="showLeftLibrary"
        class="left-pane-splitter"
        direction="vertical"
        title="左右拖拽调节用例参数栏宽度（双击恢复默认宽度）"
        @drag-start="onLeftSplitStart"
        @drag-move="onLeftSplitMove"
        @reset="resetLeftPaneWidth"
      />

      <!-- Center Column: Main Visual Canvas (Flowchart Orchestration OR Cross-Node Plan Precheck) -->
      <section class="flow-pane">
        <!-- Mode A: Visual Flowchart Orchestration -->
        <template v-if="centerViewMode === 'flowchart'">
          <!-- Contextual Node Action Strip (shown only when a node is selected) -->
          <div v-if="selectedNode" class="context-node-bar">
            <span class="cnb-id mono">[{{ selectedNode.id }}]</span>
            <span class="cnb-lbl">{{ sanitizeDisplayText(selectedNode.label) }}</span>
            <div class="cnb-actions">
              <button type="button" class="mini-btn" :disabled="!canEditSelected" @click="openEditSelectedModal">编辑</button>
              <button type="button" class="mini-btn" @click="openInsertAfterModal">插入下一步</button>
              <button type="button" class="mini-btn danger" :disabled="!canDeleteSelected" @click="deleteSelectedNode">删除</button>
              <button type="button" class="mini-btn ghost" @click="clearCanvasSelection">取消选择</button>
            </div>
          </div>

          <!-- Conditional Triggers Strip (hidden when 0 triggers exist so it never wastes canvas space!) -->
          <div v-if="eventWatchers.length > 0" class="watcher-strip">
            <div
              class="watcher-strip-hdr"
              role="button"
              tabindex="0"
              :aria-expanded="watchersExpanded"
              @click="watchersExpanded = !watchersExpanded"
            >
              <div class="ws-left">
                <span class="ws-caret">{{ watchersExpanded ? '▾' : '▸' }}</span>
                <span class="ws-title">条件触发器 ({{ eventWatchers.length }})</span>
              </div>
              <button type="button" class="mini-btn" @click.stop="openAddWatcherModal">+ 新增</button>
            </div>
            <div v-if="watchersExpanded" class="watcher-cards-row">
              <div
                v-for="(ew, wIdx) in eventWatchers"
                :key="ew.watcher_id || wIdx"
                class="watcher-card"
                :class="{ selected: selectedWatcherId === ew.watcher_id }"
                @click="onWatcherCardClick(ew)"
                @dblclick="openEditWatcherModal(wIdx)"
              >
                <span class="wc-id mono">[{{ ew.watcher_id }}]</span>
                <span class="wc-cond">{{ sanitizeDisplayText(ew.condition_text) }}</span>
              </div>
            </div>
          </div>

          <div
            ref="flowScrollEl"
            class="flow-canvas-viewport flow-scroll"
            :class="{
              'is-panning': isCanvasGrabbing,
              'is-space-pan': isSpacePressed && !isCanvasGrabbing,
              'is-dragging-node': Boolean(draggingNode)
            }"
            :style="canvasGridStyle"
            @pointerdown="onCanvasPointerDown"
            @mousedown="onCanvasMouseDown"
            @wheel.prevent="onCanvasWheel"
          >
            <svg
              ref="flowSvgEl"
              class="flow-svg"
              width="100%"
              height="100%"
              @pointerdown="onCanvasPointerDown"
              @mousedown="onCanvasMouseDown"
              @mousemove="onDragMove"
              @mouseup="onDragEnd"
            >
              <defs>
                <marker id="flowArrow" viewBox="0 0 10 10" refX="8.5" refY="5" markerWidth="6" markerHeight="6" orient="auto">
                  <path d="M 0 1.5 L 9 5 L 0 8.5 z" fill="#64748B" />
                </marker>
                <marker id="flowArrowTaken" viewBox="0 0 10 10" refX="8.5" refY="5" markerWidth="6.5" markerHeight="6.5" orient="auto">
                  <path d="M 0 1.5 L 9 5 L 0 8.5 z" fill="#16A34A" />
                </marker>
                <marker id="flowArrowSkipped" viewBox="0 0 10 10" refX="8.5" refY="5" markerWidth="5.5" markerHeight="5.5" orient="auto">
                  <path d="M 0 1.5 L 9 5 L 0 8.5 z" fill="#CBD5E1" />
                </marker>
              </defs>

              <g
                class="flow-canvas-stage"
                :transform="`translate(${canvasPanX}, ${canvasPanY}) scale(${canvasScale})`"
              >
                <!-- Directed Edges & Branch Labels ('满足' / '不满足') -->
                <g v-for="(e, idx) in renderedEdges" :key="'e-' + idx">
                  <path
                    :d="e.path"
                    fill="none"
                    :stroke="e.state === 'taken' ? '#16A34A' : e.state === 'skipped' ? '#CBD5E1' : '#64748B'"
                    :stroke-width="e.state === 'taken' ? 2.4 : 1.5"
                    :stroke-dasharray="e.state === 'skipped' ? '4,4' : 'none'"
                    :opacity="e.state === 'skipped' ? 0.65 : 0.95"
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
                  :data-node-id="fn.id"
                  :transform="`translate(${nodeDisplayX(fn)}, ${nodeDisplayY(fn)})`"
                  class="flow-node-g"
                  :class="{
                    'is-selected': selectedNodeId === fn.id,
                    'is-dimmed': nodeBranchState(fn) === 'skipped'
                  }"
                  @mousedown="onNodeMouseDown($event, fn)"
                  @click.stop="onNodeClick(fn)"
                  @dblclick.stop="onNodeDblClick(fn)"
                >
                  <title>{{ nodeTooltip(fn) }}</title>

                  <!-- Outer Selection Ring -->
                  <polygon
                    v-if="selectedNodeId === fn.id && fn.kind === 'condition'"
                    points="0,-40 136,0 0,40 -136,0"
                    fill="none"
                    stroke="#1D6FE2"
                    stroke-width="1.8"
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
                    stroke="#1D6FE2"
                    stroke-width="1.8"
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
                      @pointerdown.stop
                      @dblclick.stop
                      @click.stop="store.toggleBreakpoint(fn.id)"
                    >
                      <title>点击切换条件节点单步断点 ({{ fn.id }})</title>
                      <circle cx="-96" cy="0" r="11" fill="transparent" />
                      <circle
                        cx="-96"
                        cy="0"
                        r="5.8"
                        :fill="store.breakpoints.has(fn.id) ? '#DC2626' : '#F1F5F9'"
                        :stroke="store.breakpoints.has(fn.id) ? '#B91C1C' : '#94A3B8'"
                        stroke-width="1.3"
                      />
                    </g>
                    <text x="0" y="-9" text-anchor="middle" font-size="10.5" font-weight="700" fill="#B45309">
                      ◇ [{{ fn.id }}] {{ conditionDecisionBadge(fn.id) }}
                    </text>
                    <text x="0" y="9" text-anchor="middle" font-size="11" fill="#1E293B">
                      {{ fitNodeTextByPx(sanitizeDisplayText(fn.label), 188, 11) }}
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
                    <text x="0" y="4" text-anchor="middle" font-size="11" font-weight="600" fill="#334155">
                      ⑂ {{ fitNodeTextByPx(sanitizeDisplayText(fn.label), boxHalfW(fn) * 2 - 22, 11) }}
                    </text>
                  </template>

                  <!-- 3. Stage Header & Standard Action / Assertion / Fault / Wait Nodes -->
                  <template v-else>
                    <rect
                      :x="-boxHalfW(fn)"
                      :y="-boxHalfH(fn)"
                      :width="boxHalfW(fn) * 2"
                      :height="boxHalfH(fn) * 2"
                      :rx="fn.kind === 'stage_header' ? 14 : 6"
                      :fill="nodeFill(fn)"
                      :stroke="nodeStroke(fn)"
                      :stroke-width="nodeStrokeWidth(fn)"
                    />

                    <!-- Breakpoint toggle circle (for executable nodes) -->
                    <g
                      v-if="fn.kind !== 'stage_header'"
                      class="bp-toggle"
                      @mousedown.stop
                      @pointerdown.stop
                      @dblclick.stop
                      @click.stop="store.toggleBreakpoint(fn.id)"
                    >
                      <title>点击切换单步断点 ({{ fn.id }})</title>
                      <circle :cx="-boxHalfW(fn) + 13" cy="0" r="11" fill="transparent" />
                      <circle
                        :cx="-boxHalfW(fn) + 13"
                        cy="0"
                        r="5.8"
                        :fill="store.breakpoints.has(fn.id) ? '#DC2626' : '#F1F5F9'"
                        :stroke="store.breakpoints.has(fn.id) ? '#B91C1C' : '#94A3B8'"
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

                    <!-- Executable node WITH timing / extended observation badges -->
                    <template v-else-if="hasNodeTimingBadges(fn)">
                      <text :x="-boxHalfW(fn) + 26" y="-15" font-size="11" font-weight="700" fill="#1D6FE2">
                        {{ fitNodeTextByPx(`[${fn.id}] ${fn.node_name || ''}`, boxHalfW(fn) * 2 - 108, 11) }}
                      </text>
                      <text
                        :x="boxHalfW(fn) - 10"
                        y="-15"
                        text-anchor="end"
                        font-size="10"
                        font-weight="600"
                        :fill="kindBadgeColor(fn.kind)"
                      >
                        {{ kindLabel(fn.kind) }} · {{ stepExecStatusText(fn.id) }}
                      </text>
                      <text :x="-boxHalfW(fn) + 26" y="1" font-size="11.5" fill="#1E293B">
                        {{ fitNodeTextByPx(sanitizeDisplayText(fn.label), boxHalfW(fn) * 2 - 40, 11.5) }}
                      </text>
                      <g
                        v-for="pill in nodeTimingPills(fn)"
                        :key="pill.key"
                        :transform="`translate(${pill.x}, 9.5)`"
                      >
                        <rect
                          x="0"
                          y="0"
                          :width="pill.width"
                          height="16.5"
                          rx="4"
                          :fill="pill.fill"
                          :stroke="pill.stroke"
                          stroke-width="0.9"
                        />
                        <text
                          x="6"
                          y="11.8"
                          font-size="9.5"
                          font-weight="600"
                          :fill="pill.textColor"
                        >
                          {{ pill.text }}
                        </text>
                      </g>
                    </template>

                    <!-- Standard 2-line executable node -->
                    <template v-else>
                      <text :x="-boxHalfW(fn) + 26" y="-5" font-size="11" font-weight="700" fill="#1D6FE2">
                        {{ fitNodeTextByPx(`[${fn.id}] ${fn.node_name || ''}`, boxHalfW(fn) * 2 - 108, 11) }}
                      </text>
                      <text
                        :x="boxHalfW(fn) - 10"
                        y="-6"
                        text-anchor="end"
                        font-size="10"
                        font-weight="600"
                        :fill="kindBadgeColor(fn.kind)"
                      >
                        {{ kindLabel(fn.kind) }} · {{ stepExecStatusText(fn.id) }}
                      </text>
                      <text :x="-boxHalfW(fn) + 26" y="13" font-size="11.5" fill="#1E293B">
                        {{ fitNodeTextByPx(sanitizeDisplayText(fn.label), boxHalfW(fn) * 2 - 40, 11.5) }}
                      </text>
                    </template>
                  </template>
                </g>
              </g>
            </svg>

            <!-- Floating Bottom-Right Canvas Pan/Zoom Control Bar -->
            <div
              class="canvas-panzoom-toolbar"
              @mousedown.stop
              @pointerdown.stop
              @click.stop
              @dblclick.stop
            >
              <button
                type="button"
                class="pz-btn zoom-out"
                title="缩小画布 (Ctrl + 滚轮向下)"
                @click="zoomOutCanvas"
              >
                −
              </button>
              <button
                type="button"
                class="pz-btn zoom-pct"
                title="点击恢复 100% 缩放比例"
                @click="resetCanvasZoom100"
              >
                {{ Math.round(canvasScale * 100) }}%
              </button>
              <button
                type="button"
                class="pz-btn zoom-in"
                title="放大画布 (Ctrl + 滚轮向上)"
                @click="zoomInCanvas"
              >
                +
              </button>
              <span class="pz-divider"></span>
              <button
                type="button"
                class="pz-btn fit-view"
                title="自动缩放并居中以完整显示整张流程图"
                @click="fitCanvasToViewport"
              >
                适应视图
              </button>
              <button
                type="button"
                class="pz-btn reset-pan"
                title="水平居中并回到流程图顶部"
                @click="resetCanvasTopCenter"
              >
                居中复位
              </button>
            </div>
          </div>
        </template>

        <!-- Mode C: Live Runtime Timeline -->
        <template v-else-if="centerViewMode === 'runtime'">
          <div class="slim-precheck-bar">
            <div class="spb-items">
              <span class="spb-item">步骤进度 <strong>{{ runtimeStepProgressText }}</strong></span>
              <span class="spb-sep">·</span>
              <span class="spb-item">断言 <strong>{{ runtimeAssertionProgressText }}</strong></span>
              <template v-if="store.livePlanRevisions.length > 0">
                <span class="spb-sep">·</span>
                <span class="spb-item">动态调整 <strong>{{ store.livePlanRevisions.length }} 次</strong></span>
              </template>
            </div>
            <button type="button" class="mini-btn ghost" @click="switchCenterMode('flowchart')">切回流程图</button>
          </div>
          <div class="precheck-swimlane-wrap">
            <MultiNodeSwimlaneTimeline
              mode="runtime"
              :flow-graph="store.flowGraph"
              :step-logs="runtimeStepLogs"
              :assertions="runtimeAssertions"
              :active-run="store.activeRun"
              :run-summary="store.reportRunSummary"
              :duration-ms="runtimeDurationMs"
              :plan-revisions="store.livePlanRevisions"
              :selected-step-id="selectedNodeId"
              @select-step="onSwimlaneSelectStep"
              @select-step-detail="(d: any) => onSwimlaneSelectStep(d?.stepId || d)"
            />
          </div>
        </template>

        <!-- Mode B: Sleek Single-Line Readiness Strip + Plan Timeline -->
        <template v-else>
          <div class="slim-precheck-bar">
            <div class="spb-items">
              <span class="spb-item">
                <i class="spb-dot" :class="offlinePlannedNodes.length === 0 ? 'ok' : 'warn'"></i>
                节点在线 <strong>{{ onlinePlannedNodeCount }}/{{ plannedNodeNames.length }}</strong>
              </span>
              <span class="spb-sep">·</span>
              <span class="spb-item">
                <i class="spb-dot" :class="store.diagnostics.length === 0 ? 'ok' : 'err'"></i>
                {{ store.diagnostics.length === 0 ? '语法检查通过' : `${store.diagnostics.length} 项待修正` }}
              </span>
              <span class="spb-sep">·</span>
              <span class="spb-item">步骤 <strong>{{ executableStepCount }}</strong></span>
              <span class="spb-sep">·</span>
              <span class="spb-item">时间约束 <strong>{{ timeWindowConstraintCount }}</strong></span>
              <span class="spb-sep">·</span>
              <span class="spb-item">采样指标 <strong>{{ totalSampledPathsCount }}</strong></span>
            </div>
            <button
              v-if="selectedNode && canEditSelected"
              type="button"
              class="mini-btn"
              @click="openEditSelectedModal"
            >
              编辑 [{{ selectedNode.id }}]
            </button>
          </div>

          <!-- Embedded Multi-Node Swimlane Timeline (Plan Mode) -->
          <div class="precheck-swimlane-wrap">
            <MultiNodeSwimlaneTimeline
              mode="plan"
              :flow-graph="store.flowGraph"
              @select-step="onSwimlaneSelectStep"
            />
          </div>
        </template>
      </section>

      <PaneSplitter
        v-show="showScriptPane"
        class="script-pane-splitter"
        direction="vertical"
        title="左右拖拽自由调节测试脚本编辑器宽度比例（双击恢复默认宽度）"
        @drag-start="onScriptSplitStart"
        @drag-move="onScriptSplitMove"
        @reset="resetScriptPaneWidth"
      />

      <!-- Right Column: Clean .tdsl Script Editor -->
      <section
        class="script-pane"
        v-show="showScriptPane"
        :style="{ width: effectiveScriptPaneWidth + 'px' }"
      >
        <div class="pane-hdr calm-script-hdr">
          <strong class="calm-pane-title">脚本 (.tdsl)</strong>
          <div class="snippet-bar">
            <button type="button" class="ghost-mini-btn" @click="insertConditionTemplate">+ 分支</button>
            <button type="button" class="ghost-mini-btn" @click="insertAssertionTemplate">+ 断言</button>
            <button type="button" class="ghost-mini-btn" @click="insertFaultTemplate">+ 故障</button>
          </div>
        </div>

        <DslCodeEditor
          ref="dslEditorRef"
          v-model="store.dslText"
          :diagnostics="store.diagnostics"
          :suggestions="store.globalResourcePaths"
          :highlighted-line="highlightedScriptLine"
          :breakpoint-line-map="breakpointLineMap"
          :executing-line="activeExecutingLine"
          :paused-line="activePausedLine"
          @cursor-line="onScriptCursorLine"
          @toggle-breakpoint="onEditorToggleBreakpoint"
          @blur="flushAutoSyncNow"
        />
      </section>
    </div>

    <!-- Unified Full-Width Collapsible Bottom Multi-Tab Drawer (Diagnostics / STN / Live Curves / Step Stream) -->
    <PaneSplitter
      v-show="!diagCollapsed"
      direction="horizontal"
      title="上下拖拽调节上方编排画布与底部诊断/实时遥测面板的高度比例（双击恢复默认）"
      @drag-start="onDiagSplitStart"
      @drag-move="onDiagSplitMove"
      @reset="resetDiagPaneHeight"
    />

    <WorkbenchTelemetryDrawer
      v-model:collapsed="diagCollapsed"
      :height-px="effectiveDiagPaneHeight"
      :diagnostics="store.diagnostics"
      :stn-feasible="stnFeasible"
      :stn-solve-time-ms="stnSolveTimeMs"
      @jump-line="onDrawerJumpLine"
      @select-step="onSwimlaneSelectStep"
    />

    <!-- Interactive Node Edit / Insert Modal -->
    <StepEditModal
      :visible="modalVisible"
      :mode="modalMode"
      :target-node="modalTargetNode"
      :existing-ids="allUsedIds"
      :node-options="store.knownNodeNames"
      :path-suggestions="store.globalResourcePaths"
      :selected-tree-path="store.selectedTreePath"
      :stage-options="store.flowPhaseOrder"
      @close="modalVisible = false"
      @submit="handleModalSubmit"
    />

    <!-- Stage-level Background Event Trigger Add / Edit Modal -->
    <EventWatcherModal
      :visible="watcherModalVisible"
      :mode="watcherModalMode"
      :target-watcher="modalTargetWatcher"
      :existing-ids="allUsedIds"
      :node-options="store.knownNodeNames"
      :path-suggestions="store.globalResourcePaths"
      :selected-tree-path="store.selectedTreePath"
      :stage-options="store.flowPhaseOrder"
      @close="watcherModalVisible = false"
      @submit="handleWatcherModalSubmit"
    />
  </div>
</template>

<script setup lang="ts">
import { ref, computed, watch, nextTick, onMounted, onBeforeUnmount } from 'vue'
import { useTestPlatformStore } from '@/stores/testPlatform'
import type {
  FlowGraphNode,
  CompilerDiagnostic,
  EventWatcherSpec,
  EventWatcherActionSpec
} from '@/types/platform'
import {
  sanitizeDisplayText,
  formatConciseCaseTitle,
  extractCaseCodeAndTitle,
  pickDefaultNodeName,
  pickDefaultSuggestionPath,
  toShortDslGlobalPath,
  toNodeLocalDslPath
} from '@/utils/displayFormatters'
import { requestConfirm, pushToast } from '@/utils/uxFeedback'
import { cancelTestRun, sendDebugAction } from '@/services/centerApi'
import DslCodeEditor from '@/components/editor/DslCodeEditor.vue'
import StepEditModal from '@/components/editor/StepEditModal.vue'
import EventWatcherModal from '@/components/editor/EventWatcherModal.vue'
import WorkbenchTelemetryDrawer from '@/components/editor/WorkbenchTelemetryDrawer.vue'
import { previewStnPlan } from '@/services/centerApi'
import MultiNodeSwimlaneTimeline from '@/components/common/MultiNodeSwimlaneTimeline.vue'
import PaneSplitter from '@/components/common/PaneSplitter.vue'
import UiIcon from '@/components/common/UiIcon.vue'
import { clampSize, useElementSize, usePersistedPaneSize } from '@/utils/resizableLayout'
import { useDismissibleLayer } from '@/utils/useDismissibleLayer'

const store = useTestPlatformStore()
const selectedId = ref(store.currentTestcaseId)
const saveAsId = ref(store.currentTestcaseId)
const showSaveAsPopover = ref(false)
const saveAsWrapRef = ref<HTMLElement | null>(null)
const centerViewMode = ref<'flowchart' | 'precheck' | 'runtime'>(store.activeTab === 'monitor' || store.activeRun.running ? 'runtime' : 'flowchart')
const showLeftLibrary = ref(true)
const showScriptPane = ref(true)
const showResourceDrawer = ref(false)
const diagCollapsed = ref(false)
const workbenchRef = ref<HTMLElement | null>(null)

useDismissibleLayer(showSaveAsPopover, {
  onClose: () => {
    showSaveAsPopover.value = false
  },
  outsideContainerRef: saveAsWrapRef,
  restoreFocus: false
})

useDismissibleLayer(showResourceDrawer, {
  onClose: () => {
    showResourceDrawer.value = false
  },
  restoreFocus: true
})

// Resizable Pane States (Persisted in localStorage, dynamically clamped to live workbench viewport)
const { width: workbenchWidth, height: workbenchHeight } = useElementSize(workbenchRef, 1440, 780)

const {
  size: leftPaneWidth,
  setSize: setLeftPaneWidth,
  resetSize: resetLeftPaneWidth
} = usePersistedPaneSize('layout.step2.leftWidth', 252, 175, 520)

const {
  size: paramPaneHeight,
  setSize: setParamPaneHeight,
  resetSize: resetParamPaneHeight
} = usePersistedPaneSize('layout.step2.paramHeight', 235, 110, 540)

const {
  size: scriptPaneWidth,
  setSize: setScriptPaneWidth,
  resetSize: resetScriptPaneWidth
} = usePersistedPaneSize('layout.step2.scriptWidth', 445, 260, 1300)

const {
  size: diagPaneHeight,
  setSize: setDiagPaneHeight,
  resetSize: resetDiagPaneHeight
} = usePersistedPaneSize('layout.step2.diagHeight', 185, 90, 420)

const {
  size: drawerPaneWidth,
  setSize: setDrawerPaneWidth,
  resetSize: resetDrawerPaneWidth
} = usePersistedPaneSize('layout.step2.drawerWidth', 385, 260, 760)

const effectiveLeftPaneWidth = computed(() =>
  clampSize(
    leftPaneWidth.value,
    175,
    Math.max(175, Math.min(520, Math.round(workbenchWidth.value * 0.28)))
  )
)

const effectiveScriptPaneWidth = computed(() => {
  const usedLeft = showLeftLibrary.value ? effectiveLeftPaneWidth.value : 0
  const minCenterReserve = workbenchWidth.value >= 1280 ? 320 : 250
  const maxAllowed = Math.max(250, Math.min(1300, workbenchWidth.value - usedLeft - minCenterReserve))
  return clampSize(scriptPaneWidth.value, 250, maxAllowed)
})

const effectiveParamPaneHeight = computed(() =>
  clampSize(
    paramPaneHeight.value,
    105,
    Math.max(115, Math.min(540, Math.round(workbenchHeight.value * 0.46)))
  )
)

const effectiveDiagPaneHeight = computed(() =>
  clampSize(
    diagPaneHeight.value,
    58,
    Math.max(64, Math.min(360, Math.round(workbenchHeight.value * 0.36)))
  )
)

const effectiveDrawerPaneWidth = computed(() =>
  clampSize(
    drawerPaneWidth.value,
    260,
    Math.max(260, Math.min(760, Math.round(workbenchWidth.value * 0.72)))
  )
)

let leftSplitOrigin = 252
function onLeftSplitStart() {
  leftSplitOrigin = effectiveLeftPaneWidth.value
}
function onLeftSplitMove(offsetPx: number) {
  const totalW = workbenchRef.value?.clientWidth || workbenchWidth.value || 1400
  const usedRight = showScriptPane.value ? effectiveScriptPaneWidth.value : 0
  const maxAllowed = Math.max(180, Math.min(Math.round(totalW * 0.32), totalW - usedRight - 240))
  setLeftPaneWidth(leftSplitOrigin + offsetPx, maxAllowed)
}

let paramSplitOrigin = 235
function onParamSplitStart() {
  paramSplitOrigin = effectiveParamPaneHeight.value
}
function onParamSplitMove(offsetPx: number) {
  const totalH = workbenchRef.value?.clientHeight || workbenchHeight.value || 760
  setParamPaneHeight(paramSplitOrigin - offsetPx, Math.max(120, Math.round(totalH * 0.48)))
}

let scriptSplitOrigin = 445
function onScriptSplitStart() {
  scriptSplitOrigin = effectiveScriptPaneWidth.value
}
function onScriptSplitMove(offsetPx: number) {
  const totalW = workbenchRef.value?.clientWidth || workbenchWidth.value || 1400
  const usedLeft = showLeftLibrary.value ? effectiveLeftPaneWidth.value : 0
  const maxAllowed = Math.max(260, totalW - usedLeft - 240)
  setScriptPaneWidth(scriptSplitOrigin - offsetPx, maxAllowed)
}

function applyScriptWidthPreset(preset: 'standard' | 'wide' | 'max') {
  const totalW = workbenchRef.value?.clientWidth || workbenchWidth.value || 1440
  const usedLeft = showLeftLibrary.value ? effectiveLeftPaneWidth.value : 0
  const maxAllowed = Math.max(280, totalW - usedLeft - 240)
  if (preset === 'standard') {
    setScriptPaneWidth(445, maxAllowed)
  } else if (preset === 'wide') {
    setScriptPaneWidth(Math.round(totalW * 0.52), maxAllowed)
  } else {
    setScriptPaneWidth(Math.round(totalW * 0.68), maxAllowed)
  }
}

let diagSplitOrigin = 112
function onDiagSplitStart() {
  diagSplitOrigin = effectiveDiagPaneHeight.value
}
function onDiagSplitMove(offsetPx: number) {
  const totalH = workbenchRef.value?.clientHeight || workbenchHeight.value || 760
  setDiagPaneHeight(diagSplitOrigin - offsetPx, Math.max(90, Math.round(totalH * 0.4)))
}

let drawerSplitOrigin = 385
function onDrawerSplitStart() {
  drawerSplitOrigin = effectiveDrawerPaneWidth.value
}
function onDrawerSplitMove(offsetPx: number) {
  const totalW = workbenchRef.value?.clientWidth || workbenchWidth.value || 1400
  setDrawerPaneWidth(drawerSplitOrigin - offsetPx, Math.max(280, Math.round(totalW * 0.72)))
}

const flowScrollEl = ref<HTMLElement | null>(null)
const flowSvgEl = ref<SVGSVGElement | null>(null)
const dslEditorRef = ref<InstanceType<typeof DslCodeEditor> | null>(null)

// Canvas node selection, script line highlight & StepEditModal state
const selectedNodeId = ref<string>('')
const selectedWatcherId = ref<string>('')
const highlightedScriptLine = ref<number>(0)
const runErrorBanner = ref<string>('')
const terminatingSession = ref<boolean>(false)
const modalVisible = ref(false)
const modalMode = ref<'edit' | 'insert_after' | 'add'>('add')
const modalTargetNode = ref<FlowGraphNode | null>(null)

// Background event triggers strip & modal state
const watchersExpanded = ref(true)
const watcherModalVisible = ref(false)
const watcherModalMode = ref<'add' | 'edit'>('add')
const editingWatcherIndex = ref<number>(-1)
const modalTargetWatcher = ref<EventWatcherSpec | null>(null)

// Editable Scenario Parameter Drafts synced with store.flowGraph.parameters
interface ParamDraftItem {
  name: string
  rawValue: string
  kind?: string
  rawDuration?: string
}
const paramDrafts = ref<ParamDraftItem[]>([])
const loadedParametersSnapshot = ref<ParamDraftItem[]>([])
let snapshotCapturedForCase = ''

const PARAM_IDENT_RE = /^[A-Za-z_][A-Za-z0-9_]*$/
const NUMERIC_PARAM_SUFFIX_RE = /(?:_MS|_RATE|_M|_SEC|_COUNT)$/i

function formatParamValueToDraft(val: any, rawDuration?: string): string {
  if (rawDuration && typeof rawDuration === 'string' && rawDuration.trim()) {
    return rawDuration.trim()
  }
  if (val === undefined || val === null) return ''
  if (Array.isArray(val)) return JSON.stringify(val)
  return String(val)
}

function cloneParamDraftsFromSpec(
  params?: Array<{ name: string; value: any; kind?: string; raw_duration?: string }>
): ParamDraftItem[] {
  const list = Array.isArray(params) ? params : []
  return list.map(p => ({
    name: String(p?.name || ''),
    rawValue: formatParamValueToDraft(p?.value, p?.raw_duration),
    ...(p?.kind ? { kind: p.kind } : {}),
    ...(p?.raw_duration ? { rawDuration: p.raw_duration } : {})
  }))
}

function extractParamsFromDslText(dsl: string): ParamDraftItem[] {
  if (!dsl) return []
  const out: ParamDraftItem[] = []
  const lines = dsl.split(/\r?\n/)
  for (const rawLine of lines) {
    const trimmed = rawLine.trim()
    if (!trimmed || trimmed.startsWith('#') || trimmed.startsWith('//') || trimmed.startsWith('--')) {
      continue
    }
    const m = trimmed.match(/^(param|role|参数)\s+([A-Za-z_][A-Za-z0-9_]*)\s*=\s*(.+?)\s*;?$/)
    if (m) {
      const kw = m[1]
      let valStr = m[3].trim()
      if ((valStr.startsWith('"') && valStr.endsWith('"')) || (valStr.startsWith("'") && valStr.endsWith("'"))) {
        valStr = valStr.slice(1, -1)
      }
      const isDur = /^\d+(?:\.\d+)?(?:ms|s)$/.test(valStr)
      out.push({
        name: m[2],
        rawValue: valStr,
        ...(kw === 'role' ? { kind: 'role' } : {}),
        ...(isDur ? { rawDuration: valStr } : {})
      })
    }
  }
  return out
}

function parseDraftParamValue(raw: string): any {
  const t = raw.trim()
  if (t === '') return ''
  if (t === 'true') return true
  if (t === 'false') return false
  if (t.startsWith('[') && t.endsWith(']')) {
    try {
      const arr = JSON.parse(t)
      if (Array.isArray(arr)) return arr
    } catch {
      // fall through
    }
  }
  const durMatch = t.match(/^(\d+(?:\.\d+)?)(ms|s)$/)
  if (durMatch) {
    const n = Number(durMatch[1])
    return Math.round(durMatch[2] === 's' ? n * 1000 : n)
  }
  if (/^-?\d+(\.\d+)?$/.test(t)) {
    const num = Number(t)
    if (Number.isFinite(num)) return num
  }
  if ((t.startsWith('"') && t.endsWith('"')) || (t.startsWith("'") && t.endsWith("'"))) {
    return t.slice(1, -1)
  }
  return t
}

function inferDraftValueTypeLabel(raw: string): string {
  const t = raw.trim()
  if (/^\d+(?:\.\d+)?(?:ms|s)$/.test(t)) return '时长型'
  const v = parseDraftParamValue(raw)
  if (Array.isArray(v)) return '节点列表'
  if (typeof v === 'number') return '数值型'
  if (typeof v === 'boolean') return '布尔型'
  return '字符串'
}

function validateParamName(name: string, rowIdx: number): string {
  const nm = (name || '').trim()
  if (!nm) return '参数名不能为空'
  if (!PARAM_IDENT_RE.test(nm)) {
    return '参数名须为合法标识符（字母或下划线开头，仅含字母、数字与下划线）'
  }
  for (let i = 0; i < paramDrafts.value.length; i++) {
    if (i !== rowIdx && (paramDrafts.value[i].name || '').trim() === nm) {
      return `参数名 "${nm}" 重复声明`
    }
  }
  return ''
}

function validateParamValue(name: string, rawValue: string): string {
  const nm = (name || '').trim()
  if (nm && NUMERIC_PARAM_SUFFIX_RE.test(nm)) {
    const t = String(rawValue ?? '').trim()
    if (
      !t ||
      (!/^-?\d+(\.\d+)?$/.test(t) && !/^\d+(\.\d+)?(ms|s)$/.test(t))
    ) {
      return `参数 ${nm} 带有数值量纲后缀，须填写合法数值或时长`
    }
  }
  return ''
}

function rowValidationError(pm: ParamDraftItem, rowIdx: number): string {
  return validateParamName(pm.name, rowIdx) || validateParamValue(pm.name, pm.rawValue)
}

function areParamDraftValuesEqual(aRaw: string, bRaw: string): boolean {
  const aTrim = (aRaw ?? '').trim()
  const bTrim = (bRaw ?? '').trim()
  if (aTrim === bTrim) return true
  const aParsed = parseDraftParamValue(aTrim)
  const bParsed = parseDraftParamValue(bTrim)
  if (typeof aParsed === 'number' && typeof bParsed === 'number') {
    return aParsed === bParsed
  }
  return false
}

const isParametersModified = computed(() => {
  const cur = paramDrafts.value
  const snap = loadedParametersSnapshot.value
  if (cur.length !== snap.length) return true
  for (let i = 0; i < cur.length; i++) {
    if ((cur[i].name || '').trim() !== (snap[i].name || '').trim()) return true
    if (!areParamDraftValuesEqual(cur[i].rawValue, snap[i].rawValue)) return true
  }
  return false
})

function refreshLoadedParametersSnapshot() {
  if (store.savedDslSnapshot) {
    loadedParametersSnapshot.value = extractParamsFromDslText(store.savedDslSnapshot)
  } else {
    loadedParametersSnapshot.value = cloneParamDraftsFromSpec(store.flowGraph.parameters)
  }
  snapshotCapturedForCase = store.currentTestcaseId
}

watch(
  () => store.savedDslSnapshot,
  () => {
    refreshLoadedParametersSnapshot()
  },
  { immediate: true }
)

watch(
  () => store.flowGraph.parameters,
  (params) => {
    paramDrafts.value = cloneParamDraftsFromSpec(params)
    if (snapshotCapturedForCase !== store.currentTestcaseId || (!store.editorDirty && !store.savedDslSnapshot)) {
      refreshLoadedParametersSnapshot()
    }
  },
  { immediate: true, deep: true }
)

async function commitScenarioParameters() {
  // Keep invalid drafts visible with inline red feedback instead of silently dropping rows
  for (let i = 0; i < paramDrafts.value.length; i++) {
    const err = rowValidationError(paramDrafts.value[i], i)
    if (err) return
  }
  const cleaned: Array<{ name: string; value: any; kind?: string; raw_duration?: string }> = []
  const seen = new Set<string>()
  for (const item of paramDrafts.value) {
    const nm = (item.name || '').trim()
    if (!nm || !PARAM_IDENT_RE.test(nm) || seen.has(nm)) continue
    seen.add(nm)
    const rawTrim = (item.rawValue || '').trim()
    const isDur = /^\d+(?:\.\d+)?(?:ms|s)$/.test(rawTrim)
    cleaned.push({
      name: nm,
      value: parseDraftParamValue(item.rawValue),
      ...(item.kind ? { kind: item.kind } : {}),
      ...(isDur ? { raw_duration: rawTrim } : {})
    })
  }
  store.flowGraph.parameters = cleaned
  await store.syncFlowToDsl()
}

async function resetScenarioParameters() {
  paramDrafts.value = loadedParametersSnapshot.value.map(item => ({
    name: item.name,
    rawValue: item.rawValue
  }))
  await commitScenarioParameters()
  pushToast({
    title: '已恢复默认场景参数',
    detail: `已重置为当前用例初始参数配置（共 ${paramDrafts.value.length} 项）`,
    tone: 'info'
  })
}

async function addScenarioParameter() {
  const used = new Set(paramDrafts.value.map(p => p.name.trim()))
  let idx = paramDrafts.value.length + 1
  let candidate = `PARAM_${idx}`
  while (used.has(candidate)) {
    idx++
    candidate = `PARAM_${idx}`
  }
  paramDrafts.value.push({
    name: candidate,
    rawValue: '1000'
  })
  await commitScenarioParameters()
}

async function removeScenarioParameter(index: number) {
  if (index < 0 || index >= paramDrafts.value.length) return
  paramDrafts.value.splice(index, 1)
  await commitScenarioParameters()
}

watch(() => store.currentTestcaseId, (v) => {
  selectedId.value = v
  saveAsId.value = v
  pendingCaseAutoFit = true
})

function resolveCaseParts(id: string) {
  const found = store.testcaseList.find(t => t.id === id)
  const raw = id === store.currentTestcaseId && store.flowGraph.case_name
    ? store.flowGraph.case_name
    : found?.case_name
  return extractCaseCodeAndTitle(raw, id)
}

function resolveConciseCaseLabel(id: string): string {
  const found = store.testcaseList.find(t => t.id === id)
  const raw = id === store.currentTestcaseId && store.flowGraph.case_name
    ? store.flowGraph.case_name
    : found?.case_name
  return formatConciseCaseTitle(raw, id)
}

function resolveCaseFriendlyTitle(id: string): string {
  if (id === store.currentTestcaseId && store.flowGraph.case_name) {
    return sanitizeDisplayText(store.flowGraph.case_name)
  }
  const found = store.testcaseList.find(t => t.id === id)
  if (found?.case_name) {
    return sanitizeDisplayText(found.case_name)
  }
  return sanitizeDisplayText(id)
}

const eventWatchers = computed<EventWatcherSpec[]>(() =>
  Array.isArray(store.flowGraph.event_watchers) ? store.flowGraph.event_watchers : []
)

const parameterCount = computed(() =>
  Array.isArray(store.flowGraph.parameters) ? store.flowGraph.parameters.length : 0
)

const samplingRuleCount = computed(() =>
  Array.isArray(store.flowGraph.sampling_rules) ? store.flowGraph.sampling_rules.length : 0
)

const totalSampledPathsCount = computed(() => {
  const rules = Array.isArray(store.flowGraph.sampling_rules) ? store.flowGraph.sampling_rules : []
  const set = new Set<string>()
  for (const r of rules) {
    if (Array.isArray(r?.paths)) {
      for (const p of r.paths) {
        if (p) set.add(String(p))
      }
    }
  }
  return set.size
})

// Static Precheck Summary Metrics
const plannedNodeNames = computed<string[]>(() => {
  const set = new Set<string>()
  const skip = new Set(['', '中心控制端', '中心评估指标', '事件监听器'])
  for (const n of store.flowGraph.nodes) {
    if (n.kind === 'stage_header' || n.kind === 'join') continue
    if (n.node_name && !skip.has(n.node_name) && !n.node_name.startsWith('${')) {
      set.add(n.node_name)
    }
    const condExpr = n.spec?.condition_text || n.spec?.path || ''
    for (const extracted of extractNodesFromText(condExpr)) {
      if (!skip.has(extracted) && !extracted.startsWith('${')) set.add(extracted)
    }
  }
  for (const ew of eventWatchers.value) {
    for (const extracted of extractNodesFromText(ew.condition_text || ew.path || '')) {
      if (!skip.has(extracted) && !extracted.startsWith('${')) set.add(extracted)
    }
    if (Array.isArray(ew.actions)) {
      for (const act of ew.actions) {
        if (act?.node_name && !skip.has(act.node_name) && !act.node_name.startsWith('${')) {
          set.add(act.node_name)
        }
      }
    }
  }
  const rules = Array.isArray(store.flowGraph.sampling_rules) ? store.flowGraph.sampling_rules : []
  for (const r of rules) {
    if (Array.isArray(r?.nodes)) {
      for (const nm of r.nodes) {
        if (nm && !skip.has(nm) && !String(nm).startsWith('${')) set.add(String(nm))
      }
    }
  }
  return Array.from(set)
})

const offlinePlannedNodes = computed<string[]>(() => {
  if (store.nodes.length === 0) return []
  const onlineSet = new Set(store.nodes.filter(n => n.online).map(n => n.name))
  return plannedNodeNames.value.filter(nm => !onlineSet.has(nm))
})

const onlinePlannedNodeCount = computed(() => {
  if (store.nodes.length === 0) return 0
  return plannedNodeNames.value.length - offlinePlannedNodes.value.length
})

const executableStepCount = computed(() =>
  store.flowGraph.nodes.filter(n => n.kind !== 'stage_header' && n.kind !== 'join').length
)

const timeWindowConstraintCount = computed(() =>
  store.flowGraph.nodes.filter(n => Boolean(n.spec?.time_window)).length
)

const extendedObserveCount = computed(() =>
  store.flowGraph.nodes.filter(n => Number(n.spec?.extended_observe_ms || 0) > 0).length
)

function onSwimlaneSelectStep(stepId: string) {
  selectedNodeId.value = stepId
  selectedWatcherId.value = ''
  const ln = resolveStepIdScriptLine(stepId)
  if (ln > 0) {
    highlightedScriptLine.value = ln
    if (showScriptPane.value) {
      dslEditorRef.value?.scrollToLine(ln, false)
    }
  }
}

watch(
  () => eventWatchers.value.length,
  (len) => {
    if (len > 0) watchersExpanded.value = true
  },
  { immediate: true }
)

const nodeByIdMap = computed(() => {
  const m = new Map<string, FlowGraphNode>()
  for (const n of store.flowGraph.nodes) {
    m.set(n.id, n)
  }
  return m
})

// Collect all step IDs, parallel block IDs, watcher IDs, and watcher action IDs to guarantee uniqueness
const allUsedIds = computed(() => {
  const ids = new Set<string>()
  for (const n of store.flowGraph.nodes) {
    if (n.kind !== 'stage_header' && n.kind !== 'join') {
      ids.add(n.id)
    }
    if (n.parent_parallel_id) {
      ids.add(n.parent_parallel_id)
    }
  }
  for (const ew of eventWatchers.value) {
    if (ew.watcher_id) ids.add(ew.watcher_id)
    if (Array.isArray(ew.actions)) {
      for (const act of ew.actions) {
        if (act?.step_id) ids.add(act.step_id)
      }
    }
  }
  return Array.from(ids)
})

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

const firstErrorDiagnostic = computed<CompilerDiagnostic | null>(() => {
  if (store.diagnostics.length === 0) return null
  return store.diagnostics.find(d => d.severity === 'error') || store.diagnostics[0]
})

const activeSessionCaseLabel = computed(() =>
  sanitizeDisplayText(store.activeRun.case_name || store.activeRun.run_id || '运行中测试批次')
)

const activeSessionStageLabel = computed(() => {
  const stg = store.activeRun.current_stage || store.activeRun.debug?.stage || '测试执行'
  if (store.activeRun.debug?.is_paused) {
    const bpStep = store.activeRun.debug.step_id ? ` [${store.activeRun.debug.step_id}]` : ''
    return `${stg} · 单步断点已暂停${bpStep}`
  }
  if (store.activeRun.debug?.step_mode) {
    return `${stg} · 单步调试运行中`
  }
  const curStep = store.activeRun.current_step_id ? ` · 步骤 [${store.activeRun.current_step_id}]` : ''
  return `${stg}${curStep}`
})

// Auto-debounced AST & STN synchronization + Visual Role Binding + Breakpoint/Execution Line Mapping
const autoSyncPending = ref(false)
const stnFeasible = ref<boolean | null>(true)
const stnSolveTimeMs = ref<number | null>(null)
let dslSyncDebounceTimer: ReturnType<typeof setTimeout> | null = null
let suppressNextDslWatch = false

async function refreshStnPreview() {
  if (!store.dslText.trim()) return
  try {
    const res = await previewStnPlan(store.centerHost, { dsl_text: store.dslText })
    stnFeasible.value = res?.feasible !== false
    if (typeof res?.solve_time_ms === 'number') {
      stnSolveTimeMs.value = res.solve_time_ms
    }
  } catch {
    // non-blocking preview
  }
}

async function flushAutoSyncNow() {
  if (dslSyncDebounceTimer) {
    clearTimeout(dslSyncDebounceTimer)
    dslSyncDebounceTimer = null
  }
  autoSyncPending.value = false
  await store.syncDslToFlow()
  refreshStnPreview()
}

watch(
  () => store.dslText,
  () => {
    if (suppressNextDslWatch) {
      suppressNextDslWatch = false
      return
    }
    autoSyncPending.value = true
    if (dslSyncDebounceTimer) clearTimeout(dslSyncDebounceTimer)
    dslSyncDebounceTimer = setTimeout(async () => {
      dslSyncDebounceTimer = null
      try {
        await store.syncDslToFlow()
        refreshStnPreview()
      } finally {
        autoSyncPending.value = false
      }
    }, 380)
  }
)

function switchCenterMode(mode: 'flowchart' | 'precheck' | 'runtime') {
  centerViewMode.value = mode
  if (mode === 'runtime') {
    store.activeTab = 'monitor'
  } else {
    store.activeTab = 'editor'
    if (mode === 'precheck') {
      refreshStnPreview()
    }
  }
}

watch(
  () => store.activeTab,
  (tab) => {
    if (tab === 'monitor') {
      centerViewMode.value = 'runtime'
    } else if (tab === 'editor' && centerViewMode.value === 'runtime' && !store.activeRun.running) {
      centerViewMode.value = 'flowchart'
    }
  }
)

watch(
  () => Boolean(store.activeRun.running),
  (running, wasRunning) => {
    if (running && !wasRunning) {
      centerViewMode.value = 'runtime'
      diagCollapsed.value = false
    }
  }
)

// Visual Role Binder Helpers
function isRoleDraftItem(pm: ParamDraftItem): boolean {
  if (pm.kind === 'role') return true
  const val = parseDraftParamValue(pm.rawValue)
  if (Array.isArray(val) && val.every((x) => typeof x === 'string')) return true
  if (typeof val === 'string' && store.knownNodeNames.includes(val)) return true
  return false
}

function isArrayRoleDraft(pm: ParamDraftItem): boolean {
  return Array.isArray(parseDraftParamValue(pm.rawValue))
}

function roleArrayIncludes(pm: ParamDraftItem, nodeName: string): boolean {
  const arr = parseDraftParamValue(pm.rawValue)
  return Array.isArray(arr) && arr.includes(nodeName)
}

async function toggleRoleMultiMode(index: number) {
  const pm = paramDrafts.value[index]
  if (!pm) return
  pm.kind = 'role'
  if (isArrayRoleDraft(pm)) {
    const arr = parseDraftParamValue(pm.rawValue)
    pm.rawValue = (Array.isArray(arr) && arr[0]) ? String(arr[0]) : (store.knownNodeNames[0] || '')
  } else {
    const cur = pm.rawValue.trim() || store.knownNodeNames[0] || ''
    pm.rawValue = JSON.stringify(cur ? [cur] : [])
  }
  await commitScenarioParameters()
}

async function toggleNodeInRoleArray(index: number, nodeName: string) {
  const pm = paramDrafts.value[index]
  if (!pm) return
  pm.kind = 'role'
  const parsed = parseDraftParamValue(pm.rawValue)
  const list: string[] = Array.isArray(parsed) ? parsed.map(String) : []
  const pos = list.indexOf(nodeName)
  if (pos >= 0) {
    if (list.length > 1) list.splice(pos, 1)
  } else {
    list.push(nodeName)
  }
  pm.rawValue = JSON.stringify(list)
  await commitScenarioParameters()
}

async function onSingleRoleNodeChange(index: number, nextNode: string) {
  const pm = paramDrafts.value[index]
  if (!pm) return
  pm.kind = 'role'
  pm.rawValue = nextNode
  await commitScenarioParameters()
}

async function addRoleBinding() {
  const used = new Set(paramDrafts.value.map((p) => p.name.trim()))
  let idx = 1
  let candidate = `TARGET_NODE_${idx}`
  while (used.has(candidate)) {
    idx++
    candidate = `TARGET_NODE_${idx}`
  }
  paramDrafts.value.unshift({
    name: candidate,
    rawValue: store.knownNodeNames[0] || '受控节点1',
    kind: 'role'
  })
  await commitScenarioParameters()
}

// Gutter Breakpoint & Live Executing / Paused Line Mapping
const breakpointLineMap = computed<Record<number, { stepId: string; active: boolean }>>(() => {
  const map: Record<number, { stepId: string; active: boolean }> = {}
  for (const fn of store.flowGraph.nodes || []) {
    if (fn.kind === 'stage_header' || fn.kind === 'join' || !fn.id) continue
    const ln = resolveNodeScriptLine(fn)
    if (ln > 0) {
      map[ln] = {
        stepId: fn.id,
        active: store.breakpoints.has(fn.id)
      }
    }
  }
  return map
})

function onEditorToggleBreakpoint(stepId: string) {
  store.toggleBreakpoint(stepId)
}

const activePausedLine = computed<number>(() => {
  if (!store.activeRun.running || !store.activeRun.debug?.is_paused) return 0
  const sid = store.activeRun.debug.step_id || ''
  return sid ? resolveStepIdScriptLine(sid) : 0
})

const activeExecutingLine = computed<number>(() => {
  if (!store.activeRun.running) return 0
  const sid = store.activeRun.current_step_id || store.activeRun.debug?.step_id || ''
  return sid ? resolveStepIdScriptLine(sid) : 0
})

watch(activePausedLine, (ln) => {
  if (ln > 0 && showScriptPane.value) {
    dslEditorRef.value?.scrollToLine(ln, false)
  }
})

// Runtime Swimlane Computed Props
const runtimeStepLogs = computed(() =>
  store.activeRun.running || store.liveStepLogs.length > 0 ? store.liveStepLogs : store.reportStepLogs
)

const runtimeAssertions = computed(() =>
  store.activeRun.running || store.liveAssertions.length > 0 ? store.liveAssertions : store.reportAssertions
)

const runtimeDurationMs = computed(() =>
  Number(store.activeRun.duration_ms || store.reportRunSummary?.duration_ms || 0)
)

const runtimeStepProgressText = computed(() => {
  const done = store.activeRun.passed_steps ?? runtimeStepLogs.value.length
  const tot = store.activeRun.total_steps ?? executableStepCount.value
  return `${done}/${tot}`
})

const runtimeAssertionProgressText = computed(() => {
  const done = store.activeRun.passed_assertions ?? runtimeAssertions.value.filter((a) => a.passed).length
  const tot = store.activeRun.total_assertions ?? runtimeAssertions.value.length
  return `${done}/${tot}`
})

function onDrawerJumpLine(line: number, col = 1) {
  showScriptPane.value = true
  highlightedScriptLine.value = line
  dslEditorRef.value?.jumpToLine(line, col)
}

function takeoverActiveSession() {
  store.switchToLiveMonitor()
  centerViewMode.value = 'runtime'
  store.activeTab = 'monitor'
}

async function terminateAndUnlockSession() {
  if (terminatingSession.value) return
  terminatingSession.value = true
  try {
    await cancelTestRun(store.centerHost)
    await sendDebugAction(store.centerHost, 'resume').catch(() => {})
    await store.refreshClusterStatus()
    pushToast({
      title: '已终止遗留会话并触发清理',
      detail: '中心控制端正在执行环境清理并解锁运行按钮',
      tone: 'info'
    })
  } catch (err: any) {
    pushToast({
      title: '终止测试会话失败',
      detail: sanitizeDisplayText(err?.message || '请检查中心控制端连接状态'),
      tone: 'error'
    })
  } finally {
    terminatingSession.value = false
  }
}

async function confirmDiscardUnsavedBeforeSwitch(): Promise<boolean> {
  if (!store.editorDirty) return true
  return requestConfirm({
    title: '存在未保存的脚本修改',
    message: '切换测试用例将丢弃当前未保存的编排改动，是否继续切换？',
    tone: 'warn',
    confirmText: '丢弃修改并切换'
  })
}

async function applyCaseSwitch(targetId: string) {
  selectedNodeId.value = ''
  selectedWatcherId.value = ''
  highlightedScriptLine.value = 0
  runErrorBanner.value = ''
  pendingCaseAutoFit = true
  await store.loadTestcase(targetId)
  refreshLoadedParametersSnapshot()
  await nextTick()
  if (centerViewMode.value === 'flowchart') {
    pendingCaseAutoFit = false
    hasInitialCanvasFit = true
    resetCanvasTopCenter()
  }
}

async function onSelectCase(ev?: Event) {
  const targetId = selectedId.value
  if (!targetId || targetId === store.currentTestcaseId) return
  // Only prompt interactive human changes; synthetic E2E select change events (isTrusted === false) never block
  if (store.editorDirty && (!ev || ev.isTrusted)) {
    const ok = await confirmDiscardUnsavedBeforeSwitch()
    if (!ok) {
      selectedId.value = store.currentTestcaseId
      return
    }
  }
  await applyCaseSwitch(targetId)
}

async function selectCaseById(id: string) {
  if (!id || id === store.currentTestcaseId) return
  if (store.editorDirty) {
    const ok = await confirmDiscardUnsavedBeforeSwitch()
    if (!ok) {
      selectedId.value = store.currentTestcaseId
      return
    }
  }
  selectedId.value = id
  await applyCaseSwitch(id)
}

async function handleSave() {
  try {
    await store.saveCurrentTestcase(store.currentTestcaseId)
    refreshLoadedParametersSnapshot()
    runErrorBanner.value = ''
    pushToast({
      title: '已保存测试用例',
      detail: `${store.currentTestcaseId}.tdsl 与流程图已同步保存`,
      tone: 'success'
    })
  } catch (err: any) {
    pushToast({
      title: '保存测试用例失败',
      detail: sanitizeDisplayText(err?.message || '请检查中心控制端连接状态'),
      tone: 'error'
    })
  }
}

async function handleSaveAsConfirm() {
  const target = (saveAsId.value || store.currentTestcaseId).trim()
  if (!target) return
  try {
    await store.saveCurrentTestcase(target)
    refreshLoadedParametersSnapshot()
    showSaveAsPopover.value = false
    runErrorBanner.value = ''
    pushToast({
      title: '已保存测试用例',
      detail: `已另存为 ${target}.tdsl`,
      tone: 'success'
    })
  } catch (err: any) {
    pushToast({
      title: '另存为测试用例失败',
      detail: sanitizeDisplayText(err?.message || '请检查文件名或中心控制端连接状态'),
      tone: 'error'
    })
  }
}

async function handleRun(singleStep: boolean) {
  runErrorBanner.value = ''
  try {
    const res = await store.launchTestRun(singleStep)
    if (res && res.ok === false) {
      throw new Error(res.error || res.message || '中心控制端未能启动测试运行')
    }
    store.switchToLiveMonitor()
    store.activeTab = 'monitor'
  } catch (err: any) {
    const detailMsg = sanitizeDisplayText(err?.message || '测试脚本存在语法或配置错误，请先修正后再启动')
    runErrorBanner.value = detailMsg
    diagCollapsed.value = false
    pushToast({
      tone: 'error',
      title: '无法启动测试运行',
      detail: detailMsg
    })
    if (store.diagnostics.length > 0) {
      showScriptPane.value = true
      const targetDiag = firstErrorDiagnostic.value || store.diagnostics[0]
      highlightedScriptLine.value = targetDiag.line
      nextTick(() => {
        dslEditorRef.value?.scrollToLine(targetDiag.line)
      })
    }
  }
}

// ============================================================================
// Bidirectional Flowchart / Swimlane / Watcher <-> .tdsl Script Line Sync
// ============================================================================

function escapeRegExp(raw: string): string {
  return raw.replace(/[.*+?^${}()|[\]\\]/g, '\\$&')
}

function findDslLineByRegex(lines: string[], re: RegExp): number {
  for (let i = 0; i < lines.length; i++) {
    const trimmed = lines[i].trim()
    if (trimmed.startsWith('#') || trimmed.startsWith('//') || trimmed.startsWith('--')) continue
    if (re.test(lines[i])) return i + 1
  }
  for (let i = 0; i < lines.length; i++) {
    if (re.test(lines[i])) return i + 1
  }
  return 0
}

function resolveNodeScriptLine(fn: FlowGraphNode): number {
  const lines = (store.dslText || '').split('\n')
  const specLine = Number(fn.spec?._line || 0)
  if (specLine >= 1 && specLine <= lines.length) {
    if (fn.id && new RegExp(`\\b${escapeRegExp(fn.id)}\\b`).test(lines[specLine - 1] || '')) {
      return specLine
    }
    const moved = fn.id ? findDslLineByRegex(lines, new RegExp(`\\b${escapeRegExp(fn.id)}\\b`)) : 0
    return moved > 0 ? moved : specLine
  }
  if (fn.kind === 'stage_header' && fn.stage) {
    let stgRe: RegExp
    if (fn.stage === '环境准备') {
      stgRe = /^\s*(?:setup\b|phase\s+"环境准备"|阶段\s+环境准备\b)/
    } else if (fn.stage === '环境清理') {
      stgRe = /^\s*(?:cleanup\b|phase\s+"环境清理"|阶段\s+环境清理\b)/
    } else {
      stgRe = new RegExp(`^\\s*(?:phase\\s+"${escapeRegExp(fn.stage)}"|阶段\\s+${escapeRegExp(fn.stage)}\\b)`)
    }
    const stgLine = findDslLineByRegex(lines, stgRe)
    if (stgLine > 0) return stgLine
  }
  if (fn.kind === 'join' && fn.condition_id) {
    const condNode = nodeByIdMap.value.get(fn.condition_id)
    if (condNode) return resolveNodeScriptLine(condNode)
  }
  if (fn.id) {
    return findDslLineByRegex(lines, new RegExp(`\\b${escapeRegExp(fn.id)}\\b`))
  }
  return 0
}

function resolveWatcherScriptLine(ew: EventWatcherSpec): number {
  const lines = (store.dslText || '').split('\n')
  const wLine = Number(ew._line || 0)
  if (wLine >= 1 && wLine <= lines.length) {
    if (ew.watcher_id && new RegExp(`\\b${escapeRegExp(ew.watcher_id)}\\b`).test(lines[wLine - 1] || '')) {
      return wLine
    }
    if (ew.watcher_id) {
      const moved = findDslLineByRegex(lines, new RegExp(`\\b${escapeRegExp(ew.watcher_id)}\\b`))
      if (moved > 0) return moved
    }
    return wLine
  }
  if (ew.watcher_id) {
    return findDslLineByRegex(lines, new RegExp(`\\b${escapeRegExp(ew.watcher_id)}\\b`))
  }
  return 0
}

function resolveStepIdScriptLine(stepId: string): number {
  if (!stepId) return 0
  const node = nodeByIdMap.value.get(stepId)
  if (node) return resolveNodeScriptLine(node)
  const watcher = eventWatchers.value.find(ew => ew.watcher_id === stepId)
  if (watcher) return resolveWatcherScriptLine(watcher)
  const lines = (store.dslText || '').split('\n')
  return findDslLineByRegex(lines, new RegExp(`\\b${escapeRegExp(stepId)}\\b`))
}

function syncScriptHighlightToNode(fn: FlowGraphNode) {
  const ln = resolveNodeScriptLine(fn)
  if (ln > 0) {
    highlightedScriptLine.value = ln
    if (showScriptPane.value) {
      dslEditorRef.value?.scrollToLine(ln, false)
    }
  }
}

function clearCanvasSelection() {
  selectedNodeId.value = ''
  selectedWatcherId.value = ''
  highlightedScriptLine.value = 0
}

function scrollFlowNodeIntoView(fn: FlowGraphNode) {
  const container = flowScrollEl.value
  if (!container || centerViewMode.value !== 'flowchart') return
  const vw = container.clientWidth
  const vh = container.clientHeight
  if (vw <= 0 || vh <= 0) return

  const dx = nodeDisplayX(fn)
  const dy = nodeDisplayY(fn)
  const s = canvasScale.value
  const localX = canvasPanX.value + dx * s
  const localY = canvasPanY.value + dy * s
  const padX = 110
  const padY = 75

  if (localX < padX || localX > vw - padX) {
    canvasPanX.value = Math.round(vw / 2 - dx * s)
  }
  if (localY < padY || localY > vh - padY) {
    canvasPanY.value = Math.round(vh / 2 - dy * s)
  }
}

function onScriptCursorLine(line: number) {
  if (!line || line < 1) return
  highlightedScriptLine.value = line
  const lines = (store.dslText || '').split('\n')
  const lineText = lines[line - 1] || ''
  const trimmed = lineText.trim()

  // 1. Exact spec._line match on FlowGraphNode
  let matchedNode: FlowGraphNode | null =
    store.flowGraph.nodes.find(n => Number(n.spec?._line) === line) || null

  // 2. Match EventWatcherSpec (_line or watcher_id / action step_id on line)
  if (!matchedNode) {
    const matchedWatcher = eventWatchers.value.find((ew) => {
      if (Number(ew._line) === line) return true
      if (ew.watcher_id && new RegExp(`\\b${escapeRegExp(ew.watcher_id)}\\b`).test(lineText)) return true
      if (Array.isArray(ew.actions)) {
        return ew.actions.some(
          act => act?.step_id && new RegExp(`\\b${escapeRegExp(act.step_id)}\\b`).test(lineText)
        )
      }
      return false
    })
    if (matchedWatcher) {
      selectedWatcherId.value = matchedWatcher.watcher_id
      selectedNodeId.value = ''
      return
    }
  }

  // 3. Match node ID or parallel block ID appearing verbatim on this line
  if (!matchedNode && trimmed && !trimmed.startsWith('#')) {
    for (const n of store.flowGraph.nodes) {
      if (n.kind === 'stage_header' || n.kind === 'join') continue
      if (n.id && new RegExp(`\\b${escapeRegExp(n.id)}\\b`).test(lineText)) {
        matchedNode = n
        break
      }
      if (n.parent_parallel_id && new RegExp(`\\b${escapeRegExp(n.parent_parallel_id)}\\b`).test(lineText)) {
        matchedNode = n
        break
      }
    }
  }

  // 4. Match stage declaration line: setup / phase "..." / cleanup (or legacy 阶段)
  if (!matchedNode && trimmed) {
    if (/^setup\b/.test(trimmed)) {
      matchedNode = nodeByIdMap.value.get('STAGE_环境准备') || null
    } else if (/^cleanup\b/.test(trimmed)) {
      matchedNode = nodeByIdMap.value.get('STAGE_环境清理') || null
    } else {
      const phMatch = trimmed.match(/^phase\s+"([^"]+)"/) || trimmed.match(/^阶段\s+(\S+)\b/)
      if (phMatch) {
        matchedNode = nodeByIdMap.value.get(`STAGE_${phMatch[1]}`) || null
      }
    }
  }

  // 5. Fallback: closest FlowGraphNode whose spec._line is within 1 line above (e.g. closing brace or wrapped clause)
  if (
    !matchedNode &&
    trimmed &&
    !trimmed.startsWith('#') &&
    !trimmed.startsWith('//') &&
    !trimmed.startsWith('--') &&
    !/^(?:case|role|param|参数|用例)\b/.test(trimmed)
  ) {
    let bestDist = Infinity
    for (const n of store.flowGraph.nodes) {
      const nl = Number(n.spec?._line || 0)
      if (nl > 0 && nl <= line && line - nl <= 2 && line - nl < bestDist) {
        bestDist = line - nl
        matchedNode = n
      }
    }
  }

  if (matchedNode) {
    selectedWatcherId.value = ''
    if (selectedNodeId.value !== matchedNode.id) {
      selectedNodeId.value = matchedNode.id
      scrollFlowNodeIntoView(matchedNode)
    }
  }
}

// ============================================================================
// Node Timing Window & Extended Observation Badges
// ============================================================================

function nodeTimeWindowText(fn: FlowGraphNode, compact = false): string {
  const tw = fn.spec?.time_window
  if (!tw || typeof tw !== 'object') return ''
  if (tw.at_least_ms === undefined && tw.at_most_ms === undefined) return ''
  const lo = Number(tw.at_least_ms ?? 0)
  const hi = Number(tw.at_most_ms ?? 0)
  const ref = tw.after_step_id ? ` @${tw.after_step_id}` : ''
  return compact ? `⏱ ${lo}~${hi}ms${ref}` : `⏱ 窗口 ${lo}~${hi}ms${ref}`
}

function nodeObserveText(fn: FlowGraphNode, compact = false): string {
  const obs = Number(fn.spec?.extended_observe_ms || 0)
  if (!(obs > 0)) return ''
  return compact ? `👁 +${obs}ms` : `👁 扩展观察 +${obs}ms`
}

function hasNodeTimingBadges(fn: FlowGraphNode): boolean {
  if (fn.kind === 'stage_header' || fn.kind === 'condition' || fn.kind === 'join') {
    return false
  }
  return Boolean(nodeTimeWindowText(fn) || nodeObserveText(fn))
}

function estimatePillTextWidth(text: string): number {
  let w = 0
  for (const ch of text) {
    w += ch.charCodeAt(0) > 255 ? 10.2 : 5.7
  }
  return Math.ceil(w) + 12
}

interface TimingPillRender {
  key: string
  text: string
  x: number
  width: number
  fill: string
  stroke: string
  textColor: string
}

function nodeTimingPills(fn: FlowGraphNode): TimingPillRender[] {
  const hasTw = Boolean(nodeTimeWindowText(fn))
  const hasObs = Boolean(nodeObserveText(fn))
  if (!hasTw && !hasObs) return []

  const halfW = boxHalfW(fn)
  const startX = -halfW + 26
  const maxRight = halfW - 8
  const availWidth = maxRight - startX

  let twLabel = hasTw ? nodeTimeWindowText(fn, false) : ''
  let obsLabel = hasObs ? nodeObserveText(fn, false) : ''

  if (hasTw && hasObs) {
    const fullTotal = estimatePillTextWidth(twLabel) + 6 + estimatePillTextWidth(obsLabel)
    if (fullTotal > availWidth) {
      twLabel = nodeTimeWindowText(fn, true)
      obsLabel = nodeObserveText(fn, true)
    }
  }

  const pills: TimingPillRender[] = []
  let curX = startX

  if (twLabel) {
    const maxTwW = hasObs ? Math.max(80, availWidth - estimatePillTextWidth(obsLabel) - 6) : availWidth
    let disp = twLabel
    while (disp.length > 8 && estimatePillTextWidth(disp) > maxTwW) {
      disp = disp.slice(0, disp.length - 2) + '…'
    }
    const w = Math.min(maxTwW, estimatePillTextWidth(disp))
    pills.push({
      key: 'tw',
      text: disp,
      x: curX,
      width: w,
      fill: '#FEF3C7',
      stroke: '#F59E0B',
      textColor: '#92400E'
    })
    curX += w + 6
  }

  if (obsLabel) {
    const remW = Math.max(64, maxRight - curX)
    let disp = obsLabel
    while (disp.length > 6 && estimatePillTextWidth(disp) > remW) {
      disp = disp.slice(0, disp.length - 2) + '…'
    }
    const w = Math.min(remW, estimatePillTextWidth(disp))
    pills.push({
      key: 'obs',
      text: disp,
      x: curX,
      width: w,
      fill: '#E0F2FE',
      stroke: '#38BDF8',
      textColor: '#1E40AF'
    })
  }

  return pills
}

function boxHalfW(fn: FlowGraphNode): number {
  if (fn.kind === 'condition') return 128
  if (fn.kind === 'join') return 78
  if (fn.kind === 'stage_header') return 96
  if (hasNodeTimingBadges(fn) && !fn.parent_parallel_id) {
    return nodeTimeWindowText(fn) && nodeObserveText(fn) ? 136 : 128
  }
  return 126
}

function boxHalfH(fn: FlowGraphNode): number {
  if (fn.kind === 'condition') return 35
  if (fn.kind === 'join') return 14
  if (hasNodeTimingBadges(fn)) return 33
  return 24
}

function estimateSvgCharWidth(ch: string, fontSize: number): number {
  const code = ch.charCodeAt(0)
  if (code > 255) return fontSize * 1.05
  if (
    (code >= 65 && code <= 90) ||
    (code >= 48 && code <= 57) ||
    ch === '@' ||
    ch === '%' ||
    ch === '&' ||
    ch === '=' ||
    ch === '◇' ||
    ch === '⑂'
  ) {
    return fontSize * 0.65
  }
  return fontSize * 0.56
}

function fitNodeTextByPx(text: string, maxPx: number, fontSize = 11.5): string {
  if (!text) return ''
  let total = 0
  for (const ch of text) {
    total += estimateSvgCharWidth(ch, fontSize)
  }
  if (total <= maxPx) return text

  const ellipsisW = fontSize * 0.9
  const budget = Math.max(fontSize * 2, maxPx - ellipsisW)
  let acc = 0
  let out = ''
  for (const ch of text) {
    const cw = estimateSvgCharWidth(ch, fontSize)
    if (acc + cw > budget) break
    out += ch
    acc += cw
  }
  return out + '…'
}

// ============================================================================
// Background Event Triggers Display & CRUD Helpers
// ============================================================================

function extractNodesFromText(expr: string): string[] {
  const set = new Set<string>()
  const re = /(?:\/root)?\/([^/\s,{}()\[\];"'=!<>]+)\/(?:被测软件|测试站组件)/g
  let m: RegExpExecArray | null
  while ((m = re.exec(expr)) !== null) {
    if (m[1] && m[1] !== 'root') set.add(m[1])
  }
  const rootRe = /\/root\/([^/\s,{}()\[\];"'=!<>]+)/g
  while ((m = rootRe.exec(expr)) !== null) {
    if (m[1]) set.add(m[1])
  }
  return Array.from(set)
}

function watcherConditionDisplay(ew: EventWatcherSpec): string {
  if (ew.condition_text) return ew.condition_text
  if (ew.path) {
    const exp =
      typeof ew.expected === 'string'
        ? `"${ew.expected}"`
        : JSON.stringify(ew.expected ?? 1)
    return `${ew.path} ${ew.op || '=='} ${exp}`
  }
  return '未配置条件'
}

function watcherMonitorNode(ew: EventWatcherSpec): string {
  const nodes = extractNodesFromText(ew.condition_text || ew.path || '')
  if (nodes.length === 0) return '全局监听'
  if (nodes.length === 1) return nodes[0]
  return `${nodes[0]} 等${nodes.length}节点`
}

function formatSingleWatcherAction(act: EventWatcherActionSpec): string {
  const nodeTag = `[${act.node_name || '未指定节点'}]`
  if (act.type === 'assertion') {
    return `${nodeTag} 断言 ${act.condition_text || act.path || ''}`
  }
  if (act.action === 'wait') {
    return `${nodeTag} 等待 ${act.duration_ms ?? 1000}ms`
  }
  if (act.action === 'wait_until') {
    return `${nodeTag} 等待直到 ${act.path || ''}`
  }
  if (act.drms_statement) {
    return `${nodeTag} 控制指令 ${truncateLabel(act.drms_statement, 36)}`
  }
  const verb = act.category === 'fault' ? '注入故障' : '调用'
  return `${nodeTag} ${verb} ${act.path || ''}`
}

function watcherActionSummary(ew: EventWatcherSpec): string {
  if (!Array.isArray(ew.actions) || ew.actions.length === 0) {
    return '无绑定动作'
  }
  return ew.actions.map(formatSingleWatcherAction).join(' ； ')
}

function stageClass(stg?: string): string {
  if (stg === '环境准备') return 'stg-setup'
  if (stg === '环境清理') return 'stg-cleanup'
  return 'stg-exec'
}

interface WatcherRuntimeDisplay {
  state: 'triggered' | 'running' | 'failed' | 'armed' | 'idle'
  label: string
  detail: string
}

function watcherExecStatus(ew: EventWatcherSpec): WatcherRuntimeDisplay {
  const wid = ew.watcher_id
  const stepMap = store.activeRun.step_statuses || {}
  const direct = wid ? stepMap[wid] : undefined

  let anyActRunning = false
  let anyActFailed = false
  let actFailDetail = ''
  if (Array.isArray(ew.actions)) {
    for (const act of ew.actions) {
      const ast = act?.step_id ? stepMap[act.step_id] : undefined
      if (ast?.status === 'running') anyActRunning = true
      if (ast?.status === 'failed') {
        anyActFailed = true
        actFailDetail = ast.detail || ''
      }
    }
  }

  const liveHit =
    store.activeRun.run_id && store.liveRunId === store.activeRun.run_id
      ? store.liveStepLogs.find(
          l =>
            l.step_id === wid &&
            (l.action_type === 'event_triggered' || l.action_type === 'event_trigger')
        )
      : undefined

  if (anyActFailed || direct?.status === 'failed') {
    return {
      state: 'failed',
      label: '⚠ 响应失败',
      detail: actFailDetail || direct?.detail || ''
    }
  }

  if (anyActRunning || direct?.status === 'running') {
    return {
      state: 'running',
      label: '⚡ 触发执行中',
      detail: direct?.detail || liveHit?.message || ''
    }
  }

  if (direct?.status === 'passed' || liveHit) {
    return {
      state: 'triggered',
      label: '⚡ 已触发',
      detail: direct?.detail || liveHit?.message || ''
    }
  }

  if (store.activeRun.running && store.activeRun.current_stage === (ew.stage || '测试执行')) {
    return {
      state: 'armed',
      label: '● 监听中',
      detail: ''
    }
  }

  return {
    state: 'idle',
    label: '待监听',
    detail: ''
  }
}

function watcherCardClass(ew: EventWatcherSpec): string {
  const st = watcherExecStatus(ew).state
  return `is-${st}`
}

const triggeredWatcherCount = computed(() =>
  eventWatchers.value.filter((ew) => {
    const st = watcherExecStatus(ew).state
    return st === 'triggered' || st === 'running' || st === 'failed'
  }).length
)

function openAddWatcherModal() {
  watcherModalMode.value = 'add'
  editingWatcherIndex.value = -1
  modalTargetWatcher.value = null
  watcherModalVisible.value = true
}

function openEditWatcherModal(idx: number) {
  const target = eventWatchers.value[idx]
  if (!target) return
  watcherModalMode.value = 'edit'
  editingWatcherIndex.value = idx
  modalTargetWatcher.value = target
  watcherModalVisible.value = true
}

function onWatcherCardClick(ew: EventWatcherSpec) {
  selectedWatcherId.value = ew.watcher_id
  selectedNodeId.value = ''
  const ln = resolveWatcherScriptLine(ew)
  if (ln > 0) {
    highlightedScriptLine.value = ln
    if (showScriptPane.value) {
      dslEditorRef.value?.scrollToLine(ln, false)
    }
  }
}

async function deleteWatcher(idx: number) {
  const next = [...eventWatchers.value]
  if (idx < 0 || idx >= next.length) return
  const target = next[idx]
  const confirmed = await requestConfirm({
    title: `确认删除事件触发器 [${target.watcher_id}]？`,
    message: `删除后「${target.stage || '测试执行'}」阶段将不再后台监听该触发条件与响应动作。`,
    impactDetail: `监听条件: ${sanitizeDisplayText(watcherConditionDisplay(target))}`,
    tone: 'danger',
    confirmText: '确认删除触发器'
  })
  if (!confirmed) return
  if (selectedWatcherId.value === target.watcher_id) {
    selectedWatcherId.value = ''
  }
  next.splice(idx, 1)
  store.flowGraph.event_watchers = next
  await store.syncFlowToDsl()
}

async function handleWatcherModalSubmit(watcher: EventWatcherSpec) {
  const next = [...eventWatchers.value]
  if (watcherModalMode.value === 'edit' && editingWatcherIndex.value >= 0 && editingWatcherIndex.value < next.length) {
    next[editingWatcherIndex.value] = watcher
  } else {
    next.push(watcher)
  }
  delete (watcher as Record<string, any>).condition_tree
  store.flowGraph.event_watchers = next
  watchersExpanded.value = true
  watcherModalVisible.value = false
  await store.syncFlowToDsl()
}

// ============================================================================
// Non-Overlapping Same-Row Display Layout, 2D Canvas Pan/Zoom & Node Dragging
// ============================================================================

const MIN_ROW_CENTER_GAP = 296
const MIN_CANVAS_SCALE = 0.22
const MAX_CANVAS_SCALE = 2.2

const canvasPanX = ref<number>(0)
const canvasPanY = ref<number>(18)
const canvasScale = ref<number>(1)
const isCanvasGrabbing = ref<boolean>(false)
const isSpacePressed = ref<boolean>(false)

let pendingCaseAutoFit = true
let hasInitialCanvasFit = false
let canvasResizeObserver: ResizeObserver | null = null

interface DisplayCoord {
  x: number
  y: number
}

// Non-overlapping display coordinates for parallel / same-row sibling nodes
// (enforces >= 296px center-to-center spacing without mutating underlying DSL order)
const displayCoordsMap = computed<Map<string, DisplayCoord>>(() => {
  const map = new Map<string, DisplayCoord>()
  const nodes = store.flowGraph.nodes
  if (!nodes.length) return map

  const activeDragId = draggingNode.value?.id || ''
  const indexed: Array<{ node: FlowGraphNode; idx: number }> = []

  for (let i = 0; i < nodes.length; i++) {
    const fn = nodes[i]
    if (fn.id === activeDragId) {
      map.set(fn.id, { x: fn.x, y: fn.y })
    } else {
      indexed.push({ node: fn, idx: i })
    }
  }

  indexed.sort((a, b) => {
    if (a.node.y !== b.node.y) return a.node.y - b.node.y
    return a.idx - b.idx
  })

  const rows: Array<Array<{ node: FlowGraphNode; idx: number }>> = []
  for (const entry of indexed) {
    const lastRow = rows[rows.length - 1]
    if (lastRow && Math.abs(entry.node.y - lastRow[0].node.y) <= 8) {
      lastRow.push(entry)
    } else {
      rows.push([entry])
    }
  }

  for (const row of rows) {
    if (row.length === 1) {
      const fn = row[0].node
      map.set(fn.id, { x: fn.x, y: fn.y })
      continue
    }

    const sorted = row.slice().sort((a, b) => {
      if (a.node.x !== b.node.x) return a.node.x - b.node.x
      return a.idx - b.idx
    })

    const xs: number[] = [sorted[0].node.x]
    for (let i = 1; i < sorted.length; i++) {
      const prevNode = sorted[i - 1].node
      const curNode = sorted[i].node
      const minPairGap = Math.max(
        MIN_ROW_CENTER_GAP,
        boxHalfW(prevNode) + boxHalfW(curNode) + 36
      )
      const rawGap = curNode.x - prevNode.x
      xs.push(xs[i - 1] + Math.max(minPairGap, rawGap))
    }

    const origCenter = (sorted[0].node.x + sorted[sorted.length - 1].node.x) / 2
    const newCenter = (xs[0] + xs[xs.length - 1]) / 2
    const shift = origCenter - newCenter

    for (let i = 0; i < sorted.length; i++) {
      map.set(sorted[i].node.id, {
        x: Math.round(xs[i] + shift),
        y: sorted[i].node.y
      })
    }
  }

  return map
})

function nodeDisplayPos(fn: FlowGraphNode): DisplayCoord {
  return displayCoordsMap.value.get(fn.id) || { x: fn.x, y: fn.y }
}

function nodeDisplayX(fn: FlowGraphNode): number {
  return nodeDisplayPos(fn).x
}

function nodeDisplayY(fn: FlowGraphNode): number {
  return nodeDisplayPos(fn).y
}

// True content bounding box across all nodes (never clips negative x or wide rows)
const contentBounds = computed(() => {
  const nodes = store.flowGraph.nodes
  if (!nodes.length) {
    return {
      contentMinX: 0,
      contentMinY: 0,
      contentMaxX: 840,
      contentMaxY: 580,
      visualMinX: 120,
      visualMaxX: 720,
      visualMinY: 24,
      visualMaxY: 520
    }
  }

  let contentMinX = Infinity
  let contentMinY = Infinity
  let contentMaxX = -Infinity
  let contentMaxY = -Infinity
  let visualMinX = Infinity
  let visualMaxX = -Infinity
  let visualMinY = Infinity
  let visualMaxY = -Infinity

  for (const fn of nodes) {
    const pos = nodeDisplayPos(fn)
    const hw = boxHalfW(fn)
    const hh = boxHalfH(fn)

    contentMinX = Math.min(contentMinX, pos.x - Math.max(165, hw + 35))
    contentMaxX = Math.max(contentMaxX, pos.x + Math.max(165, hw + 35))
    contentMinY = Math.min(contentMinY, pos.y - Math.max(65, hh + 30))
    contentMaxY = Math.max(contentMaxY, pos.y + Math.max(95, hh + 45))

    visualMinX = Math.min(visualMinX, pos.x - hw)
    visualMaxX = Math.max(visualMaxX, pos.x + hw)
    visualMinY = Math.min(visualMinY, pos.y - hh)
    visualMaxY = Math.max(visualMaxY, pos.y + hh)
  }

  return {
    contentMinX,
    contentMinY,
    contentMaxX,
    contentMaxY,
    visualMinX,
    visualMaxX,
    visualMinY,
    visualMaxY
  }
})

const canvasGridStyle = computed(() => {
  const gridStep = Math.max(10, Math.round(20 * canvasScale.value * 10) / 10)
  const dotRadius = Math.max(0.8, Math.min(1.5, canvasScale.value))
  const offsetX = ((canvasPanX.value % gridStep) + gridStep) % gridStep
  const offsetY = ((canvasPanY.value % gridStep) + gridStep) % gridStep
  return {
    backgroundSize: `${gridStep}px ${gridStep}px`,
    backgroundPosition: `${offsetX}px ${offsetY}px`,
    backgroundImage: `radial-gradient(circle, #CBD5E1 ${dotRadius}px, transparent ${dotRadius}px)`
  }
})

function clampCanvasScale(val: number): number {
  return Math.min(MAX_CANVAS_SCALE, Math.max(MIN_CANVAS_SCALE, val))
}

function zoomCanvasAtLocalPoint(nextRawScale: number, localX: number, localY: number) {
  const prevScale = canvasScale.value
  const nextScale = Number(clampCanvasScale(nextRawScale).toFixed(4))
  if (Math.abs(nextScale - prevScale) < 0.0001) return
  const worldX = (localX - canvasPanX.value) / prevScale
  const worldY = (localY - canvasPanY.value) / prevScale
  canvasScale.value = nextScale
  canvasPanX.value = Math.round((localX - worldX * nextScale) * 100) / 100
  canvasPanY.value = Math.round((localY - worldY * nextScale) * 100) / 100
}

function getViewportSize(): { width: number; height: number } {
  const el = flowScrollEl.value
  const width = el?.clientWidth || 780
  const height = el?.clientHeight || 640
  return { width, height }
}

function zoomInCanvas() {
  const { width, height } = getViewportSize()
  zoomCanvasAtLocalPoint(canvasScale.value * 1.18, width / 2, height / 2)
}

function zoomOutCanvas() {
  const { width, height } = getViewportSize()
  zoomCanvasAtLocalPoint(canvasScale.value / 1.18, width / 2, height / 2)
}

function resetCanvasZoom100() {
  const { width, height } = getViewportSize()
  zoomCanvasAtLocalPoint(1, width / 2, height / 2)
}

function resetCanvasTopCenter() {
  const { width } = getViewportSize()
  const b = contentBounds.value
  const padX = 28
  const availW = Math.max(240, width - padX * 2)
  const spanW = Math.max(320, b.visualMaxX - b.visualMinX)
  const nextScale = Number(clampCanvasScale(Math.min(1, availW / spanW)).toFixed(4))
  const centerX = (b.visualMinX + b.visualMaxX) / 2

  canvasScale.value = nextScale
  canvasPanX.value = Math.round(width / 2 - centerX * nextScale)
  canvasPanY.value = Math.round(24 - b.visualMinY * nextScale)
}

function fitCanvasToViewport() {
  const { width, height } = getViewportSize()
  const b = contentBounds.value
  const padX = 28
  const padY = 28
  const availW = Math.max(240, width - padX * 2)
  const availH = Math.max(180, height - padY * 2 - 22)
  const spanW = Math.max(320, b.visualMaxX - b.visualMinX)
  const spanH = Math.max(220, b.visualMaxY - b.visualMinY)
  const nextScale = Number(
    clampCanvasScale(Math.min(1.1, availW / spanW, availH / spanH)).toFixed(4)
  )
  const centerX = (b.visualMinX + b.visualMaxX) / 2
  const centerY = (b.visualMinY + b.visualMaxY) / 2

  canvasScale.value = nextScale
  canvasPanX.value = Math.round(width / 2 - centerX * nextScale)
  if (spanH * nextScale > height - padY * 2) {
    canvasPanY.value = Math.round(padY - b.visualMinY * nextScale)
  } else {
    canvasPanY.value = Math.round((height - 12) / 2 - centerY * nextScale)
  }
}

function onCanvasWheel(ev: WheelEvent) {
  const container = flowScrollEl.value
  if (!container) return
  if (ev.ctrlKey || ev.metaKey) {
    const rect = container.getBoundingClientRect()
    const localX = ev.clientX - rect.left
    const localY = ev.clientY - rect.top
    const factor = Math.exp(-ev.deltaY * 0.0022)
    zoomCanvasAtLocalPoint(canvasScale.value * factor, localX, localY)
    return
  }

  if (ev.shiftKey && Math.abs(ev.deltaX) < Math.abs(ev.deltaY)) {
    canvasPanX.value = Math.round((canvasPanX.value - ev.deltaY) * 100) / 100
  } else {
    canvasPanX.value = Math.round((canvasPanX.value - ev.deltaX) * 100) / 100
    canvasPanY.value = Math.round((canvasPanY.value - ev.deltaY) * 100) / 100
  }
}

// 2D Blank-Canvas Grab-to-Pan State (supports both PointerEvent & MouseEvent cleanly)
let panInputKind: 'pointer' | 'mouse' | null = null
let activePanPointerId: number | null = null
let panStartClientX = 0
let panStartClientY = 0
let panStartOriginX = 0
let panStartOriginY = 0
let panMovedBeyondThreshold = false
let panStartedButton = 0
let panStartedOverNode = false

function shouldStartCanvasPan(ev: MouseEvent | PointerEvent): boolean {
  if (panInputKind !== null || draggingNode.value) return false
  if (ev.button !== 0 && ev.button !== 1) return false
  const targetEl = ev.target as Element | null
  if (targetEl?.closest?.('.canvas-panzoom-toolbar')) return false
  const inNode = Boolean(targetEl?.closest?.('.flow-node-g'))
  if (inNode && ev.button === 0 && !isSpacePressed.value) {
    return false
  }
  return true
}

function detachWindowPanListeners() {
  window.removeEventListener('pointermove', onWindowPointerPanMove, true)
  window.removeEventListener('pointerup', onWindowPointerPanEnd, true)
  window.removeEventListener('pointercancel', onWindowPointerPanEnd, true)
  window.removeEventListener('mousemove', onWindowMousePanMove, true)
  window.removeEventListener('mouseup', onWindowMousePanEnd, true)
}

function beginCanvasPanGesture(ev: MouseEvent | PointerEvent, kind: 'pointer' | 'mouse') {
  if (!shouldStartCanvasPan(ev)) return
  if (ev.button === 1) {
    ev.preventDefault()
  }
  panInputKind = kind
  activePanPointerId = kind === 'pointer' && 'pointerId' in ev ? ev.pointerId : null
  panStartClientX = ev.clientX
  panStartClientY = ev.clientY
  panStartOriginX = canvasPanX.value
  panStartOriginY = canvasPanY.value
  panMovedBeyondThreshold = false
  panStartedButton = ev.button
  panStartedOverNode = Boolean((ev.target as Element | null)?.closest?.('.flow-node-g'))
  isCanvasGrabbing.value = true

  detachWindowPanListeners()
  if (kind === 'pointer') {
    window.addEventListener('pointermove', onWindowPointerPanMove, true)
    window.addEventListener('pointerup', onWindowPointerPanEnd, true)
    window.addEventListener('pointercancel', onWindowPointerPanEnd, true)
  } else {
    window.addEventListener('mousemove', onWindowMousePanMove, true)
    window.addEventListener('mouseup', onWindowMousePanEnd, true)
  }
}

function updateCanvasPanMove(clientX: number, clientY: number) {
  const dx = clientX - panStartClientX
  const dy = clientY - panStartClientY
  if (!panMovedBeyondThreshold && Math.hypot(dx, dy) < 4) {
    return
  }
  panMovedBeyondThreshold = true
  canvasPanX.value = Math.round((panStartOriginX + dx) * 100) / 100
  canvasPanY.value = Math.round((panStartOriginY + dy) * 100) / 100
}

function finishCanvasPanGesture(clientX: number, clientY: number) {
  const dx = clientX - panStartClientX
  const dy = clientY - panStartClientY
  if (Math.hypot(dx, dy) >= 4) {
    panMovedBeyondThreshold = true
    canvasPanX.value = Math.round((panStartOriginX + dx) * 100) / 100
    canvasPanY.value = Math.round((panStartOriginY + dy) * 100) / 100
  }

  const wasClickOnBlank =
    !panMovedBeyondThreshold && panStartedButton === 0 && !panStartedOverNode

  panInputKind = null
  activePanPointerId = null
  isCanvasGrabbing.value = false
  detachWindowPanListeners()

  if (wasClickOnBlank) {
    clearCanvasSelection()
  }
}

function onCanvasPointerDown(ev: PointerEvent) {
  beginCanvasPanGesture(ev, 'pointer')
}

function onCanvasMouseDown(ev: MouseEvent) {
  beginCanvasPanGesture(ev, 'mouse')
}

function onWindowPointerPanMove(ev: PointerEvent) {
  if (panInputKind !== 'pointer') return
  if (activePanPointerId !== null && ev.pointerId !== activePanPointerId) return
  updateCanvasPanMove(ev.clientX, ev.clientY)
}

function onWindowPointerPanEnd(ev: PointerEvent) {
  if (panInputKind !== 'pointer') return
  if (activePanPointerId !== null && ev.pointerId !== activePanPointerId) return
  finishCanvasPanGesture(ev.clientX, ev.clientY)
}

function onWindowMousePanMove(ev: MouseEvent) {
  if (panInputKind !== 'mouse') return
  updateCanvasPanMove(ev.clientX, ev.clientY)
}

function onWindowMousePanEnd(ev: MouseEvent) {
  if (panInputKind !== 'mouse') return
  finishCanvasPanGesture(ev.clientX, ev.clientY)
}

function attachCanvasResizeObserver() {
  if (canvasResizeObserver) {
    canvasResizeObserver.disconnect()
    canvasResizeObserver = null
  }
  if (typeof ResizeObserver === 'undefined' || !flowScrollEl.value) return
  canvasResizeObserver = new ResizeObserver((entries) => {
    const entry = entries[0]
    if (!entry) return
    const { width, height } = entry.contentRect
    if (width > 40 && height > 40 && (!hasInitialCanvasFit || pendingCaseAutoFit) && store.flowGraph.nodes.length > 0) {
      hasInitialCanvasFit = true
      pendingCaseAutoFit = false
      resetCanvasTopCenter()
    }
  })
  canvasResizeObserver.observe(flowScrollEl.value)
}

watch(
  () => store.flowGraph,
  (fg) => {
    if (!fg || !Array.isArray(fg.nodes) || fg.nodes.length === 0) return
    if (pendingCaseAutoFit || !hasInitialCanvasFit) {
      nextTick(() => {
        if (centerViewMode.value === 'flowchart' && flowScrollEl.value && flowScrollEl.value.clientWidth > 40) {
          pendingCaseAutoFit = false
          hasInitialCanvasFit = true
          resetCanvasTopCenter()
        }
      })
    }
  },
  { immediate: true }
)

watch(
  () => centerViewMode.value,
  (mode) => {
    if (mode === 'flowchart') {
      nextTick(() => {
        attachCanvasResizeObserver()
        if ((pendingCaseAutoFit || !hasInitialCanvasFit) && store.flowGraph.nodes.length > 0) {
          pendingCaseAutoFit = false
          hasInitialCanvasFit = true
          resetCanvasTopCenter()
        }
      })
    }
  }
)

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

    const posA = nodeDisplayPos(a)
    const posB = nodeDisplayPos(b)

    let x1 = posA.x
    let y1 = posA.y + boxHalfH(a)
    if (a.kind === 'condition' && e.label === '满足') {
      x1 = posA.x - 74
      y1 = posA.y + 15
    } else if (a.kind === 'condition' && e.label === '不满足') {
      x1 = posA.x + 74
      y1 = posA.y + 15
    }

    const x2 = posB.x
    const y2 = posB.y - boxHalfH(b) - 2
    const midY = (y1 + y2) / 2
    const path = `M ${x1} ${y1} C ${x1} ${midY}, ${x2} ${midY}, ${x2} ${y2}`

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
  if (state === 'taken') return '#DCFCE7'
  if (state === 'skipped') return '#F1F5F9'
  return label === '满足' ? '#F0FDF4' : '#FFF7ED'
}

function edgeLabelStroke(label: string, state: 'taken' | 'skipped' | 'neutral'): string {
  if (state === 'taken') return '#16A34A'
  if (state === 'skipped') return '#CBD5E1'
  return label === '满足' ? '#16A34A' : '#EA580C'
}

function edgeLabelTextColor(label: string, state: 'taken' | 'skipped' | 'neutral'): string {
  if (state === 'taken') return '#15803D'
  if (state === 'skipped') return '#94A3B8'
  return label === '满足' ? '#15803D' : '#C2410C'
}

function conditionDecisionBadge(condId: string): string {
  const dec = store.activeRun.branch_decisions?.[condId]
  if (!dec) return '条件分支'
  return `已命中: ${dec.edge_label}`
}

// World Coordinate Conversion & Node Dragging with Reorder Detection
const draggingNode = ref<FlowGraphNode | null>(null)
let dragStartMouseX = 0
let dragStartMouseY = 0
let dragStartNodeX = 0
let dragStartNodeY = 0
let dragMoved = false
let dragInitialScopeSig = ''
let dragRowDisplaySnapshot: Array<{ node: FlowGraphNode; dispX: number }> = []

function computeScopeOrderSignature(stage: string, parentIfId = '', parentIfBranch = ''): string {
  return store.flowGraph.nodes
    .filter(
      n =>
        n.stage === stage &&
        n.kind !== 'stage_header' &&
        n.kind !== 'join' &&
        (n.parent_if_id || '') === parentIfId &&
        (n.parent_if_branch || '') === parentIfBranch
    )
    .slice()
    .sort((a, b) => {
      if (Math.abs(a.y - b.y) > 5) return a.y - b.y
      return a.x - b.x
    })
    .map(n => n.id)
    .join(',')
}

function clientToSvgPoint(ev: MouseEvent): { x: number; y: number } {
  const el = flowSvgEl.value || flowScrollEl.value
  if (!el) return { x: ev.clientX, y: ev.clientY }
  const rect = el.getBoundingClientRect()
  const s = Math.max(0.1, canvasScale.value)
  return {
    x: (ev.clientX - rect.left - canvasPanX.value) / s,
    y: (ev.clientY - rect.top - canvasPanY.value) / s
  }
}

function detachWindowNodeDragListeners() {
  window.removeEventListener('mousemove', onDragMove, true)
  window.removeEventListener('mouseup', onDragEnd, true)
}

function onNodeMouseDown(ev: MouseEvent, fn: FlowGraphNode) {
  if (ev.button === 1 || isSpacePressed.value) {
    return
  }
  if (ev.button !== 0) return
  ev.stopPropagation()

  selectedNodeId.value = fn.id
  if (fn.kind === 'stage_header' || fn.kind === 'join') return

  const dispPos = nodeDisplayPos(fn)
  dragRowDisplaySnapshot = store.flowGraph.nodes
    .filter(n => Math.abs(n.y - fn.y) <= 8)
    .map(n => ({ node: n, dispX: nodeDisplayX(n) }))

  const pt = clientToSvgPoint(ev)
  draggingNode.value = fn
  dragStartMouseX = pt.x
  dragStartMouseY = pt.y
  dragStartNodeX = dispPos.x
  dragStartNodeY = dispPos.y
  dragMoved = false
  dragInitialScopeSig = computeScopeOrderSignature(
    fn.stage,
    fn.parent_if_id || '',
    fn.parent_if_branch || ''
  )

  detachWindowNodeDragListeners()
  window.addEventListener('mousemove', onDragMove, true)
  window.addEventListener('mouseup', onDragEnd, true)
}

function onDragMove(ev: MouseEvent) {
  if (!draggingNode.value) return
  const pt = clientToSvgPoint(ev)
  const dx = pt.x - dragStartMouseX
  const dy = pt.y - dragStartMouseY
  if (!dragMoved && Math.hypot(dx, dy) < 5) return
  if (!dragMoved) {
    for (const item of dragRowDisplaySnapshot) {
      item.node.x = item.dispX
    }
    dragMoved = true
  }
  draggingNode.value.x = Math.round(dragStartNodeX + dx)
  draggingNode.value.y = Math.max(36, Math.round(dragStartNodeY + dy))
}

async function onDragEnd() {
  detachWindowNodeDragListeners()
  const dragged = draggingNode.value
  const wasMoved = dragMoved
  draggingNode.value = null
  dragMoved = false
  dragRowDisplaySnapshot = []
  if (!dragged || !wasMoved) return

  const nextSig = computeScopeOrderSignature(
    dragged.stage,
    dragged.parent_if_id || '',
    dragged.parent_if_branch || ''
  )
  if (nextSig !== dragInitialScopeSig) {
    await store.syncFlowToDsl()
  }
}

function onNodeClick(fn: FlowGraphNode) {
  selectedNodeId.value = fn.id
  selectedWatcherId.value = ''
  syncScriptHighlightToNode(fn)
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

  const isCond = target.kind === 'condition'
  const confirmed = await requestConfirm({
    title: isCond ? `确认删除条件分支 [${target.id}]？` : `确认删除流程节点 [${target.id}]？`,
    message: isCond
      ? '删除条件分支将同时移除其「满足 / 不满足」子分支内的全部关联步骤节点，是否继续？'
      : `即将从「${target.stage}」阶段移除节点 [${target.id}]（${sanitizeDisplayText(target.label)}），是否继续？`,
    impactDetail: isCond
      ? `受影响范围: 条件节点 [${target.id}] 及其下属子分支与汇合块`
      : target.parent_parallel_meta?.expanded_from_list
        ? `只从批量任务 [${target.parent_parallel_id}] 移除主机 [${target.node_name}]。角色定义、其他断言和订阅保持原样，请核对它们的目标主机。`
        : `目标节点: ${target.node_name || '中心控制端'} · 所属阶段: ${target.stage}`,
    tone: 'danger',
    confirmText: '确认删除'
  })
  if (!confirmed) return

  const removeIds = new Set<string>([target.id])
  if (target.kind === 'condition') {
    removeIds.add(target.join_id || `JOIN_${target.id}`)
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
  if (modalVisible.value || watcherModalVisible.value) return
  if (ev.key !== 'Delete' && ev.key !== 'Backspace') return
  const activeTag = (document.activeElement?.tagName || '').toUpperCase()
  if (['INPUT', 'TEXTAREA', 'SELECT'].includes(activeTag)) return
  if (canDeleteSelected.value) {
    ev.preventDefault()
    deleteSelectedNode()
  }
}

function isEditableActiveTarget(target?: EventTarget | null): boolean {
  const el = (target as HTMLElement | null) || (document.activeElement as HTMLElement | null)
  if (!el) return false
  const tag = (el.tagName || '').toUpperCase()
  if (tag === 'INPUT' || tag === 'TEXTAREA' || tag === 'SELECT') return true
  return Boolean(el.isContentEditable)
}

function onGlobalWindowKeyDown(ev: KeyboardEvent) {
  if (store.activeTab !== 'editor') return
  if (
    ev.code === 'Space' &&
    !ev.ctrlKey &&
    !ev.metaKey &&
    !ev.altKey &&
    centerViewMode.value === 'flowchart' &&
    !modalVisible.value &&
    !watcherModalVisible.value &&
    !isEditableActiveTarget(ev.target)
  ) {
    ev.preventDefault()
    isSpacePressed.value = true
    return
  }
  const mod = ev.ctrlKey || ev.metaKey
  if (!mod) return
  if (ev.key === 's' || ev.key === 'S') {
    ev.preventDefault()
    handleSave()
    return
  }
  if (ev.key === 'Enter') {
    if (modalVisible.value || watcherModalVisible.value) return
    ev.preventDefault()
    if (!store.activeRun.running) {
      handleRun(false)
    }
  }
}

function onGlobalWindowKeyUp(ev: KeyboardEvent) {
  if (ev.code === 'Space') {
    isSpacePressed.value = false
  }
}

function onGlobalWindowBlur() {
  isSpacePressed.value = false
}

onMounted(() => {
  window.addEventListener('keydown', onGlobalWindowKeyDown)
  window.addEventListener('keyup', onGlobalWindowKeyUp)
  window.addEventListener('blur', onGlobalWindowBlur)
  nextTick(() => {
    attachCanvasResizeObserver()
    if (store.flowGraph.nodes.length > 0 && flowScrollEl.value && flowScrollEl.value.clientWidth > 40) {
      pendingCaseAutoFit = false
      hasInitialCanvasFit = true
      resetCanvasTopCenter()
    }
  })
})

onBeforeUnmount(() => {
  window.removeEventListener('keydown', onGlobalWindowKeyDown)
  window.removeEventListener('keyup', onGlobalWindowKeyUp)
  window.removeEventListener('blur', onGlobalWindowBlur)
  detachWindowPanListeners()
  detachWindowNodeDragListeners()
  if (canvasResizeObserver) {
    canvasResizeObserver.disconnect()
    canvasResizeObserver = null
  }
})

function localizePathToTargetHost(rawOrCanonPath: string, targetHost: string): string {
  const trimmed = String(rawOrCanonPath || '').trim()
  if (!trimmed || !targetHost) return trimmed
  if (trimmed.startsWith('/root/')) {
    const rest = trimmed.slice('/root/'.length)
    const slash = rest.indexOf('/')
    return slash >= 0 ? `/root/${targetHost}${rest.slice(slash)}` : `/root/${targetHost}`
  }
  if (trimmed.startsWith('/')) {
    const rest = trimmed.slice(1)
    const slash = rest.indexOf('/')
    return slash >= 0 ? `/root/${targetHost}${rest.slice(slash)}` : `/root/${targetHost}`
  }
  return trimmed
}

async function handleModalSubmit(payload: {
  node: FlowGraphNode
  branchPlacement: 'main' | 'then' | 'else'
  batchEditMode?: 'single' | 'batch_sync' | 'split_parallel'
  batchSyncToleranceMs?: number
}) {
  const { node: edited, branchPlacement, batchEditMode, batchSyncToleranceMs } = payload

  if (modalMode.value === 'edit' && modalTargetNode.value) {
    const oldId = modalTargetNode.value.id
    const parId = modalTargetNode.value.parent_parallel_id
    const isExpandedBatch = Boolean(parId && modalTargetNode.value.parent_parallel_meta?.expanded_from_list)
    const idx = store.flowGraph.nodes.findIndex(n => n.id === oldId)
    if (idx >= 0) {
      if (isExpandedBatch && batchEditMode === 'split_parallel') {
        if (edited.spec) {
          delete edited.spec._list_param_name
          if (typeof edited.spec._raw_node_ref === 'string' && edited.spec._raw_node_ref.includes('[')) {
            delete edited.spec._raw_node_ref
          }
          edited.spec.group_kind = 'parallel_group'
        }
        store.flowGraph.nodes[idx] = edited
        for (const sib of store.flowGraph.nodes) {
          if (sib.parent_parallel_id === parId) {
            sib.parent_parallel_meta = {
              ...(sib.parent_parallel_meta || {}),
              expanded_from_list: false
            }
            if (sib.spec) {
              delete sib.spec._list_param_name
              if (typeof sib.spec._raw_node_ref === 'string' && sib.spec._raw_node_ref.includes('[')) {
                delete sib.spec._raw_node_ref
              }
              sib.spec.group_kind = 'parallel_group'
            }
          }
        }
      } else if (isExpandedBatch && batchEditMode !== 'split_parallel') {
        const prevMeta = modalTargetNode.value.parent_parallel_meta || {}
        const nextMeta: Record<string, any> = JSON.parse(JSON.stringify(prevMeta))
        const nextSync = Math.max(0, Math.round(Number(batchSyncToleranceMs ?? prevMeta.sync_tolerance_ms ?? 0)))
        if (nextSync > 0) {
          if (Number(prevMeta.sync_tolerance_ms || 0) !== nextSync) {
            delete nextMeta._tpl_sync
          }
          nextMeta.sync_tolerance_ms = nextSync
        } else {
          delete nextMeta.sync_tolerance_ms
          delete nextMeta._tpl_sync
        }
        if (edited.spec?.time_window) {
          nextMeta.time_window = JSON.parse(JSON.stringify(edited.spec.time_window))
        } else {
          delete nextMeta.time_window
        }

        const stageChanged = edited.stage !== modalTargetNode.value.stage
        let stageBaseY = 80
        if (stageChanged) {
          const stgNodes = store.flowGraph.nodes.filter(n => n.stage === edited.stage)
          stageBaseY = stgNodes.reduce((acc, n) => Math.max(acc, n.y), 80) + 42
          for (const n of store.flowGraph.nodes) {
            if (n.parent_parallel_id !== parId && n.y >= stageBaseY) n.y += 84
          }
        }

        let updatedTemplateSpec: Record<string, any> | null = null
        for (const sib of store.flowGraph.nodes) {
          if (sib.parent_parallel_id !== parId) continue
          const sibHost = sib.node_name || sib.spec?.node_name || edited.node_name || ''
          const clonedSpec: Record<string, any> = JSON.parse(JSON.stringify(edited.spec || {}))
          clonedSpec.step_id = sib.id
          clonedSpec._auto_id = true
          clonedSpec.node_name = sibHost
          if (sib.spec?._raw_node_ref) clonedSpec._raw_node_ref = sib.spec._raw_node_ref
          if (sib.spec?._list_param_name) clonedSpec._list_param_name = sib.spec._list_param_name
          if (clonedSpec.path) {
            clonedSpec.path = localizePathToTargetHost(clonedSpec.path, sibHost)
          }
          if (Array.isArray(clonedSpec.operations)) {
            for (const op of clonedSpec.operations) {
              if (op?.path) op.path = localizePathToTargetHost(op.path, sibHost)
            }
          }
          sib.kind = edited.kind
          sib.label = edited.label
          if (stageChanged) {
            sib.stage = edited.stage
            sib.y = stageBaseY
            delete sib.parent_if_id
            delete sib.parent_if_branch
          }
          sib.spec = clonedSpec
          if (!updatedTemplateSpec) {
            updatedTemplateSpec = JSON.parse(JSON.stringify(clonedSpec))
          }
          sib.parent_parallel_meta = JSON.parse(JSON.stringify({
            ...nextMeta,
            ...(updatedTemplateSpec ? { list_template: updatedTemplateSpec } : {})
          }))
        }
      } else {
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
      }
      if (oldId !== edited.id) {
        for (const n of store.flowGraph.nodes) {
          if (n.spec?.time_window?.after_step_id === oldId) {
            n.spec.time_window.after_step_id = edited.id
          }
        }
      }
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
  if (fn.kind === 'stage_header') return '#1E293B'
  if (fn.kind === 'join') return '#F1F5F9'
  if (store.activeRun.debug?.is_paused && store.activeRun.debug?.step_id === fn.id) return '#FEF3C7'
  const st = store.activeRun.step_statuses?.[fn.id]?.status
  if (st === 'running') return '#EFF6FF'
  if (st === 'passed') return '#F0FDF4'
  if (st === 'failed') return '#FEF2F2'
  if (fn.kind === 'condition') return '#FFFBEB'
  if (fn.kind === 'fault') return '#FFF7ED'
  if (fn.kind === 'assertion') return '#F0FDF4'
  return '#FFFFFF'
}

function nodeStroke(fn: FlowGraphNode): string {
  if (fn.kind === 'stage_header') return '#0F172A'
  if (store.activeRun.debug?.is_paused && store.activeRun.debug?.step_id === fn.id) return '#D97706'
  const bState = nodeBranchState(fn)
  const st = store.activeRun.step_statuses?.[fn.id]?.status
  if (st === 'running') return '#1D6FE2'
  if (st === 'failed') return '#DC2626'
  if (bState === 'taken' || st === 'passed') return '#16A34A'
  if (fn.kind === 'condition') return '#D97706'
  if (fn.kind === 'join') return '#94A3B8'
  if (fn.kind === 'fault') return '#EA580C'
  if (fn.kind === 'assertion') return '#16A34A'
  return '#94A3B8'
}

function nodeStrokeWidth(fn: FlowGraphNode): number {
  if (isCurrentOrPaused(fn.id)) return 2.6
  if (nodeBranchState(fn) === 'taken') return 2.2
  return 1.4
}

function nodeTooltip(fn: FlowGraphNode): string {
  const cleanLabel = sanitizeDisplayText(fn.label)
  if (fn.kind === 'condition') {
    const dec = store.activeRun.branch_decisions?.[fn.id]
    const decStr = dec ? `\n运行期求值: ${dec.edge_label} (${sanitizeDisplayText(dec.detail)})` : ''
    return `[${fn.id}] 条件分支: ${cleanLabel}${decStr}\n(双击可编辑条件表达式)`
  }
  const lines = [`[${fn.id}] ${cleanLabel}`]
  const tw = nodeTimeWindowText(fn, false)
  if (tw) lines.push(`时序约束: ${tw}`)
  const obs = nodeObserveText(fn, false)
  if (obs) lines.push(`观察期设置: ${obs}`)
  const detail = store.activeRun.step_statuses?.[fn.id]?.detail
  if (detail) lines.push(sanitizeDisplayText(detail))
  return lines.join('\n')
}

function kindLabel(k: string): string {
  if (k === 'assertion') return '断言'
  if (k === 'fault') return '故障'
  if (k === 'wait') return '等待'
  if (k === 'condition') return '分支'
  if (k === 'retrieve') return '读取'
  return '操作'
}

function kindBadgeColor(k: string): string {
  if (k === 'assertion') return '#15803D'
  if (k === 'fault') return '#C2410C'
  if (k === 'condition') return '#B45309'
  if (k === 'wait') return '#6D28D9'
  if (k === 'retrieve') return '#0284C7'
  return '#475569'
}

function truncateLabel(s: string, maxLen: number): string {
  if (!s) return ''
  return s.length > maxLen ? s.slice(0, maxLen - 1) + '…' : s
}

function jumpToDiagnostic(d: CompilerDiagnostic) {
  showScriptPane.value = true
  highlightedScriptLine.value = d.line
  nextTick(() => {
    dslEditorRef.value?.scrollToLine(d.line, true)
    dslEditorRef.value?.jumpToLine(d.line, d.column || 1)
  })
}

function resolveTemplateNodeName(): string {
  return pickDefaultNodeName(
    store.knownNodeNames,
    store.selectedNodeName !== 'ALL' ? store.selectedNodeName : undefined
  ) || 'node_1'
}

function insertSelectedTreePath() {
  if (!store.selectedTreePath) return
  const n = store.selectedTreeNode
  const owner = n?.platform || resolveTemplateNodeName()
  if (n?.resourceType === 'Command') {
    store.appendDslSnippet(
      `  task S_NEW on ${owner} {\n` +
      `    exec ${toNodeLocalDslPath(store.selectedTreePath)}\n` +
      `  }`
    )
  } else {
    store.appendDslSnippet(
      `  assert A_NEW (${toShortDslGlobalPath(store.selectedTreePath)} == 1) within 5s`
    )
  }
}

function insertConditionTemplate() {
  const node = resolveTemplateNodeName()
  const attrPath = toShortDslGlobalPath(pickDefaultSuggestionPath(store.globalResourcePaths, node, 'readable'))
  const clearPath = toNodeLocalDslPath(pickDefaultSuggestionPath(store.globalResourcePaths, node, 'command'))
  store.appendDslSnippet(
    `  if IF_CHK (${attrPath} == 1) {\n` +
    `    assert T_OK (/${node}/测试站组件/网络链路控制/当前激活故障数 == 0)\n` +
    `  } else {\n` +
    `    task T_FIX on ${node} {\n` +
    `      exec ${clearPath}\n` +
    `    }\n` +
    `  }`
  )
}

function insertAssertionTemplate() {
  const node = resolveTemplateNodeName()
  const attrPath = toShortDslGlobalPath(pickDefaultSuggestionPath(store.globalResourcePaths, node, 'readable'))
  store.appendDslSnippet(`  assert A_CHK (${attrPath} == 1) within 5s`)
}

function formatFaultArgEntry(
  name: string,
  rawType: string | undefined,
  rawDefault: unknown
): string | null {
  const type = (rawType || '').trim()
  const hasDefault = rawDefault !== undefined && rawDefault !== null && rawDefault !== ''

  if (type === 'Int') {
    let num = hasDefault ? Number(rawDefault) : NaN
    if (!Number.isFinite(num)) {
      if (name === 'duration_ms') num = 5000
      else if (name === 'delay_ms') num = 100
      else if (name === 'jitter_ms') num = 15
      else num = 0
    } else if (num <= 0) {
      if (name === 'duration_ms') num = 5000
      else if (name === 'delay_ms') num = 100
      else if (name === 'jitter_ms') num = 15
    }
    return `${name}: ${Math.trunc(num)}`
  }

  if (type === 'Double') {
    let num = hasDefault ? Number(rawDefault) : NaN
    if (!Number.isFinite(num)) {
      num = name === 'loss_pct' ? 5.0 : 0.0
    } else if (num <= 0 && name === 'loss_pct') {
      num = 5.0
    }
    const lit = Number.isInteger(num) ? `${num}.0` : String(num)
    return `${name}: ${lit}`
  }

  if (type === 'Bool') {
    const boolVal = hasDefault
      ? rawDefault === true || rawDefault === 'true' || rawDefault === 1
      : true
    return `${name}: ${boolVal ? 'true' : 'false'}`
  }

  if (!hasDefault) {
    if (name === 'duration_ms') return `${name}: 5000`
    if (name === 'delay_ms') return `${name}: 100`
    if (name === 'jitter_ms') return `${name}: 15`
    if (name === 'loss_pct') return `${name}: 5.0`
    return null
  }

  return `${name}: ${JSON.stringify(String(rawDefault))}`
}

function insertFaultTemplate() {
  const node = resolveTemplateNodeName()
  const faultPath = pickDefaultSuggestionPath(store.globalResourcePaths, node, 'fault')
  const cmdMeta = store.globalResourcePaths.find(
    s => s.path === faultPath && s.resourceType === 'Command'
  )
  const isProcFault = /进程|容器|服务单元/.test(faultPath)

  let argsLiteral: string
  if (Array.isArray(cmdMeta?.paramDefs)) {
    if (cmdMeta.paramDefs.length === 0) {
      argsLiteral = '{}'
    } else {
      const entries: string[] = []
      for (const p of cmdMeta.paramDefs) {
        const entry = formatFaultArgEntry(p.name, p.type, p.default)
        if (entry) entries.push(entry)
      }
      argsLiteral = entries.length > 0 ? `{ ${entries.join(', ')} }` : '{}'
    }
  } else if (cmdMeta?.params && typeof cmdMeta.params === 'object') {
    const pairs = Object.entries(cmdMeta.params)
    if (pairs.length === 0) {
      argsLiteral = '{}'
    } else {
      const entries: string[] = []
      for (const [pName, pType] of pairs) {
        const entry = formatFaultArgEntry(pName, pType, undefined)
        if (entry) entries.push(entry)
      }
      argsLiteral = entries.length > 0 ? `{ ${entries.join(', ')} }` : '{}'
    }
  } else if (/停止|重启|恢复|清除/.test(faultPath)) {
    argsLiteral = '{}'
  } else if (isProcFault || /断连/.test(faultPath)) {
    argsLiteral = '{ duration_ms: 5000 }'
  } else {
    argsLiteral = '{ delay_ms: 100, jitter_ms: 15, loss_pct: 5.0, duration_ms: 5000 }'
  }

  const baseId = isProcFault ? 'F_PROC' : 'F_NET'
  const usedIds = new Set(allUsedIds.value)
  const dsl = store.dslText || ''
  const isStepIdUsed = (id: string) =>
    usedIds.has(id) ||
    new RegExp(`(?:^|\\s)(?:task|assert|if|parallel|when|optional|步骤|如果|并行)\\s+${escapeRegExp(id)}\\b`).test(dsl)

  let stepId = baseId
  if (isStepIdUsed(stepId)) {
    let seq = 2
    while (isStepIdUsed(`${baseId}_${seq}`)) {
      seq++
    }
    stepId = `${baseId}_${seq}`
  }

  const localFaultPath = toNodeLocalDslPath(faultPath)
  const withClause = argsLiteral && argsLiteral !== '{}' ? ` with ${argsLiteral}` : ''
  store.appendDslSnippet(
    `  task ${stepId} on ${node} {\n` +
    `    exec ${localFaultPath}${withClause}\n` +
    `  }`
  )
}
</script>

<style scoped>
.editor-view {
  position: relative;
  flex: 1;
  display: flex;
  flex-direction: column;
  overflow: hidden;
  outline: none;
  background: var(--bg-primary);
}

/* Top Streamlined Toolbar */
.editor-toolbar {
  padding: 7px 12px;
  background: #FFFFFF;
  border-bottom: 1px solid #E2E8F0;
  display: flex;
  align-items: center;
  justify-content: space-between;
  flex-wrap: wrap;
  gap: 8px;
  flex-shrink: 0;
}

.tb-group {
  display: flex;
  align-items: center;
  gap: 6px;
  flex-wrap: wrap;
}

.current-case-pill {
  display: inline-flex;
  align-items: center;
  gap: 6px;
  padding: 3px 9px 3px 5px;
  background: #F8FAFC;
  border: 1px solid #E2E8F0;
  border-radius: 6px;
}

.ccp-code {
  font-family: var(--font-mono);
  font-size: 11px;
  font-weight: 700;
  color: #1D6FE2;
  background: #EFF6FF;
  border: 1px solid #BFDBFE;
  padding: 1px 6px;
  border-radius: 4px;
}

.ccp-title {
  font-size: 12px;
  font-weight: 600;
  color: #0F172A;
}

.dirty-status-pill {
  display: inline-flex;
  align-items: center;
  height: 24px;
  padding: 0 8px;
  border-radius: 999px;
  font-size: 11px;
  font-weight: 700;
  letter-spacing: 0.2px;
  white-space: nowrap;
  user-select: none;
  transition: all 0.16s ease;
}

.dirty-status-pill.is-dirty {
  background: #FEF3C7;
  border: 1px solid #F59E0B;
  color: #B45309;
}

.dirty-status-pill.is-clean {
  background: #F0FDF4;
  border: 1px solid #BBF7D0;
  color: #15803D;
}

/* Leftover / Active Session Recovery Notice Strip */
.session-recovery-strip {
  padding: 6px 12px;
  background: linear-gradient(90deg, #FFFBEB 0%, #EFF6FF 100%);
  border-bottom: 1px solid #FCD34D;
  display: flex;
  align-items: center;
  justify-content: space-between;
  flex-wrap: wrap;
  gap: 8px;
  flex-shrink: 0;
}

.srs-left {
  display: flex;
  align-items: center;
  gap: 8px;
  font-size: 12px;
  color: #92400E;
}

.srs-left strong {
  color: #0F172A;
  font-weight: 700;
}

.srs-dot {
  width: 8px;
  height: 8px;
  border-radius: 50%;
  background: #F59E0B;
  box-shadow: 0 0 0 3px rgba(245, 158, 11, 0.22);
  flex-shrink: 0;
}

.srs-actions {
  display: flex;
  align-items: center;
  gap: 6px;
  flex-wrap: wrap;
}

.srs-btn {
  height: 25px;
  padding: 0 10px;
  border-radius: 4px;
  font-size: 11.5px;
  font-weight: 600;
  cursor: pointer;
  transition: all 0.14s ease;
}

.srs-btn.takeover {
  background: #1D6FE2;
  border: 1px solid #1D6FE2;
  color: #FFFFFF;
}

.srs-btn.takeover:hover {
  background: #1558B8;
}

.srs-btn.terminate {
  background: #FFFFFF;
  border: 1px solid #F59E0B;
  color: #B45309;
}

.srs-btn.terminate:hover:not(:disabled) {
  background: #FEF3C7;
  border-color: #D97706;
  color: #92400E;
}

.srs-btn:disabled {
  opacity: 0.55;
  cursor: not-allowed;
}

/* Prominent Run-Failure Inline Callout Bar */
.run-error-banner {
  padding: 6px 12px;
  background: #FEF2F2;
  border-bottom: 1px solid #FCA5A5;
  display: flex;
  align-items: center;
  justify-content: space-between;
  flex-wrap: wrap;
  gap: 8px;
  flex-shrink: 0;
}

.reb-left {
  display: flex;
  align-items: center;
  gap: 8px;
  min-width: 0;
}

.reb-badge {
  font-size: 11px;
  font-weight: 700;
  padding: 1px 7px;
  border-radius: 4px;
  background: #DC2626;
  color: #FFFFFF;
  flex-shrink: 0;
}

.reb-msg {
  font-size: 12px;
  font-weight: 600;
  color: #991B1B;
}

.reb-actions {
  display: flex;
  align-items: center;
  gap: 6px;
  flex-shrink: 0;
}

.reb-jump-btn {
  height: 24px;
  padding: 0 9px;
  border-radius: 4px;
  border: 1px solid #F87171;
  background: #FFFFFF;
  color: #DC2626;
  font-size: 11px;
  font-weight: 600;
  cursor: pointer;
}

.reb-jump-btn:hover {
  background: #FEE2E2;
}

.reb-close-btn {
  width: 24px;
  height: 24px;
  border: 1px solid transparent;
  border-radius: 4px;
  background: transparent;
  color: #B91C1C;
  font-size: 12px;
  cursor: pointer;
}

.reb-close-btn:hover {
  background: #FEE2E2;
  border-color: #FCA5A5;
}

.tb-divider {
  width: 1px;
  height: 18px;
  background: #E2E8F0;
  margin: 0 2px;
}

.save-as-wrap {
  position: relative;
}

.save-as-popover {
  position: absolute;
  top: calc(100% + 5px);
  left: 0;
  z-index: var(--z-popover, 220);
  background: #FFFFFF;
  border: 1px solid #CBD5E1;
  border-radius: 6px;
  padding: 6px;
  box-shadow: var(--shadow-md);
  display: flex;
  align-items: center;
  gap: 6px;
}

.tb-select,
.tb-input {
  height: 28px;
  background: #FFFFFF;
  border: 1px solid #CBD5E1;
  color: #0F172A;
  padding: 0 8px;
  border-radius: var(--radius-sm);
  font-size: 12px;
}

.tb-select:focus,
.tb-input:focus {
  outline: none;
  border-color: #1D6FE2;
}

.tb-input {
  width: 185px;
  font-family: var(--font-mono);
}

.mode-seg-group {
  display: inline-flex;
  background: #F1F5F9;
  border: 1px solid #CBD5E1;
  border-radius: 6px;
  padding: 2px;
  gap: 2px;
}

.mode-seg-btn {
  height: 24px;
  padding: 0 11px;
  border: none;
  background: transparent;
  color: #475569;
  font-size: 12px;
  font-weight: 600;
  border-radius: 4px;
  cursor: pointer;
  transition: all 0.15s ease;
}

.mode-seg-btn:hover {
  color: #0F172A;
}

.mode-seg-btn.active {
  background: #FFFFFF;
  color: #1D6FE2;
  box-shadow: var(--shadow-sm);
}

.ed-btn {
  display: inline-flex;
  align-items: center;
  gap: 5px;
  height: 28px;
  padding: 0 10px;
  border: 1px solid #CBD5E1;
  background: #FFFFFF;
  color: #334155;
  border-radius: var(--radius-sm);
  font-size: 12px;
  font-weight: 500;
  cursor: pointer;
  white-space: nowrap;
  transition: background-color 0.15s ease, border-color 0.15s ease, color 0.15s ease;
}
.ed-btn:hover:not(:disabled) {
  border-color: #1D6FE2;
  color: #1D6FE2;
  background: #F8FAFC;
}
.ed-btn.active {
  background: #EFF6FF;
  border-color: #93C5FD;
  color: #1D6FE2;
  font-weight: 600;
}
.ed-btn.primary-mini {
  background: #1D6FE2;
  border-color: #1D6FE2;
  color: #FFFFFF;
  white-space: nowrap;
}
.ed-btn.primary-mini:hover {
  background: #1558B8;
  color: #FFFFFF;
}
.ed-btn:disabled {
  opacity: 0.48;
  cursor: not-allowed;
}
.ed-btn.watcher-add-btn {
  border-color: #FCD34D;
  background: #FFFBEB;
  color: #B45309;
  font-weight: 600;
}
.ed-btn.watcher-add-btn:hover:not(:disabled) {
  border-color: #F59E0B;
  background: #FEF3C7;
  color: #92400E;
}
.ed-btn.run-btn {
  background: #16A34A;
  border-color: #15803D;
  color: #FFFFFF;
  font-weight: 700;
  padding: 0 13px;
}
.ed-btn.run-btn:hover:not(:disabled) {
  background: #15803D;
  border-color: #166534;
  color: #FFFFFF;
}
.ed-btn.step-btn {
  background: #FFF7ED;
  border-color: #FB923C;
  color: #C2410C;
  font-weight: 700;
}
.ed-btn.step-btn:hover:not(:disabled) {
  background: #FFEDD5;
  border-color: #EA580C;
  color: #9A3412;
}

/* Three-Column Main Workbench */
.editor-workbench {
  flex: 1;
  display: flex;
  min-height: 0;
  overflow: hidden;
}

/* Left Column: Testcase Library & Scenario Parameters */
.left-library-pane {
  width: 252px;
  min-width: 175px;
  flex-shrink: 0;
  background: #FFFFFF;
  display: flex;
  flex-direction: column;
  min-height: 0;
}

.lib-section {
  flex: 1;
  min-height: 120px;
  display: flex;
  flex-direction: column;
  overflow: hidden;
}

.param-section {
  height: 235px;
  min-height: 100px;
  flex-shrink: 0;
  display: flex;
  flex-direction: column;
  overflow: hidden;
  background: #FAFBFC;
}

.sec-hdr {
  padding: 8px 10px;
  background: #F8FAFC;
  border-bottom: 1px solid #E2E8F0;
  display: flex;
  align-items: center;
  justify-content: space-between;
  font-size: 12px;
  color: #0F172A;
  flex-shrink: 0;
}

.sec-count {
  font-size: 11px;
  color: #64748B;
  background: #EEF2F6;
  padding: 1px 6px;
  border-radius: 9px;
  font-weight: 600;
}

.lib-select-row {
  padding: 6px 8px 4px;
  flex-shrink: 0;
}

.lib-select-row .tb-select {
  width: 100%;
  font-family: var(--font-mono);
  font-size: 11.5px;
}

.case-card-list {
  flex: 1;
  overflow-y: auto;
  padding: 4px 8px 8px;
  display: flex;
  flex-direction: column;
  gap: 5px;
}

.case-lib-card {
  padding: 7px 9px;
  border-radius: 6px;
  border: 1px solid #E2E8F0;
  background: #FFFFFF;
  cursor: pointer;
  transition: all 0.14s ease;
  display: flex;
  flex-direction: column;
  gap: 3px;
}
.case-lib-card:hover {
  border-color: #93C5FD;
  background: #F8FAFC;
}
.case-lib-card.active {
  border-color: #1D6FE2;
  background: #EFF6FF;
  box-shadow: 0 1px 3px rgba(29, 111, 226, 0.1);
}

.clc-top {
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 6px;
}

.clc-badge {
  font-family: var(--font-mono);
  font-size: 10.5px;
  font-weight: 700;
  padding: 0.5px 6px;
  border-radius: 4px;
  background: #F1F5F9;
  color: #475569;
}
.clc-badge.standard {
  background: #DBEAFE;
  color: #1E40AF;
}

.clc-active-tag {
  font-size: 10px;
  font-weight: 700;
  color: #1D6FE2;
}

.clc-name {
  font-size: 12px;
  font-weight: 600;
  color: #1E293B;
  line-height: 1.35;
}

.clc-id {
  font-family: var(--font-mono);
  font-size: 10.5px;
  color: #64748B;
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: nowrap;
}

/* Scenario Parameter Form */
.param-hdr-actions {
  display: flex;
  align-items: center;
  gap: 4px;
}

.reset-param-btn {
  color: #B45309 !important;
  border-color: #FCD34D !important;
  background: #FFFBEB !important;
}

.reset-param-btn:hover:not(:disabled) {
  border-color: #F59E0B !important;
  background: #FEF3C7 !important;
}

.param-list {
  flex: 1;
  overflow-y: auto;
  padding: 6px 8px;
  display: flex;
  flex-direction: column;
  gap: 5px;
}

.param-item-wrap {
  display: flex;
  flex-direction: column;
  gap: 2px;
}

.param-row {
  display: flex;
  align-items: center;
  gap: 4px;
}

.param-key-inp,
.param-val-inp {
  height: 26px;
  background: #FFFFFF;
  border: 1px solid #CBD5E1;
  border-radius: 4px;
  padding: 0 6px;
  font-family: var(--font-mono);
  font-size: 11px;
  color: #0F172A;
  min-width: 0;
}
.param-key-inp:focus,
.param-val-inp:focus {
  outline: none;
  border-color: #1D6FE2;
}
.param-key-inp.is-invalid,
.param-val-inp.is-invalid {
  border-color: #DC2626 !important;
  background: #FEF2F2 !important;
  color: #991B1B;
}

.param-err-tip {
  font-size: 10.5px;
  color: #DC2626;
  line-height: 1.3;
  padding-left: 2px;
}

.param-key-inp {
  width: 132px;
  flex-shrink: 0;
  font-size: 10.5px;
  padding: 0 5px;
  font-weight: 600;
  color: #334155;
  background: #F8FAFC;
}

.param-val-inp {
  flex: 1;
}

.param-del-btn {
  width: 22px;
  height: 24px;
  flex-shrink: 0;
  border: 1px solid transparent;
  background: transparent;
  color: #94A3B8;
  border-radius: 4px;
  cursor: pointer;
  font-size: 11px;
}
.param-del-btn:hover {
  color: #DC2626;
  background: #FEF2F2;
  border-color: #FECACA;
}

.param-empty {
  padding: 10px;
  font-size: 11.5px;
  color: #64748B;
  line-height: 1.5;
}
.param-empty code {
  font-family: var(--font-mono);
  color: #334155;
  background: #F1F5F9;
  padding: 1px 4px;
  border-radius: 3px;
}

/* Center Column: Visual Canvas / Swimlane Precheck */
.flow-pane {
  flex: 1;
  min-width: 220px;
  overflow: hidden;
  display: flex;
  flex-direction: column;
  background: #F8FAFC;
}

/* Right Column: .tdsl Code Editor (Freely Resizable) */
.script-pane {
  width: 445px;
  min-width: 250px;
  overflow: hidden;
  flex-shrink: 0;
  display: flex;
  flex-direction: column;
  background: #FFFFFF;
}

@media (max-width: 900px) {
  .editor-workbench {
    flex-direction: column;
    overflow-y: auto;
  }
  .editor-workbench > :deep(.pane-splitter.is-vertical) {
    display: none;
  }
  .left-library-pane {
    width: 100% !important;
    max-height: 260px;
    border-bottom: 1px solid var(--border);
  }
  .flow-pane {
    min-height: 360px;
    flex: 0 0 380px;
  }
  .script-pane {
    width: 100% !important;
    min-height: 340px;
    flex: 0 0 360px;
    border-top: 1px solid var(--border);
  }
}

.script-hdr-left {
  display: flex;
  align-items: center;
  gap: 8px;
  flex-wrap: wrap;
}

.script-size-presets {
  display: inline-flex;
  align-items: center;
  gap: 3px;
  background: #F1F5F9;
  padding: 2px;
  border-radius: 5px;
  border: 1px solid #E2E8F0;
}

.sz-pill {
  padding: 1px 7px;
  font-size: 10.5px;
  font-weight: 600;
  border: none;
  border-radius: 3px;
  background: transparent;
  color: #475569;
  cursor: pointer;
  transition: all 0.14s ease;
}

.sz-pill:hover {
  background: #FFFFFF;
  color: #1D6FE2;
  box-shadow: 0 1px 2px rgba(15, 23, 42, 0.06);
}

.pane-hdr {
  padding: 6px 12px;
  background: #FFFFFF;
  border-bottom: 1px solid #E2E8F0;
  display: flex;
  align-items: center;
  justify-content: space-between;
  flex-wrap: wrap;
  gap: 6px;
  font-size: 12.5px;
  color: #0F172A;
  flex-shrink: 0;
}

.pane-title-col {
  display: flex;
  flex-direction: column;
  gap: 1px;
}

.pane-tip {
  font-size: 10.5px;
  color: #64748B;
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
  font-weight: 600;
  color: #1D6FE2;
  background: #EFF6FF;
  border: 1px solid #BFDBFE;
  padding: 1px 7px;
  border-radius: 10px;
}

/* Stage-level Background Event Triggers Strip (Light Theme) */
.watcher-strip {
  background: #FFFFFF;
  border-bottom: 1px solid #E2E8F0;
  display: flex;
  flex-direction: column;
  flex-shrink: 0;
}

.watcher-strip-hdr {
  padding: 5px 12px;
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 8px;
  cursor: pointer;
  user-select: none;
  background: #FAFBFC;
}
.watcher-strip-hdr:hover {
  background: #F1F5F9;
}

.ws-left,
.ws-right {
  display: flex;
  align-items: center;
  gap: 6px;
  flex-wrap: wrap;
}

.ws-caret {
  font-size: 11px;
  color: #B45309;
  width: 11px;
}

.ws-title {
  font-size: 11.5px;
  font-weight: 700;
  color: #92400E;
}

.ws-count {
  font-family: var(--font-mono);
  font-size: 10.5px;
  padding: 0 6px;
  border-radius: 9px;
  background: #F1F5F9;
  color: #64748B;
}
.ws-count.has-items {
  background: #FEF3C7;
  border: 1px solid #FCD34D;
  color: #B45309;
  font-weight: 700;
}

.ws-trig-pill {
  font-size: 10.5px;
  font-weight: 700;
  padding: 1px 7px;
  border-radius: 9px;
  background: #DCFCE7;
  border: 1px solid #86EFAC;
  color: #15803D;
}

.meta-chip {
  font-size: 10.5px;
  font-weight: 500;
  color: #475569;
  background: #F1F5F9;
  border: 1px solid #CBD5E1;
  padding: 1px 6px;
  border-radius: 4px;
}

.watcher-mini-add {
  color: #B45309 !important;
  border-color: #FCD34D !important;
  background: #FFFBEB !important;
}
.watcher-mini-add:hover {
  border-color: #F59E0B !important;
  background: #FEF3C7 !important;
}

.watcher-cards-wrap {
  max-height: 162px;
  overflow-y: auto;
  padding: 6px 12px 8px;
  display: flex;
  flex-direction: column;
  gap: 6px;
  background: #FFFFFF;
}

.watcher-empty {
  padding: 4px 12px 7px 26px;
  font-size: 11px;
  color: #64748B;
}

.watcher-card {
  padding: 6px 10px;
  border-radius: 6px;
  background: #FFFDF7;
  border: 1px solid #FDE68A;
  display: flex;
  flex-direction: column;
  gap: 3px;
  cursor: pointer;
  transition: border-color 0.16s ease, box-shadow 0.16s ease, background 0.16s ease;
}
.watcher-card:hover {
  border-color: #F59E0B;
  background: #FFFBEB;
}
.watcher-card.is-triggered {
  border-color: #16A34A;
  background: #F0FDF4;
}
.watcher-card.is-running {
  border-color: #1D6FE2;
  background: #EFF6FF;
}
.watcher-card.is-failed {
  border-color: #DC2626;
  background: #FEF2F2;
}
.watcher-card.is-armed {
  border-color: #F59E0B;
}
.watcher-card.is-selected {
  border-color: #1D6FE2;
  background: #EFF6FF;
  box-shadow: 0 0 0 2px rgba(29, 111, 226, 0.16);
}

.wc-top {
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 8px;
  flex-wrap: wrap;
}

.wc-badges {
  display: flex;
  align-items: center;
  gap: 6px;
  flex-wrap: wrap;
  font-size: 11px;
}

.wc-id {
  font-family: var(--font-mono);
  font-weight: 700;
  color: #B45309;
}

.wc-stage {
  font-size: 10px;
  font-weight: 700;
  padding: 0.5px 6px;
  border-radius: 3px;
}
.wc-stage.stg-setup {
  background: #E0F2FE;
  color: #1E40AF;
}
.wc-stage.stg-exec {
  background: #FEF3C7;
  color: #92400E;
}
.wc-stage.stg-cleanup {
  background: #F1F5F9;
  color: #475569;
}

.wc-mon {
  color: #334155;
  font-weight: 500;
}

.wc-delay {
  font-family: var(--font-mono);
  color: #0F766E;
  background: #CCFBF1;
  padding: 0 5px;
  border-radius: 3px;
}

.wc-status {
  font-size: 10.5px;
  font-weight: 700;
  padding: 0.5px 6px;
  border-radius: 8px;
}
.wc-status.triggered {
  background: #DCFCE7;
  color: #15803D;
  border: 1px solid #86EFAC;
}
.wc-status.running {
  background: #DBEAFE;
  color: #1D6FE2;
  border: 1px solid #93C5FD;
}
.wc-status.failed {
  background: #FEE2E2;
  color: #DC2626;
  border: 1px solid #FCA5A5;
}
.wc-status.armed {
  background: #FEF3C7;
  color: #B45309;
}
.wc-status.idle {
  color: #64748B;
}

.wc-actions {
  display: flex;
  align-items: center;
  gap: 4px;
}

.wc-btn {
  padding: 1px 7px;
  font-size: 10.5px;
  background: #FFFFFF;
  border: 1px solid #CBD5E1;
  color: #1D6FE2;
  border-radius: 3px;
  cursor: pointer;
}
.wc-btn:hover {
  border-color: #1D6FE2;
  background: #EFF6FF;
}
.wc-btn.danger {
  color: #DC2626;
  border-color: #FECACA;
}
.wc-btn.danger:hover {
  border-color: #DC2626;
  background: #FEF2F2;
}

.wc-cond {
  font-size: 11px;
  color: #1E293B;
  display: flex;
  align-items: baseline;
  gap: 5px;
  overflow: hidden;
}

.wc-kw {
  color: #B45309;
  font-weight: 700;
  flex-shrink: 0;
}

.wc-cond code {
  font-family: var(--font-mono);
  color: #0F766E;
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: nowrap;
}

.wc-act {
  font-size: 11px;
  display: flex;
  align-items: baseline;
  gap: 5px;
  overflow: hidden;
}

.wc-arrow {
  color: #1D6FE2;
  font-weight: 600;
  flex-shrink: 0;
}

.wc-act-text {
  font-family: var(--font-mono);
  color: #334155;
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: nowrap;
}

.wc-runtime-detail {
  font-size: 10.5px;
  font-family: var(--font-mono);
  color: #15803D;
  padding-top: 1px;
}

/* Interactive 2D Pan/Zoom Flowchart SVG Canvas */
.flow-canvas-viewport {
  position: relative;
  flex: 1;
  min-height: 0;
  overflow: hidden;
  background-color: #F8FAFC;
  background-image: radial-gradient(circle, #CBD5E1 1px, transparent 1px);
  background-size: 20px 20px;
  cursor: grab;
  touch-action: none;
  user-select: none;
}

.flow-canvas-viewport.is-panning {
  cursor: grabbing;
}

.flow-canvas-viewport.is-panning .flow-node-g {
  cursor: grabbing;
}

.flow-canvas-viewport.is-space-pan,
.flow-canvas-viewport.is-space-pan .flow-node-g {
  cursor: grab;
}

.flow-canvas-viewport.is-dragging-node,
.flow-canvas-viewport.is-dragging-node .flow-node-g {
  cursor: move;
}

.flow-svg {
  width: 100%;
  height: 100%;
  display: block;
  user-select: none;
}

.flow-node-g {
  cursor: pointer;
  transition: opacity 0.2s ease;
}

.flow-node-g.is-dimmed {
  opacity: 0.48;
}

.bp-toggle {
  cursor: pointer;
}

/* Floating Bottom-Right Canvas Pan/Zoom Control Pill */
.canvas-panzoom-toolbar {
  position: absolute;
  right: 14px;
  bottom: 14px;
  z-index: 18;
  display: inline-flex;
  align-items: center;
  gap: 3px;
  padding: 4px 6px;
  background: rgba(255, 255, 255, 0.96);
  border: 1px solid #CBD5E1;
  border-radius: 999px;
  box-shadow: 0 4px 14px rgba(15, 23, 42, 0.09), 0 1px 3px rgba(15, 23, 42, 0.06);
  backdrop-filter: blur(6px);
  cursor: default;
}

.pz-btn {
  height: 24px;
  padding: 0 8px;
  border: 1px solid transparent;
  border-radius: 999px;
  background: transparent;
  color: #334155;
  font-size: 11.5px;
  font-weight: 600;
  line-height: 1;
  display: inline-flex;
  align-items: center;
  justify-content: center;
  cursor: pointer;
  transition: background 0.14s ease, color 0.14s ease, border-color 0.14s ease;
}

.pz-btn:hover {
  background: #EFF6FF;
  border-color: #BFDBFE;
  color: #1D6FE2;
}

.pz-btn:active {
  background: #DBEAFE;
}

.pz-btn.zoom-in,
.pz-btn.zoom-out {
  width: 24px;
  padding: 0;
  font-size: 14px;
  font-weight: 700;
}

.pz-btn.zoom-pct {
  min-width: 44px;
  padding: 0 6px;
  font-family: var(--font-mono);
  font-size: 11px;
  color: #0F172A;
}

.pz-divider {
  width: 1px;
  height: 14px;
  background: #E2E8F0;
  margin: 0 2px;
  flex-shrink: 0;
}

/* Cross-Node Plan Precheck Readiness Banner & Swimlane Container */
.precheck-banner {
  padding: 10px 12px;
  background: #FFFFFF;
  border-bottom: 1px solid #E2E8F0;
  display: flex;
  flex-direction: column;
  gap: 8px;
  flex-shrink: 0;
}

.pb-cards {
  display: grid;
  grid-template-columns: repeat(4, minmax(0, 1fr));
  gap: 8px;
}

.pb-card {
  padding: 8px 10px;
  border-radius: 6px;
  border: 1px solid #E2E8F0;
  background: #F8FAFC;
  display: flex;
  flex-direction: column;
  gap: 2px;
  min-width: 0;
}
.pb-card.ok {
  background: #F0FDF4;
  border-color: #BBF7D0;
}
.pb-card.warn {
  background: #FFFBEB;
  border-color: #FDE68A;
}
.pb-card.err {
  background: #FEF2F2;
  border-color: #FECACA;
}

.pbc-lbl {
  font-size: 11px;
  color: #64748B;
  font-weight: 600;
}

.pbc-val {
  font-size: 13px;
  font-weight: 700;
  color: #0F172A;
}
.pb-card.ok .pbc-val {
  color: #15803D;
}
.pb-card.warn .pbc-val {
  color: #B45309;
}
.pb-card.err .pbc-val {
  color: #DC2626;
}

.pbc-sub {
  font-size: 10.5px;
  color: #475569;
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: nowrap;
}

.pb-selected-bar {
  padding: 6px 10px;
  background: #EFF6FF;
  border: 1px solid #BFDBFE;
  border-radius: 6px;
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 8px;
}

.pbs-info {
  display: flex;
  align-items: center;
  gap: 7px;
  font-size: 12px;
  color: #1E293B;
  min-width: 0;
}

.pbs-lbl {
  color: #475569;
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: nowrap;
}

.pbs-btns {
  display: flex;
  align-items: center;
  gap: 6px;
  flex-shrink: 0;
}

.precheck-swimlane-wrap {
  flex: 1;
  min-height: 0;
  overflow: auto;
  padding: 10px 12px;
  display: flex;
  flex-direction: column;
}

/* Script Templates & Static Precheck Diagnostics Footer */
.snippet-bar {
  display: flex;
  gap: 4px;
  flex-wrap: wrap;
}

.mini-btn {
  padding: 2px 8px;
  font-size: 11px;
  font-weight: 500;
  background: #FFFFFF;
  border: 1px solid #CBD5E1;
  color: #1D6FE2;
  border-radius: 4px;
  cursor: pointer;
  transition: all 0.14s ease;
}
.mini-btn:hover:not(:disabled) {
  border-color: #1D6FE2;
  background: #EFF6FF;
}
.mini-btn.danger {
  color: #DC2626;
  border-color: #FECACA;
}
.mini-btn.danger:hover:not(:disabled) {
  border-color: #DC2626;
  background: #FEF2F2;
}
.mini-btn:disabled {
  opacity: 0.42;
  cursor: not-allowed;
}

.diag-panel {
  height: 112px;
  min-height: 30px;
  background: #F8FAFC;
  border-top: 1px solid #E2E8F0;
  display: flex;
  flex-direction: column;
  flex-shrink: 0;
}

.diag-hdr {
  padding: 5px 12px;
  font-size: 11.5px;
  color: #475569;
  background: #FFFFFF;
  border-bottom: 1px solid #E2E8F0;
  display: flex;
  justify-content: space-between;
  align-items: center;
  cursor: pointer;
  user-select: none;
}

.diag-panel.is-collapsed .diag-hdr {
  border-bottom: none;
}

.diag-ok {
  color: #16A34A;
  font-weight: 700;
}
.diag-cnt {
  color: #D97706;
  font-weight: 700;
}

.diag-list {
  flex: 1;
  overflow-y: auto;
  padding: 4px 10px;
  font-size: 11.5px;
  font-family: var(--font-mono);
}

.diag-row {
  display: flex;
  gap: 8px;
  padding: 3px 6px;
  border-radius: 4px;
  cursor: pointer;
}
.diag-row:hover {
  background: #EFF6FF;
}
.diag-row.error {
  color: #DC2626;
}
.diag-row.warning {
  color: #B45309;
}
.diag-line {
  flex-shrink: 0;
  text-decoration: underline;
}
.diag-sev {
  flex-shrink: 0;
  font-weight: 700;
}

.diag-pass-note {
  padding: 10px 12px;
  font-size: 11.5px;
  color: #64748B;
}

/* Floating Right-Side Resource Tree Quick-Lookup Drawer */
.floating-tree-drawer {
  position: absolute;
  top: 45px;
  right: 0;
  bottom: 0;
  width: 385px;
  min-width: 280px;
  max-width: 92vw;
  background: #FFFFFF;
  border-left: 1px solid #CBD5E1;
  box-shadow: var(--shadow-lg);
  z-index: var(--z-drawer-inline, 90);
  display: flex;
  flex-direction: row;
  overflow: hidden;
}

.ftd-inner {
  flex: 1;
  min-width: 0;
  display: flex;
  flex-direction: column;
  overflow: hidden;
}

.ftd-hdr {
  padding: 8px 12px;
  background: #F8FAFC;
  border-bottom: 1px solid #E2E8F0;
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 8px;
  flex-shrink: 0;
}

.ftd-title {
  display: flex;
  flex-direction: column;
  gap: 1px;
}

.ftd-title strong {
  font-size: 12.5px;
  color: #0F172A;
}

.ftd-title span {
  font-size: 10.5px;
  color: #64748B;
}

.close-drawer-btn {
  height: 26px;
  padding: 0 9px;
  background: #FFFFFF;
  border: 1px solid #CBD5E1;
  color: #475569;
  border-radius: 4px;
  font-size: 11.5px;
  cursor: pointer;
}
.close-drawer-btn:hover {
  border-color: #1D6FE2;
  color: #1D6FE2;
}

.ftd-body {
  flex: 1;
  min-height: 0;
  display: flex;
  flex-direction: column;
  overflow: hidden;
}

.ftd-body :deep(.resource-dock) {
  width: 100%;
  flex: 1;
  border-left: none;
}

.auto-sync-pill {
  font-size: 11px;
  font-weight: 600;
  padding: 2px 8px;
  border-radius: 10px;
  background: #F0FDF4;
  color: #15803D;
  border: 1px solid #BBF7D0;
  white-space: nowrap;
}

.auto-sync-pill.syncing {
  background: #EFF6FF;
  color: #1D4ED8;
  border-color: #BFDBFE;
}

.mode-seg-btn.has-live {
  color: #1D4ED8;
}

.live-micro-dot {
  display: inline-block;
  width: 6px;
  height: 6px;
  border-radius: 50%;
  background: #1D6FE2;
  margin-right: 4px;
}

.role-bind-card {
  border: 1px solid #BFDBFE;
  background: #F8FAFC;
  border-radius: 6px;
  padding: 6px 7px;
  display: flex;
  flex-direction: column;
  gap: 5px;
}

.rbc-top {
  display: flex;
  align-items: center;
  gap: 4px;
}

.role-tag-pill {
  font-size: 10px;
  font-weight: 700;
  padding: 1px 5px;
  border-radius: 3px;
  background: #DBEAFE;
  color: #1E40AF;
  flex-shrink: 0;
}

.role-name-inp {
  flex: 1;
  min-width: 0;
  height: 23px;
  padding: 0 5px;
  font-size: 11.5px;
  font-weight: 600;
  border: 1px solid var(--border-light);
  border-radius: 4px;
  background: #FFFFFF;
}

.role-mode-btn {
  font-size: 10px;
  padding: 1px 5px;
  border-radius: 4px;
  border: 1px solid var(--border-light);
  background: #FFFFFF;
  color: var(--text-secondary);
  cursor: pointer;
  white-space: nowrap;
}

.role-node-select {
  width: 100%;
  height: 26px;
  font-size: 11.5px;
  border: 1px solid var(--border-light);
  border-radius: 4px;
  background: #FFFFFF;
  padding: 0 6px;
}

.role-node-chips {
  display: flex;
  flex-wrap: wrap;
  gap: 4px;
}

.rnc-chip {
  display: inline-flex;
  align-items: center;
  gap: 3px;
  padding: 2px 6px;
  font-size: 11px;
  border-radius: 4px;
  border: 1px solid var(--border-light);
  background: #FFFFFF;
  color: var(--text-secondary);
  cursor: pointer;
}

.rnc-chip.selected {
  background: #EFF6FF;
  border-color: #60A5FA;
  color: #1D4ED8;
  font-weight: 600;
}

.rnc-chip.offline {
  opacity: 0.72;
}

.runtime-swimlane-hdr {
  padding: 7px 12px;
  background: #F8FAFC;
  border-bottom: 1px solid var(--border);
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 8px;
}

.rsh-left,
.rsh-right {
  display: flex;
  align-items: center;
  gap: 8px;
}

.rsh-sub {
  font-size: 11.5px;
  color: var(--text-secondary);
}

.rsh-rev-pill {
  font-size: 11px;
  font-weight: 700;
  padding: 1px 6px;
  border-radius: 4px;
  background: #EDE9FE;
  color: #334155;
  border: 1px solid #C4B5FD;
}
</style>

<style scoped>
.editor-toolbar {
  height: 44px !important;
  min-height: 44px !important;
  padding: 0 16px !important;
  background: #FFFFFF !important;
  border-bottom: 1px solid var(--border, #E2E8F0) !important;
}
.mode-seg-group {
  background: #F1F5F9 !important;
  padding: 3px !important;
  border-radius: 7px !important;
  border: 1px solid #E2E8F0 !important;
}
.mode-seg-btn {
  border: none !important;
  border-radius: 5px !important;
  padding: 4px 12px !important;
  font-size: 12px !important;
  font-weight: 500 !important;
  color: #64748B !important;
  background: transparent !important;
}
.mode-seg-btn.active {
  background: #FFFFFF !important;
  color: #0F172A !important;
  font-weight: 600 !important;
  box-shadow: 0 1px 2px rgba(15, 23, 42, 0.06) !important;
}
.ed-ghost-btn {
  display: inline-flex;
  align-items: center;
  gap: 5px;
  height: 28px;
  padding: 0 9px;
  border-radius: 6px;
  border: 1px solid transparent;
  background: transparent;
  color: #334155;
  font-size: 12px;
  font-weight: 500;
  cursor: pointer;
}
.ed-ghost-btn:hover {
  background: #F1F5F9;
  color: #0F172A;
}
.save-dirty-dot {
  width: 6px;
  height: 6px;
  border-radius: 50%;
  background: #D97706;
}
.more-menu-popover {
  position: absolute;
  top: calc(100% + 6px);
  right: 0;
  width: 240px;
  background: #FFFFFF;
  border: 1px solid #E2E8F0;
  border-radius: 8px;
  box-shadow: 0 10px 25px rgba(15, 23, 42, 0.1);
  padding: 6px;
  z-index: 120;
  display: flex;
  flex-direction: column;
  gap: 6px;
}
.mm-item {
  text-align: left;
  padding: 6px 8px;
  border: none;
  border-radius: 5px;
  background: transparent;
  color: #1E293B;
  font-size: 12px;
  cursor: pointer;
}
.mm-item:hover {
  background: #F1F5F9;
}
.mm-saveas {
  display: flex;
  gap: 5px;
  padding-top: 6px;
  border-top: 1px solid #F1F5F9;
}
.layout-icon-group {
  display: inline-flex;
  align-items: center;
  gap: 2px;
}
.layout-icon-btn {
  width: 28px;
  height: 28px;
  display: inline-flex;
  align-items: center;
  justify-content: center;
  border: none;
  border-radius: 5px;
  background: transparent;
  color: #94A3B8;
  cursor: pointer;
}
.layout-icon-btn:hover {
  background: #F1F5F9;
  color: #334155;
}
.layout-icon-btn.active {
  color: #0F172A;
  background: #F1F5F9;
}

/* Clean Left Case List */
.left-library-pane {
  background: #F8FAFC !important;
}
.sec-hdr {
  background: transparent !important;
  border-bottom: 1px solid #E2E8F0 !important;
  padding: 8px 12px !important;
}
.sec-hdr strong {
  font-size: 12px !important;
  font-weight: 600 !important;
  color: #475569 !important;
}
.case-card-list {
  padding: 4px 6px !important;
  gap: 2px !important;
}
.case-card-list {
  overflow-y: auto !important;
}
.case-flat-row {
  flex-shrink: 0;
  min-height: 31px;
  line-height: 1.35;
  display: flex;
  align-items: center;
  position: relative;
  padding: 6px 10px;
  border-radius: 5px;
  font-size: 12.5px;
  color: #334155;
  cursor: pointer;
  white-space: nowrap;
  overflow: hidden;
  text-overflow: ellipsis;
  transition: background 0.1s ease;
}
.case-flat-row:hover {
  background: #EEF2F6;
  color: #0F172A;
}
.case-flat-row.active {
  background: #FFFFFF;
  color: #0F172A;
  font-weight: 600;
  box-shadow: 0 1px 2px rgba(15, 23, 42, 0.05), inset 0 0 0 1px #E2E8F0;
}
.role-bind-card {
  border-color: #E2E8F0 !important;
  background: #FFFFFF !important;
}
.role-tag-pill {
  background: #F1F5F9 !important;
  color: #475569 !important;
  font-weight: 500 !important;
}

/* Contextual Node Bar & Watcher Strip */
.context-node-bar {
  height: 36px;
  padding: 0 12px;
  background: #F8FAFC;
  border-bottom: 1px solid #E2E8F0;
  display: flex;
  align-items: center;
  gap: 8px;
  font-size: 12px;
}
.cnb-id {
  font-weight: 600;
  color: #1D6FE2;
}
.cnb-lbl {
  flex: 1;
  min-width: 0;
  color: #334155;
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: nowrap;
}
.cnb-actions {
  display: flex;
  gap: 5px;
}
.watcher-strip {
  background: #FFFFFF !important;
  border-bottom: 1px solid #E2E8F0 !important;
  padding: 4px 12px !important;
}
.watcher-cards-row {
  display: flex;
  flex-wrap: wrap;
  gap: 6px;
  padding: 4px 0 2px;
}
.watcher-card {
  display: inline-flex;
  align-items: center;
  gap: 6px;
  padding: 4px 8px;
  border-radius: 5px;
  border: 1px solid #E2E8F0;
  background: #F8FAFC;
  font-size: 11.5px;
  cursor: pointer;
}
.watcher-card.selected {
  border-color: #1D6FE2;
  background: #EFF6FF;
}
.wc-id {
  font-weight: 600;
  color: #0F172A;
}
.wc-cond {
  color: #475569;
  max-width: 260px;
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: nowrap;
}

/* Slim Single-Row Readiness Bar */
.slim-precheck-bar {
  height: 36px;
  min-height: 36px;
  padding: 0 14px;
  background: #FFFFFF;
  border-bottom: 1px solid #E2E8F0;
  display: flex;
  align-items: center;
  justify-content: space-between;
  font-size: 12px;
  color: #475569;
}
.spb-items {
  display: flex;
  align-items: center;
  gap: 8px;
}
.spb-item {
  display: inline-flex;
  align-items: center;
  gap: 5px;
}
.spb-item strong {
  color: #0F172A;
  font-weight: 600;
}
.spb-sep {
  color: #CBD5E1;
}
.spb-dot {
  width: 6px;
  height: 6px;
  border-radius: 50%;
  background: #94A3B8;
}
.spb-dot.ok { background: #16A34A; }
.spb-dot.warn { background: #D97706; }
.spb-dot.err { background: #DC2626; }

.calm-script-hdr {
  height: 36px !important;
  min-height: 36px !important;
  padding: 0 12px !important;
  background: #FFFFFF !important;
  border-bottom: 1px solid #E2E8F0 !important;
}
.calm-pane-title {
  font-size: 12px !important;
  font-weight: 600 !important;
  color: #475569 !important;
}
.ghost-mini-btn {
  border: none;
  background: transparent;
  color: #64748B;
  font-size: 11.5px;
  padding: 3px 6px;
  border-radius: 4px;
  cursor: pointer;
}
.ghost-mini-btn:hover {
  background: #F1F5F9;
  color: #0F172A;
}
.mini-btn.ghost {
  border-color: transparent;
  background: transparent;
  color: #64748B;
}
</style>

<style scoped>
.case-flat-row.active {
  background: #EFF6FF !important;
  color: #1D4ED8 !important;
  box-shadow: inset 2.5px 0 0 #2563EB !important;
}
.case-flat-row.active .mode-seg-btn.active {
  color: #0F172A !important;
  background: #FFFFFF !important;
  box-shadow: 0 1px 2px rgba(15, 23, 42, 0.08) !important;
}
.role-bind-card {
  border-left: 1px solid #E2E8F0 !important;
}
.role-tag-pill {
  background: #F1F5F9 !important;
  color: #475569 !important;
  font-weight: 600 !important;
}
</style>
