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
            <h2 id="cluster-drawer-title">{{ isCreateMode ? '新建被测分布式集群配置档' : '被测集群与受控节点配置' }}</h2>
            <span class="cd-subtitle">
              可视化维护被测集群配置档、节点宿主运行模式、属性数据表监控、预设装配及评估指标规则
            </span>
          </div>

        <div class="cd-hdr-actions">
          <template v-if="!isCreateMode">
            <select v-model="editingProfileId" class="cd-prof-sel" @change="loadTargetProfile(editingProfileId)">
              <option v-for="p in store.profiles" :key="p.id" :value="p.id">
                {{ p.name }} ({{ p.id }})
              </option>
            </select>
            <button type="button" class="cd-btn" @click="startCreateWizard('blank')">+ 空白新建</button>
            <button type="button" class="cd-btn" @click="startCreateWizard('clone')">复制新建</button>
            <button
              v-if="canDeleteCurrentProfile"
              type="button"
              class="cd-btn danger-outline"
              :disabled="saving"
              @click="handleDeleteProfile"
            >
              删除此配置档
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
                空白模板
              </button>
              <button
                type="button"
                class="tpl-btn"
                :class="{ active: createTemplate === 'clone' }"
                @click="startCreateWizard('clone')"
              >
                复制当前集群
              </button>
            </div>
            <button type="button" class="cd-btn" @click="exitCreateMode">返回已有配置档</button>
          </template>

          <button type="button" class="cd-close-x" @click="handleClose" aria-label="关闭配置抽屉" title="关闭配置抽屉 (Esc)">✕</button>
        </div>
      </header>

      <!-- Section Sub-tabs -->
      <div class="cd-tabs">
        <button
          type="button"
          class="cd-tab"
          :class="{ active: activeSection === 'basic' }"
          @click="activeSection = 'basic'"
        >
          1. 集群基础与外部工具 ({{ externalToolsDraft.length }})
        </button>
        <button
          type="button"
          class="cd-tab"
          :class="{ active: activeSection === 'nodes' }"
          @click="activeSection = 'nodes'"
        >
          2. 受控节点清单 ({{ nodesDraft.length }})
        </button>
        <button
          type="button"
          class="cd-tab"
          :class="{ active: activeSection === 'presets' }"
          @click="activeSection = 'presets'"
        >
          3. 预设装配方案 ({{ presetsDraft.length }})
        </button>
        <button
          type="button"
          class="cd-tab"
          :class="{ active: activeSection === 'metrics' }"
          @click="activeSection = 'metrics'"
        >
          4. 定量评估指标规则 ({{ metricRulesDraft.length }})
        </button>
      </div>

      <div v-if="loading" class="cd-loading">正在读取集群配置详情...</div>

      <!-- Drawer Body -->
      <div v-else class="cd-body">
        <!-- Tab 1: Basic Profile Metadata & External Tools -->
        <div v-if="activeSection === 'basic'" class="cd-pane">
          <div class="section-card">
            <h3>集群配置档基础信息</h3>
            <div class="grid-2">
              <div class="field-row">
                <label>配置档唯一标识 (ID，仅限字母/数字/下划线/短横线)</label>
                <input
                  v-model.trim="profileDraft.id"
                  :readonly="!isCreateMode"
                  :class="{ readonly: !isCreateMode }"
                  placeholder="例如 custom-uav-swarm-4node"
                />
              </div>
              <div class="field-row">
                <label>集群显示名称</label>
                <input v-model.trim="profileDraft.name" placeholder="例如 某型空地无人集群 (4节点)" />
              </div>
            </div>
            <div class="grid-2">
              <div class="field-row">
                <label>测试脚本目录 (相对仓库根目录)</label>
                <input
                  v-model.trim="profileDraft.testcase_dir"
                  :placeholder="'configs/profiles/' + (profileDraft.id || 'my-swarm') + '/testcases'"
                />
              </div>
              <div class="field-row">
                <label>配置档简介说明</label>
                <input v-model.trim="profileDraft.description" placeholder="简要描述节点构成、宿主形态与测试范围" />
              </div>
            </div>
          </div>

          <div class="section-card">
            <div class="card-bar">
              <div>
                <h3>外部联动桌面工具 (external_tools)</h3>
                <p class="hint">配置后将在顶栏动态渲染工具启动按钮；配置触发关键字后可在运行匹配脚本时自动拉起。</p>
              </div>
              <button type="button" class="cd-btn small" @click="addExternalTool">+ 添加外部工具</button>
            </div>

            <div v-if="externalToolsDraft.length === 0" class="empty-hint">
              当前集群未配置外部联动视窗工具（顶栏将不展示额外视窗按钮）。
            </div>

            <div v-for="(tool, idx) in externalToolsDraft" :key="idx" class="sub-item-box">
              <div class="sub-item-hdr">
                <strong>工具 #{{ idx + 1 }} · {{ tool.label || tool.id || '未命名工具' }}</strong>
                <button type="button" class="link-del" @click="externalToolsDraft.splice(idx, 1)">移除</button>
              </div>
              <div class="grid-3">
                <div class="field-row">
                  <label>工具 ID</label>
                  <input v-model.trim="tool.id" placeholder="例如 telemetry-viewer" />
                </div>
                <div class="field-row">
                  <label>顶栏按钮名称</label>
                  <input v-model.trim="tool.label" placeholder="例如 态势监控视窗" />
                </div>
                <div class="field-row">
                  <label>DSL 自动拉起关键字 (可选)</label>
                  <input v-model.trim="tool.auto_open_keyword" placeholder="留空则仅手动点击拉起" />
                </div>
              </div>
              <div class="grid-3">
                <div class="field-row">
                  <label>工作目录 (cwd)</label>
                  <input v-model.trim="tool.cwd" placeholder="/path/to/tool/workdir" />
                </div>
                <div class="field-row">
                  <label>可执行程序 (command)</label>
                  <input v-model.trim="tool.command" placeholder="python3 或 node" />
                </div>
                <div class="field-row">
                  <label>启动参数列表 (逗号分隔)</label>
                  <input v-model="tool.argsText" placeholder="scripts/launch.js, --live" />
                </div>
              </div>
            </div>
          </div>
        </div>

        <!-- Tab 2: Managed Nodes Visual CRUD -->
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
                <span class="ns-dot" :style="{ background: nd.lane_color || '#2563EB' }"></span>
                <div class="ns-meta">
                  <strong>{{ nd.name || '未命名节点' }}</strong>
                  <span>{{ nd.slug || 'no-slug' }} · {{ nd.runtime?.mode || 'process' }}</span>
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
                <h3>节点参数编辑：{{ currentNode.name || '新节点' }}</h3>
              </div>
              <div class="bar-btns">
                <button type="button" class="cd-btn small" @click="duplicateCurrentNode">复制节点</button>
                <button
                  type="button"
                  class="cd-btn small"
                  :class="{ active: nodeJsonMode }"
                  @click="toggleNodeJsonMode"
                >
                  {{ nodeJsonMode ? '切回可视化表单' : '{ } 高级 JSON 编辑' }}
                </button>
              </div>
            </div>

            <div v-if="nodeJsonMode" class="json-editor-wrap">
              <p class="hint">可直接粘贴或修改当前受控节点的完整 JSON 配置（包含插件自定义字段与自定义命令）：</p>
              <textarea v-model="nodeRawJsonText" class="code-area" rows="22" spellcheck="false"></textarea>
              <div class="bar-btns" style="margin-top: 8px">
                <button type="button" class="cd-btn small primary" @click="applyNodeRawJson">校验并应用节点 JSON</button>
              </div>
            </div>

            <template v-else>
              <!-- Basic Node Identity -->
              <div class="section-card compact">
                <h4>基础拓扑与分类属性</h4>
                <div class="grid-3">
                  <div class="field-row">
                    <label>节点中文名称 (name)</label>
                    <input v-model.trim="currentNode.name" placeholder="例如 1号侦察无人机" />
                  </div>
                  <div class="field-row">
                    <label>唯一标识 (slug，字母数字短横线)</label>
                    <input v-model.trim="currentNode.slug" placeholder="例如 uav-recon-1" />
                  </div>
                  <div class="field-row">
                    <label>节点职责描述 (role)</label>
                    <input v-model.trim="currentNode.role" placeholder="例如 广域侦察与航迹上报节点" />
                  </div>
                </div>

                <div class="grid-4">
                  <div class="field-row">
                    <label>业务通信 IP (ip)</label>
                    <input v-model.trim="currentNode.ip" placeholder="127.0.0.1" />
                  </div>
                  <div class="field-row">
                    <label>管理端主机地址 (host_ip)</label>
                    <input v-model.trim="currentNode.host_ip" placeholder="127.0.0.1" />
                  </div>
                  <div class="field-row">
                    <label>角色分类标签 (category_label)</label>
                    <input v-model.trim="currentNode.category_label" placeholder="例如 空中侦察节点" />
                  </div>
                  <div class="field-row">
                    <label>类型编码 (type，可自定义)</label>
                    <input v-model.trim="currentNode.type" list="node-type-presets" placeholder="RPI / VIS / UAV..." />
                    <datalist id="node-type-presets">
                      <option value="RPI" />
                      <option value="VIS" />
                      <option value="SIM" />
                      <option value="UAV" />
                      <option value="UGV" />
                      <option value="USV" />
                      <option value="GCS" />
                    </datalist>
                  </div>
                </div>

                <div class="grid-3">
                  <div class="field-row">
                    <label>泳道与徽标颜色 (lane_color)</label>
                    <div class="color-pair">
                      <input type="color" v-model="currentNodeColorPicker" class="color-swatch" />
                      <input v-model.trim="currentNode.lane_color" placeholder="#2563EB" />
                    </div>
                  </div>
                  <div class="field-row">
                    <label>扩展协议插件库 (plugin_so)</label>
                    <input v-model.trim="currentNode.plugin_so" list="plugin-so-presets" placeholder="留空则仅加载内置驱动" />
                    <datalist id="plugin-so-presets">
                      <option value="" />
                      <option value="libjson_telemetry_ext.so" />
                      <option value="libcrms_protocol_ext.so" />
                      <option value="libsim_replay_ext.so" />
                    </datalist>
                  </div>
                  <div class="field-row">
                    <label>业务资源子树名 (business_subtree)</label>
                    <input v-model.trim="currentNode.business_subtree" placeholder="协同业务状态" />
                  </div>
                </div>
              </div>

              <!-- Host Runtime Mode & Fault Injection Mode -->
              <div class="section-card compact">
                <h4>宿主运行模式 (runtime.mode) 与故障注入载体 (fault_injection)</h4>
                <div class="grid-2">
                  <div class="field-row">
                    <label>宿主实例运行模式</label>
                    <select v-model="currentNode.runtime.mode" @change="onNodeRuntimeModeChange">
                      <option value="process">原生本地进程 (process)</option>
                      <option value="docker">Docker 容器 (docker)</option>
                      <option value="systemd">Systemd 服务单元 (systemd)</option>
                    </select>
                  </div>
                  <div class="field-row">
                    <label>网络故障注入模式 (fault_injection.mode)</label>
                    <select v-model="currentNode.fault_injection.mode">
                      <option value="container">容器独立网卡 (container)</option>
                      <option value="host_nic">宿主机物理/虚拟网卡 (host_nic)</option>
                      <option value="none">仅进程级启停暂停故障 (none)</option>
                    </select>
                  </div>
                </div>

                <!-- Docker Fields -->
                <div v-if="currentNode.runtime.mode === 'docker'" class="grid-2">
                  <div class="field-row">
                    <label>主业务容器名称 (container_name)</label>
                    <input v-model.trim="currentNodeContainerName" placeholder="例如 app-node-1" />
                  </div>
                  <div class="field-row">
                    <label>附属缓存容器 (aux_container，可选)</label>
                    <input v-model.trim="currentNode.runtime.aux_container" placeholder="留空则无附属容器" />
                  </div>
                </div>

                <!-- Systemd Fields -->
                <div v-else-if="currentNode.runtime.mode === 'systemd'" class="grid-2">
                  <div class="field-row">
                    <label>Systemd 服务单元名 (unit_name)</label>
                    <input v-model.trim="currentNode.runtime.unit_name" placeholder="例如 swarm-agent@1.service" />
                  </div>
                </div>

                <!-- Process Fields -->
                <template v-else>
                  <div class="grid-2">
                    <div class="field-row">
                      <label>进程命令行匹配串 (process_match)</label>
                      <input v-model.trim="currentNode.runtime.process_match" placeholder="例如 worker.py --role uav-1" />
                    </div>
                    <div class="field-row">
                      <label>PID 文件路径 (pid_file，可选)</label>
                      <input v-model.trim="currentNode.runtime.pid_file" placeholder="runtime/mock_swarm/uav-1.pid" />
                    </div>
                  </div>
                  <div class="grid-2">
                    <div class="field-row">
                      <label>进程拉起命令 (start_cmd，可选)</label>
                      <input v-model.trim="currentNode.runtime.start_cmd" placeholder="python3 scripts/mock_air_ground_worker.py --role uav-1" />
                    </div>
                    <div class="field-row">
                      <label>工作目录 (workdir)</label>
                      <input v-model.trim="currentNode.runtime.workdir" placeholder="/home/mars/thesis-project/test-system" />
                    </div>
                  </div>
                </template>

                <div v-if="currentNode.fault_injection.mode === 'host_nic'" class="grid-2">
                  <div class="field-row">
                    <label>受控业务网卡名 (net_iface，自动保护 SSH 22 与管理端口 10087)</label>
                    <input v-model.trim="currentNode.fault_injection.net_iface" placeholder="例如 eth1 或 ens33" />
                  </div>
                </div>

                <div v-if="currentNode.plugin_so === 'libjson_telemetry_ext.so'" class="grid-2">
                  <div class="field-row">
                    <label>JSON 遥测状态文件路径 (state_file)</label>
                    <input v-model.trim="currentNode.state_file" placeholder="/home/mars/thesis-project/test-system/runtime/mock_swarm/node.json" />
                  </div>
                  <div class="field-row">
                    <label>本地控制 HTTP 端口 (control_http_port，0 为不使用)</label>
                    <input type="number" v-model.number="currentNode.control_http_port" placeholder="19101" />
                  </div>
                </div>
              </div>

              <!-- Modular Two-Level Subtree Descriptors (if configured) -->
              <div
                v-if="(Array.isArray(currentNode.sut_subtrees) && currentNode.sut_subtrees.length > 0) || (Array.isArray(currentNode.station_subtrees) && currentNode.station_subtrees.length > 0)"
                class="section-card compact"
              >
                <div class="card-bar">
                  <h4>模块化两级资源子树挂载 (sut_subtrees: {{ (currentNode.sut_subtrees || []).length }}, station_subtrees: {{ (currentNode.station_subtrees || []).length }})</h4>
                </div>
                <div class="empty-hint" style="text-align: left; line-height: 1.7">
                  <div v-if="Array.isArray(currentNode.sut_subtrees) && currentNode.sut_subtrees.length > 0">
                    <strong>只读被测软件子树：</strong>
                    <span
                      v-for="(st, sIdx) in currentNode.sut_subtrees"
                      :key="'sut-' + sIdx"
                      style="display: inline-block; margin: 2px 6px 2px 0; padding: 1px 8px; border-radius: 4px; background: rgba(37,99,235,0.09); color: #1d4ed8; font-family: monospace; font-size: 12px"
                    >{{ typeof st === 'string' ? st : (st.ref || st.subtree_id || 'inline') }}</span>
                  </div>
                  <div v-if="Array.isArray(currentNode.station_subtrees) && currentNode.station_subtrees.length > 0">
                    <strong>受控测试站组件子树：</strong>
                    <span
                      v-for="(st, cIdx) in currentNode.station_subtrees"
                      :key="'sta-' + cIdx"
                      style="display: inline-block; margin: 2px 6px 2px 0; padding: 1px 8px; border-radius: 4px; background: rgba(21,128,61,0.09); color: #15803d; font-family: monospace; font-size: 12px"
                    >{{ typeof st === 'string' ? st : (st.ref || st.subtree_id || 'inline') }}</span>
                  </div>
                </div>
              </div>

              <!-- Watched Attributes -->
              <div v-if="!Array.isArray(currentNode.sut_subtrees) || currentNode.sut_subtrees.length === 0 || currentNode.watched_attributes.length > 0" class="section-card compact">
                <div class="card-bar">
                  <h4>监控属性映射 (watched_attributes: {{ currentNode.watched_attributes.length }})</h4>
                  <button type="button" class="cd-btn small" @click="addWatchedAttr">+ 添加属性</button>
                </div>
                <div v-if="currentNode.watched_attributes.length === 0" class="empty-hint">
                  暂未配置扩展业务监控属性（节点仍自动采集主机与进程 CPU / 内存 / 端口状态）。
                </div>
                <div v-else class="mini-table-wrap">
                  <table class="mini-tbl">
                    <thead>
                      <tr>
                        <th>源字段路径 (source_path)</th>
                        <th>资源树属性名 (local_name)</th>
                        <th>数据类型</th>
                        <th>默认值</th>
                        <th></th>
                      </tr>
                    </thead>
                    <tbody>
                      <tr v-for="(wa, aIdx) in currentNode.watched_attributes" :key="aIdx">
                        <td><input v-model.trim="wa.source_path" placeholder="task_active" /></td>
                        <td><input v-model.trim="wa.local_name" placeholder="任务激活" /></td>
                        <td>
                          <select v-model="wa.data_type">
                            <option value="Int">Int</option>
                            <option value="Double">Double</option>
                            <option value="String">String</option>
                            <option value="Bool">Bool</option>
                          </select>
                        </td>
                        <td><input v-model="wa.default_text" placeholder="0" /></td>
                        <td>
                          <button type="button" class="link-del" @click="currentNode.watched_attributes.splice(aIdx, 1)">✕</button>
                        </td>
                      </tr>
                    </tbody>
                  </table>
                </div>
              </div>

              <!-- Watched DataTables -->
              <div v-if="!Array.isArray(currentNode.sut_subtrees) || currentNode.sut_subtrees.length === 0 || currentNode.watched_tables.length > 0" class="section-card compact">
                <div class="card-bar">
                  <h4>监控结构化数据表 (watched_tables: {{ currentNode.watched_tables.length }})</h4>
                  <button type="button" class="cd-btn small" @click="addWatchedTable">+ 添加数据表</button>
                </div>
                <div v-if="currentNode.watched_tables.length === 0" class="empty-hint">
                  暂未配置扩展结构化业务数据表。
                </div>
                <div v-for="(wt, tIdx) in currentNode.watched_tables" :key="tIdx" class="sub-item-box">
                  <div class="sub-item-hdr">
                    <strong>数据表 #{{ tIdx + 1 }} · {{ wt.local_name || '新数据表' }}</strong>
                    <button type="button" class="link-del" @click="currentNode.watched_tables.splice(tIdx, 1)">移除</button>
                  </div>
                  <div class="grid-3">
                    <div class="field-row">
                      <label>源路径 (source_path)</label>
                      <input v-model.trim="wt.source_path" placeholder="command_receipts" />
                    </div>
                    <div class="field-row">
                      <label>资源树表名 (local_name)</label>
                      <input v-model.trim="wt.local_name" placeholder="协同指令回执表" />
                    </div>
                    <div class="field-row">
                      <label>最大缓存行数 (row_limit)</label>
                      <input type="number" min="1" v-model.number="wt.row_limit" />
                    </div>
                  </div>
                  <div class="field-row">
                    <label>列定义（格式 列名:类型 逗号分隔，类型支持 Int / Double / String / Bool）</label>
                    <input v-model="wt.columnsText" placeholder="seq:Int, timestamp_ms:Int, cmd_type:String, status:String" />
                  </div>
                </div>
              </div>
            </template>
          </div>
          <div v-else class="empty-hint" style="padding: 24px">请点击左侧「+ 新增节点」添加受控节点。</div>
        </div>

        <!-- Tab 3: Assembly Presets (Form + JSON Dual Mode) -->
        <div v-else-if="activeSection === 'presets'" class="cd-pane">
          <div class="section-card">
            <div class="card-bar">
              <div>
                <h3>环境预设装配方案 (assembly_presets)</h3>
                <p class="hint">配置后将在「1. 环境与资源装配」顶部动态渲染一键环境重置/角色装配按钮。</p>
              </div>
              <div class="bar-btns">
                <button v-if="!presetsJsonMode" type="button" class="cd-btn small primary" @click="addPreset">+ 新增预设方案</button>
                <button type="button" class="cd-btn small" :class="{ active: presetsJsonMode }" @click="togglePresetsJsonMode">
                  {{ presetsJsonMode ? '切回可视化表单' : '{ } JSON 模式' }}
                </button>
              </div>
            </div>

            <div v-if="presetsJsonMode">
              <textarea v-model="presetsRawJsonText" class="code-area" rows="18" spellcheck="false"></textarea>
              <div class="bar-btns" style="margin-top: 8px">
                <button type="button" class="cd-btn small primary" @click="applyPresetsRawJson">校验并应用预设 JSON</button>
              </div>
            </div>

            <template v-else>
              <div v-if="presetsDraft.length === 0" class="empty-hint">当前集群未定义环境装配预设按钮。</div>
              <div v-for="(pr, pIdx) in presetsDraft" :key="pIdx" class="sub-item-box">
                <div class="sub-item-hdr">
                  <strong>预设方案 #{{ pIdx + 1 }} · {{ pr.label || pr.id }}</strong>
                  <button type="button" class="link-del" @click="presetsDraft.splice(pIdx, 1)">移除</button>
                </div>
                <div class="grid-4">
                  <div class="field-row">
                    <label>预设标识 (id)</label>
                    <input v-model.trim="pr.id" placeholder="STD" />
                  </div>
                  <div class="field-row">
                    <label>按钮文案 (label)</label>
                    <input v-model.trim="pr.label" placeholder="标准编队装配" />
                  </div>
                  <div class="field-row">
                    <label>执行目标节点 (target_node)</label>
                    <input v-model.trim="pr.target_node" placeholder="地面指挥站" />
                  </div>
                  <div class="field-row">
                    <label>超时毫秒 (timeout_ms)</label>
                    <input type="number" min="1000" step="1000" v-model.number="pr.timeout_ms" />
                  </div>
                </div>
                <div class="grid-2">
                  <div class="field-row">
                    <label>调用命令路径 (command_path)</label>
                    <input v-model.trim="pr.command_path" placeholder="/root/地面指挥站/测试站组件/测试输入控制/执行空地集群预设装配" />
                  </div>
                  <div class="field-row">
                    <label>调用参数 JSON (args)</label>
                    <input v-model="pr.argsText" placeholder='{"preset_mode": "STANDARD"}' />
                  </div>
                </div>
                <div class="field-row">
                  <label>方案说明 (description)</label>
                  <input v-model.trim="pr.description" placeholder="说明该预设方案对集群节点角色与缓存的重置行为" />
                </div>
              </div>
            </template>
          </div>
        </div>

        <!-- Tab 4: Metric Rules (Form + JSON Dual Mode) -->
        <div v-else-if="activeSection === 'metrics'" class="cd-pane">
          <div class="section-card">
            <div class="card-bar">
              <div>
                <h3>定量评估指标计算规则 (metric_rules)</h3>
                <p class="hint">配置测试运行结束时由中心节点自动配对解算的二维空间定位误差（RMSE/MAE/Max）或故障恢复时延指标。</p>
              </div>
              <div class="bar-btns">
                <button v-if="!metricsJsonMode" type="button" class="cd-btn small" @click="addSpatialMetricRule">+ 二维跟踪误差规则</button>
                <button v-if="!metricsJsonMode" type="button" class="cd-btn small" @click="addFaultLatencyRule">+ 故障恢复耗时规则</button>
                <button type="button" class="cd-btn small" :class="{ active: metricsJsonMode }" @click="toggleMetricsJsonMode">
                  {{ metricsJsonMode ? '切回可视化表单' : '{ } JSON 模式' }}
                </button>
              </div>
            </div>

            <div v-if="metricsJsonMode">
              <textarea v-model="metricsRawJsonText" class="code-area" rows="18" spellcheck="false"></textarea>
              <div class="bar-btns" style="margin-top: 8px">
                <button type="button" class="cd-btn small primary" @click="applyMetricsRawJson">校验并应用指标规则 JSON</button>
              </div>
            </div>

            <template v-else>
              <div v-if="metricRulesDraft.length === 0" class="empty-hint">
                当前集群未配置派生定量评估指标规则（仍正常执行步骤时序判定与采样曲线绘制）。
              </div>
              <div v-for="(mr, mIdx) in metricRulesDraft" :key="mIdx" class="sub-item-box">
                <div class="sub-item-hdr">
                  <strong>规则 #{{ mIdx + 1 }} · 类型: {{ mr.type }}</strong>
                  <button type="button" class="link-del" @click="metricRulesDraft.splice(mIdx, 1)">移除</button>
                </div>

                <template v-if="mr.type === 'spatial_error_2d'">
                  <div class="grid-3">
                    <div class="field-row">
                      <label>指标前缀 (name_prefix)</label>
                      <input v-model.trim="mr.name_prefix" placeholder="协同跟踪" />
                    </div>
                    <div class="field-row">
                      <label>派生误差曲线路径 (derived_sample_path)</label>
                      <input v-model.trim="mr.derived_sample_path" placeholder="/root/中心评估指标/协同跟踪定位误差m" />
                    </div>
                    <div class="field-row">
                      <label>达标阈值 (threshold, 单位 {{ mr.unit || 'm' }})</label>
                      <input type="number" step="0.5" v-model.number="mr.threshold" />
                    </div>
                  </div>
                  <div class="grid-2">
                    <div class="field-row">
                      <label>参考基准 X 路径 (truth_x_path)</label>
                      <input v-model.trim="mr.truth_x_path" placeholder="/root/地面指挥站/被测软件/业务功能服务/目标东向基准m" />
                    </div>
                    <div class="field-row">
                      <label>参考基准 Y 路径 (truth_y_path)</label>
                      <input v-model.trim="mr.truth_y_path" placeholder="/root/地面指挥站/被测软件/业务功能服务/目标北向基准m" />
                    </div>
                  </div>
                  <div class="grid-3">
                    <div class="field-row">
                      <label>待评节点名 (candidate_sources[0].node)</label>
                      <input v-model.trim="mr.primary_node" placeholder="侦察无人车" />
                    </div>
                    <div class="field-row">
                      <label>待评节点 X 路径</label>
                      <input v-model.trim="mr.primary_x_path" placeholder="/root/侦察无人车/被测软件/业务功能服务/当前东向坐标m" />
                    </div>
                    <div class="field-row">
                      <label>待评节点 Y 路径</label>
                      <input v-model.trim="mr.primary_y_path" placeholder="/root/侦察无人车/被测软件/业务功能服务/当前北向坐标m" />
                    </div>
                  </div>
                </template>

                <template v-else-if="mr.type === 'fault_recovery_latency'">
                  <div class="grid-3">
                    <div class="field-row">
                      <label>故障检出属性后缀 (detect_attr_suffix)</label>
                      <input v-model.trim="mr.detect_attr_suffix" placeholder="协同接管激活" />
                    </div>
                    <div class="field-row">
                      <label>恢复完成属性后缀 (recovery_attr_suffix)</label>
                      <input v-model.trim="mr.recovery_attr_suffix" placeholder="协同接管激活" />
                    </div>
                    <div class="field-row">
                      <label>恢复耗时指标名称 (recovery_metric_name)</label>
                      <input v-model.trim="mr.recovery_metric_name" placeholder="自主接管恢复耗时" />
                    </div>
                  </div>
                </template>

                <template v-else>
                  <div class="field-row">
                    <label>高级规则 JSON（{{ mr.type }}）</label>
                    <textarea v-model="mr.rawJsonText" class="code-area" rows="5" spellcheck="false"></textarea>
                  </div>
                </template>
              </div>
            </template>
          </div>
        </div>
      </div>

      <!-- Validation Error & Footer -->
      <div v-if="errorBanner" class="cd-error-bar">{{ errorBanner }}</div>

      <footer class="cd-footer">
        <label v-if="isCreateMode || editingProfileId !== store.activeProfileId" class="activate-chk">
          <input type="checkbox" v-model="activateAfterSave" :disabled="Boolean(store.activeRun.running)" />
          <span>保存后立即切换激活该被测集群工作区</span>
        </label>
        <span v-else class="hot-reload-note">当前正在编辑激活配置档，保存后中心控制端将自动热重载资源配置树。</span>

        <div class="footer-btns">
          <button type="button" class="cd-btn" @click="handleClose">取消</button>
          <button type="button" class="cd-btn primary" :disabled="saving" @click="handleSaveAll">
            {{ saving ? '保存中...' : '保存集群配置并落盘' }}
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

useDismissibleLayer(() => store.clusterConfigDrawerOpen, {
  onClose: () => handleClose(),
  initialFocus: () => drawerEl.value
})

const loading = ref(false)
const saving = ref(false)
const errorBanner = ref('')
const isCreateMode = ref(false)
const createTemplate = ref<'blank' | 'clone'>('blank')
const editingProfileId = ref('')
const activeSection = ref<'basic' | 'nodes' | 'presets' | 'metrics'>('basic')
const activateAfterSave = ref(true)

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

const presetsDraft = ref<Record<string, any>[]>([])
const presetsJsonMode = ref(false)
const presetsRawJsonText = ref('[]')

const metricRulesDraft = ref<Record<string, any>[]>([])
const metricsJsonMode = ref(false)
const metricsRawJsonText = ref('[]')

const currentNode = computed<Record<string, any> | null>(() => {
  if (selectedNodeIdx.value < 0 || selectedNodeIdx.value >= nodesDraft.value.length) return null
  return nodesDraft.value[selectedNodeIdx.value]
})

const currentNodeColorPicker = computed({
  get() {
    const c = currentNode.value?.lane_color || '#2563EB'
    return /^#[0-9a-fA-F]{6}$/.test(c) ? c : '#2563EB'
  },
  set(val: string) {
    if (currentNode.value) currentNode.value.lane_color = val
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
    workdir: rt.workdir || '/home/mars/thesis-project/test-system'
  }
  const fi = copy.fault_injection && typeof copy.fault_injection === 'object' ? copy.fault_injection : {}
  const defaultFaultMode = mode === 'docker' ? 'container' : (copy.fault_target_nic ? 'host_nic' : 'none')
  copy.fault_injection = {
    mode: fi.mode || copy.fault_mode || defaultFaultMode,
    net_iface: fi.net_iface || copy.fault_target_nic || ''
  }
  copy.name = copy.name || ''
  copy.slug = copy.slug || ''
  copy.ip = copy.ip || '127.0.0.1'
  copy.host_ip = copy.host_ip || '127.0.0.1'
  copy.type = copy.type || 'RPI'
  copy.category_label = copy.category_label || '受控执行节点'
  copy.lane_color = copy.lane_color || '#2563EB'
  copy.role = copy.role || ''
  copy.plugin_so = copy.plugin_so || ''
  copy.business_subtree = copy.business_subtree || '协同业务状态'
  copy.state_file = copy.state_file || ''
  copy.control_http_port = Number(copy.control_http_port || 0)

  const rawAttrs = Array.isArray(copy.watched_attributes) ? copy.watched_attributes : []
  copy.watched_attributes = rawAttrs.map((a: any) => ({
    source_path: a?.source_path || '',
    local_name: a?.local_name || '',
    data_type: a?.data_type || 'String',
    default_text: a?.default_value !== undefined ? String(a.default_value) : ''
  }))

  const rawTables = Array.isArray(copy.watched_tables) ? copy.watched_tables : []
  copy.watched_tables = rawTables.map((t: any) => {
    const cols = Array.isArray(t?.columns) ? t.columns : []
    const colsText = cols
      .map((c: any) => (Array.isArray(c) ? `${c[0]}:${c[1] || 'String'}` : `${c?.name || ''}:${c?.type || 'String'}`))
      .filter((s: string) => !s.startsWith(':'))
      .join(', ')
    return {
      source_path: t?.source_path || '',
      local_name: t?.local_name || '',
      row_limit: Number(t?.row_limit || 40),
      columnsText: colsText
    }
  })
  return copy
}

function serializeDraftNode(draft: Record<string, any>): Record<string, any> {
  const out = JSON.parse(JSON.stringify(draft))
  if (out.runtime?.mode === 'docker') {
    const cname = (out.runtime.container_name || out.runtime.container || '').trim()
    out.runtime = {
      mode: 'docker',
      container: cname,
      container_name: cname,
      ...(out.runtime.aux_container ? { aux_container: out.runtime.aux_container.trim() } : {})
    }
  } else if (out.runtime?.mode === 'systemd') {
    out.runtime = {
      mode: 'systemd',
      unit_name: (out.runtime.unit_name || '').trim()
    }
  } else {
    out.runtime = {
      mode: 'process',
      process_match: (out.runtime?.process_match || '').trim(),
      pid_file: (out.runtime?.pid_file || '').trim(),
      start_cmd: (out.runtime?.start_cmd || '').trim(),
      workdir: (out.runtime?.workdir || '/home/mars/thesis-project/test-system').trim()
    }
  }

  out.fault_mode = out.fault_injection?.mode || 'none'
  out.fault_target_nic = out.fault_injection?.mode === 'host_nic' ? (out.fault_injection?.net_iface || '').trim() : ''

  const mappedAttrs = (Array.isArray(draft.watched_attributes) ? draft.watched_attributes : [])
    .filter((a: any) => a.local_name || a.source_path)
    .map((a: any) => ({
      source_path: (a.source_path || a.local_name).trim(),
      local_name: (a.local_name || a.source_path).trim(),
      data_type: a.data_type || 'String',
      default_value: parseLiteral(a.default_text, a.data_type || 'String')
    }))
  if (mappedAttrs.length > 0 || !Array.isArray(out.sut_subtrees)) {
    out.watched_attributes = mappedAttrs
  } else {
    delete out.watched_attributes
  }

  const mappedTables = (Array.isArray(draft.watched_tables) ? draft.watched_tables : [])
    .filter((t: any) => t.local_name || t.source_path)
    .map((t: any) => {
      const columns = String(t.columnsText || '')
        .split(',')
        .map(s => s.trim())
        .filter(Boolean)
        .map(pair => {
          const [cn, ct] = pair.split(':').map(x => x.trim())
          return [cn, ct || 'String']
        })
        .filter(pair => Boolean(pair[0]))
      return {
        source_path: (t.source_path || t.local_name).trim(),
        local_name: (t.local_name || t.source_path).trim(),
        row_limit: Math.max(1, Number(t.row_limit || 40)),
        columns: columns.length > 0 ? columns : [['seq', 'Int'], ['detail', 'String']]
      }
    })
  if (mappedTables.length > 0 || !Array.isArray(out.sut_subtrees)) {
    out.watched_tables = mappedTables
  } else {
    delete out.watched_tables
  }
  return out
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

  externalToolsDraft.value = (Array.isArray(prof.external_tools) ? prof.external_tools : []).map((t: any) => ({
    id: t?.id || '',
    label: t?.label || '',
    cwd: t?.cwd || '',
    command: t?.command || '',
    argsText: Array.isArray(t?.args) ? t.args.join(', ') : '',
    auto_open_keyword: t?.auto_open_keyword || ''
  }))

  clusterHeaderExtra.value = {
    center: cluster.center || { host: '127.0.0.1', http_port: 10088, ws_port: 10089, tcp_mgmt_port: 10087 },
    fault_clear_action: cluster.fault_clear_action || { relative_command_path: '测试站组件/网络链路控制/清除全部故障' }
  }

  nodesDraft.value = nodes.map(n => normalizeNodeToDraft(n))
  selectedNodeIdx.value = nodesDraft.value.length > 0 ? 0 : -1
  nodeJsonMode.value = false

  const rawPresets = Array.isArray(cluster.assembly_presets) ? cluster.assembly_presets : []
  presetsDraft.value = rawPresets.map((p: any) => ({
    ...p,
    timeout_ms: Number(p?.timeout_ms || 30000),
    argsText: JSON.stringify(p?.args || {})
  }))
  presetsJsonMode.value = false

  const rawMetrics = Array.isArray(cluster.metric_rules) ? cluster.metric_rules : []
  metricRulesDraft.value = rawMetrics.map((m: any) => hydrateMetricRule(m))
  metricsJsonMode.value = false
}

function hydrateMetricRule(m: Record<string, any>): Record<string, any> {
  if (m?.type === 'spatial_error_2d') {
    const cs0 = Array.isArray(m.candidate_sources) && m.candidate_sources[0] ? m.candidate_sources[0] : {}
    return {
      ...JSON.parse(JSON.stringify(m)),
      primary_node: cs0.node || '',
      primary_x_path: cs0.x_path || '',
      primary_y_path: cs0.y_path || ''
    }
  }
  if (m?.type === 'fault_recovery_latency') {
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
      const pNode = (copy.primary_node || '').trim()
      const px = (copy.primary_x_path || '').trim()
      const py = (copy.primary_y_path || '').trim()
      delete copy.primary_node
      delete copy.primary_x_path
      delete copy.primary_y_path
      if (pNode && px && py) {
        const rest = Array.isArray(copy.candidate_sources) ? copy.candidate_sources.slice(1) : []
        copy.candidate_sources = [{ node: pNode, x_path: px, y_path: py }, ...rest]
      }
      const pfx = copy.name_prefix || '协同跟踪'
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
      copy.fault_action_patterns = Array.isArray(copy.fault_action_patterns) && copy.fault_action_patterns.length > 0
        ? copy.fault_action_patterns
        : ['/测试站组件/网络链路控制/暂停业务进程', '/测试站组件/网络链路控制/注入']
      copy.detect_metric_name = copy.detect_metric_name || '故障检出耗时'
      copy.recovery_metric_name = copy.recovery_metric_name || '故障恢复耗时'
      copy.unit = copy.unit || 'ms'
      return copy
    }
    return JSON.parse(mr.rawJsonText || '{}')
  })
}

async function loadTargetProfile(profileId: string) {
  if (!profileId) return
  loading.value = true
  errorBanner.value = ''
  try {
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
  } else {
    profileDraft.value = {
      id: 'custom-swarm-2node',
      name: '自定义分布式被测软件簇',
      description: '基于可视化向导新建的分布式受控节点测试工作区',
      cluster_config: '',
      nodes_dir: '',
      testcase_dir: ''
    }
    externalToolsDraft.value = []
    nodesDraft.value = [
      normalizeNodeToDraft({
        name: '指控中心节点',
        slug: 'coord-1',
        ip: '127.0.0.1',
        host_ip: '127.0.0.1',
        type: 'VIS',
        category_label: '指控协调节点',
        lane_color: '#15803D',
        role: '任务下发与态势汇聚节点',
        runtime: { mode: 'process', workdir: '/home/mars/thesis-project/test-system' }
      }),
      normalizeNodeToDraft({
        name: '1号无人执行节点',
        slug: 'agent-1',
        ip: '127.0.0.1',
        host_ip: '127.0.0.1',
        type: 'RPI',
        category_label: '边缘执行节点',
        lane_color: '#2563EB',
        role: '协同任务执行与遥测上报节点',
        runtime: { mode: 'process', workdir: '/home/mars/thesis-project/test-system' }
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
  if (nodeJsonMode.value && currentNode.value) {
    if (!applyNodeRawJson()) return
  }
  selectedNodeIdx.value = idx
  nodeJsonMode.value = false
}

function addNewNode() {
  const idx = nodesDraft.value.length + 1
  nodesDraft.value.push(
    normalizeNodeToDraft({
      name: `新增受控节点${idx}`,
      slug: `node-${idx}`,
      ip: '127.0.0.1',
      host_ip: '127.0.0.1',
      type: 'RPI',
      category_label: '边缘执行节点',
      lane_color: '#2563EB',
      role: '受控业务节点',
      runtime: { mode: 'process', workdir: '/home/mars/thesis-project/test-system' }
    })
  )
  selectedNodeIdx.value = nodesDraft.value.length - 1
  nodeJsonMode.value = false
}

function duplicateCurrentNode() {
  if (!currentNode.value) return
  const clone = JSON.parse(JSON.stringify(currentNode.value))
  clone.name = `${clone.name}_副本`
  clone.slug = `${clone.slug}-copy`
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

function addWatchedTable() {
  if (!currentNode.value) return
  currentNode.value.watched_tables.push({
    source_path: '',
    local_name: '',
    row_limit: 40,
    columnsText: 'seq:Int, timestamp_ms:Int, status:String, detail:String'
  })
}

function toggleNodeJsonMode() {
  if (!currentNode.value) return
  if (!nodeJsonMode.value) {
    nodeRawJsonText.value = JSON.stringify(serializeDraftNode(currentNode.value), null, 2)
    nodeJsonMode.value = true
  } else {
    applyNodeRawJson()
  }
}

function applyNodeRawJson(): boolean {
  try {
    const parsed = JSON.parse(nodeRawJsonText.value)
    if (!parsed || typeof parsed !== 'object' || Array.isArray(parsed)) {
      throw new Error('节点配置须为 JSON 对象')
    }
    nodesDraft.value[selectedNodeIdx.value] = normalizeNodeToDraft(parsed)
    nodeJsonMode.value = false
    errorBanner.value = ''
    return true
  } catch (e: any) {
    errorBanner.value = `节点高级 JSON 解析失败: ${e.message}`
    return false
  }
}

function addExternalTool() {
  externalToolsDraft.value.push({
    id: `tool-${externalToolsDraft.value.length + 1}`,
    label: '外部监控视窗',
    cwd: '/home/mars/thesis-project/test-system',
    command: 'python3',
    argsText: '',
    auto_open_keyword: ''
  })
}

function addPreset() {
  const firstNode = nodesDraft.value[0]?.name || '目标节点'
  presetsDraft.value.push({
    id: `P${presetsDraft.value.length + 1}`,
    label: `装配方案 ${presetsDraft.value.length + 1}`,
    target_node: firstNode,
    command_path: `/root/${firstNode}/测试站组件/测试输入控制/执行预设装配`,
    argsText: '{}',
    timeout_ms: 30000,
    description: ''
  })
}

function togglePresetsJsonMode() {
  if (!presetsJsonMode.value) {
    const arr = presetsDraft.value.map(p => {
      let argsObj = {}
      try { argsObj = JSON.parse(p.argsText || '{}') } catch {}
      const copy: Record<string, any> = { ...p, args: argsObj }
      delete copy.argsText
      return copy
    })
    presetsRawJsonText.value = JSON.stringify(arr, null, 2)
    presetsJsonMode.value = true
  } else {
    applyPresetsRawJson()
  }
}

function applyPresetsRawJson(): boolean {
  try {
    const parsed = JSON.parse(presetsRawJsonText.value)
    if (!Array.isArray(parsed)) throw new Error('assembly_presets 必须为 JSON 数组')
    presetsDraft.value = parsed.map((p: any) => ({
      ...p,
      timeout_ms: Number(p?.timeout_ms || 30000),
      argsText: JSON.stringify(p?.args || {})
    }))
    presetsJsonMode.value = false
    errorBanner.value = ''
    return true
  } catch (e: any) {
    errorBanner.value = `预设装配 JSON 校验失败: ${e.message}`
    return false
  }
}

function addSpatialMetricRule() {
  const refNode = nodesDraft.value[0]?.name || '指挥节点'
  const candNode = nodesDraft.value[1]?.name || refNode
  metricRulesDraft.value.push(
    hydrateMetricRule({
      type: 'spatial_error_2d',
      name_prefix: '协同跟踪',
      derived_sample_path: '/root/中心评估指标/协同跟踪定位误差m',
      truth_x_path: `/root/${refNode}/被测软件/业务功能服务/目标东向基准m`,
      truth_y_path: `/root/${refNode}/被测软件/业务功能服务/目标北向基准m`,
      candidate_sources: [
        {
          node: candNode,
          x_path: `/root/${candNode}/被测软件/业务功能服务/当前东向坐标m`,
          y_path: `/root/${candNode}/被测软件/业务功能服务/当前北向坐标m`
        }
      ],
      threshold: 20.0,
      unit: 'm'
    })
  )
}

function addFaultLatencyRule() {
  metricRulesDraft.value.push(
    hydrateMetricRule({
      type: 'fault_recovery_latency',
      fault_action_patterns: ['/测试站组件/网络链路控制/暂停业务进程', '/测试站组件/网络链路控制/注入'],
      detect_attr_suffix: '协同接管激活',
      detect_metric_name: '故障检出耗时',
      recovery_attr_suffix: '协同接管激活',
      recovery_metric_name: '自主接管恢复耗时',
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
    if (!Array.isArray(parsed)) throw new Error('metric_rules 必须为 JSON 数组')
    metricRulesDraft.value = parsed.map((m: any) => hydrateMetricRule(m))
    metricsJsonMode.value = false
    errorBanner.value = ''
    return true
  } catch (e: any) {
    errorBanner.value = `评估指标规则 JSON 校验失败: ${e.message}`
    return false
  }
}

async function handleSaveAll() {
  errorBanner.value = ''
  if (nodeJsonMode.value && !applyNodeRawJson()) return
  if (presetsJsonMode.value && !applyPresetsRawJson()) return
  if (metricsJsonMode.value && !applyMetricsRawJson()) return

  const pid = profileDraft.value.id.trim()
  if (!pid || !/^[A-Za-z0-9_-]+$/.test(pid)) {
    errorBanner.value = '配置档唯一标识 ID 不能为空，且仅允许包含字母、数字、下划线或短横线'
    activeSection.value = 'basic'
    return
  }
  if (!profileDraft.value.name.trim()) {
    errorBanner.value = '集群显示名称不能为空'
    activeSection.value = 'basic'
    return
  }
  if (nodesDraft.value.length === 0) {
    errorBanner.value = '请至少配置 1 个受控节点'
    activeSection.value = 'nodes'
    return
  }

  for (const nd of nodesDraft.value) {
    if (!nd.name?.trim() || !nd.slug?.trim() || !/^[A-Za-z0-9_-]+$/.test(nd.slug.trim())) {
      errorBanner.value = `节点「${nd.name || nd.slug || '未命名'}」缺少名称或 slug 包含非法字符`
      activeSection.value = 'nodes'
      return
    }
  }

  let serializedPresets: Record<string, any>[] = []
  try {
    serializedPresets = presetsDraft.value.map((p) => {
      const parsedArgs = JSON.parse(p.argsText || '{}')
      const out: Record<string, any> = { ...p, args: parsedArgs }
      delete out.argsText
      return out
    })
  } catch (e: any) {
    errorBanner.value = `预设装配方案参数 JSON 格式错误: ${e.message}`
    activeSection.value = 'presets'
    return
  }

  let serializedMetrics: Record<string, any>[] = []
  try {
    serializedMetrics = serializeMetricRules()
  } catch (e: any) {
    errorBanner.value = `评估指标规则 JSON 格式错误: ${e.message}`
    activeSection.value = 'metrics'
    return
  }

  const effClusterCfg = profileDraft.value.cluster_config.trim() || `configs/profiles/${pid}/cluster_nodes.json`
  const effNodesDir = profileDraft.value.nodes_dir.trim() || `configs/profiles/${pid}/nodes`
  const effTcDir = profileDraft.value.testcase_dir.trim() || `configs/profiles/${pid}/testcases`

  const serializedTools = externalToolsDraft.value
    .filter(t => t.id.trim() && t.command.trim())
    .map(t => ({
      id: t.id.trim(),
      label: t.label.trim() || t.id.trim(),
      cwd: t.cwd.trim(),
      command: t.command.trim(),
      args: t.argsText
        .split(',')
        .map(s => s.trim())
        .filter(Boolean),
      ...(t.auto_open_keyword.trim() ? { auto_open_keyword: t.auto_open_keyword.trim() } : {})
    }))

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
    nodes: nodesDraft.value.map(n => serializeDraftNode(n))
  }

  saving.value = true
  try {
    await api.saveProfile(store.centerHost, payload)
    await store.loadProfiles()

    if (pid === store.activeProfileId) {
      await Promise.all([
        store.loadClusterConfig(),
        store.refreshClusterStatus(),
        store.loadTestcaseList()
      ])
    } else if ((isCreateMode.value || editingProfileId.value !== store.activeProfileId) && activateAfterSave.value && !store.activeRun.running) {
      await store.switchProfile(pid)
    }

    pushToast({
      title: `集群配置档「${profileDraft.value.name.trim()}」已落盘生效`,
      detail: pid === store.activeProfileId ? '已完成中心节点配置树与界面热重载。' : `配置档 ID: ${pid}`,
      tone: 'success'
    })
    isCreateMode.value = false
    editingProfileId.value = pid
    store.closeClusterConfigDrawer()
  } catch (err: any) {
    errorBanner.value = err?.message || String(err)
  } finally {
    saving.value = false
  }
}

async function handleDeleteProfile() {
  const pid = editingProfileId.value
  if (!pid) return
  const ok = await requestConfirm({
    title: `确认删除配置档「${profileDraft.value.name || pid}」？`,
    message: `将从 configs/profiles.json 移除配置档 ${pid}。`,
    tone: 'danger',
    confirmText: '确认删除'
  })
  if (!ok) return

  saving.value = true
  try {
    await api.deleteProfile(store.centerHost, pid, false)
    await store.loadProfiles()
    pushToast({
      title: `已删除配置档 ${pid}`,
      tone: 'info'
    })
    editingProfileId.value = store.activeProfileId
    await loadTargetProfile(store.activeProfileId)
  } catch (err: any) {
    errorBanner.value = err?.message || String(err)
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
  background: rgba(15, 23, 42, 0.38);
  backdrop-filter: blur(2px);
  z-index: var(--z-cluster-drawer, 600);
  display: flex;
  justify-content: flex-end;
}

.cluster-drawer {
  width: min(1120px, 94vw);
  height: 100vh;
  background: #F8FAFC;
  border-left: 1px solid #CBD5E1;
  box-shadow: -12px 0 36px rgba(15, 23, 42, 0.16);
  display: flex;
  flex-direction: column;
  overflow: hidden;
}

.cd-header {
  background: #FFFFFF;
  padding: 12px 18px;
  border-bottom: 1px solid #E2E8F0;
  display: flex;
  align-items: center;
  justify-content: space-between;
  flex-wrap: wrap;
  gap: 10px 14px;
  flex-shrink: 0;
}

.cd-title-area h2 {
  margin: 0;
  font-size: 16px;
  font-weight: 700;
  color: #0F172A;
}

.cd-subtitle {
  font-size: 12px;
  color: #64748B;
}

.cd-hdr-actions {
  display: flex;
  align-items: center;
  flex-wrap: wrap;
  gap: 8px;
  flex-shrink: 0;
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

.tpl-seg {
  display: inline-flex;
  background: #F1F5F9;
  padding: 2px;
  border-radius: 6px;
  border: 1px solid #CBD5E1;
}

.tpl-btn {
  padding: 4px 10px;
  border: none;
  background: transparent;
  font-size: 12px;
  font-weight: 600;
  color: #475569;
  border-radius: 4px;
  cursor: pointer;
}

.tpl-btn.active {
  background: #FFFFFF;
  color: #1D4ED8;
  box-shadow: 0 1px 2px rgba(0, 0, 0, 0.06);
}

.cd-close-x {
  width: 30px;
  height: 30px;
  border: 1px solid #E2E8F0;
  background: #F8FAFC;
  border-radius: 6px;
  cursor: pointer;
  font-size: 14px;
  color: #475569;
}

.cd-close-x:hover {
  background: #FEE2E2;
  color: #DC2626;
  border-color: #FECACA;
}

.cd-tabs {
  display: flex;
  gap: 4px;
  padding: 8px 18px 0;
  background: #FFFFFF;
  border-bottom: 1px solid #E2E8F0;
  overflow-x: auto;
  white-space: nowrap;
  flex-shrink: 0;
}

.cd-tab {
  padding: 8px 14px;
  border: 1px solid transparent;
  border-bottom: 2px solid transparent;
  background: transparent;
  font-size: 12.5px;
  font-weight: 600;
  color: #475569;
  cursor: pointer;
}

.cd-tab:hover {
  color: #0F172A;
}

.cd-tab.active {
  color: #1D4ED8;
  border-bottom-color: #1D4ED8;
  background: #EFF6FF;
  border-radius: 6px 6px 0 0;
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
  gap: 14px;
}

.nodes-split-pane {
  flex-direction: row;
  align-items: flex-start;
  min-height: 100%;
}

.nodes-sidebar {
  width: 235px;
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
}

.ns-list {
  display: flex;
  flex-direction: column;
  max-height: calc(100vh - 230px);
  overflow-y: auto;
  padding: 6px;
  gap: 4px;
}

.ns-item {
  display: flex;
  align-items: center;
  gap: 8px;
  padding: 8px 10px;
  border-radius: 6px;
  border: 1px solid transparent;
  cursor: pointer;
}

.ns-item:hover {
  background: #F1F5F9;
}

.ns-item.active {
  background: #EFF6FF;
  border-color: #93C5FD;
}

.ns-dot {
  width: 9px;
  height: 9px;
  border-radius: 50%;
  flex-shrink: 0;
}

.ns-meta {
  flex: 1;
  min-width: 0;
  display: flex;
  flex-direction: column;
}

.ns-meta strong {
  font-size: 12.5px;
  color: #0F172A;
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: nowrap;
}

.ns-meta span {
  font-size: 11px;
  color: #64748B;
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
  font-weight: 700;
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
}

.hint {
  margin: 2px 0 0;
  font-size: 11.5px;
  color: #64748B;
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
}

.field-row label {
  font-size: 11.5px;
  font-weight: 600;
  color: #475569;
}

.field-row input,
.field-row select,
.code-area {
  padding: 6px 9px;
  border: 1px solid #CBD5E1;
  border-radius: 6px;
  font-size: 12.5px;
  color: #0F172A;
  background: #FFFFFF;
}

.field-row input.readonly {
  background: #F1F5F9;
  color: #64748B;
}

.color-pair {
  display: flex;
  align-items: center;
  gap: 6px;
}

.color-swatch {
  width: 34px;
  height: 30px;
  padding: 2px !important;
  cursor: pointer;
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
  padding: 10px 12px;
  display: flex;
  flex-direction: column;
  gap: 8px;
}

.sub-item-hdr {
  display: flex;
  align-items: center;
  justify-content: space-between;
  font-size: 12px;
  color: #1E293B;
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
  padding: 10px;
  background: #F8FAFC;
  border: 1px dashed #CBD5E1;
  border-radius: 6px;
}

.link-del {
  border: none;
  background: transparent;
  color: #DC2626;
  font-size: 12px;
  font-weight: 600;
  cursor: pointer;
}

.cd-btn {
  padding: 6px 12px;
  border: 1px solid #CBD5E1;
  background: #FFFFFF;
  color: #1E293B;
  border-radius: 6px;
  font-size: 12px;
  font-weight: 600;
  cursor: pointer;
  transition: all 0.12s ease;
}

.cd-btn.small {
  padding: 4px 10px;
  font-size: 11.5px;
}

.cd-btn:hover:not(:disabled) {
  border-color: #2563EB;
  color: #1D4ED8;
  background: #EFF6FF;
}

.cd-btn.active {
  background: #DBEAFE;
  border-color: #60A5FA;
  color: #1D4ED8;
}

.cd-btn.primary {
  background: #1D6FE2;
  border-color: #1D6FE2;
  color: #FFFFFF;
}

.cd-btn.primary:hover:not(:disabled) {
  background: #1D4ED8;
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

.cd-error-bar {
  background: #FEF2F2;
  border-top: 1px solid #FECACA;
  color: #B91C1C;
  padding: 8px 18px;
  font-size: 12.5px;
  font-weight: 600;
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
  font-weight: 600;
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
  .grid-4 {
    grid-template-columns: 1fr 1fr !important;
  }
  .grid-3 {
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
}

@media (max-width: 680px) {
  .grid-4,
  .grid-3,
  .grid-2 {
    grid-template-columns: 1fr !important;
  }
}
</style>
