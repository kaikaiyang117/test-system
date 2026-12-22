<template>
  <div class="topology-view">
    <div class="topo-canvas-card">
      <div class="card-hdr">
        <div>
          <strong>星型主从控制拓扑图</strong>
          <span class="sub-hint">中心控制节点通过 TCP 10087 管理全部受控节点，与被测业务网 (172.28.10.0/24) 隔离</span>
        </div>
        <button class="refresh-btn" @click="store.refreshClusterStatus()">刷新状态</button>
      </div>

      <svg class="star-svg" viewBox="0 0 920 430">
        <defs>
          <radialGradient id="hubGlow" cx="50%" cy="50%" r="50%">
            <stop offset="0%" stop-color="rgba(77, 202, 210, 0.32)" />
            <stop offset="100%" stop-color="rgba(77, 202, 210, 0)" />
          </radialGradient>
        </defs>

        <!-- Orbit guide -->
        <ellipse cx="460" cy="215" rx="310" ry="152" fill="none" stroke="#034066" stroke-dasharray="5,5" />

        <!-- Star TCP 10087 management links -->
        <g v-for="pos in positionedNodes" :key="'link-' + pos.node.name">
          <line
            x1="460"
            y1="215"
            :x2="pos.x"
            :y2="pos.y"
            :stroke="pos.node.online ? '#4DCAD2' : '#553333'"
            :stroke-width="store.selectedNodeName === pos.node.name ? 2.4 : 1.4"
            :stroke-dasharray="pos.node.online ? 'none' : '5,4'"
            opacity="0.75"
          />
          <text
            :x="(460 + pos.x) / 2"
            :y="(215 + pos.y) / 2 - 4"
            text-anchor="middle"
            font-size="10"
            fill="#6DA8C8"
          >
            TCP 10087
          </text>
        </g>

        <!-- Center Control Hub -->
        <circle cx="460" cy="215" r="78" fill="url(#hubGlow)" />
        <g class="hub-group" @click="store.selectNode('ALL', false)">
          <rect x="384" y="182" width="152" height="66" rx="6" fill="#00365C" stroke="#4DCAD2" stroke-width="2" />
          <text x="460" y="206" text-anchor="middle" font-size="13.5" font-weight="700" fill="#FFFFFF">
            中心控制节点
          </text>
          <text x="460" y="224" text-anchor="middle" font-size="10.5" fill="#A0D2FF">
            HTTP 10088 · WS 10089
          </text>
          <text x="460" y="239" text-anchor="middle" font-size="10.5" fill="#4DCAD2">
            管理端口 TCP 10087
          </text>
        </g>

        <!-- 8 Controlled Nodes -->
        <g
          v-for="pos in positionedNodes"
          :key="pos.node.name"
          class="managed-node"
          @click="store.selectNode(pos.node.name, true)"
        >
          <rect
            :x="pos.x - 82"
            :y="pos.y - 31"
            width="164"
            height="62"
            rx="5"
            :fill="store.selectedNodeName === pos.node.name ? '#004A80' : '#002540'"
            :stroke="nodeStrokeColor(pos.node)"
            :stroke-width="store.selectedNodeName === pos.node.name ? 2.2 : 1.4"
          />
          <circle
            :cx="pos.x - 66"
            :cy="pos.y - 13"
            r="5"
            :fill="pos.node.online ? '#00CC66' : '#CC3333'"
          />
          <text :x="pos.x - 54" :y="pos.y - 9" font-size="12.5" font-weight="700" fill="#E6F4FF">
            {{ pos.node.name }}
          </text>
          <text :x="pos.x + 72" :y="pos.y - 10" text-anchor="end" font-size="10" :fill="typeColor(pos.node.type)">
            {{ typeBadge(pos.node.type) }}
          </text>
          <text :x="pos.x - 68" :y="pos.y + 8" font-size="10.5" fill="#8CC2E8">
            业务网: {{ pos.node.ip }}
          </text>
          <text :x="pos.x - 68" :y="pos.y + 23" font-size="10" fill="#6DA8C8">
            CPU {{ fmtPct(pos.node.host_metrics?.cpu_percent) }} · 内存 {{ fmtPct(pos.node.host_metrics?.mem_percent) }}
          </text>
        </g>
      </svg>
    </div>

    <!-- Bottom 8-Node Live Table -->
    <div class="node-table-card">
      <div class="card-hdr">
        <strong>受控节点实时在线与容器状态一览</strong>
        <span class="sub-hint">点击任意行可在右侧查看该节点内存资源树并转发手动命令</span>
      </div>
      <div class="table-wrap">
        <table class="node-grid">
          <thead>
            <tr>
              <th>受控节点名称</th>
              <th>类别</th>
              <th>节点职责</th>
              <th>业务网地址</th>
              <th>管理连接端点</th>
              <th>业务容器状态</th>
              <th>CPU / 内存</th>
              <th>在线状态</th>
            </tr>
          </thead>
          <tbody>
            <tr
              v-for="n in store.nodes"
              :key="n.name"
              :class="{ selected: store.selectedNodeName === n.name }"
              @click="store.selectNode(n.name, true)"
            >
              <td class="bold">{{ n.name }}</td>
              <td><span class="role-tag" :class="n.type">{{ typeBadge(n.type) }}</span></td>
              <td>{{ n.role }}</td>
              <td class="mono">{{ n.ip }}</td>
              <td class="mono">{{ n.remote_endpoint || '-' }}</td>
              <td class="mono">{{ n.host_metrics?.crms_container_state || (n.type === 'SIM' ? 'IPC守护就绪' : '-') }}</td>
              <td class="mono">{{ fmtPct(n.host_metrics?.cpu_percent) }} / {{ fmtPct(n.host_metrics?.mem_percent) }}</td>
              <td>
                <span class="online-pill" :class="{ on: n.online }">
                  {{ n.online ? '在线' : '离线' }}
                </span>
              </td>
            </tr>
          </tbody>
        </table>
      </div>
    </div>
  </div>
</template>

<script setup lang="ts">
import { computed } from 'vue'
import { useTestPlatformStore } from '@/stores/testPlatform'
import type { ManagedNodeStatus } from '@/types/platform'

const store = useTestPlatformStore()

const positionedNodes = computed(() => {
  const list = store.nodes
  const count = list.length || 1
  const cx = 460
  const cy = 215
  const rx = 315
  const ry = 152
  return list.map((node, idx) => {
    const angle = -Math.PI / 2 + (2 * Math.PI * idx) / count
    return {
      node,
      x: Math.round(cx + rx * Math.cos(angle)),
      y: Math.round(cy + ry * Math.sin(angle))
    }
  })
})

function typeBadge(t: string): string {
  if (t === 'VIS') return '显控指控'
  if (t === 'SIM') return '仿真环境'
  return '计算节点'
}

function typeColor(t: string): string {
  if (t === 'VIS') return '#27AE60'
  if (t === 'SIM') return '#FFA500'
  return '#4DCAD2'
}

function nodeStrokeColor(n: ManagedNodeStatus): string {
  if (!n.online) return '#883333'
  if (store.selectedNodeName === n.name) return '#4DCAD2'
  return '#065A8C'
}

function fmtPct(v?: number): string {
  if (v === undefined || v === null) return '-'
  return `${v.toFixed(1)}%`
}
</script>

<style scoped>
.topology-view {
  flex: 1;
  display: flex;
  flex-direction: column;
  padding: 10px;
  gap: 10px;
  overflow: hidden;
}

.topo-canvas-card {
  flex: 1.15;
  min-height: 280px;
  background: var(--bg-panel);
  border: 1px solid var(--border-light);
  border-radius: var(--radius);
  display: flex;
  flex-direction: column;
  overflow: hidden;
}

.node-table-card {
  flex: 0.85;
  min-height: 190px;
  background: var(--bg-panel);
  border: 1px solid var(--border-light);
  border-radius: var(--radius);
  display: flex;
  flex-direction: column;
  overflow: hidden;
}

.card-hdr {
  padding: 8px 12px;
  background: var(--bg-secondary);
  border-bottom: 1px solid var(--border);
  display: flex;
  align-items: center;
  justify-content: space-between;
  font-size: 13px;
  color: var(--text-bright);
}

.sub-hint {
  margin-left: 10px;
  font-size: 11.5px;
  color: var(--text-dim);
  font-weight: 400;
}

.refresh-btn {
  padding: 3px 10px;
  border: 1px solid var(--border-light);
  background: var(--bg-primary);
  color: var(--text-primary);
  border-radius: var(--radius-sm);
  font-size: 12px;
  cursor: pointer;
}
.refresh-btn:hover { border-color: var(--accent); }

.star-svg {
  width: 100%;
  height: 100%;
  user-select: none;
}

.managed-node, .hub-group {
  cursor: pointer;
}
.managed-node:hover rect {
  stroke: #4DCAD2;
}

.table-wrap {
  flex: 1;
  overflow: auto;
}

.node-grid {
  width: 100%;
  border-collapse: collapse;
  font-size: 12px;
}

.node-grid th {
  position: sticky;
  top: 0;
  background: var(--bg-grid-header);
  color: var(--text-bright);
  text-align: left;
  padding: 6px 10px;
  border-bottom: 1px solid var(--border-light);
}

.node-grid td {
  padding: 6px 10px;
  border-bottom: 1px solid var(--border);
  color: var(--text-primary);
  cursor: pointer;
}

.node-grid tr:hover td { background: var(--bg-hover); }
.node-grid tr.selected td { background: var(--bg-selected); }

.bold { font-weight: 600; color: var(--text-bright); }
.mono { font-family: var(--font-mono); font-size: 11.5px; }

.role-tag {
  padding: 1px 6px;
  border-radius: 3px;
  font-size: 11px;
}
.role-tag.VIS { background: rgba(39, 174, 96, 0.2); color: #58D68D; }
.role-tag.SIM { background: rgba(230, 126, 34, 0.2); color: #F5B041; }
.role-tag.RPI { background: rgba(74, 144, 217, 0.2); color: #85C1E9; }

.online-pill {
  padding: 1px 8px;
  border-radius: 10px;
  font-size: 11px;
  background: rgba(204, 51, 51, 0.2);
  color: #FF7070;
}
.online-pill.on {
  background: rgba(0, 204, 102, 0.2);
  color: var(--color-online);
}
</style>
