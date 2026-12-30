<template>
  <div ref="reportsViewRef" class="reports-view">
    <!-- Collapsed Sidebar Expand Tab -->
    <button
      v-if="!showRunsSidebar"
      class="sidebar-expand-rail"
      title="展开左侧测试运行批次栏"
      @click="showRunsSidebar = true"
    >
      ▸ 批次列表
    </button>

    <!-- Left Sidebar (Resizable): Live Run Entry + Batch Category Filter + Multi-Batch Comparison -->
    <aside
      v-show="showRunsSidebar"
      class="runs-sidebar"
      :style="{ width: effectiveRunsSidebarWidth + 'px' }"
    >
      <div class="side-hdr">
        <strong>运行记录</strong>
        <div class="side-hdr-actions">
          <button
            class="cmp-toggle-btn"
            :class="{ active: isCompareMode }"
            :disabled="visibleRunList.length === 0"
            title="开启或关闭跨批次定量指标与三层判定结论对比"
            @click="toggleCompareMode"
          >
            对比
          </button>
          <button class="mini-refresh" title="刷新历史测试运行批次" @click="store.loadRunHistory()">
            刷新
          </button>
          <button
            class="mini-refresh"
            title="收起左侧批次栏，使评定报告与曲线铺满全宽"
            @click="showRunsSidebar = false"
          >
            ◂
          </button>
        </div>
      </div>

      <!-- Top Live Running Stream Entry Card (Preserved for E2E & quick jump to Monitor) -->
      <div class="live-entry-wrap" v-if="hasLiveRunContext">
        <div
          class="live-run-card"
          role="button"
          tabindex="0"
          :class="{
            active: !isCompareMode && isLiveMode,
            running: Boolean(store.activeRun.running)
          }"
          @click="handleSelectLiveCard"
          @keydown.enter.prevent="handleSelectLiveCard"
          @keydown.space.prevent="handleSelectLiveCard"
        >
          <div class="rc-top">
            <span class="live-dot-wrap">
              <span class="live-dot" :class="{ pulse: Boolean(store.activeRun.running) }"></span>
              <strong>当前运行</strong>
            </span>
            <span class="rc-verdict" :class="'tone-' + resolveVerdictDisplay(store.activeRun).codeTone">
              {{ store.activeRun.running ? '采样进行中' : resolveVerdictDisplay(store.activeRun).codeLabel }}
            </span>
          </div>
          <div class="rc-name">{{ sanitizeDisplayText(store.activeRun.case_name || '当前执行测试任务') }}</div>
          <div class="rc-meta">
            <span>阶段: {{ store.activeRun.current_stage || '-' }}</span>
            <span>实时点 {{ store.liveSamples.length }}</span>
          </div>
          <div class="live-jump-row">
            <button class="jump-monitor-btn" @click.stop="enterLiveMonitorConsole">
              查看运行 →
            </button>
          </div>
        </div>
      </div>

      <!-- Batch Category Filter + Search + Verdict Quick Filter + Case Grouping -->
      <div class="batch-filter-bar">
        <div class="batch-seg">
          <button
            class="batch-seg-btn"
            :class="{ active: batchCategory === 'formal' }"
            @click="batchCategory = 'formal'"
          >
            业务测试
            <span class="cnt-pill">{{ formalRunsCountLabel }}</span>
          </button>
          <button
            class="batch-seg-btn"
            :class="{ active: batchCategory === 'all' }"
            @click="batchCategory = 'all'"
          >
            全部
            <span class="cnt-pill">{{ store.runHistory.length }}</span>
          </button>
        </div>

        <div class="batch-search-row">
          <input
            v-model="batchSearchQuery"
            type="text"
            class="batch-search-input"
            placeholder="搜索记录…"
          />
          <button
            v-if="batchSearchQuery"
            type="button"
            class="batch-search-clear"
            title="清空搜索关键词"
            @click="batchSearchQuery = ''"
          >
            ×
          </button>
        </div>

        <div class="batch-subfilter-row">
          <div class="verdict-filter-pills">
            <button
              type="button"
              class="vf-pill"
              :class="{ active: verdictFilter === 'all' }"
              @click="verdictFilter = 'all'"
            >
              全部
            </button>
            <button
              type="button"
              class="vf-pill"
              :class="{ active: verdictFilter === 'pass' }"
              @click="verdictFilter = 'pass'"
            >
              通过
            </button>
            <button
              type="button"
              class="vf-pill"
              :class="{ active: verdictFilter === 'abnormal' }"
              @click="verdictFilter = 'abnormal'"
            >
              异常
            </button>
          </div>
          <button
            type="button"
            class="group-toggle-btn"
            :class="{ active: groupByCase }"
            title="按测试用例聚合折叠历史批次并统计通过率"
            @click="groupByCase = !groupByCase"
          >
            按用例分组
          </button>
        </div>

        <div v-if="isCompareMode" class="cmp-hint-strip">
          <span>勾选任意 2 个对比（基准 A vs 对比 B）</span>
        </div>
      </div>

      <!-- Historical Run Batch Cards (Flat default or Grouped by case_name) -->
      <div class="runs-list">
        <template v-for="sec in renderedRunSections" :key="sec.groupKey">
          <button
            v-if="sec.isGroup"
            type="button"
            class="case-group-hdr"
            @click="toggleCaseGroup(sec.groupKey)"
          >
            <span class="cg-left">
              <span class="cg-chevron">{{ sec.expanded ? '▾' : '▸' }}</span>
              <span class="cg-title" :title="sec.caseTitle">{{ sec.caseTitle }}</span>
            </span>
            <span
              class="group-pass-pill"
              :class="sec.passCount === sec.totalCount ? 'gp-all' : 'gp-partial'"
            >
              通过 {{ sec.passCount }}/{{ sec.totalCount }}
            </span>
          </button>

          <template v-if="sec.expanded">
            <div
              v-for="r in sec.runs"
              :key="r.run_id"
              class="run-card"
              role="button"
              tabindex="0"
              :class="{
                'in-group': sec.isGroup,
                active: !isCompareMode && !isLiveMode && store.selectedReportRunId === r.run_id,
                'cmp-selected-a': isCompareMode && compareRunIdA === r.run_id,
                'cmp-selected-b': isCompareMode && compareRunIdB === r.run_id
              }"
              @click="handleRunCardClick(r.run_id)"
              @keydown.enter.prevent="handleRunCardClick(r.run_id)"
              @keydown.space.prevent="handleRunCardClick(r.run_id)"
            >
              <div v-if="isCompareMode" class="cmp-pick-row" @click.stop>
                <label class="cmp-chk-label">
                  <input
                    type="checkbox"
                    :checked="compareRunIdA === r.run_id || compareRunIdB === r.run_id"
                    @change="toggleCompareCandidate(r.run_id)"
                  />
                  <span v-if="compareRunIdA === r.run_id" class="cmp-role-tag role-a">基准批次 A</span>
                  <span v-else-if="compareRunIdB === r.run_id" class="cmp-role-tag role-b">对比批次 B</span>
                  <span v-else class="cmp-role-idle">待选批次</span>
                </label>
                <div class="cmp-quick-assign">
                  <button
                    class="role-mini-btn"
                    :class="{ chosen: compareRunIdA === r.run_id }"
                    title="设为基准批次 A"
                    @click="assignCompareSlot('A', r.run_id)"
                  >
                    A
                  </button>
                  <button
                    class="role-mini-btn"
                    :class="{ chosen: compareRunIdB === r.run_id }"
                    title="设为对比批次 B"
                    @click="assignCompareSlot('B', r.run_id)"
                  >
                    B
                  </button>
                </div>
              </div>

              <div class="rc-top">
                <span class="rc-name" :title="sanitizeDisplayText(r.case_name)">
                  {{ formatConciseCaseTitle(r.case_name) }}
                </span>
                <span
                  class="rc-verdict"
                  :class="'tone-' + resolveVerdictDisplay(r).codeTone"
                  :title="r.verdict_code ? `${r.verdict_category || ''} / ${r.verdict_code}` : r.verdict"
                >
                  {{ resolveVerdictDisplay(r).codeLabel }}
                </span>
              </div>

              <!-- Custom Batch Remark Editor / Active Tag (only shown when editing or when a remark exists) -->
              <div
                v-if="(editingNoteRunId === r.run_id && editingNoteContext === 'sidebar') || getRunNote(r.run_id)"
                class="rc-note-row"
                @click.stop
              >
                <div
                  v-if="editingNoteRunId === r.run_id && editingNoteContext === 'sidebar'"
                  class="note-inline-box"
                >
                  <input
                    v-model="editingNoteDraft"
                    type="text"
                    class="note-inline-input"
                    placeholder="备注（如：方案A / 弱网工况）"
                    maxlength="40"
                    @keydown.enter.prevent="commitRunNote(r.run_id)"
                    @keydown.esc.prevent="cancelEditRunNote"
                  />
                  <button type="button" class="note-act-btn save" @click="commitRunNote(r.run_id)">
                    保存
                  </button>
                  <button type="button" class="note-act-btn" @click="cancelEditRunNote">
                    取消
                  </button>
                </div>
                <span
                  v-else-if="getRunNote(r.run_id)"
                  class="batch-note-pill"
                  title="点击编辑批次备注标签"
                  @click="startEditRunNote(r.run_id, 'sidebar')"
                >
                  <UiIcon name="tag" :size="11" /> {{ getRunNote(r.run_id) }}
                </span>
              </div>

              <div class="rc-meta tabular-nums">
                <span class="rc-meta-left">
                  <span>{{ formatCompactDateTime(r.start_epoch_ms) }}</span>
                  <span class="rc-dot-sep">·</span>
                  <span>{{ ((r.duration_ms || 0) / 1000).toFixed(1) }}s</span>
                  <span class="rc-dot-sep">·</span>
                  <span>断言 {{ r.passed_assertions }}/{{ r.total_assertions }}</span>
                </span>
                <button
                  v-if="!getRunNote(r.run_id) && !(editingNoteRunId === r.run_id && editingNoteContext === 'sidebar')"
                  type="button"
                  class="add-note-mini-btn hover-note-btn"
                  title="为该运行批次添加实验方案或工况备注"
                  @click.stop="startEditRunNote(r.run_id, 'sidebar')"
                >
                  +备注
                </button>
              </div>
            </div>
          </template>
        </template>

        <div v-if="filteredRunList.length === 0" class="empty-tip">
          {{
            batchSearchQuery || verdictFilter !== 'all'
              ? '未找到匹配筛选条件的运行批次'
              : '暂无测试运行批次记录'
          }}
        </div>
      </div>
    </aside>

    <PaneSplitter
      v-show="showRunsSidebar"
      direction="vertical"
      title="左右拖拽调节测试运行批次栏宽度（双击恢复默认宽度）"
      @drag-start="onSidebarSplitStart"
      @drag-move="onSidebarSplitMove"
      @reset="resetRunsSidebarWidth"
    />

    <!-- RIGHT PANE MODE 1: Cross-Batch Multi-Run Quantitative & Verdict Comparison -->
    <main class="report-main" v-if="isCompareMode">
      <section class="cmp-header-card">
        <div class="cmp-hdr-left">
          <h2 class="rep-title">批次对比</h2>
          <p class="rep-sub">
            对比两个运行批次的断言通过情况与定量指标变化
          </p>
        </div>
        <div class="cmp-hdr-right">
          <button
            class="aux-btn"
            :disabled="!compareDetailA || !compareDetailB || compareLoading"
            title="导出包含两批次工况备注、三层递进判定结论对比与定量指标差值表的 Markdown 报告"
            @click="handleExportCompareMarkdown"
          >
            <UiIcon name="download" :size="12" /> 导出对比报告 (.md)
          </button>
          <button
            class="aux-btn"
            :disabled="!compareRunIdA || !compareRunIdB"
            @click="swapCompareBatches"
          >
            <UiIcon name="swap" :size="12" /> 交换基准 A / 对比 B
          </button>
          <button class="aux-btn primary-outline" @click="isCompareMode = false">
            返回单批次评定报告
          </button>
        </div>
      </section>

      <div v-if="compareLoading" class="info-banner">
        正在读取所选批次的评定指标与核查记录...
      </div>
      <div v-else-if="!compareDetailA && !compareDetailB" class="empty-chart">
        请在左侧测试运行批次列表中选择「基准批次 A」与「对比批次 B」
      </div>

      <template v-else>
        <!-- Side-by-Side Batch Summary Cards -->
        <section class="cmp-slot-cards">
          <div class="cmp-slot-card slot-a">
            <div class="slot-head">
              <span class="cmp-role-tag role-a">基准批次 A</span>
              <span
                v-if="compareDetailA"
                class="rc-verdict"
                :class="'tone-' + resolveVerdictDisplay(compareDetailA.run).codeTone"
              >
                {{ resolveVerdictDisplay(compareDetailA.run).codeLabel }}
              </span>
            </div>
            <template v-if="compareDetailA">
              <div class="slot-title-row">
                <div class="slot-title">{{ sanitizeDisplayText(compareDetailA.run.case_name) }}</div>
                <span
                  v-if="getRunNote(compareDetailA.run.run_id)"
                  class="batch-note-pill"
                  title="点击在左侧列表或单批次页可修改备注"
                >
                  <UiIcon name="tag" :size="11" /> {{ getRunNote(compareDetailA.run.run_id) }}
                </span>
              </div>
              <div class="slot-meta">
                批次编号: <span class="mono">{{ compareDetailA.run.run_id }}</span> ·
                {{ formatFullDateTime(compareDetailA.run.start_epoch_ms) }}
              </div>
              <div class="slot-meta">
                测试条件: {{ summarizePerturbations(compareDetailA.stepLogs) }}
              </div>
            </template>
            <div v-else class="slot-empty">尚未选择基准批次 A（请在左侧列表勾选或点击 A）</div>
          </div>

          <div class="cmp-slot-card slot-b">
            <div class="slot-head">
              <span class="cmp-role-tag role-b">对比批次 B</span>
              <span
                v-if="compareDetailB"
                class="rc-verdict"
                :class="'tone-' + resolveVerdictDisplay(compareDetailB.run).codeTone"
              >
                {{ resolveVerdictDisplay(compareDetailB.run).codeLabel }}
              </span>
            </div>
            <template v-if="compareDetailB">
              <div class="slot-title-row">
                <div class="slot-title">{{ sanitizeDisplayText(compareDetailB.run.case_name) }}</div>
                <span
                  v-if="getRunNote(compareDetailB.run.run_id)"
                  class="batch-note-pill"
                  title="点击在左侧列表或单批次页可修改备注"
                >
                  <UiIcon name="tag" :size="11" /> {{ getRunNote(compareDetailB.run.run_id) }}
                </span>
              </div>
              <div class="slot-meta">
                批次编号: <span class="mono">{{ compareDetailB.run.run_id }}</span> ·
                {{ formatFullDateTime(compareDetailB.run.start_epoch_ms) }}
              </div>
              <div class="slot-meta">
                测试条件: {{ summarizePerturbations(compareDetailB.stepLogs) }}
              </div>
            </template>
            <div v-else class="slot-empty">尚未选择对比批次 B（请在左侧列表勾选或点击 B）</div>
          </div>
        </section>

        <!-- Side-by-Side Overview & 3-Layer Progressive Verdict Comparison Table -->
        <section class="panel-card">
          <div class="sec-hdr">
            <strong>批次结果对比</strong>
          </div>
          <div class="tbl-wrap">
            <table class="rep-table cmp-table">
              <thead>
                <tr>
                  <th style="width: 210px">对比维度</th>
                  <th>基准批次 A</th>
                  <th>对比批次 B</th>
                  <th style="width: 190px">差异 / 对比说明</th>
                </tr>
              </thead>
              <tbody>
                <tr>
                  <td class="dim-col">测试用例名称</td>
                  <td>{{ compareDetailA ? sanitizeDisplayText(compareDetailA.run.case_name) : '-' }}</td>
                  <td>{{ compareDetailB ? sanitizeDisplayText(compareDetailB.run.case_name) : '-' }}</td>
                  <td>
                    <span v-if="compareDetailA && compareDetailB">
                      {{
                        compareDetailA.run.case_name === compareDetailB.run.case_name
                          ? '同一用例跨批次回归'
                          : '不同测试场景对照'
                      }}
                    </span>
                    <span v-else>-</span>
                  </td>
                </tr>
                <tr>
                  <td class="dim-col">批次备注标签</td>
                  <td>
                    <span v-if="compareDetailA && getRunNote(compareDetailA.run.run_id)" class="batch-note-pill">
                      <UiIcon name="tag" :size="11" /> {{ getRunNote(compareDetailA.run.run_id) }}
                    </span>
                    <span v-else class="text-dim">无备注</span>
                  </td>
                  <td>
                    <span v-if="compareDetailB && getRunNote(compareDetailB.run.run_id)" class="batch-note-pill">
                      <UiIcon name="tag" :size="11" /> {{ getRunNote(compareDetailB.run.run_id) }}
                    </span>
                    <span v-else class="text-dim">无备注</span>
                  </td>
                  <td class="text-dim">备注说明</td>
                </tr>
                <tr>
                  <td class="dim-col">开始执行时间</td>
                  <td class="mono">{{ compareDetailA ? formatFullDateTime(compareDetailA.run.start_epoch_ms) : '-' }}</td>
                  <td class="mono">{{ compareDetailB ? formatFullDateTime(compareDetailB.run.start_epoch_ms) : '-' }}</td>
                  <td class="text-dim">运行批次时间戳</td>
                </tr>
                <tr>
                  <td class="dim-col">总执行耗时</td>
                  <td class="mono">{{ compareDetailA ? `${(compareDetailA.run.duration_ms / 1000).toFixed(2)} s` : '-' }}</td>
                  <td class="mono">{{ compareDetailB ? `${(compareDetailB.run.duration_ms / 1000).toFixed(2)} s` : '-' }}</td>
                  <td class="mono">{{ compareDurationDiffText }}</td>
                </tr>
                <tr>
                  <td class="dim-col">步骤执行通过率</td>
                  <td class="mono">{{ formatPassRateCell(compareDetailA?.run.passed_steps, compareDetailA?.run.total_steps) }}</td>
                  <td class="mono">{{ formatPassRateCell(compareDetailB?.run.passed_steps, compareDetailB?.run.total_steps) }}</td>
                  <td class="mono">{{ formatPassRateDiff(compareDetailA?.run.passed_steps, compareDetailA?.run.total_steps, compareDetailB?.run.passed_steps, compareDetailB?.run.total_steps) }}</td>
                </tr>
                <tr>
                  <td class="dim-col">业务断言通过率</td>
                  <td class="mono">{{ formatPassRateCell(compareDetailA?.run.passed_assertions, compareDetailA?.run.total_assertions) }}</td>
                  <td class="mono">{{ formatPassRateCell(compareDetailB?.run.passed_assertions, compareDetailB?.run.total_assertions) }}</td>
                  <td class="mono">{{ formatPassRateDiff(compareDetailA?.run.passed_assertions, compareDetailA?.run.total_assertions, compareDetailB?.run.passed_assertions, compareDetailB?.run.total_assertions) }}</td>
                </tr>
                <tr>
                  <td class="dim-col">参测受控节点</td>
                  <td>{{ compareNodesTextA }}</td>
                  <td>{{ compareNodesTextB }}</td>
                  <td class="text-dim">受控节点参与范围</td>
                </tr>
                <tr v-for="idx in [0, 1, 2]" :key="'layer-cmp-' + idx" class="layer-cmp-row">
                  <td class="dim-col">{{ compareVerdictStepsA[idx]?.title || `第 ${idx + 1} 层判定` }}</td>
                  <td>
                    <template v-if="compareDetailA && compareVerdictStepsA[idx]">
                      <span class="layer-badge" :class="'lb-' + compareVerdictStepsA[idx].status">
                        {{ compareVerdictStepsA[idx].badgeText }}
                      </span>
                      <div class="cmp-layer-sub">{{ compareVerdictStepsA[idx].detailText }}</div>
                    </template>
                    <span v-else>-</span>
                  </td>
                  <td>
                    <template v-if="compareDetailB && compareVerdictStepsB[idx]">
                      <span class="layer-badge" :class="'lb-' + compareVerdictStepsB[idx].status">
                        {{ compareVerdictStepsB[idx].badgeText }}
                      </span>
                      <div class="cmp-layer-sub">{{ compareVerdictStepsB[idx].detailText }}</div>
                    </template>
                    <span v-else>-</span>
                  </td>
                  <td>
                    <span
                      v-if="compareDetailA && compareDetailB && compareVerdictStepsA[idx] && compareVerdictStepsB[idx]"
                      :class="
                        compareVerdictStepsA[idx].badgeText === compareVerdictStepsB[idx].badgeText
                          ? 'delta-neutral'
                          : 'delta-changed'
                      "
                    >
                      {{
                        compareVerdictStepsA[idx].badgeText === compareVerdictStepsB[idx].badgeText
                          ? '层级结论一致'
                          : `${compareVerdictStepsA[idx].badgeText} → ${compareVerdictStepsB[idx].badgeText}`
                      }}
                    </span>
                    <span v-else>-</span>
                  </td>
                </tr>
              </tbody>
            </table>
          </div>
        </section>

        <!-- Quantitative Computed Metrics Alignment Table -->
        <section class="panel-card">
          <div class="sec-hdr">
            <strong>定量指标对比（Δ = B − A）</strong>
          </div>
          <div class="tbl-wrap">
            <table class="rep-table cmp-table">
              <thead>
                <tr>
                  <th>指标名称</th>
                  <th style="width: 78px">单位</th>
                  <th style="width: 155px">参考考核标准</th>
                  <th style="width: 135px">基准批次 A</th>
                  <th style="width: 135px">对比批次 B</th>
                  <th style="width: 145px">差值 (Δ = B - A)</th>
                  <th style="width: 135px">变化幅度 (%)</th>
                </tr>
              </thead>
              <tbody>
                <tr v-for="row in alignedCompareMetrics" :key="row.key">
                  <td class="dim-col">{{ row.displayName }}</td>
                  <td class="mono">{{ row.unit || '-' }}</td>
                  <td>
                    <span class="bench-chip">{{ row.benchmarkLabel }}</span>
                  </td>
                  <td class="mono">{{ row.valAText }}</td>
                  <td class="mono">{{ row.valBText }}</td>
                  <td class="mono" :class="row.deltaClass">{{ row.deltaText }}</td>
                  <td class="mono" :class="row.deltaClass">{{ row.pctText }}</td>
                </tr>
                <tr v-if="alignedCompareMetrics.length === 0">
                  <td colspan="7" class="empty-td">
                    当前所选两个测试批次均未包含专项定量评估指标（如定位跟踪误差 RMSE/MAE 或故障恢复耗时），可选择包含评估规则的业务测试进行定量指标比对。
                  </td>
                </tr>
              </tbody>
            </table>
          </div>
        </section>
      </template>
    </main>

    <!-- RIGHT PANE MODE 2: Single-Batch 3-Tier Pyramid Formal Evaluation Report -->
    <main class="report-main" v-else-if="displayRunSummary">
      <!-- ==================== 【第一区：核心验收结论与关键指标总览】 ==================== -->
      <section class="tier-overview-block">
        <!-- 1.1 Hero Conclusion Card -->
        <div class="summary-bar" :class="'hero-tone-' + currentVerdictInfo.codeTone">
          <div class="hero-top-row">
            <div class="title-row">
              <span
                class="big-verdict"
                :class="'tone-' + currentVerdictInfo.codeTone"
                :title="verdictTooltipText"
              >
                {{ currentVerdictInfo.codeLabel }}
              </span>
              <span v-if="currentVerdictInfo.categoryTone === 'sys'" class="cat-badge" :class="'cat-' + currentVerdictInfo.categoryTone">
                {{ currentVerdictInfo.categoryLabel }}
              </span>
              <span v-if="isLiveMode" class="live-tag">
                {{ store.activeRun.running ? '● 实时采集中' : '实时运行快照' }}
              </span>
              <h2 class="rep-title" :title="sanitizeDisplayText(displayRunSummary.case_name)">{{ formatConciseCaseTitle(displayRunSummary.case_name) }}</h2>

              <!-- Header Batch Remark Pill / Add Button -->
              <span
                v-if="getRunNote(displayRunSummary.run_id) && !(editingNoteRunId === displayRunSummary.run_id && editingNoteContext === 'header')"
                class="batch-note-pill hdr-note-pill"
                role="button"
                tabindex="0"
                title="点击编辑当前批次的实验方案或工况备注"
                @click="startEditRunNote(displayRunSummary.run_id, 'header')"
                @keydown.enter.prevent="startEditRunNote(displayRunSummary.run_id, 'header')"
              >
                <UiIcon name="tag" :size="11" /> {{ getRunNote(displayRunSummary.run_id) }} <UiIcon name="edit" :size="11" />
              </span>
              <button
                v-else-if="!(editingNoteRunId === displayRunSummary.run_id && editingNoteContext === 'header')"
                type="button"
                class="hdr-add-note-btn"
                title="为当前批次添加方案/工况备注标签（如：方案A、高丢包弱网）"
                @click="startEditRunNote(displayRunSummary.run_id, 'header')"
              >
                + 备注
              </button>
            </div>

            <div class="export-btns">
              <!-- Configurable Reference Baseline Threshold Popover Trigger -->
              <div class="bl-popover-anchor" @click.stop>
                <button
                  type="button"
                  class="baseline-cfg-btn"
                  :class="{ active: showBaselinePopover }"
                  :aria-expanded="showBaselinePopover"
                  title="自定义或开关定量评估指标的参考参考阈值（实时更新指标卡片与导出报告）"
                  @click="showBaselinePopover = !showBaselinePopover"
                >
                  <UiIcon name="sliders" :size="13" /> 参考阈值
                </button>

                <div v-if="showBaselinePopover" class="baseline-popover">
                  <div class="bl-pop-hdr">
                    <strong>参考阈值设置</strong>
                    <button
                      type="button"
                      class="bl-pop-close"
                      title="关闭弹窗"
                      @click="showBaselinePopover = false"
                    >
                      ×
                    </button>
                  </div>
                  <p class="bl-pop-note">
                    参考基线用于辅助标识定量指标对标状态并同步写入导出报告，不修改任何原始采样与底层业务断言结论。
                  </p>

                  <label class="bl-toggle-row">
                    <input
                      type="checkbox"
                      v-model="benchmarkConfig.enabled"
                      @change="handleBenchmarkConfigChange"
                    />
                    <span>显示参考基线对标</span>
                  </label>

                  <div class="bl-fields-grid" :class="{ muted: !benchmarkConfig.enabled }">
                    <label class="bl-field">
                      <span>RMSE 参考基线 ({{ benchmarkSpatialUnit }})</span>
                      <input
                        type="number"
                        min="0.5"
                        step="0.5"
                        :disabled="!benchmarkConfig.enabled"
                        v-model.number="benchmarkConfig.rmseMaxM"
                        @change="handleBenchmarkConfigChange"
                      />
                    </label>
                    <label class="bl-field">
                      <span>MAE 参考基线 ({{ benchmarkSpatialUnit }})</span>
                      <input
                        type="number"
                        min="0.5"
                        step="0.5"
                        :disabled="!benchmarkConfig.enabled"
                        v-model.number="benchmarkConfig.maeMaxM"
                        @change="handleBenchmarkConfigChange"
                      />
                    </label>
                    <label class="bl-field">
                      <span>峰值误差基线 ({{ benchmarkSpatialUnit }})</span>
                      <input
                        type="number"
                        min="1"
                        step="1"
                        :disabled="!benchmarkConfig.enabled"
                        v-model.number="benchmarkConfig.peakErrorMaxM"
                        @change="handleBenchmarkConfigChange"
                      />
                    </label>
                    <label class="bl-field">
                      <span>故障检出时限 (ms)</span>
                      <input
                        type="number"
                        min="100"
                        step="100"
                        :disabled="!benchmarkConfig.enabled"
                        v-model.number="benchmarkConfig.detectMaxMs"
                        @change="handleBenchmarkConfigChange"
                      />
                    </label>
                    <label class="bl-field bl-field-wide">
                      <span>故障接管恢复时限 (ms)</span>
                      <input
                        type="number"
                        min="200"
                        step="500"
                        :disabled="!benchmarkConfig.enabled"
                        v-model.number="benchmarkConfig.recoveryMaxMs"
                        @change="handleBenchmarkConfigChange"
                      />
                    </label>
                  </div>

                  <div class="bl-pop-actions">
                    <button type="button" class="aux-btn" @click="resetBenchmarkToDefaults">
                      恢复默认
                    </button>
                    <button
                      type="button"
                      class="aux-btn primary-outline"
                      @click="showBaselinePopover = false"
                    >
                      完成
                    </button>
                  </div>
                </div>
              </div>

              <button
                class="exp-btn"
                @click="handleExportMarkdown"
                title="导出包含三层递进判定结论、定量评估指标对标、分阶段业务核查与时序记录的评定报告"
              >
                <UiIcon name="download" :size="12" /> 导出报告 (.md)
              </button>
              <button
                class="exp-btn"
                @click="handleExportCsv"
                :disabled="displaySamples.length === 0"
                title="导出带 UTF-8 BOM 的多节点原始采样序列 CSV 文件"
              >
                <UiIcon name="download" :size="12" /> 导出数据 (.csv)
              </button>
            </div>
          </div>

          <!-- Inline Header Note Editor -->
          <div
            v-if="editingNoteRunId === displayRunSummary.run_id && editingNoteContext === 'header'"
            class="hdr-note-editor"
          >
            <div class="hdr-note-input-row">
              <input
                v-model="editingNoteDraft"
                type="text"
                class="note-inline-input hdr-input"
                placeholder="输入当前批次备注（如：方案A / 高丢包弱网）..."
                maxlength="40"
                @keydown.enter.prevent="commitRunNote(displayRunSummary.run_id)"
                @keydown.esc.prevent="cancelEditRunNote"
              />
              <button
                type="button"
                class="note-act-btn save"
                @click="commitRunNote(displayRunSummary.run_id)"
              >
                保存备注
              </button>
              <button
                v-if="getRunNote(displayRunSummary.run_id)"
                type="button"
                class="note-act-btn clear"
                @click="clearRunNote(displayRunSummary.run_id)"
              >
                清除
              </button>
              <button type="button" class="note-act-btn" @click="cancelEditRunNote">
                取消
              </button>
            </div>
            <div class="hdr-note-presets">
              <span class="preset-hint">快捷标签：</span>
              <button
                v-for="preset in BATCH_NOTE_PRESETS"
                :key="preset"
                type="button"
                class="preset-chip"
                @click="editingNoteDraft = preset"
              >
                {{ preset }}
              </button>
            </div>
          </div>

          <!-- At-a-Glance Scannable KPI Strip -->
          <div class="hero-kpi-strip">
            <div class="kpi-pills-left">
              <span class="kpi-chip">
                <span class="kpi-lbl">总耗时</span>
                <strong class="mono tabular-nums">{{ (displayDurationMs / 1000).toFixed(2) }} s</strong>
              </span>
              <span class="kpi-chip">
                <span class="kpi-lbl">执行步骤</span>
                <strong class="mono tabular-nums">{{ displayRunSummary.passed_steps }}/{{ displayRunSummary.total_steps }}</strong>
              </span>
              <span class="kpi-chip">
                <span class="kpi-lbl">业务断言</span>
                <strong class="mono tabular-nums">{{ displayRunSummary.passed_assertions }}/{{ displayRunSummary.total_assertions }}</strong>
              </span>
              <span class="kpi-chip" :title="participatingNodesSummary">
                <span class="kpi-lbl">参测节点</span>
                <strong class="tabular-nums">{{ participatingNodes.length || '-' }} 个</strong>
              </span>
              <span class="kpi-chip kpi-scenario" :title="perturbationSummary">
                <span class="kpi-lbl">测试条件</span>
                <strong>{{ perturbationSummary }}</strong>
              </span>
            </div>

            <div class="kpi-meta-right">
              <span class="meta-time mono tabular-nums">{{ formatFullDateTime(displayRunSummary.start_epoch_ms) }}</span>
              <button
                type="button"
                class="engine-meta-toggle"
                :class="{ active: showEngineDetails || hasAbnormalTemporalBadge }"
                @click="showEngineDetails = !showEngineDetails"
                title="展开或收起批次号、参测节点清单及时钟同步等底层调度信息"
              >
                {{ showEngineDetails ? '收起详情 ▴' : '批次详情 ▾' }}
              </button>
            </div>
          </div>

          <!-- Progressive Disclosure: Engine & Clock Sync Metadata (Collapsed by default unless warning exists) -->
          <div v-if="showEngineDetails || hasAbnormalTemporalBadge" class="engine-details-drawer">
            <div class="edd-line">
              <span>批次编号: <strong class="mono">{{ displayRunSummary.run_id }}</strong></span>
              <span class="rc-dot-sep">·</span>
              <span>{{ participatingNodesSummary }}</span>
            </div>
            <div v-if="temporalBenchmarkBadges.length > 0" class="temporal-bench-strip">
              <span
                v-for="tb in temporalBenchmarkBadges"
                :key="tb.key"
                class="tb-badge"
                :class="'tb-' + tb.tone"
                :title="tb.tooltip"
              >
                <span class="tb-lbl">{{ tb.label }}</span>
                <strong class="tb-val mono">{{ tb.value }}</strong>
              </span>
            </div>
          </div>
        </div>

        <!-- 1.2 三层递进判定路径条 -->
        <div class="verdict-pyramid-strip">
          <template v-for="(step, idx) in threeLayerVerdictSteps" :key="step.layer">
            <div class="verdict-layer-card" :class="'vlc-' + step.status">
              <div class="vlc-top">
                <span class="vlc-title">{{ step.title }}</span>
                <span class="layer-badge" :class="'lb-' + step.status">{{ step.badgeText }}</span>
              </div>
              <div class="vlc-detail">{{ sanitizeDisplayText(step.detailText) }}</div>
            </div>
            <div v-if="idx < threeLayerVerdictSteps.length - 1" class="vlc-arrow" aria-hidden="true">
              →
            </div>
          </template>
        </div>

        <!-- 1.3 失败/违约根因置顶提示框 (Rendered ONLY when verdict is not PASS / PASS_ON_TIME and not RUNNING) -->
        <div
          v-if="failureRootCause"
          class="root-cause-callout"
          :class="'rc-tone-' + failureRootCause.tone"
        >
          <div class="rc-callout-hdr">
            <span class="rc-callout-badge">{{ failureRootCause.badge }}</span>
            <strong>{{ failureRootCause.headline }}</strong>
          </div>
          <div class="rc-callout-meta">
            <span>所属阶段：<strong>{{ failureRootCause.stage }}</strong></span>
            <span>关联节点：<strong>{{ failureRootCause.node }}</strong></span>
            <span>触发核查项：<strong>{{ failureRootCause.checkItem }}</strong></span>
          </div>
          <div class="rc-callout-detail">{{ failureRootCause.detail }}</div>
        </div>

        <!-- 1.4 核心定量评估指标对标卡 (Rendered ONLY when quantitative metrics exist — no orphaned baseline bar!) -->
        <div class="metrics-grid" v-if="enrichedComputedMetrics.length > 0">
          <div
            v-for="(item, idx) in enrichedComputedMetrics"
            :key="item.raw.metric_name + '-' + idx"
            class="metric-card"
            :class="[metricCardTone(item.raw.metric_name), 'mc-bench-' + item.benchmark.tone]"
            :title="sanitizeDisplayText(item.raw.detail)"
          >
            <div class="mc-top-row">
              <div class="mc-name">{{ sanitizeDisplayText(item.raw.metric_name) }}</div>
              <span
                v-if="item.benchmark.tone !== 'neutral'"
                class="mc-compliance-badge"
                :class="'mcb-' + item.benchmark.tone"
              >
                {{ item.benchmark.statusText }}
              </span>
            </div>
            <div class="mc-val-row">
              <span class="mc-val tabular-nums">{{ formatMetricVal(item.raw.metric_value) }}</span>
              <span class="mc-unit" v-if="item.raw.unit">{{ item.raw.unit }}</span>
            </div>
            <div v-if="item.benchmark.tone !== 'neutral'" class="mc-bench-row">
              <span class="mc-bench-pill">
                {{ item.benchmark.benchmarkLabel }}
              </span>
            </div>
            <div class="mc-detail">{{ cleanUiText(item.raw.detail || '自动配对统计指标') }}</div>
          </div>
        </div>
        <div class="live-metrics-hint" v-else-if="isLiveMode && store.activeRun.running">
          测试正在运行中：执行阶段结束后中心节点将自动配对汇总定量评估误差与恢复耗时指标。
        </div>
      </section>

      <!-- ==================== 【第二区（首屏核心视觉区）：可视化过程曲线与多维证据】 ==================== -->
      <section ref="evidenceSectionRef" class="panel-card evidence-section">
        <div class="evidence-tabs-bar">
          <div class="evidence-tabs-left">
            <div class="evidence-tab-list" role="tablist">
              <button
                role="tab"
                :aria-selected="activeEvidenceTab === 'curve'"
                class="evidence-tab"
                :class="{ active: activeEvidenceTab === 'curve' }"
                @click="activeEvidenceTab = 'curve'"
              >
                指标曲线
              </button>
              <button
                role="tab"
                :aria-selected="activeEvidenceTab === 'swimlane'"
                class="evidence-tab"
                :class="{ active: activeEvidenceTab === 'swimlane' }"
                @click="activeEvidenceTab = 'swimlane'"
              >
                时间线回放
              </button>
              <button
                role="tab"
                :aria-selected="activeEvidenceTab === 'resource'"
                class="evidence-tab"
                :class="{ active: activeEvidenceTab === 'resource' }"
                @click="activeEvidenceTab = 'resource'"
              >
                资源开销
                <span v-if="resourceMetricSeries.length > 0" class="tab-mini-cnt tabular-nums">
                  {{ resourceNodeStats.length }}
                </span>
              </button>
              <button
                v-if="enrichedItemOutcomes.length > 0"
                role="tab"
                :aria-selected="activeEvidenceTab === 'outcomes'"
                class="evidence-tab"
                :class="{ active: activeEvidenceTab === 'outcomes' }"
                @click="activeEvidenceTab = 'outcomes'"
              >
                断言明细
                <span
                  class="tab-mini-cnt tabular-nums"
                  :class="{ 'is-warn': itemOutcomeAbnormalCount > 0 }"
                >
                  {{ enrichedItemOutcomes.length }}
                </span>
              </button>
            </div>
          </div>

          <!-- Controls shown when Sub-tab 1 (Curve) is active -->
          <div class="chart-controls" v-if="activeEvidenceTab === 'curve'">
            <label class="evt-chk" title="根据步骤日志在横轴标注关键事件虚线与故障持续区间浅色背景带">
              <input type="checkbox" v-model="showEventAnnotations" />
              <span>显示故障区间</span>
            </label>

            <div class="seg-group" v-if="isLiveMode">
              <button
                class="seg-btn"
                :class="{ active: liveWindowSec === 30 }"
                @click="liveWindowSec = 30"
              >
                滚动 30s
              </button>
              <button
                class="seg-btn"
                :class="{ active: liveWindowSec === 60 }"
                @click="liveWindowSec = 60"
              >
                滚动 60s
              </button>
              <button
                class="seg-btn"
                :class="{ active: liveWindowSec === 0 }"
                @click="liveWindowSec = 0"
              >
                全量时间轴
              </button>
            </div>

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
                归一化
              </button>
              <button
                class="seg-btn"
                :class="{ active: scaleMode === 'dual' }"
                @click="scaleMode = 'dual'"
              >
                双纵轴
              </button>
            </div>

            <button
              type="button"
              class="chart-exp-btn"
              :disabled="plottedLines.length === 0"
              title="导出带标题与图例的 2x 高清白底论文插图 PNG"
              @click="handleExportCurvePng"
            >
              <UiIcon name="download" :size="12" /> 导出图片
            </button>
          </div>
        </div>

        <!-- Sub-tab 1: 指标曲线 (Default Active) -->
        <div v-if="activeEvidenceTab === 'curve'" class="evidence-pane">
          <div class="series-bar" v-if="displayMetricSeries.length > 0">
            <div class="series-quick-bar">
              <span class="sq-label">
                显示指标 ({{ activeCheckedSeriesCount }}/{{ displayMetricSeries.length }})
              </span>
              <div class="sq-actions">
                <button
                  v-if="zoomRangeMs"
                  type="button"
                  class="zoom-reset-btn"
                  title="点击或双击曲线图恢复全时段显示"
                  @click="resetCurveZoom"
                >
                  <UiIcon name="search" :size="12" /> 已局部放大 [{{ (zoomRangeMs.startMs / 1000).toFixed(1) }}s ~ {{ (zoomRangeMs.endMs / 1000).toFixed(1) }}s] · 重置全时段
                </button>
                <span v-else class="curve-interact-hint">
                  
                </span>
                <button class="quick-filter-btn" @click="applyCoreSeriesPreset">
                  重置选线
                </button>
                <button class="quick-filter-btn" @click="applyAllBusinessSeriesPreset">
                  全选
                </button>
              </div>
            </div>

            <div class="series-toggles">
              <label
                v-for="(s, idx) in displayMetricSeries"
                :key="seriesKey(s)"
                v-show="showAllSeriesPills || Boolean(enabledSeries[seriesKey(s)])"
                class="series-chk"
                :class="{
                  checked: Boolean(enabledSeries[seriesKey(s)]),
                  derived: s.node_name === '中心评估指标'
                }"
                :style="{
                  borderColor: enabledSeries[seriesKey(s)] ? '#CBD5E1' : '#E2E8F0'
                }"
              >
                <input
                  type="checkbox"
                  v-model="enabledSeries[seriesKey(s)]"
                  @change="onManualSeriesToggle"
                />
                <span
                  class="series-swatch"
                  :style="{ background: enabledSeries[seriesKey(s)] ? seriesColor(idx) : '#CBD5E1' }"
                ></span>
                <span class="series-lbl-txt">
                  [{{ sanitizeDisplayText(s.node_name) }}] {{ shortMetricDisplayName(s.metric_path) }}
                  <em v-if="inferMetricUnit(s.metric_path)" class="unit-hint">
                    ({{ inferMetricUnit(s.metric_path) }})
                  </em>
                </span>
                <span
                  v-if="scaleMode === 'dual' && enabledSeries[seriesKey(s)]"
                  class="axis-pill"
                  :class="resolvedSeriesAxisMap[seriesKey(s)] === 'right' ? 'ax-right' : 'ax-left'"
                  title="点击手动切换该曲线绑定的左/右纵轴"
                  @click.prevent.stop="flipSeriesAxis(seriesKey(s))"
                >
                  [{{ resolvedSeriesAxisMap[seriesKey(s)] === 'right' ? '右轴' : '左轴' }}]
                </span>
              </label>

              <button
                v-if="uncheckedSeriesCount > 0 || showAllSeriesPills"
                type="button"
                class="more-series-toggle-btn"
                @click="showAllSeriesPills = !showAllSeriesPills"
              >
                {{
                  showAllSeriesPills
                    ? '收起未选曲线 ▴'
                    : `+ 展开其余 ${uncheckedSeriesCount} 条可选指标 ▾`
                }}
              </button>
            </div>
          </div>

          <div class="chart-box" v-if="plottedLines.length > 0 || zoomRangeMs !== null">
            <div class="svg-stage-wrap">
              <svg
                ref="curveSvgRef"
                :viewBox="`0 0 ${SVG_W} ${SVG_H}`"
                class="curve-svg"
                :style="{ height: SVG_H + 'px' }"
                @mousemove="onCurveSvgMouseMove"
                @mouseleave="onCurveSvgMouseLeave"
                @mousedown="onCurveSvgMouseDown"
                @dblclick="resetCurveZoom"
              >
                <defs>
                  <clipPath id="main-curve-plot-clip">
                    <rect :x="PLOT_LEFT" :y="PLOT_TOP" :width="PLOT_W" :height="PLOT_H" />
                  </clipPath>
                </defs>

                <!-- Clean White Plot Background -->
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
                stroke-dasharray="3,3"
              />

              <!-- Fault Injection Active Duration Background Bands -->
              <template v-if="showEventAnnotations">
                <g v-for="(fb, fi) in renderedFaultBands" :key="'fb-' + fi">
                  <rect
                    :x="fb.x1"
                    :y="PLOT_TOP"
                    :width="Math.max(3, fb.x2 - fb.x1)"
                    :height="PLOT_H"
                    fill="rgba(220, 38, 38, 0.08)"
                    stroke="rgba(220, 38, 38, 0.36)"
                    stroke-width="1"
                    stroke-dasharray="3,2"
                  >
                    <title>{{ fb.tooltip }}</title>
                  </rect>
                  <text
                    v-if="fb.x2 - fb.x1 >= 56"
                    :x="(fb.x1 + fb.x2) / 2"
                    :y="PLOT_BOTTOM - 7"
                    text-anchor="middle"
                    font-size="9.5"
                    font-weight="600"
                    fill="#B91C1C"
                  >
                    {{ fb.bandLabel }}
                  </text>
                </g>
              </template>

              <!-- Axes Spines -->
              <line
                :x1="PLOT_LEFT"
                :y1="PLOT_TOP"
                :x2="PLOT_LEFT"
                :y2="PLOT_BOTTOM"
                stroke="#CBD5E1"
                stroke-width="1.2"
              />
              <line
                :x1="PLOT_LEFT"
                :y1="PLOT_BOTTOM"
                :x2="PLOT_RIGHT"
                :y2="PLOT_BOTTOM"
                stroke="#CBD5E1"
                stroke-width="1.2"
              />
              <line
                v-if="scaleMode === 'dual'"
                :x1="PLOT_RIGHT"
                :y1="PLOT_TOP"
                :x2="PLOT_RIGHT"
                :y2="PLOT_BOTTOM"
                stroke="#CBD5E1"
                stroke-width="1.2"
              />

              <!-- Left Y-Axis Physical Unit Header & Tick Values -->
              <text
                :x="PLOT_LEFT - 6"
                :y="PLOT_TOP - 8"
                text-anchor="end"
                font-size="10.5"
                font-weight="700"
                fill="#1D6FE2"
              >
                {{ leftAxisHeader }}
              </text>
              <text
                v-for="(tk, li) in yGridTicks"
                :key="'ly-' + li"
                :x="PLOT_LEFT - 6"
                :y="tk.y + 3.5"
                text-anchor="end"
                font-size="10"
                fill="#475569"
              >
                {{ tk.leftLabel }}
              </text>

              <!-- Right Y-Axis Physical Unit Header & Tick Values (Dual-Axis Mode) -->
              <template v-if="scaleMode === 'dual'">
                <text
                  :x="PLOT_RIGHT + 6"
                  :y="PLOT_TOP - 8"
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
                  :x="PLOT_RIGHT + 6"
                  :y="tk.y + 3.5"
                  text-anchor="start"
                  font-size="10"
                  fill="#475569"
                >
                  {{ tk.rightLabel }}
                </text>
              </template>

              <!-- X-Axis Elapsed Time Ticks -->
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

              <!-- Key Event Vertical Dashed Markers & Top Staggered Labels -->
              <template v-if="showEventAnnotations">
                <g v-for="(ev, ei) in renderedEventMarkers" :key="'ev-' + ei">
                  <title>{{ ev.tooltip }}</title>
                  <line
                    :x1="ev.cx"
                    :y1="ev.labelY + 4"
                    :x2="ev.cx"
                    :y2="PLOT_BOTTOM"
                    :stroke="ev.color"
                    stroke-width="1.2"
                    stroke-dasharray="4,3"
                    opacity="0.82"
                  />
                  <circle :cx="ev.cx" :cy="PLOT_TOP" r="2.6" :fill="ev.color" />
                  <text
                    :x="ev.textX"
                    :y="ev.labelY"
                    :text-anchor="ev.anchor"
                    font-size="9.5"
                    font-weight="600"
                    :fill="ev.color"
                  >
                    {{ ev.label }}
                  </text>
                </g>
              </template>

              <!-- Metric Polylines & Hoverable Data Points -->
              <g clip-path="url(#main-curve-plot-clip)">
                <g v-for="ln in plottedLines" :key="ln.key">
                  <polyline
                    :points="ln.pointsAttr"
                    fill="none"
                    :stroke="ln.color"
                    stroke-width="2"
                    :stroke-dasharray="ln.dashArray"
                    stroke-linejoin="round"
                  />
                  <circle
                    v-for="(pt, pi) in ln.dots"
                    :key="pi"
                    :cx="pt.cx"
                    :cy="pt.cy"
                    r="2.6"
                    :fill="ln.color"
                  >
                    <title>{{ pt.tooltip }}</title>
                  </circle>
                </g>
              </g>

              <!-- Drag-to-Zoom Selection Band -->
              <rect
                v-if="dragZoom.active && Math.abs(dragZoom.currentPlotX - dragZoom.startPlotX) >= 4"
                class="zoom-select-band"
                :x="Math.min(dragZoom.startPlotX, dragZoom.currentPlotX)"
                :y="PLOT_TOP"
                :width="Math.abs(dragZoom.currentPlotX - dragZoom.startPlotX)"
                :height="PLOT_H"
                fill="rgba(29, 111, 226, 0.14)"
                stroke="#1D6FE2"
                stroke-width="1.2"
                stroke-dasharray="4,2"
              />

              <!-- Multi-Series Hover Crosshair Guide Line & Active Point Highlights -->
              <g
                v-if="hoverCrosshair && !dragZoom.active"
                class="crosshair-overlay-g"
                pointer-events="none"
              >
                <line
                  class="crosshair-line"
                  :x1="hoverCrosshair.plotX"
                  :y1="PLOT_TOP"
                  :x2="hoverCrosshair.plotX"
                  :y2="PLOT_BOTTOM"
                  stroke="#334155"
                  stroke-width="1.2"
                  stroke-dasharray="4,3"
                  opacity="0.85"
                />
                <g v-for="item in hoverCrosshair.readouts" :key="'ch-pt-' + item.key">
                  <circle
                    v-if="item.cx !== null && item.cy !== null"
                    :cx="item.cx"
                    :cy="item.cy"
                    r="5.2"
                    fill="#FFFFFF"
                    :stroke="item.color"
                    stroke-width="2.2"
                  />
                </g>
              </g>
              </svg>

              <!-- Floating HTML Crosshair Readout Card -->
              <div
                v-if="hoverCrosshair && !dragZoom.active && hoverCrosshair.readouts.length > 0"
                class="curve-crosshair-card"
                :style="hoverCrosshair.cardStyle"
              >
                <div class="ch-card-hdr">
                  <strong>t = {{ (hoverCrosshair.elapsedMs / 1000).toFixed(2) }} s</strong>
                  <span>实测读数</span>
                </div>
                <div class="ch-card-list">
                  <div v-for="item in hoverCrosshair.readouts" :key="'ch-row-' + item.key" class="ch-row">
                    <span class="ch-dot" :style="{ background: item.color }"></span>
                    <span class="ch-name">{{ item.label }}</span>
                    <strong class="ch-val mono">{{ item.valueText }}</strong>
                  </div>
                </div>
              </div>
            </div>

            <PaneSplitter
              direction="horizontal"
              title="上下拖拽调节观测指标曲线图高度（双击恢复默认高度）"
              @drag-start="onCurveHeightSplitStart"
              @drag-move="onCurveHeightSplitMove"
              @reset="resetCurveChartHeight"
            />
          </div>
          <div class="empty-chart" v-else>
            {{
              isLiveMode && store.activeRun.running
                ? '正在等待各受控节点上报周期采样数据...'
                : '当前批次暂无数值型采样曲线，或尚未勾选任何展示指标'
            }}
          </div>
        </div>

        <!-- Sub-tab 2: 时间线回放 -->
        <div v-else-if="activeEvidenceTab === 'swimlane'" class="evidence-pane swimlane-pane">
          <MultiNodeSwimlaneTimeline
            mode="runtime"
            :step-logs="displayStepLogs"
            :assertions="displayAssertions"
            :run-summary="displayRunSummary"
            :duration-ms="displayDurationMs"
          />
        </div>

        <!-- Sub-tab 3: 资源开销 -->
        <div v-else-if="activeEvidenceTab === 'resource'" class="evidence-pane resource-pane">
          <template v-if="resourceNodeStats.length > 0">
            <div class="res-sub-title">
              <strong>节点资源占用统计表</strong>
              <span class="res-sub-hint">自动聚合运行期采集的业务实例（容器 / 原生进程 / 服务单元）与节点主机 CPU（%）及内存（MB / %）开销</span>
            </div>

            <div class="tbl-wrap">
              <table class="rep-table">
                <thead>
                  <tr>
                    <th>参测受控节点</th>
                    <th>监控口径</th>
                    <th>CPU 均值 (%)</th>
                    <th>CPU 峰值 (%)</th>
                    <th>内存均值</th>
                    <th>内存峰值</th>
                    <th>采样点数</th>
                  </tr>
                </thead>
                <tbody>
                  <tr v-for="st in resourceNodeStats" :key="st.nodeName">
                    <td class="dim-col">{{ sanitizeDisplayText(st.nodeName) }}</td>
                    <td>
                      <span class="scope-tag">{{ st.scopeLabel }}</span>
                    </td>
                    <td class="mono">{{ st.cpuAvgText }}</td>
                    <td class="mono"><strong>{{ st.cpuMaxText }}</strong></td>
                    <td class="mono">{{ st.memAvgText }}</td>
                    <td class="mono"><strong>{{ st.memMaxText }}</strong></td>
                    <td class="mono">{{ st.sampleCount }}</td>
                  </tr>
                </tbody>
              </table>
            </div>

            <!-- Dedicated Dual-Axis Resource Overhead SVG Curve (Left: CPU %, Right: Memory MB) -->
            <div class="res-chart-block" v-if="resourcePlottedLines.length > 0">
              <div class="res-chart-hdr">
                <strong>资源占用双轴时序曲线（左轴：CPU 占用率 % · 右轴：内存开销 MB）</strong>
                <div class="res-legend-list">
                  <label
                    v-for="(rs, rIdx) in resourceChartSeries"
                    :key="seriesKey(rs)"
                    class="series-chk"
                    :class="{ checked: Boolean(enabledResourceSeries[seriesKey(rs)]) }"
                  >
                    <input type="checkbox" v-model="enabledResourceSeries[seriesKey(rs)]" />
                    <span
                      class="series-swatch"
                      :style="{
                        background: enabledResourceSeries[seriesKey(rs)]
                          ? seriesColor(rIdx)
                          : '#CBD5E1'
                      }"
                    ></span>
                    <span class="series-lbl-txt">
                      [{{ sanitizeDisplayText(rs.node_name) }}] {{ shortMetricDisplayName(rs.metric_path) }}
                      <em class="unit-hint">({{ isMemoryMbPath(rs.metric_path) ? '右轴 MB' : '左轴 %' }})</em>
                    </span>
                  </label>
                </div>
              </div>

              <div class="chart-box">
                <svg :viewBox="`0 0 ${SVG_W} ${RES_SVG_H}`" class="resource-svg">
                  <rect
                    :x="PLOT_LEFT"
                    :y="RES_PLOT_TOP"
                    :width="PLOT_W"
                    :height="RES_PLOT_H"
                    fill="#FFFFFF"
                  />
                  <line
                    v-for="(tk, gi) in resourceYGridTicks"
                    :key="'rgy-' + gi"
                    :x1="PLOT_LEFT"
                    :y1="tk.y"
                    :x2="PLOT_RIGHT"
                    :y2="tk.y"
                    stroke="#E2E8F0"
                    stroke-dasharray="3,3"
                  />
                  <line :x1="PLOT_LEFT" :y1="RES_PLOT_TOP" :x2="PLOT_LEFT" :y2="RES_PLOT_BOTTOM" stroke="#CBD5E1" stroke-width="1.2" />
                  <line :x1="PLOT_LEFT" :y1="RES_PLOT_BOTTOM" :x2="PLOT_RIGHT" :y2="RES_PLOT_BOTTOM" stroke="#CBD5E1" stroke-width="1.2" />
                  <line :x1="PLOT_RIGHT" :y1="RES_PLOT_TOP" :x2="PLOT_RIGHT" :y2="RES_PLOT_BOTTOM" stroke="#CBD5E1" stroke-width="1.2" />

                  <text :x="PLOT_LEFT - 6" :y="RES_PLOT_TOP - 8" text-anchor="end" font-size="10.5" font-weight="700" fill="#1D6FE2">
                    CPU 占用率 (%)
                  </text>
                  <text
                    v-for="(tk, li) in resourceYGridTicks"
                    :key="'rly-' + li"
                    :x="PLOT_LEFT - 6"
                    :y="tk.y + 3.5"
                    text-anchor="end"
                    font-size="10"
                    fill="#475569"
                  >
                    {{ tk.leftLabel }}
                  </text>

                  <text :x="PLOT_RIGHT + 6" :y="RES_PLOT_TOP - 8" text-anchor="start" font-size="10.5" font-weight="700" fill="#0D9488">
                    内存开销 (MB)
                  </text>
                  <text
                    v-for="(tk, ri) in resourceYGridTicks"
                    :key="'rry-' + ri"
                    :x="PLOT_RIGHT + 6"
                    :y="tk.y + 3.5"
                    text-anchor="start"
                    font-size="10"
                    fill="#475569"
                  >
                    {{ tk.rightLabel }}
                  </text>

                  <text
                    v-for="(xt, xi) in xTicks"
                    :key="'rxt-' + xi"
                    :x="xt.x"
                    :y="RES_PLOT_BOTTOM + 16"
                    :text-anchor="xt.anchor"
                    font-size="10"
                    fill="#475569"
                  >
                    {{ xt.label }}
                  </text>

                  <g v-for="ln in resourcePlottedLines" :key="'rln-' + ln.key">
                    <polyline
                      :points="ln.pointsAttr"
                      fill="none"
                      :stroke="ln.color"
                      stroke-width="2"
                      :stroke-dasharray="ln.isMem ? '5,3' : undefined"
                      stroke-linejoin="round"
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
                </svg>
              </div>
            </div>
          </template>

          <div v-else class="empty-chart">
            该测试运行批次未采集受控节点容器或主机的 CPU / 内存资源开销采样项。
          </div>
        </div>

        <!-- Sub-tab 4: 断言明细 (Progressive Disclosure for 6-state & [Δt_min, Δt_max] interval table) -->
        <div v-else-if="activeEvidenceTab === 'outcomes'" class="evidence-pane outcomes-pane">
          <div class="outcomes-toolbar">
            <div class="outcomes-summary-chips">
              <span class="os-chip">共 {{ enrichedItemOutcomes.length }} 项核查</span>
              <span class="os-chip os-exec">已执行 {{ itemOutcomeStats.executedCount }}</span>
              <span v-if="itemOutcomeStats.adjustedCount > 0" class="os-chip os-adjust">
                动态调整 {{ itemOutcomeStats.adjustedCount }}
              </span>
              <span v-if="itemOutcomeStats.cancelledCount > 0" class="os-chip os-warn">
                已取消 {{ itemOutcomeStats.cancelledCount }}
              </span>
              <span v-if="itemOutcomeStats.onTimeCount > 0" class="os-chip os-pass">
                按时达标 {{ itemOutcomeStats.onTimeCount }}
              </span>
              <span v-if="itemOutcomeStats.inconclusiveCount > 0" class="os-chip os-warn">
                证据不足 {{ itemOutcomeStats.inconclusiveCount }}
              </span>
              <span v-if="tableWindowSnapshotStat" class="os-chip os-snap" :title="tableWindowSnapshotStat.tooltip">
                {{ tableWindowSnapshotStat.label }}
              </span>
            </div>

            <div class="outcomes-filter-actions">
              <label class="evt-chk">
                <input type="checkbox" v-model="outcomesOnlyKeyItems" />
                <span>仅看带时限或异常项</span>
              </label>
            </div>
          </div>

          <div class="tbl-wrap" v-if="displayedItemOutcomes.length > 0">
            <table class="rep-table outcomes-table">
              <thead>
                <tr>
                  <th style="width: 280px">核查子项（自然语义）</th>
                  <th style="width: 130px">执行状态</th>
                  <th style="width: 108px">功能核验</th>
                  <th style="width: 235px">响应误差区间 [Δt_min, Δt_max]</th>
                  <th style="width: 120px">时效结论</th>
                  <th>实测结果摘要</th>
                </tr>
              </thead>
              <tbody>
                <tr
                  v-for="row in displayedItemOutcomes"
                  :key="row.raw.item_id"
                  :class="'outcome-row-' + row.timingInfo.tone"
                >
                  <td>
                    <div class="io-name-cell" :title="row.rawTitle">
                      <div class="io-id-line">
                        <span class="io-id-code mono">{{ row.raw.item_id }}</span>
                        <span v-if="row.raw.optional_flag" class="io-opt-tag is-opt">可选</span>
                      </div>
                      <div class="io-title-txt">{{ row.displayName }}</div>
                    </div>
                  </td>

                  <td>
                    <span
                      class="exec-status-badge"
                      :class="'es-' + row.execInfo.tone"
                      :title="row.execInfo.code"
                    >
                      {{ row.execInfo.label }}
                    </span>
                  </td>

                  <td>
                    <div class="func-cell-stack">
                      <span
                        class="bool-layer-pill"
                        :class="
                          row.raw.functional_pass && row.raw.stimulus_valid
                            ? 'bl-ok'
                            : !row.execInfo.isExecuted
                              ? 'bl-skip'
                              : 'bl-fail'
                        "
                      >
                        {{
                          !row.execInfo.isExecuted
                            ? '— 未核验'
                            : !row.raw.stimulus_valid
                              ? '✗ 指令未生效'
                              : row.raw.functional_pass
                                ? '✓ 达标'
                                : '✗ 未达标'
                        }}
                      </span>
                      <span v-if="row.raw.late_recovered" class="late-rec-mini">扩展期晚恢复</span>
                    </div>
                  </td>

                  <td>
                    <div v-if="row.hasTimingInterval" class="interval-compare-cell">
                      <div class="ic-top-text mono tabular-nums">
                        <strong class="ic-bounds">[{{ row.dtMinText }}, {{ row.dtMaxText }}] ms</strong>
                        <span class="ic-vs">
                          {{ row.hasDeadline ? `时限 ≤ ${row.deadlineText} ms` : '即时核查（无时限）' }}
                        </span>
                      </div>
                      <div v-if="row.hasDeadline" class="ic-bar-track" :title="row.barTooltip">
                        <div
                          class="ic-bar-range"
                          :class="'ic-tone-' + row.barTone"
                          :style="{
                            left: row.barLeftPct + '%',
                            width: row.barWidthPct + '%'
                          }"
                        ></div>
                        <div
                          class="ic-obs-tick"
                          :style="{ left: row.obsPct + '%' }"
                        ></div>
                        <div
                          class="ic-deadline-marker"
                          :style="{ left: row.deadlinePct + '%' }"
                          :title="`业务响应时限 δ_biz = ${row.deadlineText} ms`"
                        ></div>
                      </div>
                      <div class="ic-sub-text mono tabular-nums">
                        观测 {{ row.dtObsText }} ms · 误差带 {{ row.intervalWidthText }} ms
                      </div>
                    </div>
                    <div v-else class="interval-empty-text mono">
                      —{{ row.hasDeadline ? `（时限 ≤ ${row.deadlineText} ms）` : '（未进入时效核验）' }}
                    </div>
                  </td>

                  <td>
                    <span
                      class="timing-outcome-badge"
                      :class="'to-' + row.timingInfo.tone"
                      :title="row.timingInfo.code"
                    >
                      {{ row.timingInfo.label }}
                    </span>
                  </td>

                  <td class="io-detail-cell">
                    {{ row.cleanDetail }}
                  </td>
                </tr>
              </tbody>
            </table>
          </div>
          <div v-else class="empty-chart">
            全部核查子项均为无时限即时达标项，取消勾选右上角「仅看带时限或异常项」可查看全部 {{ enrichedItemOutcomes.length }} 项明细。
          </div>
        </div>
      </section>

      <!-- ==================== 【第三区：分阶段执行与断言核查明细（默认按需展开）】 ==================== -->
      <section class="panel-card checklist-section">
        <div class="sec-hdr">
          <div class="hdr-left">
            <strong>分阶段执行明细</strong>
            <span class="checklist-hint">（点击任意阶段展开具体步骤与断言记录；存在异常的阶段自动展开）</span>
          </div>
          <label class="raw-debug-toggle">
            <input type="checkbox" v-model="showRawDebugDetails" />
            <span>显示原始求值表达式</span>
          </label>
        </div>

        <div class="stage-cards-stack">
          <div
            v-for="stg in stageChecklists"
            :key="stg.stageName"
            class="stage-check-card"
            :class="{
              'has-failure': stg.failureCount > 0,
              'all-passed': stg.failureCount === 0 && stg.totalCount > 0,
              'is-empty': stg.totalCount === 0
            }"
          >
            <button
              type="button"
              class="stage-card-hdr"
              @click="toggleStageCard(stg.stageName)"
            >
              <div class="stg-hdr-left">
                <span class="stg-chevron">{{ isStageExpanded(stg) ? '▾' : '▸' }}</span>
                <span class="stg-status-dot" :class="stg.failureCount > 0 ? 'dot-fail' : stg.totalCount > 0 ? 'dot-pass' : 'dot-idle'"></span>
                <strong class="stg-title">{{ stg.stageName }}</strong>
                <span class="stg-summary-txt">{{ stg.summaryText }}</span>
              </div>
              <div class="stg-hdr-right">
                <span v-if="stg.failureCount > 0" class="stg-pill pill-fail">
                  {{ stg.failureCount }} 项未达标
                </span>
                <span v-else-if="stg.totalCount > 0" class="stg-pill pill-pass">
                  100% 通过
                </span>
                <span v-else class="stg-pill pill-idle">无记录</span>
              </div>
            </button>

            <div v-if="isStageExpanded(stg)" class="stage-card-body">
              <!-- Stage Assertions Checklist -->
              <div v-if="stg.assertions.length > 0" class="chk-sub-group">
                <div class="chk-group-title">
                  业务状态断言核查（{{ stg.passedAssertionCount }}/{{ stg.assertions.length }} 项通过）
                </div>
                <div class="chk-items-list">
                  <div
                    v-for="(a, ai) in stg.assertions"
                    :key="a.assertion_id + '-' + ai"
                    class="chk-row"
                    :class="{ 'row-failed': !a.passed }"
                  >
                    <div class="chk-row-main">
                      <span class="chk-state-badge" :class="a.passed ? 'st-ok' : 'st-err'">
                        {{ a.passed ? '通过' : '未达标' }}
                      </span>
                      <span class="mode-tag">{{ modeText(a.mode) }}</span>
                      <span class="chk-expr-human">
                        {{ formatHumanAssertionExpression(a.expression) }}
                      </span>
                      <span class="chk-eval-human" :class="a.passed ? 'ok-txt' : 'err-txt'">
                        {{ cleanUiText(formatHumanAssertionDetail(a)) }}
                      </span>
                      <span class="chk-dur mono">{{ (a.elapsed_ms || 0).toFixed(1) }} ms</span>
                    </div>
                    <div v-if="showRawDebugDetails" class="chk-raw-box mono">
                      <div>ID: {{ a.assertion_id }} | 模式: {{ a.mode }} | 判定码: {{ a.outcome || '-' }} | 功能达标: {{ a.functional_pass ? '是' : '否' }}</div>
                      <div v-if="a.t_in_src_ms || a.first_onset_src_ms || a.hold_required_ms">
                        参考激励: {{ a.after_step_id || '进入断言时刻' }} ({{ a.t_in_src_ms || '-' }} ms, {{ a.t_in_approx_mode || '-' }})
                        | 首次连续达标起点: {{ a.first_onset_src_ms || '-' }} ms
                        | 保持完成: {{ a.hold_confirmed_src_ms || '-' }} ms
                        | 保持时长: {{ a.hold_achieved_ms ?? 0 }} / {{ a.hold_required_ms ?? 0 }} ms
                        | 时限: {{ a.biz_deadline_ms ?? 0 }} ms (扩展观察 {{ a.extended_observe_ms ?? 0 }} ms)
                      </div>
                      <div>原始实测: {{ a.actual_value || '-' }} | 原始期望: {{ a.expected_value || '-' }} | 表达式: {{ a.expression }}</div>
                      <div>原始求值明细: {{ a.detail }}</div>
                    </div>
                  </div>
                </div>
              </div>

              <!-- Stage Execution Steps Checklist -->
              <div v-if="stg.steps.length > 0" class="chk-sub-group">
                <div class="chk-group-title">
                  执行控制步骤（{{ stg.passedStepCount }}/{{ stg.steps.length }} 步完成）
                </div>
                <div class="chk-items-list">
                  <div
                    v-for="(s, si) in stg.steps"
                    :key="s.step_id + '-' + si"
                    class="chk-row"
                    :class="{ 'row-failed': !s.ok }"
                  >
                    <div class="chk-row-main">
                      <span class="chk-state-badge" :class="s.ok ? 'st-ok' : 'st-err'">
                        {{ s.ok ? '完成' : '失败' }}
                      </span>
                      <span class="chk-time mono">{{ relativeStepSec(s.start_epoch_ms) }}</span>
                      <span class="chk-node-tag">{{ sanitizeDisplayText(s.node_name || '中心控制端') }}</span>
                      <span class="chk-expr-human">{{ formatHumanStepTitle(s) }}</span>
                      <span class="chk-eval-human" :class="s.ok ? 'ok-sub-txt' : 'err-txt'">
                        {{ formatHumanStepMessage(s) }}
                      </span>
                      <span class="chk-dur mono">{{ (s.duration_ms || 0).toFixed(1) }} ms</span>
                    </div>
                    <div v-if="showRawDebugDetails" class="chk-raw-box mono">
                      <div>步骤编号: {{ s.step_id }} | 动作类型: {{ s.action_type }} | 目标路径: {{ s.target_path || '-' }}</div>
                      <div>原始返回消息: {{ s.message }}</div>
                    </div>
                  </div>
                </div>
              </div>

              <div v-if="stg.totalCount === 0" class="chk-empty-row">
                该阶段无步骤或断言记录。
              </div>
            </div>
          </div>
        </div>
      </section>
    </main>

    <div class="empty-main" v-else>
      请从左侧「测试运行批次」列表中选择一条测试批次记录或实时运行任务查看评定报告
    </div>
  </div>
</template>

<script setup lang="ts">
import { ref, reactive, computed, watch, onMounted, onUnmounted } from 'vue'
import { useTestPlatformStore } from '@/stores/testPlatform'
import { fetchRunDetail } from '@/services/centerApi'
import MultiNodeSwimlaneTimeline from '@/components/common/MultiNodeSwimlaneTimeline.vue'
import type {
  MetricSeriesMeta,
  MetricSamplePoint,
  TestRunSummary,
  TestRunDetailResponse,
  TestItemOutcomeRecord,
  StepLogRecord,
  AssertionResultRecord,
  ComputedMetricRecord
} from '@/types/platform'
import {
  resolveVerdictDisplay,
  resolveExecStatusDisplay,
  resolveTimingOutcomeDisplay,
  formatDispatchModeLabel,
  exportRunReportMarkdown,
  exportRunSamplesCsv,
  exportBatchComparisonMarkdown
} from '@/utils/reportExporter'
import {
  sanitizeDisplayText,
  formatConciseCaseTitle,
  shortMetricDisplayName,
  inferMetricUnit,
  isResourceOverheadMetric,
  isFaultActionText,
  isFaultClearOrRecoveryText,
  seriesKeyOf,
  buildSmartDefaultSeriesMap,
  formatHumanAssertionExpression,
  formatHumanAssertionDetail,
  extractParticipatingNodes,
  summarizePerturbations,
  buildThreeLayerVerdictSteps,
  matchMetricBenchmark,
  isFormalBusinessRun,
  DEFAULT_BENCHMARK_CONFIG,
  deriveProfileDefaultBenchmarkConfig,
  loadBenchmarkConfig,
  saveBenchmarkConfig,
  type BenchmarkThresholdConfig
} from '@/utils/displayFormatters'
import { pushToast } from '@/utils/uxFeedback'
import PaneSplitter from '@/components/common/PaneSplitter.vue'
import UiIcon from '@/components/common/UiIcon.vue'
import { clampSize, useElementSize, usePersistedPaneSize } from '@/utils/resizableLayout'
import { useDismissibleLayer } from '@/utils/useDismissibleLayer'

const PLOT_LEFT = 72
const PLOT_TOP = 42

const RES_SVG_H = 226
const RES_PLOT_TOP = 30
const RES_PLOT_BOTTOM = 194
const RES_PLOT_H = RES_PLOT_BOTTOM - RES_PLOT_TOP

type ScaleMode = 'raw' | 'normalized' | 'dual'
type BatchCategory = 'formal' | 'all'
type EvidenceTab = 'curve' | 'swimlane' | 'resource' | 'outcomes'

interface LoadedRunDetailBundle {
  run: TestRunSummary
  computedMetrics: ComputedMetricRecord[]
  stepLogs: StepLogRecord[]
  assertions: AssertionResultRecord[]
  metricSeries: MetricSeriesMeta[]
  sampleCount: number
}

const store = useTestPlatformStore()

// High-contrast light-theme line palette
const palette = [
  '#1D6FE2',
  '#16A34A',
  '#D97706',
  '#DC2626',
  '#7C3AED',
  '#0D9488',
  '#2563EB',
  '#EA580C'
]

const batchCategory = ref<BatchCategory>('formal')
const batchSearchQuery = ref('')
const verdictFilter = ref<'all' | 'pass' | 'abnormal'>('all')
const groupByCase = ref(false)
const caseGroupExpandedOverrides = ref<Record<string, boolean>>({})

const RUN_NOTES_STORAGE_KEY = 'thesis.runNotes'
const BATCH_NOTE_PRESETS = [
  '基线方案',
  '对比方案',
  '常态基线对照',
  '弱网延迟丢包',
  '断连替补恢复'
]

function loadRunNotesFromStorage(): Record<string, string> {
  try {
    if (typeof window === 'undefined' || !window.localStorage) return {}
    const raw = window.localStorage.getItem(RUN_NOTES_STORAGE_KEY)
    if (!raw) return {}
    const parsed = JSON.parse(raw)
    if (parsed && typeof parsed === 'object') {
      const clean: Record<string, string> = {}
      for (const [k, v] of Object.entries(parsed)) {
        if (typeof v === 'string' && v.trim()) clean[k] = v.trim()
      }
      return clean
    }
    return {}
  } catch {
    return {}
  }
}

const runNotes = ref<Record<string, string>>(loadRunNotesFromStorage())
const editingNoteRunId = ref('')
const editingNoteDraft = ref('')
const editingNoteContext = ref<'sidebar' | 'header'>('sidebar')

function persistRunNotes() {
  try {
    if (typeof window !== 'undefined' && window.localStorage) {
      window.localStorage.setItem(RUN_NOTES_STORAGE_KEY, JSON.stringify(runNotes.value))
    }
  } catch {
    // ignore storage errors
  }
}

function getRunNote(runId?: string): string {
  if (!runId) return ''
  return runNotes.value[runId] || ''
}

function startEditRunNote(runId: string, context: 'sidebar' | 'header') {
  editingNoteRunId.value = runId
  editingNoteDraft.value = getRunNote(runId)
  editingNoteContext.value = context
}

function cancelEditRunNote() {
  editingNoteRunId.value = ''
  editingNoteDraft.value = ''
}

function commitRunNote(runId: string) {
  const trimmed = editingNoteDraft.value.trim()
  const next = { ...runNotes.value }
  if (trimmed) {
    next[runId] = trimmed
    pushToast({
      title: '已保存批次备注标签',
      detail: `${runId} → ${trimmed}`,
      tone: 'success',
      durationMs: 2400
    })
  } else {
    delete next[runId]
  }
  runNotes.value = next
  persistRunNotes()
  cancelEditRunNote()
}

function clearRunNote(runId: string) {
  const next = { ...runNotes.value }
  delete next[runId]
  runNotes.value = next
  persistRunNotes()
  cancelEditRunNote()
}

const showBaselinePopover = ref(false)
useDismissibleLayer(showBaselinePopover, {
  onClose: () => {
    showBaselinePopover.value = false
  },
  restoreFocus: false
})
const currentProfileDefaultBenchmark = computed<BenchmarkThresholdConfig>(() =>
  deriveProfileDefaultBenchmarkConfig(
    Array.isArray(store.clusterConfig?.metric_rules) ? store.clusterConfig.metric_rules : undefined
  )
)

const benchmarkConfig = reactive<BenchmarkThresholdConfig>(
  loadBenchmarkConfig(
    store.activeProfileId,
    Array.isArray(store.clusterConfig?.metric_rules) ? store.clusterConfig.metric_rules : undefined
  )
)

const benchmarkSpatialUnit = computed(
  () => benchmarkConfig.spatialUnit || currentProfileDefaultBenchmark.value.spatialUnit || 'm'
)

watch(
  [() => store.activeProfileId, () => store.clusterConfig?.metric_rules],
  () => {
    Object.assign(
      benchmarkConfig,
      loadBenchmarkConfig(
        store.activeProfileId,
        Array.isArray(store.clusterConfig?.metric_rules)
          ? store.clusterConfig.metric_rules
          : undefined
      )
    )
  },
  { deep: true }
)

function sanitizePositiveCfgField(val: number, fallback: number): number {
  return Number.isFinite(val) && val > 0 ? Number(val) : fallback
}

function handleBenchmarkConfigChange() {
  const defs = currentProfileDefaultBenchmark.value
  benchmarkConfig.rmseMaxM = sanitizePositiveCfgField(
    benchmarkConfig.rmseMaxM,
    defs.rmseMaxM
  )
  benchmarkConfig.maeMaxM = sanitizePositiveCfgField(
    benchmarkConfig.maeMaxM,
    defs.maeMaxM
  )
  benchmarkConfig.peakErrorMaxM = sanitizePositiveCfgField(
    benchmarkConfig.peakErrorMaxM,
    defs.peakErrorMaxM
  )
  benchmarkConfig.detectMaxMs = sanitizePositiveCfgField(
    benchmarkConfig.detectMaxMs,
    defs.detectMaxMs
  )
  benchmarkConfig.recoveryMaxMs = sanitizePositiveCfgField(
    benchmarkConfig.recoveryMaxMs,
    defs.recoveryMaxMs
  )
  benchmarkConfig.spatialUnit = defs.spatialUnit || 'm'
  saveBenchmarkConfig(
    { ...benchmarkConfig },
    store.activeProfileId,
    Array.isArray(store.clusterConfig?.metric_rules) ? store.clusterConfig.metric_rules : undefined
  )
}

function resetBenchmarkToDefaults() {
  const defs = currentProfileDefaultBenchmark.value
  Object.assign(benchmarkConfig, defs)
  saveBenchmarkConfig(
    { ...benchmarkConfig },
    store.activeProfileId,
    Array.isArray(store.clusterConfig?.metric_rules) ? store.clusterConfig.metric_rules : undefined
  )
  const u = defs.spatialUnit || 'm'
  pushToast({
    title: '已恢复当前集群默认参考参考阈值',
    detail: `RMSE ≤ ${defs.rmseMaxM}${u} · MAE ≤ ${defs.maeMaxM}${u} · 峰值 ≤ ${defs.peakErrorMaxM}${u} · 检出 ≤ ${defs.detectMaxMs}ms · 恢复 ≤ ${defs.recoveryMaxMs}ms`,
    tone: 'info',
    durationMs: 2800
  })
}

const curveSvgRef = ref<SVGSVGElement | null>(null)
const zoomRangeMs = ref<{ startMs: number; endMs: number } | null>(null)
const hoverPlotX = ref<number | null>(null)
const dragZoom = reactive({
  active: false,
  startPlotX: 0,
  currentPlotX: 0
})

const showRunsSidebar = ref(true)
const reportsViewRef = ref<HTMLElement | null>(null)
const evidenceSectionRef = ref<HTMLElement | null>(null)

const { width: reportsViewWidth } = useElementSize(reportsViewRef, 1440, 860)
const { width: evidenceSectionWidth } = useElementSize(evidenceSectionRef, 940, 360)

const {
  size: runsSidebarWidth,
  setSize: setRunsSidebarWidth,
  resetSize: resetRunsSidebarWidth
} = usePersistedPaneSize('layout.step4.sidebarWidth', 268, 200, 560)

const effectiveRunsSidebarWidth = computed(() =>
  clampSize(
    runsSidebarWidth.value,
    200,
    Math.max(210, Math.min(560, Math.round(reportsViewWidth.value * 0.35)))
  )
)

const {
  size: curveChartHeight,
  setSize: setCurveChartHeight,
  resetSize: resetCurveChartHeight
} = usePersistedPaneSize('layout.step4.curveHeight', 264, 190, 620)

// True 1:1 responsive SVG pixel viewport so window/sidebar resizing never distorts typography or data points
const SVG_W = computed(() => Math.max(460, Math.round(evidenceSectionWidth.value - 22)))
const PLOT_RIGHT = computed(() => SVG_W.value - 74)
const PLOT_W = computed(() => Math.max(240, PLOT_RIGHT.value - PLOT_LEFT))

const SVG_H = computed(() => Math.round(curveChartHeight.value))
const PLOT_BOTTOM = computed(() => SVG_H.value - 36)
const PLOT_H = computed(() => Math.max(80, PLOT_BOTTOM.value - PLOT_TOP))

let sidebarSplitOrigin = 268
function onSidebarSplitStart() {
  sidebarSplitOrigin = effectiveRunsSidebarWidth.value
}
function onSidebarSplitMove(offsetPx: number) {
  const w = reportsViewRef.value?.clientWidth || reportsViewWidth.value || 1440
  setRunsSidebarWidth(sidebarSplitOrigin + offsetPx, Math.max(210, Math.round(w * 0.35)))
}

let curveHeightOrigin = 264
function onCurveHeightSplitStart() {
  curveHeightOrigin = curveChartHeight.value
}
function onCurveHeightSplitMove(offsetPx: number) {
  setCurveChartHeight(curveHeightOrigin + offsetPx)
}
const isCompareMode = ref(false)
const compareRunIdA = ref('')
const compareRunIdB = ref('')
const compareLoading = ref(false)
const compareDetailCache = reactive<Record<string, LoadedRunDetailBundle>>({})

const activeEvidenceTab = ref<EvidenceTab>('curve')
const showRawDebugDetails = ref(false)
const showEngineDetails = ref(false)
const showAllSeriesPills = ref(false)
const outcomesOnlyKeyItems = ref(false)
const stageExpandedOverrides = ref<Record<string, boolean>>({})

const scaleMode = ref<ScaleMode>('dual')
const showEventAnnotations = ref(true)
const liveWindowSec = ref<number>(30)
const enabledSeries = ref<Record<string, boolean>>({})
const userManuallyToggledSeries = ref(false)
const manualAxisOverrides = ref<Record<string, 'left' | 'right'>>({})
const enabledResourceSeries = ref<Record<string, boolean>>({})

const nowTickMs = ref(Date.now())
let liveClockTimer: ReturnType<typeof setInterval> | null = null

function isGuaranteedFormalRun(r: TestRunSummary): boolean {
  if (isFormalBusinessRun(r, store.testcaseList)) return true
  const name = (r.case_name || '').trim()
  const rid = (r.run_id || '').trim()
  const devPrefixes = [
    '阶段一',
    '阶段二',
    '阶段三',
    '阶段四',
    '阶段五',
    '单测_',
    'smoke_',
    'test_lock',
    '语法错误'
  ]
  if (devPrefixes.some((p) => name.includes(p) || rid.includes(p))) return false
  if (
    /^[a-zA-Z]{2,6}\d{1,3}(?:_|-|\s|:|$)/i.test(name) ||
    /^[a-zA-Z]{2,6}\d{1,3}(?:_|-|$)/i.test(rid)
  ) {
    return true
  }
  return false
}

const formalFilteredRuns = computed(() =>
  store.runHistory.filter(r => isGuaranteedFormalRun(r))
)

const formalRunsCountLabel = computed(() =>
  formalFilteredRuns.value.length > 0
    ? formalFilteredRuns.value.length
    : store.runHistory.length
)

const visibleRunList = computed<TestRunSummary[]>(() => {
  if (batchCategory.value === 'all') return store.runHistory
  // Automatic fallback to all runHistory if formal list is empty
  return formalFilteredRuns.value.length > 0 ? formalFilteredRuns.value : store.runHistory
})

function isRunPassVerdict(r: TestRunSummary): boolean {
  const v = (r.verdict || '').toUpperCase()
  const code = (r.verdict_code || '').toUpperCase()
  const cat = (r.verdict_category || '').toUpperCase()
  if (
    cat === 'TEST_SYSTEM_EXCEPTION' ||
    v === 'FAIL' ||
    v === 'INCONCLUSIVE' ||
    v === 'ENV_ERROR' ||
    v === 'CANCELLED'
  ) {
    return false
  }
  if (
    code === 'FAIL_TIMEOUT_LATE' ||
    code === 'TIMEOUT_LATE_RECOVERY' ||
    code === 'FAIL_FUNCTIONAL' ||
    code === 'INCONCLUSIVE_TIMING' ||
    code === 'STIMULUS_NOT_EFFECTIVE' ||
    code === 'INSUFFICIENT_OBSERVATION'
  ) {
    return false
  }
  return v === 'PASS' || code === 'PASS_ON_TIME'
}

const filteredRunList = computed<TestRunSummary[]>(() => {
  const kw = batchSearchQuery.value.trim().toLowerCase()
  const vf = verdictFilter.value
  return visibleRunList.value.filter((r) => {
    if (vf === 'pass' && !isRunPassVerdict(r)) return false
    if (vf === 'abnormal' && isRunPassVerdict(r)) return false
    if (!kw) return true
    const caseClean = sanitizeDisplayText(r.case_name || '').toLowerCase()
    const caseRaw = (r.case_name || '').toLowerCase()
    const runIdStr = (r.run_id || '').toLowerCase()
    const noteStr = getRunNote(r.run_id).toLowerCase()
    const verdictLbl = resolveVerdictDisplay(r).codeLabel.toLowerCase()
    return (
      caseClean.includes(kw) ||
      caseRaw.includes(kw) ||
      runIdStr.includes(kw) ||
      noteStr.includes(kw) ||
      verdictLbl.includes(kw)
    )
  })
})

interface RenderedRunSection {
  isGroup: boolean
  groupKey: string
  caseTitle: string
  passCount: number
  totalCount: number
  expanded: boolean
  runs: TestRunSummary[]
}

const renderedRunSections = computed<RenderedRunSection[]>(() => {
  const list = filteredRunList.value
  if (!groupByCase.value) {
    return [
      {
        isGroup: false,
        groupKey: '__flat__',
        caseTitle: '',
        passCount: 0,
        totalCount: list.length,
        expanded: true,
        runs: list
      }
    ]
  }

  const map = new Map<string, TestRunSummary[]>()
  for (const r of list) {
    const title = sanitizeDisplayText(r.case_name || '未命名测试用例')
    const arr = map.get(title)
    if (arr) arr.push(r)
    else map.set(title, [r])
  }

  const entries = Array.from(map.entries())
  return entries.map(([caseTitle, runs], idx) => {
    const passCount = runs.filter(r => isRunPassVerdict(r)).length
    const hasActiveRun = runs.some(
      r =>
        (!isCompareMode.value && !isLiveMode.value && store.selectedReportRunId === r.run_id) ||
        (isCompareMode.value && (compareRunIdA.value === r.run_id || compareRunIdB.value === r.run_id))
    )
    const manual = caseGroupExpandedOverrides.value[caseTitle]
    const expanded = manual !== undefined ? manual : hasActiveRun || idx === 0
    return {
      isGroup: true,
      groupKey: caseTitle,
      caseTitle,
      passCount,
      totalCount: runs.length,
      expanded,
      runs
    }
  })
})

function toggleCaseGroup(groupKey: string) {
  const sec = renderedRunSections.value.find(s => s.groupKey === groupKey)
  const cur = sec ? sec.expanded : true
  caseGroupExpandedOverrides.value = {
    ...caseGroupExpandedOverrides.value,
    [groupKey]: !cur
  }
}

watch(
  () => store.selectedReportRunId,
  (selId) => {
    if (!selId || !groupByCase.value) return
    const target = store.runHistory.find(r => r.run_id === selId)
    if (!target) return
    const key = sanitizeDisplayText(target.case_name || '未命名测试用例')
    if (caseGroupExpandedOverrides.value[key] === false) {
      caseGroupExpandedOverrides.value = {
        ...caseGroupExpandedOverrides.value,
        [key]: true
      }
    }
  }
)

function handleGlobalWindowClick() {
  if (showBaselinePopover.value) {
    showBaselinePopover.value = false
  }
}

function handleGlobalWindowMouseUp() {
  if (!dragZoom.active) return
  const x1 = Math.min(dragZoom.startPlotX, dragZoom.currentPlotX)
  const x2 = Math.max(dragZoom.startPlotX, dragZoom.currentPlotX)
  dragZoom.active = false
  if (x2 - x1 >= 10) {
    const t1 = Math.round(plotXToElapsedMs(x1))
    const t2 = Math.round(plotXToElapsedMs(x2))
    if (t2 - t1 >= 150) {
      zoomRangeMs.value = { startMs: t1, endMs: t2 }
    }
  }
}

onMounted(() => {
  if (store.activeRun.running) {
    store.switchToLiveMonitor()
  }
  window.addEventListener('click', handleGlobalWindowClick)
  window.addEventListener('mouseup', handleGlobalWindowMouseUp)
  liveClockTimer = setInterval(() => {
    if (store.activeRun.running) {
      nowTickMs.value = Date.now()
    }
  }, 300)
})

onUnmounted(() => {
  window.removeEventListener('click', handleGlobalWindowClick)
  window.removeEventListener('mouseup', handleGlobalWindowMouseUp)
  if (liveClockTimer) {
    clearInterval(liveClockTimer)
    liveClockTimer = null
  }
})

watch(
  () => store.activeRun.running,
  (running) => {
    if (running) {
      isCompareMode.value = false
      store.switchToLiveMonitor()
    }
  }
)

function handleSelectLiveCard() {
  isCompareMode.value = false
  store.switchToLiveMonitor()
}

function enterLiveMonitorConsole() {
  isCompareMode.value = false
  store.switchToLiveMonitor()
  store.activeTab = 'monitor'
}

function handleRunCardClick(runId: string) {
  if (isCompareMode.value) {
    toggleCompareCandidate(runId)
    return
  }
  store.selectReportRun(runId)
}

function initDefaultComparePair() {
  const list = visibleRunList.value
  if (list.length === 0) {
    compareRunIdA.value = ''
    compareRunIdB.value = ''
    return
  }
  if (list.length === 1) {
    compareRunIdA.value = list[0].run_id
    compareRunIdB.value = ''
    return
  }
  compareRunIdA.value = list[0].run_id
  compareRunIdB.value = list[1].run_id
}

function toggleCompareMode() {
  isCompareMode.value = !isCompareMode.value
  if (isCompareMode.value) {
    const validIds = new Set(visibleRunList.value.map(r => r.run_id))
    if (!validIds.has(compareRunIdA.value) || !validIds.has(compareRunIdB.value) || compareRunIdA.value === compareRunIdB.value) {
      initDefaultComparePair()
    }
  }
}

function toggleCompareCandidate(runId: string) {
  if (compareRunIdA.value === runId) {
    compareRunIdA.value = ''
    return
  }
  if (compareRunIdB.value === runId) {
    compareRunIdB.value = ''
    return
  }
  if (!compareRunIdA.value) {
    compareRunIdA.value = runId
  } else if (!compareRunIdB.value) {
    compareRunIdB.value = runId
  } else {
    compareRunIdB.value = runId
  }
}

function assignCompareSlot(slot: 'A' | 'B', runId: string) {
  if (slot === 'A') {
    if (compareRunIdB.value === runId) compareRunIdB.value = compareRunIdA.value
    compareRunIdA.value = runId
  } else {
    if (compareRunIdA.value === runId) compareRunIdA.value = compareRunIdB.value
    compareRunIdB.value = runId
  }
}

function swapCompareBatches() {
  const tmp = compareRunIdA.value
  compareRunIdA.value = compareRunIdB.value
  compareRunIdB.value = tmp
}

async function ensureCompareRunLoaded(runId: string) {
  if (!runId || compareDetailCache[runId]) return
  const detail = await fetchRunDetail(store.centerHost, runId)
  if (detail && detail.run) {
    const series: MetricSeriesMeta[] = Array.isArray(detail.metric_series) ? detail.metric_series : []
    const totalSamples = series.reduce((acc, s) => acc + (Number(s.sample_count) || 0), 0)
    compareDetailCache[runId] = {
      run: detail.run,
      computedMetrics: Array.isArray(detail.computed_metrics) ? detail.computed_metrics : [],
      stepLogs: Array.isArray(detail.step_logs) ? detail.step_logs : [],
      assertions: Array.isArray(detail.assertion_results) ? detail.assertion_results : [],
      metricSeries: series,
      sampleCount: totalSamples
    }
  }
}

watch(
  [isCompareMode, compareRunIdA, compareRunIdB],
  async ([cmpOn, idA, idB]) => {
    if (!cmpOn) return
    const tasks: Promise<void>[] = []
    if (idA && !compareDetailCache[idA]) tasks.push(ensureCompareRunLoaded(idA))
    if (idB && !compareDetailCache[idB]) tasks.push(ensureCompareRunLoaded(idB))
    if (tasks.length === 0) return
    compareLoading.value = true
    try {
      await Promise.all(tasks)
    } catch (err) {
      console.warn('Load comparison batch detail failed:', err)
    } finally {
      compareLoading.value = false
    }
  },
  { immediate: true }
)

const compareDetailA = computed<LoadedRunDetailBundle | null>(() =>
  compareRunIdA.value ? compareDetailCache[compareRunIdA.value] || null : null
)

const compareDetailB = computed<LoadedRunDetailBundle | null>(() =>
  compareRunIdB.value ? compareDetailCache[compareRunIdB.value] || null : null
)

const compareVerdictStepsA = computed(() =>
  compareDetailA.value
    ? buildThreeLayerVerdictSteps(compareDetailA.value.run, compareDetailA.value.sampleCount)
    : []
)

const compareVerdictStepsB = computed(() =>
  compareDetailB.value
    ? buildThreeLayerVerdictSteps(compareDetailB.value.run, compareDetailB.value.sampleCount)
    : []
)

const compareNodesTextA = computed(() => {
  if (!compareDetailA.value) return '-'
  const nodes = extractParticipatingNodes(compareDetailA.value.stepLogs, compareDetailA.value.metricSeries)
  return nodes.length > 0 ? `${nodes.length} 个（${nodes.map(n => sanitizeDisplayText(n)).join('、')}）` : '无记录'
})

const compareNodesTextB = computed(() => {
  if (!compareDetailB.value) return '-'
  const nodes = extractParticipatingNodes(compareDetailB.value.stepLogs, compareDetailB.value.metricSeries)
  return nodes.length > 0 ? `${nodes.length} 个（${nodes.map(n => sanitizeDisplayText(n)).join('、')}）` : '无记录'
})

const compareDurationDiffText = computed(() => {
  if (!compareDetailA.value || !compareDetailB.value) return '-'
  const aSec = (compareDetailA.value.run.duration_ms || 0) / 1000
  const bSec = (compareDetailB.value.run.duration_ms || 0) / 1000
  const diff = bSec - aSec
  const sign = diff > 0 ? '+' : ''
  const pct = aSec > 0 ? ` (${sign}${((diff / aSec) * 100).toFixed(1)}%)` : ''
  return `Δ = ${sign}${diff.toFixed(2)} s${pct}`
})

function formatPassRateCell(passed?: number, total?: number): string {
  if (passed === undefined || total === undefined) return '-'
  if (total <= 0) return `0/0 (100.0%)`
  return `${passed}/${total} (${((passed / total) * 100).toFixed(1)}%)`
}

function formatPassRateDiff(pA?: number, tA?: number, pB?: number, tB?: number): string {
  if (pA === undefined || tA === undefined || pB === undefined || tB === undefined) return '-'
  const rA = tA > 0 ? (pA / tA) * 100 : 100
  const rB = tB > 0 ? (pB / tB) * 100 : 100
  const diff = rB - rA
  if (Math.abs(diff) < 0.05) return '通过率持平 (0.0%)'
  const sign = diff > 0 ? '+' : ''
  return `Δ = ${sign}${diff.toFixed(1)} 个百分点`
}

const alignedCompareMetrics = computed(() => {
  const listA = compareDetailA.value?.computedMetrics || []
  const listB = compareDetailB.value?.computedMetrics || []
  const mapA = new Map<string, ComputedMetricRecord>()
  const mapB = new Map<string, ComputedMetricRecord>()
  const orderedNames: string[] = []

  for (const m of listA) {
    if (!mapA.has(m.metric_name)) {
      mapA.set(m.metric_name, m)
      orderedNames.push(m.metric_name)
    }
  }
  for (const m of listB) {
    if (!mapB.has(m.metric_name)) {
      mapB.set(m.metric_name, m)
      if (!mapA.has(m.metric_name)) orderedNames.push(m.metric_name)
    }
  }

  return orderedNames.map((name) => {
    const recA = mapA.get(name)
    const recB = mapB.get(name)
    const unit = recB?.unit || recA?.unit || ''
    const refVal = recB?.metric_value ?? recA?.metric_value ?? 0
    const bm = matchMetricBenchmark(name, refVal, unit, benchmarkConfig)

    const hasA = recA !== undefined && Number.isFinite(recA.metric_value)
    const hasB = recB !== undefined && Number.isFinite(recB.metric_value)

    let deltaText = '-'
    let pctText = '-'
    let deltaClass = 'delta-neutral'

    if (hasA && hasB) {
      const vA = recA!.metric_value
      const vB = recB!.metric_value
      const delta = vB - vA
      const sign = delta > 0 ? '+' : ''
      deltaText = `${sign}${formatMetricVal(delta)} ${unit}`.trim()

      if (Math.abs(vA) > 1e-9) {
        const pct = (delta / Math.abs(vA)) * 100
        pctText = `${pct > 0 ? '+' : ''}${pct.toFixed(1)}%`
      } else {
        pctText = Math.abs(delta) < 1e-9 ? '0.0%' : '—'
      }

      const lowerIsBetter =
        name.includes('RMSE') ||
        name.includes('MAE') ||
        name.includes('误差') ||
        name.includes('耗时')
      if (Math.abs(delta) >= 1e-6 && lowerIsBetter) {
        deltaClass = delta < 0 ? 'delta-better' : 'delta-worse'
      }
    }

    return {
      key: name,
      displayName: sanitizeDisplayText(name),
      unit,
      benchmarkLabel: bm.benchmarkLabel,
      valAText: hasA ? formatMetricVal(recA!.metric_value) : '未采集',
      valBText: hasB ? formatMetricVal(recB!.metric_value) : '未采集',
      deltaText,
      pctText,
      deltaClass
    }
  })
})

const hasLiveRunContext = computed(() =>
  Boolean(store.activeRun.run_id && (store.activeRun.running || store.liveSamples.length > 0))
)

const isLiveMode = computed(() =>
  store.reportDataSource === 'live' && hasLiveRunContext.value
)

const displayRunSummary = computed<TestRunSummary | null>(() => {
  if (isLiveMode.value && store.activeRun.run_id) {
    const ar = store.activeRun
    const startMs = ar.start_epoch_ms || nowTickMs.value
    const endMs = ar.end_epoch_ms || (ar.running ? nowTickMs.value : startMs)
    const dur = ar.duration_ms ?? Math.max(0, endMs - startMs)
    const statuses = Object.values(ar.step_statuses || {})
    const passedCnt = ar.passed_steps ?? statuses.filter(s => s.status === 'passed').length
    const totalCnt = ar.total_steps ?? Math.max(statuses.length, store.liveStepLogs.length)

    return {
      run_id: ar.run_id || 'live_run',
      case_name: ar.case_name || '实时运行任务',
      verdict: ar.running ? 'RUNNING' : (ar.verdict || 'PASS'),
      verdict_category: ar.verdict_category,
      verdict_code: ar.verdict_code,
      summary:
        ar.summary ||
        (ar.running
          ? `当前阶段: ${ar.current_stage || '执行中'}${ar.current_step_id ? ` · 正在执行步骤 ${ar.current_step_id}` : ''}`
          : ''),
      start_epoch_ms: startMs,
      end_epoch_ms: ar.running ? 0 : endMs,
      duration_ms: dur,
      total_steps: totalCnt,
      passed_steps: passedCnt,
      total_assertions: ar.total_assertions ?? store.liveAssertions.length,
      passed_assertions:
        ar.passed_assertions ?? store.liveAssertions.filter(a => a.passed).length,
      dispatch_mode: ar.dispatch_mode,
      max_clock_skew_ms: ar.max_clock_skew_ms,
      clock_drift_exceeded: ar.clock_drift_exceeded,
      sim_step_sync_ok: ar.sim_step_sync_ok,
      final_snapshot_seq: ar.snapshot_seq ?? ar.final_snapshot_seq,
      plan_revision: ar.plan_revision
    }
  }
  return store.reportRunSummary
})

const selectedRunDetail = computed<TestRunDetailResponse | null>(() => {
  if (isLiveMode.value) {
    if (
      !store.activeRun.running &&
      store.activeRun.run_id &&
      store.selectedRunDetail?.run?.run_id === store.activeRun.run_id
    ) {
      return store.selectedRunDetail
    }
    return null
  }
  return store.selectedRunDetail
})

const clusterHasSimNode = computed<boolean>(() => {
  const liveHasSim = store.nodes.some(
    (n) =>
      n.type === 'SIM' ||
      String(n.config?.plugin_so || '').includes('sim_replay')
  )
  if (liveHasSim) return true
  const cfgNodes = Array.isArray(store.clusterConfig?.nodes) ? store.clusterConfig.nodes : []
  return cfgNodes.some(
    (n: any) =>
      n?.type === 'SIM' ||
      String(n?.plugin_so || '').includes('sim_replay')
  )
})

const temporalBenchmarkBadges = computed(() => {
  const r = displayRunSummary.value
  if (!r) return []
  const badges: Array<{
    key: string
    label: string
    value: string
    tone: 'info' | 'pass' | 'warn' | 'adjust' | 'neutral'
    tooltip: string
  }> = []

  if (r.dispatch_mode) {
    const isRpc = r.dispatch_mode.trim().toLowerCase() === 'central_rpc'
    badges.push({
      key: 'dispatch_mode',
      label: '分发模式',
      value: formatDispatchModeLabel(r.dispatch_mode),
      tone: isRpc ? 'adjust' : 'info',
      tooltip: isRpc
        ? '中心控制节点在线逐步直发 RPC 调度模式'
        : '执行前向各受控节点预分发时间分片并在本地单调时钟驱动执行'
    })
  }

  if (
    r.max_clock_skew_ms !== undefined &&
    r.max_clock_skew_ms !== null &&
    Number.isFinite(Number(r.max_clock_skew_ms))
  ) {
    const skew = Math.abs(Number(r.max_clock_skew_ms))
    const driftBad = Boolean(r.clock_drift_exceeded)
    badges.push({
      key: 'max_clock_skew_ms',
      label: '最大时钟残差',
      value: `±${skew.toFixed(2)} ms${driftBad ? ' (超界)' : ''}`,
      tone: driftBad ? 'warn' : 'pass',
      tooltip: driftBad
        ? '跨节点时钟残差超出安全阈值，跨边界时效判定降级为证据不足'
        : '跨节点单调时钟偏移残差处于受控误差带范围内'
    })
  }

  if (
    r.final_snapshot_seq !== undefined &&
    r.final_snapshot_seq !== null &&
    Number(r.final_snapshot_seq) >= 1
  ) {
    const seq = Number(r.final_snapshot_seq)
    badges.push({
      key: 'final_snapshot_seq',
      label: '映射快照序号',
      value: `Snapshot #${seq}${seq > 1 ? ' (动态重绑定)' : ''}`,
      tone: seq > 1 ? 'adjust' : 'neutral',
      tooltip:
        seq > 1
          ? `运行期发生在线角色重绑定与表时间窗口重挂，共产生 ${seq} 段映射快照`
          : '全程保持初始静态角色与资源映射快照 (Snapshot #1)'
    })
  }

  if (
    r.sim_step_sync_ok !== undefined &&
    r.sim_step_sync_ok !== null &&
    (clusterHasSimNode.value || r.sim_step_sync_ok === false)
  ) {
    const ok = Boolean(r.sim_step_sync_ok)
    badges.push({
      key: 'sim_step_sync_ok',
      label: '等速步进同步',
      value: ok ? '同步正常' : '步进失步',
      tone: ok ? 'pass' : 'warn',
      tooltip: ok
        ? '外部仿真推进速率与测试调度时间轴保持等速同步'
        : '检测到外部仿真步进同步异常，影响时效观测有效性'
    })
  }

  return badges
})

const hasAbnormalTemporalBadge = computed(() =>
  temporalBenchmarkBadges.value.some((b) => b.tone === 'warn')
)

function fmtIntervalMs(val?: number): string {
  if (val === undefined || val === null || !Number.isFinite(Number(val))) return '0.0'
  const num = Number(val)
  return Number.isInteger(num) ? `${num}.0` : num.toFixed(1)
}

function formatHumanOutcomeTitle(rawName: string | undefined, fallbackId: string): string {
  const raw = (rawName || '').trim()
  if (!raw) return sanitizeDisplayText(fallbackId)
  const stripped = raw.replace(/^断言\s+/, '').trim()
  if (stripped.includes('/root/')) {
    return formatHumanAssertionExpression(stripped)
  }
  return cleanUiText(stripped)
}

function formatHumanOutcomeDetail(rawDetail: string | undefined, fallbackLabel: string): string {
  if (!rawDetail) return fallbackLabel
  let txt = rawDetail.trim()
  // Extract measured right/left values from "... [PASS_ON_TIME] | 1 == 1; 在线已连接 == 在线已连接"
  const pipeIdx = txt.indexOf('|')
  let measuredHint = ''
  if (pipeIdx !== -1) {
    const rhs = txt.slice(pipeIdx + 1).trim()
    txt = txt.slice(0, pipeIdx).trim()
    const pairs = rhs
      .split(/[;；]/)
      .map((seg) => seg.trim())
      .filter(Boolean)
    const vals: string[] = []
    for (const p of pairs) {
      const m = p.match(/^(.+?)\s*(?:==|!=|>=|<=|>|<)\s*(.+)$/)
      if (m) {
        const v = sanitizeDisplayText(m[1].trim().replace(/^"|"$/g, ''))
        if (v && !vals.includes(v)) vals.push(v)
      }
    }
    if (vals.length > 0) {
      measuredHint = `（实测：${vals.join('，')}）`
    }
  }
  txt = txt
    .replace(/\[[A-Z0-9_]+\]/g, '')
    .replace(/\(无时限约束子项\)/g, '')
    .replace(/\s+/g, ' ')
    .trim()
  const base = cleanUiText(txt) || fallbackLabel
  return measuredHint && !base.includes('实测') ? `${base}${measuredHint}` : base
}

const enrichedItemOutcomes = computed(() => {
  const list: TestItemOutcomeRecord[] = selectedRunDetail.value?.test_item_outcomes || []
  const sorted = [...list].sort((a, b) =>
    String(a.item_id || '').localeCompare(String(b.item_id || ''), 'zh-CN', { numeric: true })
  )
  return sorted.map((item) => {
    const execInfo = resolveExecStatusDisplay(item.exec_status)
    const timingInfo = resolveTimingOutcomeDisplay(item.timing_outcome)
    const dtMin = Math.max(0, Number(item.dt_min_ms || 0))
    const dtMax = Math.max(dtMin, Number(item.dt_max_ms || 0))
    const dtObs = Math.max(0, Number(item.dt_observed_ms || 0))
    const deadline = Math.max(0, Number(item.biz_deadline_ms || 0))
    const hasDeadline = deadline > 0
    const hasTimingInterval =
      execInfo.isExecuted && (dtMax > 0 || dtObs > 0 || hasDeadline)

    const scaleMax = Math.max(deadline * 1.25, dtMax * 1.08, dtObs * 1.08, 1)
    const barLeftPct = Number(Math.min(96, Math.max(0, (dtMin / scaleMax) * 100)).toFixed(2))
    const rawRightPct = Math.min(100, Math.max(barLeftPct + 2.5, (dtMax / scaleMax) * 100))
    const barWidthPct = Number(Math.max(2.5, rawRightPct - barLeftPct).toFixed(2))
    const obsPct = Number(Math.min(99.5, Math.max(0.5, (dtObs / scaleMax) * 100)).toFixed(2))
    const deadlinePct = Number(Math.min(98.5, Math.max(1.5, (deadline / scaleMax) * 100)).toFixed(2))

    let barTone: 'pass' | 'fail' | 'straddle' = 'pass'
    if (hasDeadline) {
      if (dtMax <= deadline) {
        barTone = 'pass'
      } else if (dtMin > deadline) {
        barTone = 'fail'
      } else {
        barTone = 'straddle'
      }
    }

    const dtMinText = fmtIntervalMs(dtMin)
    const dtMaxText = fmtIntervalMs(dtMax)
    const dtObsText = fmtIntervalMs(dtObs)
    const deadlineText = fmtIntervalMs(deadline)
    const intervalWidthText = fmtIntervalMs(Math.max(0, dtMax - dtMin))

    const barTooltip = hasDeadline
      ? `真实响应区间 [${dtMinText}, ${dtMaxText}] ms（观测 s = ${dtObsText} ms） vs 业务时限 δ_biz = ${deadlineText} ms`
      : `真实响应区间 [${dtMinText}, ${dtMaxText}] ms（观测 s = ${dtObsText} ms）`

    const isAbnormal =
      !item.stimulus_valid ||
      !item.functional_pass ||
      timingInfo.tone !== 'pass' ||
      execInfo.code !== 'EXECUTED_AS_PLANNED'

    return {
      raw: item,
      rawTitle: sanitizeDisplayText(item.item_name || item.item_id),
      displayName: formatHumanOutcomeTitle(item.item_name, item.item_id),
      execInfo,
      timingInfo,
      isAbnormal,
      hasDeadline,
      hasTimingInterval,
      dtMinText,
      dtMaxText,
      dtObsText,
      deadlineText,
      intervalWidthText,
      barLeftPct,
      barWidthPct,
      obsPct,
      deadlinePct,
      barTone,
      barTooltip,
      cleanDetail: formatHumanOutcomeDetail(item.detail, timingInfo.label)
    }
  })
})

const itemOutcomeAbnormalCount = computed(() =>
  enrichedItemOutcomes.value.filter((r) => r.isAbnormal).length
)

const displayedItemOutcomes = computed(() => {
  if (!outcomesOnlyKeyItems.value) return enrichedItemOutcomes.value
  return enrichedItemOutcomes.value.filter((r) => r.hasDeadline || r.isAbnormal)
})

const itemOutcomeStats = computed(() => {
  const rows = enrichedItemOutcomes.value
  let executedCount = 0
  let adjustedCount = 0
  let cancelledCount = 0
  let onTimeCount = 0
  let inconclusiveCount = 0

  for (const r of rows) {
    if (r.execInfo.isExecuted) executedCount++
    if (r.execInfo.code === 'EXECUTED_AFTER_ADJUST') adjustedCount++
    if (
      r.execInfo.code === 'CANCELLED_WINDOW_INSUFFICIENT' ||
      r.execInfo.code === 'CANCELLED_PRECOND_UNMET'
    ) {
      cancelledCount++
    }
    if (r.timingInfo.code === 'PASS_ON_TIME') onTimeCount++
    if (
      r.timingInfo.code === 'INCONCLUSIVE_TIMING' ||
      r.timingInfo.code === 'STIMULUS_NOT_EFFECTIVE' ||
      r.timingInfo.code === 'INSUFFICIENT_OBSERVATION'
    ) {
      inconclusiveCount++
    }
  }

  return {
    executedCount,
    adjustedCount,
    cancelledCount,
    onTimeCount,
    inconclusiveCount
  }
})

const tableWindowSnapshotStat = computed(() => {
  const list = selectedRunDetail.value?.table_window_summary
  if (!Array.isArray(list) || list.length === 0) return null
  const snapSet = new Set<number>()
  let totalRows = 0
  for (const row of list) {
    if (row?.snapshot_seq !== undefined) snapSet.add(Number(row.snapshot_seq))
    totalRows += Number(row?.row_count || 0)
  }
  return {
    label: `表时间窗口 ${snapSet.size} 段快照 · ${totalRows} 行`,
    tooltip: `运行期采集的表增量窗口共覆盖 ${snapSet.size} 个映射快照序号（Snapshot ${Array.from(snapSet).sort((a, b) => a - b).map(s => '#' + s).join(', ')}），累计入库 ${totalRows} 行`
  }
})

const displayDurationMs = computed(() => {
  const r = displayRunSummary.value
  if (!r) return 0
  if (isLiveMode.value && store.activeRun.running && r.start_epoch_ms > 0) {
    return Math.max(0, nowTickMs.value - r.start_epoch_ms)
  }
  return r.duration_ms || 0
})

const displayMetricSeries = computed<MetricSeriesMeta[]>(() =>
  isLiveMode.value ? store.liveMetricSeries : store.reportMetricSeries
)

const displaySamples = computed<MetricSamplePoint[]>(() =>
  isLiveMode.value ? store.liveSamples : store.reportSamples
)

const displayStepLogs = computed<StepLogRecord[]>(() =>
  isLiveMode.value ? store.liveStepLogs : store.reportStepLogs
)

const displayAssertions = computed<AssertionResultRecord[]>(() =>
  isLiveMode.value ? store.liveAssertions : store.reportAssertions
)

const displayComputedMetrics = computed<ComputedMetricRecord[]>(() =>
  isLiveMode.value ? [] : store.reportComputedMetrics
)

const participatingNodes = computed(() =>
  extractParticipatingNodes(displayStepLogs.value, displayMetricSeries.value).map(n =>
    sanitizeDisplayText(n)
  )
)

const participatingNodesSummary = computed(() => {
  const list = participatingNodes.value
  if (list.length === 0) return '参测节点统计待上报'
  return `参测节点 ${list.length} 个（${list.join('、')}）`
})

const perturbationSummary = computed(() =>
  summarizePerturbations(displayStepLogs.value)
)

const threeLayerVerdictSteps = computed(() => {
  if (!displayRunSummary.value) return []
  return buildThreeLayerVerdictSteps(
    {
      ...displayRunSummary.value,
      running: isLiveMode.value && Boolean(store.activeRun.running)
    },
    displaySamples.value.length
  )
})

const enrichedComputedMetrics = computed(() =>
  displayComputedMetrics.value.map((m) => ({
    raw: m,
    benchmark: matchMetricBenchmark(m.metric_name, m.metric_value, m.unit, benchmarkConfig)
  }))
)

const currentVerdictInfo = computed(() =>
  resolveVerdictDisplay(displayRunSummary.value || { verdict: 'UNKNOWN' })
)

const verdictTooltipText = computed(() => {
  const r = displayRunSummary.value
  if (!r) return ''
  const parts = [`结论: ${r.verdict}`]
  if (r.verdict_category) parts.push(`类别: ${r.verdict_category}`)
  if (r.verdict_code) parts.push(`判定码: ${r.verdict_code}`)
  return parts.join(' | ')
})

function cleanUiText(raw: string | null | undefined): string {
  if (!raw) return ''
  let txt = sanitizeDisplayText(raw)
    .replace(/^[✓✗×]\s*/, '')
    .replace(/复合条件(?:满足|不满足)\s*[:：]\s*/g, '')
    .replace(/\(+\s*条件满足\s*\(([^()]+)\)\s*\)+/g, '$1')
    .replace(/条件满足\s*\(([^()]+)\)/g, '$1')
    .replace(/\(+\s*条件(?:不满足|未满足)\s*\(([^()]+)\)\s*\)+/g, '未满足: $1')
    .replace(/条件(?:不满足|未满足)\s*\(([^()]+)\)/g, '未满足: $1')

  txt = txt.replace(/\/root\/([^/\s]+)\/([^\s,;)]+)/g, (_m, node, rest) => {
    const segs = String(rest).split('/').filter(Boolean)
    const leaf = (segs[segs.length - 1] || rest).replace('.#rowCount', ' 行数')
    return `${sanitizeDisplayText(node)}·${sanitizeDisplayText(leaf)}`
  })
  return txt.replace(/\s*&&\s*/g, '；').trim()
}

// Root Cause Top Callout (only rendered when verdict is not PASS_ON_TIME / PASS and not currently RUNNING)
const failureRootCause = computed(() => {
  const r = displayRunSummary.value
  if (!r) return null
  const v = (r.verdict || '').toUpperCase()
  const code = (r.verdict_code || '').toUpperCase()
  const cat = (r.verdict_category || '').toUpperCase()
  const isRunning = (isLiveMode.value && Boolean(store.activeRun.running)) || v === 'RUNNING'
  if (isRunning) return null

  const isCleanPass =
    (v === 'PASS' || code === 'PASS_ON_TIME') &&
    v !== 'FAIL' &&
    v !== 'INCONCLUSIVE' &&
    v !== 'ENV_ERROR' &&
    v !== 'CANCELLED' &&
    code !== 'FAIL_TIMEOUT_LATE' &&
    code !== 'TIMEOUT_LATE_RECOVERY' &&
    code !== 'FAIL_FUNCTIONAL' &&
    code !== 'INCONCLUSIVE_TIMING' &&
    code !== 'STIMULUS_NOT_EFFECTIVE' &&
    code !== 'INSUFFICIENT_OBSERVATION'
  if (isCleanPass) return null

  const isAmberWarn =
    code === 'FAIL_TIMEOUT_LATE' ||
    code === 'TIMEOUT_LATE_RECOVERY' ||
    code === 'INCONCLUSIVE_TIMING' ||
    code === 'STIMULUS_NOT_EFFECTIVE' ||
    code === 'INSUFFICIENT_OBSERVATION' ||
    cat === 'TEST_SYSTEM_EXCEPTION' ||
    v === 'INCONCLUSIVE' ||
    v === 'ENV_ERROR' ||
    v === 'CANCELLED'

  const firstFailedStep = displayStepLogs.value.find(s => !s.ok)
  const firstFailedAssertion = displayAssertions.value.find(a => !a.passed)

  if (firstFailedStep && (!firstFailedAssertion || firstFailedStep.stage === '环境准备')) {
    return {
      tone: isAmberWarn ? 'amber' : 'red',
      badge: cat === 'TEST_SYSTEM_EXCEPTION' || v === 'ENV_ERROR' ? '环境异常原因' : '步骤执行失败根因',
      headline: `${firstFailedStep.stage || '测试执行'}阶段节点操作未成功完成`,
      stage: firstFailedStep.stage || '测试执行',
      node: sanitizeDisplayText(firstFailedStep.node_name || '中心控制端'),
      checkItem: formatHumanStepTitle(firstFailedStep),
      detail: formatHumanStepMessage(firstFailedStep)
    }
  }

  if (firstFailedAssertion) {
    const exprHuman = formatHumanAssertionExpression(firstFailedAssertion.expression)
    const nodeGuess = exprHuman.includes('：')
      ? exprHuman.split('：')[0]
      : exprHuman.includes(' · ')
        ? exprHuman.split(' · ')[0]
        : '跨节点业务核查'
    return {
      tone: isAmberWarn ? 'amber' : 'red',
      badge: code === 'FAIL_TIMEOUT_LATE' ? '响应时效违约根因' : '业务核查未达标根因',
      headline:
        code === 'FAIL_TIMEOUT_LATE'
          ? '被测业务在扩展观察期内恢复，但超出规定考核响应时限'
          : '被测业务功能或状态断言未满足考核指标要求',
      stage: firstFailedAssertion.stage || '测试执行',
      node: nodeGuess,
      checkItem: exprHuman,
      detail: cleanUiText(formatHumanAssertionDetail(firstFailedAssertion))
    }
  }

  if (firstFailedStep) {
    return {
      tone: isAmberWarn ? 'amber' : 'red',
      badge: '步骤异常根因',
      headline: `${firstFailedStep.stage || '测试执行'}阶段步骤执行异常`,
      stage: firstFailedStep.stage || '测试执行',
      node: sanitizeDisplayText(firstFailedStep.node_name || '中心控制端'),
      checkItem: formatHumanStepTitle(firstFailedStep),
      detail: formatHumanStepMessage(firstFailedStep)
    }
  }

  return {
    tone: isAmberWarn ? 'amber' : 'red',
    badge: isAmberWarn ? '运行异常或违约提示' : '评定未通过根因',
    headline: currentVerdictInfo.value.codeLabel,
    stage: isLiveMode.value ? (store.activeRun.current_stage || '测试执行') : '全流程综合评定',
    node: participatingNodes.value[0] || '中心编排控制端',
    checkItem: currentVerdictInfo.value.categoryLabel,
    detail: cleanUiText(r.summary || '本次运行未能按考核要求完成全部判定项，请核查分阶段清单。')
  }
})

function seriesKey(s: { node_name: string; metric_path: string }): string {
  return seriesKeyOf(s)
}

function seriesColor(idx: number): string {
  return palette[idx % palette.length]
}

// CRITICAL Smart Default Checkbox Strategy (At most 2~3 core series; NEVER set all to true; NEVER mix MB & CPU %)
const activeDisplayRunId = computed(() => displayRunSummary.value?.run_id || '')

function buildReportDefaultSeries(list: MetricSeriesMeta[]) {
  return buildSmartDefaultSeriesMap(list, {
    metricRules: Array.isArray(store.clusterConfig?.metric_rules) ? store.clusterConfig.metric_rules : [],
    assertions: displayAssertions.value
  })
}

watch(activeDisplayRunId, () => {
  userManuallyToggledSeries.value = false
  manualAxisOverrides.value = {}
  stageExpandedOverrides.value = {}
  showEngineDetails.value = false
  if (activeEvidenceTab.value === 'outcomes' && enrichedItemOutcomes.value.length === 0) {
    activeEvidenceTab.value = 'curve'
  }
  zoomRangeMs.value = null
  hoverPlotX.value = null
  dragZoom.active = false
  enabledSeries.value = buildReportDefaultSeries(displayMetricSeries.value)
})

watch(liveWindowSec, () => {
  zoomRangeMs.value = null
})

watch(
  displayMetricSeries,
  (list) => {
    if (!userManuallyToggledSeries.value) {
      enabledSeries.value = buildReportDefaultSeries(list)
      return
    }
    const next: Record<string, boolean> = {}
    let anyChecked = false
    for (const s of list) {
      const k = seriesKey(s)
      const val = Boolean(enabledSeries.value[k])
      next[k] = val
      if (val) anyChecked = true
    }
    enabledSeries.value = anyChecked ? next : buildReportDefaultSeries(list)
  },
  { immediate: true, deep: true }
)

function onManualSeriesToggle() {
  userManuallyToggledSeries.value = true
}

function applyCoreSeriesPreset() {
  userManuallyToggledSeries.value = false
  manualAxisOverrides.value = {}
  enabledSeries.value = buildReportDefaultSeries(displayMetricSeries.value)
}

function applyAllBusinessSeriesPreset() {
  userManuallyToggledSeries.value = true
  const next: Record<string, boolean> = {}
  let count = 0
  for (const s of displayMetricSeries.value) {
    const isBiz = !isResourceOverheadMetric(s.metric_path)
    next[seriesKey(s)] = isBiz
    if (isBiz) count++
  }
  // Fallback if a run only sampled host/instance metrics
  if (count === 0) {
    enabledSeries.value = buildReportDefaultSeries(displayMetricSeries.value)
    return
  }
  enabledSeries.value = next
}

const activeCheckedSeriesCount = computed(() =>
  displayMetricSeries.value.filter(s => Boolean(enabledSeries.value[seriesKey(s)])).length
)

const uncheckedSeriesCount = computed(() =>
  Math.max(0, displayMetricSeries.value.length - activeCheckedSeriesCount.value)
)

function flipSeriesAxis(key: string) {
  const cur = resolvedSeriesAxisMap.value[key] || 'left'
  manualAxisOverrides.value = {
    ...manualAxisOverrides.value,
    [key]: cur === 'left' ? 'right' : 'left'
  }
}

const numericSamples = computed(() =>
  displaySamples.value.filter(
    s => s.numeric_value !== null && s.numeric_value !== undefined && Number.isFinite(Number(s.numeric_value))
  )
)

const baseRunStartMs = computed(() => {
  if (displayRunSummary.value?.start_epoch_ms && displayRunSummary.value.start_epoch_ms > 0) {
    return displayRunSummary.value.start_epoch_ms
  }
  let earliest = Infinity
  for (const s of displaySamples.value) {
    if (s.timestamp_ms > 0 && s.timestamp_ms < earliest) earliest = s.timestamp_ms
  }
  for (const l of displayStepLogs.value) {
    if (l.start_epoch_ms > 0 && l.start_epoch_ms < earliest) earliest = l.start_epoch_ms
  }
  return Number.isFinite(earliest) ? earliest : 0
})

const fullXWindow = computed(() => {
  let maxSampleMs = 1000
  for (const s of numericSamples.value) {
    if (s.elapsed_run_ms > maxSampleMs) maxSampleMs = s.elapsed_run_ms
  }
  const baseStart = baseRunStartMs.value
  if (baseStart > 0) {
    for (const st of displayStepLogs.value) {
      const relEnd = (st.end_epoch_ms || st.start_epoch_ms) - baseStart
      if (relEnd > maxSampleMs) maxSampleMs = relEnd
    }
  }
  if (isLiveMode.value && store.activeRun.running && displayDurationMs.value > maxSampleMs) {
    maxSampleMs = displayDurationMs.value
  }

  if (isLiveMode.value && liveWindowSec.value > 0) {
    const winMs = liveWindowSec.value * 1000
    if (maxSampleMs > winMs) {
      return { minMs: maxSampleMs - winMs, maxMs: maxSampleMs }
    }
    return { minMs: 0, maxMs: Math.max(maxSampleMs, 5000) }
  }

  return { minMs: 0, maxMs: Math.max(1000, maxSampleMs) }
})

const xWindow = computed(() => {
  if (zoomRangeMs.value) {
    return {
      minMs: zoomRangeMs.value.startMs,
      maxMs: Math.max(zoomRangeMs.value.startMs + 150, zoomRangeMs.value.endMs)
    }
  }
  return fullXWindow.value
})

const allNumericPointsBySeries = computed(() => {
  const map = new Map<string, MetricSamplePoint[]>()
  for (const s of numericSamples.value) {
    const k = seriesKey(s)
    if (!enabledSeries.value[k]) continue
    const arr = map.get(k)
    if (arr) arr.push(s)
    else map.set(k, [s])
  }
  return map
})

const visiblePointsBySeries = computed(() => {
  const { minMs, maxMs } = xWindow.value
  const map = new Map<string, MetricSamplePoint[]>()
  for (const [k, allPts] of allNumericPointsBySeries.value.entries()) {
    const inWin = allPts.filter(p => p.elapsed_run_ms >= minMs && p.elapsed_run_ms <= maxMs)
    if (inWin.length > 0) {
      map.set(k, inWin)
    } else if (zoomRangeMs.value && allPts.length > 0) {
      // Include flanking boundary samples when zoomed between two timestamps so continuous polylines remain visible
      let prevPt: MetricSamplePoint | null = null
      let nextPt: MetricSamplePoint | null = null
      for (const p of allPts) {
        if (p.elapsed_run_ms < minMs) prevPt = p
        else if (p.elapsed_run_ms > maxMs && !nextPt) nextPt = p
      }
      const fallback: MetricSamplePoint[] = []
      if (prevPt) fallback.push(prevPt)
      if (nextPt) fallback.push(nextPt)
      if (fallback.length > 0) map.set(k, fallback)
    }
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

// Unit-aware & scale-aware Automatic Dual-Axis Assignment
const resolvedSeriesAxisMap = computed<Record<string, 'left' | 'right'>>(() => {
  const out: Record<string, 'left' | 'right'> = {}
  const enabledMeta = displayMetricSeries.value.filter(s => Boolean(enabledSeries.value[seriesKey(s)]))
  const distinctUnits: string[] = []
  for (const s of enabledMeta) {
    const u = inferMetricUnit(s.metric_path)
    if (!distinctUnits.includes(u)) distinctUnits.push(u)
  }

  const entries = Array.from(seriesStatsMap.value.entries())
  const hasLarge = entries.some(([, st]) => st.absMax > 100)
  const hasSmall = entries.some(([, st]) => st.absMax <= 100)
  const hasMid = entries.some(([, st]) => st.absMax > 1.5 && st.absMax <= 100)
  const hasBool = entries.some(([, st]) => st.absMax <= 1.5)

  const primaryUnit = distinctUnits[0] ?? ''

  for (const s of displayMetricSeries.value) {
    const k = seriesKey(s)
    if (manualAxisOverrides.value[k]) {
      out[k] = manualAxisOverrides.value[k]
      continue
    }
    if (distinctUnits.length >= 2) {
      const u = inferMetricUnit(s.metric_path)
      out[k] = u === primaryUnit ? 'left' : 'right'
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

function padBounds(minV: number, maxV: number, fallbackMax = 100): { min: number; max: number } {
  if (!Number.isFinite(minV) || !Number.isFinite(maxV)) return { min: 0, max: fallbackMax }
  if (Math.abs(maxV - minV) < 1e-6) {
    if (minV === 0) return { min: -0.1, max: 1.1 }
    if (minV === 1) return { min: -0.05, max: 1.15 }
    const delta = Math.max(1, Math.abs(minV) * 0.1)
    return { min: minV - delta, max: maxV + delta }
  }
  const pad = (maxV - minV) * 0.06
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

const activeAxisUnits = computed(() => {
  const leftUnits: string[] = []
  const rightUnits: string[] = []
  const allUnits: string[] = []

  for (const s of displayMetricSeries.value) {
    const k = seriesKey(s)
    if (!enabledSeries.value[k]) continue
    const u = inferMetricUnit(s.metric_path)
    if (u && !allUnits.includes(u)) allUnits.push(u)
    const side = resolvedSeriesAxisMap.value[k] || 'left'
    if (side === 'right') {
      if (u && !rightUnits.includes(u)) rightUnits.push(u)
    } else {
      if (u && !leftUnits.includes(u)) leftUnits.push(u)
    }
  }
  return { leftUnits, rightUnits, allUnits }
})

const leftAxisHeader = computed(() => {
  if (scaleMode.value === 'normalized') return '归一化 [0~1]'
  if (scaleMode.value === 'dual') {
    const u = activeAxisUnits.value.leftUnits.join(' / ')
    return u ? `左轴 (${u})` : '左轴'
  }
  const u = activeAxisUnits.value.allUnits.join(' / ')
  return u ? `数值 (${u})` : '数值'
})

const rightAxisHeader = computed(() => {
  const u = activeAxisUnits.value.rightUnits.join(' / ')
  return u ? `右轴 (${u})` : '右轴'
})

const yGridTicks = computed(() => {
  const ratios = [1, 0.75, 0.5, 0.25, 0]
  return ratios.map((r) => {
    const y = Math.round((PLOT_BOTTOM.value - r * PLOT_H.value) * 10) / 10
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

function elapsedToXUnclamped(ms: number): number {
  const { minMs, maxMs } = xWindow.value
  const span = Math.max(1, maxMs - minMs)
  const ratio = (ms - minMs) / span
  return PLOT_LEFT + ratio * PLOT_W.value
}

function plotXToElapsedMs(plotX: number): number {
  const { minMs, maxMs } = xWindow.value
  const ratio = Math.max(0, Math.min(1, (plotX - PLOT_LEFT) / PLOT_W.value))
  return minMs + ratio * Math.max(1, maxMs - minMs)
}

function valueToPlotY(
  v: number,
  seriesK: string,
  mode: ScaleMode,
  rawB: { min: number; max: number },
  dualB: { left: { min: number; max: number }; right: { min: number; max: number } }
): number {
  const st = seriesStatsMap.value.get(seriesK) || { min: 0, max: 1, absMax: 1 }
  const axisSide = resolvedSeriesAxisMap.value[seriesK] || 'left'
  let normRatio = 0.5
  if (mode === 'normalized') {
    const span = st.max - st.min
    if (Math.abs(span) < 1e-6) {
      normRatio = v === 0 ? 0.08 : v === 1 ? 0.92 : 0.5
    } else {
      normRatio = 0.05 + ((v - st.min) / span) * 0.9
    }
  } else if (mode === 'raw') {
    const span = rawB.max - rawB.min || 1
    normRatio = (v - rawB.min) / span
  } else {
    const b = axisSide === 'right' ? dualB.right : dualB.left
    const span = b.max - b.min || 1
    normRatio = (v - b.min) / span
  }
  const clamped = Math.max(0, Math.min(1, normRatio))
  return Math.round((PLOT_BOTTOM.value - clamped * PLOT_H.value) * 10) / 10
}

function clientEventToSvgX(ev: MouseEvent): number | null {
  const svg = curveSvgRef.value
  if (!svg) return null
  const rect = svg.getBoundingClientRect()
  if (rect.width <= 0) return null
  return ((ev.clientX - rect.left) / rect.width) * SVG_W.value
}

function onCurveSvgMouseMove(ev: MouseEvent) {
  const svgX = clientEventToSvgX(ev)
  if (svgX === null) return
  const pr = PLOT_RIGHT.value
  const clampedPlotX = Math.max(PLOT_LEFT, Math.min(pr, svgX))
  if (dragZoom.active) {
    dragZoom.currentPlotX = clampedPlotX
    hoverPlotX.value = clampedPlotX
    return
  }
  if (svgX < PLOT_LEFT - 4 || svgX > pr + 4) {
    hoverPlotX.value = null
    return
  }
  hoverPlotX.value = clampedPlotX
}

function onCurveSvgMouseLeave() {
  if (!dragZoom.active) {
    hoverPlotX.value = null
  }
}

function onCurveSvgMouseDown(ev: MouseEvent) {
  if (ev.button !== 0) return
  const svgX = clientEventToSvgX(ev)
  const pr = PLOT_RIGHT.value
  if (svgX === null || svgX < PLOT_LEFT || svgX > pr) return
  ev.preventDefault()
  const clamped = Math.max(PLOT_LEFT, Math.min(pr, svgX))
  dragZoom.active = true
  dragZoom.startPlotX = clamped
  dragZoom.currentPlotX = clamped
}

function resetCurveZoom() {
  zoomRangeMs.value = null
  dragZoom.active = false
}

const hoverCrosshair = computed(() => {
  if (hoverPlotX.value === null) return null
  const plotX = hoverPlotX.value
  const elapsedMs = plotXToElapsedMs(plotX)
  const { minMs, maxMs } = xWindow.value
  const mode = scaleMode.value
  const rawB = rawBounds.value
  const dualB = dualAxisBounds.value

  interface CrosshairReadoutRow {
    key: string
    color: string
    label: string
    valueText: string
    cx: number | null
    cy: number | null
  }

  const readouts: CrosshairReadoutRow[] = []
  displayMetricSeries.value.forEach((meta, idx) => {
    const k = seriesKey(meta)
    if (!enabledSeries.value[k]) return
    const allPts = allNumericPointsBySeries.value.get(k)
    if (!allPts || allPts.length === 0) return

    // Binary or linear search for nearest sample timestamp
    let best = allPts[0]
    let bestDist = Math.abs(best.elapsed_run_ms - elapsedMs)
    for (let i = 1; i < allPts.length; i++) {
      const d = Math.abs(allPts[i].elapsed_run_ms - elapsedMs)
      if (d < bestDist) {
        best = allPts[i]
        bestDist = d
      }
    }

    const v = Number(best.numeric_value)
    const unit = inferMetricUnit(meta.metric_path)
    const formattedNum = Number.isInteger(v) ? String(v) : Math.abs(v) >= 100 ? v.toFixed(1) : v.toFixed(2)
    const valueText = unit ? `${formattedNum} ${unit}` : formattedNum

    const inWindow = best.elapsed_run_ms >= minMs && best.elapsed_run_ms <= maxMs
    const cx = inWindow ? Math.round(elapsedToX(best.elapsed_run_ms) * 10) / 10 : null
    const cy = inWindow ? valueToPlotY(v, k, mode, rawB, dualB) : null

    readouts.push({
      key: k,
      color: seriesColor(idx),
      label: `[${sanitizeDisplayText(meta.node_name)}] ${shortMetricDisplayName(meta.metric_path)}`,
      valueText,
      cx,
      cy
    })
  })

  const xPct = (plotX / SVG_W.value) * 100
  const isRightHalf = plotX > (PLOT_LEFT + PLOT_RIGHT.value) / 2
  const cardStyle: Record<string, string> = isRightHalf
    ? { right: `calc(${(100 - xPct).toFixed(2)}% + 12px)`, top: '14px' }
    : { left: `calc(${xPct.toFixed(2)}% + 12px)`, top: '14px' }

  return {
    plotX: Math.round(plotX * 10) / 10,
    elapsedMs,
    readouts,
    cardStyle
  }
})

const plottedLines = computed(() => {
  const mode = scaleMode.value
  const rawB = rawBounds.value
  const dualB = dualAxisBounds.value
  const { minMs, maxMs } = xWindow.value
  let enabledOrder = 0

  return displayMetricSeries.value
    .map((meta, idx) => {
      const k = seriesKey(meta)
      if (!enabledSeries.value[k]) return null
      const allPts = allNumericPointsBySeries.value.get(k)
      if (!allPts || allPts.length === 0) return null
      const curOrder = enabledOrder++
      const isDerived = meta.node_name === '中心评估指标'
      const dashArray = isDerived ? '6,3' : curOrder >= 3 ? (curOrder % 2 === 1 ? '4,2.5' : '7,2.5,1.8,2.5') : 'none'

      // Build polyline segment list: points inside [minMs, maxMs] plus 1 flanking point on each side if zoomed
      let prevFlank: MetricSamplePoint | null = null
      let nextFlank: MetricSamplePoint | null = null
      const inWindowPts: MetricSamplePoint[] = []
      for (const p of allPts) {
        if (p.elapsed_run_ms < minMs) {
          prevFlank = p
        } else if (p.elapsed_run_ms > maxMs) {
          if (!nextFlank) nextFlank = p
        } else {
          inWindowPts.push(p)
        }
      }

      const linePts: MetricSamplePoint[] = []
      if (zoomRangeMs.value && prevFlank) linePts.push(prevFlank)
      linePts.push(...inWindowPts)
      if (zoomRangeMs.value && nextFlank) linePts.push(nextFlank)
      if (linePts.length === 0) return null

      const stride = linePts.length > 600 ? Math.ceil(linePts.length / 600) : 1
      const sampledLinePts =
        stride === 1 ? linePts : linePts.filter((_, i) => i % stride === 0 || i === linePts.length - 1)
      const st = seriesStatsMap.value.get(k) || { min: 0, max: 1, absMax: 1 }
      const axisSide = resolvedSeriesAxisMap.value[k] || 'left'
      const unit = inferMetricUnit(meta.metric_path)

      const polyCoords = sampledLinePts.map((p) => {
        const v = Number(p.numeric_value)
        const cx = Math.round(elapsedToXUnclamped(p.elapsed_run_ms) * 10) / 10
        const cy = valueToPlotY(v, k, mode, rawB, dualB)
        return { p, v, cx, cy }
      })

      const dots = polyCoords
        .filter(item => item.p.elapsed_run_ms >= minMs && item.p.elapsed_run_ms <= maxMs)
        .map(({ p, v, cx, cy }) => {
          const axisNote = mode === 'dual' ? ` [${axisSide === 'right' ? '右轴' : '左轴'}]` : ''
          const unitStr = unit ? ` ${unit}` : ''
          const normNote =
            mode === 'normalized' && Math.abs(st.max - st.min) >= 1e-6
              ? ` (归一化 ${((v - st.min) / (st.max - st.min)).toFixed(2)})`
              : ''

          return {
            cx,
            cy,
            tooltip: `[${sanitizeDisplayText(meta.node_name)}] ${shortMetricDisplayName(meta.metric_path)}${axisNote} @ ${(
              p.elapsed_run_ms / 1000
            ).toFixed(2)}s = ${v}${unitStr}${normNote}`
          }
        })

      return {
        key: k,
        color: seriesColor(idx),
        dashArray,
        pointsAttr: polyCoords.map(d => `${d.cx},${d.cy}`).join(' '),
        dots
      }
    })
    .filter((item): item is NonNullable<typeof item> => item !== null)
})

// ==================== Sub-tab 3: Node Container Resource Overhead ====================
const resourceMetricSeries = computed(() =>
  displayMetricSeries.value.filter(s => isResourceOverheadMetric(s.metric_path))
)

function isMemoryMbPath(metricPath: string): boolean {
  return inferMetricUnit(metricPath) === 'MB'
}

function isCpuPath(metricPath: string): boolean {
  return metricPath.includes('CPU')
}

const resourceChartSeries = computed(() =>
  resourceMetricSeries.value.filter(s => isCpuPath(s.metric_path) || isMemoryMbPath(s.metric_path))
)

watch(
  resourceChartSeries,
  (list) => {
    const next: Record<string, boolean> = {}
    // Default check up to 2 CPU series + 2 Memory MB series so both axes render cleanly
    const cpuList = list.filter(s => isCpuPath(s.metric_path))
    const memList = list.filter(s => isMemoryMbPath(s.metric_path))
    const defaultPicked = new Set<string>([
      ...cpuList.slice(0, 2).map(s => seriesKey(s)),
      ...memList.slice(0, 2).map(s => seriesKey(s))
    ])
    for (const s of list) {
      const k = seriesKey(s)
      next[k] = enabledResourceSeries.value[k] !== undefined
        ? enabledResourceSeries.value[k]
        : defaultPicked.has(k)
    }
    enabledResourceSeries.value = next
  },
  { immediate: true }
)

const resourceNodeStats = computed(() => {
  const resSamples = numericSamples.value.filter(s => isResourceOverheadMetric(s.metric_path))
  if (resSamples.length === 0) return []

  interface Bucket {
    processCpu: number[]
    containerCpu: number[]
    hostCpu: number[]
    processMemMb: number[]
    containerMemMb: number[]
    hostMemPct: number[]
    availMemMb: number[]
  }

  const byNode = new Map<string, Bucket>()
  for (const s of resSamples) {
    const val = Number(s.numeric_value)
    if (!Number.isFinite(val)) continue
    let b = byNode.get(s.node_name)
    if (!b) {
      b = {
        processCpu: [],
        containerCpu: [],
        hostCpu: [],
        processMemMb: [],
        containerMemMb: [],
        hostMemPct: [],
        availMemMb: []
      }
      byNode.set(s.node_name, b)
    }
    const p = s.metric_path
    if (p.includes('业务进程CPU') || p.includes('进程CPU')) b.processCpu.push(val)
    else if (p.includes('业务容器CPU') || p.includes('容器CPU')) b.containerCpu.push(val)
    else if (p.includes('主机CPU')) b.hostCpu.push(val)
    else if (p.includes('业务进程内存') || p.includes('进程内存')) b.processMemMb.push(val)
    else if (p.includes('业务容器内存') || p.includes('容器内存')) b.containerMemMb.push(val)
    else if (p.includes('主机内存')) b.hostMemPct.push(val)
    else if (p.includes('可用内存')) b.availMemMb.push(val)
  }

  const avgOf = (arr: number[]) => arr.reduce((a, c) => a + c, 0) / arr.length
  const maxOf = (arr: number[]) => Math.max(...arr)

  return Array.from(byNode.entries()).map(([nodeName, b]) => {
    const hasProcCpu = b.processCpu.length > 0
    const hasContCpu = b.containerCpu.length > 0
    const cpuArr = hasProcCpu ? b.processCpu : (hasContCpu ? b.containerCpu : b.hostCpu)

    const hasProcMem = b.processMemMb.length > 0
    const hasContMem = b.containerMemMb.length > 0
    const instMemArr = hasProcMem ? b.processMemMb : b.containerMemMb

    let memAvgText = '-'
    let memMaxText = '-'
    if (instMemArr.length > 0) {
      memAvgText = `${avgOf(instMemArr).toFixed(1)} MB`
      memMaxText = `${maxOf(instMemArr).toFixed(1)} MB`
    } else if (b.hostMemPct.length > 0) {
      memAvgText = `${avgOf(b.hostMemPct).toFixed(1)} %`
      memMaxText = `${maxOf(b.hostMemPct).toFixed(1)} %`
    } else if (b.availMemMb.length > 0) {
      memAvgText = `可用 ${avgOf(b.availMemMb).toFixed(0)} MB`
      memMaxText = `可用 ${maxOf(b.availMemMb).toFixed(0)} MB`
    }

    const totalPts = Math.max(
      cpuArr.length,
      instMemArr.length,
      b.hostMemPct.length,
      b.availMemMb.length
    )

    let scopeLabel = '节点主机级'
    if (hasProcCpu || hasProcMem) scopeLabel = '业务进程级'
    else if (hasContCpu || hasContMem) scopeLabel = '业务容器级'

    return {
      nodeName,
      scopeLabel,
      cpuAvgText: cpuArr.length > 0 ? `${avgOf(cpuArr).toFixed(2)} %` : '-',
      cpuMaxText: cpuArr.length > 0 ? `${maxOf(cpuArr).toFixed(2)} %` : '-',
      memAvgText,
      memMaxText,
      sampleCount: totalPts
    }
  })
})

const resourceDualBounds = computed(() => {
  const { minMs, maxMs } = xWindow.value
  let cpuMin = 0
  let cpuMax = -Infinity
  let memMin = Infinity
  let memMax = -Infinity

  for (const s of numericSamples.value) {
    if (s.elapsed_run_ms < minMs || s.elapsed_run_ms > maxMs) continue
    const k = seriesKey(s)
    if (!enabledResourceSeries.value[k]) continue
    const v = Number(s.numeric_value)
    if (isMemoryMbPath(s.metric_path)) {
      if (v < memMin) memMin = v
      if (v > memMax) memMax = v
    } else if (isCpuPath(s.metric_path)) {
      if (v < cpuMin) cpuMin = v
      if (v > cpuMax) cpuMax = v
    }
  }

  return {
    cpu: padBounds(cpuMin, Number.isFinite(cpuMax) ? Math.max(5, cpuMax) : 20, 20),
    hasCpu: Number.isFinite(cpuMax),
    mem: padBounds(memMin, memMax, 256),
    hasMem: Number.isFinite(memMax)
  }
})

const resourceYGridTicks = computed(() => {
  const ratios = [1, 0.75, 0.5, 0.25, 0]
  const rb = resourceDualBounds.value
  return ratios.map((r) => {
    const y = Math.round((RES_PLOT_BOTTOM - r * RES_PLOT_H) * 10) / 10
    const lVal = Math.max(0, rb.cpu.min + r * (rb.cpu.max - rb.cpu.min))
    const rVal = Math.max(0, rb.mem.min + r * (rb.mem.max - rb.mem.min))
    return {
      y,
      leftLabel: rb.hasCpu ? fmtAxisNum(lVal) : '-',
      rightLabel: rb.hasMem ? fmtAxisNum(rVal) : '-'
    }
  })
})

const resourcePlottedLines = computed(() => {
  const { minMs, maxMs } = xWindow.value
  const rb = resourceDualBounds.value

  return resourceChartSeries.value
    .map((meta, idx) => {
      const k = seriesKey(meta)
      if (!enabledResourceSeries.value[k]) return null
      const isMem = isMemoryMbPath(meta.metric_path)
      const pts = numericSamples.value.filter(
        p =>
          p.node_name === meta.node_name &&
          p.metric_path === meta.metric_path &&
          p.elapsed_run_ms >= minMs &&
          p.elapsed_run_ms <= maxMs
      )
      if (pts.length === 0) return null

      const bounds = isMem ? rb.mem : rb.cpu
      const span = bounds.max - bounds.min || 1
      const unit = isMem ? 'MB' : '%'

      const dots = pts.map((p) => {
        const v = Number(p.numeric_value)
        const cx = Math.round(elapsedToX(p.elapsed_run_ms) * 10) / 10
        const ratio = Math.max(0, Math.min(1, (v - bounds.min) / span))
        const cy = Math.round((RES_PLOT_BOTTOM - ratio * RES_PLOT_H) * 10) / 10
        return {
          cx,
          cy,
          tooltip: `[${sanitizeDisplayText(meta.node_name)}] ${shortMetricDisplayName(meta.metric_path)} @ ${(
            p.elapsed_run_ms / 1000
          ).toFixed(2)}s = ${v.toFixed(2)} ${unit}`
        }
      })

      return {
        key: k,
        isMem,
        color: seriesColor(idx),
        pointsAttr: dots.map(d => `${d.cx},${d.cy}`).join(' '),
        dots
      }
    })
    .filter((item): item is NonNullable<typeof item> => item !== null)
})

// ==================== Event Markers & Fault Active Bands ====================
function isFaultInjectionLog(s: StepLogRecord): boolean {
  if (s.action_type === 'fault') return true
  return isFaultActionText(`${s.target_path || ''} ${s.step_name || ''}`)
}

function inferFaultDurationMs(s: StepLogRecord, startElapsedMs: number): number {
  if (s.output_json) {
    try {
      const obj = JSON.parse(s.output_json)
      if (obj && Number(obj.duration_ms) > 0) return Number(obj.duration_ms)
      if (obj?.data && Number(obj.data.duration_ms) > 0) return Number(obj.data.duration_ms)
    } catch {
      // ignore
    }
    const mOut = s.output_json.match(/duration_ms["\s:=]+(\d+)/)
    if (mOut) return Number(mOut[1])
  }

  const mMsg =
    (s.message || '').match(/(?:持续|duration_ms|时长)[^\d]{0,8}(\d+)\s*ms/i) ||
    (s.message || '').match(/(\d{3,6})\s*ms/)
  if (mMsg && Number(mMsg[1]) >= 400) {
    return Number(mMsg[1])
  }

  const fnode = store.flowGraph.nodes.find(n => n.id === s.step_id)
  if (fnode?.spec?.args?.duration_ms && Number(fnode.spec.args.duration_ms) > 0) {
    return Number(fnode.spec.args.duration_ms)
  }

  const faultCountSamples = numericSamples.value.filter(
    p =>
      p.node_name === s.node_name &&
      p.metric_path.includes('当前激活故障数') &&
      p.elapsed_run_ms >= startElapsedMs
  )
  if (faultCountSamples.length > 0) {
    let sawActive = false
    for (const fp of faultCountSamples) {
      if (Number(fp.numeric_value) >= 1) sawActive = true
      else if (sawActive && Number(fp.numeric_value) === 0) {
        return Math.max(500, fp.elapsed_run_ms - startElapsedMs)
      }
    }
  }

  return 3500
}

interface FaultInterval {
  stepId: string
  nodeName: string
  startMs: number
  endMs: number
  recoveredByTimer: boolean
  summary: string
}

const faultIntervals = computed<FaultInterval[]>(() => {
  const baseStart = baseRunStartMs.value
  if (baseStart <= 0) return []
  const logs = displayStepLogs.value
  const out: FaultInterval[] = []

  logs.forEach((s, idx) => {
    if (!isFaultInjectionLog(s)) return
    const startMs = Math.max(0, (s.start_epoch_ms || s.end_epoch_ms) - baseStart)
    const plannedDur = inferFaultDurationMs(s, startMs)
    let endMs = startMs + plannedDur
    let recoveredByTimer = true

    for (let j = idx + 1; j < logs.length; j++) {
      const nxt = logs[j]
      const isClear = isFaultClearOrRecoveryText(`${nxt.target_path || ''} ${nxt.step_name || ''}`)
      if (isClear && (!nxt.node_name || nxt.node_name === s.node_name)) {
        const clearMs = Math.max(startMs, nxt.start_epoch_ms - baseStart)
        if (clearMs < endMs) {
          endMs = clearMs
          recoveredByTimer = false
        }
        break
      }
    }

    if (isLiveMode.value && store.activeRun.running) {
      endMs = Math.min(endMs, Math.max(startMs + 200, displayDurationMs.value))
    }

    out.push({
      stepId: s.step_id,
      nodeName: sanitizeDisplayText(s.node_name),
      startMs,
      endMs,
      recoveredByTimer,
      summary: sanitizeDisplayText(
        s.target_path ? s.target_path.split('/').pop() || s.step_name : s.step_name
      )
    })
  })

  return out
})

const renderedFaultBands = computed(() => {
  const { minMs, maxMs } = xWindow.value
  return faultIntervals.value
    .filter(fb => fb.endMs >= minMs && fb.startMs <= maxMs)
    .map((fb) => {
      const x1 = Math.round(elapsedToX(Math.max(minMs, fb.startMs)) * 10) / 10
      const x2 = Math.round(elapsedToX(Math.min(maxMs, fb.endMs)) * 10) / 10
      const durSec = ((fb.endMs - fb.startMs) / 1000).toFixed(2)
      return {
        x1,
        x2,
        bandLabel: `故障持续 (${fb.nodeName} · ${durSec}s)`,
        tooltip: `[${fb.stepId}] ${fb.nodeName} ${fb.summary}\n故障区间: ${(fb.startMs / 1000).toFixed(2)}s ~ ${(
          fb.endMs / 1000
        ).toFixed(2)}s (持续 ${durSec}s)`
      }
    })
})

interface RawEventMarker {
  elapsedMs: number
  label: string
  color: string
  tooltip: string
}

const renderedEventMarkers = computed(() => {
  const baseStart = baseRunStartMs.value
  if (baseStart <= 0) return []
  const { minMs, maxMs } = xWindow.value
  const rawMarkers: RawEventMarker[] = []
  let sawCleanupStart = false

  for (const s of displayStepLogs.value) {
    const tMs = Math.max(0, (s.start_epoch_ms || s.end_epoch_ms) - baseStart)
    const tp = s.target_path || ''
    const sn = s.step_name || ''
    const shortNode = sanitizeDisplayText(s.node_name || '')
      .replace('节点', '')

    if (isFaultInjectionLog(s)) {
      rawMarkers.push({
        elapsedMs: tMs,
        label: `故障注入(${shortNode || s.step_id})`,
        color: '#DC2626',
        tooltip: `[${s.step_id}] ${sanitizeDisplayText(s.node_name)} · ${sanitizeDisplayText(tp || sn)} @ ${(tMs / 1000).toFixed(2)}s`
      })
    } else if (s.action_type === 'event_triggered') {
      rawMarkers.push({
        elapsedMs: tMs,
        label: `事件触发(${s.step_id})`,
        color: '#B45309',
        tooltip: `[${s.step_id}] 状态监听事件触发 @ ${(tMs / 1000).toFixed(2)}s\n${cleanUiText(s.message)}`
      })
    } else if (s.action_type === 'if_branch') {
      rawMarkers.push({
        elapsedMs: tMs,
        label: `条件分支(${s.step_id})`,
        color: '#7C3AED',
        tooltip: `[${s.step_id}] 跨节点条件分支决策 @ ${(tMs / 1000).toFixed(2)}s\n${cleanUiText(s.message)}`
      })
    } else if (tp.includes('下发协同任务') || sn.includes('协同任务')) {
      rawMarkers.push({
        elapsedMs: tMs,
        label: '下发协同任务',
        color: '#1D6FE2',
        tooltip: `[${s.step_id}] ${sanitizeDisplayText(s.node_name)} 下发协同任务 @ ${(tMs / 1000).toFixed(2)}s`
      })
    } else if (tp.includes('停止基础服务')) {
      rawMarkers.push({
        elapsedMs: tMs,
        label: `卸载服务(${shortNode})`,
        color: '#D97706',
        tooltip: `[${s.step_id}] ${sanitizeDisplayText(s.node_name)} 停止基础服务 @ ${(tMs / 1000).toFixed(2)}s`
      })
    } else if (tp.includes('启动基础服务')) {
      rawMarkers.push({
        elapsedMs: tMs,
        label: `恢复服务(${shortNode})`,
        color: '#15803D',
        tooltip: `[${s.step_id}] ${sanitizeDisplayText(s.node_name)} 启动基础服务 @ ${(tMs / 1000).toFixed(2)}s`
      })
    } else if (s.stage === '环境准备' && s.action_type === 'command' && tp && !isFaultClearOrRecoveryText(tp)) {
      const cmdShort = sanitizeDisplayText(tp.split('/').filter(Boolean).pop() || sn || s.step_id)
      rawMarkers.push({
        elapsedMs: tMs,
        label: cmdShort.length > 10 ? cmdShort.slice(0, 10) + '…' : cmdShort,
        color: '#0D9488',
        tooltip: `[${s.step_id}] ${sanitizeDisplayText(s.node_name)} · ${cmdShort} @ ${(tMs / 1000).toFixed(2)}s`
      })
    } else if (s.stage === '环境清理' && !sawCleanupStart) {
      sawCleanupStart = true
      rawMarkers.push({
        elapsedMs: tMs,
        label: '环境清理',
        color: '#16A34A',
        tooltip: `[${s.step_id}] 进入环境清理阶段 @ ${(tMs / 1000).toFixed(2)}s`
      })
    } else if (s.stage === '测试执行' && isFaultClearOrRecoveryText(`${tp} ${sn}`)) {
      const recShort = sanitizeDisplayText(tp.split('/').filter(Boolean).pop() || '故障恢复')
      rawMarkers.push({
        elapsedMs: tMs,
        label: `${recShort}(${shortNode})`,
        color: '#16A34A',
        tooltip: `[${s.step_id}] ${sanitizeDisplayText(s.node_name)} ${recShort} @ ${(tMs / 1000).toFixed(2)}s`
      })
    }
  }

  for (const fb of faultIntervals.value) {
    if (!fb.recoveredByTimer) continue
    if (isLiveMode.value && store.activeRun.running && fb.endMs >= displayDurationMs.value - 150) continue
    const nearExisting = rawMarkers.some(m => Math.abs(m.elapsedMs - fb.endMs) < 400)
    if (!nearExisting) {
      rawMarkers.push({
        elapsedMs: fb.endMs,
        label: '故障超时自动恢复',
        color: '#15803D',
        tooltip: `[${fb.stepId}] ${fb.nodeName} 单调时钟到期自动清除故障 @ ${(fb.endMs / 1000).toFixed(2)}s`
      })
    }
  }

  const visible = rawMarkers
    .filter(m => m.elapsedMs >= minMs && m.elapsedMs <= maxMs)
    .sort((a, b) => a.elapsedMs - b.elapsedMs)

  const rowLastRightX = [-999, -999, -999]
  const pr = PLOT_RIGHT.value
  return visible.map((m) => {
    const cx = Math.round(elapsedToX(m.elapsedMs) * 10) / 10
    const approxW = m.label.length * 10.2 + 12
    let anchor: 'start' | 'middle' | 'end' = 'middle'
    let textX = cx
    let leftX = cx - approxW / 2
    let rightX = cx + approxW / 2

    if (cx < PLOT_LEFT + approxW / 2 + 6) {
      anchor = 'start'
      textX = cx + 2
      leftX = cx
      rightX = cx + approxW + 2
    } else if (cx > pr - approxW / 2 - 6) {
      anchor = 'end'
      textX = cx - 2
      leftX = cx - approxW - 2
      rightX = cx
    }

    let chosenRow = 0
    for (let r = 0; r < 3; r++) {
      if (leftX > rowLastRightX[r] + 10) {
        chosenRow = r
        break
      }
      if (rowLastRightX[r] < rowLastRightX[chosenRow]) {
        chosenRow = r
      }
    }
    rowLastRightX[chosenRow] = Math.max(rowLastRightX[chosenRow], rightX)
    const labelY = 12 + chosenRow * 11.5

    return {
      ...m,
      cx,
      textX,
      anchor,
      labelY
    }
  })
})

// ==================== Tier 3: Stage-by-Stage Checklist ====================
interface StageChecklistGroup {
  stageName: string
  steps: StepLogRecord[]
  assertions: AssertionResultRecord[]
  passedStepCount: number
  passedAssertionCount: number
  failureCount: number
  totalCount: number
  durationSecText: string
  summaryText: string
}

const stageChecklists = computed<StageChecklistGroup[]>(() => {
  const defaultCanonical = ['环境准备', '测试执行', '环境清理']
  const seenStages: string[] = []
  if (isLiveMode.value && Array.isArray(store.activeRun.phase_order) && store.activeRun.phase_order.length > 0) {
    for (const ph of store.activeRun.phase_order) {
      if (ph && !seenStages.includes(ph)) seenStages.push(ph)
    }
  }
  for (const s of displayStepLogs.value) {
    if (s.stage && !seenStages.includes(s.stage)) seenStages.push(s.stage)
  }
  for (const a of displayAssertions.value) {
    if (a.stage && !seenStages.includes(a.stage)) seenStages.push(a.stage)
  }
  const hasCustomBiz = seenStages.some(s => !defaultCanonical.includes(s))
  let canonical: string[] = defaultCanonical
  if (hasCustomBiz) {
    canonical = ['环境准备']
    for (const st of seenStages) {
      if (st !== '环境准备' && st !== '环境清理' && !canonical.includes(st)) {
        canonical.push(st)
      }
    }
    canonical.push('环境清理')
  }
  const fallbackBizStage = canonical.find(s => s !== '环境准备' && s !== '环境清理') || '测试执行'

  return canonical.map((stageName) => {
    const steps = displayStepLogs.value.filter(s => {
      const st = s.stage || fallbackBizStage
      if (stageName === fallbackBizStage && !canonical.includes(st)) return true
      return st === stageName
    })
    const assertions = displayAssertions.value.filter(a => {
      const st = a.stage || fallbackBizStage
      if (stageName === fallbackBizStage && !canonical.includes(st)) return true
      return st === stageName
    })

    const passedStepCount = steps.filter(s => s.ok).length
    const passedAssertionCount = assertions.filter(a => a.passed).length
    const failedSteps = steps.length - passedStepCount
    const failedAssertions = assertions.length - passedAssertionCount
    const failureCount = failedSteps + failedAssertions
    const totalCount = steps.length + assertions.length

    let minStart = Infinity
    let maxEnd = -Infinity
    let sumDur = 0
    for (const s of steps) {
      sumDur += s.duration_ms || 0
      if (s.start_epoch_ms > 0 && s.start_epoch_ms < minStart) minStart = s.start_epoch_ms
      const end = s.end_epoch_ms || s.start_epoch_ms + (s.duration_ms || 0)
      if (end > maxEnd) maxEnd = end
    }
    const spanMs =
      Number.isFinite(minStart) && maxEnd >= minStart ? Math.max(sumDur, maxEnd - minStart) : sumDur
    const durationSecText = `${(spanMs / 1000).toFixed(1)}s`

    let summaryText = '无步骤或断言记录'
    if (totalCount > 0 && failureCount === 0) {
      summaryText = `${steps.length} 项操作、${assertions.length} 项核查全部通过 · 耗时 ${durationSecText}`
    } else if (failureCount > 0) {
      summaryText = `检出 ${failureCount} 项未达标（共 ${steps.length} 项操作、${assertions.length} 项核查） · 耗时 ${durationSecText}`
    }

    return {
      stageName,
      steps,
      assertions,
      passedStepCount,
      passedAssertionCount,
      failureCount,
      totalCount,
      durationSecText,
      summaryText
    }
  })
})

function isStageExpanded(stg: StageChecklistGroup): boolean {
  const manual = stageExpandedOverrides.value[stg.stageName]
  if (manual !== undefined) return manual
  // Only auto-expand stages that have failures; keep 100%-passed stages cleanly collapsed
  if (stg.failureCount > 0) return true
  return false
}

function toggleStageCard(stageName: string) {
  const group = stageChecklists.value.find(g => g.stageName === stageName)
  const cur = group ? isStageExpanded(group) : false
  stageExpandedOverrides.value = {
    ...stageExpandedOverrides.value,
    [stageName]: !cur
  }
}

function formatHumanStepTitle(s: StepLogRecord): string {
  const rawName = (s.step_name || '').trim()
  if (rawName && !rawName.startsWith('/root/')) {
    return cleanUiText(rawName.replace(/^调用:\s*/, ''))
  }
  if (s.target_path) {
    const segs = s.target_path.split('/').filter(Boolean)
    return cleanUiText(segs[segs.length - 1] || s.target_path)
  }
  return cleanUiText(s.step_id)
}

function formatHumanStepMessage(s: StepLogRecord): string {
  const cleaned = cleanUiText(s.message)
  if (cleaned) return cleaned
  return s.ok ? '操作执行完成' : '操作执行失败'
}

function metricCardTone(name: string): string {
  if (name.includes('RMSE') || name.includes('MAE') || name.includes('误差')) return 'mc-accuracy'
  if (name.includes('故障') || name.includes('恢复') || name.includes('接管')) return 'mc-recovery'
  return 'mc-general'
}

function formatMetricVal(v: number): string {
  if (!Number.isFinite(v)) return '-'
  if (Number.isInteger(v)) return String(v)
  return Math.abs(v) >= 100 ? v.toFixed(1) : v.toFixed(2)
}

function modeText(m: string): string {
  if (m === 'within') return '限时响应'
  if (m === 'hold') return '持续保持'
  return '即时核查'
}

function formatShortDateTime(ms: number): string {
  if (!ms) return '-'
  const d = new Date(ms)
  const pad = (n: number) => String(n).padStart(2, '0')
  return `${pad(d.getMonth() + 1)}-${pad(d.getDate())} ${pad(d.getHours())}:${pad(d.getMinutes())}:${pad(d.getSeconds())}`
}

function formatCompactDateTime(ms: number): string {
  if (!ms) return '-'
  const d = new Date(ms)
  const pad = (n: number) => String(n).padStart(2, '0')
  return `${pad(d.getMonth() + 1)}-${pad(d.getDate())} ${pad(d.getHours())}:${pad(d.getMinutes())}`
}

function formatFullDateTime(ms: number): string {
  if (!ms) return '-'
  const d = new Date(ms)
  const pad = (n: number) => String(n).padStart(2, '0')
  return `${d.getFullYear()}-${pad(d.getMonth() + 1)}-${pad(d.getDate())} ${pad(d.getHours())}:${pad(d.getMinutes())}:${pad(d.getSeconds())}`
}

function relativeStepSec(stepStartEpochMs: number): string {
  const base = baseRunStartMs.value
  if (!base || !stepStartEpochMs || stepStartEpochMs < base) return '+0.00s'
  return `+${((stepStartEpochMs - base) / 1000).toFixed(2)}s`
}

function handleExportMarkdown() {
  if (!displayRunSummary.value) return
  const fname = exportRunReportMarkdown({
    run: {
      ...displayRunSummary.value,
      duration_ms: displayDurationMs.value
    },
    computedMetrics: displayComputedMetrics.value,
    assertions: displayAssertions.value,
    stepLogs: displayStepLogs.value,
    testItemOutcomes: selectedRunDetail.value?.test_item_outcomes || store.reportTestItemOutcomes,
    sampleCount: displaySamples.value.length,
    metricSeries: displayMetricSeries.value,
    batchRemark: getRunNote(displayRunSummary.value.run_id),
    benchmarkConfig: { ...benchmarkConfig },
    hasSimNode: clusterHasSimNode.value
  })
  store.statusBanner = `已导出正式测试评定报告: ${fname}`
}

function handleExportCsv() {
  if (!displayRunSummary.value) return
  const fname = exportRunSamplesCsv(displayRunSummary.value.run_id, displaySamples.value)
  store.statusBanner = `已导出 UTF-8 BOM 采样时间序列 CSV (${displaySamples.value.length} 行): ${fname}`
}

function handleExportCompareMarkdown() {
  if (!compareDetailA.value || !compareDetailB.value) return
  const fname = exportBatchComparisonMarkdown({
    batchA: {
      ...compareDetailA.value,
      remark: getRunNote(compareDetailA.value.run.run_id)
    },
    batchB: {
      ...compareDetailB.value,
      remark: getRunNote(compareDetailB.value.run.run_id)
    },
    benchmarkConfig: { ...benchmarkConfig },
    hasSimNode: clusterHasSimNode.value
  })
  store.statusBanner = `已导出跨对比评定报告: ${fname}`
}

async function handleExportCurvePng() {
  const svgEl = curveSvgRef.value
  const run = displayRunSummary.value
  if (!svgEl || !run) return

  try {
    const svgW = SVG_W.value
    const svgH = SVG_H.value
    const cloned = svgEl.cloneNode(true) as SVGSVGElement
    cloned.querySelectorAll('.crosshair-overlay-g, .zoom-select-band').forEach(el => el.remove())
    cloned.setAttribute('xmlns', 'http://www.w3.org/2000/svg')
    cloned.setAttribute('width', String(svgW))
    cloned.setAttribute('height', String(svgH))
    cloned.style.width = `${svgW}px`
    cloned.style.height = `${svgH}px`
    cloned.style.fontFamily = "'PingFang SC', 'Microsoft YaHei', 'Inter', sans-serif"

    const bgRect = document.createElementNS('http://www.w3.org/2000/svg', 'rect')
    bgRect.setAttribute('x', '0')
    bgRect.setAttribute('y', '0')
    bgRect.setAttribute('width', String(svgW))
    bgRect.setAttribute('height', String(svgH))
    bgRect.setAttribute('fill', '#FFFFFF')
    cloned.insertBefore(bgRect, cloned.firstChild)

    const svgXml = new XMLSerializer().serializeToString(cloned)
    const svgDataUrl = 'data:image/svg+xml;charset=utf-8,' + encodeURIComponent(svgXml)

    const img = await new Promise<HTMLImageElement>((resolve, reject) => {
      const image = new Image()
      image.onload = () => resolve(image)
      image.onerror = (e) => reject(e)
      image.src = svgDataUrl
    })

    // Collect checked legend items
    const legendItems = displayMetricSeries.value
      .map((meta, idx) => {
        const k = seriesKey(meta)
        if (!enabledSeries.value[k]) return null
        const u = inferMetricUnit(meta.metric_path)
        const axisSuffix =
          scaleMode.value === 'dual'
            ? ` [${resolvedSeriesAxisMap.value[k] === 'right' ? '右轴' : '左轴'}]`
            : ''
        return {
          color: seriesColor(idx),
          text: `[${sanitizeDisplayText(meta.node_name)}] ${shortMetricDisplayName(meta.metric_path)}${
            u ? ` (${u})` : ''
          }${axisSuffix}`
        }
      })
      .filter((x): x is NonNullable<typeof x> => x !== null)

    const measureCanvas = document.createElement('canvas')
    const mCtx = measureCanvas.getContext('2d')!
    const fontStack = "'PingFang SC', 'Microsoft YaHei', 'Inter', sans-serif"
    mCtx.font = `500 11.5px ${fontStack}`

    const maxLegendRowW = svgW - 56
    const legendRows: Array<Array<{ color: string; text: string; width: number }>> = []
    let currentRow: Array<{ color: string; text: string; width: number }> = []
    let currentRowW = 0

    for (const item of legendItems) {
      const itemW = Math.ceil(mCtx.measureText(item.text).width) + 28
      if (currentRow.length > 0 && currentRowW + itemW > maxLegendRowW) {
        legendRows.push(currentRow)
        currentRow = [{ ...item, width: itemW }]
        currentRowW = itemW
      } else {
        currentRow.push({ ...item, width: itemW })
        currentRowW += itemW
      }
    }
    if (currentRow.length > 0) legendRows.push(currentRow)

    const headerTopH = 54
    const legendAreaH = legendRows.length > 0 ? legendRows.length * 20 + 8 : 6
    const headerH = headerTopH + legendAreaH
    const totalW = svgW
    const totalH = headerH + svgH + 10
    const dpr = 2

    const canvas = document.createElement('canvas')
    canvas.width = totalW * dpr
    canvas.height = totalH * dpr
    const ctx = canvas.getContext('2d')
    if (!ctx) throw new Error('Canvas 2D context unavailable')
    ctx.scale(dpr, dpr)

    // Pure white thesis-ready background
    ctx.fillStyle = '#FFFFFF'
    ctx.fillRect(0, 0, totalW, totalH)

    // Title & Batch metadata
    const caseTitle = sanitizeDisplayText(run.case_name || '测试运行曲线')
    const remark = getRunNote(run.run_id)
    const modeLabel =
      scaleMode.value === 'dual'
        ? '双纵轴'
        : scaleMode.value === 'normalized'
          ? '归一化'
          : '原始数值'
    const { minMs, maxMs } = xWindow.value

    ctx.fillStyle = '#0F172A'
    ctx.font = `700 15px ${fontStack}`
    ctx.fillText(
      `${caseTitle}${remark ? ` [${remark}]` : ''} — 关键指标时序曲线`,
      24,
      24
    )

    ctx.fillStyle = '#475569'
    ctx.font = `400 11.5px ${fontStack}`
    ctx.fillText(
      `运行批次: ${run.run_id}   ·   观测时段: ${(minMs / 1000).toFixed(1)}s ~ ${(maxMs / 1000).toFixed(
        1
      )}s   ·   纵轴模式: ${modeLabel}`,
      24,
      43
    )

    // Legend rows
    let ly = 62
    ctx.font = `500 11.5px ${fontStack}`
    for (const row of legendRows) {
      let lx = 24
      for (const item of row) {
        ctx.strokeStyle = item.color
        ctx.lineWidth = 2.4
        ctx.beginPath()
        ctx.moveTo(lx, ly - 4)
        ctx.lineTo(lx + 14, ly - 4)
        ctx.stroke()

        ctx.fillStyle = item.color
        ctx.beginPath()
        ctx.arc(lx + 7, ly - 4, 2.8, 0, Math.PI * 2)
        ctx.fill()

        ctx.fillStyle = '#1E293B'
        ctx.fillText(item.text, lx + 19, ly)
        lx += item.width
      }
      ly += 20
    }

    // Subtle separator line
    ctx.strokeStyle = '#E2E8F0'
    ctx.lineWidth = 1
    ctx.beginPath()
    ctx.moveTo(20, headerH - 4)
    ctx.lineTo(totalW - 20, headerH - 4)
    ctx.stroke()

    // Draw SVG curve chart
    ctx.drawImage(img, 0, headerH, svgW, svgH)

    const safeId = (run.run_id || 'test_run').replace(/[^a-zA-Z0-9_-]/g, '_')
    const filename = `${safeId}_curves.png`

    const pngBlob = await new Promise<Blob | null>(resolve => canvas.toBlob(resolve, 'image/png'))
    if (!pngBlob) throw new Error('PNG Blob 生成失败')

    const url = URL.createObjectURL(pngBlob)
    const link = document.createElement('a')
    link.href = url
    link.download = filename
    link.style.display = 'none'
    document.body.appendChild(link)
    link.click()
    document.body.removeChild(link)
    setTimeout(() => URL.revokeObjectURL(url), 1500)

    store.statusBanner = `已导出 2x 高清白底测试曲线图: ${filename}`
    pushToast({
      title: '已导出高清白底曲线图 (.png)',
      detail: `${filename}（${totalW * dpr}×${totalH * dpr} px）`,
      tone: 'success'
    })
  } catch (err: any) {
    console.error('Export curve PNG failed:', err)
    pushToast({
      title: '曲线 PNG 导出失败',
      detail: err?.message || '导出图像失败',
      tone: 'error'
    })
  }
}
</script>

<style scoped>
.reports-view {
  flex: 1;
  display: flex;
  min-height: 0;
  overflow: hidden;
  background: var(--bg-primary);
}

/* ==================== Left Sidebar (Resizable) ==================== */
.runs-sidebar {
  width: 268px;
  min-width: 200px;
  background: var(--bg-panel);
  display: flex;
  flex-direction: column;
  flex-shrink: 0;
}

.sidebar-expand-rail {
  writing-mode: vertical-rl;
  padding: 10px 4px;
  background: #FFFFFF;
  border: none;
  border-right: 1px solid var(--border);
  color: var(--accent);
  font-size: 11.5px;
  font-weight: 700;
  cursor: pointer;
  flex-shrink: 0;
  letter-spacing: 2px;
}

.sidebar-expand-rail:hover {
  background: var(--bg-hover);
}

.side-hdr {
  padding: 9px 11px;
  background: var(--bg-secondary);
  border-bottom: 1px solid var(--border);
  display: flex;
  justify-content: space-between;
  align-items: center;
  font-size: 13px;
  color: var(--text-bright);
}

.side-hdr-actions {
  display: flex;
  align-items: center;
  gap: 5px;
}

.cmp-toggle-btn,
.mini-refresh {
  padding: 3px 8px;
  font-size: 11.5px;
  font-weight: 600;
  background: var(--bg-panel);
  border: 1px solid var(--border-light);
  color: var(--text-secondary);
  border-radius: var(--radius-sm);
  cursor: pointer;
  transition: all 0.15s ease;
}

.cmp-toggle-btn:hover:not(:disabled),
.mini-refresh:hover {
  border-color: var(--accent);
  color: var(--accent);
  background: var(--bg-hover);
}

.cmp-toggle-btn.active {
  background: var(--accent);
  border-color: var(--accent);
  color: #FFFFFF;
}

.cmp-toggle-btn:disabled {
  opacity: 0.45;
  cursor: not-allowed;
}

.live-entry-wrap {
  padding: 7px 7px 3px;
  border-bottom: 1px solid var(--border);
  background: #F8FAFC;
}

.live-run-card {
  padding: 8px 10px;
  border: 1px solid #93C5FD;
  border-radius: var(--radius);
  background: #EFF6FF;
  cursor: pointer;
  display: flex;
  flex-direction: column;
  gap: 4px;
  transition: all 0.15s ease;
}

.live-run-card:hover {
  background: #DBEAFE;
}

.live-run-card.active {
  background: #DBEAFE;
  border-color: var(--accent);
  box-shadow: 0 0 0 1px rgba(29, 111, 226, 0.2);
}

.live-dot-wrap {
  display: inline-flex;
  align-items: center;
  gap: 6px;
  font-size: 12px;
  color: var(--accent);
}

.live-dot {
  width: 8px;
  height: 8px;
  border-radius: 50%;
  background: var(--accent);
}

.live-dot.pulse {
  background: #16A34A;
  box-shadow: 0 0 0 3px rgba(22, 163, 74, 0.2);
}

.live-jump-row {
  display: flex;
  justify-content: flex-end;
  margin-top: 2px;
}

.jump-monitor-btn {
  padding: 2px 8px;
  font-size: 11px;
  font-weight: 600;
  color: var(--accent);
  background: #FFFFFF;
  border: 1px solid #93C5FD;
  border-radius: var(--radius-sm);
  cursor: pointer;
}

.jump-monitor-btn:hover {
  background: var(--accent);
  color: #FFFFFF;
  border-color: var(--accent);
}

.batch-filter-bar {
  padding: 7px 8px 6px;
  border-bottom: 1px solid var(--border);
  background: var(--bg-panel);
  display: flex;
  flex-direction: column;
  gap: 5px;
}

.batch-seg {
  display: grid;
  grid-template-columns: 1fr 1fr;
  border: 1px solid var(--border-light);
  border-radius: var(--radius-sm);
  overflow: hidden;
  background: var(--bg-secondary);
}

.batch-seg-btn {
  padding: 4px 6px;
  font-size: 11.5px;
  font-weight: 600;
  border: none;
  border-right: 1px solid var(--border);
  background: transparent;
  color: var(--text-secondary);
  cursor: pointer;
  display: inline-flex;
  align-items: center;
  justify-content: center;
  gap: 4px;
}

.batch-seg-btn:last-child {
  border-right: none;
}

.batch-seg-btn:hover {
  background: var(--bg-hover);
  color: var(--text-bright);
}

.batch-seg-btn.active {
  background: var(--bg-selected);
  color: var(--accent);
}

.cnt-pill {
  font-family: var(--font-mono);
  font-size: 10px;
  padding: 0 5px;
  border-radius: 9px;
  background: rgba(15, 23, 42, 0.06);
  color: inherit;
}

.cmp-hint-strip {
  font-size: 11px;
  color: var(--accent);
  background: #EFF6FF;
  border: 1px solid #BFDBFE;
  border-radius: var(--radius-sm);
  padding: 3px 7px;
  text-align: center;
}

.runs-list {
  flex: 1;
  overflow-y: auto;
  padding: 7px;
  display: flex;
  flex-direction: column;
  gap: 6px;
}

.run-card {
  padding: 8px 10px;
  border: 1px solid var(--border);
  border-radius: var(--radius);
  background: var(--bg-panel);
  cursor: pointer;
  transition: border-color 0.14s ease, background 0.14s ease;
}

.run-card:hover {
  background: var(--bg-hover);
  border-color: var(--border-light);
}

.run-card.active {
  background: var(--bg-selected);
  border-color: var(--accent);
}

.run-card.cmp-selected-a {
  background: #EFF6FF;
  border-color: #2563EB;
}

.run-card.cmp-selected-b {
  background: #F5F3FF;
  border-color: #7C3AED;
}

.cmp-pick-row {
  display: flex;
  align-items: center;
  justify-content: space-between;
  margin-bottom: 5px;
  padding-bottom: 4px;
  border-bottom: 1px dashed var(--border);
}

.cmp-chk-label {
  display: inline-flex;
  align-items: center;
  gap: 5px;
  cursor: pointer;
  font-size: 11px;
}

.cmp-role-tag {
  font-size: 10.5px;
  font-weight: 700;
  padding: 1px 6px;
  border-radius: 3px;
}

.cmp-role-tag.role-a {
  background: #DBEAFE;
  color: #1D4ED8;
  border: 1px solid #93C5FD;
}

.cmp-role-tag.role-b {
  background: #EDE9FE;
  color: #6D28D9;
  border: 1px solid #C4B5FD;
}

.cmp-role-idle {
  color: var(--text-dim);
}

.cmp-quick-assign {
  display: inline-flex;
  gap: 3px;
}

.role-mini-btn {
  width: 20px;
  height: 18px;
  font-size: 10px;
  font-weight: 700;
  border: 1px solid var(--border-light);
  border-radius: 3px;
  background: var(--bg-secondary);
  color: var(--text-secondary);
  cursor: pointer;
}

.role-mini-btn.chosen {
  background: var(--accent);
  color: #FFFFFF;
  border-color: var(--accent);
}

.rc-top {
  display: flex;
  justify-content: space-between;
  align-items: center;
  gap: 6px;
  margin-bottom: 3px;
}

.rc-name {
  font-size: 12.5px;
  font-weight: 600;
  color: var(--text-bright);
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: nowrap;
}

.rc-verdict {
  font-size: 10.5px;
  padding: 1px 6px;
  border-radius: 3px;
  font-weight: 700;
  flex-shrink: 0;
}

.rc-meta,
.rc-stats {
  font-size: 11px;
  color: var(--text-dim);
  display: flex;
  justify-content: space-between;
  align-items: center;
  gap: 4px;
}

.rc-meta-left {
  display: inline-flex;
  align-items: center;
  gap: 4px;
  min-width: 0;
  overflow: hidden;
  white-space: nowrap;
}

.rc-dot-sep {
  color: #CBD5E1;
}

.hover-note-btn {
  opacity: 0;
  transition: opacity 0.14s ease, color 0.14s ease, border-color 0.14s ease;
}

.run-card:hover .hover-note-btn,
.run-card.active .hover-note-btn,
.run-card:focus-within .hover-note-btn {
  opacity: 1;
}

.rc-cat-mini {
  font-size: 10px;
  color: var(--text-secondary);
}

/* Light-Theme Semantic Verdict Tones */
.tone-pass {
  background: #DCFCE7;
  color: #15803D;
  border: 1px solid #86EFAC;
}

.tone-fail {
  background: #FEE2E2;
  color: #B91C1C;
  border: 1px solid #FCA5A5;
}

.tone-late {
  background: #FEF3C7;
  color: #B45309;
  border: 1px solid #FCD34D;
}

.tone-warn {
  background: #FEF3C7;
  color: #92400E;
  border: 1px solid #FDE68A;
}

.tone-running {
  background: #DBEAFE;
  color: #1D4ED8;
  border: 1px solid #93C5FD;
}

/* ==================== Main Report Pane ==================== */
.report-main {
  flex: 1;
  min-width: 0;
  overflow-y: auto;
  overflow-x: hidden;
  padding: 12px 14px;
  display: flex;
  flex-direction: column;
  gap: 12px;
}

.tier-overview-block {
  display: flex;
  flex-direction: column;
  gap: 10px;
}

.tier-pill {
  display: inline-flex;
  align-items: center;
  padding: 2px 8px;
  border-radius: 10px;
  font-size: 11px;
  font-weight: 700;
  background: #E6F0FD;
  color: var(--accent);
  border: 1px solid #BFDBFE;
  flex-shrink: 0;
}

.summary-bar {
  background: #FFFFFF;
  border: 1px solid #E2E8F0;
  border-radius: 10px;
  box-shadow: 0 1px 2px rgba(15, 23, 42, 0.03);
  padding: 14px 16px;
  display: flex;
  flex-direction: column;
  gap: 10px;
}

.summary-bar.hero-tone-fail {
  border-color: #FECACA;
}

.summary-bar.hero-tone-warn,
.summary-bar.hero-tone-late {
  border-color: #FDE68A;
}

.hero-top-row {
  display: flex;
  align-items: center;
  justify-content: space-between;
  flex-wrap: wrap;
  gap: 10px;
}

.hero-kpi-strip {
  display: flex;
  align-items: center;
  justify-content: space-between;
  flex-wrap: wrap;
  gap: 8px 12px;
  padding-top: 8px;
  border-top: 1px solid #F1F5F9;
}

.kpi-pills-left {
  display: flex;
  align-items: center;
  flex-wrap: wrap;
  gap: 6px;
}

.kpi-chip {
  display: inline-flex;
  align-items: baseline;
  gap: 5px;
  padding: 3px 9px;
  background: #F8FAFC;
  border: 1px solid #E2E8F0;
  border-radius: 5px;
  font-size: 12px;
  color: var(--text-primary);
}

.kpi-chip strong {
  color: var(--text-bright);
  font-weight: 700;
}

.kpi-lbl {
  font-size: 11px;
  color: var(--text-dim);
}

.kpi-scenario {
  max-width: 340px;
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: nowrap;
}

.kpi-meta-right {
  display: inline-flex;
  align-items: center;
  gap: 8px;
  font-size: 11.5px;
  color: var(--text-dim);
}

.engine-meta-toggle {
  padding: 2px 8px;
  border-radius: 4px;
  border: 1px solid var(--border);
  background: #FFFFFF;
  color: var(--text-secondary);
  font-size: 11px;
  font-weight: 600;
  cursor: pointer;
}

.engine-meta-toggle:hover,
.engine-meta-toggle.active {
  border-color: #93C5FD;
  background: #EFF6FF;
  color: #1D4ED8;
}

.engine-details-drawer {
  padding: 8px 10px;
  background: #F8FAFC;
  border: 1px solid #E2E8F0;
  border-radius: 6px;
  display: flex;
  flex-direction: column;
  gap: 6px;
  font-size: 11.5px;
  color: var(--text-secondary);
}

.edd-line {
  display: flex;
  align-items: center;
  flex-wrap: wrap;
  gap: 8px;
}

.outcomes-pane {
  padding: 0;
}

.outcomes-toolbar {
  padding: 8px 12px;
  background: #F8FAFC;
  border-bottom: 1px solid var(--border);
  display: flex;
  align-items: center;
  justify-content: space-between;
  flex-wrap: wrap;
  gap: 8px;
}

.tab-mini-cnt.is-warn {
  background: #FEF3C7;
  color: #B45309;
}

.checklist-hint {
  font-size: 11.5px;
  font-weight: 400;
  color: var(--text-dim);
}

.sum-left {
  flex: 1;
  min-width: 320px;
  display: flex;
  flex-direction: column;
  gap: 6px;
}

.title-row {
  display: flex;
  align-items: center;
  gap: 8px;
  flex-wrap: wrap;
}

.live-tag {
  font-size: 11px;
  font-weight: 700;
  color: #15803D;
  background: #DCFCE7;
  border: 1px solid #86EFAC;
  padding: 1px 8px;
  border-radius: 10px;
}

.rep-title {
  font-size: 16px;
  font-weight: 700;
  color: var(--text-bright);
  margin: 0;
}

.rep-sub {
  font-size: 12px;
  color: var(--text-secondary);
}

.rep-meta-grid {
  display: flex;
  flex-wrap: wrap;
  gap: 14px;
  font-size: 12px;
  color: var(--text-secondary);
}

.rep-meta-grid strong {
  color: var(--text-primary);
}

.rep-context-rows {
  display: flex;
  flex-direction: column;
  gap: 4px;
  padding-top: 4px;
  border-top: 1px dashed var(--border);
}

.ctx-item {
  display: flex;
  align-items: baseline;
  gap: 8px;
  font-size: 12px;
}

.ctx-label {
  font-weight: 600;
  color: var(--text-secondary);
  background: var(--bg-secondary);
  border: 1px solid var(--border);
  padding: 1px 6px;
  border-radius: 3px;
  flex-shrink: 0;
}

.ctx-val {
  color: var(--text-primary);
  line-height: 1.45;
}

.sum-right {
  display: flex;
  flex-direction: column;
  align-items: flex-end;
  gap: 9px;
}

.verdict-stack {
  display: flex;
  align-items: center;
  gap: 7px;
}

.cat-badge {
  font-size: 11.5px;
  padding: 3px 9px;
  border-radius: var(--radius-sm);
  font-weight: 600;
}

.cat-sut {
  background: #EFF6FF;
  color: #1D4ED8;
  border: 1px solid #BFDBFE;
}

.cat-sys {
  background: #FEF3C7;
  color: #B45309;
  border: 1px solid #FCD34D;
}

.cat-running {
  background: #DCFCE7;
  color: #15803D;
  border: 1px solid #86EFAC;
}

.big-verdict {
  font-size: 13.5px;
  padding: 4px 12px;
  border-radius: var(--radius);
  font-weight: 700;
}

.export-btns {
  display: flex;
  gap: 7px;
}

.exp-btn {
  height: 30px;
  padding: 0 11px;
  background: var(--bg-panel);
  border: 1px solid var(--border-light);
  color: var(--text-primary);
  border-radius: var(--radius-sm);
  font-size: 12px;
  font-weight: 600;
  cursor: pointer;
  transition: all 0.14s ease;
}

.exp-btn:hover:not(:disabled) {
  border-color: var(--accent);
  color: var(--accent);
  background: var(--bg-hover);
}

.exp-btn:disabled {
  opacity: 0.45;
  cursor: not-allowed;
}

/* ==================== 1.2 三层递进判定路径条 ==================== */
.verdict-pyramid-strip {
  display: flex;
  align-items: stretch;
  gap: 8px;
}

.verdict-layer-card {
  flex: 1;
  background: var(--bg-panel);
  border: 1px solid var(--border);
  border-radius: 8px;
  padding: 9px 12px;
  display: flex;
  flex-direction: column;
  gap: 4px;
}

.verdict-layer-card.vlc-pass {
  background: #F0FDF4;
  border-color: #BBF7D0;
}

.verdict-layer-card.vlc-fail {
  background: #FEF2F2;
  border-color: #FECACA;
}

.verdict-layer-card.vlc-warn {
  background: #FFFBEB;
  border-color: #FDE68A;
}

.verdict-layer-card.vlc-skipped {
  background: #F8FAFC;
  border-color: #E2E8F0;
}

.verdict-layer-card.vlc-running {
  background: #EFF6FF;
  border-color: #BFDBFE;
}

.vlc-top {
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 6px;
}

.vlc-title {
  font-size: 12.5px;
  font-weight: 700;
  color: var(--text-bright);
}

.vlc-detail {
  font-size: 11.5px;
  color: var(--text-secondary);
  line-height: 1.4;
}

.vlc-arrow {
  display: flex;
  align-items: center;
  justify-content: center;
  font-size: 16px;
  font-weight: 700;
  color: var(--text-dim);
  padding: 0 2px;
}

.layer-badge {
  font-size: 11px;
  font-weight: 700;
  padding: 1px 7px;
  border-radius: 10px;
  white-space: nowrap;
}

.layer-badge.lb-pass {
  background: #DCFCE7;
  color: #15803D;
  border: 1px solid #86EFAC;
}

.layer-badge.lb-fail {
  background: #FEE2E2;
  color: #B91C1C;
  border: 1px solid #FCA5A5;
}

.layer-badge.lb-warn {
  background: #FEF3C7;
  color: #B45309;
  border: 1px solid #FCD34D;
}

.layer-badge.lb-skipped {
  background: #E2E8F0;
  color: #475569;
  border: 1px solid #CBD5E1;
}

.layer-badge.lb-running {
  background: #DBEAFE;
  color: #1D4ED8;
  border: 1px solid #93C5FD;
}

/* ==================== 1.3 失败/违约根因置顶提示框 ==================== */
.root-cause-callout {
  border-radius: var(--radius);
  padding: 10px 14px;
  display: flex;
  flex-direction: column;
  gap: 5px;
}

.root-cause-callout.rc-tone-red {
  background: #FEF2F2;
  border: 1px solid #FECACA;
  border-radius: 10px;
}

.root-cause-callout.rc-tone-amber {
  background: #FFFBEB;
  border: 1px solid #FDE68A;
  border-radius: 10px;
}

.rc-callout-hdr {
  display: flex;
  align-items: center;
  gap: 8px;
  font-size: 13px;
  color: var(--text-bright);
}

.rc-callout-badge {
  font-size: 11px;
  font-weight: 700;
  padding: 1px 7px;
  border-radius: 3px;
  background: #FFFFFF;
  border: 1px solid currentColor;
}

.rc-tone-red .rc-callout-badge {
  color: #B91C1C;
}

.rc-tone-amber .rc-callout-badge {
  color: #B45309;
}

.rc-callout-meta {
  display: flex;
  flex-wrap: wrap;
  gap: 16px;
  font-size: 12px;
  color: var(--text-secondary);
}

.rc-callout-meta strong {
  color: var(--text-bright);
}

.rc-callout-detail {
  font-size: 12px;
  font-weight: 500;
  color: var(--text-primary);
}

/* ==================== 1.4 核心定量评估指标对标卡 ==================== */
.metrics-grid {
  display: grid;
  grid-template-columns: repeat(auto-fill, minmax(215px, 1fr));
  gap: 10px;
}

.metric-card {
  background: #FFFFFF;
  border: 1px solid #E2E8F0;
  border-radius: 10px;
  box-shadow: 0 1px 2px rgba(15, 23, 42, 0.025);
  padding: 12px 14px;
  display: flex;
  flex-direction: column;
  gap: 5px;
  min-width: 0;
  transition: border-color 0.15s ease, box-shadow 0.15s ease;
}

.metric-card:hover {
  border-color: #CBD5E1;
  box-shadow: 0 2px 6px rgba(15, 23, 42, 0.045);
}

.metric-card.mc-bench-fail {
  border-color: #FECACA;
  background: #FFFDFD;
}

.metric-card.mc-bench-warn {
  border-color: #FDE68A;
}

.mc-top-row {
  display: flex;
  align-items: flex-start;
  justify-content: space-between;
  gap: 8px;
}

.mc-name {
  font-size: 12.5px;
  color: #475569;
  font-weight: 500;
  line-height: 1.4;
}

.mc-compliance-badge {
  font-size: 11px;
  font-weight: 500;
  padding: 1px 7px;
  border-radius: 5px;
  flex-shrink: 0;
  line-height: 1.45;
}

.mcb-pass {
  background: #F0FDF4;
  color: #15803D;
  border: 1px solid #BBF7D0;
}

.mcb-warn {
  background: #FFFBEB;
  color: #B45309;
  border: 1px solid #FDE68A;
}

.mcb-fail {
  background: #FEF2F2;
  color: #B91C1C;
  border: 1px solid #FECACA;
}

.mcb-neutral {
  background: #F8FAFC;
  color: #64748B;
}

.mc-val-row {
  display: flex;
  align-items: baseline;
  gap: 5px;
  margin-top: 1px;
}

.mc-val {
  font-family: var(--font-mono);
  font-size: 21px;
  font-weight: 700;
  letter-spacing: -0.02em;
  color: #0F172A;
}

.mc-unit {
  font-family: var(--font-mono);
  font-size: 12px;
  font-weight: 500;
  color: #64748B;
}

.mc-bench-row {
  display: flex;
  align-items: center;
}

.mc-bench-pill {
  font-size: 11px;
  color: #64748B;
  font-variant-numeric: tabular-nums;
}

.mc-detail {
  font-size: 11.5px;
  color: #94A3B8;
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: nowrap;
  margin-top: auto;
}

.live-metrics-hint,
.info-banner {
  padding: 8px 12px;
  background: #EFF6FF;
  border: 1px dashed #93C5FD;
  border-radius: var(--radius);
  font-size: 12px;
  color: var(--text-secondary);
}

/* ==================== Panel Cards & Tier 2 Evidence Tabs ==================== */
.panel-card {
  background: var(--bg-panel);
  border: 1px solid var(--border);
  border-radius: var(--radius);
  box-shadow: var(--shadow-sm);
  display: flex;
  flex-direction: column;
}

.evidence-tabs-bar {
  padding: 8px 12px;
  background: var(--bg-secondary);
  border-bottom: 1px solid var(--border);
  display: flex;
  align-items: center;
  justify-content: space-between;
  flex-wrap: wrap;
  gap: 10px;
}

.evidence-tabs-left {
  display: flex;
  align-items: center;
  gap: 10px;
  flex-wrap: wrap;
}

.evidence-tab-list {
  display: inline-flex;
  gap: 4px;
  background: #E2E8F0;
  padding: 3px;
  border-radius: var(--radius);
}

.evidence-tab {
  padding: 5px 12px;
  font-size: 12px;
  font-weight: 600;
  border: none;
  border-radius: var(--radius-sm);
  background: transparent;
  color: var(--text-secondary);
  cursor: pointer;
  display: inline-flex;
  align-items: center;
  gap: 5px;
  transition: all 0.14s ease;
}

.evidence-tab:hover {
  color: var(--text-bright);
}

.evidence-tab.active {
  background: #FFFFFF;
  color: var(--accent);
  box-shadow: var(--shadow-sm);
}

.tab-mini-cnt {
  font-family: var(--font-mono);
  font-size: 10px;
  padding: 0 5px;
  border-radius: 8px;
  background: #E6F0FD;
  color: var(--accent);
}

.evidence-pane {
  display: flex;
  flex-direction: column;
}

.swimlane-pane {
  padding: 10px 12px;
}

.resource-pane {
  padding: 10px 12px;
  gap: 12px;
}

.sec-hdr {
  padding: 9px 12px;
  background: var(--bg-secondary);
  border-bottom: 1px solid var(--border);
  display: flex;
  align-items: center;
  justify-content: space-between;
  flex-wrap: wrap;
  gap: 8px;
  font-size: 13px;
  color: var(--text-bright);
}

.hdr-left {
  display: flex;
  align-items: center;
  gap: 10px;
  flex-wrap: wrap;
}

.evt-chk,
.raw-debug-toggle {
  display: inline-flex;
  align-items: center;
  gap: 5px;
  font-size: 12px;
  font-weight: 500;
  color: var(--text-secondary);
  cursor: pointer;
}

.chart-controls {
  display: flex;
  align-items: center;
  gap: 8px;
  flex-wrap: wrap;
}

.seg-group {
  display: inline-flex;
  border: 1px solid var(--border-light);
  border-radius: var(--radius-sm);
  overflow: hidden;
  background: var(--bg-panel);
}

.seg-btn {
  padding: 4px 10px;
  font-size: 11.5px;
  border: none;
  border-right: 1px solid var(--border);
  background: transparent;
  color: var(--text-secondary);
  cursor: pointer;
}

.seg-btn:last-child {
  border-right: none;
}

.seg-btn:hover {
  color: var(--text-bright);
  background: var(--bg-hover);
}

.seg-btn.active {
  background: var(--accent);
  color: #FFFFFF;
  font-weight: 600;
}

.series-bar {
  padding: 8px 12px;
  border-bottom: 1px solid var(--border);
  background: #F8FAFC;
  display: flex;
  flex-direction: column;
  gap: 7px;
}

.series-quick-bar {
  display: flex;
  align-items: center;
  justify-content: space-between;
  flex-wrap: wrap;
  gap: 8px;
}

.sq-label {
  font-size: 11.5px;
  color: var(--text-secondary);
}

.sq-actions {
  display: inline-flex;
  gap: 6px;
}

.quick-filter-btn {
  padding: 2px 9px;
  font-size: 11.5px;
  font-weight: 600;
  border: 1px solid var(--border-light);
  border-radius: var(--radius-sm);
  background: #FFFFFF;
  color: var(--text-primary);
  cursor: pointer;
}

.quick-filter-btn:hover {
  border-color: var(--accent);
  color: var(--accent);
  background: var(--bg-hover);
}

.series-toggles,
.res-legend-list {
  display: flex;
  align-items: center;
  flex-wrap: wrap;
  gap: 6px;
}

.more-series-toggle-btn {
  padding: 3px 9px;
  font-size: 11px;
  font-weight: 600;
  color: var(--accent);
  background: #EFF6FF;
  border: 1px dashed #93C5FD;
  border-radius: 14px;
  cursor: pointer;
}

.more-series-toggle-btn:hover {
  background: #DBEAFE;
  border-color: var(--accent);
}

.series-chk {
  display: inline-flex;
  align-items: center;
  gap: 5px;
  font-size: 11.5px;
  padding: 3px 9px;
  border: 1px solid var(--border-light);
  border-radius: 14px;
  background: #FFFFFF;
  color: var(--text-secondary);
  cursor: pointer;
}

.series-chk.checked {
  color: var(--text-bright);
  background: #F8FAFC;
  font-weight: 500;
}

.series-chk.derived {
  background: #EFF6FF;
}

.series-swatch {
  width: 8px;
  height: 8px;
  border-radius: 50%;
  flex-shrink: 0;
}

.series-lbl-txt {
  display: inline-flex;
  align-items: center;
  gap: 3px;
}

.unit-hint {
  font-style: normal;
  font-family: var(--font-mono);
  font-size: 10.5px;
  color: var(--accent);
}

.cnt-txt {
  font-size: 10.5px;
  color: var(--text-dim);
}

.axis-pill {
  font-family: var(--font-mono);
  font-size: 10px;
  font-weight: 700;
  padding: 0 5px;
  border-radius: 3px;
}

.axis-pill.ax-left {
  color: #1D4ED8;
  background: #DBEAFE;
}

.axis-pill.ax-right {
  color: #B45309;
  background: #FEF3C7;
}

.chart-box {
  padding: 8px 10px 6px;
  background: #FFFFFF;
}

.curve-svg {
  width: 100%;
  height: 256px;
  display: block;
}

.resource-svg {
  width: 100%;
  height: 226px;
  display: block;
}

@media (max-width: 1180px) {
  .verdict-pyramid-strip {
    flex-wrap: wrap;
  }
  .verdict-layer-card {
    flex: 1 1 220px;
  }
  .vlc-arrow {
    display: none;
  }
  .sum-left {
    min-width: 240px;
  }
}

@media (max-width: 1024px) {
  .cmp-slot-cards {
    grid-template-columns: 1fr;
  }
  .sum-left {
    min-width: 0;
  }
  .sum-right {
    width: 100%;
    flex-direction: row;
    align-items: center;
    justify-content: space-between;
    flex-wrap: wrap;
  }
}

.res-sub-title {
  display: flex;
  align-items: baseline;
  justify-content: space-between;
  flex-wrap: wrap;
  gap: 8px;
  font-size: 13px;
  color: var(--text-bright);
}

.res-sub-hint {
  font-size: 11.5px;
  color: var(--text-dim);
}

.res-chart-block {
  border: 1px solid var(--border);
  border-radius: var(--radius);
  overflow: hidden;
  background: #FFFFFF;
}

.res-chart-hdr {
  padding: 8px 10px;
  background: #F8FAFC;
  border-bottom: 1px solid var(--border);
  display: flex;
  flex-direction: column;
  gap: 7px;
  font-size: 12.5px;
  color: var(--text-bright);
}

.scope-tag {
  font-size: 11px;
  padding: 1px 6px;
  border-radius: 3px;
  background: #EFF6FF;
  color: #1D4ED8;
  border: 1px solid #BFDBFE;
}

/* ==================== Tier 3: Stage-by-Stage Checklist ==================== */
.stage-cards-stack {
  padding: 10px 12px;
  display: flex;
  flex-direction: column;
  gap: 9px;
}

.stage-check-card {
  border: 1px solid #E2E8F0;
  border-radius: 8px;
  overflow: hidden;
  background: #FFFFFF;
}

.stage-check-card.has-failure {
  border-color: #FECACA;
}

.stage-card-hdr {
  width: 100%;
  padding: 9px 12px;
  background: #F8FAFC;
  border: none;
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 10px;
  cursor: pointer;
  text-align: left;
}

.stage-check-card.has-failure .stage-card-hdr {
  background: #FEF2F2;
}

.stage-card-hdr:hover {
  background: var(--bg-hover);
}

.stg-hdr-left {
  display: flex;
  align-items: center;
  gap: 8px;
  flex-wrap: wrap;
}

.stg-chevron {
  font-size: 12px;
  color: var(--text-secondary);
  width: 12px;
}

.stg-status-dot {
  width: 8px;
  height: 8px;
  border-radius: 50%;
}

.stg-status-dot.dot-pass {
  background: #16A34A;
}

.stg-status-dot.dot-fail {
  background: #DC2626;
}

.stg-status-dot.dot-idle {
  background: #94A3B8;
}

.stg-title {
  font-size: 13px;
  color: var(--text-bright);
}

.stg-summary-txt {
  font-size: 12px;
  color: var(--text-secondary);
}

.stg-pill {
  font-size: 11px;
  font-weight: 700;
  padding: 2px 8px;
  border-radius: 10px;
}

.stg-pill.pill-pass {
  background: #DCFCE7;
  color: #15803D;
}

.stg-pill.pill-fail {
  background: #FEE2E2;
  color: #B91C1C;
}

.stg-pill.pill-idle {
  background: #F1F5F9;
  color: #64748B;
}

.stage-card-body {
  border-top: 1px solid var(--border);
  padding: 10px 12px;
  display: flex;
  flex-direction: column;
  gap: 10px;
}

.chk-sub-group {
  display: flex;
  flex-direction: column;
  gap: 6px;
}

.chk-group-title {
  font-size: 11.5px;
  font-weight: 700;
  color: var(--text-secondary);
}

.chk-items-list {
  display: flex;
  flex-direction: column;
  gap: 5px;
}

.chk-row {
  padding: 6px 10px;
  border: 1px solid var(--border);
  border-radius: var(--radius-sm);
  background: #FFFFFF;
  display: flex;
  flex-direction: column;
  gap: 5px;
}

.chk-row.row-failed {
  background: #FEF2F2;
  border-color: #FCA5A5;
}

.chk-row-main {
  display: flex;
  align-items: center;
  gap: 8px;
  flex-wrap: wrap;
  font-size: 12px;
}

.chk-state-badge {
  font-size: 10.5px;
  font-weight: 700;
  padding: 1px 6px;
  border-radius: 3px;
  flex-shrink: 0;
}

.chk-state-badge.st-ok {
  background: #DCFCE7;
  color: #15803D;
}

.chk-state-badge.st-err {
  background: #FEE2E2;
  color: #B91C1C;
}

.chk-time {
  color: var(--text-dim);
  flex-shrink: 0;
}

.chk-node-tag {
  font-size: 11px;
  font-weight: 600;
  padding: 1px 6px;
  border-radius: 3px;
  background: #F1F5F9;
  color: var(--text-primary);
  border: 1px solid var(--border);
  flex-shrink: 0;
}

.chk-expr-human {
  font-weight: 600;
  color: var(--text-bright);
}

.chk-eval-human {
  flex: 1;
  min-width: 160px;
}

.chk-dur {
  color: var(--text-dim);
  margin-left: auto;
}

.chk-raw-box {
  padding: 6px 8px;
  background: #F8FAFC;
  border: 1px dashed var(--border-light);
  border-radius: 4px;
  font-size: 11px;
  color: var(--text-secondary);
  line-height: 1.5;
  word-break: break-all;
}

.chk-empty-row {
  font-size: 12px;
  color: var(--text-dim);
  text-align: center;
  padding: 8px;
}

/* ==================== Cross-Batch Comparison Mode ==================== */
.cmp-header-card {
  background: var(--bg-panel);
  border: 1px solid var(--border);
  border-radius: var(--radius);
  box-shadow: var(--shadow-sm);
  padding: 12px 15px;
  display: flex;
  align-items: center;
  justify-content: space-between;
  flex-wrap: wrap;
  gap: 10px;
}

.cmp-hdr-right {
  display: flex;
  gap: 8px;
}

.aux-btn {
  height: 30px;
  padding: 0 11px;
  font-size: 12px;
  font-weight: 600;
  border: 1px solid var(--border-light);
  border-radius: var(--radius-sm);
  background: #FFFFFF;
  color: var(--text-primary);
  cursor: pointer;
}

.aux-btn:hover:not(:disabled) {
  border-color: var(--accent);
  color: var(--accent);
  background: var(--bg-hover);
}

.aux-btn.primary-outline {
  border-color: var(--accent);
  color: var(--accent);
}

.aux-btn:disabled {
  opacity: 0.45;
  cursor: not-allowed;
}

.cmp-slot-cards {
  display: grid;
  grid-template-columns: 1fr 1fr;
  gap: 10px;
}

.cmp-slot-card {
  background: var(--bg-panel);
  border: 1px solid var(--border);
  border-radius: var(--radius);
  padding: 10px 13px;
  display: flex;
  flex-direction: column;
  gap: 4px;
  box-shadow: var(--shadow-sm);
}

.cmp-slot-card.slot-a {
  border-top: 3px solid #2563EB;
}

.cmp-slot-card.slot-b {
  border-top: 3px solid #7C3AED;
}

.slot-head {
  display: flex;
  align-items: center;
  justify-content: space-between;
}

.slot-title {
  font-size: 13.5px;
  font-weight: 700;
  color: var(--text-bright);
}

.slot-meta {
  font-size: 11.5px;
  color: var(--text-secondary);
}

.slot-empty {
  font-size: 12px;
  color: var(--text-dim);
  padding: 10px 0;
}

.tbl-wrap {
  overflow-x: auto;
}

.rep-table {
  width: 100%;
  border-collapse: collapse;
  font-size: 12px;
}

.rep-table th {
  background: var(--bg-grid-header);
  color: var(--text-bright);
  text-align: left;
  padding: 7px 11px;
  border-bottom: 1px solid var(--border);
  font-weight: 600;
}

.rep-table td {
  padding: 7px 11px;
  border-bottom: 1px solid var(--border);
  vertical-align: top;
}

.rep-table tbody tr:nth-child(even) {
  background: var(--bg-grid-row-alt);
}

.dim-col {
  font-weight: 600;
  color: var(--text-bright);
}

.cmp-layer-sub {
  margin-top: 3px;
  font-size: 11px;
  color: var(--text-secondary);
}

.bench-chip {
  font-size: 11px;
  padding: 1px 6px;
  border-radius: 3px;
  background: #F1F5F9;
  color: var(--text-secondary);
  border: 1px solid var(--border);
}

.delta-better {
  color: #15803D;
  font-weight: 700;
}

.delta-worse {
  color: #B91C1C;
  font-weight: 700;
}

.delta-changed {
  color: #B45309;
  font-weight: 600;
}

.delta-neutral {
  color: var(--text-secondary);
}

.empty-chart,
.empty-tip,
.empty-main {
  padding: 28px;
  text-align: center;
  color: var(--text-dim);
  font-size: 13px;
}

.empty-main {
  flex: 1;
  display: flex;
  align-items: center;
  justify-content: center;
}

.empty-td {
  text-align: center;
  color: var(--text-dim);
  padding: 16px !important;
}

.mono {
  font-family: var(--font-mono);
  font-size: 11.5px;
}

.mode-tag {
  padding: 1px 6px;
  border-radius: 3px;
  background: #EFF6FF;
  color: var(--accent);
  border: 1px solid #BFDBFE;
  font-size: 11px;
  font-weight: 600;
  flex-shrink: 0;
}

.ok-txt {
  color: #15803D;
  font-weight: 500;
}

.ok-sub-txt {
  color: var(--text-secondary);
}

.err-txt {
  color: #B91C1C;
  font-weight: 600;
}

/* ==================== Step 4 UX Upgrades: Batch Search, Filter, Grouping & Remarks ==================== */
.batch-search-row {
  position: relative;
  display: flex;
  align-items: center;
}

.batch-search-input {
  width: 100%;
  height: 28px;
  padding: 0 24px 0 8px;
  font-size: 11.5px;
  color: var(--text-primary);
  background: #FFFFFF;
  border: 1px solid var(--border-light);
  border-radius: var(--radius-sm);
  outline: none;
  transition: border-color 0.15s ease, box-shadow 0.15s ease;
}

.batch-search-input:focus {
  border-color: var(--accent);
  box-shadow: 0 0 0 2px var(--accent-glow);
}

.batch-search-clear {
  position: absolute;
  right: 4px;
  width: 18px;
  height: 18px;
  border: none;
  border-radius: 50%;
  background: #E2E8F0;
  color: #475569;
  font-size: 12px;
  line-height: 1;
  cursor: pointer;
  display: inline-flex;
  align-items: center;
  justify-content: center;
}

.batch-search-clear:hover {
  background: #CBD5E1;
  color: var(--text-bright);
}

.batch-subfilter-row {
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 5px;
}

.verdict-filter-pills {
  display: inline-flex;
  gap: 3px;
  flex: 1;
}

.vf-pill {
  padding: 2px 7px;
  font-size: 11px;
  font-weight: 600;
  border: 1px solid var(--border);
  border-radius: 10px;
  background: var(--bg-secondary);
  color: var(--text-secondary);
  cursor: pointer;
  transition: all 0.14s ease;
}

.vf-pill:hover {
  border-color: var(--accent);
  color: var(--accent);
}

.vf-pill.active {
  background: #E6F0FD;
  border-color: #93C5FD;
  color: var(--accent);
}

.group-toggle-btn {
  padding: 2px 7px;
  font-size: 11px;
  font-weight: 600;
  border: 1px solid var(--border-light);
  border-radius: var(--radius-sm);
  background: #FFFFFF;
  color: var(--text-secondary);
  cursor: pointer;
  white-space: nowrap;
  transition: all 0.14s ease;
}

.group-toggle-btn:hover {
  border-color: var(--accent);
  color: var(--accent);
}

.group-toggle-btn.active {
  background: var(--accent);
  border-color: var(--accent);
  color: #FFFFFF;
}

.case-group-hdr {
  width: 100%;
  padding: 6px 8px;
  border: 1px solid var(--border);
  border-radius: var(--radius-sm);
  background: #F1F5F9;
  color: var(--text-bright);
  font-size: 11.5px;
  font-weight: 700;
  cursor: pointer;
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 6px;
  text-align: left;
}

.case-group-hdr:hover {
  background: #E2E8F0;
}

.cg-left {
  display: flex;
  align-items: center;
  gap: 5px;
  min-width: 0;
  flex: 1;
}

.cg-chevron {
  font-size: 11px;
  color: var(--text-secondary);
  flex-shrink: 0;
}

.cg-title {
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: nowrap;
}

.group-pass-pill {
  font-family: var(--font-mono);
  font-size: 10px;
  font-weight: 700;
  padding: 1px 6px;
  border-radius: 9px;
  flex-shrink: 0;
}

.group-pass-pill.gp-all {
  background: #DCFCE7;
  color: #15803D;
  border: 1px solid #86EFAC;
}

.group-pass-pill.gp-partial {
  background: #EFF6FF;
  color: #1D4ED8;
  border: 1px solid #BFDBFE;
}

.run-card.in-group {
  margin-left: 8px;
  border-left: 2px solid #93C5FD;
}

.rc-note-row {
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 6px;
  margin: 3px 0 4px;
}

.batch-note-pill {
  display: inline-flex;
  align-items: center;
  gap: 3px;
  padding: 1px 7px;
  font-size: 10.5px;
  font-weight: 700;
  color: #3730A3;
  background: #EEF2FF;
  border: 1px solid #C7D2FE;
  border-radius: 10px;
  cursor: pointer;
  max-width: 175px;
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: nowrap;
}

.batch-note-pill:hover {
  background: #E0E7FF;
  border-color: #818CF8;
}

.hdr-note-pill {
  max-width: 260px;
  font-size: 11.5px;
  padding: 2px 9px;
}

.add-note-mini-btn,
.hdr-add-note-btn {
  padding: 1px 6px;
  font-size: 10.5px;
  font-weight: 600;
  color: var(--text-dim);
  background: #F8FAFC;
  border: 1px dashed var(--border-light);
  border-radius: 9px;
  cursor: pointer;
}

.hdr-add-note-btn {
  font-size: 11.5px;
  padding: 2px 9px;
  color: var(--accent);
  border-color: #93C5FD;
  background: #EFF6FF;
}

.add-note-mini-btn:hover,
.hdr-add-note-btn:hover {
  color: var(--accent);
  border-color: var(--accent);
  background: #EFF6FF;
}

.rc-id-short {
  font-size: 10px;
  color: var(--text-dim);
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: nowrap;
  max-width: 120px;
}

.note-inline-box {
  display: flex;
  align-items: center;
  gap: 4px;
  width: 100%;
}

.note-inline-input {
  flex: 1;
  min-width: 0;
  height: 24px;
  padding: 0 6px;
  font-size: 11px;
  color: var(--text-bright);
  background: #FFFFFF;
  border: 1px solid var(--accent);
  border-radius: 3px;
  outline: none;
}

.note-inline-input.hdr-input {
  height: 28px;
  font-size: 12px;
  max-width: 340px;
}

.note-act-btn {
  height: 24px;
  padding: 0 7px;
  font-size: 11px;
  font-weight: 600;
  border: 1px solid var(--border-light);
  border-radius: 3px;
  background: #FFFFFF;
  color: var(--text-secondary);
  cursor: pointer;
  flex-shrink: 0;
}

.note-act-btn.save {
  background: var(--accent);
  border-color: var(--accent);
  color: #FFFFFF;
}

.note-act-btn.clear {
  color: #B91C1C;
  border-color: #FCA5A5;
  background: #FEF2F2;
}

.hdr-note-editor {
  padding: 8px 10px;
  background: #F8FAFC;
  border: 1px solid #BFDBFE;
  border-radius: var(--radius-sm);
  display: flex;
  flex-direction: column;
  gap: 6px;
}

.hdr-note-input-row {
  display: flex;
  align-items: center;
  gap: 6px;
  flex-wrap: wrap;
}

.hdr-note-presets {
  display: flex;
  align-items: center;
  gap: 5px;
  flex-wrap: wrap;
}

.preset-hint {
  font-size: 11px;
  color: var(--text-dim);
}

.preset-chip {
  padding: 1px 8px;
  font-size: 11px;
  color: #3730A3;
  background: #EEF2FF;
  border: 1px solid #C7D2FE;
  border-radius: 10px;
  cursor: pointer;
}

.preset-chip:hover {
  background: #E0E7FF;
}

.slot-title-row {
  display: flex;
  align-items: center;
  gap: 8px;
  flex-wrap: wrap;
}

/* ==================== Tier 1 Configurable Reference Baseline Toolbar & Popover ==================== */
.baseline-toolbar-row {
  display: flex;
  align-items: center;
  justify-content: space-between;
  flex-wrap: wrap;
  gap: 8px;
  padding: 6px 11px;
  background: var(--bg-panel);
  border: 1px solid var(--border);
  border-radius: var(--radius);
  box-shadow: var(--shadow-sm);
}

.bl-summary-left {
  display: flex;
  align-items: center;
  gap: 6px;
  flex-wrap: wrap;
  font-size: 12px;
}

.bl-summary-title {
  font-weight: 700;
  color: var(--text-secondary);
}

.bl-summary-chip {
  font-size: 11.5px;
  padding: 2px 8px;
  border-radius: 4px;
}

.bl-summary-chip.enabled {
  background: #EFF6FF;
  color: #1D4ED8;
  border: 1px solid #BFDBFE;
}

.bl-summary-chip.disabled {
  background: #F1F5F9;
  color: #475569;
  border: 1px solid #CBD5E1;
}

.bl-popover-anchor {
  position: relative;
}

.baseline-cfg-btn {
  height: 27px;
  padding: 0 10px;
  font-size: 12px;
  font-weight: 600;
  color: var(--text-primary);
  background: #FFFFFF;
  border: 1px solid var(--border-light);
  border-radius: var(--radius-sm);
  cursor: pointer;
  transition: all 0.14s ease;
}

.baseline-cfg-btn:hover,
.baseline-cfg-btn.active {
  border-color: var(--accent);
  color: var(--accent);
  background: #EFF6FF;
}

.baseline-popover {
  position: absolute;
  top: calc(100% + 6px);
  right: 0;
  width: 356px;
  padding: 12px 14px;
  background: #FFFFFF;
  border: 1px solid var(--border-light);
  border-radius: var(--radius);
  box-shadow: var(--shadow-lg);
  z-index: var(--z-popover, 220);
  display: flex;
  flex-direction: column;
  gap: 9px;
}

.bl-pop-hdr {
  display: flex;
  align-items: center;
  justify-content: space-between;
  font-size: 13px;
  color: var(--text-bright);
}

.bl-pop-close {
  border: none;
  background: transparent;
  font-size: 16px;
  color: var(--text-dim);
  cursor: pointer;
  line-height: 1;
}

.bl-pop-close:hover {
  color: var(--text-bright);
}

.bl-pop-note {
  font-size: 11px;
  line-height: 1.45;
  color: var(--text-secondary);
  background: #F8FAFC;
  border: 1px solid var(--border);
  border-radius: 4px;
  padding: 5px 8px;
}

.bl-toggle-row {
  display: inline-flex;
  align-items: center;
  gap: 6px;
  font-size: 12px;
  font-weight: 600;
  color: var(--text-bright);
  cursor: pointer;
}

.bl-fields-grid {
  display: grid;
  grid-template-columns: 1fr 1fr;
  gap: 8px;
}

.bl-fields-grid.muted {
  opacity: 0.5;
}

.bl-field {
  display: flex;
  flex-direction: column;
  gap: 3px;
  font-size: 11.5px;
  color: var(--text-secondary);
}

.bl-field-wide {
  grid-column: span 2;
}

.bl-field input {
  height: 28px;
  padding: 0 8px;
  font-family: var(--font-mono);
  font-size: 12px;
  color: var(--text-bright);
  background: #FFFFFF;
  border: 1px solid var(--border-light);
  border-radius: var(--radius-sm);
  outline: none;
}

.bl-field input:focus {
  border-color: var(--accent);
}

.bl-pop-actions {
  display: flex;
  justify-content: flex-end;
  gap: 7px;
  padding-top: 4px;
  border-top: 1px solid var(--border);
}

/* ==================== Tier 2 Interactive Crosshair, Drag-Zoom & PNG Export ==================== */
.chart-exp-btn {
  height: 26px;
  padding: 0 10px;
  font-size: 11.5px;
  font-weight: 600;
  color: var(--accent);
  background: #FFFFFF;
  border: 1px solid #93C5FD;
  border-radius: var(--radius-sm);
  cursor: pointer;
  transition: all 0.14s ease;
}

.chart-exp-btn:hover:not(:disabled) {
  background: var(--accent);
  border-color: var(--accent);
  color: #FFFFFF;
}

.chart-exp-btn:disabled {
  opacity: 0.45;
  cursor: not-allowed;
}

.zoom-reset-btn {
  padding: 2px 9px;
  font-size: 11.5px;
  font-weight: 700;
  color: #1D4ED8;
  background: #DBEAFE;
  border: 1px solid #60A5FA;
  border-radius: var(--radius-sm);
  cursor: pointer;
}

.zoom-reset-btn:hover {
  background: #BFDBFE;
}

.curve-interact-hint {
  font-size: 11px;
  color: var(--text-dim);
  display: inline-flex;
  align-items: center;
}

.svg-stage-wrap {
  position: relative;
  width: 100%;
  user-select: none;
}

.svg-stage-wrap .curve-svg {
  cursor: crosshair;
}

.curve-crosshair-card {
  position: absolute;
  z-index: 25;
  min-width: 210px;
  max-width: 310px;
  padding: 7px 10px;
  background: rgba(255, 255, 255, 0.96);
  border: 1px solid #CBD5E1;
  border-radius: var(--radius-sm);
  box-shadow: var(--shadow-md);
  pointer-events: none;
  display: flex;
  flex-direction: column;
  gap: 5px;
}

.ch-card-hdr {
  display: flex;
  align-items: center;
  justify-content: space-between;
  padding-bottom: 4px;
  border-bottom: 1px solid #E2E8F0;
  font-size: 11.5px;
  color: var(--text-bright);
}

.ch-card-hdr span {
  font-size: 10.5px;
  color: var(--text-dim);
}

.ch-card-list {
  display: flex;
  flex-direction: column;
  gap: 3px;
}

.ch-row {
  display: flex;
  align-items: center;
  gap: 6px;
  font-size: 11px;
}

.ch-dot {
  width: 7px;
  height: 7px;
  border-radius: 50%;
  flex-shrink: 0;
}

.ch-name {
  flex: 1;
  color: var(--text-secondary);
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: nowrap;
}

.ch-val {
  color: var(--text-bright);
  flex-shrink: 0;
}

/* ==================== Temporal Benchmark Badges Strip ==================== */
.temporal-bench-strip {
  display: flex;
  flex-wrap: wrap;
  gap: 6px;
  padding-top: 4px;
}

.tb-badge {
  display: inline-flex;
  align-items: center;
  gap: 5px;
  padding: 2px 8px;
  border-radius: 4px;
  font-size: 11px;
  border: 1px solid var(--border);
  background: #F8FAFC;
  color: var(--text-secondary);
}

.tb-badge .tb-lbl {
  font-weight: 600;
}

.tb-badge .tb-val {
  font-size: 11px;
  font-weight: 700;
  color: var(--text-bright);
}

.tb-badge.tb-info {
  background: #EFF6FF;
  border-color: #BFDBFE;
  color: #1E40AF;
}

.tb-badge.tb-info .tb-val {
  color: #1D4ED8;
}

.tb-badge.tb-pass {
  background: #F0FDF4;
  border-color: #BBF7D0;
  color: #166534;
}

.tb-badge.tb-pass .tb-val {
  color: #15803D;
}

.tb-badge.tb-adjust {
  background: #EEF2FF;
  border-color: #C7D2FE;
  color: #3730A3;
}

.tb-badge.tb-adjust .tb-val {
  color: #312E81;
}

.tb-badge.tb-warn {
  background: #FFFBEB;
  border-color: #FCD34D;
  color: #92400E;
}

.tb-badge.tb-warn .tb-val {
  color: #B45309;
}

/* ==================== 6-State Test Item Outcomes & [Δt_min, Δt_max] Table ==================== */
.outcomes-summary-chips {
  display: flex;
  align-items: center;
  flex-wrap: wrap;
  gap: 6px;
}

.os-chip {
  font-size: 11px;
  font-weight: 600;
  padding: 2px 8px;
  border-radius: 10px;
  background: #F1F5F9;
  color: #475569;
  border: 1px solid #CBD5E1;
}

.os-chip.os-exec {
  background: #EFF6FF;
  color: #1D4ED8;
  border-color: #BFDBFE;
}

.os-chip.os-adjust {
  background: #EEF2FF;
  color: #3730A3;
  border-color: #C7D2FE;
}

.os-chip.os-pass {
  background: #DCFCE7;
  color: #15803D;
  border-color: #86EFAC;
}

.os-chip.os-warn {
  background: #FEF3C7;
  color: #B45309;
  border-color: #FCD34D;
}

.os-chip.os-snap {
  background: #F5F3FF;
  color: #6D28D9;
  border-color: #DDD6FE;
}

.outcomes-table td {
  vertical-align: middle;
}

.io-name-cell {
  display: flex;
  flex-direction: column;
  gap: 3px;
}

.io-id-line {
  display: flex;
  align-items: center;
  gap: 6px;
  flex-wrap: wrap;
}

.io-id-code {
  font-weight: 700;
  color: var(--accent);
  font-size: 11px;
}

.io-opt-tag {
  font-size: 10px;
  font-weight: 700;
  padding: 0 5px;
  border-radius: 3px;
}

.io-opt-tag.is-opt {
  background: #FEF3C7;
  color: #B45309;
  border: 1px solid #FDE68A;
}

.io-opt-tag.is-req {
  background: #F1F5F9;
  color: #475569;
  border: 1px solid #CBD5E1;
}

.io-title-txt {
  font-size: 12px;
  font-weight: 600;
  color: var(--text-bright);
  line-height: 1.35;
}

.exec-status-badge {
  display: inline-flex;
  align-items: center;
  padding: 2px 8px;
  border-radius: 4px;
  font-size: 11px;
  font-weight: 700;
  white-space: nowrap;
}

.exec-status-badge.es-pass {
  background: #DCFCE7;
  color: #15803D;
  border: 1px solid #86EFAC;
}

.exec-status-badge.es-adjust {
  background: #EEF2FF;
  color: #3730A3;
  border: 1px solid #C7D2FE;
}

.exec-status-badge.es-warn {
  background: #FEF3C7;
  color: #B45309;
  border: 1px solid #FCD34D;
}

.exec-status-badge.es-sys {
  background: #FFEDD5;
  color: #C2410C;
  border: 1px solid #FDBA74;
}

.exec-status-badge.es-neutral {
  background: #F1F5F9;
  color: #475569;
  border: 1px solid #CBD5E1;
}

.bool-layer-pill {
  display: inline-flex;
  align-items: center;
  padding: 2px 7px;
  border-radius: 4px;
  font-size: 11px;
  font-weight: 700;
  white-space: nowrap;
}

.bool-layer-pill.bl-ok {
  background: #F0FDF4;
  color: #15803D;
  border: 1px solid #BBF7D0;
}

.bool-layer-pill.bl-fail {
  background: #FEF2F2;
  color: #B91C1C;
  border: 1px solid #FECACA;
}

.bool-layer-pill.bl-skip {
  background: #F8FAFC;
  color: #64748B;
  border: 1px solid #E2E8F0;
}

.func-cell-stack {
  display: flex;
  flex-direction: column;
  align-items: flex-start;
  gap: 3px;
}

.late-rec-mini {
  font-size: 10px;
  font-weight: 700;
  padding: 0 5px;
  border-radius: 3px;
  background: #FEF3C7;
  color: #B45309;
  border: 1px solid #FDE68A;
}

.interval-compare-cell {
  display: flex;
  flex-direction: column;
  gap: 4px;
  min-width: 215px;
}

.ic-top-text {
  display: flex;
  align-items: baseline;
  justify-content: space-between;
  gap: 6px;
  font-size: 11px;
}

.ic-bounds {
  color: var(--text-bright);
  font-weight: 700;
}

.ic-vs {
  color: var(--text-secondary);
  font-size: 10.5px;
}

.ic-bar-track {
  position: relative;
  width: 100%;
  height: 9px;
  border-radius: 999px;
  background: #F1F5F9;
  border: 1px solid #CBD5E1;
  overflow: hidden;
}

.ic-bar-range {
  position: absolute;
  top: 0;
  bottom: 0;
  border-radius: 999px;
  min-width: 4px;
}

.ic-bar-range.ic-tone-pass {
  background: linear-gradient(90deg, #4ADE80 0%, #16A34A 100%);
}

.ic-bar-range.ic-tone-straddle {
  background: repeating-linear-gradient(
    -45deg,
    #F59E0B,
    #F59E0B 4px,
    #FDE68A 4px,
    #FDE68A 8px
  );
}

.ic-bar-range.ic-tone-fail {
  background: linear-gradient(90deg, #F87171 0%, #DC2626 100%);
}

.ic-obs-tick {
  position: absolute;
  top: 1px;
  bottom: 1px;
  width: 2px;
  margin-left: -1px;
  background: #0F172A;
  border-radius: 1px;
}

.ic-deadline-marker {
  position: absolute;
  top: 0;
  bottom: 0;
  width: 2px;
  margin-left: -1px;
  background: #1D4ED8;
  box-shadow: 0 0 0 1px rgba(255, 255, 255, 0.85);
}

.ic-sub-text {
  font-size: 10px;
  color: var(--text-dim);
}

.interval-empty-text {
  font-size: 11px;
  color: var(--text-dim);
}

.timing-outcome-badge {
  display: inline-flex;
  align-items: center;
  padding: 2px 8px;
  border-radius: 10px;
  font-size: 11px;
  font-weight: 700;
  white-space: nowrap;
}

.timing-outcome-badge.to-pass {
  background: #DCFCE7;
  color: #15803D;
  border: 1px solid #86EFAC;
}

.timing-outcome-badge.to-late {
  background: #FEF3C7;
  color: #B45309;
  border: 1px solid #FCD34D;
}

.timing-outcome-badge.to-fail {
  background: #FEE2E2;
  color: #B91C1C;
  border: 1px solid #FCA5A5;
}

.timing-outcome-badge.to-warn {
  background: #FFFBEB;
  color: #92400E;
  border: 1px solid #FDE68A;
}

.timing-outcome-badge.to-neutral {
  background: #F1F5F9;
  color: #475569;
  border: 1px solid #CBD5E1;
}

.io-detail-cell {
  font-size: 11.5px;
  color: var(--text-secondary);
  line-height: 1.45;
}
</style>

<style scoped>
.reports-view {
  background: #FFFFFF !important;
}
.runs-sidebar {
  background: #F8FAFC !important;
}
.side-hdr {
  background: transparent !important;
  height: 42px !important;
}
.batch-filter-bar {
  background: transparent !important;
}
.batch-seg {
  background: #EEF2F6 !important;
  border: none !important;
  padding: 2px !important;
  border-radius: 6px !important;
}
.batch-seg-btn {
  border: none !important;
  border-radius: 4px !important;
  font-weight: 500 !important;
}
.batch-seg-btn.active {
  background: #FFFFFF !important;
  color: #0F172A !important;
  font-weight: 600 !important;
  box-shadow: 0 1px 2px rgba(15, 23, 42, 0.05) !important;
}
.cnt-pill {
  background: transparent !important;
  color: #64748B !important;
  padding: 0 2px !important;
}

/* Calm Run Cards without bright green boxes on every row */
.run-card {
  background: #FFFFFF !important;
  border-color: #E2E8F0 !important;
  box-shadow: none !important;
  padding: 8px 10px !important;
}
.run-card.active {
  border-color: #1D6FE2 !important;
  background: #FFFFFF !important;
  box-shadow: 0 0 0 1px #1D6FE2 !important;
}
.rc-verdict {
  background: transparent !important;
  border: none !important;
  padding: 0 !important;
  font-size: 11.5px !important;
  font-weight: 500 !important;
  display: inline-flex;
  align-items: center;
  gap: 4px;
}
.rc-verdict::before {
  content: '';
  width: 6px;
  height: 6px;
  border-radius: 50%;
  background: #94A3B8;
}
.rc-verdict.tone-pass { color: #15803D !important; }
.rc-verdict.tone-pass::before { background: #16A34A; }
.rc-verdict.tone-fail { color: #B91C1C !important; }
.rc-verdict.tone-fail::before { background: #DC2626; }
.rc-verdict.tone-warn,
.rc-verdict.tone-late { color: #B45309 !important; }
.rc-verdict.tone-warn::before,
.rc-verdict.tone-late::before { background: #D97706; }

/* Flat clean report main area without stacked card boxes */
.report-main {
  background: #FFFFFF !important;
  padding: 16px 20px !important;
  gap: 14px !important;
}
.panel-card {
  border: 1px solid #E2E8F0 !important;
  box-shadow: none !important;
  border-radius: 8px !important;
}

/* Transform the 3 big green boxes into a sleek, compact, neutral horizontal check bar! */
.verdict-pyramid-strip {
  margin-top: 10px !important;
  padding: 8px 12px !important;
  background: #F8FAFC !important;
  border: 1px solid #E2E8F0 !important;
  border-radius: 6px !important;
  gap: 12px !important;
  align-items: center !important;
}
.verdict-layer-card {
  background: transparent !important;
  border: none !important;
  box-shadow: none !important;
  padding: 0 !important;
  display: flex !important;
  flex-direction: row !important;
  align-items: center !important;
  gap: 8px !important;
  flex: 1 1 0 !important;
}
.vlc-top {
  margin-bottom: 0 !important;
  gap: 6px !important;
  flex-shrink: 0;
}
.vlc-title {
  font-size: 12px !important;
  font-weight: 600 !important;
  color: #0F172A !important;
  white-space: nowrap;
}
.layer-badge {
  padding: 1px 6px !important;
  border-radius: 4px !important;
  font-size: 11px !important;
  font-weight: 500 !important;
  background: #FFFFFF !important;
  border: 1px solid #E2E8F0 !important;
}
.layer-badge.lb-pass {
  color: #15803D !important;
  border-color: #BBF7D0 !important;
  background: #F0FDF4 !important;
}
.layer-badge.lb-fail {
  color: #B91C1C !important;
  border-color: #FECACA !important;
  background: #FEF2F2 !important;
}
.layer-badge.lb-warn {
  color: #B45309 !important;
  border-color: #FDE68A !important;
  background: #FFFBEB !important;
}
.vlc-detail {
  font-size: 11.5px !important;
  color: #64748B !important;
  white-space: nowrap;
  overflow: hidden;
  text-overflow: ellipsis;
}
.vlc-arrow {
  color: #CBD5E1 !important;
  font-size: 12px !important;
}

/* Calm KPI strip without pill borders */
.kpi-chip {
  background: transparent !important;
  border: none !important;
  padding: 0 10px 0 0 !important;
  border-right: 1px solid #E2E8F0 !important;
  border-radius: 0 !important;
}
.kpi-chip:last-child {
  border-right: none !important;
}

/* Calm Curve Legend Chips without colored pill outlines */
.series-pill,
.curve-series-chip {
  background: #F8FAFC !important;
  border-color: #E2E8F0 !important;
  box-shadow: none !important;
}
.axis-pill {
  background: #F1F5F9 !important;
  color: #475569 !important;
  border: none !important;
  font-weight: 500 !important;
}
</style>

<style scoped>
.hero-header-card {
  border: 1px solid #E2E8F0 !important;
}
.evidence-tab.active {
  color: #1D4ED8 !important;
  background: #FFFFFF !important;
  box-shadow: 0 1px 2px rgba(15, 23, 42, 0.08) !important;
}
.add-note-mini-btn,
.hdr-add-note-btn {
  background: #F8FAFC !important;
  border-color: #E2E8F0 !important;
  color: #64748B !important;
}

/* === V3 Visual Polish === */
.report-main {
  padding: 16px 20px;
  gap: 14px;
}
.panel-card,
.hero-header-card {
  border-radius: 10px;
  border-color: var(--border, #E2E8F0);
  box-shadow: var(--shadow-xs);
}
.verdict-layer-card {
  border-radius: 8px;
  padding: 10px 14px;
}
.kpi-chip {
  border-radius: 8px;
  padding: 6px 12px;
  font-variant-numeric: tabular-nums;
}
</style>
