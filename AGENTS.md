# AGENTS.md

## Project
**fengchi（风驰）** — 基于 DPDK 的微秒级行情解析引擎（原型）。

定位：端到端低延迟行情数据处理系统，覆盖数据接入、协议解析、无锁队列流转、可观测性与性能评估。在 WSL2/云 VM 上完成开发与正确性验证，目标硬件上追求微秒级延迟。

## Build system
- 使用 **xmake** 作为唯一构建系统。不要提交 CMakeLists.txt、Makefile、ninja.build 等文件。
- 目标语言：**C++23**（`set_languages("c++23")` in `xmake.lua`）。
- `xmake.lua` 是目标、编译选项、依赖、测试的唯一真相源。

## Layout & entrypoints
- C++ 可执行入口：`src/main.cpp`。
- 核心模块：`src/` 子目录，例如 `src/source/`、`src/parser/`、`src/transport/`、`src/consumer/`、`src/telemetry/`、`src/common/`。
- 公共类型/工具优先放在 `src/common/`；仅在需要跨模块共享且不适合模块内暴露时，才放到 `include/`。
- 脚本与配置：`scripts/`（大页内存、监控、压测工具）、`configs/`（Grafana dashboard、Prometheus 配置）。
- 文档：`docs/`、`research/`。

## Common commands
```bash
xmake              # build
xmake -r           # rebuild
xmake run          # build and run the main executable
xmake test         # run test targets
xmake f -m debug   # configure debug build
xmake f -m release # configure release build
xmake clean        # clean build artifacts
```

## Toolchain
- 要求完整支持 C++23 的编译器（GCC >= 13, Clang >= 16）。当前 WSL2 环境已有 GCC 16.1.1。
- 默认使用系统编译器。如需固定：
  ```bash
  xmake f --toolchain=gcc
  xmake f --toolchain=clang
  ```
- DPDK 通过系统包 `dpdk` 提供；xmake 通过 `add_requires("dpdk", {system = true})` 或 `add_links/add_includedirs` 链接。

## Dependencies & conventions
- C++ 第三方依赖优先通过 `add_requires(...)` + `add_packages(...)` 在 `xmake.lua` 中管理，不提交 vendored 拷贝。
- 预期依赖：
  - `dpdk`（系统包）
  - `simdjson`
  - `gtest`
  - `benchmark`
  - `prometheus-cpp`（指标，可选第一阶段后引入）
  - `ixwebsocket` 或 `websocketpp`（WebSocket 数据源）
- 不要提交 `build/`、`.xmake/`、`.cache/` 目录。
- 核心路径避免动态内存分配；数据结构优先使用固定大小、arena/mempool 预分配。
- 核心收发包路径不使用 C++20/23 coroutines；协程仅限 WebSocket 连接/心跳等非关键异步路径。

## Evaluation
- 基准：Parser 吞吐量（MB/s、packets/s）、Ring enqueue/dequeue 延迟、端到端 tick 处理延迟。
- 使用 Google Benchmark 建立微基准；结果写入 `benchmarks/` 的 CSV 或 README。
- 稳定性测试：持续运行脚本采集 RSS、CPU、ring 深度、P99 延迟，输出到 `benchmarks/stability/`。

## Data source
- 开发期使用 iTick 免费 WebSocket 接口（`wss://api-free.itick.net/stock`）。
- 认证：连接时带 HTTP header `token: <API_KEY>`。
- 心跳：每 ≤30 秒发送 `{"ac":"ping","params":"<timestamp>"}`。
- 生产/压测期使用自研 UDP multicast 回放生成器或 DPDK `net_pcap` 回放。

## Environment notes
- WSL2 无 PCIe NIC 透传，只能使用 DPDK 虚拟 PMD（`net_pcap`、`net_tap`、`net_virtio`、`net_vdev_netvsc`）。
- 本地开发目标：跑通 DPDK API、无锁队列、协议解析、可观测性；不承诺微秒级延迟。
- 真实低延迟验证需云实例（AWS c5n / Hetzner CX23 / Kimsufi KS-B）或裸金属环境。

## Know-how & pitfalls
- 开发过程中遇到的重要 know-how、踩坑记录统一沉淀到 `docs/pitfalls/`。
- 每个条目一事一文，包含：现象、根因、解决命令、相关文件。
- 如果问题已通过脚本 / 配置自动化，说明对应的 recipe 或 workflow。
- 示例：`clangd 找不到 fengchi/xxx 头文件` → 见 `docs/pitfalls/compile-commands-for-clangd.md`。

