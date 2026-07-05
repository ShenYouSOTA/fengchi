# fengchi (风驰) — Justfile
#
# Commands for local development on WSL2 / Arch Linux.
# Use `just --list` to see available recipes.

set dotenv-load := false
set shell := ["/bin/bash", "-cu"]

# Default recipe: show available commands
default:
    @just --list

# -----------------------------------------------------------------------------
# Environment setup
# -----------------------------------------------------------------------------

# Install system dependencies on Arch Linux
setup-deps:
    sudo pacman -Syu --noconfirm
    sudo pacman -S --needed --noconfirm \
        base-devel git just \
        gcc gdb cmake meson ninja xmake \
        dpdk simdjson gtest benchmark \
        libpcap numactl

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

# Configure xmake for debug build
config-debug:
    xmake f -m debug -y

# Configure xmake for release build
config-release:
    xmake f -m release -y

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
    rm -rf .xmake build .cache

# -----------------------------------------------------------------------------
# Run & test
# -----------------------------------------------------------------------------

# Run the main executable (requires hugepages for DPDK path)
run *ARGS:
    xmake run fengchi -- {{ARGS}}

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
        find src tests benchmarks include -type f \( -name '*.cpp' -o -name '*.h' -o -name '*.hpp' \) \
            -exec clang-format -i {} +
    else
        echo "clang-format not installed; skipping format"
    fi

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
        ./ {{remote_user}}@{{remote_host}}:{{remote_path}}
    ssh {{remote_user}}@{{remote_host}} "cd {{remote_path}} && just setup-deps setup-hugepages config-release build test"

_check-remote:
    #!/bin/bash
    if [ -z "{{remote_host}}" ]; then
        echo "Set FENGCHI_REMOTE_HOST to use cloud recipes"
        exit 1
    fi
