# fengchi（风驰）— 修订版开发方案与可行性结论

> 基于对 `/home/Sota/infra/fengchi/handoff.md` 的审阅、本地环境勘察以及外部技术调研（见 `research/feasibility.md`）。

---

## 一、可行性总评

| 维度 | 结论 | 说明 |
| :--- | :--- | :--- |
| **整体方向** | 可行，但需要调整预期和架构 | 项目作为一个“学习 DPDK + 低延迟行情处理”的硬核项目是成立的。 |
| **当前 WSL2 环境** | 可做开发/正确性验证，**不能作为真实低延迟基准环境** | 没有 PCIe 网卡透传，DPDK 无法做真正的内核旁路。 |
| **工具链** | 完全可用 | Arch 仓库已有 GCC 16.1.1（支持 C++23/26）、DPDK 25.11、simdjson、gtest。 |
| **数据源 iTick** | 可用，但免费额度极紧 | 1 个 WebSocket 连接、3 个订阅、5 REST 调用/分钟；仅供原型验证。 |
| **OpenTelemetry C++** | 可用，但构建较重 | Prometheus exporter 可直接用；Jaeger 需走 OTLP gRPC/HTTP exporter。 |
| **“微秒级”延迟宣称** | **在当前环境下不成立** | WSL2 + WebSocket 公网链路 + 虚拟 PMD，无法达到微秒级；应改为“目标硬件上追求微秒级”。 |

---

## 二、原版方案的核心问题

1. **DPDK 定位偏差**
   - iTick 是公网 WebSocket/TCP 服务，天然走内核协议栈。原版方案中“WebSocket 收数 → 写入 DPDK `rte_ring`”只是把 DPDK 当成一个用户态无锁队列用，**没有发挥内核旁路的价值**。
   - 真正需要 DPDK 的场景是：从网卡直接接收交易所 UDP 组播行情包。

2. **WSL2 下的性能幻觉**
   - WSL2 不暴露物理 PCIe 网卡，`vfio-pci`/`igb_uio` 绑定无从谈起。
   - 只能使用 `net_pcap`、`net_tap`、`virtio_user`、`vdev_netvsc` 等虚拟 PMD，这些路径仍然经过 Hyper-V vSwitch / 内核协议栈。
   - 微秒级延迟需要裸金属 + CPU 隔离 + 大页 + 专用网卡；WSL2 连 `isolcpus` 等调优都不完全适用。

3. **数据源与场景错配**
   - iTick 免费套餐只能订阅 3 个 symbol，无法支撑“10 万+ 条/秒”的规模化宣称。
   - 10 万+ TPS 需要交易所级 UDP 组播或付费行情源，不是个人免费 WebSocket 能做到的。

4. **C++23 Coroutines 与 DPDK Polling 模型混用风险**
   - DPDK 核心是 Run-to-Completion / polling loop，协程可能引入调度开销和延迟不确定性。
   - 建议先在非关键路径使用，核心收发包路径保持传统 polling 模型。

---

## 三、推荐架构调整

### 3.1 新的分层架构

```
┌─────────────────────────────────────────────────────────────┐
│                    行情数据源（多源可插拔）                  │
│  ┌─────────────────┐  ┌─────────────────────────────────┐  │
│  │ iTick WebSocket │  │ DPDK 虚拟 PMD / 真实 NIC（可选） │  │
│  │  (kernel stack) │  │  net_pcap / net_tap / virtio_user │  │
│  └────────┬────────┘  └─────────────────────────────────┘  │
└───────────┼─────────────────────────────────────────────────┘
            │  统一字节流 / mbuf 抽象
            ▼
┌─────────────────────────────────────────────────────────────┐
│                   协议解析引擎（Parser Engine）              │
│     simdjson JSON Parser  │  可扩展 ITCH / 二进制 Parser    │
└───────────┬─────────────────────────────────────────────────┘
            │ NormalizedData
            ▼
┌─────────────────────────────────────────────────────────────┐
│              无锁数据总线（Lock-free Ring）                  │
│     方案 A: rte_ring（如果已引入 DPDK）                     │
│     方案 B: 自研/第三方 SPSC/MPMC lock-free queue           │
└───────────┬─────────────────────────────────────────────────┘
            │
            ▼
┌─────────────────────────────────────────────────────────────┐
│                下游消费者（策略 / 持久化）                   │
└─────────────────────────────────────────────────────────────┘
```

### 3.2 关键设计决策

| 决策 | 推荐方案 | 理由 |
| :--- | :--- | :--- |
| **DPDK 引入方式** | 作为可选的“DPDK 数据面示例”，而非主链路 | 主链路先用 WebSocket 走通端到端；DPDK 用于接收模拟/回放数据包。 |
| **无锁队列** | 默认使用自研 SPSC ring；若链接 DPDK，可替换为 `rte_ring` | 降低对 DPDK 的耦合，WSL2 下可独立测试。 |
| **数据帧格式** | 固定大小 `MarketDataPacket` struct，arena/mempool 预分配 | 避免解析路径上的动态内存分配。 |
| **可观测性** | 先上 Prometheus + Grafana；Tracing 后置 | 指标对性能调优最重要；OpenTelemetry OTLP 构建链较重。 |
| **构建系统** | Meson（DPDK 原生）+ CMake（应用代码）均可 | 团队熟悉哪个用哪个；DPDK 自身用 Meson 构建。 |

---

## 四、修订后的分阶段实施计划

### Phase 0：环境搭建与可行性验证（2-3 天）

目标：让本地 WSL2 能编译并跑通最小 DPDK 示例，同时确认工具链。

- [ ] 安装工具链与依赖
  ```bash
  sudo pacman -Syu
  sudo pacman -S base-devel meson cmake ninja python-pyelftools
  sudo pacman -S dpdk dpdk-docs simdjson gtest benchmark
  sudo pacman -S libpcap numactl  # DPDK 可选依赖
  ```
- [ ] 配置大页内存（即使虚拟 PMD 也建议开启，部分 DPDK API 需要）
  ```bash
  echo 1024 | sudo tee /sys/kernel/mm/hugepages/hugepages-2048kB/nr_hugepages
  sudo mkdir -p /dev/hugepages
  sudo mount -t hugetlbfs nodev /dev/hugepages
  ```
- [ ] 编译并运行 DPDK `helloworld` 与 `testpmd`（使用 `--no-pci`）
  ```bash
  sudo dpdk-testpmd --no-pci --vdev=net_pcap0,tx_pcap=/tmp/out.pcap \
                    --vdev=net_pcap1,rx_pcap=/tmp/in.pcap -- -i
  ```
- [ ] 确认 `rte_ring` 示例可编译运行。
- [ ] **输出**：《WSL2 环境限制说明》文档，明确本地无法做真实内核旁路。

### Phase 1：端到端内核栈链路（5-7 天）

目标：不依赖 DPDK，先把 iTick 数据收进来、解析、消费，打通整条 pipeline。

- [ ] 选择 WebSocket 库：推荐 `ixwebsocket`（Arch 仓库有 `ixwebsocket`，易于 Meson/CMake 集成）或 `websocketpp`。
- [ ] 实现 `WebSocketSource`：连接、心跳、断线重连、订阅管理。
- [ ] 注册 iTick 免费账号，获取 token；订阅 1-3 个 A-share symbol 做验证。
- [ ] 定义 `NormalizedData` / `TickData` 统一结构体。
- [ ] 用 simdjson 解析 iTick JSON 到结构体。
- [ ] 实现无锁 SPSC ring（不依赖 DPDK）作为解析器到消费者的缓冲。
- [ ] 实现一个简单 Consumer：打印、计数、写入 CSV。
- [ ] 单元测试：用 iTick 真实响应样本测试解析正确性。
- [ ] **里程碑 M1**：终端持续打印解析后的 tick 数据，无崩溃、无内存泄漏（观察 1 小时 RSS 平稳）。

### Phase 2：协议解析器框架（5-7 天）

目标：建立可扩展的 Parser 抽象。

- [ ] 定义 `IParser` 接口。
- [ ] 实现 `JsonParser`（simdjson）。
- [ ] 实现 `ItchParser` 骨架（NASDAQ ITCH 5.0），先用样本文件验证。
- [ ] Google Benchmark 测试 Parser 吞吐（MB/s、packets/s）。
- [ ] GoogleTest 覆盖边界情况：空包、超大包、非法 JSON、字段缺失。
- [ ] **里程碑 M2**：Parser 单线程达到 >100 MB/s JSON 解析吞吐，单元测试全绿。

### Phase 3：DPDK 数据面接入（10-14 天）

目标：在 WSL2 下用虚拟 PMD 跑通 DPDK 收包链路，作为“数据面示例”。

- [ ] 初始化 EAL：`rte_eal_init`、`rte_mempool_create`。
- [ ] 实现 `DPDKSource`：
  - WSL2 开发模式：`--vdev=net_pcap0,rx_pcap=capture.pcap`
  - 可选：`--vdev=net_tap0` + TC 重定向从 `eth0` 引流
- [ ] 将 DPDK mbuf 数据转换为内部 `MarketDataPacket`。
- [ ] 将 `rte_ring` 作为 DPDK 收包线程到解析线程的缓冲。
- [ ] 编写一个 UDP multicast 数据包生成器（可复用 DPDK `mcast_send` 思路），用于本地回放测试。
- [ ] 压力测试：模拟 1K~100K pps，观察丢包、ring 积压。
- [ ] **里程碑 M3**：DPDK 虚拟 PMD 链路可接收回放数据并正确解析；本地不丢包。

### Phase 4：可观测性（7-10 天）

目标：建立指标采集与展示。

- [ ] 集成 `prometheus-cpp` 或 OpenTelemetry Prometheus exporter。
- [ ] 核心指标：
  - `packets_received_total`
  - `packets_dropped_total`
  - `parse_latency_us`（Histogram，分 P50/P95/P99）
  - `ring_usage_ratio`
  - `websocket_reconnect_total`
- [ ] 实现轻量 tracing（可选）：用 OpenTelemetry OTLP HTTP exporter 上报 Jaeger，采样率 1/1000。
- [ ] 启动 Prometheus + Grafana（可用 Docker）。
- [ ] 创建 Dashboard：吞吐、延迟分位、ring 使用率、重连次数。
- [ ] **里程碑 M4**：Grafana 实时展示指标。

### Phase 5：性能评估体系（7-10 天）

目标：量化各组件性能，建立回归基线。

- [ ] Google Benchmark：Parser、Ring enqueue/dequeue、序列化。
- [ ] 集成测试：模拟完整数据流，验证端到端正确性。
- [ ] 压力测试：自研灌包工具，测试在极限吞吐下的延迟与丢包。
- [ ] 编写 `perf` / FlameGraph 脚本定位热点。
- [ ] **里程碑 M5**：每次 commit 可自动生成基准测试报告。

### Phase 6：稳定性验证（长期）

目标：证明系统可长时间稳定运行。

- [ ] 24 小时持续运行脚本，采样 RSS、CPU、ring 深度、P99 延迟。
- [ ] 异常注入：
  - 网络闪断（通过 iptables 临时阻断 iTick 域名/端口）。
  - 模拟下游消费慢（sleep consumer）。
  - 超高速模拟灌包。
- [ ] 验收标准：RSS 无持续增长、PID 不变、P99 延迟不超过基线 2 倍。
- [ ] **里程碑 M6**：24 小时稳定性报告。

### Phase 7：文档、开源与简历包装（持续）

- [ ] 修正简历描述：
  - 不再写“WSL2 下微秒级”。
  - 改为：“在 WSL2 完成开发与正确性验证，建立 DPDK 数据面示例，目标硬件追求微秒级延迟”。
  - 强调“多源可插拔架构、无锁队列、SIMD 解析、可观测性、稳定性验证”。
- [ ] README、架构文档、部署手册、测试报告。
- [ ] 录制 Demo 视频。

---

## 五、风险与缓解

| 风险 | 影响 | 缓解措施 |
| :--- | :--- | :--- |
| WSL2 无法真实内核旁路 | 项目最大卖点受限 | 文档化环境限制；使用虚拟 PMD 做 DPDK API 学习；后期租用/借用裸金属或 SR-IOV 云主机验证真实延迟。 |
| iTick 免费额度不足 | 无法做规模化测试 | 并行开发模拟数据生成器；必要时升级 Base 套餐。 |
| OpenTelemetry C++ 构建复杂 | 拖慢 Phase 4 | 先用 `prometheus-cpp` 完成指标；OTLP/Jaeger 作为可选扩展。 |
| DPDK 与协程混用导致延迟毛刺 | 违背低延迟目标 | 核心收发包路径不用协程；协程仅用于 WebSocket 异步连接等非关键路径。 |
| C++23 特性过度使用 | 可移植性和调试成本 | 优先使用成熟特性（`std::expected`、`std::span`、`consteval`）；`std::generator` 慎用。 |

---

## 六、推荐的最小可验证产品（MVP）

如果时间有限，建议先做下面这个 MVP，已经能覆盖简历上 80% 的亮点：

```
iTick WebSocket ──► simdjson Parser ──► lock-free SPSC Ring ──► Consumer
                              │
                              ▼
                        Prometheus Metrics
                              │
                              ▼
                          Grafana Dashboard
```

MVP 完成后，再把 DPDK 作为“第二个数据源”接入，而不是从 DPDK 开始。

---

## 七、下一步行动建议

1. **确认预算与环境**：是否愿意租用一台支持 SR-IOV 的云主机或裸金属做真实 DPDK 性能验证？
2. **确认数据预算**：是否愿意购买 iTick Base/Professional 套餐？
3. **立即执行 Phase 0**：安装依赖，跑通 `dpdk-testpmd --no-pci --vdev=net_pcap0`，确认 WSL2 下 DPDK 可编译运行。
4. **创建代码仓库结构**：建议目录如下
   ```
   fengchi/
   ├── src/
   │   ├── source/        # WebSocketSource, DPDKSource
│   ├── parser/        # JsonParser, ItchParser
│   ├── transport/     # lock-free ring, mbuf adapter
│   ├── consumer/      # print/csv consumer
│   ├── telemetry/     # prometheus metrics
│   └── common/        # MarketDataPacket, utils
├── tests/
├── benchmarks/
├── scripts/           # hugepages, grafana, replay generator
├── docs/
└── README.md
   ```

---

## 八、结论

原项目规划方向正确、技术栈选型合理，但**对 WSL2 环境下 DPDK 的能力估计过高**，且**把 DPDK 作为 WebSocket 数据的中间队列使用，没有发挥内核旁路价值**。

建议按本方案调整为：

1. **先走通内核栈 WebSocket 端到端链路**（数据真实、可演示、可测试）。
2. **再用 DPDK 虚拟 PMD 构建数据面示例**（学习 DPDK API、无锁队列、内存池）。
3. **在文档和简历中诚实说明环境限制**，把“微秒级”作为目标硬件追求，而非当前 WSL2 结果。

这样既能保证项目可交付、可演示，也能在面试中经得起追问。
