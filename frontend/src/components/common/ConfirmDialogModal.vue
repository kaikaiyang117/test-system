<template>
  <Teleport to="body">
    <Transition name="fade">
      <div
        v-if="confirmState.visible"
        class="confirm-modal-backdrop"
        role="dialog"
        aria-modal="true"
        :aria-labelledby="'confirm-dialog-title'"
        @mousedown.self="onCancel"
      >
        <div class="confirm-modal-card" :class="'tone-' + confirmState.tone">
          <div class="confirm-header">
            <span class="tone-icon" :class="'tone-' + confirmState.tone" aria-hidden="true">
              {{ toneSymbol }}
            </span>
            <h3 id="confirm-dialog-title" class="confirm-title">
              {{ confirmState.title }}
            </h3>
            <button
              type="button"
              class="confirm-close-x"
              aria-label="取消并关闭"
              @click="onCancel"
            >
              ×
            </button>
          </div>

          <div class="confirm-body">
            <p class="confirm-message">{{ confirmState.message }}</p>

            <div
              v-if="confirmState.impactDetail"
              class="confirm-impact-callout"
              :class="'tone-' + confirmState.tone"
            >
              <div class="impact-label">影响范围与安全提示</div>
              <div class="impact-content">{{ confirmState.impactDetail }}</div>
            </div>
          </div>

          <div class="confirm-footer">
            <button
              type="button"
              class="confirm-btn cancel-btn"
              @click="onCancel"
            >
              {{ confirmState.cancelText || '取消' }}
            </button>
            <button
              ref="confirmBtnRef"
              type="button"
              class="confirm-btn action-btn"
              :class="'tone-' + confirmState.tone"
              @click="onConfirm"
            >
              {{ confirmState.confirmText || '确认执行' }}
            </button>
          </div>
        </div>
      </div>
    </Transition>
  </Teleport>
</template>

<script setup lang="ts">
import { ref, computed, watch, nextTick, onMounted, onUnmounted } from 'vue'
import { confirmState, resolveActiveConfirm } from '@/utils/uxFeedback'

const confirmBtnRef = ref<HTMLButtonElement | null>(null)
let lastActiveTrigger: HTMLElement | null = null

const toneSymbol = computed(() => {
  if (confirmState.value.tone === 'danger') return '!'
  if (confirmState.value.tone === 'warn') return '!'
  return 'i'
})

function onCancel() {
  resolveActiveConfirm(false)
}

function onConfirm() {
  resolveActiveConfirm(true)
}

function handleKeydown(ev: KeyboardEvent) {
  if (!confirmState.value.visible) return
  if (ev.key === 'Escape') {
    ev.preventDefault()
    ev.stopPropagation()
    onCancel()
  } else if (ev.key === 'Enter' && !ev.ctrlKey && !ev.metaKey) {
    const active = document.activeElement as HTMLElement | null
    if (active && active.classList.contains('cancel-btn')) {
      return
    }
    ev.preventDefault()
    ev.stopPropagation()
    onConfirm()
  }
}

watch(
  () => confirmState.value.visible,
  (visible) => {
    if (visible) {
      if (typeof document !== 'undefined') {
        lastActiveTrigger = document.activeElement instanceof HTMLElement ? document.activeElement : null
      }
      nextTick(() => {
        confirmBtnRef.value?.focus()
      })
    } else if (lastActiveTrigger) {
      const target = lastActiveTrigger
      lastActiveTrigger = null
      nextTick(() => {
        if (typeof document !== 'undefined' && document.contains(target)) {
          target.focus({ preventScroll: true })
        }
      })
    }
  }
)

onMounted(() => {
  window.addEventListener('keydown', handleKeydown, true)
})

onUnmounted(() => {
  window.removeEventListener('keydown', handleKeydown, true)
})
</script>

<style scoped>
.confirm-modal-backdrop {
  position: fixed;
  inset: 0;
  z-index: var(--z-confirm, 9990);
  background: rgba(15, 23, 42, 0.36);
  display: flex;
  align-items: center;
  justify-content: center;
  padding: 20px;
}

.confirm-modal-card {
  width: 100%;
  max-width: 468px;
  background: #FFFFFF;
  border: 1px solid #CBD5E1;
  border-radius: 10px;
  box-shadow: 0 14px 34px rgba(15, 23, 42, 0.16);
  overflow: hidden;
  display: flex;
  flex-direction: column;
}

.confirm-modal-card.tone-danger {
  border-top: 3px solid #DC2626;
}

.confirm-modal-card.tone-warn {
  border-top: 3px solid #D97706;
}

.confirm-modal-card.tone-primary {
  border-top: 3px solid #1D6FE2;
}

.confirm-header {
  display: flex;
  align-items: center;
  gap: 10px;
  padding: 14px 16px 10px;
  border-bottom: 1px solid #F1F5F9;
}

.tone-icon {
  width: 24px;
  height: 24px;
  border-radius: 50%;
  display: inline-flex;
  align-items: center;
  justify-content: center;
  font-size: 13px;
  font-weight: 800;
  flex-shrink: 0;
}

.tone-icon.tone-danger {
  background: #FEE2E2;
  color: #DC2626;
  border: 1px solid #FCA5A5;
}

.tone-icon.tone-warn {
  background: #FEF3C7;
  color: #B45309;
  border: 1px solid #FCD34D;
}

.tone-icon.tone-primary {
  background: #DBEAFE;
  color: #1D4ED8;
  border: 1px solid #93C5FD;
}

.confirm-title {
  flex: 1;
  font-size: 15px;
  font-weight: 700;
  color: #0F172A;
  line-height: 1.35;
}

.confirm-close-x {
  border: none;
  background: transparent;
  color: #64748B;
  font-size: 20px;
  line-height: 1;
  padding: 2px 6px;
  border-radius: 4px;
  cursor: pointer;
}

.confirm-close-x:hover {
  background: #F1F5F9;
  color: #0F172A;
}

.confirm-body {
  padding: 14px 18px 16px;
  display: flex;
  flex-direction: column;
  gap: 12px;
}

.confirm-message {
  font-size: 13px;
  line-height: 1.6;
  color: #334155;
  white-space: pre-line;
}

.confirm-impact-callout {
  padding: 10px 12px;
  border-radius: 7px;
  border: 1px solid #E2E8F0;
  background: #F8FAFC;
  font-size: 12px;
  line-height: 1.55;
}

.confirm-impact-callout.tone-danger {
  background: #FEF2F2;
  border-color: #FECACA;
  color: #991B1B;
}

.confirm-impact-callout.tone-warn {
  background: #FFFBEB;
  border-color: #FDE68A;
  color: #92400E;
}

.confirm-impact-callout.tone-primary {
  background: #EFF6FF;
  border-color: #BFDBFE;
  color: #1E40AF;
}

.impact-label {
  font-weight: 700;
  margin-bottom: 3px;
  font-size: 11.5px;
}

.impact-content {
  white-space: pre-line;
}

.confirm-footer {
  padding: 10px 16px 14px;
  background: #F8FAFC;
  border-top: 1px solid #E2E8F0;
  display: flex;
  align-items: center;
  justify-content: flex-end;
  gap: 8px;
}

.confirm-btn {
  padding: 6px 14px;
  border-radius: 6px;
  font-size: 12.5px;
  font-weight: 600;
  cursor: pointer;
  transition: all 0.15s ease;
}

.cancel-btn {
  background: #FFFFFF;
  border: 1px solid #CBD5E1;
  color: #334155;
}

.cancel-btn:hover {
  background: #F1F5F9;
  border-color: #94A3B8;
  color: #0F172A;
}

.action-btn {
  border: 1px solid transparent;
  color: #FFFFFF;
}

.action-btn.tone-danger {
  background: #DC2626;
  border-color: #DC2626;
}

.action-btn.tone-danger:hover {
  background: #B91C1C;
  border-color: #B91C1C;
}

.action-btn.tone-warn {
  background: #D97706;
  border-color: #D97706;
}

.action-btn.tone-warn:hover {
  background: #B45309;
  border-color: #B45309;
}

.action-btn.tone-primary {
  background: #1D6FE2;
  border-color: #1D6FE2;
}

.action-btn.tone-primary:hover {
  background: #1D4ED8;
  border-color: #1D4ED8;
}
</style>
