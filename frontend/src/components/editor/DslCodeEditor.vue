<template>
  <div class="dsl-editor-root" ref="rootEl">
    <!-- Left Synchronized Line Number & Error Marker Gutter -->
    <div class="line-gutter" ref="gutterEl">
      <div class="gutter-inner" :style="{ transform: `translateY(${-scrollTop}px)` }">
        <div
          v-for="ln in lineCount"
          :key="ln"
          class="gutter-row"
          :class="[
            gutterRowClass(ln),
            {
              'is-highlighted': activeHighlightLine === ln,
              'is-paused-line': pausedLine === ln,
              'is-exec-line': executingLine === ln && pausedLine !== ln,
              'can-bp': Boolean(breakpointLineMap && breakpointLineMap[ln])
            }
          ]"
          :data-line="ln"
          @mouseenter="onGutterEnter($event, ln)"
          @mouseleave="hoveredDiag = null"
          @click="onGutterClick(ln)"
        >
          <span
            v-if="breakpointLineMap && breakpointLineMap[ln]"
            class="bp-gutter-dot"
            :class="{ active: breakpointLineMap[ln].active }"
            :title="`点击切换步骤 [${breakpointLineMap[ln].stepId}] 单步断点`"
            @click.stop="onToggleLineBp(ln)"
          ></span>
          <span
            v-else-if="diagMap.has(ln)"
            class="diag-dot"
            :class="lineSeverity(ln)"
          ></span>
          <span v-if="pausedLine === ln" class="exec-ptr paused" title="当前断点暂停行">⏸</span>
          <span v-else-if="executingLine === ln" class="exec-ptr running" title="当前执行步骤行">▶</span>
          <span class="ln-num">{{ ln }}</span>
        </div>
      </div>
    </div>

    <!-- Right Dual-Layer Code Viewport -->
    <div class="code-viewport" ref="viewportEl">
      <!-- Backdrop Layer: Error Line Shading + Syntax Highlighted Pre -->
      <div class="highlight-backdrop" ref="backdropEl" aria-hidden="true">
        <div
          class="error-lines-layer"
          :style="{ transform: `translateY(${-scrollTop}px)` }"
        >
          <div
            v-if="pausedLine && pausedLine > 0"
            class="paused-line-band"
            :style="{ top: `${PAD_TOP + (pausedLine - 1) * LINE_HEIGHT}px` }"
          ></div>
          <div
            v-else-if="executingLine && executingLine > 0"
            class="executing-line-band"
            :style="{ top: `${PAD_TOP + (executingLine - 1) * LINE_HEIGHT}px` }"
          ></div>
          <div
            v-if="activeHighlightLine > 0"
            class="active-line-band"
            :data-line="activeHighlightLine"
            :style="{ top: `${PAD_TOP + (activeHighlightLine - 1) * LINE_HEIGHT}px` }"
          ></div>
          <div
            v-for="[ln, dlist] in diagEntries"
            :key="'err-bg-' + ln"
            class="error-line-band"
            :class="dlist.some(d => d.severity === 'error') ? 'is-error' : 'is-warning'"
            :style="{ top: `${10 + (ln - 1) * LINE_HEIGHT}px` }"
          ></div>
        </div>
        <pre
          class="highlight-pre"
          :style="{ transform: `translate(${-scrollLeft}px, ${-scrollTop}px)` }"
          v-html="highlightedHtml"
        ></pre>
      </div>

      <!-- Foreground Interactive Textarea -->
      <textarea
        ref="textareaEl"
        class="code-input"
        :value="modelValue"
        :placeholder="placeholder"
        spellcheck="false"
        autocomplete="off"
        autocorrect="off"
        autocapitalize="off"
        @input="onInput"
        @scroll="syncScroll"
        @keydown="onKeyDown"
        @keyup="onCursorActivity"
        @click="onCursorActivity"
        @blur="onBlur"
      ></textarea>

      <!-- Hidden Monospace Width Measurer for CJK + ASCII Caret Positioning -->
      <span ref="measureEl" class="mono-measurer" aria-hidden="true"></span>

      <!-- Floating /root/... Resource Path Autocomplete Dropdown -->
      <div
        v-if="acVisible && acItems.length > 0"
        class="ac-popup"
        :style="{ top: `${acPos.top}px`, left: `${acPos.left}px` }"
      >
        <div class="ac-header">
          <span>全局资源树路径补全 ({{ acItems.length }})</span>
          <span class="ac-key-hint">↑↓ 选择 · Enter/Tab 补全 · Esc 关闭</span>
        </div>
        <div class="ac-list" ref="acListEl">
          <div
            v-for="(item, idx) in acItems"
            :key="item.path"
            class="ac-item"
            :class="{ active: idx === acIndex }"
            @mouseenter="acIndex = idx"
            @mousedown.prevent="applySuggestion(item)"
          >
            <span class="ac-badge" :class="item.resourceType">
              {{ resourceBadgeText(item.resourceType) }}
            </span>
            <div class="ac-main">
              <div class="ac-path">{{ item.path }}</div>
              <div class="ac-meta">
                <span class="ac-node">[{{ item.nodeName }}]</span>
                <span>{{ sanitizeDisplayText(item.detail) }}</span>
              </div>
            </div>
          </div>
        </div>
      </div>
    </div>

    <!-- Floating Hover Diagnostic Tooltip -->
    <div
      v-if="hoveredDiag"
      class="gutter-tooltip"
      :style="{ top: `${hoveredDiag.top}px`, left: `${hoveredDiag.left}px` }"
    >
      <div
        v-for="(d, idx) in hoveredDiag.items"
        :key="idx"
        class="gt-item"
        :class="d.severity"
      >
        <strong>
          第 {{ d.line }} 行<template v-if="d.column"> 第 {{ d.column }} 列</template>
          ({{ d.severity === 'error' ? '错误' : '告警' }}):
        </strong>
        <span>{{ sanitizeDisplayText(d.message) }}</span>
      </div>
    </div>
  </div>
</template>

<script setup lang="ts">
import { ref, computed, nextTick, watch } from 'vue'
import type { CompilerDiagnostic, ResourcePathSuggestion } from '@/types/platform'
import { sanitizeDisplayText } from '@/utils/displayFormatters'

const LINE_HEIGHT = 20
const PAD_TOP = 10
const PAD_LEFT = 12

const props = withDefaults(
  defineProps<{
    modelValue: string
    diagnostics?: CompilerDiagnostic[]
    suggestions?: ResourcePathSuggestion[]
    placeholder?: string
    highlightedLine?: number
    breakpointLineMap?: Record<number, { stepId: string; active: boolean }>
    executingLine?: number
    pausedLine?: number
  }>(),
  {
    diagnostics: () => [],
    suggestions: () => [],
    placeholder: '// 在此输入 TestFlowDSL v2 测试编排脚本，输入 / 自动补全资源树路径...',
    highlightedLine: 0,
    breakpointLineMap: () => ({}),
    executingLine: 0,
    pausedLine: 0
  }
)

const emit = defineEmits<{
  'update:modelValue': [val: string]
  blur: []
  'cursor-line': [line: number]
  'toggle-breakpoint': [stepId: string, line: number]
}>()

function onToggleLineBp(ln: number) {
  const entry = props.breakpointLineMap?.[ln]
  if (entry?.stepId) {
    emit('toggle-breakpoint', entry.stepId, ln)
  }
}

const rootEl = ref<HTMLElement | null>(null)
const gutterEl = ref<HTMLElement | null>(null)
const viewportEl = ref<HTMLElement | null>(null)
const backdropEl = ref<HTMLElement | null>(null)
const textareaEl = ref<HTMLTextAreaElement | null>(null)
const measureEl = ref<HTMLElement | null>(null)
const acListEl = ref<HTMLElement | null>(null)

const scrollTop = ref(0)
const scrollLeft = ref(0)

// Autocomplete state
const acVisible = ref(false)
const acQuery = ref('')
const acTokenStart = ref(0)
const acTokenEnd = ref(0)
const acLineContext = ref('')
const acEnclosingTaskNode = ref('')
const acIndex = ref(0)
const acPos = ref({ top: 34, left: 16 })

// Hover diagnostic tooltip
const hoveredDiag = ref<{
  line: number
  top: number
  left: number
  items: CompilerDiagnostic[]
} | null>(null)

const lineCount = computed(() => {
  if (!props.modelValue) return 1
  let cnt = 1
  for (let i = 0; i < props.modelValue.length; i++) {
    if (props.modelValue.charCodeAt(i) === 10) cnt++
  }
  return cnt
})

const activeHighlightLine = computed(() => {
  const ln = Number(props.highlightedLine || 0)
  if (!Number.isFinite(ln) || ln < 1) return 0
  return Math.min(lineCount.value, Math.floor(ln))
})

const diagMap = computed(() => {
  const m = new Map<number, CompilerDiagnostic[]>()
  for (const d of props.diagnostics || []) {
    const ln = Math.max(1, Number(d.line) || 1)
    const arr = m.get(ln)
    if (arr) arr.push(d)
    else m.set(ln, [d])
  }
  return m
})

const diagEntries = computed(() => Array.from(diagMap.value.entries()))

function lineSeverity(ln: number): 'error' | 'warning' {
  const items = diagMap.value.get(ln)
  if (!items) return 'warning'
  return items.some(d => d.severity === 'error') ? 'error' : 'warning'
}

function gutterRowClass(ln: number) {
  const items = diagMap.value.get(ln)
  if (!items) return ''
  return items.some(d => d.severity === 'error') ? 'has-error' : 'has-warning'
}

function onGutterEnter(ev: MouseEvent, ln: number) {
  const items = diagMap.value.get(ln)
  if (!items || !rootEl.value) {
    hoveredDiag.value = null
    return
  }
  const rootRect = rootEl.value.getBoundingClientRect()
  const rowRect = (ev.currentTarget as HTMLElement).getBoundingClientRect()
  hoveredDiag.value = {
    line: ln,
    top: Math.max(4, Math.min(rootRect.height - 48, rowRect.top - rootRect.top)),
    left: 56,
    items
  }
}

function escapeHtml(raw: string): string {
  return raw
    .replace(/&/g, '&amp;')
    .replace(/</g, '&lt;')
    .replace(/>/g, '&gt;')
}

function highlightStringInnerParams(strLiteral: string): string {
  const paramRe = /\$\{[a-zA-Z_][a-zA-Z0-9_]*\}/g
  let out = ''
  let last = 0
  let m: RegExpExecArray | null
  while ((m = paramRe.exec(strLiteral)) !== null) {
    if (m.index > last) {
      out += escapeHtml(strLiteral.slice(last, m.index))
    }
    out += `<span class="tok-param">${escapeHtml(m[0])}</span>`
    last = m.index + m[0].length
  }
  if (last < strLiteral.length) {
    out += escapeHtml(strLiteral.slice(last))
  }
  return `<span class="tok-str">${out}</span>`
}

// Single-pass deterministic tokenizer for TestFlowDSL v2 (.tdsl) script highlighting
const MASTER_TOKEN_RE = new RegExp(
  [
    // 1. Block or single-line comments (#, //, --, /* ... */)
    '(?<comment>\\/\\*[\\s\\S]*?\\*\\/|(?:#|\\/\\/|--).*$)',
    // 2. Quoted strings ("..." or '...')
    '(?<str>"(?:[^"\\\\\\r\\n]|\\\\.)*"|\'(?:[^\'\\\\\\r\\n]|\\\\.)*\')',
    // 3. Parameter reference (${param}, ${param}ms, ${param}s)
    '(?<param>\\$\\{[a-zA-Z_][a-zA-Z0-9_]*\\}(?:ms|s)?)',
    // 4. DRMS-style global & node-local resource tree paths (/节点/被测软件/..., /测试站组件/..., /root/...)
    '(?<path>(?:\\/root(?:\\/(?:[^\\s/,{}()\\[\\];"\']|\\$\\{[a-zA-Z_][a-zA-Z0-9_]*\\})+)+|\\/(?:测试站组件|被测软件|(?:\\[[^\\]/\\r\\n]+\\]|(?:[^\\s/,{}()\\[\\];"\'=!<>*+-]|\\$\\{[a-zA-Z_][a-zA-Z0-9_]*\\})+)\\/(?:测试站组件|被测软件))(?:\\/(?:[^\\s/,{}()\\[\\];"\']|\\$\\{[a-zA-Z_][a-zA-Z0-9_]*\\})+)*)(?:\\.#rowCount|\\[[^\\]\\r\\n]+\\](?:\\.[^\\s/,{}()\\[\\];"\']+)*)?)',
    // 5. Structural & control-flow keywords (English v2 + legacy compat)
    '(?<kwStruct>\\b(?:case|role|param|setup|phase|cleanup|budget|target|host|subscribe|from|period|start|before|duration|setup_budget|until|when|delay|retrieve|parallel|if|else|optional)\\b|并发步骤|并发|环境准备|测试执行|环境清理|用例|参数|阶段|采样|周期|如果|否则|当|延迟)',
    // 6. Legacy fault keyword
    '(?<kwFault>注入故障)',
    // 7. Assertion & timing constraint keywords
    '(?<kwAssert>\\b(?:assert|within|hold|observe|abs_diff|item)\\b|扩展观察|观察|断言|限时|保持|误差<=)',
    // 8. Task, local op & wait keywords
    '(?<kwAction>\\b(?:task|on|window|after|sync|exec|with|guard|wait|timeout|contains)\\b|等待直到|等待|时间窗口|窗口|DRMS语句|步骤|调用|超时|相对|依赖|包含)',
    // 9. Duration literals (ms/s), booleans, numbers
    '(?<lit>\\b\\d+(?:\\.\\d+)?(?:ms|s)\\b|\\b(?:true|false|null)\\b|-?\\b\\d+(?:\\.\\d+)?\\b)',
    // 10. Operators
    '(?<op>->|&&|\\|\\||==|!=|>=|<=)'
  ].join('|'),
  'gm'
)

const highlightedHtml = computed(() => {
  const src = props.modelValue || ''
  if (!src) return ' '
  MASTER_TOKEN_RE.lastIndex = 0
  let html = ''
  let lastIdx = 0
  let match: RegExpExecArray | null

  while ((match = MASTER_TOKEN_RE.exec(src)) !== null) {
    if (match.index > lastIdx) {
      html += escapeHtml(src.slice(lastIdx, match.index))
    }
    const g = match.groups || {}
    const tok = match[0]
    if (g.comment !== undefined) {
      html += `<span class="tok-comment">${escapeHtml(tok)}</span>`
    } else if (g.str !== undefined) {
      html += highlightStringInnerParams(tok)
    } else if (g.param !== undefined) {
      html += `<span class="tok-param">${escapeHtml(tok)}</span>`
    } else if (g.path !== undefined) {
      html += `<span class="tok-path">${escapeHtml(tok)}</span>`
    } else if (g.kwStruct !== undefined) {
      html += `<span class="tok-kw-struct">${escapeHtml(tok)}</span>`
    } else if (g.kwFault !== undefined) {
      html += `<span class="tok-kw-fault">${escapeHtml(tok)}</span>`
    } else if (g.kwAssert !== undefined) {
      html += `<span class="tok-kw-assert">${escapeHtml(tok)}</span>`
    } else if (g.kwAction !== undefined) {
      html += `<span class="tok-kw-action">${escapeHtml(tok)}</span>`
    } else if (g.lit !== undefined) {
      html += `<span class="tok-lit">${escapeHtml(tok)}</span>`
    } else if (g.op !== undefined) {
      html += `<span class="tok-op">${escapeHtml(tok)}</span>`
    } else {
      html += escapeHtml(tok)
    }
    lastIdx = match.index + tok.length
  }

  if (lastIdx < src.length) {
    html += escapeHtml(src.slice(lastIdx))
  }
  // Ensure trailing newline renders full empty line height in <pre>
  if (src.endsWith('\n')) {
    html += ' '
  }
  return html
})

function detectEnclosingTaskNode(srcBeforeCursor: string): string {
  const lines = srcBeforeCursor.split(/\r?\n/)
  const blockStack: Array<{ isTask: boolean; node: string }> = []
  for (const rawLine of lines) {
    const line = rawLine.replace(/(?:#|\/\/|--).*$/, '')
    const taskMatch = line.match(/\btask\b(?:\s+[^\s]+)?\s+\bon\s+(?:\[\s*([^,\]\s]+)|("[^"]+"|\$\{[A-Za-z_][A-Za-z0-9_]*\}|[^\s,{]+))/)
    let pendingTaskNode = ''
    if (taskMatch) {
      pendingTaskNode = (taskMatch[1] || taskMatch[2] || '').replace(/^"|"$/g, '').trim()
    }
    for (let i = 0; i < line.length; i++) {
      const ch = line[i]
      if (ch === '{') {
        if (pendingTaskNode) {
          blockStack.push({ isTask: true, node: pendingTaskNode })
          pendingTaskNode = ''
        } else {
          blockStack.push({ isTask: false, node: '' })
        }
      } else if (ch === '}') {
        if (blockStack.length > 0) blockStack.pop()
      }
    }
  }
  for (let i = blockStack.length - 1; i >= 0; i--) {
    if (blockStack[i].isTask) return blockStack[i].node
  }
  return ''
}

function toShortGlobalPath(fullRootPath: string): string {
  return fullRootPath.startsWith('/root/') ? fullRootPath.slice(5) : fullRootPath
}

function toLocalRelPath(fullRootPath: string): string {
  if (fullRootPath.startsWith('/root/')) {
    const rest = fullRootPath.slice(6)
    const slash = rest.indexOf('/')
    return slash >= 0 ? rest.slice(slash) : `/${rest}`
  }
  return fullRootPath
}

// Rank and filter resource path suggestions based on typed prefix & enclosing task/phase scope
const acItems = computed<ResourcePathSuggestion[]>(() => {
  if (!acVisible.value || !acQuery.value.startsWith('/')) return []
  const q = acQuery.value.toLowerCase()
  const useLegacyRoot = q.startsWith('/root')
  const lineCtx = acLineContext.value
  const taskNode = acEnclosingTaskNode.value
  const useLocalTaskPath =
    !useLegacyRoot &&
    (Boolean(taskNode) ||
      q.startsWith('/测试站组件') ||
      q.startsWith('/被测软件') ||
      /\b(?:exec|guard)\b/.test(lineCtx))

  const bracketMatch = lineCtx.match(/\[([^\[\]\r\n]+)\]/)
  const concreteTaskNode = taskNode && !taskNode.startsWith('${') ? taskNode : ''
  const preferredNode =
    concreteTaskNode || (bracketMatch ? bracketMatch[1].replace(/^"|"$/g, '').trim() : '')

  const preferFault = lineCtx.includes('注入故障')
  const preferCommand =
    preferFault ||
    /\bexec\b/.test(lineCtx) ||
    lineCtx.includes('调用')
  const preferReadable =
    /\b(?:assert|guard|wait|if|when|subscribe|from|retrieve|abs_diff)\b/.test(lineCtx) ||
    lineCtx.includes('断言') ||
    lineCtx.includes('等待直到') ||
    lineCtx.includes('如果') ||
    lineCtx.includes('当') ||
    lineCtx.includes('采样')

  const tail = useLegacyRoot ? (q.length > 6 ? q.slice(6) : '') : (q.length > 1 ? q.slice(1) : '')
  const scored: { item: ResourcePathSuggestion; score: number }[] = []
  const seenDisplayPaths = new Set<string>()

  for (const item of props.suggestions) {
    if (useLocalTaskPath && concreteTaskNode && item.nodeName !== concreteTaskNode) {
      continue
    }
    if (/\bexec\b/.test(lineCtx) && item.resourceType !== 'Command') {
      continue
    }
    if (/\bguard\b/.test(lineCtx) && item.resourceType === 'Command') {
      continue
    }

    const displayPath = useLegacyRoot
      ? item.path
      : useLocalTaskPath
        ? toLocalRelPath(item.path)
        : toShortGlobalPath(item.path)
    const dedupKey = `${displayPath}::${useLocalTaskPath ? concreteTaskNode || item.nodeName : item.nodeName}`
    if (seenDisplayPaths.has(dedupKey)) continue

    const pLow = displayPath.toLowerCase()
    const fullLow = item.path.toLowerCase()
    const isPrefix = pLow.startsWith(q) || fullLow.startsWith(q)
    const isSubstr = !isPrefix && tail.length > 0 && (pLow.includes(tail) || fullLow.includes(tail))
    if (!isPrefix && !isSubstr) continue

    let score = pLow.startsWith(q) ? 105 : isPrefix ? 95 : 45
    if (preferredNode && item.nodeName === preferredNode && !lineCtx.includes('abs_diff')) {
      score += 35
    }
    if (preferFault) {
      if (item.resourceType === 'Command' && item.path.includes('网络链路控制')) score += 40
      else if (item.resourceType === 'Command') score += 15
    } else if (preferCommand) {
      if (item.resourceType === 'Command') score += 32
      else if (item.resourceType === 'Attribute' && item.readOnly === false) score += 15
    } else if (preferReadable) {
      if (item.resourceType === 'Attribute' || item.resourceType === 'TableQuery') score += 28
      else if (item.resourceType.includes('DataTable')) score += 20
    }

    seenDisplayPaths.add(dedupKey)
    scored.push({
      item: {
        ...item,
        path: displayPath
      },
      score
    })
  }

  scored.sort((a, b) => {
    if (b.score !== a.score) return b.score - a.score
    return a.item.path.localeCompare(b.item.path, 'zh-CN')
  })

  return scored.slice(0, 45).map(s => s.item)
})

watch(acItems, (list) => {
  if (acIndex.value >= list.length) {
    acIndex.value = 0
  }
})

function resourceBadgeText(rt: string): string {
  if (rt === 'Command') return '命令'
  if (rt === 'Attribute') return '属性'
  if (rt === 'TableQuery') return '表查询'
  if (rt.includes('DataTable')) return '数据表'
  return rt
}

function measureMonoWidth(text: string): number {
  if (!measureEl.value) return text.length * 7.6
  measureEl.value.textContent = text
  return measureEl.value.getBoundingClientRect().width
}

function evaluateAutocomplete() {
  const ta = textareaEl.value
  if (!ta) {
    acVisible.value = false
    return
  }
  const pos = ta.selectionStart ?? 0
  if (pos !== (ta.selectionEnd ?? 0)) {
    acVisible.value = false
    return
  }

  const val = ta.value
  const lineStart = val.lastIndexOf('\n', pos - 1) + 1
  const lineBeforeCursor = val.slice(lineStart, pos)

  // Match trailing resource path token (/节点/..., /测试站组件/..., /被测软件/..., or /root/...) right before caret
  const m = lineBeforeCursor.match(/(?:^|[\s(,\[=#])(\/(?![/*])[^\s,{}()";']*)$/)
  if (!m) {
    acVisible.value = false
    return
  }

  const prefix = m[1]
  const lineCtx = lineBeforeCursor.slice(0, lineBeforeCursor.length - prefix.length)
  if (prefix === '/' && !/\b(?:exec|guard|assert|wait|retrieve|from|when|if|abs_diff)\b/.test(lineCtx) && !/^\s*$/.test(lineCtx)) {
    acVisible.value = false
    return
  }
  // Collect token end (if user is editing in middle of existing path segment)
  let endPos = pos
  while (endPos < val.length && !/[\s,{}()";'\r\n]/.test(val[endPos])) {
    endPos++
  }

  acQuery.value = prefix
  acTokenStart.value = pos - prefix.length
  acTokenEnd.value = endPos
  acLineContext.value = lineCtx
  acEnclosingTaskNode.value = detectEnclosingTaskNode(val.slice(0, acTokenStart.value))

  // Compute line index and pixel coordinates inside code-viewport
  let lineIdx = 0
  for (let i = 0; i < lineStart; i++) {
    if (val.charCodeAt(i) === 10) lineIdx++
  }

  const textBeforeToken = lineBeforeCursor.slice(0, lineBeforeCursor.length - prefix.length)
  const xPx = PAD_LEFT + measureMonoWidth(textBeforeToken) - ta.scrollLeft
  const rawBottomY = PAD_TOP + (lineIdx + 1) * LINE_HEIGHT - ta.scrollTop + 2

  const vpW = viewportEl.value?.clientWidth || 520
  const vpH = viewportEl.value?.clientHeight || 360
  const popupW = 430
  const popupH = 230

  const clampedLeft = Math.max(8, Math.min(vpW - popupW - 8, xPx))
  const finalTop =
    rawBottomY + popupH > vpH && rawBottomY - LINE_HEIGHT - popupH > 4
      ? Math.max(4, rawBottomY - LINE_HEIGHT - popupH - 4)
      : Math.max(24, Math.min(vpH - 60, rawBottomY))

  acPos.value = { top: finalTop, left: clampedLeft }
  if (!acVisible.value) {
    acIndex.value = 0
  }
  acVisible.value = true
}

function scrollActiveSuggestionIntoView() {
  nextTick(() => {
    const listEl = acListEl.value
    if (!listEl) return
    const activeEl = listEl.children[acIndex.value] as HTMLElement | undefined
    activeEl?.scrollIntoView({ block: 'nearest' })
  })
}

function applySuggestion(item: ResourcePathSuggestion) {
  const ta = textareaEl.value
  if (!ta) return
  const val = props.modelValue || ''
  const before = val.slice(0, acTokenStart.value)
  const after = val.slice(acTokenEnd.value)
  // Insert raw /root/... path verbatim for backend compiler & E2E fidelity
  const nextVal = before + item.path + after
  const nextCursor = before.length + item.path.length

  acVisible.value = false
  emit('update:modelValue', nextVal)
  nextTick(() => {
    if (!textareaEl.value) return
    textareaEl.value.focus()
    textareaEl.value.setSelectionRange(nextCursor, nextCursor)
  })
}

function syncScroll() {
  const ta = textareaEl.value
  if (!ta) return
  scrollTop.value = ta.scrollTop
  scrollLeft.value = ta.scrollLeft
}

function onInput(ev: Event) {
  const target = ev.target as HTMLTextAreaElement
  emit('update:modelValue', target.value)
  syncScroll()
  evaluateAutocomplete()
}

function computeCaretLine(): number {
  const ta = textareaEl.value
  if (!ta) return 1
  const val = ta.value || ''
  const pos = Math.max(0, Math.min(val.length, ta.selectionStart ?? 0))
  let ln = 1
  for (let i = 0; i < pos; i++) {
    if (val.charCodeAt(i) === 10) ln++
  }
  return ln
}

function onGutterClick(ln: number) {
  jumpToLine(ln)
  emit('cursor-line', ln)
}

function onCursorActivity(ev: KeyboardEvent | MouseEvent) {
  emit('cursor-line', computeCaretLine())
  if (ev instanceof KeyboardEvent) {
    if (['ArrowUp', 'ArrowDown', 'Enter', 'Tab', 'Escape'].includes(ev.key)) {
      return
    }
  }
  evaluateAutocomplete()
}

function onKeyDown(ev: KeyboardEvent) {
  if (acVisible.value && acItems.value.length > 0) {
    if (ev.key === 'ArrowDown') {
      ev.preventDefault()
      acIndex.value = (acIndex.value + 1) % acItems.value.length
      scrollActiveSuggestionIntoView()
      return
    }
    if (ev.key === 'ArrowUp') {
      ev.preventDefault()
      acIndex.value = (acIndex.value - 1 + acItems.value.length) % acItems.value.length
      scrollActiveSuggestionIntoView()
      return
    }
    if (ev.key === 'Enter' || ev.key === 'Tab') {
      ev.preventDefault()
      const chosen = acItems.value[acIndex.value]
      if (chosen) applySuggestion(chosen)
      return
    }
    if (ev.key === 'Escape') {
      ev.preventDefault()
      acVisible.value = false
      return
    }
  }

  // Soft 2-space Tab indentation when autocomplete popup is closed
  if (ev.key === 'Tab' && !ev.shiftKey) {
    ev.preventDefault()
    insertTextAtCursor('  ')
  }
}

function onBlur() {
  acVisible.value = false
  emit('blur')
}

function focus() {
  textareaEl.value?.focus()
}

function jumpToLine(line: number, column = 1) {
  const ta = textareaEl.value
  if (!ta) return
  const val = props.modelValue || ''
  const targetLine = Math.max(1, line)
  let curLine = 1
  let lineStartIdx = 0
  for (let i = 0; i < val.length && curLine < targetLine; i++) {
    if (val.charCodeAt(i) === 10) {
      curLine++
      lineStartIdx = i + 1
    }
  }
  let lineEndIdx = val.indexOf('\n', lineStartIdx)
  if (lineEndIdx === -1) lineEndIdx = val.length
  const colOffset = Math.max(0, Math.min(lineEndIdx - lineStartIdx, (column || 1) - 1))
  const targetPos = lineStartIdx + colOffset

  ta.focus()
  ta.setSelectionRange(targetPos, targetPos)
  const targetScrollY = Math.max(0, (targetLine - 4) * LINE_HEIGHT)
  ta.scrollTop = targetScrollY
  syncScroll()
}

function insertTextAtCursor(snippet: string) {
  const ta = textareaEl.value
  const val = props.modelValue || ''
  if (!ta) {
    emit('update:modelValue', val + snippet)
    return
  }
  const start = ta.selectionStart ?? val.length
  const end = ta.selectionEnd ?? start
  const nextVal = val.slice(0, start) + snippet + val.slice(end)
  const nextPos = start + snippet.length
  emit('update:modelValue', nextVal)
  nextTick(() => {
    if (!textareaEl.value) return
    textareaEl.value.focus()
    textareaEl.value.setSelectionRange(nextPos, nextPos)
    evaluateAutocomplete()
  })
}

function scrollToLine(line: number, focusEditor = false) {
  const targetLine = Math.max(1, Math.min(lineCount.value, Math.floor(Number(line) || 1)))
  const performScroll = () => {
    const ta = textareaEl.value
    if (!ta) return
    const vpHeight = viewportEl.value?.clientHeight || ta.clientHeight || 280
    const lineCenterY = PAD_TOP + (targetLine - 0.5) * LINE_HEIGHT
    const targetScrollY = Math.max(0, Math.round(lineCenterY - vpHeight / 2))

    if (typeof ta.scrollTo === 'function') {
      ta.scrollTo({ top: targetScrollY, behavior: 'smooth' })
    } else {
      ta.scrollTop = targetScrollY
    }
    syncScroll()

    if (focusEditor) {
      const val = props.modelValue || ''
      let curLine = 1
      let lineStartIdx = 0
      for (let i = 0; i < val.length && curLine < targetLine; i++) {
        if (val.charCodeAt(i) === 10) {
          curLine++
          lineStartIdx = i + 1
        }
      }
      ta.focus()
      ta.setSelectionRange(lineStartIdx, lineStartIdx)
    }
  }

  performScroll()
  if (!viewportEl.value?.clientHeight) {
    nextTick(performScroll)
  }
}

defineExpose({
  focus,
  jumpToLine,
  scrollToLine,
  insertTextAtCursor
})
</script>

<style scoped>
.dsl-editor-root {
  position: relative;
  flex: 1;
  min-height: 0;
  display: flex;
  background: #FAFBFC;
  overflow: hidden;
}

.line-gutter {
  width: 52px;
  background: #F1F5F9;
  border-right: 1px solid #E2E8F0;
  padding-top: 10px;
  padding-bottom: 10px;
  overflow: hidden;
  user-select: none;
  flex-shrink: 0;
}

.gutter-inner {
  will-change: transform;
}

.gutter-row {
  height: 20px;
  line-height: 20px;
  padding: 0 7px 0 6px;
  display: flex;
  align-items: center;
  justify-content: flex-end;
  gap: 5px;
  font-family: var(--font-mono);
  font-size: 11.5px;
  color: #64748B;
  cursor: pointer;
}

.gutter-row:hover {
  color: #1E293B;
}

.gutter-row.has-error {
  background: #FEE2E2;
  color: #DC2626;
  font-weight: 700;
}

.gutter-row.has-warning {
  background: #FEF3C7;
  color: #B45309;
  font-weight: 700;
}

.gutter-row.is-highlighted {
  background: rgba(29, 111, 226, 0.14);
  color: #1D6FE2;
  font-weight: 700;
  box-shadow: inset 3px 0 0 #1D6FE2;
}

.gutter-row.is-highlighted.has-error {
  background: #FEE2E2;
  color: #DC2626;
  box-shadow: inset 3px 0 0 #1D6FE2;
}

.gutter-row.is-highlighted.has-warning {
  background: #FEF3C7;
  color: #B45309;
  box-shadow: inset 3px 0 0 #1D6FE2;
}

.diag-dot {
  width: 7px;
  height: 7px;
  border-radius: 50%;
  flex-shrink: 0;
}

.diag-dot.error {
  background: #DC2626;
  box-shadow: 0 0 0 2px rgba(220, 38, 38, 0.18);
}

.diag-dot.warning {
  background: #D97706;
  box-shadow: 0 0 0 2px rgba(217, 119, 6, 0.18);
}

.ln-num {
  text-align: right;
}

.code-viewport {
  position: relative;
  flex: 1;
  min-width: 0;
  overflow: hidden;
}

.highlight-backdrop {
  position: absolute;
  inset: 0;
  overflow: hidden;
  pointer-events: none;
}

.error-lines-layer {
  position: absolute;
  top: 0;
  left: 0;
  right: 0;
  will-change: transform;
}

.error-line-band {
  position: absolute;
  left: 0;
  right: 0;
  height: 20px;
}

.active-line-band {
  position: absolute;
  left: 0;
  right: 0;
  height: 20px;
  background: rgba(29, 111, 226, 0.11);
  border-top: 1px solid rgba(29, 111, 226, 0.18);
  border-bottom: 1px solid rgba(29, 111, 226, 0.18);
  box-sizing: border-box;
}

.error-line-band.is-error {
  background: rgba(220, 38, 38, 0.08);
  border-bottom: 1px wavy rgba(220, 38, 38, 0.5);
}

.error-line-band.is-warning {
  background: rgba(217, 119, 6, 0.08);
}

.highlight-pre,
.code-input {
  margin: 0;
  padding: 10px 12px;
  font-family: var(--font-mono);
  font-size: 12.5px;
  line-height: 20px;
  tab-size: 2;
  letter-spacing: 0;
  font-variant-ligatures: none;
  white-space: pre;
}

.highlight-pre {
  position: absolute;
  top: 0;
  left: 0;
  min-width: 100%;
  min-height: 100%;
  color: #1E293B;
  will-change: transform;
}

.code-input {
  position: absolute;
  inset: 0;
  width: 100%;
  height: 100%;
  background: transparent;
  color: transparent;
  caret-color: #1D6FE2;
  border: none;
  outline: none;
  resize: none;
  overflow: auto;
}

.code-input::placeholder {
  color: #94A3B8;
}

.code-input::selection {
  background: rgba(29, 111, 226, 0.16);
  color: transparent;
}

.mono-measurer {
  position: absolute;
  visibility: hidden;
  pointer-events: none;
  white-space: pre;
  font-family: var(--font-mono);
  font-size: 12.5px;
  letter-spacing: 0;
  font-variant-ligatures: none;
}

/* VS Code Light High-Contrast Syntax Highlighting Palette */
:deep(.tok-comment) {
  color: #64748B;
  font-style: italic;
}

:deep(.tok-str) {
  color: #9A3412;
}

:deep(.tok-param) {
  color: #6D28D9;
  font-weight: 600;
}

:deep(.tok-path) {
  color: #0F766E;
}

:deep(.tok-kw-struct) {
  color: #0550AE;
  font-weight: 700;
}

:deep(.tok-kw-fault) {
  color: #C2410C;
  font-weight: 700;
}

:deep(.tok-kw-assert) {
  color: #15803D;
  font-weight: 700;
}

:deep(.tok-kw-action) {
  color: #0550AE;
  font-weight: 600;
}

:deep(.tok-lit) {
  color: #6D28D9;
}

:deep(.tok-op) {
  color: #334155;
  font-weight: 600;
}

/* Light Theme Autocomplete Dropdown */
.ac-popup {
  position: absolute;
  width: 430px;
  max-width: calc(100% - 16px);
  background: #FFFFFF;
  border: 1px solid #CBD5E1;
  border-radius: 6px;
  box-shadow: var(--shadow-md);
  z-index: 40;
  display: flex;
  flex-direction: column;
  overflow: hidden;
}

.ac-header {
  padding: 6px 10px;
  background: #F8FAFC;
  border-bottom: 1px solid #E2E8F0;
  display: flex;
  justify-content: space-between;
  align-items: center;
  font-size: 11px;
  font-weight: 600;
  color: #475569;
}

.ac-key-hint {
  color: #64748B;
  font-family: var(--font-mono);
  font-size: 10.5px;
  font-weight: 400;
}

.ac-list {
  max-height: 205px;
  overflow-y: auto;
}

.ac-item {
  padding: 6px 10px;
  display: flex;
  align-items: flex-start;
  gap: 8px;
  border-bottom: 1px solid #F1F5F9;
  cursor: pointer;
}

.ac-item.active {
  background: #EFF6FF;
}

.ac-badge {
  font-size: 10px;
  padding: 1px 6px;
  border-radius: 3px;
  font-weight: 700;
  flex-shrink: 0;
  margin-top: 2px;
  background: #F8FAFC;
  color: #475569;
  border: 1px solid #E2E8F0;
}

.ac-badge.Command {
  background: #F0FDF4;
  color: #15803D;
  border: 1px solid #BBF7D0;
}

.ac-badge.Attribute {
  background: #FFFBEB;
  color: #B45309;
  border: 1px solid #FDE68A;
}

.ac-badge.DataTable,
.ac-badge.AppendOnlyDataTable,
.ac-badge.StatusDataTable,
.ac-badge.TableQuery {
  background: #EFF6FF;
  color: #1D6FE2;
  border: 1px solid #BFDBFE;
}

.ac-main {
  flex: 1;
  min-width: 0;
}

.ac-path {
  font-family: var(--font-mono);
  font-size: 11.5px;
  color: #0F172A;
  word-break: break-all;
}

.ac-meta {
  display: flex;
  gap: 6px;
  font-size: 10.5px;
  color: #64748B;
  margin-top: 1px;
}

.ac-node {
  color: #1D6FE2;
  font-weight: 600;
}

/* Light Gutter Diagnostic Tooltip */
.gutter-tooltip {
  position: absolute;
  max-width: 440px;
  background: #FFFFFF;
  border: 1px solid #CBD5E1;
  border-radius: 6px;
  padding: 7px 11px;
  box-shadow: var(--shadow-md);
  z-index: 50;
  pointer-events: none;
  font-size: 11.5px;
  line-height: 1.45;
}

.gt-item {
  display: flex;
  flex-direction: column;
  gap: 2px;
}
.gt-item + .gt-item {
  margin-top: 5px;
  padding-top: 5px;
  border-top: 1px solid #E2E8F0;
}
.gt-item.error strong {
  color: #DC2626;
}
.gt-item.warning strong {
  color: #D97706;
}
.gt-item span {
  color: #1E293B;
  font-family: var(--font-mono);
}

.gutter-row.can-bp {
  cursor: pointer;
}

.bp-gutter-dot {
  width: 8px;
  height: 8px;
  border-radius: 50%;
  margin-right: 3px;
  background: transparent;
  border: 1px solid transparent;
  transition: all 0.12s ease;
  flex-shrink: 0;
}

.gutter-row.can-bp:hover .bp-gutter-dot:not(.active) {
  background: rgba(220, 38, 38, 0.25);
  border-color: rgba(220, 38, 38, 0.45);
}

.bp-gutter-dot.active {
  background: #DC2626;
  border-color: #991B1B;
  box-shadow: 0 0 0 2px rgba(220, 38, 38, 0.18);
}

.exec-ptr {
  font-size: 9.5px;
  margin-right: 2px;
  line-height: 1;
}

.exec-ptr.paused {
  color: #D97706;
}

.exec-ptr.running {
  color: #1D6FE2;
}

.gutter-row.is-paused-line {
  background: #FEF3C7;
  color: #92400E;
  font-weight: 700;
}

.gutter-row.is-exec-line {
  background: #DBEAFE;
  color: #1E40AF;
  font-weight: 700;
}

.paused-line-band {
  position: absolute;
  left: 0;
  right: 0;
  height: 20px;
  background: rgba(245, 158, 11, 0.18);
  border-left: 3px solid #D97706;
}

.executing-line-band {
  position: absolute;
  left: 0;
  right: 0;
  height: 20px;
  background: rgba(29, 111, 226, 0.13);
  border-left: 3px solid #1D6FE2;
}
</style>
