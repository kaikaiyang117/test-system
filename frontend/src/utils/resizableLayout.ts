import { ref, watch, onMounted, onBeforeUnmount, type Ref } from 'vue'

export function clampSize(val: number, min: number, max: number): number {
  if (!Number.isFinite(val)) return min
  const safeMax = Math.max(min, max)
  return Math.min(safeMax, Math.max(min, Math.round(val * 10) / 10))
}

/**
 * 实时监听容器元素像素宽高（基于 ResizeObserver + window.resize 兜底），
 * 元素隐藏（0×0）时保留最近一次有效尺寸，防止 v-show 切换引起布局跳变。
 */
export function useElementSize(
  elRef: Ref<HTMLElement | null>,
  fallbackWidth = 1280,
  fallbackHeight = 720
): {
  width: Ref<number>
  height: Ref<number>
} {
  const width = ref<number>(fallbackWidth)
  const height = ref<number>(fallbackHeight)
  let observer: ResizeObserver | null = null

  function measureNow(el: HTMLElement | null) {
    if (!el) return
    const rect = el.getBoundingClientRect()
    const w = Math.round(rect.width || el.clientWidth || 0)
    const h = Math.round(rect.height || el.clientHeight || 0)
    if (w > 0) width.value = w
    if (h > 0) height.value = h
  }

  function bindObserver(el: HTMLElement | null) {
    if (observer) {
      observer.disconnect()
      observer = null
    }
    if (!el) return
    measureNow(el)
    if (typeof ResizeObserver !== 'undefined') {
      observer = new ResizeObserver((entries) => {
        const apply = () => {
          for (const entry of entries) {
            const cw = Math.round(entry.contentRect.width)
            const ch = Math.round(entry.contentRect.height)
            if (cw > 0 && cw !== width.value) width.value = cw
            if (ch > 0 && ch !== height.value) height.value = ch
          }
        }
        if (typeof window !== 'undefined' && typeof window.requestAnimationFrame === 'function') {
          window.requestAnimationFrame(apply)
        } else {
          apply()
        }
      })
      observer.observe(el)
    }
  }

  function handleWindowResize() {
    measureNow(elRef.value)
  }

  watch(
    elRef,
    (el) => {
      bindObserver(el)
    },
    { flush: 'post' }
  )

  onMounted(() => {
    bindObserver(elRef.value)
    if (typeof window !== 'undefined') {
      window.addEventListener('resize', handleWindowResize, { passive: true })
    }
  })

  onBeforeUnmount(() => {
    if (observer) {
      observer.disconnect()
      observer = null
    }
    if (typeof window !== 'undefined') {
      window.removeEventListener('resize', handleWindowResize)
    }
  })

  return { width, height }
}

/**
 * 持久化可拖拽分栏尺寸（像素或百分比），支持安全上下界约束与一键重置默认值
 */
export function usePersistedPaneSize(
  storageKey: string,
  defaultValue: number,
  min: number,
  max: number
): {
  size: Ref<number>
  setSize: (next: number, dynamicMax?: number) => void
  resetSize: () => void
} {
  let initial = defaultValue
  try {
    const raw = window.localStorage?.getItem(storageKey)
    if (raw !== null) {
      const parsed = Number(raw)
      if (Number.isFinite(parsed)) {
        initial = clampSize(parsed, min, max)
      }
    }
  } catch {
    // ignore storage errors
  }

  const size = ref<number>(initial)

  function setSize(next: number, dynamicMax?: number) {
    const upper = dynamicMax !== undefined ? Math.min(max, dynamicMax) : max
    size.value = clampSize(next, min, upper)
  }

  function resetSize() {
    size.value = clampSize(defaultValue, min, max)
  }

  watch(size, (v) => {
    try {
      window.localStorage?.setItem(storageKey, String(v))
    } catch {
      // ignore storage errors
    }
  })

  return {
    size,
    setSize,
    resetSize
  }
}
