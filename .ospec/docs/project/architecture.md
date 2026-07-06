---
name: architecture
title: "fengchi 架构说明"
tags: ["project", "architecture", "layers"]
---

# 架构说明

## 整体架构

- **项目**：fengchi
- **当前阶段**：已建立 OSpec 项目知识骨架

OSpec 已初始化协议壳和基础项目知识文档，后续可结合仓库实际方向继续细化架构。

## 分层说明

- Project Knowledge
- Layered Skills
- Execution
- GUI

## 数据流

```
┌─────────────┐     ┌─────────────┐     ┌─────────────┐     ┌─────────────┐
│   source    │ --> │   parser    │ --> │  transport  │ --> │  consumer   │
│ (iTick WS)  │     │  (simdjson) │     │ (ring queue)│     │  (business) │
└─────────────┘     └─────────────┘     └─────────────┘     └─────────────┘
       │
       └ telemetry / prometheus (later)
```

- `source`：建立行情网关连接，回调原始 JSON 报文。当前为 iTick WebSocket。
- `parser`：将原始报文解析为领域模型。
- `transport`：无锁队列/内存池，负责线程间消息传递。
- `consumer`：下游业务消费。
- `telemetry`：指标、日志、可观测性（第一阶段后引入）。
