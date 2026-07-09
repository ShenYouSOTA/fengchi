#!/bin/bash
# Local CI pipeline for fengchi.
# Runs the same checks that would run in GitHub Actions.

set -euo pipefail

cd "$(dirname "$0")/.."

echo "==> CI: configure (release)"
just config-release

echo "==> CI: lint (formatting)"
just lint

echo "==> CI: syntax check"
xmake check syntax

echo "==> CI: static analysis"
just tidy

echo "==> CI: build"
just build

echo "==> CI: test"
just test

echo "==> CI: done"
