# fengchi 测试策略

本目录包含 `fengchi` 的单元测试、集成测试与端到端测试。测试框架使用 Google Test，构建系统使用 xmake。

## 测试目标

- 核心路径（parser、transport、consumer）必须可本地、无网络运行。
- WebSocket 相关测试使用本地 `ixwebsocket::WebSocketServer` 模拟服务端，不依赖外部网络。
- DPDK 测试使用 `net_pcap` 虚拟 PMD 与本地 pcap 文件，作为独立进程运行，避免 EAL 全局状态污染其他测试。
- 尽量减少 `std::this_thread::sleep_for`，改用 `WaitUntil` 轮询或 `condition_variable` 等待事件。

## 目录结构

| 路径 | 说明 |
|------|------|
| `tests/*.cpp` | 测试用例源文件 |
| `tests/testing/` | 测试专用公共 helper（仅测试目标可见） |
| `tests/test_main.cpp` | gtest 入口 |
| `include/fengchi/testing/` | 生产代码也可使用的测试工具（如 `pcap_builder`） |

## 测试 helper

- `tests/testing/wait_utils.hpp`：`WaitUntil(predicate, timeout)` 轮询等待。
- `tests/testing/parse_helpers.hpp`：`ParseOk` / `ParseError` 统一解析断言。
- `tests/testing/temp_file.hpp`：RAII 临时文件，析构自动删除。
- `tests/testing/mock_source.hpp`：用于 Pipeline 测试的 `ISource` mock。
- `tests/testing/mock_parser.hpp`：用于 Pipeline 测试的 `IParser` mock。
- `tests/testing/expected_matchers.hpp`：`std::expected` 的 gmock matcher（可选）。

## 运行测试

### 默认测试（非 DPDK）

```bash
xmake test
# 或
xmake run fengchi-test
```

### 过滤 DPDK 测试（兼容旧命令）

`fengchi-test` 目标已不包含 DPDK 测试文件，以下命令等效：

```bash
xmake run fengchi-test --gtest_filter=-*Dpdk*
```

### 单独运行 DPDK 测试

```bash
xmake run fengchi-dpdk-test
```

DPDK 测试需要本地存在 DPDK 环境与 `/tmp/dpdk/rte/mp_socket` 可写（DPDK 默认多进程 socket 路径）。

### 运行单个测试

```bash
xmake run fengchi-test --gtest_filter=JsonParser.ParseTick
xmake run fengchi-dpdk-test --gtest_filter=DpdkPcapSource.ReplaysPcapAndDeliversPayloads
```

## 测试分类

| 测试文件 | 类型 | 是否需要外部资源 |
|----------|------|------------------|
| `parser_test.cpp` | 单元测试 | 否 |
| `transport_test.cpp` | 单元测试 | 否 |
| `consumer_test.cpp` | 单元测试 | 否 |
| `config_test.cpp` | 单元测试 | 否 |
| `raw_message_test.cpp` | 单元测试 | 否 |
| `source_itick_test.cpp` | 单元测试 | 否 |
| `source_itick_integration_test.cpp` | 集成测试 | 本地 WebSocket 服务 |
| `websocket_failure_test.cpp` | 失败路径集成测试 | 本地 WebSocket 服务 |
| `pipeline_test.cpp` | 端到端测试 | 否 |
| `dpdk_source_test.cpp` | 集成测试 | DPDK 环境 |

## 新增测试

1. 在 `tests/` 新增 `*_test.cpp` 文件。
2. 若新测试依赖 DPDK，请放到 `dpdk_source_test.cpp` 或创建新的 DPDK-only 文件，并加入 `fengchi-dpdk-test` target。
3. 若测试文件间需要共享 helper，优先放到 `tests/testing/`。
4. 异步等待优先使用 `WaitUntil` 或 `condition_variable`，避免 `sleep_for` 作为唯一同步手段。

## 注意事项

- DPDK EAL 是进程级单例，同一进程内无法重置。因此 DPDK 失败路径测试使用 `fork()` 在子进程中验证，避免污染父进程。
- `TempFile` 在析构时删除文件，确保测试后 `/tmp` 无残留。
- `Pipeline` 的 `stop()` 支持从其他线程调用，会提前唤醒 `run_for()` 的等待，便于测试快速结束。
