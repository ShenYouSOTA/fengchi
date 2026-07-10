# DPDK 源同时负责 EAL、端口、消息分发

## 现象

`DpdkPcapSource` 最初混合了三件事：

- 进程级 DPDK EAL 初始化（`rte_eal_init`）
- 端口/内存池配置（`rte_eth_dev_configure`、`rte_pktmbuf_pool_create` 等）
- WebSocket/DPDK 源共通的线程与消息分发

为了处理 EAL 只能初始化一次，实现里还出现了文件级全局原子变量 `g_eal_initialized`（`src/source/dpdk_pcap_source.cpp`），
让多个源实例或测试用例共享时非常脆弱。

## 根因

把不同抽象层级的职责塞进一个类，违反了单一职责。
DPDK 的 EAL 是进程级单例，端口是资源对象，消息源是业务对象，三者应该放在各自的 seams 上。

## 解决

拆成三个适配器：

1. **`DpdkEalContext`**：封装进程级 EAL 初始化，隐藏 `g_eal_initialized` 全局状态。
2. **`DpdkPcapPort`**：封装单个 `net_pcap` 虚拟端口的创建、启动、停止和接收。
3. **`DpdkPcapSource`**：只保留线程和消息分发，依赖前两个适配器。

抽出来后，`DpdkPcapSource::start()` 只需要：

```cpp
if (!eal_context_.initialize(cfg_)) return false;
if (!port_.start()) return false;
poll_thread_ = std::thread([this] { run_poll(); });
```

`run_poll()` 中接收也简化为 `port_.receive(mbufs, kBurstSize)`。

## 遇到的编译问题

拆分 EAL 初始化后编译报错：

```
‘rte_errno’ was not declared in this scope
‘rte_strerror’ was not declared in this scope
```

需要在 `dpdk_eal_context.cpp` 中显式包含 `<rte_errno.h>`，
原来文件混在 `dpdk_pcap_source.cpp` 里时通过其他 DPDK 头文件间接拿到了该声明。

## 解决命令

```bash
xmake -r -y
xmake test -v
```

`xmake.lua` 中对 DPDK 相关文件使用统一通配符：

```lua
add_files("src/source/*.cpp|dpdk_*.cpp")
add_files("src/source/dpdk_*.cpp", {cxflags = "-mssse3"})
```

## 相关文件

- `include/fengchi/source/dpdk_eal_context.hpp`
- `src/source/dpdk_eal_context.cpp`
- `include/fengchi/source/dpdk_pcap_port.hpp`
- `src/source/dpdk_pcap_port.cpp`
- `include/fengchi/source/dpdk_pcap_source.hpp`
- `src/source/dpdk_pcap_source.cpp`
- `xmake.lua`
