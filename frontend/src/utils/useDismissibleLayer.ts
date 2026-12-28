import { watch, onUnmounted, nextTick, toValue, type MaybeRefOrGetter, type Ref } from 'vue'
import { confirmState, shortcutsHelpVisible } from './uxFeedback'

interface LayerEntry {
  id: number
  onDismiss: () => void
  canDismiss?: () => boolean
}

const activeLayers: LayerEntry[] = []
let nextLayerId = 1
let globalListenerInstalled = false

function handleGlobalEscape(ev: KeyboardEvent) {
  if (ev.key !== 'Escape' || ev.defaultPrevented) return
  // ConfirmDialogModal and ShortcutsHelpModal handle Escape at higher priority
  if (confirmState.value.visible || shortcutsHelpVisible.value) return
  if (activeLayers.length === 0) return

  const top = activeLayers[activeLayers.length - 1]
  if (top.canDismiss && !top.canDismiss()) {
    return
  }
  ev.preventDefault()
  ev.stopPropagation()
  top.onDismiss()
}

function ensureEscapeListener() {
  if (globalListenerInstalled || typeof window === 'undefined') return
  window.addEventListener('keydown', handleGlobalEscape, true)
  globalListenerInstalled = true
}

function cleanupEscapeListenerIfIdle() {
  if (!globalListenerInstalled || activeLayers.length > 0 || typeof window === 'undefined') return
  window.removeEventListener('keydown', handleGlobalEscape, true)
  globalListenerInstalled = false
}

export interface DismissibleLayerOptions {
  /** Close callback invoked when Escape is pressed or outside click occurs */
  onClose: () => void
  /** Optional guard (e.g., return false if an inner autocomplete dropdown should consume Esc first) */
  canEscape?: () => boolean
  /** Optional container ref: if provided, mousedown outside this element dismisses the layer */
  outsideContainerRef?: Ref<HTMLElement | null>
  /** Restore focus to previously focused element when closed (default true for modals/drawers) */
  restoreFocus?: boolean
  /** Optional initial element getter to focus on open */
  initialFocus?: () => HTMLElement | null | undefined
}

export function useDismissibleLayer(
  isOpen: MaybeRefOrGetter<boolean>,
  options: DismissibleLayerOptions
) {
  const layerId = nextLayerId++
  const shouldRestoreFocus = options.restoreFocus !== false
  let previousFocusedEl: HTMLElement | null = null
  let outsideListenerAttached = false

  function handleOutsideMouseDown(ev: MouseEvent) {
    if (!toValue(isOpen)) return
    if (confirmState.value.visible || shortcutsHelpVisible.value) return
    // Only dismiss if this layer is currently topmost
    if (activeLayers.length > 0 && activeLayers[activeLayers.length - 1].id !== layerId) return
    const container = options.outsideContainerRef?.value
    if (!container) return
    const target = ev.target as Node | null
    if (target && !container.contains(target)) {
      options.onClose()
    }
  }

  function attachLayer() {
    ensureEscapeListener()
    if (!activeLayers.some((item) => item.id === layerId)) {
      activeLayers.push({
        id: layerId,
        onDismiss: options.onClose,
        canDismiss: options.canEscape
      })
    }

    if (shouldRestoreFocus && typeof document !== 'undefined') {
      const active = document.activeElement
      previousFocusedEl = active instanceof HTMLElement ? active : null
    }

    if (options.initialFocus) {
      nextTick(() => {
        const target = options.initialFocus?.()
        target?.focus()
      })
    }

    if (options.outsideContainerRef && !outsideListenerAttached && typeof window !== 'undefined') {
      window.addEventListener('mousedown', handleOutsideMouseDown)
      outsideListenerAttached = true
    }
  }

  function detachLayer(restoreFocusNow: boolean) {
    const idx = activeLayers.findIndex((item) => item.id === layerId)
    if (idx !== -1) {
      activeLayers.splice(idx, 1)
    }
    if (outsideListenerAttached && typeof window !== 'undefined') {
      window.removeEventListener('mousedown', handleOutsideMouseDown)
      outsideListenerAttached = false
    }
    cleanupEscapeListenerIfIdle()

    if (restoreFocusNow && shouldRestoreFocus && previousFocusedEl) {
      const el = previousFocusedEl
      previousFocusedEl = null
      nextTick(() => {
        if (typeof document !== 'undefined' && document.contains(el)) {
          el.focus({ preventScroll: true })
        }
      })
    } else {
      previousFocusedEl = null
    }
  }

  watch(
    () => Boolean(toValue(isOpen)),
    (open, wasOpen) => {
      if (open) {
        attachLayer()
      } else if (wasOpen) {
        detachLayer(true)
      }
    },
    { immediate: true }
  )

  onUnmounted(() => {
    detachLayer(false)
  })
}
