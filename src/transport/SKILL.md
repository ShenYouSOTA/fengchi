---
name: transport
---

# transport 模块

`fengchi` 的无锁数据总线层。负责在 Parser 与 Consumer 之间提供低开销、线程安全的数据流转通道。

## 职责边界

- 提供固定容量、无锁的 SPSC（Single-Producer Single-Consumer）Ring Buffer。
- 所有内存预分配，enqueue / dequeue 在热路径上无动态分配、无锁、无系统调用。
-  Producer 线程仅写 head，Consumer 线程仅写 tail；两者读对方的原子变量完成同步。
- 当前为单生产者单消费者；MPMC 与 DPDK `rte_ring` 集成属于后续 change。

## 核心类型

| 类型 | 位置 | 说明 |
|------|------|------|
| `SpscRing<T, Capacity>` | `include/fengchi/transport/spsc_ring.hpp` | 模板化无锁 SPSC ring，`Capacity` 必须为 2 的幂 |

## 接口

```cpp
template <typename T, std::size_t Capacity>
class SpscRing {
public:
    [[nodiscard]] bool enqueue(const T& item);       // full 时返回 false
    [[nodiscard]] bool try_dequeue(T& item);          // empty 时返回 false
    [[nodiscard]] bool empty() const noexcept;
    [[nodiscard]] bool full() const noexcept;
    [[nodiscard]] std::size_t size() const noexcept;
    [[nodiscard]] static constexpr std::size_t capacity() noexcept;
    [[nodiscard]] static constexpr std::size_t effective_capacity() noexcept;
};
```

- `effective_capacity() == Capacity - 1`，保留一个空位以区分 empty / full。
- `enqueue` 在写入元素后使用 `memory_order_release` 发布 head；`try_dequeue` 在读取元素前使用 `memory_order_acquire` 获取 head。

## 使用示例

```cpp
#include "fengchi/transport/spsc_ring.hpp"

fengchi::SpscRing<fengchi::MarketDataPacket, 1024> ring;

// Producer 线程
ring.enqueue(packet);

// Consumer 线程
fengchi::MarketDataPacket packet;
if (ring.try_dequeue(packet)) {
    // consume packet
}
```

## 当前实现

- 文件：`include/fengchi/transport/spsc_ring.hpp`（header-only 模板）
- 默认容量：由调用方通过模板参数指定；`src/main.cpp` 使用 65536。

## 测试与性能

- 单元测试：`tests/transport_test.cpp`，覆盖 SPSC ring 容量、enqueue/dequeue、满队列、wrap-around、多线程与并发 stop/drain 场景。
- Pipeline 端到端测试：`tests/pipeline_test.cpp`，验证 `message_count` / `parse_failure_count` / `enqueue_drop_count` 计数。
- 微基准：`benchmarks/bench_main.cpp` 中的 `BM_SpscRingSingleThreadEnqueueDequeue`、`BM_SpscRingTwoThreadTransfer`
- 运行：
  ```bash
  xmake test
  xmake run fengchi-test --gtest_filter=SpscRing.*:PipelineEndToEnd.*
  xmake run fengchi-bench
  ```

## 后续可扩展

- MPMC lock-free queue（无锁多生产者多消费者队列）。
- DPDK `rte_ring` 适配器：在 DPDK 数据面接入时复用同一 `MarketDataPacket` 抽象。
- 背压策略：当前直接 drop，未来可支持 block / 批量 flush / 优先级队列。
