<template>
  <div class="launcher-page">
    <header class="launcher-header">
      <div class="lh-brand">
        <BrandLogo :size="28" />
        <span class="lh-title">无人群分布式软件业务测试编排系统</span>
      </div>

      <div class="lh-endpoint">
        <span class="ep-status" :class="{ online: store.centerOnline }">
          <i class="ep-dot"></i>
          <span>{{ store.centerOnline ? '已连接' : '未连接' }}</span>
        </span>
        <div class="ep-input-box">
          <input
            v-model.trim="hostInput"
            class="ep-input text-mono"
            placeholder="127.0.0.1"
            aria-label="中心服务地址"
            @keydown.enter="handleReconnect"
          />
          <button
            type="button"
            class="ep-btn"
            :disabled="refreshing"
            @click="handleReconnect"
          >
            {{ refreshing ? '连接中…' : '连接' }}
          </button>
        </div>
      </div>
    </header>

    <main class="launcher-body">
      <div class="launcher-container">
        <div v-if="store.activeRun.running" class="active-run-banner">
          <div class="arb-left">
            <span class="arb-dot"></span>
            <strong>运行中</strong>
            <span class="arb-sub">{{ store.activeRun.case_name || store.activeRun.run_id }}</span>
          </div>
          <button
            type="button"
            class="btn-primary small"
            :disabled="Boolean(enteringId)"
            @click="enterActiveRunMonitor"
          >
            进入监控 →
          </button>
        </div>

        <section class="launcher-panel">
          <div class="panel-hdr">
            <div class="ph-left">
              <h1>集群配置</h1>
              <span class="ph-count tabular-nums">{{ store.profiles.length }}</span>
            </div>

            <div class="ph-actions">
              <label v-if="hasElectronClusterCtrl" class="auto-start-toggle">
                <input type="checkbox" v-model="autoStartLocalNodes" />
                <span>自动启动本机节点</span>
              </label>
              <button
                type="button"
                class="btn-ghost small"
                :disabled="refreshing"
                @click="handleRefresh"
              >
                刷新
              </button>
              <button
                type="button"
                class="btn-primary small"
                :disabled="!store.centerOnline || Boolean(enteringId)"
                @click="openCreateProfile"
              >
                + 新建配置
              </button>
            </div>
          </div>

          <div v-if="!store.centerOnline" class="empty-card">
            <div class="empty-title">未连接到中心服务 ({{ store.centerHost }}:10088)</div>
            <button type="button" class="btn-secondary small" :disabled="refreshing" @click="handleReconnect">
              重试连接
            </button>
          </div>

          <div v-else-if="store.profiles.length === 0" class="empty-card">
            <div class="empty-title">暂无集群配置</div>
            <button type="button" class="btn-primary small" @click="openCreateProfile">
              + 新建配置
            </button>
          </div>

          <div v-else class="profile-list">
            <article
              v-for="prof in store.profiles"
              :key="prof.id"
              class="profile-card"
              :class="{
                'is-entering': enteringId === prof.id,
                'is-loaded': prof.id === store.activeProfileId && store.onlineNodeCount > 0
              }"
            >
              <div class="pc-main">
                <div class="pc-top">
                  <h2 class="pc-name">{{ prof.name }}</h2>
                  <span class="pc-pill neutral tabular-nums">{{ prof.node_count ?? 0 }} 节点</span>
                  <span
                    v-if="prof.id === store.activeProfileId && store.onlineNodeCount > 0"
                    class="pc-pill online tabular-nums"
                  >
                    <i class="mini-dot"></i>
                    {{ store.onlineNodeCount }}/{{ store.nodes.length || prof.node_count || 0 }} 在线
                  </span>
                </div>
                <div class="pc-meta text-mono">
                  <span>{{ prof.id }}</span>
                  <span class="meta-sep">·</span>
                  <span>{{ prof.cluster_config }}</span>
                </div>
              </div>

              <div class="pc-actions">
                <button
                  type="button"
                  class="btn-ghost small"
                  :disabled="Boolean(enteringId)"
                  @click="openEditProfile(prof.id)"
                >
                  编辑
                </button>
                <button
                  type="button"
                  class="btn-primary small"
                  :disabled="Boolean(enteringId)"
                  @click="handleEnterProfile(prof)"
                >
                  {{ enteringId === prof.id ? enteringStatusText : '打开 →' }}
                </button>
              </div>
            </article>
          </div>
        </section>
      </div>
    </main>
  </div>
</template>

<script setup lang="ts">
import { ref, computed, watch } from 'vue'
import { useTestPlatformStore } from '@/stores/testPlatform'
import { pushToast } from '@/utils/uxFeedback'
import BrandLogo from '@/components/common/BrandLogo.vue'
import type { ClusterProfileMeta } from '@/types/platform'

const store = useTestPlatformStore()

const hostInput = ref(store.centerHost)
const refreshing = ref(false)
const enteringId = ref('')
const enteringStatusText = ref('加载中…')
const autoStartLocalNodes = ref(true)

const hasElectronClusterCtrl = computed(() => Boolean(window.electronAPI?.clusterStart))

watch(
  () => store.centerHost,
  (val) => {
    hostInput.value = val
  }
)

async function handleReconnect() {
  const next = hostInput.value.trim() || '127.0.0.1'
  hostInput.value = next
  refreshing.value = true
  try {
    store.centerHost = next
    await store.refreshLauncherState()
    pushToast({
      title: store.centerOnline ? '已连接中心服务' : '连接失败',
      detail: `${next}:10088`,
      tone: store.centerOnline ? 'success' : 'error'
    })
  } finally {
    refreshing.value = false
  }
}

async function handleRefresh() {
  refreshing.value = true
  try {
    await store.refreshLauncherState()
  } finally {
    refreshing.value = false
  }
}

function openCreateProfile() {
  store.openClusterConfigDrawer('create')
}

function openEditProfile(profileId: string) {
  store.openClusterConfigDrawer('edit', profileId)
}

async function enterActiveRunMonitor() {
  const targetId = store.activeProfileId || store.profiles[0]?.id || ''
  if (!targetId) return
  enteringId.value = targetId
  enteringStatusText.value = '接入中…'
  try {
    await store.enterWorkspace(targetId, { jumpToMonitor: true, startLocalNodes: false })
  } catch (err: any) {
    pushToast({
      title: '接入失败',
      detail: err?.message || String(err),
      tone: 'error'
    })
  } finally {
    enteringId.value = ''
  }
}

async function handleEnterProfile(prof: ClusterProfileMeta) {
  enteringId.value = prof.id
  const needStartLocal =
    hasElectronClusterCtrl.value &&
    autoStartLocalNodes.value &&
    !(prof.id === store.activeProfileId && store.onlineNodeCount > 0)

  enteringStatusText.value = needStartLocal ? '启动节点中…' : '加载中…'
  try {
    await store.enterWorkspace(prof.id, {
      jumpToMonitor: false,
      startLocalNodes: needStartLocal
    })
  } catch (err: any) {
    pushToast({
      title: `打开「${prof.name}」失败`,
      detail: err?.message || String(err),
      tone: 'error'
    })
  } finally {
    enteringId.value = ''
  }
}
</script>

<style scoped>
.launcher-page {
  height: 100%;
  display: flex;
  flex-direction: column;
  background: var(--bg-primary, #F3F5F8);
  color: var(--text-primary, #1E293B);
}

.launcher-header {
  height: 52px;
  min-height: 52px;
  padding: 0 24px;
  background: #FFFFFF;
  border-bottom: 1px solid var(--border, #E2E8F0);
  box-shadow: var(--shadow-xs);
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 16px;
  flex-shrink: 0;
}

.lh-brand {
  display: flex;
  align-items: center;
  gap: 10px;
}

.lh-mark {
  width: 28px;
  height: 28px;
  border-radius: 7px;
  background: #EFF6FF;
  border: 1px solid #BFDBFE;
  color: #1D6FE2;
  display: inline-flex;
  align-items: center;
  justify-content: center;
}

.lh-title {
  font-size: 14px;
  font-weight: 600;
  color: #0F172A;
  letter-spacing: -0.01em;
}

.lh-endpoint {
  display: flex;
  align-items: center;
  gap: 12px;
}

.ep-status {
  display: inline-flex;
  align-items: center;
  gap: 6px;
  font-size: 12px;
  color: #B91C1C;
  font-weight: 500;
}

.ep-status.online {
  color: #15803D;
}

.ep-dot {
  width: 7px;
  height: 7px;
  border-radius: 50%;
  background: #DC2626;
}

.ep-status.online .ep-dot {
  background: #16A34A;
}

.ep-input-box {
  display: inline-flex;
  align-items: center;
  background: #F8FAFC;
  border: 1px solid #CBD5E1;
  border-radius: 7px;
  padding: 2px 3px 2px 8px;
  gap: 6px;
}

.ep-input {
  width: 112px;
  height: 26px;
  border: none;
  background: transparent;
  color: #0F172A;
  font-size: 12px;
  outline: none;
}

.ep-btn {
  height: 26px;
  padding: 0 10px;
  border-radius: 5px;
  border: 1px solid #CBD5E1;
  background: #FFFFFF;
  color: #1E293B;
  font-size: 12px;
  font-weight: 500;
  cursor: pointer;
  transition: all 0.14s ease;
}

.ep-btn:hover:not(:disabled) {
  border-color: #1D6FE2;
  color: #1D6FE2;
  background: #EFF6FF;
}

.launcher-body {
  flex: 1;
  overflow-y: auto;
  padding: 48px 24px;
}

.launcher-container {
  max-width: 760px;
  margin: 0 auto;
  display: flex;
  flex-direction: column;
  gap: 16px;
}

.active-run-banner {
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 16px;
  padding: 10px 16px;
  border-radius: 10px;
  background: #EFF6FF;
  border: 1px solid #93C5FD;
}

.arb-left {
  display: flex;
  align-items: center;
  gap: 8px;
  font-size: 13px;
  color: #1E3A8A;
}

.arb-dot {
  width: 8px;
  height: 8px;
  border-radius: 50%;
  background: #1D6FE2;
  box-shadow: 0 0 0 3px rgba(29, 111, 226, 0.18);
}

.arb-sub {
  color: #1D4ED8;
}

.launcher-panel {
  background: #FFFFFF;
  border: 1px solid var(--border, #E2E8F0);
  border-radius: 12px;
  box-shadow: var(--shadow-sm);
  padding: 20px;
}

.panel-hdr {
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 12px;
  margin-bottom: 16px;
  padding-bottom: 14px;
  border-bottom: 1px solid #F1F5F9;
}

.ph-left {
  display: flex;
  align-items: center;
  gap: 8px;
}

.panel-hdr h1 {
  font-size: 16px;
  font-weight: 600;
  color: #0F172A;
}

.ph-count {
  font-size: 11.5px;
  font-weight: 600;
  color: #475569;
  background: #F1F5F9;
  padding: 1px 7px;
  border-radius: 999px;
}

.ph-actions {
  display: flex;
  align-items: center;
  gap: 10px;
}

.auto-start-toggle {
  display: inline-flex;
  align-items: center;
  gap: 6px;
  font-size: 12px;
  color: #475569;
  cursor: pointer;
  user-select: none;
  margin-right: 4px;
}

.auto-start-toggle input {
  accent-color: #1D6FE2;
  cursor: pointer;
}

.profile-list {
  display: flex;
  flex-direction: column;
  gap: 10px;
}

.profile-card {
  border: 1px solid #E2E8F0;
  border-radius: 10px;
  padding: 14px 16px;
  background: #FFFFFF;
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 16px;
  transition: border-color 0.14s ease, box-shadow 0.14s ease, background 0.14s ease;
}

.profile-card:hover {
  border-color: #93C5FD;
  box-shadow: 0 2px 8px rgba(29, 111, 226, 0.08);
  background: #FAFCFF;
}

.profile-card.is-loaded {
  border-color: #BFDBFE;
}

.pc-main {
  flex: 1;
  min-width: 0;
  display: flex;
  flex-direction: column;
  gap: 5px;
}

.pc-top {
  display: flex;
  align-items: center;
  gap: 8px;
  flex-wrap: wrap;
}

.pc-name {
  font-size: 14.5px;
  font-weight: 600;
  color: #0F172A;
}

.pc-pill {
  display: inline-flex;
  align-items: center;
  gap: 5px;
  font-size: 11.5px;
  font-weight: 500;
  padding: 2px 8px;
  border-radius: 999px;
}

.pc-pill.neutral {
  background: #F1F5F9;
  color: #475569;
}

.pc-pill.online {
  background: #DCFCE7;
  color: #15803D;
}

.mini-dot {
  width: 6px;
  height: 6px;
  border-radius: 50%;
  background: #16A34A;
}

.pc-meta {
  font-size: 11.5px;
  color: #94A3B8;
  display: flex;
  align-items: center;
  gap: 6px;
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: nowrap;
}

.meta-sep {
  color: #CBD5E1;
}

.pc-actions {
  display: flex;
  align-items: center;
  gap: 8px;
  flex-shrink: 0;
}

.empty-card {
  padding: 36px 20px;
  text-align: center;
  border: 1px dashed #CBD5E1;
  border-radius: 10px;
  background: #F8FAFC;
  display: flex;
  flex-direction: column;
  align-items: center;
  gap: 12px;
}

.empty-title {
  font-size: 13.5px;
  font-weight: 500;
  color: #475569;
}

.btn-primary,
.btn-secondary,
.btn-ghost {
  display: inline-flex;
  align-items: center;
  justify-content: center;
  gap: 5px;
  height: 30px;
  padding: 0 12px;
  border-radius: 6px;
  font-size: 12px;
  font-weight: 500;
  cursor: pointer;
  transition: all 0.14s ease;
  white-space: nowrap;
}

.btn-primary {
  background: #1D6FE2;
  border: 1px solid #1D6FE2;
  color: #FFFFFF;
}

.btn-primary:hover:not(:disabled) {
  background: #1D4ED8;
  border-color: #1D4ED8;
}

.btn-secondary {
  background: #FFFFFF;
  border: 1px solid #CBD5E1;
  color: #1E293B;
}

.btn-secondary:hover:not(:disabled) {
  border-color: #1D6FE2;
  color: #1D6FE2;
  background: #EFF6FF;
}

.btn-ghost {
  background: transparent;
  border: 1px solid #E2E8F0;
  color: #475569;
}

.btn-ghost:hover:not(:disabled) {
  background: #F8FAFC;
  border-color: #CBD5E1;
  color: #0F172A;
}

.btn-primary:disabled,
.btn-secondary:disabled,
.btn-ghost:disabled {
  opacity: 0.55;
  cursor: not-allowed;
}
</style>
