# clangd 找不到 fengchi/xxx 头文件

## 现象

编辑器（VS Code / Neovim + clangd）里打开 `benchmarks/bench_main.cpp` 时，报大量类似错误：

```
'fengchi/common/raw_message.hpp' file not found
Unknown type name 'RawMessageView'
Use of undeclared identifier 'SubscriptionType'
```

但 `xmake` 本身能正常编译。

## 根因

clangd 不了解 xmake 的 include 路径。`xmake.lua` 里写了 `add_includedirs("src", "include")`，
但 LSP 没有主动读取 xmake.lua，需要一份 `compile_commands.json` 告诉它每个文件的编译参数。

## 解决

生成 `compile_commands.json`：

```bash
xmake project -k compile_commands --lsp=clangd
```

已经在 `Justfile` 里自动化：

- `just compile-commands` — 单独生成
- `just config-debug` / `just config-release` — 配置后自动生成
- `just dev` — 一键配置、构建、生成

## 相关文件

- `Justfile`
- `.gitignore`（已排除 `compile_commands.json`）
- `.github/workflows/ci.yml`
