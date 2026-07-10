---
name: parser
---

# parser 模块

`fengchi` 的协议解析层。负责把 `source` 模块交付的原始报文（目前为 iTick JSON）转换为统一的领域结构体 `MarketDataPacket`，供 `transport`、`consumer`、`telemetry` 等下游模块消费。

## 职责边界

- 实现协议无关的 `IParser` 接口，为后续接入 ITCH 等二进制协议预留扩展点。
- 将 iTick 的 JSON tick / quote / depth / kline 报文解析为统一类型。
- 对非法报文、字段缺失、超大报文等边界情况返回明确错误码，不崩溃。
- 当前为单线程同步解析；暂不实现多线程 parser 流水线。

## 核心类型

| 类型 | 位置 | 说明 |
|------|------|------|
| `MarketDataPacket` | `include/fengchi/common/market_data.hpp` | 统一行情数据包，内含 `std::variant` 载荷与纳秒级到达时间戳 |
| `TickData` | `include/fengchi/common/market_data.hpp` | 逐笔成交：symbol、last_price、volume、timestamp、trade_side 等 |
| `QuoteData` | `include/fengchi/common/market_data.hpp` | Level 1 报价：open/high/low/close、change、turnover 等 |
| `DepthData` | `include/fengchi/common/market_data.hpp` | 订单簿：asks / bids 列表 |
| `KlineData` | `include/fengchi/common/market_data.hpp` | K 线：OHLCV、interval（如 `kline@1`） |
| `ParseError` | `include/fengchi/common/market_data.hpp` | 解析错误码：EmptyInput、InvalidJson、MissingType 等 |
| `ParseResult` | `include/fengchi/common/market_data.hpp` | `std::expected<MarketDataPacket, ParseError>` |
| `IParser` | `include/fengchi/parser/iparser.hpp` | 抽象解析器接口，`parse(const RawMessageView&)` |
| `JsonParser` | `include/fengchi/parser/json_parser.hpp` | 基于 simdjson 的 iTick JSON 解析实现 |

## 当前实现

### JsonParser

- 文件：`src/parser/json_parser.cpp`
- 头文件：`include/fengchi/parser/json_parser.hpp`
- 依赖：`simdjson`（系统包）
- 支持类型：tick、quote、depth、kline（含 `kline@N` 间隔）
- 默认最大报文大小：1 MiB（可配置）

使用示例：

```cpp
#include "fengchi/parser/json_parser.hpp"

fengchi::JsonParser parser;
auto result = parser.parse(R"({"code":1,"data":{"s":"AAPL","type":"quote","ld":225.0}})");
if (result) {
    const auto& quote = std::get<fengchi::QuoteData>(result->data);
    // consume quote
}
```

运行入口见 `src/main.cpp`：

```bash
xmake run fengchi -- <token> [symbol]
```

## 设计约定

- 所有解析器实现必须继承 `IParser` 并提供 `parse(const RawMessageView&)`。
- 解析器实现应为线程安全且可重入，避免在热路径上持有锁。
- 解析器不拥有原始报文；回调结束后视图失效，实现需复制待保留字段。
- 公共数据模型优先放在 `include/fengchi/common/`，与 `RawMessageView` 保持一致。

## 测试与性能

- 单元测试：`tests/parser_test.cpp`，使用 `tests/testing/parse_helpers.hpp` 中的 `ParseOk` / `ParseError` 辅助函数。
- 微基准：`benchmarks/bench_main.cpp` 中的 `BM_Parse*WithJsonParser`
- 运行：
  ```bash
  xmake test
  xmake run fengchi-test --gtest_filter=JsonParser.*
  xmake run fengchi-bench
  ```

## 后续可扩展

- 二进制协议解析器（ITCH、Ouch 等）实现 `IParser` 接口。
- 引入预分配 arena / 固定缓冲区，减少 simdjson 的 padded_string 拷贝。
- 协议版本字段与 schema 校验，以支持多网关格式共存。
