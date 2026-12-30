# 面向无人群分布式软件簇的测试系统 (`thesis-project`)

本项目从原运行编排工程提炼 C++17 资源树与通信基础组件，围绕 `/home/mika/thesis/unmanned-cluster-simulator` 七节点 CRMS 容器集群与战场物理仿真环境改造为星型主从架构的非侵入式自动化测试系统。

> 详细模块接口契约、五阶段开发任务书与实机防踩坑经验见 [docs/DEVELOPMENT_SPEC.md](docs/DEVELOPMENT_SPEC.md)。

## 1. 目录结构

```text
/home/mika/thesis/test-system/
├── backend/                  # C++17 后端源码 (CMake 构建)
│   ├── include/              # 中心控制端、节点执行端、通信协议、脚本解析器与插件接口头文件
│   ├── src/
│   │   ├── common/           # 本地内存资源树 (双顶层目录 /被测软件 与 /测试站组件、单调行游标 + 摘要模式)、路径级受控读写互斥锁 (PathLockManager)、命令耗时记录
│   │   ├── protocol/         # 主从节点管理通道 TCP 10087 帧协议 (分片预分发、参考零点广播、表窗口增量批次、四时间戳时钟同步)
│   │   ├── compiler/         # 正式测试 DSL 编译器 (TestFlowDSL v2 ANTLR4 解析 + SemanticChecker + StnPlanner 简单时间网络求解器 + 流程图双向转换)
│   │   ├── center/           # 多业务阶段调度 (setup / phase* / cleanup)、分段分片预分发编排、跨节点条件分支、时间窗口约束 (TimelineController)、事件触发器 (EventWatcher)、
│   │   │                     # 动态角色/状态拉取 (retrieve) 与在线计划重算映射快照隔离 (DynamicPlanCoordinator)、6态双端误差区间三维判定 (LayeredVerdictEngine)、
│   │   │                     # 定量指标计算 (MetricAnalyzer 含伴随四项空间姿态误差)、断点单步控制、SQLite 存储、HTTP/WS 服务
│   │   ├── node/             # 单机节点任务执行器 (ScheduledTaskRunner + 10s非对称会话租约冻结)、数据表游标窗口增量推送 (TableWindowSubscriber)、
│   │   │                     # 多原语 task 本地顺序执行 (LocalStepExecutor + 本地 guard 实时门控)、plan_revision 修订号防重、steady_clock 故障超时恢复、周期采样及三类内置驱动 (含 cgroup 容器监控)
│   │   ├── plugins/          # 自定义接口扩展动态库 (libcrms_protocol_ext.so / libsim_replay_ext.so / libjson_telemetry_ext.so)
│   │   ├── main_center.cpp   # 中心控制节点入口 (test_center)
│   │   └── main_node.cpp     # 节点测试执行服务入口 (test_node，含 flock 单实例防重入锁)
│   ├── grammar/              # ANTLR4 TestFlowDSL.g4 (TestFlowDSL v2 英文关键字 + 中文资源路径正式测试脚本语法) 与 DRMSCLI.g4 (原生资源语句语法)
│   └── third_party/          # nlohmann/json、httplib、websocketpp、sqlite3 单文件源码
├── frontend/                 # 测试控制客户端 (Electron + Vue 3 + Pinia + TypeScript)
│   └── src/                  # 星型拓扑监控、单表按需拉取抽屉、多业务阶段菱形条件流程图与双击节点编辑、带路径自动补全的 DslCodeEditor、
│                             # 在线计划修订高亮泳道、6态子项与 [Δt_min, Δt_max] 双端误差区间评定表、Markdown 报告与 UTF-8 BOM CSV 导出
├── configs/                  # 被测集群配置档注册表 (profiles.json)、中心配置 (center.json)、节点配置 (nodes/) 与声明式功能模块子树 (subtrees/)
├── testcases/                # 快速回归用例 (tc01 ~ tc06)、1:1 等速标准实验场景 (sc01 ~ sc04) 与离线标准航迹数据集 (datasets/)
├── scripts/                  # 集群一键启停、五阶段基线回归、三阶段时间编排验收与表8能力基准套件 (run_benchmark_suite.py)
├── runtime/                  # 运行日志、PID、SQLite 测试记录库 (test_records.db) 与基准评测报告 (benchmarks/)
├── architecture.svg          # 系统总体架构矢量图 (同步导出高清位图 architecture.png)
└── start.sh                  # 根目录一键启动/状态巡检/停止全套系统的入口脚本
```

## 2. 架构通信与节点并发控制机制

![面向无人群分布式软件簇的非侵入式测试控制系统总体架构图](architecture.svg)

- **中心控制节点 (`test_center` × 1)**：
  - `HTTP 10088`：向桌面客户端提供正式 `TestFlowDSL v2` 编译与静态语义检查、启停控制、单步调试、手动操作命令转发、分层判定结论及定量评估指标（`computed_metrics`）历史报告查询接口；
  - `WebSocket 10089`：向桌面客户端实时推送节点在线状态、当前执行步骤、分支命中（`branch_selected`）、事件触发（`event_triggered`）、断点暂停与实时采样批次（`sample_batch`）；
  - `TCP 10087`：星型主从节点管理端口，接收各受控节点注册、5s 心跳（含四时间戳时钟偏移估算）、资源树快照、带 `plan_revision` 防重的步骤结果与周期采样批次。
- **节点测试执行服务 (`test_node` × 8)**：
  - 仅通过 `TCP 10087` 连接中心控制节点，无本地数据库依赖；
  - 严格隔离双顶层资源目录：每个被测节点以 `/被测软件` 暴露只读运行态势属性与业务 `DataTable`（零受控写入指令），以 `/测试站组件` 统一挂载测试代理受控输入指令、网络链路故障注入与指令执行记录；`仿真环境节点` 仅挂载 `/测试站组件`（含 `仿真运行控制` 与 `客观真值态势`）；
  - 管理 7 个 CRMS 节点（岸基指挥节点、固定翼无人机、多旋翼无人机、1~3 号无人艇、中继浮标节点）与 1 个仿真环境节点，实时同步五张 CRMS 关键业务 `DataTable` 并通过 cgroup 采集各容器独立 CPU/内存负载；
  - 网络延迟、丢包与断连故障仅注入被测容器业务网网卡（`172.28.10.0/24`），由本地 `steady_clock` 定时器强制超时自动清除；
  - **双层并发控制机制**：`PathLockManager` 采用 **“指令执行路径级排他互斥 + `ResourceTree` 内存 `std::shared_mutex` 保障周期采样非阻塞读取”** 的双层设计——`ResourceTree::invokeCommand` 执行受控命令或写入属性时通过 `PathLockManager::tryAcquireWrite` 非阻塞申请目标路径前缀（相等或祖先/子孙包含关系）排他锁，同子树并发写命令立即返回 `lock_conflict` 阻断提示而不同子树写命令并发无阻；`PathLockManager::acquireRead` 以无锁原子计数统计并发读活跃度，配合 `ResourceTree` 内部 `std::shared_mutex`（查询与快照走 `std::shared_lock`、内存键值更新瞬间走 `std::unique_lock`），确保长耗时外部命令持有路径写锁期间 `400ms` 周期采样与前端只读查询全程非阻塞；
  - 客观真值（`可疑目标船`与平台真值坐标）仅由仿真环境节点只读采集用于中心断言比对、融合定位误差（RMSE/MAE）统计与曲线回放，严格隔离不写入任何 CRMS 节点。

## 3. 标准测试用例库 (`testcases/`)

仓库预置 10 套（6 套快速回归 `tc01`~`tc06` + 4 套标准场景 `sc01`~`sc04`）统一采用 `TestFlowDSL v2` 语法（`setup` / `phase*` / `cleanup` → `task ... on ...` → `exec ... with ...` 三层结构，英文关键字 + 中文资源树路径）的端到端标准测试用例（每套均含无损互转的 `.tdsl` 与 `.flow.json`）：

| 用例编号 | 脚本文件 | 覆盖测试场景与关键能力 |
| --- | --- | --- |
| `tc01` | `tc01_cluster_baseline_health.tdsl` | 八节点基线在线核查、五张业务 `DataTable` 挂载校验、连续跨阶段容器级 cgroup CPU/内存 `subscribe from` 观测与短期网卡故障超时自动恢复 |
| `tc02` | `tc02_full_coop_mission_normal.tdsl` | 七节点无故障协同搜探、多源航迹融合、多旋翼光电查证、双侧伴随围控多业务 `phase` 流程与融合定位 RMSE 定量评估 |
| `tc03` | `tc03_usv2_disconnect_backup_takeover.tdsl` | 双侧围控期间 `2号无人艇` 网卡断连失能、`1号无人艇` 故障检出、`3号无人艇` 自主替补接管恢复耗时统计与规则自动清除。重置后先确认移交表已清空，故障注入前确认本次任务的版本 1 移交记录。仿真时钟上限 630s，E7、E8 仍以 F2 生效计时，E9 仍从进入断言时计时 |
| `tc04` | `tc04_basic_service_unload_reload.tdsl` | CRMS `BasicService` 模块级动态卸载、跨节点容错接管、在线热重载恢复及跨节点 `if / else` 条件分支判定 |
| `tc05` | `tc05_weak_network_delay_loss.tdsl` | 中继浮标与领航无人艇 `parallel` 注入高延迟抖动与丢包弱网扰动，通过 `hold` 稳态驻留断言验证融合航迹持续稳定不中断 |
| `tc06` | `tc06_timeline_event_driven_guard.tdsl` | 综合示范 `role`/`param` 参数化配置、多容器 cgroup CPU/内存 `400ms` 周期订阅、`window [min, max] after <step>` 时序约束、`when` 后台事件触发响应与 `within ... hold ... observe ...` 复合分层断言 |
| `sc01` | `sc01_cluster_lifecycle_and_migration.tdsl` | 集群运维与在线迁移：七节点容器有序重置、外围显控附属服务独立重启核心宿主 PID 隔离、单机基础服务在线卸载重载与 `<= 5.0 s` 远端目录同步、艇岸融合方案在线切换 (`<= 30.0 s`) |
| `sc02` | `sc02_offline_replay_cross_deployment.tdsl` | 离线数据回放跨节点处理：四台探测主机以 `sync <= 200ms` 按 `1.0 s` 周期同步回放标准局部航迹包 (`datasets/sc02_standard_4probe_tracks.jsonl`)，仅切换顶层 `role`/`param` 零改写完成艇端 (V1) 与岸基 (V2) 双部署解算一致性 (`abs_diff <= 0.001 m`) 与处理时延对比 |
| `sc03` | `sc03_closed_loop_full_coop_1x.tdsl` | `1:1` 等速闭环五业务阶段协同：提前 `1.0 s` 三控制点建链 `subscribe from`、`20.0 s` 搜寻请求触发、职责确认、多源航迹融合、多旋翼光电查证、双侧伴随四项空间误差收敛 `within 25s, hold 2s` 与岸基态势移交 |
| `sc04` | `sc04_runtime_fault_takeover_and_compound_netem.tdsl` | 运行期故障注入容错与复合抗扰：`300.0 s` 南侧伴随艇失能、`retrieve` 顺序拉取替补接替节点并触发在线 STN 重规划与分层就绪核验、`optional` 过渡期 `4.0 s` 复合弱网抗扰配对与本地 `guard` 实时门控、阵位恢复与 `binding_version=2` 移交核验 |

### 3.1 批量任务与历史断言

- 同一批量任务展开后，每台主机只能出现一次。需要同一主机并发执行不同任务时，使用显式 `parallel` 和独立的任务标识。
- `after`、`window ... after` 和 `start ... before` 应引用任务组标识。列表自动展开的分支编号随成员顺序变化，不能作为时间锚点。需要单独引用时请显式声明任务。
- 流程图中修改单个分支的参数或时间窗口会保留分支差异。单操作任务的顶层字段和 `operations[0]` 若存在无法判定来源的冲突，转换会报错。调整某个任务的主机范围不会改写其他断言或订阅使用的角色定义。
- 带 `after` 的限时断言需要回看历史时，请在时间窗口内订阅相关属性和数据表。节点在订阅轮询时记录所需的表查询值，行下标从 0 开始，条件筛选取首个匹配行，越界或未命中时无值。只有实际观测到的空表才满足 `.#rowCount == 0`。缺少历史证据且在线观测无法补足时，判为 `INSUFFICIENT_OBSERVATION`。同一路径的历史时间戳按写入顺序发生倒退时，也按观测不足处理。表增量仍单独留存。中心和节点需配套更新，旧记录不会补出查询采样。
- 仿真网关的成功回执接收时间记为 `driver_ack_epoch_ms`。只有驱动提供明确的生效时间才使用 `driver_effect_ts`。缺失时按节点执行结束时间或中心调用区间估算，并保留对应的近似标记。

运行 `python3 scripts/verify_dsl_audit_semantics.py` 可在独立端口和临时数据库中检查编译、流程图往返与断言判定。脚本使用 `backend/build` 目录下的构建产物。

## 4. 编译与运行说明

### 4.0 根目录一键启动全套系统

```bash
cd /home/mika/thesis/test-system

# 一键启动（自动检查/编译后端、唤醒被测容器、启动 1+8 集群、打开测试控制桌面端与三维仿真视窗）
./start.sh

# 查看当前后端集群、受控节点、前端窗口与被测容器在线状态
./start.sh --status

# 一键停止桌面客户端、三维仿真视窗与全部后台测试服务
./start.sh --stop
```

### 4.1 编译 C++17 后端与动态扩展库

```bash
cd /home/mika/thesis/test-system/backend
mkdir -p build && cd build
cmake -DCMAKE_BUILD_TYPE=Release ..
cmake --build . -j"$(nproc)"
```

构建产物包括：`test_center`、`test_node`、`libcrms_protocol_ext.so`、`libsim_replay_ext.so`、`libjson_telemetry_ext.so`。

### 4.2 一键启停多配置档测试集群与回归验收

```bash
# 启动默认配置档 (maritime-crms-8node: 1 个 test_center 与 8 个 test_node 后台实例)
./scripts/start_cluster.sh

# 运行零重编译接入异构原生进程集群的解耦验收脚本
python3 ./scripts/verify_decoupled_generic_swarm.py

# 单项执行基线冒烟与阶段一～阶段五自动化验收脚本
python3 /home/mika/thesis/test-system/scripts/run_smoke_test.py
python3 /home/mika/thesis/test-system/scripts/verify_stage1_dsl.py
python3 /home/mika/thesis/test-system/scripts/verify_stage2_crms_metrics.py
python3 /home/mika/thesis/test-system/scripts/verify_stage3_timeline_verdict.py
python3 /home/mika/thesis/test-system/scripts/verify_stage4_locks_cgroup.py
bash /home/mika/thesis/test-system/scripts/verify_stage5_ui.sh

# 或直接运行全阶段一键回归脚本（自动预检 14 个被测容器与 1+8 集群并输出耗时汇总表）
/home/mika/thesis/test-system/scripts/run_all_verifications.sh

# 运行通用异构集群零编译接入、时间约束编排三迭代验收门禁与表8核心技术指标基准评测套件
python3 /home/mika/thesis/test-system/scripts/verify_decoupled_generic_swarm.py
python3 /home/mika/thesis/test-system/scripts/verify_temporal_iter1_stn_predispatch.py
python3 /home/mika/thesis/test-system/scripts/verify_temporal_iter2_dynamic_verdict.py
python3 /home/mika/thesis/test-system/scripts/verify_temporal_iter3_scenarios_benchmark.py
python3 /home/mika/thesis/test-system/scripts/run_benchmark_suite.py

# 停止全部后台测试进程（退出前自动清理未到期故障并释放监听端口）
/home/mika/thesis/test-system/scripts/stop_cluster.sh
```

### 4.3 构建与启动前端桌面客户端

```bash
export NVM_DIR="$HOME/.nvm"
[ -s "$NVM_DIR/nvm.sh" ] && . "$NVM_DIR/nvm.sh"

cd /home/mika/thesis/test-system/frontend
npm run typecheck
npm run build
npx vite build --config vite.config.ts

# Web 开发预览模式 (连接本机 127.0.0.1:10088 / 10089)
npm run dev

# Electron 桌面客户端模式
npm run electron:dev
```
