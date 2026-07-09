---
name: consumer
---

# consumer 模块

`fengchi` 的下游消费层。负责从 transport 层（目前为 SPSC Ring）取出结构化行情数据并执行具体业务逻辑，如打印、计数、CSV 落盘、策略触发等。

## 职责边界

- 定义协议无关的 `IConsumer` 接口，接收 `MarketDataPacket`。
- 实现一个最小可运行 Consumer（`PrintConsumer`），用于 pipeline 联调与正确性验证。
- 在独立线程中从 Ring 中 dequeue 并调用 `on_data`；当 Ring 为空时调用 `on_idle`。
- 本模块不做复杂业务逻辑；后续可扩展 CSV 落盘、策略回调、持久化等。

## 核心类型

| 类型 | 位置 | 说明 |
|------|------|------|
| `IConsumer` | `include/fengchi/consumer/consumer.hpp` | 抽象接口：`on_data(const MarketDataPacket&)` / `on_idle()` |
| `PrintConsumer` | `include/fengchi/consumer/print_consumer.hpp` | 打印每个 packet 并计数，支持 print interval |

## 接口

```cpp
class IConsumer {
public:
    virtual void on_data(const MarketDataPacket& packet) = 0;
    virtual void on_idle() {}
};
```

## 使用示例

```cpp
#include "fengchi/consumer/print_consumer.hpp"

fengchi::PrintConsumer consumer{1}; // 打印每一条
consumer.on_data(packet);
```

## 当前实现

- 文件：`src/consumer/print_consumer.cpp`
- 头文件：`include/fengchi/consumer/print_consumer.hpp`
- 依赖：无第三方库

## 设计约定

- Consumer 实现不拥有 Ring 的所有权；由调用方传入引用。
- `on_data` 被调用时数据包已脱离 Ring，Consumer 可以安全地持有或复制字段。
- 打印类 Consumer 应支持关闭输出（`print_interval = 0`），便于只做计数验证。

## 测试与性能

- 单元测试：`tests/consumer_test.cpp`
- 运行：
  ```bash
  xmake test
  ```

## 后续可扩展

- CSV 文件 Consumer
- Prometheus 指标 Consumer
- 策略回调 Consumer（与交易信号模块集成）
