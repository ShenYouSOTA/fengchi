---
name: module-map
title: "fengchi 模块地图"
tags: ["project", "modules", "map"]
---

# 模块地图

## 项目

- **项目名称**：fengchi

## 模块列表

- `source` — 数据接入层。当前实现 iTick WebSocket 数据源与 DPDK `net_pcap` 虚拟 PMD 回放数据源，负责连接 / 初始化、原始消息回调与生命周期管理。
- `parser` — 协议解析层。基于 `IParser` 接口与 simdjson 实现 `JsonParser`，把 iTick JSON 报文转换为统一的 `MarketDataPacket`。
- `transport` — 无锁数据总线。提供 SPSC lock-free ring，把 Parser 产出的 `MarketDataPacket` 传递给 Consumer。
- `consumer` — 下游消费层。定义 `IConsumer` 接口，当前实现 `PrintConsumer` 做打印/计数验证。
