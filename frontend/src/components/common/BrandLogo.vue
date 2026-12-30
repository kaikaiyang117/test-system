<template>
  <svg
    :width="size"
    :height="size"
    viewBox="0 0 32 32"
    fill="none"
    class="brand-logo-svg"
    aria-hidden="true"
  >
    <defs>
      <linearGradient :id="gradId" x1="2" y1="2" x2="30" y2="30" gradientUnits="userSpaceOnUse">
        <stop offset="0%" stop-color="#2563EB" />
        <stop offset="100%" stop-color="#1D4ED8" />
      </linearGradient>
    </defs>
    <rect width="32" height="32" rx="8" :fill="`url(#${gradId})`" />
    <rect
      x="0.75"
      y="0.75"
      width="30.5"
      height="30.5"
      rx="7.25"
      stroke="#FFFFFF"
      stroke-opacity="0.16"
      stroke-width="1.5"
    />
    <path
      d="M12.5 16H16M16 16V10.5C16 9.95 16.45 9.5 17 9.5H19.5M16 16V21.5C16 22.05 16.45 22.5 17 22.5H19.5"
      stroke="#FFFFFF"
      stroke-width="2.1"
      stroke-linecap="round"
      stroke-linejoin="round"
      stroke-opacity="0.9"
    />
    <rect x="6" y="12.5" width="7" height="7" rx="2" fill="#FFFFFF" />
    <rect x="19" y="6.25" width="6.75" height="6.75" rx="2" fill="#FFFFFF" />
    <rect x="19" y="19" width="6.75" height="6.75" rx="2" fill="#FFFFFF" fill-opacity="0.78" />
  </svg>
</template>

<script setup lang="ts">
const props = withDefaults(defineProps<{ size?: number }>(), {
  size: 26
})
const gradId = `brand-bg-${Math.random().toString(36).slice(2, 8)}`
</script>

<style scoped>
.brand-logo-svg {
  display: block;
  flex-shrink: 0;
  filter: drop-shadow(0 1px 2px rgba(29, 78, 216, 0.22));
}
</style>
