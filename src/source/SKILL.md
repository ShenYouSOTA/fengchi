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

## 当前实现

### iTick WebSocket 数据源

- 文件：`src/source/itick_websocket_source.cpp`
- 头文件：`include/fengchi/source/itick_websocket_source.hpp`
- 依赖：`ixwebsocket`（xmake 远程包 v12.0.0）
- 默认 endpoint：`wss://api.itick.net/stock`
- 默认心跳间隔：25 秒（iTick 要求 ≤60 秒）

运行入口见 `src/main.cpp`：

```bash
xmake run fengchi -- <token> [symbol]
```

## 设计约定

- 所有 source 实现必须提供 `set_message_handler`、`start`、`stop`、`running` 接口。
- 回调在收到网络数据的线程上同步触发；若下游需要排队，由 `transport` 模块负责。
- 配置对象在构造时复制，避免运行期被外部修改。

## 后续可扩展

- DPDK pcap 回放 source：`src/source/dpdk_pcap_source.hpp`
- UDP multicast source：`src/source/udp_multicast_source.hpp`
- source 工厂 / 注册表，用于根据配置动态选择实现
