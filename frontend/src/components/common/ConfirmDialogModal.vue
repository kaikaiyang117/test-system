<template>
  <Teleport to="body">
    <Transition name="dialog-fade">
      <div
        v-if="confirmState.visible"
        class="confirm-modal-backdrop"
        role="dialog"
        aria-modal="true"
        :aria-labelledby="'confirm-dialog-title'"
        @mousedown.self="onCancel"
      >
        <div class="confirm-modal-card" :class="'tone-' + confirmState.tone">
          <div class="confirm-main">
            <span class="tone-icon" :class="'tone-' + confirmState.tone" aria-hidden="true">
              <svg v-if="confirmState.tone === 'danger'" viewBox="0 0 20 20" width="18" height="18" fill="none">
                <path d="M10 6.2V10.6" stroke="currentColor" stroke-width="1.9" stroke-linecap="round" />
                <circle cx="10" cy="13.6" r="1.1" fill="currentColor" />
                <circle cx="10" cy="10" r="8.2" stroke="currentColor" stroke-width="1.5" />
              </svg>
              <svg v-else-if="confirmState.tone === 'warn'" viewBox="0 0 20 20" width="18" height="18" fill="none">
                <path d="M10 7.2V11" stroke="currentColor" stroke-width="1.9" stroke-linecap="round" />
                <circle cx="10" cy="13.8" r="1.05" fill="currentColor" />
                <path d="M8.85 3.65L2.6 14.6C2.1 15.48 2.74 16.58 3.75 16.58H16.25C17.26 16.58 17.9 15.48 17.4 14.6L11.15 3.65C10.64 2.76 9.36 2.76 8.85 3.65Z" stroke="currentColor" stroke-width="1.5" stroke-linejoin="round" />
              </svg>
              <svg v-else viewBox="0 0 20 20" width="18" height="18" fill="none">
                <path d="M10 9.2V13.8" stroke="currentColor" stroke-width="1.85" stroke-linecap="round" />
                <circle cx="10" cy="6.4" r="1.05" fill="currentColor" />
                <circle cx="10" cy="10" r="8.2" stroke="currentColor" stroke-width="1.5" />
              </svg>
            </span>

            <div class="confirm-text-col">
              <div class="confirm-title-row">
                <h3 id="confirm-dialog-title" class="confirm-title">
                  {{ confirmState.title }}
                </h3>
                <button
                  type="button"
                  class="confirm-close-x"
                  aria-label="取消并关闭"
                  @click="onCancel"
                >
                  <svg viewBox="0 0 16 16" width="14" height="14" fill="none" stroke="currentColor" stroke-width="1.7" stroke-linecap="round">
                    <path d="M4 4L12 12M12 4L4 12" />
                  </svg>
                </button>
              </div>

              <p class="confirm-message">{{ confirmState.message }}</p>

              <div
                v-if="confirmState.impactDetail"
                class="confirm-impact-callout"
                :class="'tone-' + confirmState.tone"
              >
                <div class="impact-label">影响范围</div>
                <div class="impact-content">{{ confirmState.impactDetail }}</div>
              </div>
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
              {{ confirmState.confirmText || '确认' }}
            </button>
          </div>
        </div>
      </div>
    </Transition>
  </Teleport>
</template>

<script setup lang="ts">
import { ref, watch, nextTick, onMounted, onUnmounted } from 'vue'
import { confirmState, resolveActiveConfirm } from '@/utils/uxFeedback'

const confirmBtnRef = ref<HTMLButtonElement | null>(null)
let lastActiveTrigger: HTMLElement | null = null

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
  background: rgba(15, 23, 42, 0.28);
  backdrop-filter: blur(4px);
  -webkit-backdrop-filter: blur(4px);
  display: flex;
  align-items: center;
  justify-content: center;
  padding: 20px;
}

.confirm-modal-card {
  width: 100%;
  max-width: 440px;
  background: rgba(255, 255, 255, 0.98);
  border: 1px solid rgba(15, 23, 42, 0.08);
  border-radius: 14px;
  box-shadow:
    0 2px 4px rgba(15, 23, 42, 0.04),
    0 12px 32px -4px rgba(15, 23, 42, 0.14),
    0 28px 56px -14px rgba(15, 23, 42, 0.16);
  overflow: hidden;
  display: flex;
  flex-direction: column;
}

.confirm-main {
  padding: 20px 20px 18px;
  display: flex;
  align-items: flex-start;
  gap: 14px;
}

.tone-icon {
  width: 34px;
  height: 34px;
  border-radius: 10px;
  display: inline-flex;
  align-items: center;
  justify-content: center;
  flex-shrink: 0;
}

.tone-icon.tone-primary {
  background: #EFF6FF;
  color: #2563EB;
}

.tone-icon.tone-warn {
  background: #FFFBEB;
  color: #D97706;
}

.tone-icon.tone-danger {
  background: #FEF2F2;
  color: #DC2626;
}

.confirm-text-col {
  flex: 1;
  min-width: 0;
}

.confirm-title-row {
  display: flex;
  align-items: flex-start;
  justify-content: space-between;
  gap: 8px;
}

.confirm-title {
  font-size: 14.5px;
  font-weight: 600;
  color: #0F172A;
  letter-spacing: -0.01em;
  line-height: 1.4;
  margin-top: 2px;
}

.confirm-close-x {
  width: 26px;
  height: 26px;
  margin: -3px -4px 0 0;
  border: none;
  background: transparent;
  color: #94A3B8;
  border-radius: 7px;
  display: inline-flex;
  align-items: center;
  justify-content: center;
  cursor: pointer;
  flex-shrink: 0;
  transition: background 0.14s ease, color 0.14s ease;
}

.confirm-close-x:hover {
  background: rgba(15, 23, 42, 0.06);
  color: #334155;
}

.confirm-message {
  margin-top: 6px;
  font-size: 13px;
  color: #475569;
  line-height: 1.6;
  white-space: pre-line;
}

.confirm-impact-callout {
  margin-top: 12px;
  padding: 10px 12px;
  border-radius: 9px;
  background: #F8FAFC;
  border: 1px solid #E2E8F0;
}

.confirm-impact-callout.tone-warn {
  background: #FFFBEB;
  border-color: #FDE68A;
}

.confirm-impact-callout.tone-danger {
  background: #FEF2F2;
  border-color: #FECACA;
}

.impact-label {
  font-size: 11.5px;
  font-weight: 600;
  color: #475569;
  margin-bottom: 3px;
}

.confirm-impact-callout.tone-warn .impact-label {
  color: #92400E;
}

.confirm-impact-callout.tone-danger .impact-label {
  color: #991B1B;
}

.impact-content {
  font-size: 12px;
  color: #334155;
  line-height: 1.5;
  white-space: pre-line;
}

.confirm-footer {
  padding: 12px 20px;
  background: #F8FAFC;
  border-top: 1px solid rgba(15, 23, 42, 0.06);
  display: flex;
  justify-content: flex-end;
  gap: 8px;
}

.confirm-btn {
  height: 32px;
  padding: 0 14px;
  border-radius: 8px;
  font-size: 12.5px;
  font-weight: 500;
  cursor: pointer;
  transition: all 0.14s ease;
}

.cancel-btn {
  background: #FFFFFF;
  border: 1px solid #CBD5E1;
  color: #334155;
  box-shadow: 0 1px 2px rgba(15, 23, 42, 0.04);
}

.cancel-btn:hover {
  background: #F1F5F9;
  color: #0F172A;
}

.action-btn {
  border: 1px solid transparent;
  color: #FFFFFF;
  box-shadow: 0 1px 2px rgba(15, 23, 42, 0.12);
}

.action-btn.tone-primary {
  background: #1D6FE2;
}

.action-btn.tone-primary:hover {
  background: #1D4ED8;
}

.action-btn.tone-warn {
  background: #D97706;
}

.action-btn.tone-warn:hover {
  background: #B45309;
}

.action-btn.tone-danger {
  background: #DC2626;
}

.action-btn.tone-danger:hover {
  background: #B91C1C;
}

.dialog-fade-enter-active,
.dialog-fade-leave-active {
  transition: opacity 0.18s ease;
}

.dialog-fade-enter-active .confirm-modal-card,
.dialog-fade-leave-active .confirm-modal-card {
  transition: transform 0.2s cubic-bezier(0.16, 1, 0.3, 1), opacity 0.18s ease;
}

.dialog-fade-enter-from,
.dialog-fade-leave-to {
  opacity: 0;
}

.dialog-fade-enter-from .confirm-modal-card,
.dialog-fade-leave-to .confirm-modal-card {
  opacity: 0;
  transform: scale(0.96) translateY(4px);
}
</style>
