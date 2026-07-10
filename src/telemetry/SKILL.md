---
name: telemetry
---

# telemetry 模块

`fengchi` 的可观测性层。负责采集并暴露核心链路指标，目前基于 Prometheus pull 模式。

## 职责边界

- 封装 `prometheus-cpp` 的 Registry 与 Exposer，提供与核心路径解耦的指标接口。
- 记录 source、parser、transport、consumer 各阶段的关键指标。
- 当 `prometheus-cpp` 不可用时自动降级为内存计数器，保证代码仍可编译和测试。
- 不实现 tracing 或 Push Gateway；后续按需求可扩展。

## 核心类型

| 类型 | 位置 | 说明 |
|------|------|------|
| `MetricsRegistry` | `include/fengchi/telemetry/metrics_registry.hpp` | 指标注册与暴露入口 |
| `TelemetryCounters` | `include/fengchi/telemetry/metrics_registry.hpp` | 内存计数器聚合（测试与降级用） |

## 指标列表

| 指标名 | 类型 | 说明 |
|--------|------|------|
| `fengchi_packets_received_total` | Counter | source 收到原始报文数 |
| `fengchi_packets_consumed_total` | Counter | consumer 成功处理数 |
| `fengchi_parse_failures_total` | Counter | 解析失败数 |
| `fengchi_enqueue_drops_total` | Counter | ring 满丢包数 |
| `fengchi_parse_latency_us` | Histogram | 单次解析耗时（微秒） |
| `fengchi_ring_usage_ratio` | Gauge | SPSC ring 使用率（0..1） |
| `fengchi_websocket_reconnects_total` | Counter | WebSocket 重连事件数（不含首次连接） |

## 当前实现

- 文件：`src/telemetry/metrics_registry.cpp`
- 头文件：`include/fengchi/telemetry/metrics_registry.hpp`
- 依赖：`prometheus-cpp`（可选，通过 xrepo 安装）
- 默认暴露地址：`0.0.0.0:9090/metrics`

## 使用示例

```cpp
#include "fengchi/telemetry/metrics_registry.hpp"

fengchi::MetricsRegistry telemetry;
(void)telemetry.start();
telemetry.record_packet_received();
telemetry.record_parse_latency_us(4.2);
telemetry.record_ring_usage_ratio(0.1);
```

`Pipeline` 与 `ITickWebSocketSource` 均支持可选注入 `MetricsRegistry*`。

## 设计约定

- 热路径只调用原子计数器与无锁的 Prometheus 指标方法，不持有互斥锁。
- `MetricsRegistry` 构造时不启动 HTTP 服务器，调用 `start()` 后才开始暴露。
- 指标接口对 `prometheus-cpp` 头文件做 `__has_include` 探测，缺失时退化。

## 测试

- 单元测试：`tests/telemetry_test.cpp`
- 运行：
  ```bash
  xmake test
  ```

## 可观测性配置

- Grafana dashboard：`configs/grafana/dashboard.json`
- Prometheus scrape 配置：`configs/prometheus/prometheus.yml`

## 后续可扩展

- OpenTelemetry OTLP exporter（tracing / metrics）。
- 按 symbol 或 data type 打标签的多维指标。
- 拉取端点的认证与 TLS。
