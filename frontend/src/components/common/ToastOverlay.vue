<template>
  <Teleport to="body">
    <div class="toast-overlay-stack" aria-live="polite" aria-atomic="false">
      <TransitionGroup name="toast-pop">
        <div
          v-for="item in toastList"
          :key="item.id"
          class="toast-card"
          :class="'tone-' + item.tone"
          role="status"
        >
          <span class="toast-icon" :class="'tone-' + item.tone" aria-hidden="true">
            <svg v-if="item.tone === 'success'" viewBox="0 0 20 20" width="18" height="18" fill="none">
              <circle cx="10" cy="10" r="9" fill="currentColor" fill-opacity="0.14" />
              <path d="M6.5 10.2L8.9 12.6L13.7 7.6" stroke="currentColor" stroke-width="1.9" stroke-linecap="round" stroke-linejoin="round" />
            </svg>
            <svg v-else-if="item.tone === 'error'" viewBox="0 0 20 20" width="18" height="18" fill="none">
              <circle cx="10" cy="10" r="9" fill="currentColor" fill-opacity="0.14" />
              <path d="M7.2 7.2L12.8 12.8M12.8 7.2L7.2 12.8" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" />
            </svg>
            <svg v-else-if="item.tone === 'warn'" viewBox="0 0 20 20" width="18" height="18" fill="none">
              <circle cx="10" cy="10" r="9" fill="currentColor" fill-opacity="0.14" />
              <path d="M10 6.3V10.6" stroke="currentColor" stroke-width="1.9" stroke-linecap="round" />
              <circle cx="10" cy="13.4" r="1.05" fill="currentColor" />
            </svg>
            <svg v-else viewBox="0 0 20 20" width="18" height="18" fill="none">
              <circle cx="10" cy="10" r="9" fill="currentColor" fill-opacity="0.14" />
              <path d="M10 9.4V13.6" stroke="currentColor" stroke-width="1.85" stroke-linecap="round" />
              <circle cx="10" cy="6.6" r="1.05" fill="currentColor" />
            </svg>
          </span>

          <div class="toast-content">
            <div class="toast-title">{{ item.title }}</div>
            <div v-if="item.detail" class="toast-detail">{{ item.detail }}</div>
          </div>

          <button
            type="button"
            class="toast-close"
            aria-label="关闭通知"
            @click="dismissToast(item.id)"
          >
            <svg viewBox="0 0 16 16" width="13" height="13" fill="none" stroke="currentColor" stroke-width="1.7" stroke-linecap="round">
              <path d="M4 4L12 12M12 4L4 12" />
            </svg>
          </button>
        </div>
      </TransitionGroup>
    </div>
  </Teleport>
</template>

<script setup lang="ts">
import { toastList, dismissToast } from '@/utils/uxFeedback'
</script>

<style scoped>
.toast-overlay-stack {
  position: fixed;
  top: 14px;
  left: 50%;
  transform: translateX(-50%);
  z-index: var(--z-toast, 9999);
  display: flex;
  flex-direction: column;
  align-items: center;
  gap: 8px;
  max-width: min(380px, calc(100vw - 32px));
  pointer-events: none;
}

.toast-card {
  pointer-events: auto;
  min-width: 248px;
  max-width: 360px;
  background: rgba(255, 255, 255, 0.94);
  backdrop-filter: blur(14px) saturate(160%);
  -webkit-backdrop-filter: blur(14px) saturate(160%);
  border: 1px solid rgba(15, 23, 42, 0.08);
  border-radius: 12px;
  box-shadow:
    0 1px 2px rgba(15, 23, 42, 0.04),
    0 8px 24px -4px rgba(15, 23, 42, 0.11),
    0 20px 38px -12px rgba(15, 23, 42, 0.08);
  padding: 11px 12px 11px 13px;
  display: flex;
  align-items: flex-start;
  gap: 10px;
}

.toast-icon {
  display: inline-flex;
  align-items: center;
  justify-content: center;
  flex-shrink: 0;
  margin-top: 1px;
}

.toast-icon.tone-success {
  color: #10B981;
}

.toast-icon.tone-error {
  color: #EF4444;
}

.toast-icon.tone-warn {
  color: #F59E0B;
}

.toast-icon.tone-info {
  color: #2563EB;
}

.toast-content {
  flex: 1;
  min-width: 0;
  padding-top: 0.5px;
}

.toast-title {
  font-size: 13px;
  font-weight: 600;
  color: #0F172A;
  letter-spacing: -0.01em;
  line-height: 1.38;
}

.toast-detail {
  margin-top: 2px;
  font-size: 12px;
  color: #64748B;
  line-height: 1.45;
  word-break: break-word;
}

.toast-close {
  width: 22px;
  height: 22px;
  margin: -2px -2px 0 2px;
  border: none;
  background: transparent;
  color: #94A3B8;
  border-radius: 6px;
  display: inline-flex;
  align-items: center;
  justify-content: center;
  cursor: pointer;
  flex-shrink: 0;
  transition: background 0.14s ease, color 0.14s ease;
}

.toast-close:hover {
  background: rgba(15, 23, 42, 0.06);
  color: #334155;
}

.toast-pop-enter-active {
  transition:
    opacity 0.2s cubic-bezier(0.16, 1, 0.3, 1),
    transform 0.24s cubic-bezier(0.16, 1, 0.3, 1);
}

.toast-pop-leave-active {
  transition:
    opacity 0.16s ease-in,
    transform 0.18s ease-in;
}

.toast-pop-enter-from {
  opacity: 0;
  transform: translateY(-10px) scale(0.96);
}

.toast-pop-leave-to {
  opacity: 0;
  transform: translateY(-6px) scale(0.97);
}

.toast-pop-move {
  transition: transform 0.2s cubic-bezier(0.16, 1, 0.3, 1);
}
</style>
