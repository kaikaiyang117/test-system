<template>
  <div class="app-shell">
    <PlatformTopBar />
    <DebugControlStrip />

    <div class="app-workspace">
      <main class="workspace-center">
        <ClusterTopologyView v-if="store.activeTab === 'topology'" />
        <FlowScriptEditorView v-else-if="store.activeTab === 'editor'" />
        <CollaborativeMonitorView v-else-if="store.activeTab === 'monitor'" />
        <TestReportCurveView v-else-if="store.activeTab === 'reports'" />
      </main>
    </div>

    <PlatformStatusBar />

    <ConfirmDialogModal />
    <ToastOverlay />
    <ShortcutsHelpModal />
    <ClusterConfigDrawer />
  </div>
</template>

<script setup lang="ts">
import { watch, onMounted, onUnmounted } from 'vue'
import { useTestPlatformStore } from '@/stores/testPlatform'
import { resolveVerdictDisplay } from '@/utils/reportExporter'
import { sanitizeDisplayText } from '@/utils/displayFormatters'
import {
  pushToast,
  openShortcutsHelp,
  confirmState,
  shortcutsHelpVisible
} from '@/utils/uxFeedback'
import PlatformTopBar from '@/components/layout/PlatformTopBar.vue'
import DebugControlStrip from '@/components/layout/DebugControlStrip.vue'
import PlatformStatusBar from '@/components/layout/PlatformStatusBar.vue'
import ClusterTopologyView from '@/components/views/ClusterTopologyView.vue'
import FlowScriptEditorView from '@/components/views/FlowScriptEditorView.vue'
import CollaborativeMonitorView from '@/components/views/CollaborativeMonitorView.vue'
import TestReportCurveView from '@/components/views/TestReportCurveView.vue'
import ConfirmDialogModal from '@/components/common/ConfirmDialogModal.vue'
import ToastOverlay from '@/components/common/ToastOverlay.vue'
import ShortcutsHelpModal from '@/components/common/ShortcutsHelpModal.vue'
import ClusterConfigDrawer from '@/components/common/ClusterConfigDrawer.vue'

const DEFAULT_DOC_TITLE = '无人群分布式软件业务测试编排系统'

const store = useTestPlatformStore()
let titleResetTimer: ReturnType<typeof setTimeout> | null = null

function clearTitleAlert() {
  if (titleResetTimer) {
    clearTimeout(titleResetTimer)
    titleResetTimer = null
  }
  if (typeof document !== 'undefined') {
    document.title = DEFAULT_DOC_TITLE
  }
}

watch(
  () => store.activeTab,
  (tab) => {
    if (tab === 'monitor' || tab === 'reports') {
      clearTitleAlert()
    }
  }
)

watch(
  () => Boolean(store.activeRun.running),
  (isRunning, wasRunning) => {
    if (wasRunning === true && isRunning === false && store.activeRun.run_id) {
      const vd = resolveVerdictDisplay(store.activeRun)
      const isPass =
        (store.activeRun.verdict || '').toUpperCase() === 'PASS' || vd.codeTone === 'pass'
      const caseLabel = sanitizeDisplayText(
        store.activeRun.case_name || store.activeRun.run_id || '测试批次'
      )
      const summaryText = sanitizeDisplayText(store.activeRun.summary || '')

      const toastTone =
        vd.codeTone === 'pass'
          ? 'success'
          : vd.codeTone === 'warn'
            ? 'warn'
            : 'error'

      pushToast({
        title: `测试运行结束 · ${vd.codeLabel}`,
        detail: summaryText ? `${caseLabel} — ${summaryText}` : caseLabel,
        tone: toastTone,
        durationMs: 5200
      })

      if (store.activeTab !== 'monitor' && typeof document !== 'undefined') {
        clearTitleAlert()
        document.title = `${isPass ? '[✓ 达标]' : '[✗ 未达标]'} ${DEFAULT_DOC_TITLE}`
        titleResetTimer = setTimeout(() => {
          titleResetTimer = null
          document.title = DEFAULT_DOC_TITLE
        }, 9000)
      }

      try {
        if (typeof Notification !== 'undefined' && Notification?.permission === 'granted') {
          new Notification(
            `${isPass ? '✓ 测试达标' : '✗ 测试未达标'} · ${vd.codeLabel}`,
            {
              body: summaryText ? `${caseLabel}\n${summaryText}` : caseLabel,
              silent: false
            }
          )
        }
      } catch {
        // Ignore desktop notification errors in restricted environments
      }
    }
  }
)

function isEditableElement(target: EventTarget | null): boolean {
  const el = target as HTMLElement | null
  if (!el) return false
  const tag = (el.tagName || '').toUpperCase()
  if (tag === 'INPUT' || tag === 'TEXTAREA' || tag === 'SELECT') return true
  return Boolean(el.isContentEditable)
}

function handleGlobalKeydown(ev: KeyboardEvent) {
  if (confirmState.value.visible) return
  if (ev.key === 'F1') {
    ev.preventDefault()
    if (!shortcutsHelpVisible.value) {
      openShortcutsHelp()
    }
    return
  }
  if (
    ev.key === '?' &&
    !ev.ctrlKey &&
    !ev.metaKey &&
    !ev.altKey &&
    !isEditableElement(ev.target)
  ) {
    ev.preventDefault()
    openShortcutsHelp()
  }
}

function handleBeforeUnload(ev: BeforeUnloadEvent) {
  if (store.editorDirty) {
    ev.preventDefault()
    ev.returnValue = ''
  }
}

onMounted(() => {
  store.initializePlatform()
  window.addEventListener('keydown', handleGlobalKeydown)
  window.addEventListener('beforeunload', handleBeforeUnload)
})

onUnmounted(() => {
  clearTitleAlert()
  window.removeEventListener('keydown', handleGlobalKeydown)
  window.removeEventListener('beforeunload', handleBeforeUnload)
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
