#!/usr/bin/env bash
set -euo pipefail

MODULE_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
CHAMPSIM_DIR="$(cd "$MODULE_DIR/../.." && pwd)"
OUT="${OUT:-$CHAMPSIM_DIR/bin/cvp1_unlimited_selftest}"

mkdir -p "$(dirname "$OUT")"

g++ -std=c++17 -O2 -w \
  -I"$MODULE_DIR" \
  "$MODULE_DIR/mypredictor.cc" \
  "$MODULE_DIR/cvp1_unlimited_selftest.cpp" \
  -o "$OUT"

"$OUT"
