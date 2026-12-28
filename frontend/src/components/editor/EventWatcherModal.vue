<template>
  <Teleport to="body">
    <div
      class="modal-mask"
      v-if="visible"
      role="dialog"
      aria-modal="true"
      aria-labelledby="watcher-edit-modal-title"
      @click.self="$emit('close')"
    >
      <div class="watcher-modal" ref="modalCardRef" tabindex="-1">
        <div class="modal-hdr">
          <h3 id="watcher-edit-modal-title">{{ mode === 'edit' ? `编辑后台事件触发器 [${targetWatcher?.watcher_id}]` : '新增后台事件触发器' }}</h3>
          <button type="button" class="close-x" @click="$emit('close')" aria-label="关闭事件触发器编辑弹窗" title="关闭 (Esc)">✕</button>
        </div>

        <div class="modal-body">
          <!-- Section 1: Watcher Identity, Stage, Monitor Node & Delay -->
          <div class="sec-box">
            <div class="sec-title">1. 状态监听与触发条件配置</div>

            <div class="form-grid-2">
              <div class="form-row">
                <label for="watcher-modal-id">触发器唯一标识</label>
                <input id="watcher-modal-id" v-model.trim="form.watcherId" placeholder="例如 W1, W_FUSION, W_FAULT" />
              </div>
              <div class="form-row">
                <label for="watcher-modal-stage">所属测试阶段</label>
                <select id="watcher-modal-stage" v-model="form.stage">
                  <option v-for="stg in effectiveStageOptions" :key="stg" :value="stg">{{ stg }}</option>
                </select>
              </div>
            </div>

            <div class="form-grid-2">
              <div class="form-row">
                <label for="watcher-modal-node">监测受控节点 (用于筛选资源树路径)</label>
                <select id="watcher-modal-node" v-model="form.monitorNodeName">
                  <option v-for="n in mergedNodeOptions" :key="'mon-' + n" :value="n">{{ n }}</option>
                </select>
              </div>
              <div class="form-row">
                <label for="watcher-modal-delay">触发延迟 (ms，0 为立即触发)</label>
                <input id="watcher-modal-delay" type="number" min="0" step="50" v-model.number="form.delayMs" placeholder="200" />
              </div>
            </div>

            <!-- Condition Expression with /root/ Resource Path Autocomplete -->
            <div class="form-row path-field-wrap">
              <div class="lbl-bar">
                <label for="watcher-modal-cond">触发条件表达式 (输入 /root/ 搜索全局观测路径)</label>
                <button
                  v-if="selectedTreePath"
                  type="button"
                  class="link-btn"
                  @click="insertConditionPath(selectedTreePath)"
                >
                  填入资源树选中路径
                </button>
              </div>
              <div class="path-combo">
                <input
                  id="watcher-modal-cond"
                  ref="condInputEl"
                  v-model="form.conditionText"
                  placeholder="/root/<节点名>/<属性> == 1"
                  @focus="showCondDropdown = true"
                  @input="showCondDropdown = true"
                  @blur="hideCondDropdownSoon"
                />
              <div class="path-dropdown" v-if="showCondDropdown && filteredConditionSuggestions.length > 0">
                <div
                  v-for="item in filteredConditionSuggestions"
                  :key="'cond-' + item.path"
                  class="pd-item"
                  @mousedown.prevent="insertConditionPath(item.path)"
                >
                  <span class="pd-tag" :class="item.resourceType">{{ badgeLabel(item.resourceType) }}</span>
                  <span class="pd-path">{{ item.path }}</span>
                  <span class="pd-desc">{{ sanitizeDisplayText(item.detail) }}</span>
                </div>
              </div>
            </div>
            <span class="field-hint">
              支持单条件（如 <code>/root/节点/分组/属性 == 1</code>）、跨节点误差（<code>误差&lt;= 参考路径:阈值</code>）及 <code>&amp;&amp;</code> / <code>||</code> 复合条件。
            </span>
          </div>
        </div>

        <!-- Section 2: Triggered Response Action -->
        <div class="sec-box">
          <div class="sec-title">
            <span>2. 命中后异步响应动作</span>
            <span v-if="extraActionCount > 0" class="extra-note">
              (已无损保留其余 {{ extraActionCount }} 条附加块动作)
            </span>
          </div>

          <div class="form-grid-2">
            <div class="form-row">
              <label>响应动作目标节点</label>
              <select v-model="form.actionNodeName" @change="onActionNodeOrKindChange">
                <option v-for="n in mergedNodeOptions" :key="'act-' + n" :value="n">{{ n }}</option>
              </select>
            </div>
            <div class="form-row">
              <label>响应动作类型</label>
              <select v-model="form.actionKind" @change="onActionNodeOrKindChange">
                <option value="call">调用资源命令 (调用)</option>
                <option value="fault">注入进程/网络故障 (注入故障)</option>
                <option value="assert">断言检查 (断言)</option>
                <option value="wait">固定延时等待 (等待)</option>
              </select>
            </div>
          </div>

          <!-- Action Resource Path for call / fault / assert -->
          <div class="form-row path-field-wrap" v-if="form.actionKind !== 'wait'">
            <div class="lbl-bar">
              <label>
                {{ form.actionKind === 'assert' ? '断言观测资源路径' : '动作命令资源路径' }}
              </label>
              <button
                v-if="selectedTreePath"
                type="button"
                class="link-btn"
                @click="applyActionPath(selectedTreePath)"
              >
                填入资源树选中路径
              </button>
            </div>
            <div class="path-combo">
              <input
                v-model="form.actionPath"
                placeholder="/root/<节点名>/<资源路径>"
                @focus="showActionDropdown = true"
                @input="showActionDropdown = true"
                @blur="hideActionDropdownSoon"
              />
              <div class="path-dropdown" v-if="showActionDropdown && filteredActionSuggestions.length > 0">
                <div
                  v-for="item in filteredActionSuggestions"
                  :key="'actp-' + item.path"
                  class="pd-item"
                  @mousedown.prevent="applyActionSuggestion(item)"
                >
                  <span class="pd-tag" :class="item.resourceType">{{ badgeLabel(item.resourceType) }}</span>
                  <span class="pd-path">{{ item.path }}</span>
                  <span class="pd-desc">{{ sanitizeDisplayText(item.detail) }}</span>
                </div>
              </div>
            </div>
          </div>

          <!-- Call / Fault JSON Arguments -->
          <div class="form-row" v-if="form.actionKind === 'call' || form.actionKind === 'fault'">
            <div class="lbl-bar">
              <label>
                动作参数 JSON
                <em v-if="form.actionKind === 'fault'" class="safe-tip">(故障 duration_ms 须处于 500 ~ 300000ms)</em>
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
              placeholder='{ "port": 19898 }'
            ></textarea>
          </div>

          <!-- Assert Action Parameters -->
          <template v-if="form.actionKind === 'assert'">
            <div class="form-grid-2" v-if="form.assertOp !== 'abs_diff_le'">
              <div class="form-row">
                <label>断言比较符与期望值</label>
                <div class="inline-pair">
                  <select v-model="form.assertOp" class="op-sel">
                    <option value="==">==</option>
                    <option value="!=">!=</option>
                    <option value=">=">&gt;=</option>
                    <option value="<=">&lt;=</option>
                    <option value=">">&gt;</option>
                    <option value="<">&lt;</option>
                    <option value="contains">包含</option>
                    <option value="abs_diff_le">误差&lt;=</option>
                  </select>
                  <input v-model="form.assertExpected" placeholder='1, true 或 "running"' />
                </div>
              </div>
              <div class="form-row">
                <label>断言时限模式</label>
                <div class="inline-pair">
                  <select v-model="form.assertMode">
                    <option value="immediate">即时比对</option>
                    <option value="within">限时 (ms)</option>
                    <option value="hold">保持 (ms)</option>
                  </select>
                  <input
                    v-if="form.assertMode !== 'immediate'"
                    type="number"
                    min="100"
                    step="500"
                    v-model.number="form.assertTimingMs"
                  />
                </div>
              </div>
            </div>

            <div class="form-grid-2" v-else>
              <div class="form-row">
                <label>比较方式与误差阈值</label>
                <div class="inline-pair">
                  <select v-model="form.assertOp" class="op-sel">
                    <option value="abs_diff_le">误差&lt;=</option>
                    <option value="==">==</option>
                    <option value="<=">&lt;=</option>
                  </select>
                  <input type="number" step="0.5" v-model.number="form.assertTolerance" placeholder="阈值" />
                </div>
              </div>
              <div class="form-row">
                <label>对标参考路径</label>
                <input
                  v-model="form.assertRefPath"
                  placeholder="/root/<参考节点>/<参考属性>"
                />
              </div>
            </div>
          </template>

          <!-- Wait Action Parameters -->
          <div class="form-row" v-if="form.actionKind === 'wait'">
            <label>等待时长 (ms)</label>
            <input type="number" min="10" step="100" v-model.number="form.waitMs" />
          </div>
        </div>

        <div v-if="validationError" class="val-err">
          {{ validationError }}
        </div>
      </div>

      <div class="modal-btns">
        <button type="button" class="ed-btn" @click="$emit('close')">取消</button>
        <button type="button" class="ed-btn primary-btn" @click="handleConfirm">
          {{ mode === 'edit' ? '确认修改触发器并同步脚本' : '确认添加触发器并同步脚本' }}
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
  StageName,
  EventWatcherSpec,
  EventWatcherActionSpec,
  ResourcePathSuggestion
} from '@/types/platform'
import {
  sanitizeDisplayText,
  isFaultActionText,
  pickDefaultNodeName,
  pickDefaultSuggestionPath,
  canonicalizeResourcePath
} from '@/utils/displayFormatters'

type WatcherActionKind = 'call' | 'fault' | 'assert' | 'wait'

const props = defineProps<{
  visible: boolean
  mode: 'add' | 'edit'
  targetWatcher: EventWatcherSpec | null
  existingIds: string[]
  nodeOptions: string[]
  pathSuggestions: ResourcePathSuggestion[]
  selectedTreePath?: string
  stageOptions?: string[]
}>()

const emit = defineEmits<{
  close: []
  submit: [watcher: EventWatcherSpec]
}>()

const modalCardRef = ref<HTMLElement | null>(null)
const condInputEl = ref<HTMLInputElement | null>(null)
const showCondDropdown = ref(false)
const showActionDropdown = ref(false)
const validationError = ref('')
let condBlurTimer: ReturnType<typeof setTimeout> | null = null
let actBlurTimer: ReturnType<typeof setTimeout> | null = null

useDismissibleLayer(() => props.visible, {
  onClose: () => emit('close'),
  canEscape: () => {
    if (showCondDropdown.value || showActionDropdown.value) {
      showCondDropdown.value = false
      showActionDropdown.value = false
      return false
    }
    return true
  },
  initialFocus: () => modalCardRef.value
})

const form = ref({
  watcherId: 'W1',
  stage: '测试执行' as StageName,
  monitorNodeName: '',
  conditionText: '',
  delayMs: 200,
  actionNodeName: '',
  actionKind: 'call' as WatcherActionKind,
  actionPath: '',
  argsJson: '{}',
  assertOp: '==',
  assertExpected: '1',
  assertRefPath: '',
  assertTolerance: 25,
  assertMode: 'within' as 'immediate' | 'within' | 'hold',
  assertTimingMs: 5000,
  waitMs: 1000
})

const extraActionCount = computed(() => {
  if (props.mode !== 'edit' || !props.targetWatcher?.actions) return 0
  return Math.max(0, props.targetWatcher.actions.length - 1)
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
  if (form.value.monitorNodeName) set.add(form.value.monitorNodeName)
  if (form.value.actionNodeName) set.add(form.value.actionNodeName)
  return Array.from(set)
})

const matchedCommandSpec = computed(() => {
  const canon = canonicalizeResourcePath(form.value.actionPath)
  return props.pathSuggestions.find(s => s.path === canon && s.resourceType === 'Command') || null
})

// Extract active path fragment from conditionText for live path filtering
const activeConditionPathQuery = computed(() => {
  const raw = form.value.conditionText || ''
  const matches = raw.match(/\/[^\s,{}()\[\];"'=!<>]*/g)
  if (matches && matches.length > 0) {
    return matches[matches.length - 1].toLowerCase()
  }
  return ''
})

const filteredConditionSuggestions = computed(() => {
  const q = activeConditionPathQuery.value
  const targetNode = form.value.monitorNodeName

  return props.pathSuggestions
    .filter((item) => {
      if (item.resourceType === 'Command') return false
      if (!q || q === '/' || q === '/root' || q === '/root/') return true
      return item.path.toLowerCase().includes(q) || item.path.replace(/^\/root\//, '/').toLowerCase().includes(q)
    })
    .slice()
    .sort((a, b) => {
      const aMatch = a.nodeName === targetNode ? 1 : 0
      const bMatch = b.nodeName === targetNode ? 1 : 0
      if (bMatch !== aMatch) return bMatch - aMatch
      return a.path.localeCompare(b.path, 'zh-CN')
    })
    .slice(0, 35)
})

const filteredActionSuggestions = computed(() => {
  const q = (form.value.actionPath || '').trim().toLowerCase()
  const kind = form.value.actionKind
  const targetNode = form.value.actionNodeName

  return props.pathSuggestions
    .filter((item) => {
      if (kind === 'call') {
        if (item.resourceType !== 'Command' && !(item.resourceType === 'Attribute' && item.readOnly === false)) {
          return false
        }
      } else if (kind === 'fault') {
        if (item.resourceType !== 'Command') return false
      } else if (kind === 'assert') {
        if (item.resourceType === 'Command') return false
      }
      if (!q || q === '/' || q === '/root' || q === '/root/') return true
      return item.path.toLowerCase().includes(q) || item.path.replace(/^\/root\//, '/').toLowerCase().includes(q)
    })
    .slice()
    .sort((a, b) => {
      const aMatch = a.nodeName === targetNode ? 1 : 0
      const bMatch = b.nodeName === targetNode ? 1 : 0
      if (kind === 'fault') {
        const aFault = isFaultActionText(a.path) ? 1 : 0
        const bFault = isFaultActionText(b.path) ? 1 : 0
        if (bFault !== aFault) return bFault - aFault
      }
      if (bMatch !== aMatch) return bMatch - aMatch
      return a.path.localeCompare(b.path, 'zh-CN')
    })
    .slice(0, 35)
})

function generateNextId(prefix: string, extraExcluded: string[] = []): string {
  const used = new Set([...props.existingIds, ...extraExcluded])
  for (let i = 1; i < 999; i++) {
    const candidate = `${prefix}${i}`
    if (!used.has(candidate)) return candidate
  }
  return `${prefix}${Math.floor(100 + Math.random() * 899)}`
}

function extractOwnerNode(pathOrExpr: string): string {
  const m = (pathOrExpr || '').match(/(?:\/root)?\/([^/\s,{}()\[\];"'=!<>]+)/)
  return m && m[1] !== 'root' ? m[1] : ''
}

function formatLiteralForInput(val: any): string {
  if (val === undefined || val === null) return '1'
  if (typeof val === 'string') {
    if (val.startsWith('${') && val.endsWith('}')) return val
    return `"${val}"`
  }
  return String(val)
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

function parseConditionTextToTree(exprRaw: string): Record<string, any> | null {
  const s = exprRaw.trim()
  if (!s) return null

  const findTopLogical = (targetOp: '||' | '&&'): number => {
    let depth = 0
    let inQuote: string | null = null
    for (let i = 0; i < s.length - 1; i++) {
      const ch = s[i]
      if (inQuote) {
        if (ch === '\\') {
          i++
          continue
        }
        if (ch === inQuote) inQuote = null
        continue
      }
      if (ch === '"' || ch === "'") {
        inQuote = ch
        continue
      }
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

  const v2DiffMatch = s.match(/^abs_diff\(\s*([^,]+?)\s*,\s*([^)]+?)\s*\)\s*<=\s*(-?\d+(?:\.\d+)?|\$\{[a-zA-Z_][a-zA-Z0-9_]*\})$/)
  if (v2DiffMatch) {
    const lhs = canonicalizeResourcePath(v2DiffMatch[1].trim())
    const rhsRaw = v2DiffMatch[2].trim()
    const tol = Number.isNaN(Number(v2DiffMatch[3])) ? 25 : Number(v2DiffMatch[3])
    if (rhsRaw.startsWith('/')) {
      return {
        kind: 'compare',
        path: lhs,
        op: 'abs_diff_le',
        expected: { ref_path: canonicalizeResourcePath(rhsRaw), tolerance: tol }
      }
    }
    return {
      kind: 'compare',
      path: lhs,
      op: 'abs_diff_scalar_le',
      expected: { ref_value: parseInputLiteral(rhsRaw), tolerance: tol }
    }
  }

  const diffMatch = s.match(/^(\S+)\s+误差<=\s+(\S+):(-?\d+(?:\.\d+)?|\$\{[a-zA-Z_][a-zA-Z0-9_]*\})$/)
  if (diffMatch) {
    return {
      kind: 'compare',
      path: canonicalizeResourcePath(diffMatch[1]),
      op: 'abs_diff_le',
      expected: {
        ref_path: canonicalizeResourcePath(diffMatch[2]),
        tolerance: Number.isNaN(Number(diffMatch[3])) ? 25 : Number(diffMatch[3])
      }
    }
  }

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

function populateFromExisting(w: EventWatcherSpec) {
  form.value.watcherId = w.watcher_id || generateNextId('W')
  form.value.stage = (w.stage as StageName) || '测试执行'
  const condStr =
    w.condition_text ||
    (w.path ? `${w.path} ${w.op || '=='} ${formatLiteralForInput(w.expected ?? 1)}` : '')
  form.value.conditionText = condStr
  const monOwner = extractOwnerNode(w.path || condStr)
  form.value.monitorNodeName = pickDefaultNodeName(props.nodeOptions, monOwner)
  form.value.delayMs = Math.max(0, Number(w.delay_ms ?? 0))
  form.value.assertRefPath = pickDefaultSuggestionPath(props.pathSuggestions, form.value.monitorNodeName, 'reference')

  const act = Array.isArray(w.actions) && w.actions.length > 0 ? w.actions[0] : null
  if (!act) {
    form.value.actionNodeName = form.value.monitorNodeName
    form.value.actionKind = 'call'
    form.value.actionPath = pickDefaultSuggestionPath(props.pathSuggestions, form.value.actionNodeName, 'command')
    form.value.argsJson = '{}'
    return
  }

  form.value.actionNodeName =
    act.node_name || extractOwnerNode(act.path || '') || form.value.monitorNodeName

  if (act.type === 'assertion') {
    form.value.actionKind = 'assert'
    form.value.actionPath =
      act.path || pickDefaultSuggestionPath(props.pathSuggestions, form.value.actionNodeName, 'readable')
    form.value.assertOp = act.op || '=='
    if (form.value.assertOp === 'abs_diff_le' && act.expected && typeof act.expected === 'object') {
      form.value.assertRefPath = act.expected.ref_path || form.value.assertRefPath
      form.value.assertTolerance = Number(act.expected.tolerance ?? 25)
    } else {
      form.value.assertExpected = formatLiteralForInput(act.expected ?? 1)
    }
    form.value.assertMode = (act.mode as 'immediate' | 'within' | 'hold') || 'immediate'
    form.value.assertTimingMs =
      form.value.assertMode === 'hold'
        ? Number(act.hold_ms ?? 2000)
        : Number(act.within_ms ?? 5000)
  } else if (act.action === 'wait') {
    form.value.actionKind = 'wait'
    form.value.waitMs = Number(act.duration_ms ?? 1000)
  } else if (act.category === 'fault') {
    form.value.actionKind = 'fault'
    form.value.actionPath =
      act.path || pickDefaultSuggestionPath(props.pathSuggestions, form.value.actionNodeName, 'fault')
    form.value.argsJson = JSON.stringify(
      act.args || { delay_ms: 100, jitter_ms: 15, loss_pct: 5.0, duration_ms: 4000 },
      null,
      2
    )
  } else {
    form.value.actionKind = 'call'
    form.value.actionPath =
      act.path || pickDefaultSuggestionPath(props.pathSuggestions, form.value.actionNodeName, 'command')
    form.value.argsJson = JSON.stringify(act.args || {}, null, 2)
  }
}

function populateForNew() {
  const defaultNode = pickDefaultNodeName(props.nodeOptions)
  const defaultReadable = pickDefaultSuggestionPath(props.pathSuggestions, defaultNode, 'readable')
  form.value.watcherId = generateNextId('W')
  const defaultExecStage =
    effectiveStageOptions.value.find(s => s !== '环境准备' && s !== '环境清理') ||
    effectiveStageOptions.value[0] ||
    '测试执行'
  form.value.stage = defaultExecStage
  form.value.monitorNodeName = defaultNode
  form.value.conditionText = `${defaultReadable} == 1`
  form.value.delayMs = 200
  form.value.actionNodeName = defaultNode
  form.value.actionKind = 'call'

  const defaultCmd = props.pathSuggestions.find(
    s => s.nodeName === defaultNode && s.resourceType === 'Command' && !s.path.includes('注入')
  )
  form.value.actionPath =
    defaultCmd?.path || pickDefaultSuggestionPath(props.pathSuggestions, defaultNode, 'command')
  form.value.argsJson = '{}'
  if (defaultCmd) {
    fillDefaultCommandParamsFor(defaultCmd)
  }
  form.value.assertOp = '=='
  form.value.assertExpected = '1'
  form.value.assertRefPath = pickDefaultSuggestionPath(props.pathSuggestions, defaultNode, 'reference')
  form.value.assertMode = 'within'
  form.value.assertTimingMs = 5000
  form.value.waitMs = 1000
}

watch(
  () => [props.visible, props.mode, props.targetWatcher] as const,
  ([vis]) => {
    if (!vis) return
    validationError.value = ''
    showCondDropdown.value = false
    showActionDropdown.value = false
    if (props.mode === 'edit' && props.targetWatcher) {
      populateFromExisting(props.targetWatcher)
    } else {
      populateForNew()
    }
  },
  { immediate: true }
)

function badgeLabel(rt: string): string {
  if (rt === 'Command') return '命令'
  if (rt === 'Attribute') return '属性'
  if (rt === 'TableQuery') return '表查询'
  return '数据表'
}

function insertConditionPath(p: string) {
  const owner = extractOwnerNode(p)
  if (owner && mergedNodeOptions.value.includes(owner)) {
    form.value.monitorNodeName = owner
  }
  const cur = form.value.conditionText.trim()
  if (!cur) {
    form.value.conditionText = `${p} == 1`
  } else if (/(&&|\|\|)\s*\/?r?o?o?t?[^\s=!<>]*$/.test(cur)) {
    form.value.conditionText = cur.replace(/(&&|\|\|)\s*\/?r?o?o?t?[^\s=!<>]*$/, `$1 ${p} == 1`)
  } else {
    const replaced = cur.replace(
      /^\/root\/[^\s=!<>[\]]+(?:\[[^\]]+\](?:\.[^\s=!<>]+)?)?/,
      p
    )
    form.value.conditionText = replaced !== cur ? replaced : `${p} == 1`
  }
  showCondDropdown.value = false
}

function applyActionPath(p: string) {
  form.value.actionPath = p
  const owner = extractOwnerNode(p)
  if (owner && mergedNodeOptions.value.includes(owner)) {
    form.value.actionNodeName = owner
  }
  showActionDropdown.value = false
}

function applyActionSuggestion(item: ResourcePathSuggestion) {
  applyActionPath(item.path)
  if (item.resourceType === 'Command') {
    fillDefaultCommandParamsFor(item)
  }
}

function onActionNodeOrKindChange() {
  const k = form.value.actionKind
  const n = pickDefaultNodeName(props.nodeOptions, form.value.actionNodeName)
  if (k === 'fault') {
    if (!form.value.actionPath.startsWith(`/root/${n}/`) || !form.value.actionPath.includes('故障')) {
      form.value.actionPath = pickDefaultSuggestionPath(props.pathSuggestions, n, 'fault')
      form.value.argsJson = JSON.stringify(
        { delay_ms: 100, jitter_ms: 15, loss_pct: 5.0, duration_ms: 4000 },
        null,
        2
      )
    }
  } else if (k === 'call') {
    if (!form.value.actionPath.startsWith(`/root/${n}/`)) {
      const candidate = props.pathSuggestions.find(
        s => s.nodeName === n && s.resourceType === 'Command' && !s.path.includes('注入')
      )
      form.value.actionPath = candidate?.path || pickDefaultSuggestionPath(props.pathSuggestions, n, 'command')
      if (candidate) fillDefaultCommandParamsFor(candidate)
      else form.value.argsJson = '{}'
    }
  } else if (k === 'assert') {
    if (!form.value.actionPath.startsWith(`/root/${n}/`)) {
      form.value.actionPath = pickDefaultSuggestionPath(props.pathSuggestions, n, 'readable')
    }
  }
}

function fillDefaultCommandParamsFor(spec: ResourcePathSuggestion) {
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

function fillDefaultCommandParams() {
  if (matchedCommandSpec.value) {
    fillDefaultCommandParamsFor(matchedCommandSpec.value)
  }
}

function hideCondDropdownSoon() {
  if (condBlurTimer) clearTimeout(condBlurTimer)
  condBlurTimer = setTimeout(() => {
    showCondDropdown.value = false
  }, 160)
}

function hideActionDropdownSoon() {
  if (actBlurTimer) clearTimeout(actBlurTimer)
  actBlurTimer = setTimeout(() => {
    showActionDropdown.value = false
  }, 160)
}

function resolveUniqueActionStepId(wid: string): string {
  const oldWid = props.mode === 'edit' ? props.targetWatcher?.watcher_id : ''
  const oldActId =
    props.mode === 'edit' ? props.targetWatcher?.actions?.[0]?.step_id : ''

  if (oldActId && oldWid === wid && oldActId !== wid) {
    return oldActId
  }

  const used = new Set(
    props.existingIds.filter(
      id => id !== oldWid && id !== oldActId
    )
  )
  used.add(wid)

  const preferred = `${wid}_ACT`
  if (!used.has(preferred)) return preferred
  for (let i = 1; i < 999; i++) {
    const cand = `${wid}_ACT_${i}`
    if (!used.has(cand)) return cand
  }
  return `${wid}_ACT_${Date.now() % 1000}`
}

function handleConfirm() {
  validationError.value = ''
  const f = form.value
  const wid = f.watcherId.trim()

  if (!wid || !/^[a-zA-Z0-9_\u4e00-\u9fff-]+$/.test(wid)) {
    validationError.value = '触发器 ID 不能为空，且仅允许包含字母、数字、下划线或中文字符'
    return
  }

  const oldWid = props.mode === 'edit' ? props.targetWatcher?.watcher_id : ''
  const oldActId = props.mode === 'edit' ? props.targetWatcher?.actions?.[0]?.step_id : ''
  const isDup = props.existingIds.some(
    eid => eid === wid && eid !== oldWid && eid !== oldActId
  )
  if (isDup) {
    validationError.value = `标识符 [${wid}] 与当前用例中已有步骤或触发器 ID 冲突，请更换唯一标识`
    return
  }

  const condText = f.conditionText.trim()
  if (!condText) {
    validationError.value = '触发条件表达式不能为空'
    return
  }
  const parsedCond = parseConditionTextToTree(condText)
  if (!parsedCond) {
    validationError.value =
      '触发条件表达式语法无效，示例: /root/<节点名>/主机与进程监控/主机CPU占用率 >= 0'
    return
  }

  const delayMs = Math.max(0, Math.round(Number(f.delayMs) || 0))
  const actStepId = resolveUniqueActionStepId(wid)
  const actNode = pickDefaultNodeName(props.nodeOptions, f.actionNodeName.trim())
  let primaryAction: EventWatcherActionSpec

  if (f.actionKind === 'call' || f.actionKind === 'fault') {
    const p = canonicalizeResourcePath(f.actionPath.trim())
    if (!p.startsWith('/root/')) {
      validationError.value = '响应动作资源路径必须以 /<节点名>/ 或 /root/<节点名>/ 开头'
      return
    }
    const pathOwner = extractOwnerNode(p)
    if (pathOwner && pathOwner !== actNode) {
      validationError.value = `响应动作目标节点 [${actNode}] 与命令路径所属节点 [${pathOwner}] 不一致`
      return
    }
    let parsedArgs: Record<string, any> = {}
    try {
      parsedArgs = JSON.parse(f.argsJson.trim() || '{}')
      if (typeof parsedArgs !== 'object' || parsedArgs === null || Array.isArray(parsedArgs)) {
        throw new Error('参数必须为 JSON 对象 { ... }')
      }
    } catch (e: any) {
      validationError.value = `动作参数 JSON 格式错误: ${e.message}`
      return
    }

    const isFault =
      f.actionKind === 'fault' ||
      p.includes('/网络链路控制/注入') ||
      p.includes('/进程与容器控制/暂停') ||
      p.includes('/故障注入控制/注入') ||
      p.includes('/故障注入控制/暂停')
    if (isFault && parsedArgs.duration_ms !== undefined) {
      const dms = Number(parsedArgs.duration_ms)
      if (!Number.isFinite(dms) || dms < 500 || dms > 300000) {
        validationError.value = '故障注入动作 duration_ms 必须处于 [500, 300000]ms 安全范围内'
        return
      }
    }

    const shortCmd = p.split('/').pop() || p
    primaryAction = {
      step_id: actStepId,
      name: `${f.actionKind === 'fault' ? '注入故障' : '执行'}: ${shortCmd}`,
      node_name: actNode,
      type: 'task',
      action: 'command',
      category: f.actionKind === 'fault' ? 'fault' : 'command',
      path: p,
      args: parsedArgs,
      ...({ operations: [{ action: 'exec', category: f.actionKind === 'fault' ? 'fault' : 'command', path: p, args: parsedArgs }] } as any)
    }
  } else if (f.actionKind === 'assert') {
    const p = canonicalizeResourcePath(f.actionPath.trim())
    if (!p.startsWith('/root/')) {
      validationError.value = '断言观测资源路径必须以 /<节点名>/ 或 /root/<节点名>/ 开头'
      return
    }
    let ctree: Record<string, any>
    let assertCondText = ''
    let expectedVal: any = true

    if (f.assertOp === 'abs_diff_le') {
      const refP = canonicalizeResourcePath(f.assertRefPath.trim())
      if (!refP.startsWith('/root/')) {
        validationError.value = '跨节点误差比对参考路径必须以 /<节点名>/ 或 /root/<节点名>/ 开头'
        return
      }
      const tol = Number(f.assertTolerance)
      if (!Number.isFinite(tol) || tol < 0) {
        validationError.value = '允许误差阈值必须为非负数值'
        return
      }
      expectedVal = { ref_path: refP, tolerance: tol }
      ctree = { kind: 'compare', path: p, op: 'abs_diff_le', expected: expectedVal }
      assertCondText = `abs_diff(${p.replace(/^\/root\//, '/')}, ${refP.replace(/^\/root\//, '/')}) <= ${tol}`
    } else {
      expectedVal = parseInputLiteral(f.assertExpected)
      ctree = { kind: 'compare', path: p, op: f.assertOp, expected: expectedVal }
      assertCondText = `${p.replace(/^\/root\//, '/')} ${f.assertOp} ${f.assertExpected.trim() || '1'}`
    }

    const tms = Math.max(100, Math.round(Number(f.assertTimingMs) || 5000))
    primaryAction = {
      step_id: actStepId,
      name: `断言 ${assertCondText}`,
      node_name: actNode,
      type: 'assertion',
      mode: f.assertMode,
      condition_tree: ctree,
      condition_text: assertCondText,
      path: p,
      op: f.assertOp,
      expected: expectedVal,
      within_ms: tms,
      hold_ms: tms
    }
  } else {
    const waitMs = Math.max(10, Math.round(Number(f.waitMs) || 1000))
    primaryAction = {
      step_id: actStepId,
      name: `等待 ${waitMs}ms`,
      node_name: actNode,
      type: 'step',
      action: 'wait',
      duration_ms: waitMs
    }
  }

  const preservedTailActions =
    props.mode === 'edit' && Array.isArray(props.targetWatcher?.actions) && props.targetWatcher!.actions.length > 1
      ? props.targetWatcher!.actions.slice(1)
      : []

  const watcherOut: EventWatcherSpec = {
    watcher_id: wid,
    stage: f.stage,
    condition_text: condText,
    delay_ms: delayMs,
    max_triggers: props.targetWatcher?.max_triggers ?? 1,
    actions: [primaryAction, ...preservedTailActions]
  }
  delete (watcherOut as Record<string, any>).condition_tree

  emit('submit', watcherOut)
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
  z-index: var(--z-modal-top, 1100);
}

.watcher-modal {
  width: 650px;
  max-width: 95vw;
  max-height: 90vh;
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
  gap: 12px;
}

.sec-box {
  padding: 11px 13px;
  background: #F8FAFC;
  border: 1px solid #E2E8F0;
  border-radius: var(--radius);
  display: flex;
  flex-direction: column;
  gap: 10px;
}

.sec-title {
  font-size: 12.5px;
  font-weight: 700;
  color: #0F172A;
  display: flex;
  align-items: center;
  justify-content: space-between;
}

.extra-note {
  font-size: 11px;
  font-weight: 500;
  color: #B45309;
}

.form-grid-2 {
  display: grid;
  grid-template-columns: 1fr 1fr;
  gap: 10px;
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
  gap: 8px;
}

.field-hint {
  font-size: 11px;
  color: #64748B;
  line-height: 1.45;
}

.field-hint code {
  color: #0F766E;
  background: #EEF2F6;
  padding: 1px 5px;
  border-radius: 3px;
  font-family: var(--font-mono);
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
  flex-shrink: 0;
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
  width: 90px;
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
  z-index: 35;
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
