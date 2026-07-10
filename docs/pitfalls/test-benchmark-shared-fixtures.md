# 测试和 benchmark 里重复造 pcap / RawMessageView

## 现象

`tests/dpdk_source_test.cpp` 和 `benchmarks/bench_main.cpp` 都各自手写了一套逻辑：

- 用 `RawMessageView view; view.data = ...` 的方式把 `string_view` 转成 `RawMessageView`
- 用硬编码的字节拼接构造 Ethernet/IPv4/UDP 测试包
- `tests/dpdk_source_test.cpp` 还单独实现了 `write_test_pcap()`，和 `scripts/generate_replay_pcap.py` 的报文构造逻辑重复

## 根因

测试/基准代码没有自己的共享工具库，每个测试文件都按需复制辅助函数。调整报文格式（例如改端口、加 VLAN tag）时要在多个地方同步修改。

## 解决

新增 `fengchi/testing` 命名空间下的共享辅助模块：

- `include/fengchi/testing/raw_message_helpers.hpp`：提供 `make_view()`
- `include/fengchi/testing/pcap_builder.hpp` + `src/testing/pcap_builder.cpp`：提供 `build_udp_packet()` 和 `write_pcap()`

`xmake.lua` 中为 `fengchi-test` 和 `fengchi-bench` 增加 `src/testing/pcap_builder.cpp`，主程序 `fengchi` 不需要。

重构后测试和 benchmark 都通过统一接口生成 fixture：

```cpp
const auto packet = testing::build_udp_packet(payload);
const auto view   = extract_udp_payload(packet.data(), packet.size());

testing::write_pcap("/tmp/fengchi_dpdk_test.pcap", payloads);
```

## 注意

C++ 辅助模块只覆盖测试和 benchmark 需求。生产级 pcap 生成脚本 `scripts/generate_replay_pcap.py` 仍然保持独立，
因为它面向压测和外部工具链，需要更多 CLI 选项和可配置字段。

## 相关文件

- `include/fengchi/testing/raw_message_helpers.hpp`
- `include/fengchi/testing/pcap_builder.hpp`
- `src/testing/pcap_builder.cpp`
- `tests/dpdk_source_test.cpp`
- `benchmarks/bench_main.cpp`
- `xmake.lua`
