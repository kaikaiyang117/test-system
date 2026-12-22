<template>
  <div class="app-shell">
    <PlatformTopBar />
    <DebugControlStrip />

    <div class="app-workspace">
      <main class="workspace-center">
        <ClusterTopologyView v-if="store.activeTab === 'topology'" />
        <FlowScriptEditorView v-else-if="store.activeTab === 'editor'" />
        <TestReportCurveView v-else-if="store.activeTab === 'reports'" />
      </main>

      <NodeResourceManualPanel v-if="store.showRightTree" />
    </div>

    <PlatformStatusBar />
  </div>
</template>

<script setup lang="ts">
import { onMounted, onUnmounted } from 'vue'
import { useTestPlatformStore } from '@/stores/testPlatform'
import PlatformTopBar from '@/components/layout/PlatformTopBar.vue'
import DebugControlStrip from '@/components/layout/DebugControlStrip.vue'
import PlatformStatusBar from '@/components/layout/PlatformStatusBar.vue'
import ClusterTopologyView from '@/components/views/ClusterTopologyView.vue'
import FlowScriptEditorView from '@/components/views/FlowScriptEditorView.vue'
import TestReportCurveView from '@/components/views/TestReportCurveView.vue'
import NodeResourceManualPanel from '@/components/tree/NodeResourceManualPanel.vue'

const store = useTestPlatformStore()

onMounted(() => {
  store.initializePlatform()
})

onUnmounted(() => {
  store.disposePlatform()
})
</script>

<style scoped>
.app-shell {
  display: flex;
  flex-direction: column;
  height: 100%;
  background: var(--bg-primary);
}

.app-workspace {
  flex: 1;
  min-height: 0;
  display: flex;
  overflow: hidden;
}

.workspace-center {
  flex: 1;
  min-width: 0;
  display: flex;
  flex-direction: column;
  overflow: hidden;
}
</style>
