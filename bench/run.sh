#!/bin/sh
# Build the benchmark in Release mode and print the frame times as a Markdown table.
# Usage: bench/run.sh [build directory]
set -eu

root=$(cd "$(dirname "$0")/.." && pwd)
build=${1:-"$root/build-bench"}

cmake -S "$root" -B "$build" -DCMAKE_BUILD_TYPE=Release -DRAYCAST_BENCHMARK=ON >&2
cmake --build "$build" --config Release --target benchmark >&2
"$build/bench/benchmark"
