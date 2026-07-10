# 数据源接口与管道编排重复

## 现象

`src/main.cpp` 中 `run_websocket_pipeline` 和 `run_dpdk_pcap_pipeline` 几乎复制了同一套逻辑：

- 创建源、解析器、ring、消费者
- 设置消息回调（计数 → parse → enqueue）
- 启动源、订阅、启消费线程、sleep、停止、打印计数

两个源类 `ITickWebSocketSource` 和 `DpdkPcapSource` 都有 `start/stop/subscribe/set_message_handler/running`，
却没有公共接口，导致调用方只能分别写两套编排。

## 根因

早期实现直接把两种运行模式的完整流程写在 `main.cpp` 里，源对象本身没有抽象接口。
随着模式增多，main 函数会不断复制粘贴同一套编排代码。

## 解决

引入两个新的 seams：

1. **`ISource` 接口**（`include/fengchi/source/isource.hpp`）：统一所有数据源的行为面。
2. **`Pipeline` 编排器**（`include/fengchi/pipeline/pipeline.hpp`）：把源 → 解析 → ring → 消费者的完整生命周期封装成单一 `run_for()` 调用。

重构后 `main.cpp` 只剩适配器选择和命令行解析：

```cpp
ITickWebSocketSource source(cfg);
JsonParser           parser;
Ring                 ring;
PrintConsumer        consumer{1};
Pipeline             pipeline(source, parser, ring, consumer);
pipeline.run_for(std::chrono::seconds{90}, cfg.symbols, cfg.types);
```

## 验证

```bash
xmake -r -y
xmake test -v
```

## 相关文件

- `include/fengchi/source/isource.hpp`
- `include/fengchi/pipeline/pipeline.hpp`
- `src/main.cpp`
- `include/fengchi/source/itick_websocket_source.hpp`
- `include/fengchi/source/dpdk_pcap_source.hpp`
