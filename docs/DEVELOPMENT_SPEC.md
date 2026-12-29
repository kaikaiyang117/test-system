# 面向无人群分布式软件簇测试系统开发技术说明书

> [!IMPORTANT]
> 本文档面向接手 `/home/mars/thesis-project/test-system` 仓库的编码 Agent 与开发人员，提供当前系统的已验证代码基线、跨进程通信契约、数据库表结构、外部被测系统对接红线以及分阶段增量开发任务书。远程开发主机为 `192.168.10.237`，操作系统为 Ubuntu 22.04 LTS x86_64。

---

## 1. 系统目标、架构基线与外部边界

### 1.1 核心工程目标

分布式部署的多节点无人群业务软件在联调测试中面临四类实际工程问题：
1. 各节点涉及容器进程、网络接口、专用软件协议与物理仿真程序等多类资源，访问方式各异，缺少统一的读写与调用入口。
2. 多节点协同测试需要在不同节点上并发下发动作、按运行状态切换分支，并在准备失败或测试异常时可靠清理现场。
3. 向业务网络注入延迟、丢包或断连故障时，若测试控制流量与业务流量混用同一通道，会导致节点失联且故障规则残留。
4. 评估多节点航迹融合与故障替补接管效果时，需要同步采集各节点业务状态与外部客观真值，同时防止客观真值反向流入被测软件干扰业务判定。

针对上述问题，`/home/mars/thesis-project/test-system` 构建了一套星型主从架构的非侵入式测试控制系统，由桌面测试控制客户端 `frontend/`、中心控制节点 `test_center` 与常驻各受控节点的节点测试执行服务 `test_node` 组成。

![改造后分布式测试系统架构图](architecture/refactored_test_architecture_visio.png)

### 1.2 系统分层与通信端口划分

系统运行期划分为五个层次，控制通道与被测业务网络保持隔离：

| 层次名称 | 核心运行实体 | 监听或连接端口 | 核心工程职责 |
| --- | --- | --- | --- |
| 桌面客户端 | Electron 与 Vue 3 客户端 | 连接中心 `HTTP 10088` 与 `WebSocket 10089` | 提供星型拓扑监控、流程图与脚本双向编辑、单步调试控制、节点资源树手动操作转发、历史报告与多节点采样曲线回放 |
| 中心控制端 | `test_center` 单实例进程 | 监听 `HTTP 10088`、`WebSocket 10089`、`TCP 10087` | 负责测试脚本解析检查、三阶段顺序控制、多节点并发任务分发与取消、断点单步拦截、断言判定、采样数据汇总及 SQLite 持久化 |
| 节点通信网 | 星型主从管理通道 | `TCP 10087` 长连接 | 传输节点注册信息、5 秒心跳与资源目录快照、下发测试步骤、手动操作转发、任务取消指令、周期采样批次与步骤执行结果 |
| 节点执行端 | `test_node` 八个实例进程 | 仅主动连接中心 `TCP 10087` | 维护无数据库的本地内存资源树，执行本地步骤图、单调时钟故障超时自动恢复、周期数据采样、命令耗时统计，挂载内置驱动与 `.so` 扩展动态库 |
| 被测软件层 | 外部被测集群与仿真程序 | 内部业务网 `172.28.10.0/24`（`crms_biz_net`）、测试管理网 `172.29.10.0/24`（`crms_mgmt_net`）及宿主机回环映射端口 | 运行七个双网卡 CRMS 业务容器、七个仅接入管理网的配套 Redis 容器以及 Python 物理环境仿真程序 |

### 1.3 外部仓库关系与非侵入边界

宿主机上同时存在三个相关目录，接手开发时必须严守目录职责边界：

1. `/home/mars/thesis-project/test-system`：当前正在开发维护的测试控制系统主仓库，所有新增代码、脚本、配置与文档均在此仓库内完成。
2. `/home/mars/thesis-project/unmanned-cluster-simulator`：外部被测对象与仿真环境仓库，提供七节点 CRMS 容器编排文件、`connector/control-bridge/build/crms-control-bridge` 官方协议桥接可执行程序，以及 `python3 -m simulator` 战场物理仿真引擎。开发测试系统期间禁止修改该仓库源码。
3. `/home/mars/intelligent_naval_warefare`：早期运行编排历史工程，可复用的头文件与前端组件已提取至 `thesis-project`，开发期间禁止修改该历史目录。

---

## 2. 当前已完成代码基线索引

当前仓库主分支已通过 CMake Release 编译、`vue-tsc --noEmit` 严格类型检查、Vite 生产打包以及 `1+8` 节点实机回归测试。接手开发前请先熟悉以下现有模块结构：

### 2.1 后端 C++17 模块清单

| 模块路径 | 主要类或产物 | 当前已实现能力 |
| --- | --- | --- |
| `backend/include/common/resource_tree.hpp`、`src/common/resource_tree.cpp` | `ResourceTree`、`ResourceNode` | 线程安全的四类内存资源节点 `ResourceObject`、`Attribute`、`DataTable`、`Command`，支持属性动态 `getter`、命令耗时自动包裹与路径查询语法 |
| `backend/include/common/command_timer.hpp` | `CommandTraceRecord`、`CommandHistoryBuffer` | 基于 `steady_clock` 记录每次命令执行的起止时间戳、毫秒耗时、输入参数与返回摘要，维护环形历史队列 |
| `backend/include/protocol/mgmt_protocol.hpp`、`src/protocol/mgmt_protocol.cpp` | `thesis::proto::*` | `TCP 10087` 通道的 4 字节网络字节序长度头加 UTF-8 JSON 负载帧读写实现，屏蔽 `SIGPIPE` |
| `backend/include/plugin/extension_plugin.hpp` | `ITestExtensionPlugin` | `dlopen` 动态扩展库标准抽象接口，定义 `initialize`、`pollRefresh`、`shutdown` 三个生命周期函数及 `THESIS_EXPORT_PLUGIN` 导出宏 |
| `backend/include/compiler/script_compiler.hpp`、`src/compiler/script_compiler.cpp` | `ScriptCompiler` | 过渡版 `.tdsl` 测试脚本解析器、节点配置在线检查、内嵌 `DRMSCLI` 语句的 ANTLR4 语法校验，以及脚本同 `FlowGraph` JSON 的双向转换 |
| `backend/include/center/global_resource_tree.hpp`、`src/center/global_resource_tree.cpp` | `GlobalResourceTree` | 维护八个受控节点配置、在线状态、最近心跳时间、主机负载指标与各节点上报的资源树快照，提供跨节点路径值读取 `readGlobalValue` |
| `backend/include/center/center_tcp_server.hpp`、`src/center/center_tcp_server.cpp` | `CenterTcpServer` | `TCP 10087` 服务端，管理各 `test_node` 会话、15 秒心跳超时摘除、异步消息下发及带 `req_id` 关联的 `sendRequestAndWait` 同步 RPC |
| `backend/include/center/stage_scheduler.hpp`、`src/center/stage_scheduler.cpp` | `StageScheduler` | 严格执行 `环境准备 -> 测试执行 -> 环境清理` 三阶段状态机，处理阶段级采样启停、并发步骤组、异常跳转清理与 WebSocket 进度广播 |
| `backend/include/center/task_dispatcher.hpp`、`src/center/task_dispatcher.cpp` | `TaskDispatcher` | 向单节点或多节点并发分发步骤、转发前端手动资源命令、广播取消指令并刷新节点最新资源树快照 |
| `backend/include/center/step_controller.hpp`、`src/center/step_controller.cpp` | `StepController` | 断点集合管理与单步拦截门控，在命中断点或单步模式时阻塞调度线程并通过 WebSocket 推送 `step_paused` |
| `backend/include/center/assertion_evaluator.hpp`、`src/center/assertion_evaluator.cpp` | `AssertionEvaluator` | 支持 `immediate` 即时比对、`within` 限时响应轮询、`hold` 持续稳定保持检查，以及跨节点数值绝对误差比对 `abs_diff_le` |
| `backend/include/center/sample_aggregator.hpp`、`src/center/sample_aggregator.cpp` | `SampleAggregator` | 接收各节点 `SAMPLE_BATCH` 数据帧，换算相对本次测试起点的 `elapsed_run_ms`，批量写入 SQLite 并向前端实时推送 |
| `backend/include/center/sqlite_store.hpp`、`src/center/sqlite_store.cpp` | `SqliteStore` | 基于内置 SQLite3 WAL 模式维护 `test_runs`、`step_logs`、`assertion_results`、`metric_samples` 四张持久化表 |
| `backend/include/center/http_api_server.hpp`、`src/center/http_api_server.cpp` | `HttpApiServer` | 提供 `HTTP 10088` 全部 REST 接口及跨域响应头 |
| `backend/include/center/ws_push_server.hpp`、`src/center/ws_push_server.cpp` | `WsPushServer` | 基于 `websocketpp` 提供 `WebSocket 10089` 状态与采样实时广播 |
| `backend/include/node/fault_recovery_timer.hpp`、`src/node/fault_recovery_timer.cpp` | `FaultRecoveryTimer` | 基于 `std::chrono::steady_clock` 管理激活故障到期自动清除，在取消任务或进程退出时强制执行全量恢复回调 |
| `backend/include/node/periodic_sampler.hpp`、`src/node/periodic_sampler.cpp` | `PeriodicSampler` | 按配置毫秒周期读取本地资源树指标，附带本地时间戳按批次经 `TCP 10087` 上报 |
| `backend/include/node/local_step_executor.hpp`、`src/node/local_step_executor.cpp` | `LocalStepExecutor` | 在节点侧执行命令调用、`wait`、`wait_until` 与本地 `branch` 条件跳转，响应取消标志 |
| `backend/src/node/drivers/process_host_driver.cpp` | `ProcessHostDriver` | 采集 `/proc/stat` 与 `/proc/meminfo` 指标，检查并启停 `crms-*` 与 `redis-*` 容器，支持 `FLUSHALL` 清空节点 Redis |
| `backend/src/node/drivers/http_port_driver.cpp` | `HttpPortDriver` | 非阻塞探测节点配置的全部 TCP 端口可达性与连接耗时，支持请求 HTTP 状态接口 |
| `backend/src/node/drivers/fault_injection_driver.cpp` | `FaultInjectionDriver` | 自动识别容器业务网卡并执行 `tc netem` 延迟、抖动、丢包、完全断连及 `docker pause` 故障注入，全部绑定 `FaultRecoveryTimer` |
| `backend/src/plugins/crms_protocol_ext.cpp` | `libcrms_protocol_ext.so` | 面向七个 CRMS 节点，维护常驻 `crms-control-bridge --jsonl-stdio` 查询管道同步业务属性，注册语句执行、基础服务启停、互操作脚本调用与岸基协同任务请求命令 |
| `backend/src/plugins/sim_replay_ext.cpp` | `libsim_replay_ext.so` | 面向仿真环境节点，通过双向管道托管 `python3 -m simulator --ipc --crms-7nodes`，提供仿真启停、倍速、重置、TC07 故障、回放包加载命令，只读采集客观 `真值态势表` |

### 2.2 前端客户端模块清单

| 文件路径 | 组件或模块职责 |
| --- | --- |
| `frontend/electron/main.ts`、`electron/preload.ts` | Electron 主进程与白名单 IPC 桥接，仅转发 HTTP 请求、文件对话框及本地测试集群启停脚本，无 `ssh2` 依赖 |
| `frontend/src/services/centerApi.ts` | 统一封装面向 `test_center` `HTTP 10088` 的接口调用，自动兼容 Electron IPC 模式与普通浏览器 `fetch` 模式 |
| `frontend/src/stores/testPlatform.ts` | Pinia 核心状态库，维护八节点在线状态、全局与单节点资源树、脚本与流程图编译状态、断点集合、`WebSocket 10089` 实时事件流及历史测试报告数据 |
| `frontend/src/components/views/ClusterTopologyView.vue` | 绘制中心控制节点同八个受控节点的星型 `TCP 10087` 连接拓扑图与节点主机容器指标表 |
| `frontend/src/components/views/FlowScriptEditorView.vue` | 左侧可拖拽流程图画布与断点圆点开关，右侧 `.tdsl` 代码编辑框与语法检查提示栏，支持双向转换与一键启动连续或单步测试 |
| `frontend/src/components/layout/DebugControlStrip.vue` | 顶部三阶段运行状态指示条，提供暂停下一步、单步放行、继续连续执行、取消并清理四个实时控制入口 |
| `frontend/src/components/tree/NodeResourceManualPanel.vue` | 右侧常驻的节点资源树浏览面板，支持点开 `DataTableSheet` 弹窗查看数据表、查看命令耗时记录，以及填写参数经中心转发手动操作命令 |
| `frontend/src/components/views/TestReportCurveView.vue` | 左侧 SQLite 历史运行列表，右侧断言结果表、步骤耗时表及支持多节点指标勾选叠加的 SVG 折线图 |

---

## 3. 核心通信协议、资源树与数据库契约

后续扩展任何新功能时，必须保持以下跨层契约向后兼容。如需新增字段，采用可选字段扩展方式，不得破坏既有字段名与类型。

### 3.1 统一内存资源树路径与查询语法

每个受控节点的本地资源树均挂载在 `/root/<节点中文名>/` 下，由中心汇总为全局资源树：

```text
/root
├── 岸基指挥节点
│   ├── 主机与进程监控      (节点类型、主机CPU占用率、业务容器运行状态、启动/停止/重启业务容器、清空节点Redis缓存)
│   ├── 端口与接口状态      (CLI端口可达、互操作端口可达、内核查询端口可达、端口检测汇总表、检测TCP端口、请求HTTP状态接口)
│   ├── 故障注入控制        (当前激活故障数、网卡故障规则状态、激活故障表、注入网卡延迟与丢包、注入网卡完全断连、暂停业务容器进程、清除全部故障)
│   └── CRMS业务状态        (协议桥接状态、业务服务在线、已加载服务列表、任务激活、当前协同阶段、执行CRMS语句、启动/停止基础服务、下发协同任务请求...)
├── 固定翼无人机 / 多旋翼无人机 / 1号无人艇 / 2号无人艇 / 3号无人艇 / 中继浮标节点
│   └── (同构的四个一级功能分组 + 各节点专属 CRMS 业务属性)
└── 仿真环境节点
    ├── 主机与进程监控
    ├── 端口与接口状态
    ├── 故障注入控制
    ├── 仿真引擎控制        (仿真进程状态、当前仿真时间秒、当前想定阶段、已接入CRMS节点数、仿真事件记录表、启动/停止/暂停/重置/倍速/故障/回放命令)
    └── 客观真值态势        (可疑目标船东向真值m、可疑目标船北向真值m、可疑目标船航速mps、真值态势表)
```

`ResourceTree::readValueByQuery` 与 `GlobalResourceTree::readGlobalValue` 支持四种统一取值表达式：
- 读取属性值：`/root/1号无人艇/CRMS业务状态/业务服务在线`
- 读取数据表总行数：`/root/仿真环境节点/客观真值态势/真值态势表.#rowCount`
- 按行号读取单元格：`/root/仿真环境节点/客观真值态势/真值态势表[0].东向真值m`
- 按键值匹配行读取单元格：`/root/仿真环境节点/客观真值态势/真值态势表[平台名称=可疑目标船].东向真值m`

### 3.2 `TCP 10087` 主从管理通道帧格式

物理帧结构为 `4 字节大端无符号整数长度 (uint32_t, 最大 32MB)` + `UTF-8 JSON 字符串`：

```json
{
  "type": "MSG_TYPE",
  "node_name": "1号无人艇",
  "req_id": "rpc_1734853200123_4821",
  "timestamp_ms": 1734853200123,
  "payload": {}
}
```

消息类型约定如下：
- 节点上行：`REGISTER_NODE`（首次连接携带节点信息、`host_metrics` 与完整 `tree`）、`HEARTBEAT`（每 5 秒上报 `host_metrics` 与最新 `tree`）、`SAMPLE_BATCH`（携带 `run_id`、`stage`、`samples` 数组）、`STEP_RESULT`（返回步骤执行 `ok`、`duration_ms`、`message` 与 `updated_subtree`）、`CMD_RESULT`（返回手动命令或控制指令结果）、`PONG`。
- 中心下行：`REGISTER_ACK`、`EXEC_STEPS`（下发单步或步骤数组）、`FORWARD_MANUAL_CMD`（携带 `path` 与 `args`）、`CONFIGURE_SAMPLING`（携带 `enable`、`run_id`、`stage`、`interval_ms`、`paths`）、`CANCEL_TASK`（携带 `recover_faults`）、`PING`。

### 3.3 `HTTP 10088` 与 `WebSocket 10089` 接口清单

`test_center` 对前端暴露的 HTTP 接口：
- `GET /api/health`：健康检查与是否有活跃测试标志。
- `GET /api/cluster`：返回 `cluster_nodes.json` 原始配置与八节点实时在线详情。
- `GET /api/status`：返回在线节点计数、节点数组与 `active_run` 快照。
- `GET /api/tree`：无参数时返回合并后的八节点全局资源树；传 `?node=1号无人艇&refresh=1` 时立即刷新并返回单节点子树。
- `GET /api/agents/callHistory?path=...&limit=80`：查询手动与自动命令耗时历史记录。
- `POST /api/manual/command`：请求体 `{"node_name", "path", "args"}`，经中心转发至目标节点执行并返回耗时与结果。
- `GET /api/testcases`、`GET /api/testcases/detail?id=...`、`POST /api/testcases/save`：测试用例列表读取、加载编译与双文件保存（`.tdsl` + `.flow.json`）。
- `POST /api/compiler/parse`、`POST /api/compiler/to-dsl`：测试脚本与流程图 JSON 双向编译转换接口。
- `POST /api/runs/start`、`POST /api/runs/cancel`、`GET /api/runs/active`：启动三阶段测试运行（支持 `single_step` 与 `breakpoints`）、取消测试及查询当前运行进度。
- `POST /api/debug/control`：请求体 `{"action": "enable_step" | "disable_step" | "pause" | "step_next" | "resume" | "set_breakpoints", "breakpoints": []}`。
- `GET /api/runs`、`GET /api/runs/detail?run_id=...`、`GET /api/runs/samples?run_id=...`：查询 SQLite 历史测试报告、步骤日志、断言明细与多节点采样时间序列。

`WebSocket 10089` 广播帧统一为 `{"event": "<事件名>", "timestamp_ms": 1734..., "data": ...}`，事件名包括：`node_status`、`node_heartbeat`、`run_progress`、`step_paused`、`debug_state`、`assertion_result`、`sample_batch`、`manual_cmd_result`、`run_finished`。

### 3.4 被测集群八节点端口映射与安全红线

| 节点中文名称 | 配置标识 `slug` | 容器业务网 IP | CRMS 容器 / Redis 容器 | CLI 端口 | 互操作端口 | 内核查询端口 | 仿真适配端口 | 显控 HTTP / WS |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 岸基指挥节点 | `shore` | `172.28.10.21` | `crms-shore` / `redis-shore` | `29898` | `29888` | `21121` | `29901` | `28080` / `29999` |
| 固定翼无人机 | `fixedwing` | `172.28.10.22` | `crms-fixedwing` / `redis-fixedwing` | `39898` | `39888` | `31121` | `39901` | `38080` / `39999` |
| 多旋翼无人机 | `multirotor` | `172.28.10.23` | `crms-multirotor` / `redis-multirotor` | `49898` | `49888` | `41121` | `49901` | `48080` / `49999` |
| 1号无人艇 | `usv-1` | `172.28.10.24` | `crms-usv-1` / `redis-usv-1` | `19898` | `19888` | `11121` | `19901` | `18080` / `19999` |
| 2号无人艇 | `usv-2` | `172.28.10.25` | `crms-usv-2` / `redis-usv-2` | `59898` | `59888` | `51121` | `59901` | `58080` / `59999` |
| 3号无人艇 | `usv-3` | `172.28.10.26` | `crms-usv-3` / `redis-usv-3` | `60898` | `60888` | `60121` | `60901` | `60880` / `60999` |
| 中继浮标节点 | `relay` | `172.28.10.27` | `crms-relay` / `redis-relay` | `61898` | `61888` | `61121` | `61901` | `61880` / `61999` |
| 仿真环境节点 | `simulator` | `127.0.0.1` | 宿主机 Python 子进程 | 无 | 无 | 无 | 连接上述 7 个 `901` 端口 | 无 |

---

## 4. 后续分阶段增量开发任务书

请接手开发的 Agent 按照 **阶段一 → 阶段五** 的顺序推进，每完成一个阶段均须编译并通过实机自动化回归验证后再提交代码。

---

### 阶段一：正式测试脚本语言（ANTLR4 Test DSL）与跨节点条件分支升级

#### 4.1.1 开发目标
将 `backend/src/compiler/script_compiler.cpp` 当前基于行级正则表达式的过渡版解析器，升级为基于正式 ANTLR4 语法文件 `backend/grammar/TestFlowDSL.g4` 的语法树编译器，并打通跨节点 `if / else` 条件分支、常量参数定义、静态路径权限检查以及带菱形分支节点的流程图双向无损转换。

#### 4.1.2 涉及文件
- 新增：`backend/grammar/TestFlowDSL.g4` 及生成的 `backend/grammar/generated_dsl/*`
- 新增：`backend/include/compiler/semantic_checker.hpp`、`backend/src/compiler/semantic_checker.cpp`
- 修改：`backend/CMakeLists.txt`、`backend/include/compiler/script_compiler.hpp`、`backend/src/compiler/script_compiler.cpp`
- 修改：`backend/include/center/stage_scheduler.hpp`、`backend/src/center/stage_scheduler.cpp`

#### 4.1.3 详细技术要求
1. **轻量级测试 DSL 语法设计（拒绝 TTCN-3 式的繁重类型声明）**：
   保留直观易读的测试工程要素，核心语法结构包含：
   - 用例头与参数声明：`用例 "名称"`，支持 `参数 <标识符> = <字面量>`（便于统一修改超时时间、目标节点或阈值，在步骤和断言中以 `${标识符}` 引用）。
   - 三阶段块：`阶段 环境准备 { ... }`、`阶段 测试执行 { ... }`、`阶段 环境清理 { ... }`（同时兼容现有缩进冒号写法或提供自动迁移脚本，确保已有 `tc01`、`tc07` 平滑升级）。
   - 周期采样声明：`采样 [节点列表] 周期 400ms { /root/... }`。
   - 基础步骤语句：
     - 命令调用：`步骤 <ID> [节点] 调用 <路径> { k: v, ... }`
     - 故障注入：`步骤 <ID> [节点] 注入故障 <路径> { ..., duration_ms: 5000 }`
     - 延时与条件等待：`步骤 <ID> [节点] 等待 2000ms` 或 `等待直到 <路径> <比较符> <期望值> 超时 10000ms`
     - 内嵌原生资源操作：`步骤 <ID> [节点] DRMS语句 "RETRIEVE FROM ...;"`（继续调用已有 `DRMSCLIParser` 校验）
     - 断言判定：`步骤 <ID> [节点] 断言 <左表达式> <比较符> <右表达式> [限时 Xms | 保持 Yms]`（支持 `&&`、`||` 复合条件以及跨节点 `误差<= <参考路径>:<阈值>`）。
   - 结构化控制流语句：
     - 多节点并发块：`并发 <ID> "描述" { ... }`（块内各分支并发下发，全部完成后汇合）。
     - 跨节点条件分支块：`如果 <ID> (<全局资源路径> <比较符> <值>) { ... } 否则 { ... }`。
2. **开测前静态语义检查器（`SemanticChecker`）**：
   - 检查脚本引用的所有受控节点是否已在 `cluster_nodes.json` 定义，离线节点给出明确告警或阻断提示。
   - 当节点已在线上报资源树时，核验 `调用 / 注入故障` 指向的路径在 `GlobalResourceTree` 中确实为 `Command`（或可写 `Attribute`），防止把只读观测属性当作命令调用；核验 `断言 / 采样` 指向的路径为可读 `Attribute` 或合法 `DataTable` 查询表达式。
   - 核验所有 `注入故障` 语句的 `duration_ms` 参数处于 `[500, 300000]` 安全范围内。
   - 检查所有 `步骤 ID` 在同一用例内唯一，供断点命中与流程图节点定位使用。
3. **中心调度器 `StageScheduler` 支持跨节点 `if / else` 执行**：
   - 遇到 `type == "if_branch"` 节点时，先调用 `dispatcher_.refreshNodeSnapshot` 刷新条件路径所属受控节点快照，再根据 `GlobalResourceTree::readGlobalValue` 求值结果选择进入 `then_items` 或 `else_items`，并通过 WebSocket 推送 `branch_selected` 状态以便前端高亮实际走过的分支连线。
4. **双向转换（`AST <-> FlowGraph JSON <-> DSL`）**：
   - `FlowGraph` 新增 `kind: "condition"`（菱形判断节点）和 `kind: "join"`（汇合点），边对象 `FlowGraphEdge` 增加可选 `label: "满足" | "不满足"` 字段。

#### 4.1.4 验收标准
- 使用宿主机 ANTLR4 工具生成 C++ 解析器并编译通过，无警告。
- 编写自动化测试脚本验证：①语法错误精确定位到行与列；②引用不存在节点或把只读属性当命令调用时在开测前被 `SemanticChecker` 拦截；③含 `并发` 与 `如果 / 否则` 的脚本执行 `DSL -> FlowGraph -> DSL` 转换后语义完全一致；④在实机上运行含条件分支的测试用例并正确走通真假两条路径。

---

### 阶段二：CRMS 业务数据表同步、定量评估指标计算与完整协同测试用例集

#### 4.2.1 开发目标
补齐 `libcrms_protocol_ext.so` 对 CRMS 内部结构化业务 `DataTable` 的实时同步映射，在中心侧增加融合定位误差与故障恢复耗时的自动统计能力，并围绕 `unmanned-cluster-simulator` 的七节点海上搜探、查证、双侧伴随围控与故障替补接管全流程建立 5 套标准回归测试用例。

#### 4.2.2 涉及文件
- 修改：`backend/src/plugins/crms_protocol_ext.cpp`
- 新增：`backend/include/center/metric_analyzer.hpp`、`backend/src/center/metric_analyzer.cpp`
- 修改：`backend/include/center/sqlite_store.hpp`、`backend/src/center/sqlite_store.cpp`、`backend/src/center/stage_scheduler.cpp`、`backend/src/center/http_api_server.cpp`
- 新增：`testcases/tc02_full_coop_mission_normal.tdsl`、`testcases/tc03_usv2_disconnect_backup_takeover.tdsl`、`testcases/tc04_basic_service_unload_reload.tdsl`、`testcases/tc05_weak_network_delay_loss.tdsl`

#### 4.2.3 详细技术要求
1. **CRMS 关键业务 `DataTable` 映射**：
   - 在 `crms_protocol_ext.cpp` 中先通过实机 `crms-control-bridge` 探测确认各节点数据表返回 JSON 结构，将以下数据表注册并周期同步到对应 `test_node` 的 `/root/<节点名>/CRMS业务状态/` 子树下：
     - `岸基指挥节点`：`态势移交汇总表`、`融合航迹表`
     - `1号无人艇`：`融合航迹表`
     - `多旋翼无人机`：`光电查证确认表`
     - `中继浮标节点`：`空中航迹中继表`
   - 同步节流策略：数据表行数较多时控制在 1000ms 周期按需拉取，同样遵守真值字段拦截检查与非阻塞锁保护。
2. **定量评估指标自动计算器（`MetricAnalyzer`）**：
   - 在每次测试运行结束进入汇总阶段时，自动扫描本次 `run_id` 采集到的 `metric_samples` 与 `step_logs`：
     - **融合航迹定位误差统计**：若本次运行同时采样了融合节点（`1号无人艇` 或 `岸基指挥节点`）的 `融合东向坐标m / 融合北向坐标m` 与 `仿真环境节点` 的 `可疑目标船东向真值m / 可疑目标船北向真值m`，按最近邻时间戳配对（时间差 `<= 600ms` 且 `融合航迹已建立 == 1`），计算平面欧氏距离误差序列 $e(t) = \sqrt{(\hat{x}_t - x_t)^2 + (\hat{y}_t - y_t)^2}$，输出样本点数、平均误差（MAE）、均方根误差（RMSE）与最大误差（Max Error），并将派生误差序列一并存入 `metric_samples`（路径记为 `/root/中心评估指标/航迹融合定位误差m`），前端无需额外改表即可直接勾选画出误差随时间收敛曲线！
     - **故障检出与替补接管恢复耗时统计**：若本次运行包含故障注入步骤（`category == "fault"`），以该步骤 `end_epoch_ms` 为故障生效基准时刻 $t_{\text{fault}}$，自动检索采样与断言记录中 `南侧故障已检出` 首次变为 `1` 的时刻 $t_{\text{detect}}$ 以及 `替补接替已就位` 首次变为 `1` 的时刻 $t_{\text{recover}}$，计算故障检出耗时 $\Delta t_{\text{detect}} = t_{\text{detect}} - t_{\text{fault}}$ 与替补接管总恢复耗时 $\Delta t_{\text{recover}} = t_{\text{recover}} - t_{\text{fault}}$。
   - 在 SQLite 新增 `run_metrics` 表（`run_id`、`metric_name`、`metric_value`、`unit`、`detail`），并通过 `GET /api/runs/detail` 的 `computed_metrics` 字段返回前端展示。
3. **五套完整测试脚本库建设**：
   - 结合 `/home/mars/thesis-project/unmanned-cluster-simulator/deploy/scripts/reset_experiment.sh`（可在 `ProcessHostDriver` 或 `仿真环境节点` 挂载一键重置七节点实验状态命令，确保每次长流程用例开测前各容器业务状态干净归零），编写并实跑通过以下 5 套标准用例：
     - `tc01_cluster_baseline_health.tdsl`：八节点基线在线核查与短期网卡故障超时自动恢复。
     - `tc02_full_coop_mission_normal.tdsl`：无故障正常协同全流程（启动仿真高倍速推进 -> 岸基下发协同任务 -> 验证搜探下发、多源融合建航、多旋翼光电查证确认、1号艇与2号艇双侧围控就绪 -> 检验融合定位 RMSE 在合理阈值内）。
     - `tc03_usv2_disconnect_backup_takeover.tdsl`：双侧围控就绪后对 `2号无人艇` 注入容器业务网卡 `100%` 断连故障（或触发仿真 `TC07` 故障），验证 `1号无人艇` 在规定时限内检出南侧伴随艇失联、激活 `3号无人艇` 替补接管并完成阵位就位，记录检出耗时与接管恢复耗时，并在故障到期后验证网络规则自动清除。
     - `tc04_basic_service_unload_reload.tdsl`：对指定节点执行 `停止基础服务` 模拟软件模块级退出故障，核验服务列表变化与容错表现，随后执行 `启动基础服务` 验证动态恢复。
     - `tc05_weak_network_delay_loss.tdsl`：对中继浮标与领航无人艇并发注入高延迟抖动与丢包（如 `150ms ± 30ms, loss 10%`），使用 `保持 (hold)` 断言验证弱网期间融合航迹持续保持不中断。

#### 4.2.4 验收标准
- 前端打开 `1号无人艇` 或 `多旋翼无人机` 资源树时，可直接点开业务 `DataTable` 看到实时行数据。
- 5 套测试用例在 `192.168.10.237` 实机全部运行得出预期结论，SQLite `run_metrics` 中准确生成融合误差 RMSE 与故障接管恢复耗时数据。

---

### 阶段三：复杂时间约束检查、后台事件触发器与分层结果判定

#### 4.3.1 开发目标
支持相对时间窗口调度与跨步骤时序约束校验，支持后台非阻塞监听业务状态变化并即时触发施测动作，支持区分“测试系统自身执行异常”与“被测软件业务功能/时效缺陷”的分层结果判定，以及跨物理主机部署时的心跳时钟偏移补偿。

#### 4.3.2 涉及文件
- 新增：`backend/include/center/timeline_controller.hpp`、`backend/src/center/timeline_controller.cpp`
- 新增：`backend/include/center/event_watcher.hpp`、`backend/src/center/event_watcher.cpp`
- 修改：`backend/src/center/center_tcp_server.cpp`、`backend/src/node/node_tcp_client.cpp`、`backend/src/center/sample_aggregator.cpp`、`backend/src/center/stage_scheduler.cpp`、`backend/src/center/sqlite_store.cpp`

#### 4.3.3 详细技术要求
1. **相对时间轴与步骤间时序约束（`TimelineController`）**：
   - 支持为步骤声明相对当前阶段起点或参考步骤完成时刻的启动窗口 `[at_least_ms, at_most_ms]`（例如要求任务下发后第 `15000ms ± 300ms` 准时注入链路扰动）。
   - 若到达计划时刻前前置依赖尚未完成且已超出 `at_most_ms` 上界，记录时序约束违约日志；对于必选主干步骤超时无法满足后续施测前提的情况，停止下发后续受控写操作并直接安全转入 `环境清理` 阶段。
2. **后台状态事件触发器（`EventWatcher`）**：
   - 支持在 `测试执行` 阶段注册异步监听规则：`当 <资源路径条件> 成立 [延迟 D ms] -> 执行 <动作或记录事件标签>`。
   - 监听器复用采样刷新流或低开销轮询，一旦命中条件即记录精确触发时刻（写入 `step_logs` 事件行供曲线图打标）并异步派发绑定动作，最多触发一次（或按配置的 `max_triggers` 触发），阶段结束或任务取消时自动注销。
3. **测试结果分层判定与扩展观察期**：
   - 支持为 `within` 限时断言配置可选的 `extended_observe_ms`（扩展观察期）：当被测业务在 `within_ms`（业务合格截止时限）内未达标时，判定该断言为 `TIMEOUT_LATE_RECOVERY` 或 `FAIL`，但若配置了扩展观察期可继续只读观测至 `within_ms + extended_observe_ms`，如实记录被测软件属于“超时晚恢复”还是“彻底未恢复”。
   - 在 `test_runs` 表新增 `verdict_category` 与 `verdict_code` 字段，清晰区分：
     - 测试执行侧异常：`ENV_SETUP_FAILED`（环境准备异常）、`NODE_OFFLINE`（受控节点掉线）、`TIMELINE_CONFLICT`（测试时序超界终止）、`USER_CANCELLED`（人工取消）；
     - 被测业务侧结论：`PASS_ON_TIME`（功能与时效均合格）、`FAIL_TIMEOUT_LATE`（功能最终恢复但超出业务时限）、`FAIL_FUNCTIONAL`（功能断言未满足）。
4. **跨物理主机心跳 RTT 时钟偏移估算**：
   - 在 `HEARTBEAT` 与响应帧中交换四时间戳 $(t_1, t_2, t_3, t_4)$，按 $\theta = \frac{(t_2 - t_1) + (t_3 - t_4)}{2}$ 滑动平均估算各节点相对中心控制节点的系统时钟偏差（单机部署时偏差接近 0ms，多台树莓派局域网部署时可消除节点间几十毫秒的时钟偏差），在 `SampleAggregator` 计算 `elapsed_run_ms` 时统一扣除 $\theta$。

#### 4.3.4 验收标准
- 模拟前置步骤耗时超界与被测响应“超时后晚恢复”两类场景，验证 `verdict_code` 准确归类，不会把测试环境离线误判为被测软件功能缺陷，也不会因晚恢复掩盖超时违约。
- 验证 `EventWatcher` 能在检测到 `双侧围控就绪 == 1` 后准时触发预设网卡故障注入并写入事件时间标记。

---

### 阶段四：节点路径级并发锁、修订序号防重与容器独立资源监控

#### 4.4.1 开发目标
消除运行期自动步骤、前端手动操作转发与后台周期采样并发访问同一受控资源时的竞态风险，拦截网络迟到的过期任务指令，并将单机多容器下的 CPU 与内存监控细化到每个 `crms-*` 容器实例。

#### 4.4.2 涉及文件
- 新增：`backend/include/common/path_lock_manager.hpp`、`backend/src/common/path_lock_manager.cpp`
- 修改：`backend/include/common/resource_tree.hpp`、`backend/src/common/resource_tree.cpp`
- 修改：`backend/src/node/drivers/process_host_driver.cpp`、`backend/src/node/local_step_executor.cpp`、`backend/src/center/task_dispatcher.cpp`

#### 4.4.3 详细技术要求
1. **跨目录路径级读写锁（`PathLockManager`）**：
   - 注册 `Command` 时支持声明受影响的目标路径前缀集合（默认锁定该命令所在父目录子树，例如 `/root/1号无人艇/故障注入控制`）。
   - 执行 `invokeCommand` 时尝试获取目标路径排他写锁（两个写操作目标路径存在相等或祖先包含关系时立即判为冲突并返回明确阻断提示）；单次属性或数据表读取获取短暂共享读锁，不阻塞并发只读采样。
2. **任务修订序号（`plan_revision`）拦截过期请求**：
   - `StageScheduler` 每次启动新运行或执行任务取消时递增全局 `plan_revision` 整数序号，随 `EXEC_STEPS` 与 `CANCEL_TASK` 下发；`test_node` 记录当前最新 `min_accepted_revision`，凡收到序号小于该值的迟到数据包一律直接丢弃并回执 `expired`。
3. **容器实例级独立 CPU 与内存采集**：
   - 当前 `ProcessHostDriver` 读取宿主机 `/proc/stat`，导致同一台机器上 7 个容器节点的宿主机 CPU 曲线数值相同。
   - 在 `ProcessHostDriver` 中补充容器级指标属性：`业务容器CPU占用率` 与 `业务容器内存占用MB`。优先通过容器 PID 对应的 Linux cgroup v1/v2 统计文件（`/proc/<container_init_pid>/cgroup` 关联 `/sys/fs/cgroup/.../cpu.stat` 与 `memory.current`）以零子进程开销直接读取计算；若权限受限则回退到后台低频 `docker stats --no-stream` 缓存，确保 7 个 CRMS 节点呈现出各自真实的容器计算与内存负载曲线。

#### 4.4.4 验收标准
- 并发向同一节点发送两条冲突控制命令时，第二条命令收到清晰的路径锁占用提示而不会交错破坏状态。
- 在测试报告曲线图中同时勾选 `岸基指挥节点`、`1号无人艇`、`2号无人艇` 的 `业务容器CPU占用率` 与 `业务容器内存占用MB` 时，各节点呈现独立的真实负载变化。

---

### 阶段五：前端桌面客户端交互编辑、双轴实时曲线与报告导出完善

#### 4.5.1 开发目标
完善 `frontend/` 客户端的可视化流程图交互编辑能力、测试脚本路径自动补全、运行期实时滚动双纵轴曲线图与关键事件标注，并支持测试报告及原始采样 CSV 一键导出。

#### 4.5.2 涉及文件
- 修改：`frontend/src/components/views/FlowScriptEditorView.vue`
- 修改：`frontend/src/components/views/TestReportCurveView.vue`
- 修改：`frontend/src/stores/testPlatform.ts`
- 新增：`frontend/src/components/editor/DslCodeEditor.vue`、`frontend/src/components/editor/StepEditModal.vue`
- 新增：`frontend/src/utils/reportExporter.ts`

#### 4.5.3 详细技术要求
1. **流程图画布与脚本编辑器增强**：
   - 支持渲染阶段一新增的菱形条件分支节点（绘制 `满足 / 不满足` 分支连线，运行期高亮实际命中的分支路径）。
   - 双击画布上任意已有步骤节点可弹出 `StepEditModal.vue` 修改目标节点、资源路径、JSON 参数或断言时限；支持选中节点后删除、在某节点下方快捷插入下一步骤，修改后自动调用 `/api/compiler/to-dsl` 同步右侧脚本。
   - 构建轻量级 `DslCodeEditor.vue`（可基于带行号与高亮涂层的双层编辑器或本地打包的轻量 CodeMirror 6，注意不得依赖外网 CDN）：显示行号、高亮阶段/步骤/断言/故障关键字、标红 `diagnostics` 报错行，并在用户输入 `/root/` 时根据当前 `GlobalResourceTree` 所有路径弹出下拉自动补全列表。
2. **多节点采样曲线实时刷新、双纵轴/归一化与事件标注**：
   - 当测试正在运行时，在 `TestReportCurveView.vue`（或运行监控分屏）实时消费 WebSocket `sample_batch` 推送帧，动态滚动绘制折线图。
   - 解决不同物理量纲同图挤压问题：提供 **“原始数值 / 0~1 归一化对比 / 左右双纵轴”** 切换开关，使坐标量（如 `880m`）、误差量（如 `12m`）、CPU 占用率（`0~100%`）和布尔状态量（`0/1`）同屏叠加时均清晰可辨。
   - 在时间横轴上根据 `step_logs` 自动绘制关键事件竖线标记（例如“下发协同任务”、“注入网卡故障”、“故障自动恢复”、“替补艇就位”）及故障持续区间浅色背景带。
   - 在报告顶部展示阶段二计算的 `computed_metrics` 指标卡片（航迹融合 RMSE、平均定位误差、故障检出耗时、替补接管恢复耗时）。
3. **测试报告与采样数据一键导出（`reportExporter.ts`）**：
   - 支持将当前查看的测试运行批次一键导出为：
     - `<run_id>_report.md`：包含运行摘要、分层判定结论、核心评估指标、断言明细表与步骤耗时表的结构化 Markdown 报告；
     - `<run_id>_samples.csv`：包含 `timestamp_ms, elapsed_run_ms, node_name, metric_path, numeric_value, value_text` 的标准 UTF-8 BOM CSV 文件，可直接用于论文绘图脚本或 Excel/Python 二次分析。

#### 4.5.4 验收标准
- `npm run typecheck`、`npm run build` 与 `npx vite build --config vite.config.ts` 零错误通过。
- 在桌面环境实际打开窗口，逐项验证：路径补全、双击修改流程节点、条件分支图渲染、运行中曲线实时跳动、归一化/双纵轴切换以及 Markdown/CSV 文件导出下载完整可用。

---

## 5. 实机开发防踩坑清单（必读经验总结）

以下六条是在 `192.168.10.237` 实机开发与联调中已验证的关键工程细节，修改代码时请严格遵守：

1. **容器双网卡隔离与外部慢 I/O 异步化保护**
   每个 CRMS 业务容器同时挂载两张独立网桥虚拟网卡：`crms_mgmt_net`（`172.29.10.0/24`）连接宿主机回环映射端口与节点本地 Redis 容器；`crms_biz_net`（`172.28.10.0/24`，`internal: true`）仅用于七个 CRMS 容器间的跨机同步通信。`FaultInjectionDriver` 按 `172.28.` 业务网段动态定位业务网卡注入延迟、丢包或 `loss 100%` 整卡断连，不触碰 `172.29.10.0/24` 管理网卡，因此业务网卡完全脱网期间宿主机状态采集与本地 Redis 读写均保持畅通。
   - **守则**：`FaultInjectionDriver` 在未检出 `172.28.` 业务网卡时必须直接报错拦截，禁止回退到管理网卡；同时 `main_node.cpp` 保持纯内存状态刷新与外部网络 I/O 轮询分离，防止被测容器处于 `docker pause` 冻结状态时外部查询阻塞 `TCP 10087` 控制回执。

2. **调用 `crms-control-bridge` 必须传固定可读的 ASCII `--app-name`**
   CRMS 内核会为每个不同 `appName` 的 `CmdClient` 连接在 `/root/资源调度指令信息/` 下创建客户端指令表并向邻居广播。
   - **守则**：常驻查询会话固定使用 `thesis_obs_<slug>`，命令执行固定使用 `thesis_cmd_<slug>`，禁止使用随机后缀或中文字符串作为 `appName`。此外，CRMS 2.0 原生查询关键字区分大小写，标准检索关键字为全大写 `RETRIEVE FROM /root/...;`。

3. **战场仿真引擎 `sim.snapshot` JSON 字段类型防御**
   `unmanned-cluster-simulator` 输出的 `sim.snapshot` 负载中：
   - `payload.phase` 是嵌套 JSON 对象（含 `phase_id`、`name` 等字段），并非字符串；
   - `payload.platforms` 是以中文节点名为键的 JSON Object（如 `{"岸基指挥节点": {...}}`），并非数组；
   - `truth_target.position_enu_m` 与各平台 `position_enu_m` 是 `[east_m, north_m, up_m]` 三元浮点数数组；
   - 已接入的 CRMS 节点列表位于 `payload.business_output.connected_nodes`。
   - **守则**：在 `sim_replay_ext.cpp` 中增改字段解析时，统一通过 `safeStr`、`safeDouble`、`extractEastNorth` 读取并保留外层 `try-catch`，防止 `nlohmann::json::type_error.302` 异常导致守护进程崩溃。

4. **客观真值隔离红线**
   `FORBIDDEN_TRUTH_KEYS = {"truth_target", "truth_position_m", "truth_velocity_mps", "truth_identity", "可疑目标船"}`。
   - **守则**：`crms_protocol_ext.cpp` 中所有向 CRMS 发送命令或脚本参数的入口必须经过 `containsForbiddenTruth()` 检查，一旦检出真值关键字立即拒绝执行。

5. **集群重启时的端口释放时序**
   `test_center` 监听 `10087`、`10088`、`10089` 三个端口。终止旧进程后内核与线程退出需要约 0.2~1.0 秒。
   - **守则**：重启集群统一调用 `/home/mars/thesis-project/test-system/scripts/start_cluster.sh`（内部调用带进程退出轮询等待的 `stop_cluster.sh`），避免出现 `WsPushServer: Address already in use` 启动失败。

6. **非交互 Shell 下的 Node.js 版本切换**
   `192.168.10.237` 系统默认 `/usr/bin/node` 为旧版 `v12.22.9`，直接运行 Vite 5 或 `vue-tsc` 会报语法错误。
   - **守则**：在任何自动化脚本或远程终端执行前端命令前，先执行：
     ```bash
     export NVM_DIR="$HOME/.nvm"
     [ -s "$NVM_DIR/nvm.sh" ] && . "$NVM_DIR/nvm.sh"
     ```
     确认 `node -v` 输出 `v22.22.3` 后再运行 `npm` 或 `npx`。

---

## 6. 日常构建与端到端验收速查命令

```bash
# 1. 编译 C++17 后端与动态扩展库
cd /home/mars/thesis-project/test-system/backend/build
cmake -DCMAKE_BUILD_TYPE=Release ..
cmake --build . -j"$(nproc)"

# 2. 检查被测 14 个 Docker 容器 (7 crms-* + 7 redis-*) 是否在线
docker ps --format "table {{.Names}}\t{{.Status}}"

# 3. 重启 1 个中心节点 + 8 个受控节点服务
/home/mars/thesis-project/test-system/scripts/start_cluster.sh

# 4. 运行自动化回归冒烟测试
python3 /home/mars/thesis-project/test-system/scripts/run_smoke_test.py

# 5. 前端类型检查与生产构建
export NVM_DIR="$HOME/.nvm" && . "$NVM_DIR/nvm.sh"
cd /home/mars/thesis-project/test-system/frontend
npm run typecheck
npm run build
npx vite build --config vite.config.ts
```
