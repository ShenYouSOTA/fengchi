# AGENTS.md

## Project
**coro-vllm** — a C++23 OpenAI-compatible serving frontend for vLLM. The Python wrapper (`python/wrapper.py`) owns the vLLM engine; the C++ binary owns the HTTP frontend and talks to the wrapper over ZMQ+msgpack.

Resume positioning: high-performance LLM serving frontend written in Modern C++; evaluated against stock vLLM on TTFT/TPOT/throughput. Not a provider-routing gateway — this replaces the HTTP + request-management layer of a production inference engine.

## Build system
- Use **xmake** exclusively. Do not add CMake, Make, or ninja files.
- Target language: **C++23** (`set_languages("c++23")` in `xmake.lua`).
- Keep `xmake.lua` the single source of truth for targets, flags, deps, and tests.

## Layout & entrypoints
- C++ executable entrypoint: `src/main.cpp`.
- C++ server/library code: `src/` subdirectories (e.g., `src/http/`, `src/zmq/`, `src/openai/`, `src/metrics/`).
- Python engine wrapper: `python/wrapper.py`.
- Prefer modern C++ modules/imports where xmake and the toolchain support them; fall back to headers under `include/` only when needed.

## Common commands
```bash
xmake              # build
xmake -r           # rebuild
xmake run          # build and run the C++ frontend
xmake test         # run test targets
xmake f -m debug   # configure debug build
xmake f -m release # configure release build
xmake clean        # clean build artifacts
```

Python wrapper:
```bash
python python/wrapper.py --model meta-llama/Llama-3.1-8B-Instruct --zmq-port 5555
```

## Toolchain
- Requires a compiler with full C++23 support (GCC >= 13, Clang >= 16, or latest MSVC).
- Default to the system compiler. To pin: `xmake f --toolchain=gcc` or `--toolchain=clang`.
- vLLM and PyTorch are managed outside xmake via the Python wrapper.

## Dependencies & conventions
- Add C++ third-party packages via `add_requires(...)` + `add_packages(...)` in `xmake.lua`, not vendored copies. Expected deps: `cppzmq`, `msgpack-cxx`, `asio` (or `boost`), `nlohmann_json`.
- Do not commit `build/` or `.xmake/` directories.
- Do not commit Python virtual environments or model weights.
- Keep the C++ HTTP bootstrap and request-handling wiring explicit in `src/main.cpp` or a dedicated `src/server/` module.

## Evaluation
- Baseline: `vllm serve <model> --port 8000`, then run `vllm-bench` or `genai-bench`.
- Your solution: start the Python wrapper, start the C++ frontend on port 8000, run the same benchmark with the same model and GPU.
- Compare TTFT, TPOT, throughput, and frontend CPU/memory usage.
- Run only one server at a time to keep GPU memory and ports clean.
- Capture numbers in a `benchmarks/` README or CSV; do not rely on console logs alone.

## ZMQ protocol
- C++ frontend is a ZMQ **DEALER** client.
- Python wrapper binds a ZMQ **ROUTER** socket.
- Messages are msgpack-encoded `EngineCoreRequest` / `EngineCoreOutput` structs; each request is routed by `request_id`.
