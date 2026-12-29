<template>
  <svg
    class="ui-icon"
    :width="size"
    :height="size"
    viewBox="0 0 24 24"
    fill="none"
    stroke="currentColor"
    :stroke-width="strokeWidth"
    stroke-linecap="round"
    stroke-linejoin="round"
    aria-hidden="true"
  >
    <!-- bolt: Event trigger / fast action -->
    <polygon v-if="name === 'bolt'" points="13 2 3 14 12 14 11 22 21 10 12 10 13 2" />

    <!-- clock: Delay / elapsed timer / empty monitor -->
    <template v-else-if="name === 'clock'">
      <circle cx="12" cy="12" r="9" />
      <polyline points="12 7 12 12 15.5 14" />
    </template>

    <!-- tag: Batch remark label -->
    <template v-else-if="name === 'tag'">
      <path d="M20.59 13.41l-7.17 7.17a2 2 0 0 1-2.83 0L2 12V2h10l8.59 8.59a2 2 0 0 1 0 2.82z" />
      <line x1="7" y1="7" x2="7.01" y2="7" />
    </template>

    <!-- edit: Inline edit pencil -->
    <template v-else-if="name === 'edit'">
      <path d="M12 20h9" />
      <path d="M16.5 3.5a2.12 2.12 0 0 1 3 3L7 19l-4 1 1-4L16.5 3.5z" />
    </template>

    <!-- search: Zoom / filter search -->
    <template v-else-if="name === 'search'">
      <circle cx="11" cy="11" r="7.5" />
      <line x1="20.5" y1="20.5" x2="16.3" y2="16.3" />
    </template>

    <!-- settings: Gear / configuration / thresholds -->
    <template v-else-if="name === 'settings'">
      <circle cx="12" cy="12" r="3" />
      <path d="M19.4 15a1.65 1.65 0 0 0 .33 1.82l.06.06a2 2 0 1 1-2.83 2.83l-.06-.06a1.65 1.65 0 0 0-1.82-.33 1.65 1.65 0 0 0-1 1.51V21a2 2 0 1 1-4 0v-.09A1.65 1.65 0 0 0 9 19.4a1.65 1.65 0 0 0-1.82.33l-.06.06a2 2 0 1 1-2.83-2.83l.06-.06a1.65 1.65 0 0 0 .33-1.82 1.65 1.65 0 0 0-1.51-1H3a2 2 0 1 1 0-4h.09A1.65 1.65 0 0 0 4.6 9a1.65 1.65 0 0 0-.33-1.82l-.06-.06a2 2 0 1 1 2.83-2.83l.06.06a1.65 1.65 0 0 0 1.82.33H9a1.65 1.65 0 0 0 1-1.51V3a2 2 0 1 1 4 0v.09a1.65 1.65 0 0 0 1 1.51 1.65 1.65 0 0 0 1.82-.33l.06-.06a2 2 0 1 1 2.83 2.83l-.06.06a1.65 1.65 0 0 0-.33 1.82V9a1.65 1.65 0 0 0 1.51 1H21a2 2 0 1 1 0 4h-.09a1.65 1.65 0 0 0-1.51 1z" />
    </template>

    <!-- sliders: Threshold tuning -->
    <template v-else-if="name === 'sliders'">
      <line x1="4" y1="21" x2="4" y2="14" />
      <line x1="4" y1="10" x2="4" y2="3" />
      <line x1="12" y1="21" x2="12" y2="12" />
      <line x1="12" y1="8" x2="12" y2="3" />
      <line x1="20" y1="21" x2="20" y2="16" />
      <line x1="20" y1="12" x2="20" y2="3" />
      <line x1="1" y1="14" x2="7" y2="14" />
      <line x1="9" y1="8" x2="15" y2="8" />
      <line x1="17" y1="16" x2="23" y2="16" />
    </template>

    <!-- download: Export file / figure -->
    <template v-else-if="name === 'download'">
      <path d="M21 15v4a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2v-4" />
      <polyline points="7 10 12 15 17 10" />
      <line x1="12" y1="15" x2="12" y2="3" />
    </template>

    <!-- swap: Swap A / B batches -->
    <template v-else-if="name === 'swap'">
      <polyline points="16 3 21 8 16 13" />
      <line x1="21" y1="8" x2="3" y2="8" />
      <polyline points="8 21 3 16 8 11" />
      <line x1="3" y1="16" x2="21" y2="16" />
    </template>

    <!-- play: Continuous test run -->
    <polygon v-else-if="name === 'play'" points="6 4 20 12 6 20 6 4" fill="currentColor" stroke="none" />

    <!-- step: Single-step debug -->
    <template v-else-if="name === 'step'">
      <polygon points="5 5 14 12 5 19 5 5" fill="currentColor" stroke="none" />
      <line x1="18" y1="5" x2="18" y2="19" stroke-width="2.4" />
    </template>

    <!-- cluster: Cluster profile switcher -->
    <template v-else-if="name === 'cluster'">
      <polygon points="12 2 2 7 12 12 22 7 12 2" />
      <polyline points="2 17 12 22 22 17" />
      <polyline points="2 12 12 17 22 12" />
    </template>

    <!-- refresh: Reload / revise -->
    <template v-else-if="name === 'refresh'">
      <polyline points="23 4 23 10 17 10" />
      <polyline points="1 20 1 14 7 14" />
      <path d="M3.51 9a9 9 0 0 1 14.85-3.36L23 10M1 14l4.64 4.36A9 9 0 0 0 20.49 15" />
    </template>

    <!-- branch: Branch join / condition -->
    <template v-else-if="name === 'branch'">
      <line x1="6" y1="3" x2="6" y2="15" />
      <circle cx="18" cy="6" r="3" />
      <circle cx="6" cy="18" r="3" />
      <path d="M18 9a9 9 0 0 1-9 9" />
    </template>

    <!-- chart: Evaluation report & analytics -->
    <template v-else-if="name === 'chart'">
      <polyline points="3 3 3 21 21 21" />
      <polyline points="7 15 11 10 15 13 20 6" />
    </template>

    <!-- help: Shortcuts / help guide -->
    <template v-else-if="name === 'help'">
      <circle cx="12" cy="12" r="9.5" />
      <path d="M9.2 9a2.8 2.8 0 0 1 5.45.93c0 1.87-2.65 2.5-2.65 4.07" />
      <line x1="12" y1="17.5" x2="12.01" y2="17.5" />
    </template>
  </svg>
</template>

<script setup lang="ts">
withDefaults(
  defineProps<{
    name:
      | 'bolt'
      | 'clock'
      | 'tag'
      | 'edit'
      | 'search'
      | 'settings'
      | 'sliders'
      | 'download'
      | 'swap'
      | 'play'
      | 'step'
      | 'cluster'
      | 'refresh'
      | 'branch'
      | 'chart'
      | 'help'
    size?: number
    strokeWidth?: number
  }>(),
  {
    size: 14,
    strokeWidth: 2
  }
)
</script>

<style scoped>
.ui-icon {
  display: inline-block;
  vertical-align: -0.16em;
  flex-shrink: 0;
}
</style>
