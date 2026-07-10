---
name: fengchi
title: fengchi
tags: ["ospec", "project", "full"]
---

# fengchi

> 层级：第 1 层（项目根文档）

## 项目概述

- **项目名称**：fengchi
- **模式**：full
- **状态**：已完成 OSpec 初始化
- **简介**：基于 DPDK 的微秒级行情解析引擎（原型），使用 C++23 / xmake / simdjson / DPDK / iTick WebSocket

## 技术栈

- cpp23
- xmake
- dpdk
- simdjson
- gtest
- benchmark
- prometheus-cpp
- ixwebsocket

## 项目架构

```
┌─────────────────────────────────────────┐
│  source（数据接入：WebSocket / DPDK）   │
├─────────────────────────────────────────┤
│  parser（协议解析：simdjson JSON）      │
├─────────────────────────────────────────┤
│  transport（无锁 SPSC Ring）              │
├─────────────────────────────────────────┤
│  consumer（下游消费）                    │
├─────────────────────────────────────────┤
│  telemetry（Prometheus 可观测性）        │
└─────────────────────────────────────────┘
```

## 目录导航

- 文档中心：[docs/SKILL.md](docs/SKILL.md)
- AI 指南：[for-ai/ai-guide.md](for-ai/ai-guide.md)
- 模块技能：`src/<module>/SKILL.md`

## 插件阻断

- 开始推进 active change 前先读取 `.skillrc`。
- 如果项目启用了 Stitch，且当前 change 激活了 `stitch_design_review`，先检查 `changes/active/<change>/artifacts/stitch/approval.json`。
- 当 Stitch 审批缺失或状态不是 `approved` 时，视为 change 仍被阻断，先完成设计审核再继续。
