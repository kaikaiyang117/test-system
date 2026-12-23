import { ref } from 'vue'

export interface ConfirmOptions {
  title: string
  message: string
  impactDetail?: string
  confirmText?: string
  cancelText?: string
  tone?: 'danger' | 'warn' | 'primary'
}

export interface ToastOptions {
  title: string
  detail?: string
  tone?: 'success' | 'error' | 'warn' | 'info'
  durationMs?: number
}

export interface ToastRecord {
  id: number
  title: string
  detail?: string
  tone: 'success' | 'error' | 'warn' | 'info'
  durationMs: number
}

export interface ActiveConfirmState {
  visible: boolean
  title: string
  message: string
  impactDetail: string
  confirmText: string
  cancelText: string
  tone: 'danger' | 'warn' | 'primary'
}

export const confirmState = ref<ActiveConfirmState>({
  visible: false,
  title: '',
  message: '',
  impactDetail: '',
  confirmText: '确认执行',
  cancelText: '取消',
  tone: 'primary'
})

let pendingConfirmResolver: ((accepted: boolean) => void) | null = null

export function requestConfirm(options: ConfirmOptions): Promise<boolean> {
  if (pendingConfirmResolver) {
    const prev = pendingConfirmResolver
    pendingConfirmResolver = null
    prev(false)
  }

  confirmState.value = {
    visible: true,
    title: options.title,
    message: options.message,
    impactDetail: options.impactDetail || '',
    confirmText: options.confirmText || '确认执行',
    cancelText: options.cancelText || '取消',
    tone: options.tone || 'primary'
  }

  return new Promise<boolean>((resolve) => {
    pendingConfirmResolver = resolve
  })
}

export function resolveActiveConfirm(accepted: boolean): void {
  confirmState.value = {
    ...confirmState.value,
    visible: false
  }
  if (pendingConfirmResolver) {
    const resolver = pendingConfirmResolver
    pendingConfirmResolver = null
    resolver(accepted)
  }
}

export const toastList = ref<ToastRecord[]>([])
let nextToastSeq = 1
const toastTimers = new Map<number, ReturnType<typeof setTimeout>>()

export function dismissToast(id: number): void {
  const timer = toastTimers.get(id)
  if (timer) {
    clearTimeout(timer)
    toastTimers.delete(id)
  }
  toastList.value = toastList.value.filter((item) => item.id !== id)
}

export function pushToast(options: ToastOptions): void {
  const id = nextToastSeq++
  const durationMs =
    typeof options.durationMs === 'number' && Number.isFinite(options.durationMs)
      ? Math.max(0, options.durationMs)
      : 3600

  const record: ToastRecord = {
    id,
    title: options.title,
    detail: options.detail,
    tone: options.tone || 'info',
    durationMs
  }

  const next = [...toastList.value, record]
  if (next.length > 5) {
    const evicted = next.shift()
    if (evicted) {
      const t = toastTimers.get(evicted.id)
      if (t) {
        clearTimeout(t)
        toastTimers.delete(evicted.id)
      }
    }
  }
  toastList.value = next

  if (durationMs > 0) {
    const timer = setTimeout(() => {
      toastTimers.delete(id)
      toastList.value = toastList.value.filter((item) => item.id !== id)
    }, durationMs)
    toastTimers.set(id, timer)
  }
}

export const shortcutsHelpVisible = ref<boolean>(false)

export function openShortcutsHelp(): void {
  shortcutsHelpVisible.value = true
}

export function closeShortcutsHelp(): void {
  shortcutsHelpVisible.value = false
}
