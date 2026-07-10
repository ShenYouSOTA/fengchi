---
name: source
---

# source 模块

`fengchi` 的数据接入层。负责从网络或回放文件获取原始行情报文，并统一交付为 `RawMessageView` 给下游 parser。

## 职责边界

- 提供协议无关的 `ISource` 接口，隐藏 WebSocket、DPDK pcap 回放等具体实现差异。
- 实现 iTick 免费 WebSocket 数据源（`ITickWebSocketSource`）。
- 实现基于 DPDK `net_pcap` 虚拟 PMD 的 pcap 回放数据源（`DpdkPcapSource`），用于本地开发与压测。
- 管理连接、认证、心跳、订阅等生命周期。

## 核心类型

| 类型 | 位置 | 说明 |
|------|------|------|
| `ISource` | `include/fengchi/source/isource.hpp` | 抽象数据源接口 |
| `SourceConfig` | `include/fengchi/source/source_config.hpp` | WebSocket 源通用配置（endpoint、token、symbols、types、心跳等） |
| `SubscriptionType` | `include/fengchi/source/source_config.hpp` | quote / depth / tick / kline 订阅类型 |
| `ITickProtocol` | `include/fengchi/source/itick_protocol.hpp` | iTick 协议消息构造（subscribe、ping） |
| `ITickWebSocketSource` | `include/fengchi/source/itick_websocket_source.hpp` | iTick WebSocket 源实现 |
| `DpdkSourceConfig` | `include/fengchi/source/dpdk_source_config.hpp` | DPDK pcap 源配置 |
| `DpdkEalContext` | `include/fengchi/source/dpdk_eal_context.hpp` | DPDK EAL 进程级单例封装 |
| `DpdkPcapSource` | `include/fengchi/source/dpdk_pcap_source.hpp` | DPDK pcap 回放源实现 |

## 当前实现

### ITickWebSocketSource

- 文件：`src/source/itick_websocket_source.cpp`
- 依赖：`ixwebsocket`（系统包或 xrepo）
- 使用 `std::promise`/`std::future` 等待认证结果，避免 `sleep_for` 同步。
- 支持连接超时、token 为空、认证失败等失败路径。
- 可通过 `set_metrics_registry()` 注入 `MetricsRegistry*`，记录 `fengchi_websocket_reconnects_total`。

### DpdkPcapSource

- 文件：`src/source/dpdk_pcap_source.cpp`
- 依赖：`dpdk`（系统包）
- 通过 `DpdkEalContext` 保证每个进程只初始化一次 EAL。
- 使用 `net_pcap` 虚拟 PMD 回放本地 pcap 文件。

## 测试

- 单元测试：
  - `tests/source_itick_test.cpp`（iTick 协议 JSON）
  - `tests/config_test.cpp`（`SourceConfig`、`SubscriptionType`）
- 集成测试：
  - `tests/source_itick_integration_test.cpp`（本地 WebSocket 服务）
  - `tests/websocket_failure_test.cpp`（token、认证、超时失败路径）
  - `tests/dpdk_source_test.cpp`（DPDK 独立 target）
- 运行：
  ```bash
  xmake test
  xmake run fengchi-dpdk-test
  ```

## 设计约定

- 所有数据源实现必须继承 `ISource` 并提供线程安全的消息回调。
- 回调中交付的 `RawMessageView` 仅在回调期间有效，实现需复制待保留字段。
- DPDK 测试必须在独立 target / 进程中运行，避免 EAL 全局状态污染。

## 后续可扩展

- UDP multicast 数据源实现。
- 多交易所协议适配（ITCH、Ouch 等二进制协议）。
- 连接断线重连与指数退避策略。
