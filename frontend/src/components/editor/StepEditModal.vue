<template>
  <Teleport to="body">
    <div
      class="modal-mask"
      v-if="visible"
      role="dialog"
      aria-modal="true"
      aria-labelledby="step-edit-modal-title"
      @click.self="$emit('close')"
    >
      <div class="step-modal" ref="modalCardRef" tabindex="-1">
        <div class="modal-hdr">
          <h3 id="step-edit-modal-title">{{ modalTitle }}</h3>
          <button type="button" class="close-x" @click="$emit('close')" aria-label="关闭步骤编辑弹窗" title="关闭 (Esc)">✕</button>
        </div>

        <div class="modal-body">
          <!-- Multi-Host Batch Task Scope Selector -->
          <div class="tw-section" v-if="isExpandedMultiHostBranch">
            <div class="form-grid-2">
              <div class="form-row">
                <label for="step-modal-batch-mode">多目标主机任务编辑方式 (组 {{ targetNode?.parent_parallel_id }})</label>
                <select id="step-modal-batch-mode" v-model="form.batchEditMode">
                  <option value="batch_sync">同步更新同组全部主机实例</option>
                  <option value="split_parallel">拆分为独立并行任务并仅修改当前主机</option>
                </select>
              </div>
              <div class="form-row" v-if="form.batchEditMode === 'batch_sync'">
                <label for="step-modal-batch-sync">同步启动偏差上限 sync &lt;= (ms，0 为不限制)</label>
                <input
                  id="step-modal-batch-sync"
                  type="number"
                  min="0"
                  step="50"
                  v-model.number="form.batchSyncToleranceMs"
                />
              </div>
            </div>
          </div>

          <!-- Row 1: Step ID & Stage -->
          <div class="form-grid-2">
            <div class="form-row">
              <label for="step-modal-id">步骤 / 节点唯一标识 (ID)</label>
              <input
                id="step-modal-id"
                ref="stepIdInputRef"
                v-model.trim="form.stepId"
                :disabled="isExpandedMultiHostBranch && form.batchEditMode === 'batch_sync'"
                placeholder="例如 S1, E2, IF_1"
              />
            </div>
            <div class="form-row">
              <label for="step-modal-stage">所属测试阶段</label>
              <select id="step-modal-stage" v-model="form.stage" :disabled="isLockedBranchStage">
                <option v-for="stg in effectiveStageOptions" :key="stg" :value="stg">{{ stg }}</option>
              </select>
            </div>
          </div>

          <!-- Branch placement selector when inserting right after a Condition diamond -->
          <div class="form-row" v-if="mode === 'insert_after' && targetNode?.kind === 'condition'">
            <label for="step-modal-branch">条件分支插入位置 (相对 {{ targetNode.id }})</label>
            <select id="step-modal-branch" v-model="form.branchPlacement">
              <option value="then">插入到【满足 (真分支)】内部</option>
              <option value="else">插入到【不满足 (假分支)】内部</option>
              <option value="main">插入到【该条件汇合点】之后的主干</option>
            </select>
          </div>

          <!-- Row 2: Step Type & Target Node -->
          <div class="form-grid-2">
            <div class="form-row">
              <label for="step-modal-kind">流程节点类型</label>
              <select id="step-modal-kind" v-model="form.actionKind" @change="onActionKindChange">
                <option value="call">节点任务指令 (task / exec)</option>
                <option value="fault">注入进程/网络故障 (task / exec)</option>
                <option value="assert">断言检查 (assert)</option>
                <option value="retrieve">读取状态赋值给角色 (retrieve)</option>
                <option value="condition">跨节点条件分支 (if / else)</option>
                <option value="wait">固定延时等待 (wait)</option>
                <option value="wait_until">条件等待直到 (wait ... timeout)</option>
                <option v-if="showNativeStatementOption" value="drms">原生资源控制语句</option>
              </select>
            </div>

            <div class="form-row" v-if="form.actionKind !== 'condition'">
              <label for="step-modal-node">目标受控节点</label>
              <select
                id="step-modal-node"
                v-model="form.nodeName"
                :disabled="isExpandedMultiHostBranch && form.batchEditMode === 'batch_sync'"
              >
                <option v-for="n in mergedNodeOptions" :key="n" :value="n">{{ n }}</option>
              </select>
            </div>
            <div class="form-row" v-else>
              <label for="step-modal-cond-node">条件主观测节点 (按路径自动识别)</label>
              <input id="step-modal-cond-node" :value="inferredConditionNode" readonly class="readonly-inp" />
            </div>
          </div>

          <!-- Resource Path Input with Searchable Suggestions Dropdown -->
          <div
            class="form-row path-field-wrap"
            v-if="['call', 'fault', 'wait_until', 'retrieve'].includes(form.actionKind) || (form.actionKind === 'assert' && !form.useCompoundExpr)"
          >
            <div class="lbl-bar">
              <label for="step-modal-path">目标资源路径</label>
              <button
                v-if="selectedTreePath"
                type="button"
                class="link-btn"
                @click="applyPath(selectedTreePath)"
              >
                填入资源树当前选中路径
              </button>
            </div>
            <div class="path-combo">
              <input
                id="step-modal-path"
                v-model="form.path"
                placeholder="/root/<节点名>/<资源路径>"
                @focus="showPathDropdown = true"
                @input="showPathDropdown = true"
                @blur="hidePathDropdownSoon"
              />
            <div class="path-dropdown" v-if="showPathDropdown && filteredSuggestions.length > 0">
              <div
                v-for="item in filteredSuggestions"
                :key="item.path"
                class="pd-item"
                @mousedown.prevent="applySuggestionItem(item)"
              >
                <span class="pd-tag" :class="item.resourceType">{{ badgeLabel(item.resourceType) }}</span>
                <span class="pd-path">{{ item.path }}</span>
                <span class="pd-desc">{{ sanitizeDisplayText(item.detail) }}</span>
              </div>
            </div>
          </div>
        </div>

        <!-- Command / Fault JSON Arguments -->
        <div class="form-row" v-if="form.actionKind === 'call' || form.actionKind === 'fault'">
          <div class="lbl-bar">
            <label>
              调用参数 JSON
              <em v-if="form.actionKind === 'fault'" class="safe-tip">(故障 duration_ms 须处于 500 ~ 300000 之间)</em>
            </label>
            <button
              v-if="matchedCommandSpec"
              type="button"
              class="link-btn"
              @click="fillDefaultCommandParams"
            >
              按命令参数定义生成模板
            </button>
          </div>
          <textarea
            v-model="form.argsJson"
            class="json-area"
            rows="3"
            spellcheck="false"
            placeholder='{ "duration_ms": 4000 }'
          ></textarea>
        </div>

        <!-- Native Control Statement -->
        <div class="form-row" v-if="form.actionKind === 'drms'">
          <label>原生资源操作语句 (保存时自动执行语法校验)</label>
          <textarea
            v-model="form.drmsStatement"
            class="json-area"
            rows="2"
            spellcheck="false"
            :placeholder="nativeStatementPlaceholder"
          ></textarea>
        </div>

        <!-- Retrieve Role Assignment Variable -->
        <div class="form-row" v-if="form.actionKind === 'retrieve'">
          <label>接收读取结果的角色 / 变量标识符</label>
          <input v-model.trim="form.retrieveVar" placeholder="例如 ACTIVE_SOUTH" />
        </div>

        <!-- Wait Fixed Duration -->
        <div class="form-row" v-if="form.actionKind === 'wait'">
          <label>等待时长 (ms)</label>
          <input type="number" min="10" step="100" v-model.number="form.waitMs" />
        </div>

        <!-- Wait Until Condition -->
        <template v-if="form.actionKind === 'wait_until'">
          <div class="form-grid-2">
            <div class="form-row">
              <label>目标期望值</label>
              <div class="inline-pair">
                <select v-model="form.op" class="op-sel">
                  <option value="==">==</option>
                  <option value="!=">!=</option>
                  <option value=">=">&gt;=</option>
                  <option value="<=">&lt;=</option>
                  <option value=">">&gt;</option>
                  <option value="<">&lt;</option>
                  <option value="contains">包含</option>
                </select>
                <input v-model="form.expected" placeholder='1 或 "running"' />
              </div>
            </div>
            <div class="form-row">
              <label>等待超时上限 (ms)</label>
              <input type="number" min="100" step="500" v-model.number="form.timeoutMs" />
            </div>
          </div>
        </template>

        <!-- Assertion Configuration -->
        <template v-if="form.actionKind === 'assert'">
          <div class="lbl-bar">
            <label class="chk-inline">
              <input type="checkbox" v-model="form.useCompoundExpr" />
              <span>使用复合逻辑表达式 (支持 && / || / 括号组合)</span>
            </label>
          </div>

          <div class="form-row" v-if="form.useCompoundExpr">
            <label>复合断言条件表达式</label>
            <input
              v-model="form.conditionExpr"
              placeholder="/root/<节点A>/<属性> == 1 && /root/<节点B>/<属性> == 1"
            />
          </div>

          <template v-else>
            <div class="form-row" v-if="form.op !== 'abs_diff_le'">
              <label>目标期望值</label>
              <div class="inline-pair">
                <select v-model="form.op" class="op-sel-wide">
                  <option value="==">== (等于)</option>
                  <option value="!=">!= (不等于)</option>
                  <option value=">=">&gt;= (大于等于)</option>
                  <option value="<=">&lt;= (小于等于)</option>
                  <option value=">">&gt; (大于)</option>
                  <option value="<">&lt; (小于)</option>
                  <option value="contains">包含指定子串</option>
                  <option value="abs_diff_le">误差&lt;= (跨节点真值误差比对)</option>
                </select>
                <input v-model="form.expected" placeholder='1, true, "running" 或 ${参数}' />
              </div>
            </div>

            <div class="form-grid-2" v-else>
              <div class="form-row">
                <label>允许误差阈值</label>
                <div class="inline-pair">
                  <select v-model="form.op" class="op-sel-wide">
                    <option value="abs_diff_le">误差&lt;= (跨节点绝对误差)</option>
                    <option value="==">== (等于)</option>
                    <option value="<=">&lt;= (小于等于)</option>
                  </select>
                  <input v-model.trim="form.tolerance" placeholder="如 25 或 ${FUSION_TOL_M}" />
                </div>
              </div>
              <div class="form-row">
                <label>对标参考路径 (如仿真客观真值路径)</label>
                <input
                  v-model="form.refPath"
                  placeholder="/root/<参考节点>/<参考属性>"
                />
              </div>
            </div>
          </template>

          <div class="form-grid-2">
            <div class="form-row">
              <label>时间约束模式 (即时 / 限时 / 保持)</label>
              <div class="inline-pair">
                <select v-model="form.timingMode">
                  <option value="immediate">即时数值比对</option>
                  <option value="within">限时响应 (within ms)</option>
                  <option value="hold">持续保持 (hold ms)</option>
                  <option value="within_hold">限时到达且保持 (within + hold)</option>
                </select>
                <input
                  v-if="form.timingMode !== 'immediate'"
                  type="number"
                  min="100"
                  step="500"
                  v-model.number="form.timingMs"
                  title="限时或保持时长 (ms)"
                />
                <input
                  v-if="form.timingMode === 'within_hold'"
                  type="number"
                  min="100"
                  step="500"
                  v-model.number="form.holdExtraMs"
                  title="保持时长 hold (ms)"
                />
              </div>
            </div>
            <div class="form-row">
              <label title="当限时断言超时未达标时，继续只读观察以区分超时晚恢复与功能未恢复">
                扩展观察期 (ms, 0 为不启用)
              </label>
              <input
                type="number"
                min="0"
                step="500"
                v-model.number="form.extendedObserveMs"
                placeholder="0"
              />
            </div>
          </div>
          <div class="form-row">
            <label title="指定触发该业务响应考核的前序激励步骤 ID (对应 DSL after 子句)">
              业务响应时间参考步骤 ID (after，留空为进入断言时起算)
            </label>
            <input
              v-model.trim="form.assertAfterStepId"
              placeholder="例如 E_INJECT_FAULT"
            />
          </div>
        </template>

        <!-- Cross-Node If/Else Condition Branch Configuration -->
        <template v-if="form.actionKind === 'condition'">
          <div class="form-row path-field-wrap">
            <div class="lbl-bar">
              <label>快捷选择条件左值资源路径 (可选，辅助生成表达式)</label>
              <button
                v-if="selectedTreePath"
                type="button"
                class="link-btn"
                @click="applyConditionQuickPath(selectedTreePath)"
              >
                填入选中资源路径
              </button>
            </div>
            <div class="inline-pair">
              <input
                v-model="form.path"
                placeholder="/root/<节点名>/<资源路径>"
                @focus="showPathDropdown = true"
                @input="showPathDropdown = true"
                @blur="hidePathDropdownSoon"
              />
              <select v-model="form.op" class="op-sel">
                <option value="==">==</option>
                <option value="!=">!=</option>
                <option value=">=">&gt;=</option>
                <option value="<=">&lt;=</option>
                <option value=">">&gt;</option>
                <option value="<">&lt;</option>
              </select>
              <input v-model="form.expected" style="max-width: 110px" placeholder="1" />
              <button type="button" class="ed-btn" @click="syncQuickFieldsToCondExpr">生成</button>
            </div>
            <div class="path-dropdown" v-if="showPathDropdown && filteredSuggestions.length > 0">
              <div
                v-for="item in filteredSuggestions"
                :key="item.path"
                class="pd-item"
                @mousedown.prevent="applyConditionQuickPath(item.path)"
              >
                <span class="pd-tag" :class="item.resourceType">{{ badgeLabel(item.resourceType) }}</span>
                <span class="pd-path">{{ item.path }}</span>
                <span class="pd-desc">{{ sanitizeDisplayText(item.detail) }}</span>
              </div>
            </div>
          </div>

          <div class="form-row">
            <label>跨节点分支判断条件表达式 (支持 ==, !=, &gt;=, &lt;=, &amp;&amp;, ||)</label>
            <input
              v-model="form.conditionExpr"
              placeholder="/root/<节点名>/<属性> == 1"
            />
          </div>
        </template>

        <!-- Optional Relative Time Window Constraint -->
        <div class="tw-section" v-if="form.actionKind !== 'condition'">
          <label class="chk-inline">
            <input type="checkbox" v-model="form.enableTimeWindow" />
            <span>启用相对时间窗口调度约束 (设定相对前序步骤的启动时间上下界)</span>
          </label>
          <div class="form-grid-3" v-if="form.enableTimeWindow">
            <div class="form-row">
              <label>最早启动下界 (ms)</label>
              <input type="number" min="0" step="100" v-model.number="form.twMinMs" />
            </div>
            <div class="form-row">
              <label>最晚启动上界 (ms)</label>
              <input type="number" min="0" step="100" v-model.number="form.twMaxMs" />
            </div>
            <div class="form-row">
              <label>相对参考步骤 ID (留空为阶段起点)</label>
              <input v-model.trim="form.twAfterStepId" placeholder="例如 E2" />
            </div>
          </div>
        </div>

        <div v-if="validationError" class="val-err">
          {{ validationError }}
        </div>
      </div>

      <div class="modal-btns">
        <button type="button" class="ed-btn" @click="$emit('close')">取消</button>
        <button type="button" class="ed-btn primary-btn" @click="handleConfirm">
          {{ mode === 'edit' ? '确认修改并同步脚本' : '确认插入并同步脚本' }}
        </button>
      </div>
    </div>
  </div>
  </Teleport>
</template>

<script setup lang="ts">
import { ref, computed, watch } from 'vue'
import { useDismissibleLayer } from '@/utils/useDismissibleLayer'
import type {
  FlowGraphNode,
  FlowNodeKind,
  StageName,
  ResourcePathSuggestion
} from '@/types/platform'
import {
  sanitizeDisplayText,
  isFaultActionText,
  pickDefaultNodeName,
  pickDefaultSuggestionPath,
  canonicalizeResourcePath
} from '@/utils/displayFormatters'

type ActionKind = 'call' | 'fault' | 'assert' | 'retrieve' | 'condition' | 'wait' | 'wait_until' | 'drms'

const props = defineProps<{
  visible: boolean
  mode: 'edit' | 'insert_after' | 'add'
  targetNode: FlowGraphNode | null
  existingIds: string[]
  nodeOptions: string[]
  pathSuggestions: ResourcePathSuggestion[]
  selectedTreePath?: string
  stageOptions?: string[]
}>()

const emit = defineEmits<{
  close: []
  submit: [
    payload: {
      node: FlowGraphNode
      branchPlacement: 'main' | 'then' | 'else'
      batchEditMode?: 'single' | 'batch_sync' | 'split_parallel'
      batchSyncToleranceMs?: number
    }
  ]
}>()

const modalCardRef = ref<HTMLElement | null>(null)
const stepIdInputRef = ref<HTMLInputElement | null>(null)
const showPathDropdown = ref(false)
const validationError = ref('')
let blurTimer: ReturnType<typeof setTimeout> | null = null

useDismissibleLayer(() => props.visible, {
  onClose: () => emit('close'),
  canEscape: () => {
    if (showPathDropdown.value) {
      showPathDropdown.value = false
      return false
    }
    return true
  },
  initialFocus: () => modalCardRef.value
})

const form = ref({
  stepId: 'S1',
  stage: '测试执行' as StageName,
  branchPlacement: 'then' as 'main' | 'then' | 'else',
  actionKind: 'call' as ActionKind,
  nodeName: '',
  path: '',
  argsJson: '{}',
  drmsStatement: 'QUERY STATUS;',
  op: '==',
  expected: '1',
  refPath: '',
  tolerance: '25',
  useCompoundExpr: false,
  conditionExpr: '',
  timingMode: 'within' as 'immediate' | 'within' | 'hold' | 'within_hold',
  timingMs: 5000,
  holdExtraMs: 2000,
  extendedObserveMs: 0,
  assertAfterStepId: '',
  retrieveVar: 'ACTIVE_ROLE',
  waitMs: 2000,
  timeoutMs: 10000,
  enableTimeWindow: false,
  twMinMs: 0,
  twMaxMs: 5000,
  twAfterStepId: '',
  batchEditMode: 'batch_sync' as 'batch_sync' | 'split_parallel',
  batchSyncToleranceMs: 0
})

const isExpandedMultiHostBranch = computed(
  () => props.mode === 'edit' && Boolean(props.targetNode?.parent_parallel_meta?.expanded_from_list)
)

const modalTitle = computed(() => {
  if (props.mode === 'edit' && props.targetNode) {
    return `编辑流程节点 [${props.targetNode.id}]`
  }
  if (props.mode === 'insert_after' && props.targetNode) {
    return `在 [${props.targetNode.id}] 下方插入新流程节点`
  }
  return '添加测试流程步骤节点'
})

const isLockedBranchStage = computed(() => {
  if (props.mode === 'edit' && props.targetNode?.parent_if_id) return true
  if (props.mode === 'insert_after' && props.targetNode && props.targetNode.kind !== 'stage_header') {
    return Boolean(props.targetNode.parent_if_id || props.targetNode.kind === 'condition')
  }
  return false
})

const effectiveStageOptions = computed<string[]>(() => {
  const base =
    Array.isArray(props.stageOptions) && props.stageOptions.length > 0
      ? [...props.stageOptions]
      : ['环境准备', '测试执行', '环境清理']
  if (form.value.stage && !base.includes(form.value.stage)) {
    base.push(form.value.stage)
  }
  return base
})

const mergedNodeOptions = computed(() => {
  const set = new Set<string>(props.nodeOptions)
  if (form.value.nodeName) set.add(form.value.nodeName)
  return Array.from(set)
})

const inferredConditionNode = computed(() => {
  const expr = form.value.conditionExpr || form.value.path
  const m = expr.match(/(?:\/root)?\/([^/\s,{}()\[\];"']+)/)
  return m && m[1] !== 'root' ? m[1] : '跨节点全局求值'
})

const matchedCommandSpec = computed(() => {
  const canon = canonicalizeResourcePath(form.value.path)
  return props.pathSuggestions.find(s => s.path === canon && s.resourceType === 'Command') || null
})

const NATIVE_STMT_PARAM_NAMES = ['sql_cmd', 'statement', 'stmt', 'raw_cmd']

function findNativeStatementCommand(target: string): ResourcePathSuggestion | null {
  if (!target) return null
  return (
    props.pathSuggestions.find((item) => {
      if (item.nodeName !== target || item.resourceType !== 'Command') return false
      const hasStmtParamDef =
        Array.isArray(item.paramDefs) && item.paramDefs.some(p => NATIVE_STMT_PARAM_NAMES.includes(p.name))
      const hasStmtParamKey = Boolean(
        item.params && typeof item.params === 'object' && NATIVE_STMT_PARAM_NAMES.some(k => k in item.params!)
      )
      const leaf = item.label || item.path.split('/').pop() || ''
      const nameMatches = /^执行.*语句$/.test(leaf)
      return hasStmtParamDef || hasStmtParamKey || nameMatches
    }) || null
  )
}

const nativeStatementCommandForNode = computed(() => findNativeStatementCommand(form.value.nodeName))

function resolveNativeStmtParamName(cmd: ResourcePathSuggestion | null): string {
  if (Array.isArray(cmd?.paramDefs) && cmd!.paramDefs.length > 0) {
    const matched = cmd!.paramDefs.find(p => NATIVE_STMT_PARAM_NAMES.includes(p.name))
    const chosen = matched?.name || cmd!.paramDefs[0]?.name
    if (chosen) return chosen
  } else if (cmd?.params && typeof cmd.params === 'object') {
    const keys = Object.keys(cmd.params)
    if (keys.length > 0) {
      return keys.find(k => NATIVE_STMT_PARAM_NAMES.includes(k)) || keys[0]
    }
  }
  const existingArgs = props.mode === 'edit' ? props.targetNode?.spec?.args : null
  if (existingArgs && typeof existingArgs === 'object' && !Array.isArray(existingArgs)) {
    const existingKeys = Object.keys(existingArgs)
    if (existingKeys.length === 1 && existingKeys[0]) {
      return existingKeys[0]
    }
  }
  return 'sql_cmd'
}

function resolveDefaultNativeStatement(nodeName: string, cmd: ResourcePathSuggestion | null): string {
  if (Array.isArray(cmd?.paramDefs) && cmd!.paramDefs.length > 0) {
    const p = cmd!.paramDefs.find(item => NATIVE_STMT_PARAM_NAMES.includes(item.name)) || cmd!.paramDefs[0]
    if (p && typeof p.default === 'string' && p.default.trim()) {
      return p.default.trim()
    }
  }
  return 'QUERY STATUS;'
}

function isDefaultNativeStatement(raw: string): boolean {
  const s = raw.trim()
  if (!s) return true
  if (s === 'QUERY STATUS;' || s === 'RETRIEVE FROM /root/<节点名>/<资源路径>;') return true
  if (/^RETRIEVE FROM \/root\/[^/]+\/业务服务\/已加载服务列表;$/.test(s)) return true
  for (const item of props.pathSuggestions) {
    if (item.resourceType !== 'Command' || !Array.isArray(item.paramDefs)) continue
    for (const p of item.paramDefs) {
      if (typeof p.default === 'string' && p.default.trim() && p.default.trim() === s) {
        return true
      }
    }
  }
  return false
}

const nativeStatementPlaceholder = computed(() =>
  resolveDefaultNativeStatement(form.value.nodeName, nativeStatementCommandForNode.value)
)

const showNativeStatementOption = computed(() =>
  Boolean(nativeStatementCommandForNode.value) || form.value.actionKind === 'drms'
)

watch(
  () => form.value.nodeName,
  () => {
    const existingEditedStmt =
      props.mode === 'edit' &&
      props.targetNode?.spec?.drms_statement &&
      (props.targetNode?.node_name === form.value.nodeName || props.targetNode?.spec?.node_name === form.value.nodeName)
        ? String(props.targetNode.spec.drms_statement)
        : ''
    if (
      form.value.actionKind === 'drms' &&
      !nativeStatementCommandForNode.value &&
      !existingEditedStmt
    ) {
      form.value.actionKind = 'call'
    }
    if (
      (!existingEditedStmt || form.value.drmsStatement !== existingEditedStmt) &&
      isDefaultNativeStatement(form.value.drmsStatement)
    ) {
      form.value.drmsStatement = resolveDefaultNativeStatement(
        form.value.nodeName,
        nativeStatementCommandForNode.value
      )
    }
  }
)

const filteredSuggestions = computed(() => {
  const q = (form.value.path || '').trim().toLowerCase()
  const kind = form.value.actionKind
  const targetNode = form.value.nodeName

  const list = props.pathSuggestions.filter((item) => {
    if (kind === 'call') {
      if (item.resourceType !== 'Command' && !(item.resourceType === 'Attribute' && item.readOnly === false)) {
        return false
      }
    } else if (kind === 'fault') {
      if (item.resourceType !== 'Command') return false
    } else if (kind === 'assert' || kind === 'wait_until' || kind === 'condition' || kind === 'retrieve') {
      if (item.resourceType === 'Command') return false
    }
    if (!q || q === '/' || q === '/root' || q === '/root/') return true
    return item.path.toLowerCase().includes(q) || item.path.replace(/^\/root\//, '/').toLowerCase().includes(q)
  })

  return list
    .slice()
    .sort((a, b) => {
      const aMatchNode = a.nodeName === targetNode ? 1 : 0
      const bMatchNode = b.nodeName === targetNode ? 1 : 0
      if (kind === 'fault') {
        const aFault = isFaultActionText(a.path) ? 1 : 0
        const bFault = isFaultActionText(b.path) ? 1 : 0
        if (bFault !== aFault) return bFault - aFault
      }
      if (kind !== 'condition' && bMatchNode !== aMatchNode) return bMatchNode - aMatchNode
      return a.path.localeCompare(b.path, 'zh-CN')
    })
    .slice(0, 35)
})

function generateNextId(prefix: string): string {
  const used = new Set(props.existingIds)
  for (let i = 1; i < 999; i++) {
    const candidate = `${prefix}${i}`
    if (!used.has(candidate)) return candidate
  }
  return `${prefix}${Math.floor(100 + Math.random() * 899)}`
}

function formatLiteralForInput(val: any): string {
  if (val === undefined || val === null) return '1'
  if (typeof val === 'string') {
    if (val.startsWith('${') && val.endsWith('}')) return val
    return `"${val}"`
  }
  return String(val)
}

function jsonContainsParamRef(val: any): boolean {
  if (typeof val === 'string') return /\$\{[A-Za-z_][A-Za-z0-9_]*\}/.test(val)
  if (Array.isArray(val)) return val.some(item => jsonContainsParamRef(item))
  if (val && typeof val === 'object') {
    return Object.entries(val).some(([k, v]) => jsonContainsParamRef(k) || jsonContainsParamRef(v))
  }
  return false
}

function parseToleranceLiteral(raw: string | number): number | string {
  const s = String(raw ?? '').trim()
  if (/^\$\{[A-Za-z_][A-Za-z0-9_]*\}$/.test(s)) return s
  const n = Number(s)
  return Number.isFinite(n) ? n : NaN
}

function parseInputLiteral(raw: string): any {
  const t = raw.trim()
  if (t === 'true') return true
  if (t === 'false') return false
  if (t === 'null') return null
  if ((t.startsWith('"') && t.endsWith('"')) || (t.startsWith("'") && t.endsWith("'"))) {
    return t.slice(1, -1)
  }
  if (t.startsWith('${') && t.endsWith('}')) {
    return t
  }
  if (t !== '' && !Number.isNaN(Number(t))) {
    return Number(t)
  }
  return t
}

function populateFromExistingNode(fn: FlowGraphNode) {
  const sp = fn.spec || {}
  const parMeta = fn.parent_parallel_meta || {}
  const isBatchBranch = Boolean(parMeta.expanded_from_list)
  const fallbackNode = pickDefaultNodeName(props.nodeOptions)
  form.value.stepId = fn.id
  form.value.stage = fn.stage
  form.value.batchEditMode = 'batch_sync'
  form.value.batchSyncToleranceMs = Number(parMeta.sync_tolerance_ms || sp.sync_tolerance_ms || 0)
  form.value.nodeName = isBatchBranch
    ? (fn.node_name || sp.node_name || fallbackNode)
    : (sp._tpl_node_ref || sp._raw_node_ref || fn.node_name || sp.node_name || fallbackNode)
  form.value.extendedObserveMs = Number(sp.extended_observe_ms || 0)
  form.value.assertAfterStepId = String(sp.after_step_id || '')
  const defaultReadable = pickDefaultSuggestionPath(props.pathSuggestions, form.value.nodeName, 'readable')
  form.value.refPath = pickDefaultSuggestionPath(props.pathSuggestions, form.value.nodeName, 'reference')
  form.value.drmsStatement = resolveDefaultNativeStatement(
    form.value.nodeName,
    findNativeStatementCommand(form.value.nodeName)
  )

  const effTw =
    (sp.time_window && typeof sp.time_window === 'object' ? sp.time_window : null) ||
    (isBatchBranch && parMeta.time_window && typeof parMeta.time_window === 'object' ? parMeta.time_window : null)
  if (effTw) {
    form.value.enableTimeWindow = true
    form.value.twMinMs = Number(effTw.at_least_ms || 0)
    form.value.twMaxMs = Number(effTw.at_most_ms || 0)
    form.value.twAfterStepId = effTw.after_step_id || ''
  } else {
    form.value.enableTimeWindow = false
    form.value.twMinMs = 0
    form.value.twMaxMs = 5000
    form.value.twAfterStepId = ''
  }

  if (fn.kind === 'retrieve' || sp.type === 'retrieve_assign') {
    form.value.actionKind = 'retrieve'
    form.value.retrieveVar = sp.target_var || 'ACTIVE_ROLE'
    form.value.path = sp._tpl_path || sp._raw_path || sp.path || defaultReadable
    return
  }

  if (fn.kind === 'condition' || sp.type === 'if_branch') {
    form.value.actionKind = 'condition'
    form.value.path = sp.path || defaultReadable
    form.value.op = sp.op && sp.op !== 'abs_diff_le' ? sp.op : '=='
    form.value.expected = formatLiteralForInput(sp.expected ?? 1)
    form.value.conditionExpr =
      sp.condition_text ||
      fn.label ||
      `${form.value.path} ${form.value.op} ${form.value.expected}`
    return
  }

  if (fn.kind === 'assertion' || sp.type === 'assertion') {
    form.value.actionKind = 'assert'
    const ctree = sp._tpl_condition_tree || sp.condition_tree
    const isLogicCompound = ctree && typeof ctree === 'object' && ctree.kind === 'logic'
    form.value.useCompoundExpr = Boolean(isLogicCompound)
    form.value.conditionExpr = sp.condition_text || ''
    const leaf = !isLogicCompound && ctree && typeof ctree === 'object' ? ctree : sp
    form.value.path = sp._tpl_path || leaf.path || sp.path || defaultReadable
    form.value.op = leaf.op || sp.op || '=='
    const expObj = leaf.expected !== undefined ? leaf.expected : sp.expected
    if (form.value.op === 'abs_diff_le' && expObj && typeof expObj === 'object') {
      form.value.refPath = expObj.ref_path || form.value.refPath
      form.value.tolerance = String(expObj.tolerance ?? 25)
    } else {
      form.value.expected = formatLiteralForInput(expObj ?? 1)
    }
    form.value.timingMode =
      (sp.mode as 'immediate' | 'within' | 'hold' | 'within_hold') || 'immediate'
    form.value.timingMs =
      form.value.timingMode === 'hold'
        ? Number(sp.hold_ms ?? 2000)
        : Number(sp.within_ms ?? 5000)
    form.value.holdExtraMs = Number(sp.hold_ms ?? 2000)
    return
  }

  if (sp.drms_statement) {
    form.value.actionKind = 'drms'
    form.value.drmsStatement = sp.drms_statement
    return
  }

  if (fn.kind === 'wait' || sp.action === 'wait' || sp.action === 'wait_until') {
    if (sp.action === 'wait_until') {
      form.value.actionKind = 'wait_until'
      const wLeaf = sp._tpl_condition_tree && sp._tpl_condition_tree.kind !== 'logic' ? sp._tpl_condition_tree : sp
      form.value.path = sp._tpl_path || wLeaf.path || sp.path || ''
      form.value.op = wLeaf.op || sp.op || '=='
      form.value.expected = formatLiteralForInput((wLeaf.expected !== undefined ? wLeaf.expected : sp.expected) ?? 1)
      form.value.timeoutMs = Number(sp.timeout_ms ?? 10000)
    } else {
      form.value.actionKind = 'wait'
      form.value.waitMs = Number(sp.duration_ms ?? 2000)
    }
    return
  }

  const firstOp =
    Array.isArray(sp.operations) && sp.operations.length > 0 && typeof sp.operations[0] === 'object'
      ? sp.operations[0]
      : null

  if (fn.kind === 'fault' || sp.category === 'fault') {
    form.value.actionKind = 'fault'
    form.value.path =
      sp._tpl_path || firstOp?._tpl_path || sp.path || firstOp?.path ||
      pickDefaultSuggestionPath(props.pathSuggestions, form.value.nodeName, 'fault')
    form.value.argsJson = JSON.stringify(
      sp._tpl_args || firstOp?._tpl_args || sp.args || firstOp?.args ||
        { delay_ms: 100, jitter_ms: 15, loss_pct: 5.0, duration_ms: 4000 },
      null,
      2
    )
    return
  }

  form.value.actionKind = 'call'
  form.value.path =
    sp._tpl_path || firstOp?._tpl_path || sp.path || firstOp?.path ||
    pickDefaultSuggestionPath(props.pathSuggestions, form.value.nodeName, 'command')
  form.value.argsJson = JSON.stringify(
    sp._tpl_args ?? firstOp?._tpl_args ?? sp.args ?? firstOp?.args ?? {},
    null,
    2
  )
}

function populateForNewStep() {
  const anchor = props.targetNode
  const fallbackExecStage =
    effectiveStageOptions.value.find(s => s !== '环境准备' && s !== '环境清理') ||
    effectiveStageOptions.value[0] ||
    '测试执行'
  const stg: StageName = anchor?.stage || fallbackExecStage
  const defaultNode = pickDefaultNodeName(props.nodeOptions, anchor?.node_name)
  const defaultReadable = pickDefaultSuggestionPath(props.pathSuggestions, defaultNode, 'readable')
  const defaultCmd = pickDefaultSuggestionPath(props.pathSuggestions, defaultNode, 'command')
  form.value.stage = stg
  form.value.branchPlacement = 'then'
  form.value.nodeName = defaultNode
  form.value.actionKind = stg !== '环境准备' && stg !== '环境清理' ? 'assert' : 'call'
  const prefix = stg === '环境准备' ? 'S' : stg === '环境清理' ? 'C' : 'E'
  form.value.stepId = generateNextId(prefix)
  form.value.path =
    props.selectedTreePath ||
    (form.value.actionKind === 'assert' ? defaultReadable : defaultCmd)
  form.value.argsJson = '{}'
  form.value.drmsStatement = resolveDefaultNativeStatement(
    defaultNode,
    findNativeStatementCommand(defaultNode)
  )
  form.value.refPath = pickDefaultSuggestionPath(props.pathSuggestions, defaultNode, 'reference')
  form.value.op = '=='
  form.value.expected = '1'
  form.value.useCompoundExpr = false
  form.value.conditionExpr = `${defaultReadable} == 1`
  form.value.timingMode = 'within'
  form.value.timingMs = 5000
  form.value.extendedObserveMs = 0
  form.value.assertAfterStepId = ''
  form.value.waitMs = 2000
  form.value.timeoutMs = 10000
  form.value.enableTimeWindow = false
}

watch(
  () => [props.visible, props.mode, props.targetNode] as const,
  ([vis]) => {
    if (!vis) return
    validationError.value = ''
    showPathDropdown.value = false
    if (props.mode === 'edit' && props.targetNode) {
      populateFromExistingNode(props.targetNode)
    } else {
      populateForNewStep()
    }
  },
  { immediate: true }
)

function onActionKindChange() {
  const k = form.value.actionKind
  const n = pickDefaultNodeName(props.nodeOptions, form.value.nodeName)
  if (props.mode !== 'edit') {
    if (k === 'condition') form.value.stepId = generateNextId('IF_')
    else if (k === 'fault') form.value.stepId = generateNextId('F_')
    else if (k === 'assert') form.value.stepId = generateNextId('A_')
  }
  if (k === 'fault' && !form.value.path.includes('故障')) {
    form.value.path = pickDefaultSuggestionPath(props.pathSuggestions, n, 'fault')
    form.value.argsJson = JSON.stringify(
      { delay_ms: 100, jitter_ms: 15, loss_pct: 5.0, duration_ms: 4000 },
      null,
      2
    )
  } else if (k === 'call' && form.value.argsJson.trim() === '') {
    form.value.argsJson = '{}'
  } else if (k === 'drms' && isDefaultNativeStatement(form.value.drmsStatement)) {
    form.value.drmsStatement = resolveDefaultNativeStatement(
      form.value.nodeName,
      nativeStatementCommandForNode.value
    )
  }
}

function badgeLabel(rt: string): string {
  if (rt === 'Command') return '命令'
  if (rt === 'Attribute') return '属性'
  if (rt === 'TableQuery') return '表查询'
  return '数据表'
}

function applyPath(p: string) {
  const canon = canonicalizeResourcePath(p)
  form.value.path = canon
  const seg = canon.startsWith('/root/') ? canon.slice(6).split('/')[0] : ''
  if (seg && mergedNodeOptions.value.includes(seg)) {
    form.value.nodeName = seg
  }
  showPathDropdown.value = false
}

function applySuggestionItem(item: ResourcePathSuggestion) {
  applyPath(item.path)
  if (item.resourceType === 'Command' && (form.value.argsJson.trim() === '{}' || !form.value.argsJson.trim())) {
    fillDefaultCommandParams()
  }
}

function applyConditionQuickPath(p: string) {
  form.value.path = p
  syncQuickFieldsToCondExpr()
  showPathDropdown.value = false
}

function syncQuickFieldsToCondExpr() {
  form.value.conditionExpr = `${form.value.path.trim()} ${form.value.op} ${form.value.expected.trim() || '1'}`
}

function fillDefaultCommandParams() {
  const spec = matchedCommandSpec.value
  if (!spec) return
  const obj: Record<string, any> = {}
  if (spec.paramDefs && spec.paramDefs.length > 0) {
    for (const p of spec.paramDefs) {
      if (p.default !== undefined && p.default !== null) {
        obj[p.name] = p.default
      } else if (p.type === 'Int') {
        obj[p.name] = p.name === 'duration_ms' ? 4000 : 0
      } else if (p.type === 'Double') {
        obj[p.name] = 0.0
      } else if (p.type === 'Bool') {
        obj[p.name] = true
      } else {
        obj[p.name] = ''
      }
    }
  } else if (spec.params) {
    for (const [k, t] of Object.entries(spec.params)) {
      obj[k] = t === 'Int' || t === 'Double' ? 0 : t === 'Bool' ? false : ''
    }
  }
  form.value.argsJson = JSON.stringify(obj, null, 2)
}

function hidePathDropdownSoon() {
  if (blurTimer) clearTimeout(blurTimer)
  blurTimer = setTimeout(() => {
    showPathDropdown.value = false
  }, 160)
}

// Parse a condition expression string into compiler condition_tree JSON structure
function parseConditionTextToTree(exprRaw: string): Record<string, any> | null {
  const s = exprRaw.trim()
  if (!s) return null

  const findTopLogical = (targetOp: '||' | '&&'): number => {
    let depth = 0
    let inQuote: string | null = null
    for (let i = 0; i < s.length - 1; i++) {
      const ch = s[i]
      if (inQuote) {
        if (ch === '\\') { i++; continue }
        if (ch === inQuote) inQuote = null
        continue
      }
      if (ch === '"' || ch === "'") { inQuote = ch; continue }
      if (ch === '(') depth++
      else if (ch === ')') depth = Math.max(0, depth - 1)
      else if (depth === 0 && s.slice(i, i + 2) === targetOp) {
        return i
      }
    }
    return -1
  }

  const orIdx = findTopLogical('||')
  if (orIdx > 0) {
    const left = parseConditionTextToTree(s.slice(0, orIdx))
    const right = parseConditionTextToTree(s.slice(orIdx + 2))
    if (left && right) return { kind: 'logic', logic_op: '||', left, right }
  }

  const andIdx = findTopLogical('&&')
  if (andIdx > 0) {
    const left = parseConditionTextToTree(s.slice(0, andIdx))
    const right = parseConditionTextToTree(s.slice(andIdx + 2))
    if (left && right) return { kind: 'logic', logic_op: '&&', left, right }
  }

  if (s.startsWith('(') && s.endsWith(')')) {
    let depth = 0
    let wrapsAll = true
    for (let i = 0; i < s.length; i++) {
      if (s[i] === '(') depth++
      else if (s[i] === ')') {
        depth--
        if (depth === 0 && i < s.length - 1) {
          wrapsAll = false
          break
        }
      }
    }
    if (wrapsAll) return parseConditionTextToTree(s.slice(1, -1))
  }

  // Atomic 0: abs_diff(pathA, pathB_or_scalar) <= tol
  const v2DiffMatch = s.match(/^abs_diff\(\s*([^,]+?)\s*,\s*([^)]+?)\s*\)\s*<=\s*(-?\d+(?:\.\d+)?|\$\{[a-zA-Z_][a-zA-Z0-9_]*\})$/)
  if (v2DiffMatch) {
    const lhs = canonicalizeResourcePath(v2DiffMatch[1].trim())
    const rhsRaw = v2DiffMatch[2].trim()
    const rawTol = v2DiffMatch[3].trim()
    const tol: number | string = rawTol.startsWith('${') ? rawTol : (Number.isNaN(Number(rawTol)) ? 25 : Number(rawTol))
    if (rhsRaw.startsWith('/')) {
      return {
        kind: 'compare',
        path: lhs,
        op: 'abs_diff_le',
        expected: {
          ref_path: canonicalizeResourcePath(rhsRaw),
          tolerance: tol
        }
      }
    }
    return {
      kind: 'compare',
      path: lhs,
      op: 'abs_diff_scalar_le',
      expected: {
        ref_value: parseInputLiteral(rhsRaw),
        tolerance: tol
      }
    }
  }

  // Atomic 1: <path> 误差<= <refPath>:<tol>
  const diffMatch = s.match(/^(\S+)\s+误差<=\s+(\S+):(-?\d+(?:\.\d+)?|\$\{[a-zA-Z_][a-zA-Z0-9_]*\})$/)
  if (diffMatch) {
    const rawTol = diffMatch[3].trim()
    const tol: number | string = rawTol.startsWith('${') ? rawTol : (Number.isNaN(Number(rawTol)) ? 25 : Number(rawTol))
    return {
      kind: 'compare',
      path: canonicalizeResourcePath(diffMatch[1]),
      op: 'abs_diff_le',
      expected: {
        ref_path: canonicalizeResourcePath(diffMatch[2]),
        tolerance: tol
      }
    }
  }

  // Atomic 2: <path> <op> <literal> (accepts /root/<node>/... or /<node>/...)
  const cmpMatch = s.match(
    /^(\/[^\s=!<>[\]]+(?:\[[^\]]+\](?:\.[^\s=!<>]+)?)?|\$\{[a-zA-Z_][a-zA-Z0-9_]*\})\s*(==|!=|>=|<=|=|>|<|\bcontains\b|包含)\s*(.+)$/
  )
  if (cmpMatch) {
    const rawOp = cmpMatch[2]
    const normOp = rawOp === '=' ? '==' : rawOp === '包含' ? 'contains' : rawOp
    return {
      kind: 'compare',
      path: canonicalizeResourcePath(cmpMatch[1]),
      op: normOp,
      expected: parseInputLiteral(cmpMatch[3])
    }
  }

  return null
}

function handleConfirm() {
  validationError.value = ''
  const f = form.value
  const id = f.stepId.trim()
  if (!id || !/^[a-zA-Z0-9_\u4e00-\u9fff-]+$/.test(id)) {
    validationError.value = '步骤 ID 不能为空，且仅允许包含字母、数字、下划线或中文字符'
    return
  }

  const isDuplicateId = props.existingIds.some(
    eid => eid === id && !(props.mode === 'edit' && props.targetNode?.id === id)
  )
  if (isDuplicateId) {
    validationError.value = `步骤 ID [${id}] 在当前用例中已存在，请使用唯一标识`
    return
  }

  let kind: FlowNodeKind = 'step'
  let label = ''
  let nodeName = f.nodeName
  let spec: Record<string, any> = {}

  const base = props.mode === 'edit' && props.targetNode ? props.targetNode : null
  const prevSpec = base?.spec || {}

  if (f.actionKind === 'call' || f.actionKind === 'fault') {
    const canonPath = canonicalizeResourcePath(f.path.trim())
    if (!canonPath.startsWith('/root/')) {
      validationError.value = '资源路径必须以 /<节点名>/ 或 /root/<节点名>/ 开头'
      return
    }
    let parsedArgs: Record<string, any> = {}
    try {
      parsedArgs = JSON.parse(f.argsJson.trim() || '{}')
      if (typeof parsedArgs !== 'object' || parsedArgs === null || Array.isArray(parsedArgs)) {
        throw new Error('参数必须为 JSON 对象 { ... }')
      }
    } catch (e: any) {
      validationError.value = `调用参数 JSON 格式错误: ${e.message}`
      return
    }
    if (
      f.actionKind === 'fault' &&
      parsedArgs.duration_ms !== undefined &&
      !jsonContainsParamRef(parsedArgs.duration_ms)
    ) {
      const dms = Number(parsedArgs.duration_ms)
      if (!Number.isFinite(dms) || dms < 500 || dms > 300000) {
        validationError.value = '故障注入 duration_ms 必须处于 [500, 300000] 安全范围内'
        return
      }
    }
    kind = f.actionKind === 'fault' ? 'fault' : 'step'
    const shortName = canonPath.split('/').pop() || canonPath
    label = `${f.actionKind === 'fault' ? '注入故障' : '执行'}: ${shortName}`
    const prevFirstOp =
      Array.isArray(prevSpec.operations) && prevSpec.operations.length > 0 && typeof prevSpec.operations[0] === 'object'
        ? prevSpec.operations[0]
        : {}
    const tailOps =
      Array.isArray(prevSpec.operations) && prevSpec.operations.length > 1
        ? prevSpec.operations.slice(1)
        : []
    const updatedOp0: Record<string, any> = {
      ...prevFirstOp,
      action: 'exec',
      category: f.actionKind === 'fault' ? 'fault' : 'command',
      path: canonPath,
      args: parsedArgs
    }
    delete updatedOp0._raw_path
    delete updatedOp0._raw_args
    if (jsonContainsParamRef(canonPath)) {
      updatedOp0._tpl_path = canonPath
    } else {
      delete updatedOp0._tpl_path
    }
    if (jsonContainsParamRef(parsedArgs)) {
      updatedOp0._tpl_args = parsedArgs
    } else {
      delete updatedOp0._tpl_args
    }
    spec = {
      step_id: id,
      name: label,
      node_name: nodeName,
      type: 'task',
      action: 'command',
      category: f.actionKind === 'fault' ? 'fault' : 'command',
      path: canonPath,
      args: parsedArgs,
      ...(jsonContainsParamRef(nodeName) ? { _tpl_node_ref: nodeName } : {}),
      ...(jsonContainsParamRef(canonPath) ? { _tpl_path: canonPath } : {}),
      ...(jsonContainsParamRef(parsedArgs) ? { _tpl_args: parsedArgs } : {}),
      operations: [updatedOp0, ...tailOps]
    }
  } else if (f.actionKind === 'retrieve') {
    const rvar = f.retrieveVar.trim()
    if (!rvar || !/^[A-Za-z_][A-Za-z0-9_]*$/.test(rvar)) {
      validationError.value = '接收变量名必须为合法英文标识符（如 ACTIVE_SOUTH）'
      return
    }
    const canonPath = canonicalizeResourcePath(f.path.trim())
    if (!canonPath.startsWith('/root/')) {
      validationError.value = '读取资源路径必须以 /<节点名>/ 或 /root/<节点名>/ 开头'
      return
    }
    kind = 'retrieve'
    label = `${rvar} = retrieve ${canonPath.split('/').pop()}`
    spec = {
      step_id: id,
      name: label,
      node_name: nodeName,
      type: 'retrieve_assign',
      target_var: rvar,
      path: canonPath,
      ...(jsonContainsParamRef(canonPath) ? { _tpl_path: canonPath } : {})
    }
  } else if (f.actionKind === 'drms') {
    const stmt = f.drmsStatement.trim()
    if (!stmt) {
      validationError.value = '原生资源操作语句内容不能为空'
      return
    }
    const nativeCmd = nativeStatementCommandForNode.value
    const resolvedCmdPath =
      nativeCmd?.path ||
      (props.mode === 'edit' && props.targetNode?.spec?.node_name === nodeName
        ? String(props.targetNode?.spec?.path || '')
        : '')
    if (!resolvedCmdPath) {
      validationError.value = `目标节点「${nodeName}」未注册原生资源控制语句执行命令`
      return
    }
    const paramKey = resolveNativeStmtParamName(nativeCmd)
    kind = 'step'
    label = `原生语句: ${stmt.slice(0, 42)}`
    spec = {
      step_id: id,
      name: label,
      node_name: nodeName,
      type: 'task',
      action: 'command',
      category: 'command',
      path: resolvedCmdPath,
      args: { [paramKey]: stmt },
      drms_statement: stmt,
      operations: [{ action: 'exec', category: 'command', path: resolvedCmdPath, args: { [paramKey]: stmt } }]
    }
  } else if (f.actionKind === 'wait') {
    const ms = Math.max(10, Math.round(Number(f.waitMs) || 1000))
    kind = 'wait'
    label = `等待 ${ms}ms`
    spec = {
      step_id: id,
      name: label,
      node_name: nodeName,
      type: 'wait',
      action: 'wait',
      duration_ms: ms
    }
  } else if (f.actionKind === 'wait_until') {
    const canonPath = canonicalizeResourcePath(f.path.trim())
    if (!canonPath.startsWith('/root/')) {
      validationError.value = '等待目标资源路径必须以 /<节点名>/ 或 /root/<节点名>/ 开头'
      return
    }
    const expVal = parseInputLiteral(f.expected)
    const tmo = Math.max(100, Math.round(Number(f.timeoutMs) || 10000))
    kind = 'wait'
    label = `等待直到 ${canonPath.split('/').pop()} ${f.op} ${f.expected}`
    const wTree = { kind: 'compare', path: canonPath, op: f.op, expected: expVal }
    spec = {
      step_id: id,
      name: label,
      node_name: nodeName,
      type: 'wait',
      action: 'wait_until',
      path: canonPath,
      op: f.op,
      expected: expVal,
      condition_tree: wTree,
      timeout_ms: tmo,
      ...(jsonContainsParamRef(canonPath) ? { _tpl_path: canonPath } : {}),
      ...(jsonContainsParamRef(wTree) ? { _tpl_condition_tree: wTree } : {})
    }
  } else if (f.actionKind === 'assert') {
    kind = 'assertion'
    let ctree: Record<string, any> | null = null
    let condText = ''
    let leafPath = canonicalizeResourcePath(f.path.trim())
    let leafOp = f.op
    let leafExpected: any = true

    if (f.useCompoundExpr) {
      condText = f.conditionExpr.trim()
      ctree = parseConditionTextToTree(condText)
      if (!ctree) {
        validationError.value = '复合断言表达式格式有误，示例: /节点A/被测软件/... == 1 && /节点B/被测软件/... >= 0'
        return
      }
      label = `断言 ${condText}`
    } else {
      if (!leafPath.startsWith('/root/')) {
        validationError.value = '断言左值资源路径必须以 /<节点名>/ 或 /root/<节点名>/ 开头'
        return
      }
      if (leafOp === 'abs_diff_le') {
        const canonRef = canonicalizeResourcePath(f.refPath.trim())
        if (!canonRef.startsWith('/root/')) {
          validationError.value = '跨节点误差比对的参考路径必须以 /<节点名>/ 或 /root/<节点名>/ 开头'
          return
        }
        const tol = parseToleranceLiteral(f.tolerance)
        if (typeof tol === 'number' && (!Number.isFinite(tol) || tol < 0)) {
          validationError.value = '允许误差阈值必须为非负数值或 ${参数名}'
          return
        }
        leafExpected = { ref_path: canonRef, tolerance: tol }
        ctree = { kind: 'compare', path: leafPath, op: 'abs_diff_le', expected: leafExpected }
        condText = `abs_diff(${leafPath.replace(/^\/root\//, '/')}, ${canonRef.replace(/^\/root\//, '/')}) <= ${tol}`
        label = `断言 ${leafPath.split('/').pop()} 误差<= ${tol}`
      } else {
        leafExpected = parseInputLiteral(f.expected)
        ctree = { kind: 'compare', path: leafPath, op: leafOp, expected: leafExpected }
        condText = `${leafPath.replace(/^\/root\//, '/')} ${leafOp} ${f.expected.trim()}`
        label = `断言 ${leafPath.split('/').pop()} ${leafOp} ${f.expected.trim()}`
      }
    }

    const timingMs = Math.max(100, Math.round(Number(f.timingMs) || 5000))
    const holdMs =
      f.timingMode === 'within_hold'
        ? Math.max(100, Math.round(Number(f.holdExtraMs) || 2000))
        : timingMs
    spec = {
      step_id: id,
      assertion_id: id,
      name: label,
      node_name: nodeName,
      type: 'assertion',
      mode: f.timingMode,
      condition_tree: ctree,
      condition_text: condText,
      path: leafPath,
      op: leafOp,
      expected: leafExpected,
      within_ms: timingMs,
      hold_ms: holdMs
    }
    if (Number(f.extendedObserveMs) > 0) {
      spec.extended_observe_ms = Math.round(Number(f.extendedObserveMs))
    }
    if (f.assertAfterStepId.trim()) {
      spec.after_step_id = f.assertAfterStepId.trim()
    }
    if (jsonContainsParamRef(ctree)) {
      spec._tpl_condition_tree = ctree
      if (jsonContainsParamRef(leafPath)) spec._tpl_path = leafPath
    }
  } else if (f.actionKind === 'condition') {
    const expr = f.conditionExpr.trim()
    if (!expr) {
      validationError.value = '条件分支判断表达式不能为空'
      return
    }
    const ctree = parseConditionTextToTree(expr)
    if (!ctree) {
      validationError.value = '条件表达式格式无效，示例: /<节点名>/被测软件/宿主与进程状态/主机CPU占用率 >= 0'
      return
    }
    kind = 'condition'
    nodeName = inferredConditionNode.value === '跨节点全局求值' ? '' : inferredConditionNode.value
    label = expr
    spec = {
      step_id: id,
      name: `if (${expr})`,
      node_name: nodeName,
      type: 'if_branch',
      condition_tree: ctree,
      condition_text: expr,
      path: ctree.path || canonicalizeResourcePath(f.path.trim()),
      op: ctree.op || f.op,
      expected: ctree.expected ?? 1,
      ...(jsonContainsParamRef(ctree) ? { _tpl_condition_tree: ctree } : {})
    }
  }

  for (const keepKey of [
    'optional',
    'pair_id',
    'parent_step_id',
    'group_kind',
    '_list_param_name',
    '_raw_node_ref',
    'test_item',
    '_explicit_item',
    '_tpl_item',
    'sync_tolerance_ms',
    '_tpl_sync',
    '_tpl_within',
    '_tpl_hold',
    '_tpl_observe',
    '_tpl_duration',
    '_tpl_timeout'
  ]) {
    if (prevSpec[keepKey] !== undefined && spec[keepKey] === undefined) {
      spec[keepKey] = prevSpec[keepKey]
    }
  }

  if (f.enableTimeWindow && f.actionKind !== 'condition') {
    const lo = Math.max(0, Math.round(Number(f.twMinMs) || 0))
    const hi = Math.max(lo, Math.round(Number(f.twMaxMs) || lo))
    spec.time_window = {
      ...(prevSpec.time_window?._tpl_at_least ? { _tpl_at_least: prevSpec.time_window._tpl_at_least } : {}),
      ...(prevSpec.time_window?._tpl_at_most ? { _tpl_at_most: prevSpec.time_window._tpl_at_most } : {}),
      at_least_ms: lo,
      at_most_ms: hi,
      after_step_id: f.twAfterStepId.trim()
    }
  }

  const outNode: FlowGraphNode = {
    id,
    kind,
    stage: f.stage,
    node_name: nodeName,
    label,
    x: base?.x ?? 420,
    y: base?.y ?? 160,
    ...(base?.parent_if_id ? { parent_if_id: base.parent_if_id, parent_if_branch: base.parent_if_branch } : {}),
    ...(base?.parent_parallel_id
      ? {
          parent_parallel_id: base.parent_parallel_id,
          parent_parallel_name: base.parent_parallel_name,
          ...(base?.parent_parallel_meta ? { parent_parallel_meta: base.parent_parallel_meta } : {})
        }
      : {}),
    ...(kind === 'condition' ? { join_id: `JOIN_${id}` } : {}),
    spec
  }

  emit('submit', {
    node: outNode,
    branchPlacement: f.branchPlacement,
    batchEditMode: isExpandedMultiHostBranch.value ? f.batchEditMode : 'single',
    batchSyncToleranceMs: Math.max(0, Math.round(Number(f.batchSyncToleranceMs) || 0))
  })
}
</script>

<style scoped>
.modal-mask {
  position: fixed;
  inset: 0;
  background: rgba(15, 23, 42, 0.38);
  backdrop-filter: blur(1px);
  display: flex;
  align-items: center;
  justify-content: center;
  z-index: var(--z-modal, 1000);
}

.step-modal {
  width: 620px;
  max-width: 94vw;
  max-height: 88vh;
  background: #FFFFFF;
  border: 1px solid #E2E8F0;
  border-radius: var(--radius-lg);
  box-shadow: var(--shadow-lg);
  display: flex;
  flex-direction: column;
  overflow: hidden;
}

.modal-hdr {
  padding: 12px 16px;
  background: #F8FAFC;
  border-bottom: 1px solid #E2E8F0;
  display: flex;
  align-items: center;
  justify-content: space-between;
}

.modal-hdr h3 {
  font-size: 14px;
  font-weight: 700;
  color: #0F172A;
  margin: 0;
}

.close-x {
  width: 28px;
  height: 28px;
  display: inline-flex;
  align-items: center;
  justify-content: center;
  background: transparent;
  border: none;
  border-radius: var(--radius-sm);
  color: #64748B;
  font-size: 15px;
  cursor: pointer;
  transition: background-color 0.14s ease, color 0.14s ease;
}
.close-x:hover {
  background: #E2E8F0;
  color: #0F172A;
}

.modal-body {
  padding: 14px 16px;
  overflow-y: auto;
  display: flex;
  flex-direction: column;
  gap: 11px;
}

.form-grid-2 {
  display: grid;
  grid-template-columns: 1fr 1fr;
  gap: 10px;
}

.form-grid-3 {
  display: grid;
  grid-template-columns: 1fr 1fr 1fr;
  gap: 8px;
  margin-top: 8px;
}

.form-row {
  display: flex;
  flex-direction: column;
  gap: 4px;
  font-size: 12px;
}

.form-row label {
  color: #334155;
  font-weight: 500;
}

.lbl-bar {
  display: flex;
  justify-content: space-between;
  align-items: center;
}

.safe-tip {
  font-style: normal;
  font-size: 11px;
  color: #B45309;
  margin-left: 4px;
}

.link-btn {
  background: transparent;
  border: none;
  color: #1D6FE2;
  font-size: 11.5px;
  font-weight: 500;
  cursor: pointer;
  text-decoration: underline;
}
.link-btn:hover {
  color: #1E40AF;
}

.form-row input,
.form-row select,
.json-area {
  background: #FFFFFF;
  border: 1px solid #CBD5E1;
  color: #1E293B;
  padding: 0 8px;
  border-radius: var(--radius-sm);
  font-family: var(--font-mono);
  font-size: 12px;
  transition: border-color 0.15s ease, box-shadow 0.15s ease;
}

.form-row input:focus,
.form-row select:focus,
.json-area:focus {
  outline: none;
  border-color: #1D6FE2;
  box-shadow: 0 0 0 2px rgba(29, 111, 226, 0.12);
}

.form-row input,
.form-row select {
  height: 30px;
}

.readonly-inp {
  background: #F8FAFC !important;
  color: #475569 !important;
}

.json-area {
  padding: 7px 8px;
  resize: vertical;
  line-height: 1.45;
}

.inline-pair {
  display: flex;
  gap: 6px;
  align-items: center;
}
.inline-pair input {
  flex: 1;
  min-width: 0;
}
.op-sel {
  width: 82px;
  flex-shrink: 0;
}
.op-sel-wide {
  width: 195px;
  flex-shrink: 0;
}

.path-field-wrap {
  position: relative;
}

.path-combo {
  position: relative;
  display: flex;
  flex-direction: column;
}

.path-dropdown {
  position: absolute;
  top: 100%;
  left: 0;
  right: 0;
  margin-top: 3px;
  max-height: 190px;
  overflow-y: auto;
  background: #FFFFFF;
  border: 1px solid #CBD5E1;
  border-radius: 6px;
  box-shadow: var(--shadow-md);
  z-index: 30;
}

.pd-item {
  padding: 6px 9px;
  display: flex;
  align-items: center;
  gap: 7px;
  border-bottom: 1px solid #F1F5F9;
  cursor: pointer;
  font-size: 11.5px;
}
.pd-item:hover {
  background: #EFF6FF;
}

.pd-tag {
  font-size: 10px;
  padding: 1px 6px;
  border-radius: 3px;
  background: #F8FAFC;
  border: 1px solid #E2E8F0;
  color: #475569;
  font-weight: 700;
  flex-shrink: 0;
}
.pd-tag.Command {
  background: #F0FDF4;
  color: #15803D;
  border-color: #BBF7D0;
}
.pd-tag.Attribute {
  background: #FFFBEB;
  color: #B45309;
  border-color: #FDE68A;
}
.pd-tag.DataTable,
.pd-tag.AppendOnlyDataTable,
.pd-tag.StatusDataTable,
.pd-tag.TableQuery {
  background: #EFF6FF;
  color: #1D6FE2;
  border-color: #BFDBFE;
}

.pd-path {
  font-family: var(--font-mono);
  color: #0F172A;
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: nowrap;
  flex: 1;
}

.pd-desc {
  font-size: 10.5px;
  color: #64748B;
  flex-shrink: 0;
}

.chk-inline {
  display: inline-flex;
  align-items: center;
  gap: 6px;
  cursor: pointer;
  font-size: 12px;
  color: #1E293B;
  font-weight: 500;
}

.tw-section {
  padding: 9px 11px;
  background: #F8FAFC;
  border: 1px dashed #CBD5E1;
  border-radius: var(--radius);
}

.val-err {
  padding: 7px 10px;
  background: #FEF2F2;
  border: 1px solid #FECACA;
  border-radius: var(--radius-sm);
  color: #DC2626;
  font-size: 12px;
  font-weight: 500;
}

.modal-btns {
  padding: 10px 16px;
  background: #F8FAFC;
  border-top: 1px solid #E2E8F0;
  display: flex;
  justify-content: flex-end;
  gap: 8px;
}

.ed-btn {
  height: 30px;
  padding: 0 13px;
  border: 1px solid #CBD5E1;
  background: #FFFFFF;
  color: #334155;
  border-radius: var(--radius-sm);
  font-size: 12px;
  font-weight: 500;
  cursor: pointer;
  transition: all 0.15s ease;
}
.ed-btn:hover {
  border-color: #1D6FE2;
  color: #1D6FE2;
  background: #F8FAFC;
}
.ed-btn.primary-btn {
  background: #1D6FE2;
  border-color: #1D6FE2;
  color: #FFFFFF;
  font-weight: 600;
}
.ed-btn.primary-btn:hover {
  background: #1558B8;
  border-color: #1558B8;
  color: #FFFFFF;
}
</style>
