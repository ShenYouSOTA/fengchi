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
- `parser` 模块通过 `IParser::parse(const RawMessageView&)` 返回 `ParseResult`（`std::expected<MarketDataPacket, ParseError>`），向 `transport` / `consumer` 层暴露结构化行情数据。

## 模块 API 文档

- `src/source/SKILL.md`
- `src/parser/SKILL.md`
- `src/transport/SKILL.md`
- `src/consumer/SKILL.md`
- `include/fengchi/source/source_config.hpp`
- `include/fengchi/source/dpdk_source_config.hpp`
- `include/fengchi/source/itick_websocket_source.hpp`
- `include/fengchi/source/dpdk_pcap_source.hpp`
- `include/fengchi/source/dpdk_packet_utils.hpp`
- `include/fengchi/common/raw_message.hpp`
- `include/fengchi/common/market_data.hpp`
- `include/fengchi/parser/iparser.hpp`
- `include/fengchi/parser/json_parser.hpp`
- `include/fengchi/transport/spsc_ring.hpp`
- `include/fengchi/consumer/consumer.hpp`
- `include/fengchi/consumer/print_consumer.hpp`
