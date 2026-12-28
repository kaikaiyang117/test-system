<template>
  <Teleport to="body">
    <Transition name="fade">
      <div
        v-if="shortcutsHelpVisible"
        class="shortcuts-modal-backdrop"
        role="dialog"
        aria-modal="true"
        aria-labelledby="shortcuts-help-title"
        @mousedown.self="closeShortcutsHelp"
      >
        <div class="shortcuts-modal-card">
          <div class="shortcuts-header">
            <div class="hdr-left">
              <span class="hdr-badge">?</span>
              <div>
                <h3 id="shortcuts-help-title" class="hdr-title">系统操作指南与快捷交互速查</h3>
                <p class="hdr-sub">四步测试编排流程、键盘快捷键与高频交互技巧一览</p>
              </div>
            </div>
            <button
              type="button"
              class="hdr-close-x"
              aria-label="关闭操作指南"
              @click="closeShortcutsHelp"
            >
              ×
            </button>
          </div>

          <div class="shortcuts-grid">
            <!-- Left Column: 4-Step Workflow Guide -->
            <section class="guide-col">
              <h4 class="sec-title">四步闭环测试工作流</h4>
              <ol class="workflow-list">
                <li>
                  <span class="step-num">1</span>
                  <div class="step-desc">
                    <strong>环境与资源装配</strong>
                    <p>核查受控节点与业务实例在线状态，执行环境装配预设或清除残留故障，右侧资源树支持单步调测。</p>
                  </div>
                </li>
                <li>
                  <span class="step-num">2</span>
                  <div class="step-desc">
                    <strong>业务编排与预检</strong>
                    <p>可视化流程图与 <code>.tdsl</code> 脚本无损双向同步，配置场景参数、周期采样与事件监听，通过静态预检后即可施测。</p>
                  </div>
                </li>
                <li>
                  <span class="step-num">3</span>
                  <div class="step-desc">
                    <strong>协同执行监控</strong>
                    <p>实时展示三阶段进度、跨节点并发泳道时序图、多序列采样推进曲线以及断点单步放行控制。</p>
                  </div>
                </li>
                <li>
                  <span class="step-num">4</span>
                  <div class="step-desc">
                    <strong>测试评定报告</strong>
                    <p>自动生成三层递进判定结论与量化评估指标，支持批次检索备注、参考基线阈值配置、跨批次对比与图表导出。</p>
                  </div>
                </li>
              </ol>
            </section>

            <!-- Right Column: Keyboard Shortcuts & Interactive Tips -->
            <section class="guide-col">
              <h4 class="sec-title">键盘快捷键</h4>
              <div class="kbd-table">
                <div class="kbd-row">
                  <span class="kbd-keys"><kbd>Ctrl</kbd> + <kbd>S</kbd></span>
                  <span class="kbd-action">保存脚本与流程图修改</span>
                </div>
                <div class="kbd-row">
                  <span class="kbd-keys"><kbd>Ctrl</kbd> + <kbd>Enter</kbd></span>
                  <span class="kbd-action">预检并启动连续测试</span>
                </div>
                <div class="kbd-row">
                  <span class="kbd-keys"><kbd>Delete</kbd></span>
                  <span class="kbd-action">删除选中流程节点</span>
                </div>
                <div class="kbd-row">
                  <span class="kbd-keys"><kbd>F1</kbd> / <kbd>?</kbd></span>
                  <span class="kbd-action">打开本操作指南弹窗</span>
                </div>
                <div class="kbd-row">
                  <span class="kbd-keys"><kbd>Esc</kbd></span>
                  <span class="kbd-action">关闭弹窗或取消确认框</span>
                </div>
              </div>

              <h4 class="sec-title sec-mt">面板与图表高频交互技巧</h4>
              <ul class="tips-list">
                <li>
                  <strong>面板比例自由调节：</strong>拖拽各视图分隔线调整高宽比例，<strong>双击分隔线</strong>即可一键恢复默认布局。
                </li>
                <li>
                  <strong>图码双向定位同步：</strong>在业务编排页<strong>单击流程节点或脚本行</strong>，可自动高亮并滚动定位对应代码行与流程块。
                </li>
                <li>
                  <strong>曲线十字准星与局部缩放：</strong>鼠标悬停曲线可同步读取多序列精确数值；在报告曲线区<strong>横向框选时间段</strong>可放大细节（双击图表重置全时段）。
                </li>
              </ul>
            </section>
          </div>

          <div class="shortcuts-footer">
            <span class="footer-hint">提示：非输入状态下按 <kbd>F1</kbd> 或 <kbd>?</kbd> 可随时唤出本指南</span>
            <button ref="okBtnRef" type="button" class="shortcuts-ok-btn" @click="closeShortcutsHelp">
              知道了
            </button>
          </div>
        </div>
      </div>
    </Transition>
  </Teleport>
</template>

<script setup lang="ts">
import { ref, watch, nextTick, onMounted, onUnmounted } from 'vue'
import { shortcutsHelpVisible, closeShortcutsHelp, confirmState } from '@/utils/uxFeedback'

const okBtnRef = ref<HTMLButtonElement | null>(null)
let previousTriggerEl: HTMLElement | null = null

watch(shortcutsHelpVisible, (visible) => {
  if (visible) {
    if (typeof document !== 'undefined') {
      previousTriggerEl = document.activeElement instanceof HTMLElement ? document.activeElement : null
    }
    nextTick(() => {
      okBtnRef.value?.focus()
    })
  } else if (previousTriggerEl) {
    const el = previousTriggerEl
    previousTriggerEl = null
    nextTick(() => {
      if (typeof document !== 'undefined' && document.contains(el)) {
        el.focus({ preventScroll: true })
      }
    })
  }
})

function handleKeydown(ev: KeyboardEvent) {
  if (!shortcutsHelpVisible.value || confirmState.value.visible) return
  if (ev.key === 'Escape') {
    ev.preventDefault()
    ev.stopPropagation()
    closeShortcutsHelp()
  }
}

onMounted(() => {
  window.addEventListener('keydown', handleKeydown, true)
})

onUnmounted(() => {
  window.removeEventListener('keydown', handleKeydown, true)
})
</script>

<style scoped>
.shortcuts-modal-backdrop {
  position: fixed;
  inset: 0;
  z-index: var(--z-help, 9985);
  background: rgba(15, 23, 42, 0.34);
  display: flex;
  align-items: center;
  justify-content: center;
  padding: 20px;
}

.shortcuts-modal-card {
  width: 100%;
  max-width: 780px;
  max-height: calc(100vh - 48px);
  background: #FFFFFF;
  border: 1px solid #CBD5E1;
  border-radius: 10px;
  box-shadow: 0 16px 38px rgba(15, 23, 42, 0.16);
  display: flex;
  flex-direction: column;
  overflow: hidden;
}

.shortcuts-header {
  padding: 14px 18px;
  background: #F8FAFC;
  border-bottom: 1px solid #E2E8F0;
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 12px;
}

.hdr-left {
  display: flex;
  align-items: center;
  gap: 11px;
}

.hdr-badge {
  width: 28px;
  height: 28px;
  border-radius: 7px;
  background: #E6F0FD;
  border: 1px solid #93C5FD;
  color: #1D4ED8;
  font-weight: 800;
  font-size: 14px;
  display: inline-flex;
  align-items: center;
  justify-content: center;
  flex-shrink: 0;
}

.hdr-title {
  font-size: 15px;
  font-weight: 700;
  color: #0F172A;
}

.hdr-sub {
  font-size: 12px;
  color: #64748B;
  margin-top: 2px;
}

.hdr-close-x {
  border: none;
  background: transparent;
  color: #64748B;
  font-size: 20px;
  line-height: 1;
  padding: 2px 6px;
  border-radius: 4px;
  cursor: pointer;
}

.hdr-close-x:hover {
  background: #E2E8F0;
  color: #0F172A;
}

.shortcuts-grid {
  padding: 16px 18px;
  display: grid;
  grid-template-columns: 1fr 1fr;
  gap: 20px;
  overflow-y: auto;
}

@media (max-width: 720px) {
  .shortcuts-grid {
    grid-template-columns: 1fr;
  }
}

.guide-col {
  display: flex;
  flex-direction: column;
}

.sec-title {
  font-size: 12.5px;
  font-weight: 700;
  color: #1E293B;
  padding-bottom: 7px;
  margin-bottom: 10px;
  border-bottom: 1px solid #E2E8F0;
}

.sec-mt {
  margin-top: 14px;
}

.workflow-list {
  list-style: none;
  display: flex;
  flex-direction: column;
  gap: 10px;
}

.workflow-list li {
  display: flex;
  align-items: flex-start;
  gap: 10px;
  background: #F8FAFC;
  border: 1px solid #E2E8F0;
  border-radius: 7px;
  padding: 9px 11px;
}

.step-num {
  width: 21px;
  height: 21px;
  border-radius: 50%;
  background: #1D6FE2;
  color: #FFFFFF;
  font-size: 11.5px;
  font-weight: 700;
  display: inline-flex;
  align-items: center;
  justify-content: center;
  flex-shrink: 0;
  margin-top: 1px;
}

.step-desc strong {
  display: block;
  font-size: 12.5px;
  color: #0F172A;
  margin-bottom: 2px;
}

.step-desc p {
  font-size: 11.5px;
  color: #475569;
  line-height: 1.5;
}

.step-desc code {
  font-family: var(--font-mono);
  font-size: 11px;
  background: #EFF6FF;
  color: #1D4ED8;
  padding: 1px 4px;
  border-radius: 3px;
}

.kbd-table {
  display: flex;
  flex-direction: column;
  gap: 7px;
}

.kbd-row {
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 10px;
  padding: 6px 10px;
  background: #F8FAFC;
  border: 1px solid #E2E8F0;
  border-radius: 6px;
  font-size: 12px;
}

.kbd-keys {
  display: inline-flex;
  align-items: center;
  gap: 4px;
  color: #475569;
  font-weight: 600;
  white-space: nowrap;
}

kbd {
  display: inline-block;
  padding: 2px 6px;
  font-family: var(--font-mono);
  font-size: 11px;
  font-weight: 600;
  color: #0F172A;
  background: #FFFFFF;
  border: 1px solid #CBD5E1;
  border-bottom-width: 2px;
  border-radius: 4px;
  line-height: 1.2;
}

.kbd-action {
  color: #1E293B;
  font-weight: 500;
  text-align: right;
}

.tips-list {
  list-style: none;
  display: flex;
  flex-direction: column;
  gap: 8px;
}

.tips-list li {
  position: relative;
  padding-left: 13px;
  font-size: 12px;
  line-height: 1.55;
  color: #334155;
}

.tips-list li::before {
  content: '';
  position: absolute;
  left: 2px;
  top: 7px;
  width: 5px;
  height: 5px;
  border-radius: 50%;
  background: #1D6FE2;
}

.tips-list strong {
  color: #0F172A;
}

.shortcuts-footer {
  padding: 10px 18px;
  background: #F8FAFC;
  border-top: 1px solid #E2E8F0;
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 12px;
}

.footer-hint {
  font-size: 11.5px;
  color: #64748B;
}

.shortcuts-ok-btn {
  padding: 6px 16px;
  background: #1D6FE2;
  border: 1px solid #1D6FE2;
  color: #FFFFFF;
  border-radius: 6px;
  font-size: 12.5px;
  font-weight: 600;
  cursor: pointer;
  transition: background 0.15s ease;
}

.shortcuts-ok-btn:hover {
  background: #1D4ED8;
  border-color: #1D4ED8;
}
</style>
