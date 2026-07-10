# fengchi 踩坑档案

记录开发、构建、CI 过程中踩过的坑和对应的解决方案。每个档案应该只聚焦一个具体问题，保持简洁，方便后续 agent / 开发者快速定位。

## 当前条目

- [clangd 找不到 fengchi/xxx 头文件](./compile-commands-for-clangd.md)
- [数据源接口与管道编排重复](./extract-source-seam-pipeline.md)
- [DPDK 源同时负责 EAL、端口、消息分发](./dpdk-eal-port-separation.md)
- [协议构造 / JSON 字段读取逻辑无法单独测试](./extract-testable-protocol-json-helpers.md)
- [测试和 benchmark 里重复造 pcap / RawMessageView](./test-benchmark-shared-fixtures.md)

## 新增条目的原则

- 一事一文，标题尽量描述症状。
- 必须包含：现象、根因、解决命令、相关文件。
- 如果已经通过脚本 / 配置自动化，说明对应的 recipe 或 workflow。
