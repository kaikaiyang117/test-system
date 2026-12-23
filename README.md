# 面向无人群分布式软件簇的测试系统 (`thesis-project`)

本项目从原运行编排工程提炼 C++17 资源树与通信基础组件，围绕 `/home/mars/CLionProjects/unmanned-cluster-simulator` 七节点 CRMS 容器集群与战场物理仿真环境改造为星型主从架构的非侵入式自动化测试系统。

> 详细模块接口契约、五阶段开发任务书与实机防踩坑经验见 [docs/DEVELOPMENT_SPEC.md](docs/DEVELOPMENT_SPEC.md)。

## 1. 目录结构

```text
/home/mars/thesis-project/
├── backend/                  # C++17 后端源码 (CMake 构建)
│   ├── include/              # 中心控制端、节点执行端、通信协议、脚本解析器与插件接口头文件
│   ├── src/
│   │   ├── common/           # 本地内存资源树 (std::shared_mutex)、路径级指令排他锁 (PathLockManager)、命令耗时记录
│   │   ├── protocol/         # 主从节点管理通道 TCP 10087 帧协议与四时间戳心跳 RTT 同步
│   │   ├── compiler/         # 正式测试 DSL 编译器 (TestFlowDSL ANTLR4 解析 + SemanticChecker 静态检查 + 流程图双向转换)
│   │   ├── center/           # 三阶段调度、跨节点条件分支、时间窗口约束 (TimelineController)、事件触发器 (EventWatcher)、
│   │   │                     # 定量指标计算 (MetricAnalyzer)、分层结论判定、断点单步控制、SQLite 存储、HTTP/WS 服务
│   │   ├── node/             # 本地步骤执行、plan_revision 修订号防重、steady_clock 故障超时恢复、周期采样及三类内置驱动
│   │   │                     # (含基于 Linux cgroup v1/v2 的容器级独立 CPU 与内存采集)
│   │   ├── plugins/          # 自定义接口扩展动态库 (libcrms_protocol_ext.so / libsim_replay_ext.so)
│   │   ├── main_center.cpp   # 中心控制节点入口 (test_center)
│   │   └── main_node.cpp     # 节点测试执行服务入口 (test_node)
│   ├── grammar/              # ANTLR4 TestFlowDSL.g4 (正式测试脚本语法) 与 DRMSCLI.g4 (原生资源语句语法)
│   └── third_party/          # nlohmann/json、httplib、websocketpp、sqlite3 单文件源码
├── frontend/                 # 测试控制客户端 (Electron + Vue 3 + Pinia + TypeScript)
│   └── src/                  # 星型拓扑监控、菱形条件流程图与双击节点编辑、带路径自动补全的 DslCodeEditor、
│                             # 实时双纵轴/归一化采样曲线与事件标注、Markdown 报告与 UTF-8 BOM CSV 导出
├── configs/                  # 中心控制节点配置 (center.json) 与 8 个受控节点配置 (cluster_nodes.json, nodes/*.json)
├── testcases/                # 标准协同测试流程脚本 (tc01 ~ tc06 .tdsl) 与对应可视化流程图 (.flow.json)
├── scripts/                  # 集群一键启停与全阶段回归验收脚本 (run_smoke_test.py, verify_stage1 ~ 5, run_all_verifications.sh)
└── runtime/                  # 运行日志、PID 与 SQLite 测试记录库 (test_records.db)
```

## 2. 架构通信与节点并发控制机制

- **中心控制节点 (`test_center` × 1)**：
  - `HTTP 10088`：向桌面客户端提供正式测试 DSL 编译与静态语义检查、启停控制、单步调试、手动操作命令转发、分层判定结论及定量评估指标（`computed_metrics`）历史报告查询接口；
  - `WebSocket 10089`：向桌面客户端实时推送节点在线状态、当前执行步骤、分支命中（`branch_selected`）、事件触发（`event_triggered`）、断点暂停与实时采样批次（`sample_batch`）；
  - `TCP 10087`：星型主从节点管理端口，接收各受控节点注册、5s 心跳（含四时间戳时钟偏移估算）、资源树快照、带 `plan_revision` 防重的步骤结果与周期采样批次。
- **节点测试执行服务 (`test_node` × 8)**：
  - 仅通过 `TCP 10087` 连接中心控制节点，无本地数据库依赖；
  - 管理 7 个 CRMS 节点（岸基指挥节点、固定翼无人机、多旋翼无人机、1~3 号无人艇、中继浮标节点）与 1 个仿真环境节点，实时同步五张 CRMS 关键业务 `DataTable` 并通过 cgroup 采集各容器独立 CPU/内存负载；
  - 网络延迟、丢包与断连故障仅注入被测容器业务网网卡（`172.28.10.0/24`），由本地 `steady_clock` 定时器强制超时自动清除；
  - **双层并发控制机制**：`PathLockManager` 采用 **“指令执行路径级排他互斥 + `ResourceTree` 内存 `std::shared_mutex` 保障周期采样非阻塞读取”** 的双层设计——`ResourceTree::invokeCommand` 执行受控命令或写入属性时通过 `PathLockManager::tryAcquireWrite` 非阻塞申请目标路径前缀（相等或祖先/子孙包含关系）排他锁，同子树并发写命令立即返回 `lock_conflict` 阻断提示而不同子树写命令并发无阻；`PathLockManager::acquireRead` 以无锁原子计数统计并发读活跃度，配合 `ResourceTree` 内部 `std::shared_mutex`（查询与快照走 `std::shared_lock`、内存键值更新瞬间走 `std::unique_lock`），确保长耗时外部命令持有路径写锁期间 `400ms` 周期采样与前端只读查询全程非阻塞；
  - 客观真值（`可疑目标船`与平台真值坐标）仅由仿真环境节点只读采集用于中心断言比对、融合定位误差（RMSE/MAE）统计与曲线回放，严格隔离不写入任何 CRMS 节点。

## 3. 标准测试用例库 (`testcases/`)

仓库预置 6 套统一采用正式 `TestFlowDSL` 语法的端到端标准测试用例（每套均含无损互转的 `.tdsl` 与 `.flow.json`）：

| 用例编号 | 脚本文件 | 覆盖测试场景与关键能力 |
| --- | --- | --- |
| `tc01` | `tc01_cluster_baseline_health.tdsl` | 八节点基线在线核查、五张业务 `DataTable` 挂载校验、连续跨阶段容器级 cgroup CPU/内存采样与短期网卡故障超时自动恢复 |
| `tc02` | `tc02_full_coop_mission_normal.tdsl` | 七节点无故障协同搜探、多源航迹融合、多旋翼光电查证、双侧伴随围控全流程与融合定位 RMSE 定量评估 |
| `tc03` | `tc03_usv2_disconnect_backup_takeover.tdsl` | 双侧围控期间 `2号无人艇` 网卡断连失能、`1号无人艇` 故障检出、`3号无人艇` 自主替补接管恢复耗时统计与规则自动清除 |
| `tc04` | `tc04_basic_service_unload_reload.tdsl` | CRMS `BasicService` 模块级动态卸载、跨节点容错接管、在线热重载恢复及跨节点 `如果 / 否则` 条件分支判定 |
| `tc05` | `tc05_weak_network_delay_loss.tdsl` | 中继浮标与领航无人艇并发注入高延迟抖动与丢包弱网扰动，通过 `保持 (hold)` 断言验证融合航迹持续稳定不中断 |
| `tc06` | `tc06_timeline_event_driven_guard.tdsl` | 综合示范参数化配置、多容器 cgroup CPU/内存 `400ms` 周期采样、`时间窗口 [min, max] 相对 <step>` 时序约束、`当 W1/W2` 后台事件触发响应、`限时 Xms 扩展观察 Yms` 分层断言与恢复后稳态驻留校验 |

## 4. 编译与运行说明

### 4.1 编译 C++17 后端与动态扩展库

```bash
cd /home/mars/thesis-project/backend
mkdir -p build && cd build
cmake -DCMAKE_BUILD_TYPE=Release ..
cmake --build . -j"$(nproc)"
```

构建产物包括：`test_center`、`test_node`、`libcrms_protocol_ext.so`、`libsim_replay_ext.so`。

### 4.2 一键启停 1+8 测试集群与五阶段回归验收

```bash
# 启动 1 个 test_center 与 8 个 test_node 后台实例
/home/mars/thesis-project/scripts/start_cluster.sh

# 单项执行基线冒烟与阶段一～阶段五自动化验收脚本
python3 /home/mars/thesis-project/scripts/run_smoke_test.py
python3 /home/mars/thesis-project/scripts/verify_stage1_dsl.py
python3 /home/mars/thesis-project/scripts/verify_stage2_crms_metrics.py
python3 /home/mars/thesis-project/scripts/verify_stage3_timeline_verdict.py
python3 /home/mars/thesis-project/scripts/verify_stage4_locks_cgroup.py
bash /home/mars/thesis-project/scripts/verify_stage5_ui.sh

# 或直接运行全阶段一键回归脚本（自动预检 14 个被测容器与 1+8 集群并输出耗时汇总表）
/home/mars/thesis-project/scripts/run_all_verifications.sh

# 停止全部后台测试进程（退出前自动清理未到期故障并释放监听端口）
/home/mars/thesis-project/scripts/stop_cluster.sh
```

### 4.3 构建与启动前端桌面客户端

```bash
export NVM_DIR="$HOME/.nvm"
[ -s "$NVM_DIR/nvm.sh" ] && . "$NVM_DIR/nvm.sh"

cd /home/mars/thesis-project/frontend
npm run typecheck
npm run build
npx vite build --config vite.config.ts

# Web 开发预览模式 (连接本机 127.0.0.1:10088 / 10089)
npm run dev

# Electron 桌面客户端模式
npm run electron:dev
```
