# prometheus-cpp 可选依赖构建注意

## 现象

`xmake` 默认把 `prometheus-cpp` 声明为可选依赖。若系统未安装该库，编译 `src/telemetry/metrics_registry.cpp` 时会因找不到 `<prometheus/counter.h>` 而失败。

## 根因

Arch Linux 官方仓库没有 `prometheus-cpp` 包，项目使用 xmake-repo 拉取源码构建。首次构建时需要下载 `prometheus-cpp` 及其依赖 `civetweb`。

## 解决命令

让 xmake 自动从 xmake-repo 安装：

```bash
xrepo install -y prometheus-cpp
```

或在 `xmake.lua` 中去掉 `system = true`：

```lua
add_requires("prometheus-cpp", {optional = true})
```

然后再执行：

```bash
xmake f -c
xmake
```

## 代码兼容

`include/fengchi/telemetry/metrics_registry.hpp` 使用 `__has_include` 探测 `<prometheus/counter.h>`。如果该头文件不存在，代码会退化为只保留内存计数器，不启动 HTTP 拉取端点，仍可正常编译和运行单元测试。

## 相关文件

- `xmake.lua`
- `include/fengchi/telemetry/metrics_registry.hpp`
- `src/telemetry/metrics_registry.cpp`
