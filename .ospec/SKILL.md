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

OSpec 已初始化协议壳和基础项目知识文档，后续可结合仓库实际方向继续细化架构。

## 目录导航

- 文档中心：[docs/SKILL.md](docs/SKILL.md)
- AI 指南：[for-ai/ai-guide.md](for-ai/ai-guide.md)
- 可选知识地图：`knowledge/src/SKILL.md`、`knowledge/tests/SKILL.md`

## 插件阻断

- 开始推进 active change 前先读取 `.skillrc`。
- 如果项目启用了 Stitch，且当前 change 激活了 `stitch_design_review`，先检查 `changes/active/<change>/artifacts/stitch/approval.json`。
- 当 Stitch 审批缺失或状态不是 `approved` 时，视为 change 仍被阻断，先完成设计审核再继续。
