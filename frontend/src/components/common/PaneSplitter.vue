<template>
  <div
    ref="barRef"
    class="pane-splitter"
    :class="[
      direction === 'vertical' ? 'is-vertical' : 'is-horizontal',
      { dragging: isDragging }
    ]"
    :title="tooltipText"
    role="separator"
    tabindex="0"
    :aria-label="tooltipText"
    :aria-orientation="direction"
    @pointerdown="onPointerDown"
    @keydown="onSplitterKeyDown"
    @dblclick.stop.prevent="emit('reset')"
  >
    <span class="splitter-grip" aria-hidden="true"></span>
  </div>
</template>

<script setup lang="ts">
import { ref, computed, onBeforeUnmount } from 'vue'

const props = withDefaults(
  defineProps<{
    /**
     * 'vertical': 竖向分隔条（左右分栏拖拽调节宽度，cursor: col-resize）
     * 'horizontal': 横向分隔条（上下分栏拖拽调节高度，cursor: row-resize）
     */
    direction?: 'vertical' | 'horizontal'
    title?: string
  }>(),
  {
    direction: 'vertical',
    title: ''
  }
)

const emit = defineEmits<{
  (e: 'drag-start'): void
  /** 从按下时刻起算的累计位移（px）：向右/向下为正，向左/向上为负 */
  (e: 'drag-move', totalOffsetPx: number): void
  (e: 'drag-end'): void
  (e: 'reset'): void
}>()

const barRef = ref<HTMLElement | null>(null)
const isDragging = ref(false)
let startCoord = 0
let activePointerId: number | null = null

const tooltipText = computed(() => {
  if (props.title) return props.title
  return props.direction === 'vertical'
    ? '拖拽调节左右面板比例（双击恢复默认宽度）'
    : '拖拽调节上下面板比例（双击恢复默认高度）'
})

function applyBodyDragLock(lock: boolean) {
  if (typeof document === 'undefined') return
  if (lock) {
    document.body.style.userSelect = 'none'
    document.body.style.cursor = props.direction === 'vertical' ? 'col-resize' : 'row-resize'
  } else {
    document.body.style.userSelect = ''
    document.body.style.cursor = ''
  }
}

function onWindowPointerMove(ev: PointerEvent) {
  if (!isDragging.value) return
  const cur = props.direction === 'vertical' ? ev.clientX : ev.clientY
  emit('drag-move', cur - startCoord)
}

function stopDrag() {
  if (!isDragging.value) return
  isDragging.value = false
  if (barRef.value && activePointerId !== null) {
    try {
      barRef.value.releasePointerCapture(activePointerId)
    } catch {
      // ignore if synthetic event without pointer capture
    }
  }
  activePointerId = null
  applyBodyDragLock(false)
  window.removeEventListener('pointermove', onWindowPointerMove)
  window.removeEventListener('pointerup', stopDrag)
  window.removeEventListener('pointercancel', stopDrag)
  emit('drag-end')
}

function onPointerDown(ev: PointerEvent) {
  if (ev.button !== 0) return
  ev.preventDefault()
  isDragging.value = true
  startCoord = props.direction === 'vertical' ? ev.clientX : ev.clientY
  activePointerId = ev.pointerId
  if (barRef.value) {
    try {
      barRef.value.setPointerCapture(ev.pointerId)
    } catch {
      // ignore synthetic MouseEvent/PointerEvent fallback
    }
  }
  applyBodyDragLock(true)
  emit('drag-start')
  window.addEventListener('pointermove', onWindowPointerMove)
  window.addEventListener('pointerup', stopDrag)
  window.addEventListener('pointercancel', stopDrag)
}

function onSplitterKeyDown(ev: KeyboardEvent) {
  const step = ev.shiftKey ? 60 : 24
  if (props.direction === 'vertical') {
    if (ev.key === 'ArrowLeft') {
      ev.preventDefault()
      emit('drag-start')
      emit('drag-move', -step)
      emit('drag-end')
    } else if (ev.key === 'ArrowRight') {
      ev.preventDefault()
      emit('drag-start')
      emit('drag-move', step)
      emit('drag-end')
    }
  } else {
    if (ev.key === 'ArrowUp') {
      ev.preventDefault()
      emit('drag-start')
      emit('drag-move', -step)
      emit('drag-end')
    } else if (ev.key === 'ArrowDown') {
      ev.preventDefault()
      emit('drag-start')
      emit('drag-move', step)
      emit('drag-end')
    }
  }
  if (ev.key === 'Home' || ev.key === 'Enter') {
    ev.preventDefault()
    emit('reset')
  }
}

onBeforeUnmount(() => {
  stopDrag()
})
</script>

<style scoped>
.pane-splitter {
  position: relative;
  flex-shrink: 0;
  display: flex;
  align-items: center;
  justify-content: center;
  z-index: var(--z-splitter, 20);
  touch-action: none;
  user-select: none;
  transition: background-color 0.14s ease;
}

/* 左右分栏竖向分隔条 */
.pane-splitter.is-vertical {
  width: 7px;
  cursor: col-resize;
  background: transparent;
}

.pane-splitter.is-vertical::before {
  content: '';
  position: absolute;
  top: 0;
  bottom: 0;
  left: 3px;
  width: 1px;
  background: var(--border, #E2E8F0);
  transition: background-color 0.14s ease, width 0.14s ease, left 0.14s ease;
}

.pane-splitter.is-vertical .splitter-grip {
  width: 3px;
  height: 28px;
  border-radius: 3px;
  background: #CBD5E1;
  opacity: 0.75;
  transition: background-color 0.14s ease, opacity 0.14s ease, height 0.14s ease;
  z-index: 1;
}

/* 上下分栏横向分隔条 */
.pane-splitter.is-horizontal {
  height: 7px;
  cursor: row-resize;
  background: transparent;
}

.pane-splitter.is-horizontal::before {
  content: '';
  position: absolute;
  left: 0;
  right: 0;
  top: 3px;
  height: 1px;
  background: var(--border, #E2E8F0);
  transition: background-color 0.14s ease, height 0.14s ease, top 0.14s ease;
}

.pane-splitter.is-horizontal .splitter-grip {
  height: 3px;
  width: 28px;
  border-radius: 3px;
  background: #CBD5E1;
  opacity: 0.75;
  transition: background-color 0.14s ease, opacity 0.14s ease, width 0.14s ease;
  z-index: 1;
}

/* Hover & Active Drag Feedback */
.pane-splitter:hover,
.pane-splitter.dragging {
  background: rgba(29, 111, 226, 0.08);
}

.pane-splitter.is-vertical:hover::before,
.pane-splitter.is-vertical.dragging::before {
  left: 2px;
  width: 2px;
  background: var(--accent, #1D6FE2);
}

.pane-splitter.is-horizontal:hover::before,
.pane-splitter.is-horizontal.dragging::before {
  top: 2px;
  height: 2px;
  background: var(--accent, #1D6FE2);
}

.pane-splitter:hover .splitter-grip,
.pane-splitter.dragging .splitter-grip {
  background: var(--accent, #1D6FE2);
  opacity: 1;
}

.pane-splitter.is-vertical.dragging .splitter-grip {
  height: 40px;
}

.pane-splitter.is-horizontal.dragging .splitter-grip {
  width: 40px;
}
</style>
