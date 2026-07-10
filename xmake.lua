set_project("fengchi")
set_version("0.1.0")
set_languages("c++23")
set_warnings("allextra", "error")

-- Keep build artifacts out of source tree
set_targetdir("$(builddir)/bin")
set_objectdir("$(builddir)/obj")

-- Dependencies: prefer system packages on Arch Linux / cloud VMs
add_requires("dpdk", {system = true})
add_requires("simdjson", {system = true})
add_requires("gtest", {system = true})
add_requires("benchmark", {system = true})
add_requires("ixwebsocket", {configs = {ssl = "openssl", use_tls = true}})

-- Prometheus is optional in early phases
add_requires("prometheus-cpp", {optional = true})

-- Main executable
target("fengchi")
    set_kind("binary")
    add_files("src/main.cpp")
    add_files("src/source/*.cpp|dpdk_*.cpp")
    add_files("src/source/dpdk_*.cpp", {cxflags = "-mssse3"})
    add_files("src/parser/*.cpp")
    add_files("src/consumer/*.cpp")
    add_files("src/telemetry/*.cpp")
    add_includedirs("src", "include")
    add_packages("dpdk", "simdjson")
    add_packages("prometheus-cpp")
    add_packages("ixwebsocket")

-- Unit tests (non-DPDK).  DPDK EAL is process-wide global state, so DPDK
-- tests live in a separate target to avoid state pollution and slow CI.
target("fengchi-test")
    set_kind("binary")
    set_default(false)
    add_files("tests/*.cpp|dpdk_source_test.cpp")
    add_files("src/source/*.cpp|dpdk_*.cpp")
    add_files("src/source/dpdk_*.cpp", {cxflags = "-mssse3"})
    add_files("src/parser/*.cpp")
    add_files("src/consumer/*.cpp")
    add_files("src/telemetry/*.cpp")
    add_files("src/testing/pcap_builder.cpp")
    add_includedirs("src", "include", "tests")
    add_packages("dpdk", "simdjson", "gtest")
    add_packages("prometheus-cpp")
    add_packages("ixwebsocket")
    add_tests("default")

-- DPDK tests run as a separate process.  They are not part of the default
-- test group so that `xmake test` does not require a DPDK environment.
target("fengchi-dpdk-test")
    set_kind("binary")
    set_default(false)
    add_files("tests/dpdk_source_test.cpp")
    add_files("tests/test_main.cpp")
    add_files("src/source/*.cpp|dpdk_*.cpp")
    add_files("src/source/dpdk_*.cpp", {cxflags = "-mssse3"})
    add_files("src/parser/*.cpp")
    add_files("src/consumer/*.cpp")
    add_files("src/telemetry/*.cpp")
    add_files("src/testing/pcap_builder.cpp")
    add_includedirs("src", "include", "tests")
    add_packages("dpdk", "simdjson", "gtest")
    add_packages("prometheus-cpp")
    add_packages("ixwebsocket")
    add_tests("dpdk")

-- Micro-benchmarks
target("fengchi-bench")
    set_kind("binary")
    add_files("benchmarks/*.cpp")
    add_files("src/source/*.cpp|dpdk_*.cpp")
    add_files("src/source/dpdk_*.cpp", {cxflags = "-mssse3"})
    add_files("src/parser/*.cpp")
    add_files("src/consumer/*.cpp")
    add_files("src/telemetry/*.cpp")
    add_files("src/testing/pcap_builder.cpp")
    add_includedirs("src", "include")
    add_packages("dpdk", "simdjson", "benchmark")
    add_packages("prometheus-cpp")
    add_packages("ixwebsocket")
