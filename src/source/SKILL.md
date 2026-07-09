---
name: source
---

# source 模块

`fengchi` 的数据接入层。负责从外部行情网关拉取原始数据，并以统一的非拥塞回调形式交付给下游 `parser` / `transport` 模块。

## 职责边界

- 建立并维持到行情网关的网络长连接（WebSocket / DPDK 回放 / UDP multicast）。
- 处理协议级握手：认证、订阅、心跳、优雅关闭。
- 将收到的原始报文封装为 `RawMessageView`，通过 `SourceMessageHandler` 回调抛出。
- 本模块不解析业务字段，不落地，不做队列缓冲。

## 核心类型

| 类型 | 位置 | 说明 |
|------|------|------|
| `RawMessageView` | `include/fengchi/common/raw_message.hpp` | 对原始报文字节的非拥塞视图，携带纳秒级到达时间戳 |
| `SourceConfig` | `include/fengchi/source/source_config.hpp` | 通用数据源配置：endpoint、token、symbols、types、心跳间隔等 |
| `SubscriptionType` | `include/fengchi/source/source_config.hpp` | iTick 订阅类型：`Quote` / `Depth` / `Tick` / `Kline` |
| `SourceMessageHandler` | `include/fengchi/source/itick_websocket_source.hpp` | 回调签名 `void(const RawMessageView&)` |
| `DpdkSourceConfig` | `include/fengchi/source/dpdk_source_config.hpp` | DPDK 数据源配置：pcap 文件、port id、mempool 大小等 |
| `DpdkPcapSource` | `include/fengchi/source/dpdk_pcap_source.hpp` | DPDK `net_pcap` 虚拟 PMD 回放 source |
| `extract_udp_payload` | `include/fengchi/source/dpdk_packet_utils.hpp` | 从 Ethernet/IPv4/UDP 包中提取 UDP payload |

## 当前实现

### iTick WebSocket 数据源

- 文件：`src/source/itick_websocket_source.cpp`
- 头文件：`include/fengchi/source/itick_websocket_source.hpp`
- 依赖：`ixwebsocket`（xmake 远程包 v12.0.0）
- 默认 endpoint：`wss://api-free.itick.net/stock`
- 默认心跳间隔：25 秒（iTick 要求 ≤60 秒）

运行入口见 `src/main.cpp`：

```bash
xmake run fengchi -- <token> [symbol]
```

### DPDK pcap 回放数据源

- 文件：`src/source/dpdk_pcap_source.cpp`、`src/source/dpdk_packet_utils.cpp`
- 头文件：`include/fengchi/source/dpdk_pcap_source.hpp`、`include/fengchi/source/dpdk_source_config.hpp`、`include/fengchi/source/dpdk_packet_utils.hpp`
- 依赖：`dpdk`（系统包，使用 `net_pcap` 虚拟 PMD）
- 使用 `--no-pci --no-huge` 参数，便于 WSL2 / 云 VM 开发与正确性验证
- 接收 Ethernet/IPv4/UDP 包并提取 UDP payload 作为 `RawMessageView`
- **限制**：虚拟 PMD 不经过真实网卡内核旁路，WSL2 下无法达到微秒级延迟

回放数据生成：

```bash
python3 scripts/generate_replay_pcap.py -o /tmp/fengchi_replay.pcap -n 100
xmake run fengchi -- --dpdk-pcap /tmp/fengchi_replay.pcap
```

## 设计约定

- 所有 source 实现必须提供 `set_message_handler`、`start`、`stop`、`running` 接口。
- 回调在收到网络数据的线程上同步触发；若下游需要排队，由 `transport` 模块负责。
- 配置对象在构造时复制，避免运行期被外部修改。
- DPDK source 默认使用 `--no-pci --no-huge` 以兼容无大页内存的开发环境；生产环境应使用大页与真实 NIC。

## 后续可扩展

- DPDK 真实 NIC 数据源（需要 vfio-pci / igb_uio 与 IOMMU）。
- UDP multicast source：`src/source/udp_multicast_source.hpp`
- source 工厂 / 注册表，用于根据配置动态选择实现。
