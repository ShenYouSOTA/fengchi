# fengchi (风驰) — Justfile
#
# Commands for local development on WSL2 / Arch Linux.
# Use `just --list` to see available recipes.
set dotenv-load := false
set shell := ["/bin/bash", "-cu"]

# Project directories
src_dirs := "src tests benchmarks include"
build_dir := "build"

# Default recipe: show available commands

default:
    @just --list

# -----------------------------------------------------------------------------
# Environment setup
# -----------------------------------------------------------------------------

# Install system dependencies on Arch Linux
setup-deps-arch:
    sudo pacman -Syu --noconfirm
    sudo pacman -S --needed --noconfirm \
        base-devel git just \
        gcc gdb cmake meson ninja xmake \
        dpdk simdjson gtest benchmark \
        libpcap numactl clang clang-format clang-tools-extra

# Install system dependencies on Debian / Ubuntu
setup-deps-ubuntu:
    sudo apt-get update
    sudo apt-get install -y \
        build-essential git just \
        gcc g++ gdb cmake meson ninja-build \
        libdpdk-dev libsimdjson-dev libgtest-dev libbenchmark-dev \
        libpcap-dev libnuma-dev \
        clang clang-format clang-tidy
    curl -fsSL https://xmake.io/shget.text | bash

# Convenience alias: Arch is the current default dev environment
setup-deps: setup-deps-arch

# Configure hugepages for DPDK (temporary until reboot)
setup-hugepages:
    #!/bin/bash
    set -euo pipefail
    echo "Allocating 512 x 2 MB hugepages..."
    sudo sysctl -w vm.nr_hugepages=512
    sudo mkdir -p /dev/hugepages
    if ! mountpoint -q /dev/hugepages; then
        sudo mount -t hugetlbfs nodev /dev/hugepages
    fi
    echo ""
    echo "Current hugepage status:"
    grep -E 'HugePages|Hugepagesize' /proc/meminfo

# Release hugepages (safe; nothing is persisted)
teardown-hugepages:
    #!/bin/bash
    set -euo pipefail
    echo "Releasing hugepages..."
    if mountpoint -q /dev/hugepages; then
        sudo umount /dev/hugepages
    fi
    sudo sysctl -w vm.nr_hugepages=0
    echo ""
    echo "Current hugepage status:"
    grep -E 'HugePages|Hugepagesize' /proc/meminfo

# Check current hugepage status
show-hugepages:
    grep -E 'HugePages|Hugepagesize' /proc/meminfo

# -----------------------------------------------------------------------------
# Build
# -----------------------------------------------------------------------------

# Configure xmake for debug build and refresh LSP database
config-debug:
    xmake f -m debug -y
    just compile-commands

# Configure xmake for release build and refresh LSP database
config-release:
    xmake f -m release -y
    just compile-commands

# Generate compile_commands.json for clangd / LSP
compile-commands:
    xmake project -k compile_commands --lsp=clangd

# One-shot dev setup: configure debug, build, refresh LSP database
dev:
    just config-debug build compile-commands

# Build the project
build:
    xmake

# Rebuild from scratch
rebuild:
    xmake -r

# Clean build artifacts
clean:
    xmake clean

# Clean everything including xmake cache
distclean:
    xmake clean
    rm -rf .xmake build .cache compile_commands.json

# -----------------------------------------------------------------------------
# Run & test
# -----------------------------------------------------------------------------

# Run the main executable (requires hugepages for DPDK path)
run *ARGS:
    xmake run fengchi -- {{ARGS}}

# Run the local CI pipeline (same script used by GitHub Actions)
ci:
    ./scripts/ci.sh

# Run xmake built-in syntax check (no external toolchain required)
check:
    xmake check syntax

# Run all test targets
test:
    xmake test

# Run Google Benchmark suite
bench:
    xmake run fengchi-bench

# -----------------------------------------------------------------------------
# Code quality
# -----------------------------------------------------------------------------

# Format C++ sources with clang-format (if available)
format:
    #!/bin/bash
    if command -v clang-format &> /dev/null; then
        find {{src_dirs}} -type f \( -name '*.cpp' -o -name '*.h' -o -name '*.hpp' \) \
            -exec clang-format -i {} +
    else
        echo "clang-format not installed; skipping format"
    fi

# Check formatting without modifying files
lint:
    #!/bin/bash
    set -euo pipefail
    if ! command -v clang-format &> /dev/null; then
        echo "clang-format not installed; skipping lint"
        exit 0
    fi
    find {{src_dirs}} -type f \( -name '*.cpp' -o -name '*.h' -o -name '*.hpp' \) \
        -exec clang-format --dry-run --Werror {} +

# Run clang-tidy (requires compile_commands.json)
tidy:
    #!/bin/bash
    if ! command -v clang-tidy &> /dev/null; then
        echo "clang-tidy not installed; skipping tidy"
        exit 0
    fi
    if [ ! -f compile_commands.json ]; then
        echo "compile_commands.json not found; run 'just compile-commands' first"
        exit 1
    fi
    find {{src_dirs}} -type f \( -name '*.cpp' -o -name '*.h' -o -name '*.hpp' \) \
        -exec clang-tidy -p compile_commands.json {} +

# -----------------------------------------------------------------------------
# Cloud / remote (placeholders)
# -----------------------------------------------------------------------------

# Variables for cloud deployment; override via env or just --set
remote_host := env_var_or_default("FENGCHI_REMOTE_HOST", "")
remote_user := env_var_or_default("FENGCHI_REMOTE_USER", "root")
remote_path := env_var_or_default("FENGCHI_REMOTE_PATH", "/opt/fengchi")

# Sync repository to remote host and build there
deploy: _check-remote
    #!/bin/bash
    set -euo pipefail
    rsync -avz --exclude='.xmake' --exclude='build' --exclude='.cache' \
        --exclude='compile_commands.json' \
        ./ {{remote_user}}@{{remote_host}}:{{remote_path}}
    ssh {{remote_user}}@{{remote_host}} "cd {{remote_path}} && just setup-deps setup-hugepages config-release build test"

_check-remote:
    #!/bin/bash
    if [ -z "{{remote_host}}" ]; then
        echo "Set FENGCHI_REMOTE_HOST to use cloud recipes"
        exit 1
    fi
