import { ref, watch, type Ref } from 'vue'

export function clampSize(val: number, min: number, max: number): number {
  if (!Number.isFinite(val)) return min
  const safeMax = Math.max(min, max)
  return Math.min(safeMax, Math.max(min, Math.round(val * 10) / 10))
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
