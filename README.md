# 面向无人群分布式软件簇的测试系统 (`thesis-project`)

本项目从原运行编排工程提炼 C++17 资源树与通信基础组件，围绕 `/home/mars/CLionProjects/unmanned-cluster-simulator` 七节点 CRMS 容器集群与战场物理仿真环境改造为星型主从架构的非侵入式自动化测试系统。

> 详细模块接口契约、五阶段后续开发任务书与实机防踩坑经验见 [docs/DEVELOPMENT_SPEC.md](docs/DEVELOPMENT_SPEC.md)。

## 1. 目录结构

```text
/home/mars/thesis-project/
├── backend/                  # C++17 后端源码 (CMake 构建)
│   ├── include/              # 中心控制端、节点执行端、通信协议、脚本解析器与插件接口头文件
│   ├── src/
│   │   ├── common/           # 本地内存资源树、命令耗时记录
│   │   ├── protocol/         # 主从节点管理通道 TCP 10087 帧协议
│   │   ├── compiler/         # 测试脚本解析与检查 (ANTLR4 语法校验 + 流程图双向转换)
│   │   ├── center/           # 阶段顺序控制、多节点任务分发、断点单步控制、断言判定、SQLite 存储、HTTP/WS 服务
│   │   ├── node/             # 本地步骤执行、单调时钟故障超时恢复、周期采样及三类内置测试驱动
│   │   ├── plugins/          # 自定义接口扩展动态库 (libcrms_protocol_ext.so / libsim_replay_ext.so)
│   │   ├── main_center.cpp   # 中心控制节点入口 (test_center)
│   │   └── main_node.cpp     # 节点测试执行服务入口 (test_node)
│   ├── grammar/              # ANTLR4 DRMSCLI.g4 语法与生成代码
│   └── third_party/          # nlohmann/json、httplib、websocketpp、sqlite3 单文件源码
├── frontend/                 # 测试控制客户端 (Electron + Vue 3 + Pinia + TypeScript)
├── configs/                  # 中心控制节点配置 (center.json) 与 8 个受控节点配置 (cluster_nodes.json, nodes/*.json)
├── testcases/                # 测试流程脚本 (.tdsl) 与对应可视化流程图 (.flow.json)
├── scripts/                  # 集群一键启停与端到端回归验收脚本
└── runtime/                  # 运行日志、PID 与 SQLite 测试记录库 (test_records.db)
```

## 2. 端口与通信划分

- **中心控制节点 (`test_center` × 1)**：
  - `HTTP 10088`：向桌面客户端提供测试脚本解析、启停控制、单步调试、手动操作命令转发与历史测试报告查询接口；
  - `WebSocket 10089`：向桌面客户端实时推送节点在线状态、当前执行步骤、断点暂停事件与采样数据；
  - `TCP 10087`：星型主从节点管理端口，接收各受控节点注册、5s 心跳、资源树快照、步骤结果与周期采样批次。
- **节点测试执行服务 (`test_node` × 8)**：
  - 仅通过 `TCP 10087` 连接中心控制节点，无本地数据库依赖；
  - 管理 7 个 CRMS 节点（岸基指挥节点、固定翼无人机、多旋翼无人机、1~3 号无人艇、中继浮标节点）与 1 个仿真环境节点；
  - 网络延迟、丢包与断连故障仅注入被测容器业务网网卡（`172.28.10.0/24`），由本地 `steady_clock` 定时器强制超时自动清除，测试管理通道不受影响；
  - 客观真值（`可疑目标船`与平台真值坐标）仅由仿真环境节点只读采集用于中心断言比对与曲线回放，严格隔离不写入任何 CRMS 节点。

## 3. 编译与运行说明

### 3.1 编译 C++17 后端与动态扩展库

```bash
cd /home/mars/thesis-project/backend
mkdir -p build && cd build
cmake -DCMAKE_BUILD_TYPE=Release ..
cmake --build . -j"$(nproc)"
```

构建产物包括：`test_center`、`test_node`、`libcrms_protocol_ext.so`、`libsim_replay_ext.so`。

### 3.2 一键启停 1+8 测试集群与命令行验收

```bash
# 启动 1 个 test_center 与 8 个 test_node 后台实例
/home/mars/thesis-project/scripts/start_cluster.sh

# 运行八节点基线连通性、故障注入自动恢复与 SQLite 记录验收脚本
python3 /home/mars/thesis-project/scripts/run_smoke_test.py

# 停止全部后台测试进程（退出前自动清理未到期故障）
/home/mars/thesis-project/scripts/stop_cluster.sh
```

### 3.3 构建与启动前端客户端

```bash
export NVM_DIR="$HOME/.nvm"
[ -s "$NVM_DIR/nvm.sh" ] && . "$NVM_DIR/nvm.sh"

cd /home/mars/thesis-project/frontend
npm run typecheck
npm run build

# Web 开发预览模式 (连接本机 127.0.0.1:10088 / 10089)
npm run dev

# Electron 桌面客户端模式
npm run electron:dev
```
