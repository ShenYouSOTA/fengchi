---
name: api-overview
title: "fengchi API 总览"
tags: ["project", "api", "overview"]
---

# API 总览

## 项目

- **项目名称**：fengchi

## API 边界

- `source` 模块通过回调 `void(const RawMessageView&)` 向 `parser` / `transport` 层暴露原始报文。

## 模块 API 文档

- `src/source/SKILL.md`
- `include/fengchi/source/source_config.hpp`
- `include/fengchi/source/itick_websocket_source.hpp`
- `include/fengchi/common/raw_message.hpp`
