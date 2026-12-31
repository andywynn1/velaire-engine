#!/usr/bin/env bash
# Times the ring buffer and writes the results to docs/results/ring-buffer.md. Native C++ only.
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
# Ring buffer latency

Made by \`bash scripts/ring_bench.sh\`. Don't edit it by hand.
Half of the runs are at or below p50, and 99 of 100 are at or below p99.

- Date: $(date -u +%Y-%m-%dT%H:%M:%SZ)
- Computer: $cpu, $(uname -sm)
- Commit: $commit
- Native C++ with 64 slots and the game's own 16 byte commands. In the browser it runs as WASM, which is not timed here.
- Both threads keep checking for the next command. In the game the audio thread only looks once
  per block, so there a command waits up to 2.67 ms. That wait is not in these numbers.
END

echo "Building"
cmake -S . -B build-bench -DCMAKE_BUILD_TYPE=Release > /dev/null
cmake --build build-bench --target velaire_ring_bench > /dev/null
echo "Running, this takes a few seconds"
./build-bench/velaire_ring_bench >> "$results"

cp "$results" docs/results/ring-buffer.md
echo
cat docs/results/ring-buffer.md
