# 协议构造 / JSON 字段读取逻辑无法单独测试

## 现象

- `ITickWebSocketSource` 的 subscribe/ping 报文构造是私有方法（`build_subscribe_message`、`json_escape`），
`tests/source_itick_test.cpp` 为了验证它们，不得不复制一份几乎相同的逻辑写成测试辅助函数。
- `JsonParser` 里有一组通用 simdjson 字段读取辅助函数（`read_string`、`read_double` 等），
埋在 `json_parser.cpp` 的匿名命名空间中，无法被其他解析器或测试复用。

## 根因

业务逻辑和工具逻辑混在实现类内部，没有放在独立的 seams 上，导致测试只能复制代码来“绕过”访问限制。

## 解决

1. 抽出 **`ITickProtocol`**（`include/fengchi/source/itick_protocol.hpp`）：
   - 公开 `subscribe(symbols, types)` 和 `ping(ts_ms)`
   - `ITickWebSocketSource` 构造一个 `ITickProtocol` 成员并用它生成报文
   - 测试直接调用 `ITickProtocol`，无需复制逻辑

2. 抽出 **`json_field_reader`**（`include/fengchi/parser/json_field_reader.hpp`）：
   - 提供 `read_string` / `read_double` / `read_int64` / `read_uint64` / `read_uint8` / `read_symbol_region_exchange`
   - `JsonParser` 通过 `using` 引入后复用，自身只保留业务映射

## 验证

```bash
xmake -r -y
xmake test -v
```

## 相关文件

- `include/fengchi/source/itick_protocol.hpp`
- `src/source/itick_protocol.cpp`
- `include/fengchi/source/itick_websocket_source.hpp`
- `src/source/itick_websocket_source.cpp`
- `tests/source_itick_test.cpp`
- `include/fengchi/parser/json_field_reader.hpp`
- `src/parser/json_field_reader.cpp`
- `src/parser/json_parser.cpp`
