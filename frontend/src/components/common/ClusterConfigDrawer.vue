<template>
  <Teleport to="body">
    <div v-if="store.clusterConfigDrawerOpen" class="drawer-backdrop" @click.self="handleClose">
      <aside
        ref="drawerEl"
        class="cluster-drawer"
        role="dialog"
        aria-modal="true"
        aria-labelledby="cluster-drawer-title"
        tabindex="-1"
      >
        <!-- Drawer Header -->
        <header class="cd-header">
          <div class="cd-title-area">
            <h2 id="cluster-drawer-title">{{ isCreateMode ? '新建被测集群' : '集群配置' }}</h2>
          </div>

          <div class="cd-hdr-actions">
            <template v-if="!isCreateMode">
              <select
                v-if="store.profiles.length > 1"
                v-model="editingProfileId"
                class="cd-prof-sel"
                @change="loadTargetProfile(editingProfileId)"
              >
                <option v-for="p in store.profiles" :key="p.id" :value="p.id">
                  {{ p.name }}
                </option>
              </select>
              <span v-else class="cd-current-prof-pill">
                {{ profileDraft.name || store.activeProfile?.name || '当前集群' }}
              </span>
              <button type="button" class="cd-btn" @click="startCreateWizard('blank')">+ 空白新建</button>
              <button type="button" class="cd-btn" @click="startCreateWizard('clone')">复制当前集群</button>
              <button
                v-if="canDeleteCurrentProfile"
                type="button"
                class="cd-btn danger-outline"
                :disabled="saving"
                @click="handleDeleteProfile"
              >
                删除配置
              </button>
            </template>
            <template v-else>
              <div class="tpl-seg">
                <button
                  type="button"
                  class="tpl-btn"
                  :class="{ active: createTemplate === 'blank' }"
                  @click="startCreateWizard('blank')"
                >
                  空白新建
                </button>
                <button
                  type="button"
                  class="tpl-btn"
                  :class="{ active: createTemplate === 'clone' }"
                  @click="startCreateWizard('clone')"
                >
                  基于当前集群复制
                </button>
              </div>
              <button type="button" class="cd-btn" @click="exitCreateMode">返回已有集群</button>
            </template>

            <button
              type="button"
              class="cd-close-x"
              @click="handleClose"
              aria-label="关闭配置抽屉"
              title="关闭 (Esc)"
            >
              ✕
            </button>
          </div>
        </header>

        <!-- Step Guide Banner in Create Mode -->
        <div v-if="isCreateMode" class="cd-wizard-guide">
          <span class="wg-label">接入流程</span>
          <span class="wg-step" :class="{ current: activeSection === 'basic' }" @click="activeSection = 'basic'">
            1. 填写集群名称
          </span>
          <span class="wg-sep">→</span>
          <span class="wg-step" :class="{ current: activeSection === 'nodes' }" @click="activeSection = 'nodes'">
            2. 添加受控节点并勾选功能模块
          </span>
          <span class="wg-sep">→</span>
          <span
            class="wg-step"
            :class="{ current: activeSection === 'presets' || activeSection === 'metrics' }"
            @click="activeSection = 'presets'"
          >
            3. 按需添加快捷环境操作或评估指标
          </span>
        </div>

        <!-- Section Sub-tabs -->
        <div class="cd-tabs">
          <button
            type="button"
            class="cd-tab"
            :class="{ active: activeSection === 'basic' }"
            @click="activeSection = 'basic'"
          >
            基础信息
          </button>
          <button
            type="button"
            class="cd-tab"
            :class="{ active: activeSection === 'nodes' }"
            @click="activeSection = 'nodes'"
          >
            节点列表 ({{ nodesDraft.length }})
          </button>
          <button
            type="button"
            class="cd-tab"
            :class="{ active: activeSection === 'presets' }"
            @click="activeSection = 'presets'"
          >
            环境操作 ({{ presetsDraft.length }})
          </button>
          <button
            type="button"
            class="cd-tab"
            :class="{ active: activeSection === 'metrics' }"
            @click="activeSection = 'metrics'"
          >
            评估指标 ({{ metricRulesDraft.length }})
          </button>
        </div>

        <div v-if="loading" class="cd-loading">正在读取集群配置...</div>

        <!-- Drawer Body -->
        <div v-else class="cd-body">
          <!-- ==================== TAB 1: 基础信息 ==================== -->
          <div v-if="activeSection === 'basic'" class="cd-pane">
            <div class="section-card">
              <h3>基本信息</h3>
              <div class="grid-2">
                <div class="field-row">
                  <label>集群名称 <em class="req-mark">*</em></label>
                  <input
                    v-model.trim="profileDraft.name"
                    placeholder="请输入被测集群名称，如 海战协同软件簇"
                    @input="onProfileNameInput"
                  />
                </div>
                <div class="field-row">
                  <label>简要说明</label>
                  <input
                    v-model.trim="profileDraft.description"
                    placeholder="可选，记录节点构成或被测软件版本"
                  />
                </div>
              </div>

              <!-- Auto-managed storage summary (expandable only if user wants custom directory) -->
              <div class="storage-meta-bar">
                <div class="smb-info">
                  <span>配置标识：<code>{{ effectiveProfileIdPreview }}</code></span>
                  <span class="smb-dot">·</span>
                  <span>测试脚本目录：<code>{{ effectiveTestcaseDirPreview }}</code></span>
                </div>
                <button
                  type="button"
                  class="text-link-btn"
                  @click="showAdvancedStorage = !showAdvancedStorage"
                >
                  {{ showAdvancedStorage ? '收起目录设置' : '自定义标识或目录' }}
                </button>
              </div>

              <div v-if="showAdvancedStorage" class="grid-2 adv-storage-box">
                <div class="field-row">
                  <label>配置标识（仅限英文、数字、短横线）</label>
                  <input
                    v-model.trim="profileDraft.id"
                    :readonly="!isCreateMode"
                    :class="{ readonly: !isCreateMode }"
                    placeholder="留空则自动生成"
                    @input="manualIdEdited = true"
                  />
                </div>
                <div class="field-row">
                  <label>测试脚本存放目录</label>
                  <input
                    v-model.trim="profileDraft.testcase_dir"
                    placeholder="留空则使用默认脚本目录"
                  />
                </div>
              </div>
            </div>

            <!-- Optional External Helper Programs -->
            <div class="section-card">
              <div class="card-bar">
                <div>
                  <h3>外部辅助程序</h3>
                  <p class="hint">可选。添加本地三维视窗或监控程序后，可在测试台顶栏一键启动。</p>
                </div>
                <button type="button" class="cd-btn small" @click="addExternalTool">+ 添加辅助程序</button>
              </div>

              <div v-for="(tool, idx) in externalToolsDraft" :key="idx" class="sub-item-box">
                <div class="sub-item-hdr">
                  <strong>辅助程序 #{{ idx + 1 }}{{ tool.label ? ` · ${tool.label}` : '' }}</strong>
                  <button type="button" class="link-del" @click="externalToolsDraft.splice(idx, 1)">移除</button>
                </div>
                <div class="grid-2">
                  <div class="field-row">
                    <label>顶栏按钮名称</label>
                    <input v-model.trim="tool.label" placeholder="例如 三维仿真视窗" />
                  </div>
                  <div class="field-row">
                    <label>运行目录</label>
                    <input v-model.trim="tool.cwd" placeholder="例如 ${SUT_ROOT}/desktop" />
                  </div>
                </div>
                <div class="grid-3">
                  <div class="field-row">
                    <label>可执行程序</label>
                    <input v-model.trim="tool.command" placeholder="例如 node 或 python3" />
                  </div>
                  <div class="field-row">
                    <label>启动参数（多个参数用逗号分隔）</label>
                    <input v-model="tool.argsText" placeholder="可选，如 scripts/launch.js" />
                  </div>
                  <div class="field-row">
                    <label>自动打开触发词（可选）</label>
                    <input v-model.trim="tool.auto_open_keyword" placeholder="留空则仅手动点击打开" />
                  </div>
                </div>
              </div>
            </div>
          </div>

          <!-- ==================== TAB 2: 节点列表 ==================== -->
          <div v-else-if="activeSection === 'nodes'" class="cd-pane nodes-split-pane">
            <div class="nodes-sidebar">
              <div class="ns-hdr">
                <strong>受控节点 ({{ nodesDraft.length }})</strong>
                <button type="button" class="cd-btn small primary" @click="addNewNode">+ 新增节点</button>
              </div>
              <div class="ns-list">
                <div
                  v-for="(nd, idx) in nodesDraft"
                  :key="idx"
                  class="ns-item"
                  :class="{ active: selectedNodeIdx === idx }"
                  @click="selectNodeForEdit(idx)"
                >
                  <span
                    class="ns-dot"
                    :style="{
                      background: store.nodes.find((x) => x.name === nd.name)?.online ? '#16A34A' : '#CBD5E1'
                    }"
                  ></span>
                  <div class="ns-meta">
                    <strong>{{ nd.name || `待填写节点 #${idx + 1}` }}</strong>
                    <span>{{ nd.ip || '未填 IP' }} · {{ runtimeModeText(nd.runtime?.mode) }}</span>
                  </div>
                  <button
                    type="button"
                    class="ns-del"
                    title="移除该节点"
                    @click.stop="removeNodeAt(idx)"
                  >
                    ✕
                  </button>
                </div>
              </div>
            </div>

            <div class="node-detail-col" v-if="currentNode">
              <div class="card-bar">
                <div>
                  <h3>{{ currentNode.name ? `节点设置：${currentNode.name}` : '填写新节点信息' }}</h3>
                </div>
                <div class="bar-btns">
                  <button
                    type="button"
                    class="cd-btn small probe-btn"
                    :disabled="probingCurrentNode || !currentNode.name"
                    @click="probeCurrentNodeDraft"
                    title="测试该节点的代理连通性并核对已挂载的功能模块数量"
                  >
                    {{ probingCurrentNode ? '检查中…' : '检查连接' }}
                  </button>
                  <button type="button" class="cd-btn small" @click="duplicateCurrentNode">复制节点</button>
                  <button
                    type="button"
                    class="cd-btn small"
                    :class="{ active: nodeJsonMode }"
                    @click="toggleNodeJsonMode"
                  >
                    {{ nodeJsonMode ? '返回表单视图' : 'JSON 源码' }}
                  </button>
                </div>
              </div>

              <!-- Live Connection Probe Banner -->
              <div
                v-if="nodeProbeResult"
                class="probe-result-card"
                :class="(nodeProbeResult.online ?? nodeProbeResult.agent_online) ? 'is-online' : 'is-offline'"
              >
                <div class="prc-top">
                  <strong>
                    {{ (nodeProbeResult.online ?? nodeProbeResult.agent_online) ? '● 节点在线' : '○ 节点暂未连接' }}
                  </strong>
                  <span class="prc-meta mono">
                    往返时延: {{ Number(nodeProbeResult.rtt_ms || 0).toFixed(2) }}ms · 时钟偏差:
                    {{ Number(nodeProbeResult.clock_offset_ms || 0).toFixed(2) }}ms
                  </span>
                  <button type="button" class="prc-close" @click="nodeProbeResult = null">✕</button>
                </div>
                <div class="prc-counts">
                  <span>
                    可采集状态 <strong>{{ nodeProbeResult.sut_attr_count ?? nodeProbeResult.resolved_attribute_count ?? 0 }}</strong> 项
                  </span>
                  <span>
                    业务数据表 <strong>{{ nodeProbeResult.sut_table_count ?? nodeProbeResult.resolved_table_count ?? 0 }}</strong> 张
                  </span>
                  <span>
                    可执行指令 <strong>{{ nodeProbeResult.station_cmd_count ?? nodeProbeResult.resolved_command_count ?? 0 }}</strong> 条
                  </span>
                </div>
              </div>

              <div v-if="nodeJsonMode" class="json-editor-wrap">
                <p class="hint">高级模式：直接查看或编辑当前节点的底层 JSON 配置。</p>
                <textarea v-model="nodeRawJsonText" class="code-area" rows="20" spellcheck="false"></textarea>
                <div class="bar-btns" style="margin-top: 8px">
                  <button type="button" class="cd-btn small primary" @click="applyNodeRawJson">应用 JSON 修改</button>
                </div>
              </div>

              <template v-else>
                <!-- 1. Clean Basic Node Info (No deprecated color picker, no VIS/RPI code, no raw slug) -->
                <div class="section-card compact">
                  <h4>基本信息</h4>
                  <div class="grid-2">
                    <div class="field-row">
                      <label>节点名称 <em class="req-mark">*</em></label>
                      <input v-model.trim="currentNode.name" placeholder="请输入节点名称，如 岸基指挥节点" />
                    </div>
                    <div class="field-row">
                      <div class="lbl-with-opt">
                        <label>业务通信 IP <em class="req-mark">*</em></label>
                        <label class="inline-opt-chk">
                          <input type="checkbox" v-model="currentNode.hasSeparateHostIp" />
                          <span>代理位于独立宿主机 IP</span>
                        </label>
                      </div>
                      <div :class="currentNode.hasSeparateHostIp ? 'split-ip-row' : ''">
                        <input v-model.trim="currentNode.ip" placeholder="例如 192.168.1.10 或 127.0.0.1" />
                        <input
                          v-if="currentNode.hasSeparateHostIp"
                          v-model.trim="currentNode.host_ip"
                          placeholder="代理宿主机 IP，如 127.0.0.1"
                          title="运行测试节点代理程序的宿主机 IP 地址"
                        />
                      </div>
                    </div>
                  </div>

                  <div class="grid-3">
                    <div class="field-row">
                      <label>节点分类</label>
                      <input v-model.trim="currentNode.category_label" placeholder="例如 岸基指挥、水面领航" />
                    </div>
                    <div class="field-row">
                      <label>职责说明</label>
                      <input v-model.trim="currentNode.role" placeholder="例如 负责任务下发或航迹融合" />
                    </div>
                    <div class="field-row">
                      <label>通信接入协议</label>
                      <select v-model="currentNodeProtocolSelect">
                        <option value="">仅主机基础监控（无业务协议插件）</option>
                        <option value="libcrms_protocol_ext.so">海战协同软件协议 (CRMS)</option>
                        <option value="libsim_replay_ext.so">独立三维仿真网关协议</option>
                        <option value="libgeneric_adapter_ext.so">通用 HTTP / 外部桥接协议</option>
                        <option value="libjson_telemetry_ext.so">本地状态文件监控协议</option>
                        <option value="__custom__">自定义扩展插件...</option>
                      </select>
                    </div>
                  </div>

                  <div v-if="currentNodeProtocolSelect === '__custom__'" class="field-row">
                    <label>自定义协议动态库文件名</label>
                    <input v-model.trim="currentNode.plugin_so" placeholder="例如 libmy_adapter_ext.so" />
                  </div>
                </div>

                <!-- 2. Runtime & Fault Control -->
                <div class="section-card compact">
                  <h4>运行环境设置</h4>
                  <div class="grid-2">
                    <div class="field-row">
                      <label>被测软件运行方式</label>
                      <select v-model="currentNode.runtime.mode" @change="onNodeRuntimeModeChange">
                        <option value="docker">Docker 容器</option>
                        <option value="process">本地原生进程</option>
                        <option value="systemd">Systemd 系统服务</option>
                      </select>
                    </div>
                    <div class="field-row">
                      <label>网络扰动注入方式</label>
                      <select v-model="currentNode.fault_injection.mode">
                        <option value="container">容器虚拟网卡（推荐 Docker 使用）</option>
                        <option value="host_nic">宿主机物理网卡</option>
                        <option value="none">不注入网络扰动（仅进程启停控制）</option>
                      </select>
                    </div>
                  </div>

                  <!-- Docker Fields -->
                  <div v-if="currentNode.runtime.mode === 'docker'" class="grid-2">
                    <div class="field-row">
                      <label>主业务容器名称</label>
                      <input v-model.trim="currentNodeContainerName" placeholder="请输入被测业务容器名" />
                    </div>
                    <div class="field-row">
                      <label>关联附属容器（可选）</label>
                      <input v-model.trim="currentNode.runtime.aux_container" placeholder="如配套缓存容器，无则留空" />
                    </div>
                  </div>

                  <!-- Systemd Fields -->
                  <div v-else-if="currentNode.runtime.mode === 'systemd'" class="grid-2">
                    <div class="field-row">
                      <label>系统服务单元名称</label>
                      <input v-model.trim="currentNode.runtime.unit_name" placeholder="例如 app-worker.service" />
                    </div>
                  </div>

                  <!-- Process Fields -->
                  <template v-else>
                    <div class="grid-2">
                      <div class="field-row">
                        <label>进程识别关键字（可选）</label>
                        <input
                          v-model.trim="currentNode.runtime.process_match"
                          placeholder="用于监控进程 CPU/内存的命令行关键字，无则留空"
                        />
                      </div>
                      <div class="field-row">
                        <label>自动启动命令（可选）</label>
                        <input
                          v-model.trim="currentNode.runtime.start_cmd"
                          placeholder="留空则由外部自行启动被测进程"
                        />
                      </div>
                    </div>
                  </template>

                  <div v-if="currentNode.fault_injection.mode === 'host_nic'" class="grid-2">
                    <div class="field-row">
                      <label>目标业务网卡名称</label>
                      <input v-model.trim="currentNode.fault_injection.net_iface" placeholder="例如 eth0 或 ens33" />
                    </div>
                  </div>

                  <!-- Generic HTTP / Bridge Adapter Settings -->
                  <div
                    v-if="
                      currentNode.plugin_so === 'libgeneric_adapter_ext.so' ||
                      currentNode.plugin_so === 'libjson_telemetry_ext.so'
                    "
                    class="grid-2"
                  >
                    <div class="field-row">
                      <label>被测 HTTP 接口地址（可选）</label>
                      <input v-model.trim="currentNode.http_base_url" placeholder="例如 http://127.0.0.1:8080" />
                    </div>
                    <div class="field-row">
                      <label>外部桥接进程命令（可选）</label>
                      <input v-model.trim="currentNode.bridge_cmd" placeholder="用于接入 ROS2 / DDS / gRPC 的桥接脚本" />
                    </div>
                  </div>

                  <!-- Simulation Gateway Settings -->
                  <div v-if="currentNode.plugin_so === 'libsim_replay_ext.so'" class="grid-3">
                    <div class="field-row">
                      <label>网关连接方式</label>
                      <select v-model="currentNode.transport_mode">
                        <option value="tcp_gateway">连接独立仿真网关</option>
                        <option value="mock">本地离线模拟</option>
                      </select>
                    </div>
                    <div class="field-row">
                      <label>仿真网关地址</label>
                      <input v-model.trim="currentNode.gateway_host" placeholder="127.0.0.1" />
                    </div>
                    <div class="field-row">
                      <label>仿真网关端口</label>
                      <input type="number" v-model.number="currentNode.gateway_port" placeholder="19090" />
                    </div>
                  </div>
                </div>

                <!-- 3. Clean Humanized Dual-Column Module Mounter -->
                <div class="section-card compact">
                  <div class="card-bar">
                    <div>
                      <h4>
                        功能模块挂载
                        <span class="sub-cnt-pill">
                          已启用 {{ (currentNode.sut_subtrees || []).length + (currentNode.station_subtrees || []).length }} 项
                        </span>
                      </h4>
                      <p class="hint">
                        主机 CPU、内存占用及基础网络故障控制已默认内置；请按该节点实际承担的业务勾选模块。
                      </p>
                    </div>
                    <button type="button" class="cd-btn small" @click="reloadSubtreeCatalog">刷新模块</button>
                  </div>

                  <div class="subtree-mounter-grid">
                    <!-- Left: Read-Only State Data Modules -->
                    <div class="stm-col sut">
                      <div class="stm-col-hdr">
                        <strong>状态采集模块</strong>
                        <span>只读采集被测软件运行状态与业务表</span>
                      </div>
                      <div class="stm-list">
                        <label
                          v-for="item in sutSubtreeCatalog"
                          :key="'cat-sut-' + subtreeKeyOf(item)"
                          class="stm-card"
                          :class="{ mounted: isSubtreeMounted(currentNode.sut_subtrees, subtreeKeyOf(item)) }"
                        >
                          <input
                            type="checkbox"
                            :checked="isSubtreeMounted(currentNode.sut_subtrees, subtreeKeyOf(item))"
                            @change="toggleSubtreeMount('sut', item)"
                          />
                          <div class="stm-info">
                            <div class="stm-top">
                              <strong>{{ subtreeTitleOf(item) }}</strong>
                              <span class="stm-count-tag">{{ formatSubtreeCounts(item, 'sut') }}</span>
                            </div>
                            <div class="stm-meta">
                              {{ subtreeSummaryOf(item) }}
                            </div>
                          </div>
                        </label>
                      </div>
                    </div>

                    <!-- Right: Controlled Test Station Action Modules -->
                    <div class="stm-col station">
                      <div class="stm-col-hdr">
                        <strong>测试控制模块</strong>
                        <span>下发业务指令、离线回放或仿真环境控制</span>
                      </div>
                      <div class="stm-list">
                        <label
                          v-for="item in stationSubtreeCatalog"
                          :key="'cat-sta-' + subtreeKeyOf(item)"
                          class="stm-card"
                          :class="{ mounted: isSubtreeMounted(currentNode.station_subtrees, subtreeKeyOf(item)) }"
                        >
                          <input
                            type="checkbox"
                            :checked="isSubtreeMounted(currentNode.station_subtrees, subtreeKeyOf(item))"
                            @change="toggleSubtreeMount('station', item)"
                          />
                          <div class="stm-info">
                            <div class="stm-top">
                              <strong>{{ subtreeTitleOf(item) }}</strong>
                              <span class="stm-count-tag">{{ formatSubtreeCounts(item, 'station') }}</span>
                            </div>
                            <div class="stm-meta">
                              {{ subtreeSummaryOf(item) }}
                            </div>
                          </div>
                        </label>
                      </div>
                    </div>
                  </div>
                </div>

                <!-- 4. Collapsible Legacy Custom Single-Field Mapping (Hidden unless actively used or opened) -->
                <details
                  class="adv-collapse-card"
                  :open="currentNode.watched_attributes.length > 0 || currentNode.watched_tables.length > 0"
                >
                  <summary>
                    高级选项：自定义单字段映射
                    <span v-if="currentNode.watched_attributes.length + currentNode.watched_tables.length > 0" class="sub-cnt-pill">
                      {{ currentNode.watched_attributes.length + currentNode.watched_tables.length }} 项
                    </span>
                  </summary>
                  <div class="adv-collapse-body">
                    <p class="hint">仅在不编写模块文件、直接从简单 JSON 接口提取零散字段时使用。</p>
                    <div class="card-bar">
                      <strong>附加状态字段 ({{ currentNode.watched_attributes.length }})</strong>
                      <button type="button" class="cd-btn small" @click="addWatchedAttr">+ 添加字段</button>
                    </div>
                    <div v-if="currentNode.watched_attributes.length > 0" class="mini-table-wrap">
                      <table class="mini-tbl">
                        <thead>
                          <tr>
                            <th>接口源字段名</th>
                            <th>显示属性名称</th>
                            <th>数据类型</th>
                            <th>初始值</th>
                            <th></th>
                          </tr>
                        </thead>
                        <tbody>
                          <tr v-for="(wa, aIdx) in currentNode.watched_attributes" :key="aIdx">
                            <td><input v-model.trim="wa.source_path" placeholder="例如 battery_pct" /></td>
                            <td><input v-model.trim="wa.local_name" placeholder="例如 剩余电量" /></td>
                            <td>
                              <select v-model="wa.data_type">
                                <option value="Int">整数</option>
                                <option value="Double">浮点数</option>
                                <option value="String">文本</option>
                                <option value="Bool">布尔值</option>
                              </select>
                            </td>
                            <td><input v-model="wa.default_text" placeholder="0" /></td>
                            <td>
                              <button type="button" class="link-del" @click="currentNode.watched_attributes.splice(aIdx, 1)">
                                ✕
                              </button>
                            </td>
                          </tr>
                        </tbody>
                      </table>
                    </div>
                  </div>
                </details>
              </template>
            </div>
            <div v-else class="empty-hint" style="padding: 24px">请点击左侧「+ 新增节点」添加第一个受控节点。</div>
          </div>

          <!-- ==================== TAB 3: 环境操作（节点 + 指令下拉联动） ==================== -->
          <div v-else-if="activeSection === 'presets'" class="cd-pane">
            <div class="section-card">
              <div class="card-bar">
                <div>
                  <h3>快捷环境操作</h3>
                  <p class="hint">
                    在此定义的操作会出现在「集群」页右上角的「环境操作」菜单中，用于测试前一键重置或切换集群初始状态。
                  </p>
                </div>
                <div class="bar-btns">
                  <button v-if="!presetsJsonMode" type="button" class="cd-btn small primary" @click="addPreset">
                    + 新增环境操作
                  </button>
                  <button
                    type="button"
                    class="cd-btn small"
                    :class="{ active: presetsJsonMode }"
                    @click="togglePresetsJsonMode"
                  >
                    {{ presetsJsonMode ? '返回表单视图' : 'JSON 源码' }}
                  </button>
                </div>
              </div>

              <div v-if="presetsJsonMode">
                <textarea v-model="presetsRawJsonText" class="code-area" rows="18" spellcheck="false"></textarea>
                <div class="bar-btns" style="margin-top: 8px">
                  <button type="button" class="cd-btn small primary" @click="applyPresetsRawJson">应用 JSON 修改</button>
                </div>
              </div>

              <template v-else>
                <div v-if="presetsDraft.length === 0" class="empty-hint">
                  暂未配置快捷环境操作。如果您的集群不需要一键重置按钮，可跳过此项；需要时点击右上角「+ 新增环境操作」。
                </div>

                <div v-for="(pr, pIdx) in presetsDraft" :key="pIdx" class="sub-item-box">
                  <div class="sub-item-hdr">
                    <strong>环境操作 #{{ pIdx + 1 }}{{ pr.label ? ` · ${pr.label}` : '' }}</strong>
                    <button type="button" class="link-del" @click="presetsDraft.splice(pIdx, 1)">移除</button>
                  </div>

                  <div class="grid-3">
                    <div class="field-row">
                      <label>菜单显示名称 <em class="req-mark">*</em></label>
                      <input v-model.trim="pr.label" placeholder="例如 重置默认测试环境" />
                    </div>
                    <div class="field-row">
                      <label>执行该操作的节点</label>
                      <select v-model="pr.target_node" @change="onPresetNodeChange(pr)">
                        <option value="" disabled>请选择节点</option>
                        <option v-for="nd in namedNodesList" :key="nd.name" :value="nd.name">
                          {{ nd.name }}
                        </option>
                      </select>
                    </div>
                    <div class="field-row">
                      <label>调用的控制指令</label>
                      <select
                        v-if="!pr.customPathMode && getNodeCommandOptions(pr.target_node, pr.command_path).length > 0"
                        v-model="pr.command_path"
                        @change="onPresetCommandChange(pr)"
                      >
                        <option value="" disabled>请选择控制指令</option>
                        <option
                          v-for="cmd in getNodeCommandOptions(pr.target_node, pr.command_path)"
                          :key="cmd.path"
                          :value="cmd.path"
                        >
                          {{ cmd.label }}
                        </option>
                      </select>
                      <input
                        v-else
                        v-model.trim="pr.command_path"
                        placeholder="请先为目标节点勾选测试控制模块"
                      />
                    </div>
                  </div>

                  <!-- Auto-rendered Command Parameters from Subtree Schema -->
                  <div
                    v-if="getPresetCommandParams(pr).length > 0"
                    class="cmd-params-strip"
                  >
                    <div
                      v-for="pm in getPresetCommandParams(pr)"
                      :key="pm.name"
                      class="field-row"
                    >
                      <label>指令参数：{{ pm.description || pm.name }}</label>
                      <input
                        :value="pr.argsObj?.[pm.name] ?? ''"
                        :placeholder="pm.default_value !== undefined ? `默认 ${pm.default_value}` : '请输入参数值'"
                        @input="setPresetArgField(pr, pm.name, ($event.target as HTMLInputElement).value, pm.type)"
                      />
                    </div>
                  </div>

                  <div class="grid-3">
                    <div class="field-row" style="grid-column: span 2">
                      <label>操作说明（可选，执行确认弹窗中展示）</label>
                      <input v-model.trim="pr.description" placeholder="简要说明该操作对集群环境的作用" />
                    </div>
                    <div class="field-row">
                      <label>超时时间（秒）</label>
                      <input type="number" min="1" step="5" v-model.number="pr.timeout_sec" />
                    </div>
                  </div>
                </div>
              </template>
            </div>
          </div>

          <!-- ==================== TAB 4: 评估指标（中文引导与节点/属性下拉联动） ==================== -->
          <div v-else-if="activeSection === 'metrics'" class="cd-pane">
            <div class="section-card">
              <div class="card-bar">
                <div>
                  <h3>测试评估指标</h3>
                  <p class="hint">
                    可选。配置测试运行结束后自动汇总的定量考核指标，计算结果会自动展示在测试报告中。
                  </p>
                </div>
                <div class="bar-btns">
                  <button v-if="!metricsJsonMode" type="button" class="cd-btn small" @click="addSpatialMetricRule">
                    + 新增定位误差统计
                  </button>
                  <button v-if="!metricsJsonMode" type="button" class="cd-btn small" @click="addFaultLatencyRule">
                    + 新增故障恢复耗时统计
                  </button>
                  <button
                    type="button"
                    class="cd-btn small"
                    :class="{ active: metricsJsonMode }"
                    @click="toggleMetricsJsonMode"
                  >
                    {{ metricsJsonMode ? '返回表单视图' : 'JSON 源码' }}
                  </button>
                </div>
              </div>

              <div v-if="metricsJsonMode">
                <textarea v-model="metricsRawJsonText" class="code-area" rows="18" spellcheck="false"></textarea>
                <div class="bar-btns" style="margin-top: 8px">
                  <button type="button" class="cd-btn small primary" @click="applyMetricsRawJson">应用 JSON 修改</button>
                </div>
              </div>

              <template v-else>
                <div v-if="metricRulesDraft.length === 0" class="empty-hint">
                  暂未配置额外评估指标（测试脚本中的步骤与断言仍正常判定）。如需自动统计定位误差或故障恢复时间，可点击右上角添加。
                </div>

                <div v-for="(mr, mIdx) in metricRulesDraft" :key="mIdx" class="sub-item-box">
                  <div class="sub-item-hdr">
                    <div class="rule-hdr-left">
                      <span class="rule-type-badge">{{ metricRuleTypeLabel(mr.type) }}</span>
                      <strong>{{ metricRuleSummaryTitle(mr, mIdx) }}</strong>
                    </div>
                    <button type="button" class="link-del" @click="metricRulesDraft.splice(mIdx, 1)">移除</button>
                  </div>

                  <!-- Rule Type 1: 二维定位误差统计 -->
                  <template v-if="mr.type === 'spatial_error_2d'">
                    <div class="grid-2">
                      <div class="field-row">
                        <label>指标系列名称</label>
                        <input
                          v-model.trim="mr.name_prefix"
                          placeholder="例如 航迹融合（自动生成均方根误差与最大误差）"
                        />
                      </div>
                      <div class="field-row">
                        <label>合格误差上限（单位：{{ mr.unit || 'm' }}）</label>
                        <input type="number" step="0.5" v-model.number="mr.threshold" placeholder="例如 25" />
                      </div>
                    </div>

                    <div class="paired-source-box">
                      <div class="psb-title">参考真值坐标来源</div>
                      <div class="grid-3">
                        <div class="field-row">
                          <label>真值所在节点</label>
                          <select v-model="mr.truth_node" @change="onSpatialTruthNodeChange(mr)">
                            <option value="">请选择节点</option>
                            <option v-for="nd in namedNodesList" :key="nd.name" :value="nd.name">
                              {{ nd.name }}
                            </option>
                          </select>
                        </div>
                        <div class="field-row">
                          <label>东向 / X 真值数据项</label>
                          <select v-model="mr.truth_x_path">
                            <option value="">请选择属性</option>
                            <option
                              v-for="opt in getNodeAttrOptions(mr.truth_node, mr.truth_x_path)"
                              :key="opt.path"
                              :value="opt.path"
                            >
                              {{ opt.label }}
                            </option>
                          </select>
                        </div>
                        <div class="field-row">
                          <label>北向 / Y 真值数据项</label>
                          <select v-model="mr.truth_y_path">
                            <option value="">请选择属性</option>
                            <option
                              v-for="opt in getNodeAttrOptions(mr.truth_node, mr.truth_y_path)"
                              :key="opt.path"
                              :value="opt.path"
                            >
                              {{ opt.label }}
                            </option>
                          </select>
                        </div>
                      </div>
                    </div>

                    <div class="paired-source-box">
                      <div class="psb-hdr">
                        <span class="psb-title">被测输出坐标来源（支持按活跃节点自动匹配）</span>
                        <button type="button" class="text-link-btn" @click="addCandidateSourceRow(mr)">
                          + 添加备选输出节点
                        </button>
                      </div>
                      <div
                        v-for="(cs, cIdx) in mr.candidates_ui"
                        :key="cIdx"
                        class="cand-row-grid"
                      >
                        <div class="field-row">
                          <label>被测输出节点 {{ mr.candidates_ui.length > 1 ? `#${cIdx + 1}` : '' }}</label>
                          <select v-model="cs.node" @change="onSpatialCandNodeChange(cs)">
                            <option value="">请选择节点</option>
                            <option v-for="nd in namedNodesList" :key="nd.name" :value="nd.name">
                              {{ nd.name }}
                            </option>
                          </select>
                        </div>
                        <div class="field-row">
                          <label>东向 / X 输出数据项</label>
                          <select v-model="cs.x_path">
                            <option value="">请选择属性</option>
                            <option
                              v-for="opt in getNodeAttrOptions(cs.node, cs.x_path)"
                              :key="opt.path"
                              :value="opt.path"
                            >
                              {{ opt.label }}
                            </option>
                          </select>
                        </div>
                        <div class="field-row">
                          <label>北向 / Y 输出数据项</label>
                          <select v-model="cs.y_path">
                            <option value="">请选择属性</option>
                            <option
                              v-for="opt in getNodeAttrOptions(cs.node, cs.y_path)"
                              :key="opt.path"
                              :value="opt.path"
                            >
                              {{ opt.label }}
                            </option>
                          </select>
                        </div>
                        <button
                          v-if="mr.candidates_ui.length > 1"
                          type="button"
                          class="cand-del-btn"
                          title="移除该备选输出节点"
                          @click="mr.candidates_ui.splice(cIdx, 1)"
                        >
                          ✕
                        </button>
                      </div>
                    </div>
                  </template>

                  <!-- Rule Type 2: 故障恢复耗时统计 -->
                  <template v-else-if="mr.type === 'fault_recovery_latency'">
                    <div class="grid-2">
                      <div class="field-row">
                        <label>故障检出标志数据项</label>
                        <input
                          v-model.trim="mr.detect_attr_suffix"
                          list="all-status-attr-names"
                          placeholder="选择或输入检出状态属性名"
                        />
                      </div>
                      <div class="field-row">
                        <label>报告显示的检出耗时名称</label>
                        <input v-model.trim="mr.detect_metric_name" placeholder="例如 故障检出耗时" />
                      </div>
                    </div>
                    <div class="grid-2">
                      <div class="field-row">
                        <label>恢复完成标志数据项</label>
                        <input
                          v-model.trim="mr.recovery_attr_suffix"
                          list="all-status-attr-names"
                          placeholder="选择或输入恢复就绪状态属性名"
                        />
                      </div>
                      <div class="field-row">
                        <label>报告显示的恢复耗时名称</label>
                        <input v-model.trim="mr.recovery_metric_name" placeholder="例如 替补接管恢复耗时" />
                      </div>
                    </div>
                  </template>

                  <!-- Rule Type 3: 编队阵位保持误差统计 (escort_formation_error) -->
                  <template v-else-if="mr.type === 'escort_formation_error'">
                    <div class="grid-4">
                      <div class="field-row">
                        <label>指标系列名称</label>
                        <input v-model.trim="mr.name_prefix" placeholder="例如 双侧伴随围控" />
                      </div>
                      <div class="field-row">
                        <label>阵位距离误差上限（米）</label>
                        <input type="number" step="1" v-model.number="mr.distance_threshold_m" />
                      </div>
                      <div class="field-row">
                        <label>阵位方位误差上限（度）</label>
                        <input type="number" step="1" v-model.number="mr.bearing_threshold_deg" />
                      </div>
                      <div class="field-row">
                        <label>稳态保持时长（秒）</label>
                        <input type="number" step="0.5" v-model.number="mr.hold_duration_sec" />
                      </div>
                    </div>
                    <div v-if="Array.isArray(mr.escorts) && mr.escorts.length > 0" class="rule-summary-chips">
                      <span v-for="(sl, sIdx) in mr.escorts" :key="sIdx" class="rs-chip">
                        <strong>{{ sl.slot_name }}</strong>：{{ (sl.candidate_platforms || []).join(' / ') }}
                        （期望偏移 东 {{ sl.desired_offset_east_m ?? 0 }}m, 北 {{ sl.desired_offset_north_m ?? 0 }}m）
                      </span>
                    </div>
                  </template>

                  <!-- Rule Type 4: 多源离线回放一致性统计 (offline_replay_metrics) -->
                  <template v-else-if="mr.type === 'offline_replay_metrics'">
                    <div class="grid-2">
                      <div class="field-row">
                        <label>参考真值数据文件</label>
                        <input v-model.trim="mr.reference_truth_json_path" placeholder="例如 testcases/datasets/truth.json" />
                      </div>
                      <div class="field-row">
                        <label>标准帧间隔（毫秒）</label>
                        <input type="number" step="100" v-model.number="mr.relay_expected_step_ms" />
                      </div>
                    </div>
                    <div class="rule-summary-chips">
                      <span class="rs-chip">
                        自动输出指标：{{
                          [
                            mr.startup_spread_metric_name,
                            mr.relay_inorder_metric_name,
                            mr.fusion_median_latency_metric_name,
                            mr.fusion_rmse_metric_name
                          ]
                            .filter(Boolean)
                            .join('、')
                        }}
                      </span>
                    </div>
                  </template>

                  <!-- Fallback Custom Rule -->
                  <template v-else>
                    <div class="field-row">
                      <label>自定义规则 JSON</label>
                      <textarea v-model="mr.rawJsonText" class="code-area" rows="5" spellcheck="false"></textarea>
                    </div>
                  </template>
                </div>

                <datalist id="all-status-attr-names">
                  <option v-for="nm in allKnownStatusAttrNames" :key="nm" :value="nm" />
                </datalist>
              </template>
            </div>
          </div>
        </div>

        <!-- Validation Error & Footer -->
        <div v-if="errorBanner" class="cd-error-bar">{{ errorBanner }}</div>

        <footer class="cd-footer">
          <label v-if="isCreateMode || editingProfileId !== store.activeProfileId" class="activate-chk">
            <input type="checkbox" v-model="activateAfterSave" :disabled="Boolean(store.activeRun.running)" />
            <span>保存后立即切换到该集群</span>
          </label>
          <span v-else class="hot-reload-note">保存后将立即应用到当前集群。</span>

          <div class="footer-btns">
            <button type="button" class="cd-btn" @click="handleClose">取消</button>
            <button type="button" class="cd-btn primary" :disabled="saving" @click="handleSaveAll">
              {{ saving ? '保存中...' : '保存配置' }}
            </button>
          </div>
        </footer>
      </aside>
    </div>
  </Teleport>
</template>

<script setup lang="ts">
import { ref, computed, watch } from 'vue'
import { useTestPlatformStore } from '@/stores/testPlatform'
import * as api from '@/services/centerApi'
import { pushToast, requestConfirm } from '@/utils/uxFeedback'
import { useDismissibleLayer } from '@/utils/useDismissibleLayer'

const store = useTestPlatformStore()
const drawerEl = ref<HTMLElement | null>(null)

useDismissibleLayer(
  computed(() => store.clusterConfigDrawerOpen),
  {
    onClose: handleClose,
    outsideContainerRef: drawerEl
  }
)

const STANDARD_PROTOCOLS = new Set([
  '',
  'libcrms_protocol_ext.so',
  'libsim_replay_ext.so',
  'libgeneric_adapter_ext.so',
  'libjson_telemetry_ext.so'
])

const SUBTREE_FRIENDLY_META: Record<string, { title: string; summary: string }> = {
  crms_foundation: {
    title: '基础服务运行状态',
    summary: '采集服务在线状态、已加载服务清单及节点订阅表'
  },
  shore_mission: {
    title: '岸基任务指控',
    summary: '采集任务下发计数、态势版本号及岸基汇总表'
  },
  fixedwing_recon: {
    title: '广域侦察跟踪',
    summary: '采集固定翼巡逻状态、探测目标数及空中航迹表'
  },
  multirotor_verify: {
    title: '抵近光电查证',
    summary: '采集多旋翼查证状态、目标确认结果及光电查证表'
  },
  buoy_relay: {
    title: '海空通信中继',
    summary: '采集浮标链路连通状态、转发计数及航迹中继表'
  },
  usv_radar_eo_track: {
    title: '水面探测导航',
    summary: '采集无人艇实时坐标、航速航向及水面局部航迹表'
  },
  usv_swarm_coord: {
    title: '编队协同分配',
    summary: '采集领航艇搜寻分发状态、围控就绪度及角色分配表'
  },
  usv_maneuver_escort: {
    title: '机动伴随控制',
    summary: '采集伴随阵位角色、协同阶段及阵位跟踪偏差'
  },
  track_fusion: {
    title: '多源航迹融合',
    summary: '采集融合目标坐标、建航状态、融合源数及融合航迹表'
  },
  station_crms_runtime: {
    title: '基础服务启停控制',
    summary: '提供服务在线加载、停止、互操作脚本触发及状态查询指令'
  },
  station_shore_commands: {
    title: '协同任务指令注入',
    summary: '向岸基节点注入协同搜寻任务请求'
  },
  station_sim_control: {
    title: '仿真环境运行控制',
    summary: '控制仿真启停、倍率调节、集群环境重置及想定故障触发'
  },
  station_sim_truth: {
    title: '仿真基准真值采集',
    summary: '采集仿真环境中的目标真实坐标及平台运动真值表'
  }
}

const activeSection = ref<'basic' | 'nodes' | 'presets' | 'metrics'>('basic')
const isCreateMode = ref(false)
const createTemplate = ref<'blank' | 'clone'>('blank')
const editingProfileId = ref('')
const loading = ref(false)
const saving = ref(false)
const errorBanner = ref('')
const activateAfterSave = ref(true)
const showAdvancedStorage = ref(false)
const manualIdEdited = ref(false)

const profileDraft = ref({
  id: '',
  name: '',
  description: '',
  cluster_config: '',
  nodes_dir: '',
  testcase_dir: ''
})

interface ExternalToolDraft {
  id: string
  label: string
  cwd: string
  command: string
  argsText: string
  auto_open_keyword: string
}
const externalToolsDraft = ref<ExternalToolDraft[]>([])
const clusterHeaderExtra = ref<Record<string, any>>({})

const nodesDraft = ref<Record<string, any>[]>([])
const selectedNodeIdx = ref(0)
const nodeJsonMode = ref(false)
const nodeRawJsonText = ref('')

const subtreeCatalog = ref<any[]>([])
const nodeProbeResult = ref<Record<string, any> | null>(null)
const probingCurrentNode = ref(false)

const presetsDraft = ref<Record<string, any>[]>([])
const presetsJsonMode = ref(false)
const presetsRawJsonText = ref('[]')

const metricRulesDraft = ref<Record<string, any>[]>([])
const metricsJsonMode = ref(false)
const metricsRawJsonText = ref('[]')

function autoGenerateProfileId(rawName: string): string {
  const ascii = rawName
    .toLowerCase()
    .replace(/[^a-z0-9]+/g, '-')
    .replace(/^-+|-+$/g, '')
  if (ascii.length >= 3) return ascii.slice(0, 32)
  const existingIds = new Set(store.profiles.map((p) => p.id))
  let idx = store.profiles.length + 1
  while (existingIds.has(`cluster-${idx}`)) idx++
  return `cluster-${idx}`
}

function onProfileNameInput() {
  if (isCreateMode.value && !manualIdEdited.value) {
    profileDraft.value.id = autoGenerateProfileId(profileDraft.value.name)
  }
}

const effectiveProfileIdPreview = computed(() => {
  const explicit = profileDraft.value.id.trim()
  if (explicit) return explicit
  return autoGenerateProfileId(profileDraft.value.name)
})

const effectiveTestcaseDirPreview = computed(() => {
  const explicit = profileDraft.value.testcase_dir.trim()
  if (explicit) return explicit
  return `configs/profiles/${effectiveProfileIdPreview.value}/testcases`
})

const namedNodesList = computed(() =>
  nodesDraft.value.filter((nd) => typeof nd.name === 'string' && nd.name.trim().length > 0)
)

function runtimeModeText(mode?: string): string {
  if (mode === 'docker') return 'Docker 容器'
  if (mode === 'systemd') return '系统服务'
  return '本地进程'
}

function subtreeKeyOf(item: any): string {
  return String(item?.subtree_id || item?.id || '').trim()
}

function subtreeTitleOf(item: any): string {
  const sid = subtreeKeyOf(item)
  if (SUBTREE_FRIENDLY_META[sid]) return SUBTREE_FRIENDLY_META[sid].title
  if (item?.title) return String(item.title)
  const dm = String(item?.default_mount || '')
    .replace(/^被测软件\/(?:业务功能服务\/)?/, '')
    .replace(/^测试站组件\/?/, '')
    .trim()
  return dm || sid || '扩展功能模块'
}

function subtreeSummaryOf(item: any): string {
  const sid = subtreeKeyOf(item)
  if (SUBTREE_FRIENDLY_META[sid]) return SUBTREE_FRIENDLY_META[sid].summary
  const desc = String(item?.description || '').trim()
  const title = subtreeTitleOf(item)
  if (desc && desc !== title) return desc
  return '挂载后自动注册对应的状态数据或控制指令'
}

function formatSubtreeCounts(item: any, domain: 'sut' | 'station'): string {
  const attrs = Number(item?.attr_count ?? item?.attribute_count ?? 0)
  const tables = Number(item?.table_count ?? 0)
  const cmds = Number(item?.cmd_count ?? item?.command_count ?? 0)
  const parts: string[] = []
  if (domain === 'station') {
    if (cmds > 0) parts.push(`${cmds} 条指令`)
    if (attrs > 0) parts.push(`${attrs} 项状态`)
    if (tables > 0) parts.push(`${tables} 张表`)
  } else {
    if (attrs > 0) parts.push(`${attrs} 项状态`)
    if (tables > 0) parts.push(`${tables} 张表`)
    if (cmds > 0) parts.push(`${cmds} 条指令`)
  }
  return parts.join(' · ') || '基础模块'
}

const sutSubtreeCatalog = computed(() =>
  subtreeCatalog.value.filter((s) => s.domain === 'sut' || subtreeKeyOf(s).startsWith('sut_'))
)

const stationSubtreeCatalog = computed(() =>
  subtreeCatalog.value.filter(
    (s) => s.domain === 'station' || (!subtreeKeyOf(s).startsWith('sut_') && s.domain !== 'sut')
  )
)

function extractSubtreeId(entry: any): string {
  if (typeof entry === 'string') {
    const base = entry.split('/').pop() || entry
    return base.replace(/\.subtree\.json$/, '')
  }
  if (entry && typeof entry === 'object') {
    return subtreeKeyOf(entry)
  }
  return ''
}

function isSubtreeMounted(arr: any[] | undefined, subtreeId: string): boolean {
  if (!Array.isArray(arr)) return false
  return arr.some((item) => extractSubtreeId(item) === subtreeId)
}

function toggleSubtreeMount(domain: 'sut' | 'station', item: any) {
  if (!currentNode.value) return
  const key = domain === 'sut' ? 'sut_subtrees' : 'station_subtrees'
  if (!Array.isArray(currentNode.value[key])) {
    currentNode.value[key] = []
  }
  const arr: any[] = currentNode.value[key]
  const targetId = subtreeKeyOf(item)
  const idx = arr.findIndex((x) => extractSubtreeId(x) === targetId)
  if (idx >= 0) {
    arr.splice(idx, 1)
  } else {
    arr.push(item.ref || `subtrees/${targetId}.subtree.json`)
  }
  nodeProbeResult.value = null
}

async function reloadSubtreeCatalog() {
  try {
    const res = await api.fetchSubtreeCatalog(store.centerHost, editingProfileId.value || store.activeProfileId)
    if (Array.isArray(res?.subtrees)) {
      subtreeCatalog.value = res.subtrees
    }
  } catch {
    // Keep existing catalog if center is temporarily unreachable
  }
}

// ==================== DYNAMIC NODE COMMAND & ATTRIBUTE CATALOG FOR TABS 3 & 4 ====================
interface CommandOptionItem {
  path: string
  label: string
  params: Array<{ name: string; type: string; default_value?: any; description?: string }>
}

function joinCleanTreePath(...segments: string[]): string {
  const parts = segments
    .join('/')
    .split('/')
    .map((s) => s.trim())
    .filter(Boolean)
  return '/' + parts.join('/')
}

function getNodeCommandOptions(nodeName: string, currentPath?: string): CommandOptionItem[] {
  const out: CommandOptionItem[] = []
  const seen = new Set<string>()
  const pushOpt = (opt: CommandOptionItem) => {
    if (!opt.path || seen.has(opt.path)) return
    seen.add(opt.path)
    out.push(opt)
  }

  const nd = nodesDraft.value.find((n) => n.name === nodeName)
  if (nd) {
    const mountedIds = new Set(
      [...(nd.station_subtrees || []), ...(nd.sut_subtrees || [])].map((e) => extractSubtreeId(e))
    )
    for (const sub of subtreeCatalog.value) {
      if (!mountedIds.has(subtreeKeyOf(sub))) continue
      const defMount = String(sub.default_mount || '测试站组件')
      const mountShort = defMount.replace(/^测试站组件\/?/, '').replace(/^被测软件\/?/, '')
      for (const res of Array.isArray(sub.resources) ? sub.resources : []) {
        if (res?.kind !== 'Command' || !res?.name) continue
        const fullPath = joinCleanTreePath('root', nodeName, defMount, String(res.name))
        const rawParams = Array.isArray(res.parameters)
          ? res.parameters
          : Array.isArray(res.params)
            ? res.params
            : []
        pushOpt({
          path: fullPath,
          label: mountShort ? `${mountShort} / ${res.name}` : String(res.name),
          params: rawParams.map((pm: any) => ({
            name: String(pm?.name || ''),
            type: String(pm?.type || pm?.data_type || 'String'),
            default_value: pm?.default_value ?? pm?.default,
            description: pm?.description ? String(pm.description) : undefined
          })).filter((pm: any) => pm.name)
        })
      }
    }

    // Built-in node station commands always available on every managed node
    pushOpt({
      path: `/root/${nodeName}/测试站组件/网络链路控制/清除全部故障`,
      label: '网络链路控制 / 清除全部故障',
      params: []
    })
  }

  if (currentPath && !seen.has(currentPath)) {
    const shortLbl = currentPath
      .replace(/^\/root\/[^/]+\/(?:测试站组件|被测软件)\/?/, '')
      .trim()
    pushOpt({
      path: currentPath,
      label: shortLbl || currentPath,
      params: []
    })
  }

  return out
}

function getPresetCommandParams(pr: Record<string, any>) {
  const opts = getNodeCommandOptions(pr.target_node, pr.command_path)
  const hit = opts.find((o) => o.path === pr.command_path)
  return hit?.params || []
}

function setPresetArgField(pr: Record<string, any>, key: string, rawVal: string, dataType: string) {
  if (!pr.argsObj || typeof pr.argsObj !== 'object') pr.argsObj = {}
  const trimmed = rawVal.trim()
  if (trimmed === '') {
    delete pr.argsObj[key]
  } else if (dataType === 'Int') {
    const n = parseInt(trimmed, 10)
    pr.argsObj[key] = Number.isFinite(n) ? n : trimmed
  } else if (dataType === 'Double' || dataType === 'Float') {
    const n = parseFloat(trimmed)
    pr.argsObj[key] = Number.isFinite(n) ? n : trimmed
  } else if (dataType === 'Bool') {
    pr.argsObj[key] = trimmed === 'true' || trimmed === '1'
  } else {
    pr.argsObj[key] = rawVal
  }
}

function onPresetNodeChange(pr: Record<string, any>) {
  const opts = getNodeCommandOptions(pr.target_node)
  pr.command_path = opts[0]?.path || ''
  onPresetCommandChange(pr)
}

function onPresetCommandChange(pr: Record<string, any>) {
  const params = getPresetCommandParams(pr)
  const nextArgs: Record<string, any> = {}
  for (const pm of params) {
    if (pr.argsObj && pr.argsObj[pm.name] !== undefined) {
      nextArgs[pm.name] = pr.argsObj[pm.name]
    } else if (pm.default_value !== undefined) {
      nextArgs[pm.name] = pm.default_value
    }
  }
  pr.argsObj = nextArgs
}

interface AttrOptionItem {
  path: string
  label: string
  shortName: string
}

function getNodeAttrOptions(nodeName: string, currentPath?: string): AttrOptionItem[] {
  const out: AttrOptionItem[] = []
  const seen = new Set<string>()
  const pushOpt = (opt: AttrOptionItem) => {
    if (!opt.path || seen.has(opt.path)) return
    seen.add(opt.path)
    out.push(opt)
  }

  const nd = nodesDraft.value.find((n) => n.name === nodeName)
  if (nd) {
    const mountedIds = new Set(
      [...(nd.sut_subtrees || []), ...(nd.station_subtrees || [])].map((e) => extractSubtreeId(e))
    )
    for (const sub of subtreeCatalog.value) {
      if (!mountedIds.has(subtreeKeyOf(sub))) continue
      const defMount = String(sub.default_mount || '被测软件')
      const mountShort = defMount
        .replace(/^被测软件\/(?:业务功能服务\/)?/, '')
        .replace(/^测试站组件\/?/, '')
      for (const res of Array.isArray(sub.resources) ? sub.resources : []) {
        if ((res?.kind && res.kind !== 'Attribute') || !res?.name) continue
        const fullPath = joinCleanTreePath('root', nodeName, defMount, String(res.name))
        pushOpt({
          path: fullPath,
          label: mountShort ? `${mountShort} / ${res.name}` : String(res.name),
          shortName: String(res.name).split('/').pop() || String(res.name)
        })
      }
    }
    for (const wa of Array.isArray(nd.watched_attributes) ? nd.watched_attributes : []) {
      const nm = (wa.local_name || wa.source_path || '').trim()
      if (!nm) continue
      const sub = (nd.business_subtree || '协同业务状态').trim()
      const fullPath = joinCleanTreePath('root', nodeName, '被测软件', sub, nm)
      pushOpt({ path: fullPath, label: `${sub} / ${nm}`, shortName: nm })
    }
  }

  if (currentPath && !seen.has(currentPath)) {
    const shortLbl = currentPath
      .replace(/^\/root\/[^/]+\/(?:被测软件\/(?:业务功能服务\/)?|测试站组件\/)/, '')
      .trim()
    pushOpt({
      path: currentPath,
      label: shortLbl || currentPath,
      shortName: currentPath.split('/').pop() || currentPath
    })
  }

  return out
}

const allKnownStatusAttrNames = computed(() => {
  const names = new Set<string>()
  for (const sub of subtreeCatalog.value) {
    for (const res of Array.isArray(sub.resources) ? sub.resources : []) {
      if ((!res?.kind || res.kind === 'Attribute') && res?.name) {
        const tail = String(res.name).split('/').pop() || String(res.name)
        names.add(tail)
      }
    }
  }
  return Array.from(names).sort()
})

function extractNodeFromTreePath(pathStr?: string): string {
  if (!pathStr) return ''
  const m = String(pathStr).match(/^\/root\/([^/]+)\//)
  return m ? m[1] : ''
}

function onSpatialTruthNodeChange(mr: Record<string, any>) {
  const opts = getNodeAttrOptions(mr.truth_node)
  const eastHit = opts.find((o) => /东向|x|east/i.test(o.label))
  const northHit = opts.find((o) => /北向|y|north/i.test(o.label))
  mr.truth_x_path = eastHit?.path || opts[0]?.path || ''
  mr.truth_y_path = northHit?.path || opts[1]?.path || opts[0]?.path || ''
}

function onSpatialCandNodeChange(cs: Record<string, any>) {
  const opts = getNodeAttrOptions(cs.node)
  const eastHit = opts.find((o) => /东向|x|east/i.test(o.label))
  const northHit = opts.find((o) => /北向|y|north/i.test(o.label))
  cs.x_path = eastHit?.path || opts[0]?.path || ''
  cs.y_path = northHit?.path || opts[1]?.path || opts[0]?.path || ''
}

function addCandidateSourceRow(mr: Record<string, any>) {
  if (!Array.isArray(mr.candidates_ui)) mr.candidates_ui = []
  const fallbackNode = namedNodesList.value[0]?.name || ''
  const row = { node: fallbackNode, x_path: '', y_path: '' }
  if (fallbackNode) onSpatialCandNodeChange(row)
  mr.candidates_ui.push(row)
}

function metricRuleTypeLabel(type: string): string {
  if (type === 'spatial_error_2d') return '定位误差统计'
  if (type === 'fault_recovery_latency') return '故障恢复耗时'
  if (type === 'escort_formation_error') return '编队阵位误差'
  if (type === 'offline_replay_metrics') return '离线回放一致性'
  return '自定义评估规则'
}

function metricRuleSummaryTitle(mr: Record<string, any>, idx: number): string {
  if (mr.type === 'spatial_error_2d') {
    return mr.name_prefix ? `${mr.name_prefix}定位误差（阈值 ≤ ${mr.threshold ?? 20}${mr.unit || 'm'}）` : `定位误差规则 #${idx + 1}`
  }
  if (mr.type === 'fault_recovery_latency') {
    return mr.recovery_metric_name || `故障恢复耗时规则 #${idx + 1}`
  }
  if (mr.type === 'escort_formation_error') {
    return `${mr.name_prefix || '编队伴随'}阵位保持偏差`
  }
  if (mr.type === 'offline_replay_metrics') {
    return '多源同步回放与中继保序指标'
  }
  return `规则 #${idx + 1}`
}

async function probeCurrentNodeDraft() {
  if (!currentNode.value || probingCurrentNode.value) return
  probingCurrentNode.value = true
  try {
    const serialized = serializeDraftNode(currentNode.value, selectedNodeIdx.value)
    nodeProbeResult.value = await api.probeManagedNode(store.centerHost, {
      profile_id: editingProfileId.value || store.activeProfileId,
      node_name: serialized.name,
      node_config: serialized
    })
  } catch (err: any) {
    errorBanner.value = `检查节点连接失败: ${err?.message || String(err)}`
  } finally {
    probingCurrentNode.value = false
  }
}

const currentNode = computed<Record<string, any> | null>(() => {
  if (selectedNodeIdx.value < 0 || selectedNodeIdx.value >= nodesDraft.value.length) return null
  return nodesDraft.value[selectedNodeIdx.value]
})

const currentNodeProtocolSelect = computed({
  get() {
    const p = (currentNode.value?.plugin_so || '').trim()
    return STANDARD_PROTOCOLS.has(p) ? p : '__custom__'
  },
  set(val: string) {
    if (!currentNode.value) return
    if (val === '__custom__') {
      if (STANDARD_PROTOCOLS.has(currentNode.value.plugin_so)) {
        currentNode.value.plugin_so = 'libcustom_ext.so'
      }
    } else {
      currentNode.value.plugin_so = val
    }
  }
})

const currentNodeContainerName = computed({
  get() {
    if (!currentNode.value?.runtime) return ''
    return currentNode.value.runtime.container_name || currentNode.value.runtime.container || ''
  },
  set(val: string) {
    if (!currentNode.value) return
    if (!currentNode.value.runtime) currentNode.value.runtime = { mode: 'docker' }
    currentNode.value.runtime.container = val
    currentNode.value.runtime.container_name = val
  }
})

const canDeleteCurrentProfile = computed(() => {
  return (
    !isCreateMode.value &&
    Boolean(editingProfileId.value) &&
    editingProfileId.value !== 'maritime-crms-8node' &&
    editingProfileId.value !== store.defaultProfileId &&
    editingProfileId.value !== store.activeProfileId
  )
})

function parseLiteral(txt: string, dataType: string): any {
  const s = String(txt ?? '').trim()
  if (dataType === 'Int') {
    const n = parseInt(s, 10)
    return Number.isFinite(n) ? n : 0
  }
  if (dataType === 'Double') {
    const n = parseFloat(s)
    return Number.isFinite(n) ? n : 0.0
  }
  if (dataType === 'Bool') {
    return s === 'true' || s === '1'
  }
  return s
}

function normalizeNodeToDraft(raw: Record<string, any>): Record<string, any> {
  const copy = JSON.parse(JSON.stringify(raw || {}))
  const rt = copy.runtime && typeof copy.runtime === 'object' ? copy.runtime : { mode: 'process' }
  const mode = rt.mode || (copy.crms_container ? 'docker' : 'process')
  copy.runtime = {
    mode,
    container: rt.container || rt.container_name || copy.crms_container || '',
    container_name: rt.container_name || rt.container || copy.crms_container || '',
    aux_container: rt.aux_container || copy.redis_container || '',
    unit_name: rt.unit_name || '',
    process_match: rt.process_match || '',
    pid_file: rt.pid_file || '',
    start_cmd: rt.start_cmd || '',
    workdir: rt.workdir || ''
  }
  const fi =
    copy.fault_injection && typeof copy.fault_injection === 'object'
      ? copy.fault_injection
      : { mode: mode === 'docker' ? 'container' : 'none' }
  copy.fault_injection = {
    mode: fi.mode || (mode === 'docker' ? 'container' : 'none'),
    net_iface: fi.net_iface || ''
  }

  copy.name = copy.name ?? ''
  copy.slug = copy.slug ?? ''
  copy.ip = copy.ip ?? ''
  copy.host_ip = copy.host_ip ?? ''
  copy.hasSeparateHostIp = Boolean(copy.host_ip && copy.ip && copy.host_ip !== copy.ip)
  copy.type = copy.type || 'RPI'
  copy.category_label = copy.category_label ?? ''
  copy.lane_color = copy.lane_color || '#64748B'
  copy.role = copy.role ?? ''
  copy.plugin_so = copy.plugin_so ?? ''
  copy.business_subtree = copy.business_subtree || '协同业务状态'
  copy.state_file = copy.state_file || ''
  copy.http_base_url = copy.http_base_url || ''
  copy.bridge_cmd = copy.bridge_cmd || ''
  copy.control_http_port = Number(copy.control_http_port || 0)
  copy.transport_mode = copy.transport_mode || 'tcp_gateway'
  copy.gateway_host = copy.gateway_host || '127.0.0.1'
  copy.gateway_port = Number(copy.gateway_port || 19090)

  copy.sut_subtrees = Array.isArray(copy.sut_subtrees) ? [...copy.sut_subtrees] : []
  copy.station_subtrees = Array.isArray(copy.station_subtrees) ? [...copy.station_subtrees] : []

  const rawAttrs = Array.isArray(copy.watched_attributes) ? copy.watched_attributes : []
  copy.watched_attributes = rawAttrs.map((a: any) => ({
    source_path: a?.source_path || a?.name || '',
    local_name: a?.local_name || a?.name || '',
    data_type: a?.data_type || 'Int',
    default_text: a?.default_value !== undefined ? String(a.default_value) : '0'
  }))

  const rawTables = Array.isArray(copy.watched_tables) ? copy.watched_tables : []
  copy.watched_tables = rawTables.map((t: any) => ({
    source_path: t?.source_path || t?.name || '',
    local_name: t?.local_name || t?.name || '',
    row_limit: Number(t?.row_limit || 40),
    columnsText: Array.isArray(t?.columns)
      ? t.columns.map((c: any) => (Array.isArray(c) ? `${c[0]}:${c[1]}` : '')).filter(Boolean).join(', ')
      : ''
  }))

  return copy
}

function autoNodeSlug(name: string, idx: number, existingSlug?: string): string {
  const cleanExisting = (existingSlug || '').trim()
  if (cleanExisting && /^[A-Za-z0-9_-]+$/.test(cleanExisting)) return cleanExisting
  const ascii = name
    .toLowerCase()
    .replace(/[^a-z0-9]+/g, '-')
    .replace(/^-+|-+$/g, '')
  return ascii.length >= 2 ? ascii : `node-${idx + 1}`
}

function serializeDraftNode(draft: Record<string, any>, idx = 0): Record<string, any> {
  const out: Record<string, any> = JSON.parse(JSON.stringify(draft))
  const mode = out.runtime?.mode || 'process'

  const cleanIp = (out.ip || '').trim() || '127.0.0.1'
  out.ip = cleanIp
  out.host_ip = out.hasSeparateHostIp && (out.host_ip || '').trim() ? out.host_ip.trim() : cleanIp
  delete out.hasSeparateHostIp

  out.slug = autoNodeSlug(out.name || '', idx, out.slug)
  out.type = out.type || (out.plugin_so === 'libsim_replay_ext.so' ? 'SIM' : 'RPI')
  out.category_label = (out.category_label || '').trim() || '业务节点'

  if (mode === 'docker') {
    const cname = (out.runtime.container_name || out.runtime.container || '').trim()
    out.runtime = {
      mode: 'docker',
      container: cname,
      container_name: cname,
      ...(out.runtime.aux_container?.trim() ? { aux_container: out.runtime.aux_container.trim() } : {})
    }
    if (cname) out.crms_container = cname
    if (out.runtime.aux_container) out.redis_container = out.runtime.aux_container
  } else if (mode === 'systemd') {
    out.runtime = {
      mode: 'systemd',
      unit_name: (out.runtime.unit_name || '').trim()
    }
    delete out.crms_container
    delete out.redis_container
  } else {
    out.runtime = {
      mode: 'process',
      ...(out.runtime.process_match?.trim() ? { process_match: out.runtime.process_match.trim() } : {}),
      ...(out.runtime.pid_file?.trim() ? { pid_file: out.runtime.pid_file.trim() } : {}),
      ...(out.runtime.start_cmd?.trim() ? { start_cmd: out.runtime.start_cmd.trim() } : {}),
      workdir: (out.runtime.workdir || '.').trim() || '.'
    }
    delete out.crms_container
    delete out.redis_container
  }

  out.fault_injection = {
    mode: out.fault_injection?.mode || (mode === 'docker' ? 'container' : 'none'),
    ...(out.fault_injection?.mode === 'host_nic' && out.fault_injection?.net_iface?.trim()
      ? { net_iface: out.fault_injection.net_iface.trim() }
      : {})
  }

  if (!out.plugin_so?.trim()) delete out.plugin_so
  if (!out.state_file?.trim()) delete out.state_file
  if (!out.http_base_url?.trim()) delete out.http_base_url
  if (!out.bridge_cmd?.trim()) delete out.bridge_cmd
  if (!out.control_http_port || Number(out.control_http_port) <= 0) delete out.control_http_port

  if (out.plugin_so !== 'libsim_replay_ext.so') {
    delete out.transport_mode
    delete out.gateway_host
    delete out.gateway_port
  } else {
    out.transport_mode = out.transport_mode || 'tcp_gateway'
    out.gateway_host = (out.gateway_host || '127.0.0.1').trim()
    out.gateway_port = Number(out.gateway_port || 19090)
  }

  if (Array.isArray(out.sut_subtrees) && out.sut_subtrees.length > 0) {
    out.sut_subtrees = out.sut_subtrees.filter(Boolean)
  } else {
    delete out.sut_subtrees
  }
  if (Array.isArray(out.station_subtrees) && out.station_subtrees.length > 0) {
    out.station_subtrees = out.station_subtrees.filter(Boolean)
  } else {
    delete out.station_subtrees
  }

  const mappedAttrs = (Array.isArray(out.watched_attributes) ? out.watched_attributes : [])
    .filter((a: any) => (a.source_path || '').trim() || (a.local_name || '').trim())
    .map((a: any) => ({
      source_path: (a.source_path || a.local_name).trim(),
      local_name: (a.local_name || a.source_path).trim(),
      data_type: a.data_type || 'Int',
      default_value: parseLiteral(a.default_text, a.data_type || 'Int')
    }))
  if (mappedAttrs.length > 0) {
    out.watched_attributes = mappedAttrs
  } else {
    delete out.watched_attributes
  }

  const mappedTables = (Array.isArray(out.watched_tables) ? out.watched_tables : [])
    .filter((t: any) => (t.source_path || '').trim() || (t.local_name || '').trim())
    .map((t: any) => {
      const columns = String(t.columnsText || '')
        .split(',')
        .map((seg) => seg.trim())
        .filter(Boolean)
        .map((seg) => {
          const [colName, colType] = seg.split(':').map((s) => s.trim())
          return [colName || 'col', colType || 'String']
        })
      return {
        source_path: (t.source_path || t.local_name).trim(),
        local_name: (t.local_name || t.source_path).trim(),
        row_limit: Math.max(1, Number(t.row_limit || 40)),
        columns: columns.length > 0 ? columns : [['seq', 'Int'], ['detail', 'String']]
      }
    })
  if (mappedTables.length > 0) {
    out.watched_tables = mappedTables
  } else {
    delete out.watched_tables
  }
  return out
}

function hydratePresetDraft(p: Record<string, any>, idx = 0): Record<string, any> {
  const argsObj = p?.args && typeof p.args === 'object' ? JSON.parse(JSON.stringify(p.args)) : {}
  const timeoutMs = Number(p?.timeout_ms || 30000)
  return {
    ...JSON.parse(JSON.stringify(p || {})),
    id: p?.id || `OP_${idx + 1}`,
    label: p?.label || '',
    target_node: p?.target_node || '',
    command_path: p?.command_path || '',
    description: p?.description || '',
    timeout_sec: Math.max(1, Math.round(timeoutMs / 1000)),
    argsObj,
    customPathMode: false
  }
}

function serializePresetDraft(pr: Record<string, any>, idx = 0): Record<string, any> {
  const copy = JSON.parse(JSON.stringify(pr))
  const args = copy.argsObj && typeof copy.argsObj === 'object' ? copy.argsObj : {}
  const timeoutMs = Math.max(1000, Math.round(Number(copy.timeout_sec || 30) * 1000))
  delete copy.argsObj
  delete copy.timeout_sec
  delete copy.customPathMode
  delete copy.argsText
  copy.id = (copy.id || '').trim() || `OP_${idx + 1}`
  copy.label = (copy.label || '').trim() || copy.id
  copy.timeout_ms = timeoutMs
  copy.args = args
  return copy
}

function hydrateFromDetail(detail: Record<string, any>) {
  const prof = detail.profile || {}
  const cluster = detail.cluster || {}
  const nodes = Array.isArray(detail.nodes) ? detail.nodes : []

  profileDraft.value = {
    id: prof.id || '',
    name: prof.name || '',
    description: prof.description || '',
    cluster_config: prof.cluster_config || '',
    nodes_dir: prof.nodes_dir || '',
    testcase_dir: prof.testcase_dir || ''
  }
  showAdvancedStorage.value = false
  manualIdEdited.value = true

  externalToolsDraft.value = (Array.isArray(prof.external_tools) ? prof.external_tools : []).map((t: any, i: number) => ({
    id: t?.id || `tool-${i + 1}`,
    label: t?.label || '',
    cwd: t?.cwd || '',
    command: t?.command || '',
    argsText: Array.isArray(t?.args) ? t.args.join(', ') : '',
    auto_open_keyword: t?.auto_open_keyword || ''
  }))

  clusterHeaderExtra.value = {
    center: cluster.center || { host: '127.0.0.1', http_port: 10088, ws_port: 10089, tcp_mgmt_port: 10087 },
    fault_clear_action: cluster.fault_clear_action || {
      relative_command_path: '测试站组件/网络链路控制/清除全部故障'
    }
  }

  nodesDraft.value = nodes.map((n) => normalizeNodeToDraft(n))
  selectedNodeIdx.value = nodesDraft.value.length > 0 ? 0 : -1
  nodeJsonMode.value = false

  const rawPresets = Array.isArray(cluster.assembly_presets) ? cluster.assembly_presets : []
  presetsDraft.value = rawPresets.map((p: any, idx: number) => hydratePresetDraft(p, idx))
  presetsJsonMode.value = false

  const rawMetrics = Array.isArray(cluster.metric_rules) ? cluster.metric_rules : []
  metricRulesDraft.value = rawMetrics.map((m: any) => hydrateMetricRule(m))
  metricsJsonMode.value = false
}

function hydrateMetricRule(m: Record<string, any>): Record<string, any> {
  if (m?.type === 'spatial_error_2d') {
    const rawCands = Array.isArray(m.candidate_sources) ? m.candidate_sources : []
    const candidates_ui =
      rawCands.length > 0
        ? rawCands.map((cs: any) => ({
            ...JSON.parse(JSON.stringify(cs)),
            node: cs?.node || extractNodeFromTreePath(cs?.x_path) || '',
            x_path: cs?.x_path || '',
            y_path: cs?.y_path || ''
          }))
        : [{ node: '', x_path: '', y_path: '' }]
    return {
      ...JSON.parse(JSON.stringify(m)),
      truth_node: extractNodeFromTreePath(m.truth_x_path) || extractNodeFromTreePath(m.truth_y_path) || '',
      candidates_ui
    }
  }
  if (m?.type === 'fault_recovery_latency') {
    return JSON.parse(JSON.stringify(m))
  }
  if (m?.type === 'escort_formation_error') {
    const copy = JSON.parse(JSON.stringify(m))
    copy.hold_duration_sec = Number(((copy.hold_duration_ms ?? 2000) / 1000).toFixed(1))
    return copy
  }
  if (m?.type === 'offline_replay_metrics') {
    return JSON.parse(JSON.stringify(m))
  }
  return {
    type: m?.type || 'custom',
    rawJsonText: JSON.stringify(m, null, 2)
  }
}

function serializeMetricRules(): Record<string, any>[] {
  return metricRulesDraft.value.map((mr) => {
    if (mr.type === 'spatial_error_2d') {
      const copy = JSON.parse(JSON.stringify(mr))
      const cands = (Array.isArray(copy.candidates_ui) ? copy.candidates_ui : [])
        .filter((c: any) => (c.node || '').trim() && (c.x_path || '').trim() && (c.y_path || '').trim())
        .map((c: any) => {
          const item: Record<string, any> = {
            ...c,
            node: c.node.trim(),
            x_path: c.x_path.trim(),
            y_path: c.y_path.trim()
          }
          return item
        })
      delete copy.truth_node
      delete copy.candidates_ui
      copy.candidate_sources = cands
      const pfx = (copy.name_prefix || '').trim() || '协同定位'
      copy.name_prefix = pfx
      copy.derived_sample_path = copy.derived_sample_path || `/root/中心评估指标/${pfx}定位误差m`
      copy.unit = copy.unit || 'm'
      copy.pair_window_ms = Number(copy.pair_window_ms || 600)
      copy.min_dedup_interval_ms = Number(copy.min_dedup_interval_ms || 40)
      copy.threshold = Number(copy.threshold || 20.0)
      copy.rmse_metric_name = copy.rmse_metric_name || `${pfx}定位RMSE`
      copy.mae_metric_name = copy.mae_metric_name || `${pfx}平均误差MAE`
      copy.max_metric_name = copy.max_metric_name || `${pfx}最大误差Max`
      copy.count_metric_name = copy.count_metric_name || `${pfx}配对样本数`
      copy.count_unit = copy.count_unit || '点'
      return copy
    }
    if (mr.type === 'fault_recovery_latency') {
      const copy = JSON.parse(JSON.stringify(mr))
      copy.fault_action_patterns =
        Array.isArray(copy.fault_action_patterns) && copy.fault_action_patterns.length > 0
          ? copy.fault_action_patterns
          : ['/测试站组件/网络链路控制/暂停', '/测试站组件/网络链路控制/注入']
      copy.detect_metric_name = (copy.detect_metric_name || '').trim() || '故障检出耗时'
      copy.recovery_metric_name = (copy.recovery_metric_name || '').trim() || '故障恢复耗时'
      copy.unit = copy.unit || 'ms'
      return copy
    }
    if (mr.type === 'escort_formation_error') {
      const copy = JSON.parse(JSON.stringify(mr))
      if (copy.hold_duration_sec !== undefined) {
        copy.hold_duration_ms = Math.max(0, Math.round(Number(copy.hold_duration_sec) * 1000))
        delete copy.hold_duration_sec
      }
      return copy
    }
    if (mr.type === 'offline_replay_metrics') {
      return JSON.parse(JSON.stringify(mr))
    }
    return JSON.parse(mr.rawJsonText || '{}')
  })
}

async function loadTargetProfile(profileId: string) {
  if (!profileId) return
  loading.value = true
  errorBanner.value = ''
  try {
    reloadSubtreeCatalog()
    const detail = await api.fetchProfileDetail(store.centerHost, profileId)
    editingProfileId.value = detail?.profile?.id || profileId
    hydrateFromDetail(detail)
  } catch (err: any) {
    errorBanner.value = `加载集群配置失败: ${err?.message || String(err)}`
  } finally {
    loading.value = false
  }
}

async function startCreateWizard(tpl: 'blank' | 'clone') {
  errorBanner.value = ''
  isCreateMode.value = true
  createTemplate.value = tpl
  activateAfterSave.value = !store.activeRun.running
  showAdvancedStorage.value = false
  reloadSubtreeCatalog()

  if (tpl === 'clone') {
    const srcId = editingProfileId.value || store.activeProfileId
    await loadTargetProfile(srcId)
    isCreateMode.value = true
    const newId = `${srcId}-copy`
    profileDraft.value.id = newId
    profileDraft.value.name = `${profileDraft.value.name} (副本)`
    profileDraft.value.cluster_config = `configs/profiles/${newId}/cluster_nodes.json`
    profileDraft.value.nodes_dir = `configs/profiles/${newId}/nodes`
    profileDraft.value.testcase_dir = `configs/profiles/${newId}/testcases`
    manualIdEdited.value = true
  } else {
    // Truly clean blank wizard: zero fake pre-filled nodes or fake project names
    manualIdEdited.value = false
    profileDraft.value = {
      id: '',
      name: '',
      description: '',
      cluster_config: '',
      nodes_dir: '',
      testcase_dir: ''
    }
    externalToolsDraft.value = []
    nodesDraft.value = [
      normalizeNodeToDraft({
        name: '',
        ip: '',
        host_ip: '',
        category_label: '',
        role: '',
        plugin_so: '',
        runtime: { mode: 'process' }
      })
    ]
    selectedNodeIdx.value = 0
    presetsDraft.value = []
    metricRulesDraft.value = []
  }
}

function exitCreateMode() {
  isCreateMode.value = false
  loadTargetProfile(store.activeProfileId)
}

watch(
  () => store.clusterConfigDrawerOpen,
  (open) => {
    if (!open) return
    errorBanner.value = ''
    activeSection.value = 'basic'
    if (store.clusterConfigDrawerMode === 'create') {
      editingProfileId.value = store.clusterConfigDrawerTargetId || store.activeProfileId
      startCreateWizard('blank')
    } else {
      isCreateMode.value = false
      const target = store.clusterConfigDrawerTargetId || store.activeProfileId
      editingProfileId.value = target
      loadTargetProfile(target)
    }
  },
  { immediate: true }
)

function selectNodeForEdit(idx: number) {
  nodeProbeResult.value = null
  if (nodeJsonMode.value && currentNode.value) {
    if (!applyNodeRawJson()) return
  }
  selectedNodeIdx.value = idx
  nodeJsonMode.value = false
}

function addNewNode() {
  nodesDraft.value.push(
    normalizeNodeToDraft({
      name: '',
      ip: '',
      host_ip: '',
      category_label: '',
      role: '',
      plugin_so: '',
      runtime: { mode: 'process' }
    })
  )
  selectedNodeIdx.value = nodesDraft.value.length - 1
  nodeJsonMode.value = false
}

function duplicateCurrentNode() {
  if (!currentNode.value) return
  const clone = JSON.parse(JSON.stringify(currentNode.value))
  clone.name = clone.name ? `${clone.name}_副本` : ''
  clone.slug = clone.slug ? `${clone.slug}-copy` : ''
  nodesDraft.value.push(clone)
  selectedNodeIdx.value = nodesDraft.value.length - 1
}

function removeNodeAt(idx: number) {
  nodesDraft.value.splice(idx, 1)
  if (selectedNodeIdx.value >= nodesDraft.value.length) {
    selectedNodeIdx.value = Math.max(0, nodesDraft.value.length - 1)
  }
}

function onNodeRuntimeModeChange() {
  if (!currentNode.value) return
  if (currentNode.value.runtime.mode === 'docker') {
    currentNode.value.fault_injection.mode = 'container'
  } else if (currentNode.value.fault_injection.mode === 'container') {
    currentNode.value.fault_injection.mode = 'none'
  }
}

function addWatchedAttr() {
  if (!currentNode.value) return
  currentNode.value.watched_attributes.push({
    source_path: '',
    local_name: '',
    data_type: 'Int',
    default_text: '0'
  })
}

function addExternalTool() {
  const idx = externalToolsDraft.value.length + 1
  externalToolsDraft.value.push({
    id: `helper-tool-${idx}`,
    label: '',
    cwd: '',
    command: '',
    argsText: '',
    auto_open_keyword: ''
  })
}

function toggleNodeJsonMode() {
  if (!currentNode.value) return
  if (!nodeJsonMode.value) {
    nodeRawJsonText.value = JSON.stringify(serializeDraftNode(currentNode.value, selectedNodeIdx.value), null, 2)
    nodeJsonMode.value = true
  } else {
    applyNodeRawJson()
  }
}

function applyNodeRawJson(): boolean {
  try {
    const parsed = JSON.parse(nodeRawJsonText.value)
    if (!parsed || typeof parsed !== 'object' || Array.isArray(parsed)) {
      throw new Error('节点配置必须为 JSON 对象')
    }
    nodesDraft.value[selectedNodeIdx.value] = normalizeNodeToDraft(parsed)
    nodeJsonMode.value = false
    errorBanner.value = ''
    return true
  } catch (e: any) {
    errorBanner.value = `节点 JSON 格式错误: ${e.message}`
    return false
  }
}

function addPreset() {
  const idx = presetsDraft.value.length + 1
  const firstNode = namedNodesList.value[0]?.name || ''
  const pr = hydratePresetDraft(
    {
      id: `OP_${idx}`,
      label: '',
      target_node: firstNode,
      command_path: '',
      description: '',
      timeout_ms: 30000,
      args: {}
    },
    idx - 1
  )
  if (firstNode) onPresetNodeChange(pr)
  presetsDraft.value.push(pr)
}

function togglePresetsJsonMode() {
  if (!presetsJsonMode.value) {
    const arr = presetsDraft.value.map((p, i) => serializePresetDraft(p, i))
    presetsRawJsonText.value = JSON.stringify(arr, null, 2)
    presetsJsonMode.value = true
  } else {
    applyPresetsRawJson()
  }
}

function applyPresetsRawJson(): boolean {
  try {
    const parsed = JSON.parse(presetsRawJsonText.value)
    if (!Array.isArray(parsed)) throw new Error('环境操作配置必须为 JSON 数组')
    presetsDraft.value = parsed.map((p: any, i: number) => hydratePresetDraft(p, i))
    presetsJsonMode.value = false
    errorBanner.value = ''
    return true
  } catch (e: any) {
    errorBanner.value = `环境操作 JSON 校验失败: ${e.message}`
    return false
  }
}

function addSpatialMetricRule() {
  const refNode = namedNodesList.value[0]?.name || ''
  const candNode = namedNodesList.value[1]?.name || refNode
  const rule = hydrateMetricRule({
    type: 'spatial_error_2d',
    name_prefix: '',
    truth_x_path: '',
    truth_y_path: '',
    candidate_sources: [{ node: candNode, x_path: '', y_path: '' }],
    threshold: 20.0,
    unit: 'm'
  })
  rule.truth_node = refNode
  if (refNode) onSpatialTruthNodeChange(rule)
  if (candNode && rule.candidates_ui?.[0]) onSpatialCandNodeChange(rule.candidates_ui[0])
  metricRulesDraft.value.push(rule)
}

function addFaultLatencyRule() {
  metricRulesDraft.value.push(
    hydrateMetricRule({
      type: 'fault_recovery_latency',
      fault_action_patterns: ['/测试站组件/网络链路控制/暂停', '/测试站组件/网络链路控制/注入'],
      detect_attr_suffix: '',
      detect_metric_name: '故障检出耗时',
      recovery_attr_suffix: '',
      recovery_metric_name: '故障恢复耗时',
      unit: 'ms'
    })
  )
}

function toggleMetricsJsonMode() {
  if (!metricsJsonMode.value) {
    metricsRawJsonText.value = JSON.stringify(serializeMetricRules(), null, 2)
    metricsJsonMode.value = true
  } else {
    applyMetricsRawJson()
  }
}

function applyMetricsRawJson(): boolean {
  try {
    const parsed = JSON.parse(metricsRawJsonText.value)
    if (!Array.isArray(parsed)) throw new Error('评估指标配置必须为 JSON 数组')
    metricRulesDraft.value = parsed.map((m: any) => hydrateMetricRule(m))
    metricsJsonMode.value = false
    errorBanner.value = ''
    return true
  } catch (e: any) {
    errorBanner.value = `评估指标 JSON 校验失败: ${e.message}`
    return false
  }
}

async function handleSaveAll() {
  errorBanner.value = ''
  if (nodeJsonMode.value && !applyNodeRawJson()) return
  if (presetsJsonMode.value && !applyPresetsRawJson()) return
  if (metricsJsonMode.value && !applyMetricsRawJson()) return

  if (!profileDraft.value.name.trim()) {
    errorBanner.value = '请填写集群名称'
    activeSection.value = 'basic'
    return
  }

  const pid = profileDraft.value.id.trim() || autoGenerateProfileId(profileDraft.value.name)
  if (!/^[A-Za-z0-9_-]+$/.test(pid)) {
    errorBanner.value = '配置标识仅允许包含英文字母、数字、下划线或短横线'
    showAdvancedStorage.value = true
    activeSection.value = 'basic'
    return
  }

  if (nodesDraft.value.length === 0) {
    errorBanner.value = '请至少添加 1 个受控节点'
    activeSection.value = 'nodes'
    return
  }

  for (let i = 0; i < nodesDraft.value.length; i++) {
    const nd = nodesDraft.value[i]
    if (!nd.name?.trim()) {
      errorBanner.value = `请填写第 ${i + 1} 个节点的名称`
      activeSection.value = 'nodes'
      selectedNodeIdx.value = i
      return
    }
    if (!nd.ip?.trim()) {
      errorBanner.value = `请填写节点「${nd.name}」的业务通信 IP`
      activeSection.value = 'nodes'
      selectedNodeIdx.value = i
      return
    }
  }

  let serializedPresets: Record<string, any>[] = []
  try {
    serializedPresets = presetsDraft.value.map((p, idx) => serializePresetDraft(p, idx))
  } catch (e: any) {
    errorBanner.value = `快捷环境操作格式有误: ${e.message}`
    activeSection.value = 'presets'
    return
  }

  let serializedMetrics: Record<string, any>[] = []
  try {
    serializedMetrics = serializeMetricRules()
  } catch (e: any) {
    errorBanner.value = `评估指标配置格式有误: ${e.message}`
    activeSection.value = 'metrics'
    return
  }

  const effClusterCfg = profileDraft.value.cluster_config.trim() || `configs/profiles/${pid}/cluster_nodes.json`
  const effNodesDir = profileDraft.value.nodes_dir.trim() || `configs/profiles/${pid}/nodes`
  const effTcDir = profileDraft.value.testcase_dir.trim() || `configs/profiles/${pid}/testcases`

  const serializedTools = externalToolsDraft.value
    .filter((t) => t.command.trim())
    .map((t, idx) => {
      const cleanId =
        t.id.trim().replace(/[^A-Za-z0-9_-]+/g, '-') || `helper-tool-${idx + 1}`
      return {
        id: cleanId,
        label: t.label.trim() || `辅助程序 ${idx + 1}`,
        cwd: t.cwd.trim() || '.',
        command: t.command.trim(),
        args: t.argsText
          .split(',')
          .map((s) => s.trim())
          .filter(Boolean),
        ...(t.auto_open_keyword.trim() ? { auto_open_keyword: t.auto_open_keyword.trim() } : {})
      }
    })

  const payload = {
    profile: {
      id: pid,
      name: profileDraft.value.name.trim(),
      description: profileDraft.value.description.trim(),
      cluster_config: effClusterCfg,
      nodes_dir: effNodesDir,
      testcase_dir: effTcDir,
      external_tools: serializedTools
    },
    cluster: {
      version: '2.0.0',
      description: profileDraft.value.description.trim() || profileDraft.value.name.trim(),
      ...clusterHeaderExtra.value,
      assembly_presets: serializedPresets,
      metric_rules: serializedMetrics
    },
    nodes: nodesDraft.value.map((n, idx) => serializeDraftNode(n, idx))
  }

  saving.value = true
  try {
    await api.saveProfile(store.centerHost, payload)
    await store.loadProfiles()

    if (pid === store.activeProfileId) {
      await Promise.all([
        store.loadClusterConfig(),
        store.refreshClusterStatus(),
        store.loadTestcaseList(),
        store.loadRunHistory()
      ])
    } else if (activateAfterSave.value && !store.activeRun.running) {
      await store.switchProfile(pid)
    }

    pushToast({
      title: `已保存集群配置「${payload.profile.name}」`,
      detail: pid === store.activeProfileId ? '最新配置已同步生效。' : '',
      tone: 'success'
    })
    store.closeClusterConfigDrawer()
  } catch (err: any) {
    errorBanner.value = `保存失败: ${err?.message || String(err)}`
  } finally {
    saving.value = false
  }
}

async function handleDeleteProfile() {
  if (!canDeleteCurrentProfile.value) return
  const ok = await requestConfirm({
    title: `删除集群配置「${profileDraft.value.name || editingProfileId.value}」？`,
    message: '删除后将移除该集群的配置目录，当前正在使用的默认集群不受影响。',
    tone: 'danger',
    confirmText: '确认删除'
  })
  if (!ok) return

  saving.value = true
  try {
    await api.deleteProfile(store.centerHost, editingProfileId.value)
    await store.loadProfiles()
    pushToast({
      title: '已删除集群配置',
      detail: profileDraft.value.name || editingProfileId.value,
      tone: 'info'
    })
    editingProfileId.value = store.activeProfileId
    await loadTargetProfile(store.activeProfileId)
  } catch (err: any) {
    errorBanner.value = `删除失败: ${err?.message || String(err)}`
  } finally {
    saving.value = false
  }
}

function handleClose() {
  store.closeClusterConfigDrawer()
}
</script>

<style scoped>
.drawer-backdrop {
  position: fixed;
  inset: 0;
  background: rgba(15, 23, 42, 0.32);
  backdrop-filter: blur(1.5px);
  z-index: var(--z-drawer, 260);
  display: flex;
  justify-content: flex-end;
}

.cluster-drawer {
  width: min(1040px, 94vw);
  height: 100vh;
  background: #F8FAFC;
  border-left: 1px solid #CBD5E1;
  box-shadow: -12px 0 32px rgba(15, 23, 42, 0.12);
  display: flex;
  flex-direction: column;
  outline: none;
}

.cd-header {
  padding: 12px 18px;
  background: #FFFFFF;
  border-bottom: 1px solid #E2E8F0;
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 12px;
  flex-shrink: 0;
}

.cd-title-area h2 {
  margin: 0;
  font-size: 16px;
  font-weight: 700;
  color: #0F172A;
}

.cd-hdr-actions {
  display: flex;
  align-items: center;
  gap: 8px;
  flex-wrap: wrap;
}

.cd-prof-sel {
  padding: 5px 10px;
  border: 1px solid #CBD5E1;
  border-radius: 6px;
  background: #FFFFFF;
  font-size: 12.5px;
  font-weight: 600;
  color: #0F172A;
  max-width: 240px;
}

.cd-current-prof-pill {
  font-size: 12.5px;
  font-weight: 600;
  color: #334155;
  background: #F1F5F9;
  border: 1px solid #E2E8F0;
  padding: 4px 10px;
  border-radius: 6px;
}

.tpl-seg {
  display: inline-flex;
  background: #F1F5F9;
  padding: 2px;
  border-radius: 6px;
  border: 1px solid #E2E8F0;
}

.tpl-btn {
  padding: 4px 10px;
  border: none;
  background: transparent;
  font-size: 12px;
  font-weight: 600;
  color: #64748B;
  border-radius: 4px;
  cursor: pointer;
}

.tpl-btn.active {
  background: #FFFFFF;
  color: #0F172A;
  box-shadow: 0 1px 2px rgba(15, 23, 42, 0.08);
}

.cd-close-x {
  width: 30px;
  height: 30px;
  border: 1px solid #E2E8F0;
  background: #FFFFFF;
  border-radius: 6px;
  cursor: pointer;
  font-size: 13px;
  color: #475569;
}

.cd-close-x:hover {
  background: #F1F5F9;
  color: #0F172A;
}

/* Onboarding Step Guide in Create Mode */
.cd-wizard-guide {
  display: flex;
  align-items: center;
  gap: 8px;
  padding: 8px 18px;
  background: #F8FAFC;
  border-bottom: 1px solid #E2E8F0;
  font-size: 12px;
  color: #64748B;
  flex-shrink: 0;
}

.wg-label {
  font-weight: 600;
  color: #334155;
  background: #E2E8F0;
  padding: 1px 6px;
  border-radius: 4px;
  font-size: 11px;
}

.wg-step {
  cursor: pointer;
  transition: color 0.12s ease;
}

.wg-step:hover {
  color: #0F172A;
}

.wg-step.current {
  color: #2563EB;
  font-weight: 600;
}

.wg-sep {
  color: #CBD5E1;
}

.cd-tabs {
  display: flex;
  gap: 6px;
  padding: 8px 18px 0;
  background: #FFFFFF;
  border-bottom: 1px solid #E2E8F0;
  overflow-x: auto;
  white-space: nowrap;
  flex-shrink: 0;
}

.cd-tab {
  padding: 8px 14px;
  border: none;
  border-bottom: 2px solid transparent;
  background: transparent;
  font-size: 12.5px;
  font-weight: 600;
  color: #64748B;
  cursor: pointer;
  transition: color 0.12s ease;
}

.cd-tab:hover {
  color: #0F172A;
}

.cd-tab.active {
  color: #2563EB;
  border-bottom-color: #2563EB;
}

.cd-loading {
  padding: 40px;
  text-align: center;
  color: #64748B;
  font-size: 13px;
}

.cd-body {
  flex: 1;
  overflow-y: auto;
  padding: 14px 18px;
}

.cd-pane {
  display: flex;
  flex-direction: column;
  gap: 12px;
}

.nodes-split-pane {
  flex-direction: row;
  align-items: flex-start;
  min-height: 100%;
}

.nodes-sidebar {
  width: 230px;
  flex-shrink: 0;
  background: #FFFFFF;
  border: 1px solid #E2E8F0;
  border-radius: 8px;
  overflow: hidden;
}

.ns-hdr {
  padding: 10px 12px;
  border-bottom: 1px solid #E2E8F0;
  display: flex;
  align-items: center;
  justify-content: space-between;
  font-size: 12.5px;
  color: #0F172A;
}

.ns-list {
  display: flex;
  flex-direction: column;
  max-height: calc(100vh - 230px);
  overflow-y: auto;
  padding: 6px;
  gap: 3px;
}

.ns-item {
  display: flex;
  align-items: center;
  gap: 8px;
  padding: 7px 10px;
  border-radius: 6px;
  border: 1px solid transparent;
  cursor: pointer;
}

.ns-item:hover {
  background: #F8FAFC;
}

.ns-item.active {
  background: #EFF6FF;
  border-color: #BFDBFE;
}

.ns-dot {
  width: 7px;
  height: 7px;
  border-radius: 50%;
  flex-shrink: 0;
}

.ns-meta {
  flex: 1;
  min-width: 0;
  display: flex;
  flex-direction: column;
  gap: 1px;
}

.ns-meta strong {
  font-size: 12.5px;
  font-weight: 600;
  color: #0F172A;
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: nowrap;
}

.ns-meta span {
  font-size: 11px;
  color: #64748B;
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: nowrap;
}

.ns-del {
  border: none;
  background: transparent;
  color: #94A3B8;
  cursor: pointer;
  font-size: 12px;
  padding: 2px 4px;
}

.ns-del:hover {
  color: #DC2626;
}

.node-detail-col {
  flex: 1;
  min-width: 0;
  display: flex;
  flex-direction: column;
  gap: 12px;
}

.node-detail-col > .card-bar h3 {
  margin: 0;
  font-size: 14.5px;
  font-weight: 700;
  color: #0F172A;
}

.section-card {
  background: #FFFFFF;
  border: 1px solid #E2E8F0;
  border-radius: 8px;
  padding: 14px 16px;
  display: flex;
  flex-direction: column;
  gap: 10px;
}

.section-card.compact {
  padding: 12px 14px;
}

.section-card h3,
.section-card h4 {
  margin: 0;
  font-size: 13.5px;
  font-weight: 600;
  color: #0F172A;
}

.card-bar {
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 12px;
}

.bar-btns {
  display: flex;
  align-items: center;
  gap: 6px;
  flex-shrink: 0;
}

.hint {
  margin: 3px 0 0;
  font-size: 12px;
  color: #64748B;
  line-height: 1.45;
}

.storage-meta-bar {
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 10px;
  padding: 7px 10px;
  background: #F8FAFC;
  border: 1px solid #E2E8F0;
  border-radius: 6px;
  font-size: 11.5px;
  color: #64748B;
}

.smb-info {
  display: flex;
  align-items: center;
  flex-wrap: wrap;
  gap: 6px;
}

.smb-info code {
  font-family: var(--font-mono, monospace);
  color: #334155;
  background: #FFFFFF;
  padding: 1px 5px;
  border: 1px solid #E2E8F0;
  border-radius: 4px;
}

.smb-dot {
  color: #CBD5E1;
}

.adv-storage-box {
  padding-top: 4px;
}

.text-link-btn {
  border: none;
  background: transparent;
  color: #2563EB;
  font-size: 12px;
  font-weight: 500;
  cursor: pointer;
  padding: 0;
  white-space: nowrap;
}

.text-link-btn:hover {
  text-decoration: underline;
}

.req-mark {
  color: #DC2626;
  font-style: normal;
  margin-left: 2px;
}

.lbl-with-opt {
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 8px;
}

.inline-opt-chk {
  display: inline-flex;
  align-items: center;
  gap: 4px;
  white-space: nowrap;
  font-size: 11px !important;
  font-weight: 400 !important;
  color: #64748B !important;
  cursor: pointer;
}

.split-ip-row {
  display: grid;
  grid-template-columns: 1fr 1fr;
  gap: 6px;
}

.grid-2 {
  display: grid;
  grid-template-columns: 1fr 1fr;
  gap: 10px;
}

.grid-3 {
  display: grid;
  grid-template-columns: 1fr 1fr 1fr;
  gap: 10px;
}

.grid-4 {
  display: grid;
  grid-template-columns: repeat(4, 1fr);
  gap: 10px;
}

.field-row {
  display: flex;
  flex-direction: column;
  gap: 4px;
  min-width: 0;
}

.field-row label {
  font-size: 12px;
  font-weight: 500;
  color: #334155;
}

.field-row input:not([type=checkbox]):not([type=radio]),
.field-row select,
.code-area {
  width: 100%;
  box-sizing: border-box;
  padding: 6px 9px;
  border: 1px solid #CBD5E1;
  border-radius: 6px;
  font-size: 12.5px;
  font-weight: 500;
  color: #0F172A;
  background: #FFFFFF;
  transition: border-color 0.12s ease;
}

.field-row input::placeholder,
.code-area::placeholder {
  color: #9CA3AF;
  font-weight: 400;
}

.field-row input:focus,
.field-row select:focus,
.code-area:focus {
  outline: none;
  border-color: #2563EB;
}

.field-row input.readonly {
  background: #F1F5F9;
  color: #64748B;
}

.code-area {
  width: 100%;
  font-family: var(--font-mono, monospace);
  font-size: 12px;
  line-height: 1.45;
  resize: vertical;
}

.sub-item-box {
  background: #F8FAFC;
  border: 1px solid #E2E8F0;
  border-radius: 7px;
  padding: 12px 14px;
  display: flex;
  flex-direction: column;
  gap: 10px;
}

.sub-item-hdr {
  display: flex;
  align-items: center;
  justify-content: space-between;
  font-size: 12.5px;
  color: #0F172A;
}

.cmd-params-strip {
  display: grid;
  grid-template-columns: repeat(auto-fit, minmax(200px, 1fr));
  gap: 10px;
  padding: 8px 10px;
  background: #FFFFFF;
  border: 1px solid #E2E8F0;
  border-radius: 6px;
}

.rule-hdr-left {
  display: flex;
  align-items: center;
  gap: 8px;
}

.rule-type-badge {
  font-size: 11px;
  font-weight: 600;
  color: #1D4ED8;
  background: #EFF6FF;
  border: 1px solid #BFDBFE;
  padding: 1px 7px;
  border-radius: 4px;
}

.paired-source-box {
  background: #FFFFFF;
  border: 1px solid #E2E8F0;
  border-radius: 6px;
  padding: 9px 11px;
  display: flex;
  flex-direction: column;
  gap: 8px;
}

.psb-hdr {
  display: flex;
  align-items: center;
  justify-content: space-between;
}

.psb-title {
  font-size: 11.5px;
  font-weight: 600;
  color: #475569;
}

.cand-row-grid {
  display: grid;
  grid-template-columns: 1fr 1.2fr 1.2fr auto;
  gap: 8px;
  align-items: end;
}

.cand-del-btn {
  height: 31px;
  width: 28px;
  border: 1px solid #E2E8F0;
  background: #F8FAFC;
  color: #64748B;
  border-radius: 6px;
  cursor: pointer;
}

.cand-del-btn:hover {
  color: #DC2626;
  border-color: #FECACA;
  background: #FEF2F2;
}

.rule-summary-chips {
  display: flex;
  flex-wrap: wrap;
  gap: 6px;
}

.rs-chip {
  font-size: 11.5px;
  color: #475569;
  background: #FFFFFF;
  border: 1px solid #E2E8F0;
  padding: 4px 9px;
  border-radius: 5px;
}

/* Module Mounter Cards */
.sub-cnt-pill {
  margin-left: 6px;
  padding: 1px 7px;
  font-size: 11px;
  border-radius: 10px;
  background: #F1F5F9;
  color: #334155;
  font-weight: 600;
}

.subtree-mounter-grid {
  display: grid;
  grid-template-columns: 1fr 1fr;
  gap: 10px;
  margin-top: 2px;
}

.stm-col {
  border: 1px solid #E2E8F0;
  border-radius: 7px;
  background: #F8FAFC;
  display: flex;
  flex-direction: column;
  overflow: hidden;
}

.stm-col-hdr {
  padding: 8px 11px;
  background: #F1F5F9;
  border-bottom: 1px solid #E2E8F0;
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 8px;
}

.stm-col-hdr strong {
  font-size: 12px;
  color: #0F172A;
}

.stm-col-hdr span {
  font-size: 11px;
  color: #64748B;
}

.stm-list {
  display: flex;
  flex-direction: column;
  gap: 5px;
  padding: 7px;
  max-height: 290px;
  overflow-y: auto;
}

.stm-card {
  display: flex;
  align-items: flex-start;
  gap: 8px;
  padding: 7px 9px;
  border-radius: 6px;
  border: 1px solid #E2E8F0;
  background: #FFFFFF;
  cursor: pointer;
  transition: border-color 0.12s ease, background 0.12s ease;
}

.stm-card:hover {
  border-color: #CBD5E1;
}

.stm-card.mounted {
  background: #F8FAFF;
  border-color: #93C5FD;
}

.stm-card input[type='checkbox'] {
  margin-top: 2px;
  flex-shrink: 0;
}

.stm-info {
  flex: 1;
  min-width: 0;
  display: flex;
  flex-direction: column;
  gap: 2px;
}

.stm-top {
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 6px;
}

.stm-top strong {
  font-size: 12px;
  font-weight: 600;
  color: #0F172A;
}

.stm-count-tag {
  font-size: 10.5px;
  color: #64748B;
  background: #F1F5F9;
  padding: 0.5px 6px;
  border-radius: 4px;
  white-space: nowrap;
  flex-shrink: 0;
}

.stm-card.mounted .stm-count-tag {
  background: #DBEAFE;
  color: #1D4ED8;
}

.stm-meta {
  font-size: 11px;
  color: #64748B;
  line-height: 1.35;
}

/* Collapsible Advanced Single-Field Card */
.adv-collapse-card {
  background: #FFFFFF;
  border: 1px solid #E2E8F0;
  border-radius: 8px;
  padding: 9px 14px;
}

.adv-collapse-card summary {
  font-size: 12px;
  font-weight: 500;
  color: #64748B;
  cursor: pointer;
  user-select: none;
}

.adv-collapse-card summary:hover {
  color: #0F172A;
}

.adv-collapse-body {
  margin-top: 10px;
  display: flex;
  flex-direction: column;
  gap: 8px;
}

.mini-table-wrap {
  overflow-x: auto;
}

.mini-tbl {
  width: 100%;
  border-collapse: collapse;
  font-size: 12px;
}

.mini-tbl th {
  text-align: left;
  padding: 6px 8px;
  color: #475569;
  border-bottom: 1px solid #E2E8F0;
  font-size: 11.5px;
}

.mini-tbl td {
  padding: 4px 6px;
}

.mini-tbl input,
.mini-tbl select {
  width: 100%;
  padding: 5px 7px;
  border: 1px solid #CBD5E1;
  border-radius: 5px;
  font-size: 12px;
}

.empty-hint {
  font-size: 12px;
  color: #64748B;
  padding: 12px 14px;
  background: #F8FAFC;
  border: 1px dashed #CBD5E1;
  border-radius: 6px;
  line-height: 1.5;
}

.link-del {
  border: none;
  background: transparent;
  color: #DC2626;
  font-size: 12px;
  font-weight: 500;
  cursor: pointer;
}

.link-del:hover {
  text-decoration: underline;
}

.cd-btn {
  padding: 6px 12px;
  border: 1px solid #CBD5E1;
  background: #FFFFFF;
  color: #1E293B;
  border-radius: 6px;
  font-size: 12px;
  font-weight: 500;
  cursor: pointer;
  transition: all 0.12s ease;
}

.cd-btn.small {
  padding: 4px 10px;
  font-size: 11.5px;
}

.cd-btn:hover:not(:disabled) {
  border-color: #94A3B8;
  background: #F8FAFC;
}

.cd-btn.active {
  background: #EFF6FF;
  border-color: #93C5FD;
  color: #1D4ED8;
}

.cd-btn.primary {
  background: #2563EB;
  border-color: #2563EB;
  color: #FFFFFF;
}

.cd-btn.primary:hover:not(:disabled) {
  background: #1D4ED8;
  border-color: #1D4ED8;
  color: #FFFFFF;
}

.cd-btn.danger-outline {
  border-color: #FCA5A5;
  color: #DC2626;
}

.cd-btn.danger-outline:hover:not(:disabled) {
  background: #FEF2F2;
  border-color: #DC2626;
}

.probe-btn {
  border-color: #BFDBFE;
  background: #EFF6FF;
  color: #1D4ED8;
}

.probe-result-card {
  padding: 9px 12px;
  border-radius: 6px;
  border: 1px solid #E2E8F0;
  background: #F8FAFC;
  font-size: 12px;
  display: flex;
  flex-direction: column;
  gap: 5px;
}

.probe-result-card.is-offline {
  background: #FFFBEB;
  border-color: #FDE68A;
}

.prc-top {
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 8px;
}

.prc-meta {
  font-size: 11px;
  color: #64748B;
}

.prc-close {
  border: none;
  background: transparent;
  cursor: pointer;
  color: #94A3B8;
}

.prc-counts {
  display: flex;
  flex-wrap: wrap;
  gap: 14px;
  color: #334155;
}

.cd-error-bar {
  background: #FEF2F2;
  border-top: 1px solid #FECACA;
  color: #B91C1C;
  padding: 8px 18px;
  font-size: 12.5px;
  font-weight: 500;
}

.cd-footer {
  background: #FFFFFF;
  border-top: 1px solid #E2E8F0;
  padding: 10px 18px;
  display: flex;
  align-items: center;
  justify-content: space-between;
  flex-wrap: wrap;
  gap: 10px 12px;
  flex-shrink: 0;
}

.activate-chk {
  display: inline-flex;
  align-items: center;
  gap: 6px;
  font-size: 12.5px;
  font-weight: 500;
  color: #1E293B;
  cursor: pointer;
}

.hot-reload-note {
  font-size: 12px;
  color: #64748B;
}

.footer-btns {
  display: flex;
  align-items: center;
  gap: 8px;
}

@media (max-width: 960px) {
  .grid-4,
  .grid-3,
  .cand-row-grid {
    grid-template-columns: 1fr 1fr !important;
  }
  .nodes-split-pane {
    flex-direction: column;
  }
  .nodes-sidebar {
    width: 100%;
    max-height: 200px;
    overflow-y: auto;
  }
  .subtree-mounter-grid {
    grid-template-columns: 1fr;
  }
}
</style>
