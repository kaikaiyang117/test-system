# AGENTS.md — 项目接手与开发指导规范

本规范适用于在本仓库（`/home/mars/thesis-project/test-system`）工作的 Codex、Claude Code、Google Antigravity 及其他协作者。

为了对分布式部署的多节点无人群软件簇开展可重复的自动化业务测试、异构测试资源统一访问、跨节点时间约束断言检查及故障恢复验证，本仓库构建了一套星型主从架构的非侵入式测试控制系统。系统由桌面测试控制客户端（`frontend/`）、中心控制节点（`test_center`）和常驻各受控节点的节点测试执行服务（`test_node`）组成。

外部仓库 `/home/mars/thesis-project/unmanned-cluster-simulator` 维护被测七节点 CRMS 容器集群（岸基指挥节点、固定翼无人机、多旋翼无人机、1号无人艇、2号无人艇、3号无人艇、中继浮标节点）以及战场物理环境仿真程序。本仓库作为外部测试系统运行，通过控制桥接程序、标准输入输出管道、容器生命周期命令与容器网卡流量控制命令对被测对象施加输入并采集状态，禁止为迁就测试而侵入修改被测仓库源码。

## 接到任务时

先阅读 [README.md](README.md)、[详细开发技术说明书](docs/DEVELOPMENT_SPEC.md)、`configs/cluster_nodes.json` 以及任务涉及模块的头文件和源码，核对已有实现后再确定改动方案。

| 请求类型 | 行为要求 |
| --- | --- |
| 讨论或分析 | 阅读代码、日志或数据库记录，给出事实依据与待确认点，不修改仓库文件。 |
| 方案或语法设计 | 输出模块设计、接口定义或语法草案；仅在用户明确要求落盘时写入仓库。 |
| 编码实施或缺陷修复 | 核对工作区状态，按最小改动原则修改代码，并在目标环境完成编译与实测验证。 |

1. 执行 `git status --short --branch` 检查当前分支与未提交改动，明确本次修改涉及的文件范围与验收条件；遇到会改变对外接口、通信协议或测试判定语义的歧义时先向用户确认。
2. 将改动收敛在受影响模块内，不引入无关第三方中间件或跨层重构。
3. 后端改动须通过 CMake 编译并运行回归脚本验证；前端改动须通过 `vue-tsc --noEmit` 类型检查与 Vite 打包验证。
4. 接口、配置字段或脚本语法发生变化时，同步更新 `README.md`、`configs/` 或 `testcases/` 中的对应文件。

## 目录职责与修改边界

| 路径 | 负责的工作 | 修改时守住的边界 |
| --- | --- | --- |
| `backend/include/common/`、`backend/src/common/` | 本地内存资源树（目录对象、属性、数据表、命令）、命令耗时统计、日志与时间工具 | 保持通用内存数据结构，不耦合具体被测软件协议。 |
| `backend/include/protocol/`、`backend/src/protocol/` | `TCP 10087` 主从管理通道的长度前缀帧封装与消息收发 | 变更消息类型或字段时须同步更新中心服务端与节点客户端。 |
| `backend/include/compiler/`、`backend/src/compiler/` | 测试脚本解析、节点配置检查、ANTLR4 语句校验、流程图 JSON 与脚本代码双向转换 | 语法演进集中在此目录，输出保持中心调度器可执行的三阶段结构。 |
| `backend/include/center/`、`backend/src/center/` | 三阶段顺序调度、多节点并发分发与取消、断点单步控制、断言判定、采样汇总、SQLite 存储、`HTTP 10088` 与 `WebSocket 10089` 服务 | 中心节点汇总全局状态并执行跨节点断言，不直接操作底层被测容器或进程。 |
| `backend/include/node/`、`backend/src/node/` | 本地步骤执行、`steady_clock` 故障超时自动恢复、周期数据采样及三类内置驱动（进程主机监控、HTTP 端口检测、进程网络故障注入） | 节点服务保持无数据库状态，仅通过 `TCP 10087` 与中心节点通信。 |
| `backend/include/plugin/`、`backend/src/plugins/` | `dlopen` 动态加载的专用协议扩展库：`libcrms_protocol_ext.so`（对接 CRMS 节点）与 `libsim_replay_ext.so`（对接仿真程序与离线回放） | 新增专用被测协议或回放格式时封装为独立 `.so` 插件并注册到节点资源树。 |
| `backend/grammar/` | `DRMSCLI.g4` ANTLR4 语法文件与生成的 C++ 词法语法分析器 | 重新生成解析器代码时确保与宿主机 `libantlr4-runtime` 版本兼容。 |
| `frontend/` | Electron 与 Vue 3 桌面测试控制客户端（星型拓扑监控、流程图与脚本编辑器、单步调试条、节点资源树与手动命令面板、测试报告与采样曲线） | 客户端仅访问 `test_center` 的 `10088` 与 `10089` 端口，禁止直连受控节点。 |
| `configs/` | `center.json`、`cluster_nodes.json` 及 `nodes/*.json` 八个受控节点实例配置 | 端口映射与容器名称须同被测集群实际部署保持一致。 |
| `testcases/` | `.tdsl` 测试流程脚本与对应的 `.flow.json` 流程图文件 | 保持脚本与流程图可经编译器无损互转。 |
| `scripts/` | `start_cluster.sh`、`stop_cluster.sh` 与 `run_smoke_test.py` 自动化回归验收脚本 | 停止脚本须确保进程退出并释放监听端口。 |
| `runtime/` | 运行期日志、PID 文件与 `test_records.db` SQLite 数据库 | 运行期生成物已在 `.gitignore` 忽略，禁止提交到 Git。 |

## 核心架构与工程约束

1. 星型主从通信路径：桌面客户端仅连接 `test_center`（`HTTP 10088`、`WebSocket 10089`），所有手动资源命令均由 `test_center` 经 `TCP 10087` 转发至目标 `test_node` 执行；禁止在前端引入 `ssh2` 或直接请求受控节点端口。
2. 三阶段测试生命周期：每次自动测试严格按 `环境准备 → 测试执行 → 环境清理` 顺序运行；`环境准备` 失败时将运行结论记为 `ENV_ERROR` 并直接执行 `环境清理`；`测试执行` 中步骤或断言失败时记为 `FAIL` 并继续执行 `环境清理`。
3. 故障注入定时恢复：网卡延迟、丢包、断连（`tc netem`）仅作用于被测业务容器网卡，不得影响宿主机测试管理通道；所有故障注入命令必须在 `FaultRecoveryTimer`（基于单调时钟 `std::chrono::steady_clock`）注册超时自动恢复回调，并在取消任务与 `test_node` 退出时自动清除全部激活故障。
4. 节点驱动非阻塞刷新：`test_node` 对外部端口和扩展插件的状态轮询须保持互斥与节流控制，避免被测业务网卡注入高延迟或丢包故障后阻塞 `TCP 10087` 管理通道的步骤回执。
5. 客观真值严格隔离：`libsim_replay_ext.so` 从仿真程序读取的 `可疑目标船` 及各平台客观真值坐标仅挂载在 `仿真环境节点` 本地资源树下，供 `test_center` 断言比对与报告曲线展示使用；`libcrms_protocol_ext.so` 必须保留真值字段拦截检查，禁止将任何真值字段写入 CRMS 节点。
6. CRMS 桥接访问规范：读写 CRMS 资源树、启停 `BasicService` 或触发互操作脚本统一通过 `crms-control-bridge` 执行，并传入固定可读的 ASCII `appName`（如 `thesis_obs_usv_1`、`thesis_cmd_usv_1`），避免产生随机临时客户端表引发广播风暴；禁止绕过桥接程序直接改写被测节点 Redis。
7. 测试脚本语法演进约定：项目后续定稿正式测试 DSL 语法时，优先在 `backend/grammar/` 与 `backend/src/compiler/` 内扩展词法语法规则及语义检查器，保持编译产物同 `StageScheduler`、`AssertionEvaluator` 和前端流程图节点结构的契约稳定。

## 编译、运行与验证命令

目标运行环境为 Ubuntu 22.04 LTS x86_64（`g++ 13`、`CMake 3.22`、`libantlr4-runtime`、NVM `Node.js v22`）。

### 1. 编译后端与扩展动态库

```bash
cd /home/mars/thesis-project/test-system/backend
mkdir -p build && cd build
cmake -DCMAKE_BUILD_TYPE=Release ..
cmake --build . -j"$(nproc)"
```

构建完成后检查 `backend/build/` 下生成 `test_center`、`test_node`、`libcrms_protocol_ext.so` 与 `libsim_replay_ext.so`。

### 2. 启停 1+8 测试服务集群与回归测试

执行端到端验收前，先用 `docker ps` 确认被测七节点 `crms-*` 与 `redis-*` 容器处于运行状态：

```bash
# 启动 1 个 test_center 与 8 个 test_node 实例
/home/mars/thesis-project/test-system/scripts/start_cluster.sh

# 运行端到端回归脚本（校验 8 节点注册、并发断言、故障超时自动恢复与 SQLite 入库）
python3 /home/mars/thesis-project/test-system/scripts/run_smoke_test.py

# 停止全部后台测试进程
/home/mars/thesis-project/test-system/scripts/stop_cluster.sh
```

### 3. 前端类型检查、打包与启动

宿主机默认非交互 Shell 的 `node` 版本较低，执行前端命令前须先加载 NVM 环境：

```bash
export NVM_DIR="$HOME/.nvm"
[ -s "$NVM_DIR/nvm.sh" ] && . "$NVM_DIR/nvm.sh"

cd /home/mars/thesis-project/test-system/frontend
npm run typecheck
npm run build
npx vite build --config vite.config.ts
```

需要交互调试界面时，可执行 `npm run dev`（浏览器模式）或 `npm run electron:dev`（Electron 桌面窗口模式）。

## 代码质量、安全与交付要求

- Electron 渲染进程保持 `contextIsolation: true` 与 `nodeIntegration: false`，仅通过 `electron/preload.ts` 暴露受控 HTTP 请求、文件选择框与集群启停脚本接口，禁止向渲染进程暴露任意 Shell 执行权限。
- 命名与文档编写使用直白平实的中文或英文工程原名，直接指明具体进程、文件、接口、数据表或操作动作，避免生造抽象复合词或使用无益的缩写代号。
- 仓库固定在 `main` 分支演进；禁止强制推送、改写提交历史或使用破坏性 Git 命令覆盖未提交修改；未经用户明确授权不执行 `git push`。
- 任务交付时如实区分代码已编译、自动化回归脚本已通过、已在被测容器集群实测通过及尚未验证项，附上实际执行的命令与结果摘要。
