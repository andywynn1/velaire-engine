#!/usr/bin/env bash
# Runs every benchmark and writes the results to docs/results/benchmarks.md.
set -euo pipefail
cd "$(dirname "$0")/.."

# Everything goes here first, so a failed run never leaves half a file in docs/.
results=$(mktemp)
trap 'rm -f "$results"' EXIT

# The Mac command first, then the Linux one.
cpu=$(sysctl -n machdep.cpu.brand_string 2>/dev/null ||
  sed -n 's/^model name.*: //p' /proc/cpuinfo | head -1)
commit=$(git rev-parse --short HEAD)
[ -z "$(git status --porcelain -- CMakeLists.txt include src bench)" ] || commit="$commit plus uncommitted engine changes"

cat > "$results" <<END
# Engine benchmarks

Made by \`bash scripts/bench.sh\`. Don't edit it by hand.
Half of the runs are at or below p50, and 99 of 100 are at or below p99.

- Date: $(date -u +%Y-%m-%dT%H:%M:%SZ)
- Computer: $cpu, $(uname -sm)
- Commit: $commit

END

echo "Building native C++"
cmake -S . -B build-bench -DCMAKE_BUILD_TYPE=Release > /dev/null
cmake --build build-bench --target velaire_bench > /dev/null
echo "Running native C++"
./build-bench/velaire_bench >> "$results"

if command -v emcmake > /dev/null; then
  echo "Building WASM"
  emcmake cmake -S . -B build-wasm -DCMAKE_BUILD_TYPE=Release > /dev/null
  cmake --build build-wasm --target velaire_bench > /dev/null
  echo "Running WASM"
  node build-wasm/velaire_bench.js >> "$results"
else
  echo "Skipping WASM: Emscripten is not installed"
fi

cp "$results" docs/results/benchmarks.md
echo
cat docs/results/benchmarks.md
