<template>
  <Teleport to="body">
    <div class="toast-overlay-stack" aria-live="polite" aria-atomic="false">
      <TransitionGroup name="slide">
        <div
          v-for="item in toastList"
          :key="item.id"
          class="toast-card"
          :class="'tone-' + item.tone"
          role="status"
        >
          <span class="toast-badge" :class="'tone-' + item.tone" aria-hidden="true">
            {{ badgeChar(item.tone) }}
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
            ×
          </button>
        </div>
      </TransitionGroup>
    </div>
  </Teleport>
</template>

<script setup lang="ts">
import { toastList, dismissToast, type ToastRecord } from '@/utils/uxFeedback'

function badgeChar(tone: ToastRecord['tone']): string {
  if (tone === 'success') return '✓'
  if (tone === 'error') return '✕'
  if (tone === 'warn') return '!'
  return 'i'
}
</script>

<style scoped>
.toast-overlay-stack {
  position: fixed;
  top: 60px;
  right: 16px;
  z-index: var(--z-toast, 9999);
  display: flex;
  flex-direction: column;
  gap: 8px;
  max-width: 380px;
  width: calc(100vw - 32px);
  pointer-events: none;
}

.toast-card {
  pointer-events: auto;
  background: #FFFFFF;
  border: 1px solid #CBD5E1;
  border-left-width: 4px;
  border-radius: 8px;
  box-shadow: 0 8px 22px rgba(15, 23, 42, 0.12);
  padding: 10px 12px;
  display: flex;
  align-items: flex-start;
  gap: 10px;
}

.toast-card.tone-success {
  border-left-color: #16A34A;
}

.toast-card.tone-error {
  border-left-color: #DC2626;
}

.toast-card.tone-warn {
  border-left-color: #D97706;
}

.toast-card.tone-info {
  border-left-color: #1D6FE2;
}

.toast-badge {
  width: 20px;
  height: 20px;
  border-radius: 50%;
  display: inline-flex;
  align-items: center;
  justify-content: center;
  font-size: 11.5px;
  font-weight: 800;
  flex-shrink: 0;
  margin-top: 1px;
}

.toast-badge.tone-success {
  background: #DCFCE7;
  color: #15803D;
}

.toast-badge.tone-error {
  background: #FEE2E2;
  color: #B91C1C;
}

.toast-badge.tone-warn {
  background: #FEF3C7;
  color: #B45309;
}

.toast-badge.tone-info {
  background: #DBEAFE;
  color: #1D4ED8;
}

.toast-content {
  flex: 1;
  min-width: 0;
}

.toast-title {
  font-size: 12.5px;
  font-weight: 700;
  color: #0F172A;
  line-height: 1.35;
}

.toast-detail {
  margin-top: 3px;
  font-size: 11.5px;
  color: #475569;
  line-height: 1.45;
  word-break: break-word;
}

.toast-close {
  border: none;
  background: transparent;
  color: #64748B;
  font-size: 17px;
  line-height: 1;
  padding: 0 4px;
  border-radius: 4px;
  cursor: pointer;
  flex-shrink: 0;
}

.toast-close:hover {
  background: #F1F5F9;
  color: #0F172A;
}
</style>
