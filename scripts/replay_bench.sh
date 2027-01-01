#!/usr/bin/env bash
# Times the server's whole check of one replay and writes replay-checks.md to docs.
#   bash scripts/replay_bench.sh            the engine as it is now
#   bash scripts/replay_bench.sh 4298bb3    also the engine of that commit, as the "before"
set -euo pipefail
cd "$(dirname "$0")/.."
before=${1:-}
engine=$([ -d engine ] && echo engine || echo .)

work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
mkdir "$work/now"
cp -R "$engine/include" "$engine/src" "$work/now/"
versions="now"
if [ -n "$before" ]; then
  mkdir "$work/before"
  git archive "$before:$([ "$engine" = . ] || echo engine)" include src | tar -x -C "$work/before"
  versions="before now"
fi

# The same compiler, options and benchmark for both, so only the engine differs.
build() {
  local compiler=$1 version=$2 output=$3 files="" name
  shift 3
  for name in chart judge matcher replay score; do files="$files $work/$version/src/$name.cpp"; done
  $compiler -std=c++20 -O3 -DNDEBUG -I"$work/$version/include" \
    "$engine/bench/replay_bench.cpp" "$engine/bench/bench.cpp" $files -o "$output" "$@"
}

cpu=$(sysctl -n machdep.cpu.brand_string 2>/dev/null || sed -n 's/^model name.*: //p' /proc/cpuinfo | head -1)
commit=$(git rev-parse --short HEAD)
[ -z "$(git status --porcelain)" ] || commit="$commit plus uncommitted changes"
cat > "$work/results.md" <<END
# Replay checks

Made by \`bash scripts/replay_bench.sh $before\`. Don't edit it by hand.
Half of the runs are at or below p50, and 99 of 100 are at or below p99.

One check is everything the server's C++ does with a posted game: build the chart, check it, read
the replay file, check that they fit, play every key and work out the score. The website around it
(the network, the database) is not in here. One thread, 100 different games of each size.

- Date: $(date -u +%Y-%m-%dT%H:%M:%SZ)
- Computer: $cpu, $(uname -sm)
- Commit: $commit
END
[ -z "$before" ] || echo "- \"Before\" is the engine of commit $before, timed in the same run" >> "$work/results.md"

for version in $versions; do
  echo "Building $version"
  build "${CXX:-c++}" "$version" "$work/$version.out"
  if command -v em++ > /dev/null; then
    build em++ "$version" "$work/$version.js" -sENVIRONMENT=node -sALLOW_MEMORY_GROWTH
  fi
done
for version in $versions; do
  echo "Running $version"
  printf '\n## Native C++, %s\n\n' "$version" >> "$work/results.md"
  "$work/$version.out" >> "$work/results.md"
  if [ -f "$work/$version.js" ]; then
    printf '## WASM in Node, %s\n\n' "$version" >> "$work/results.md"
    node "$work/$version.js" >> "$work/results.md"
  fi
done

cp "$work/results.md" "$([ -d docs/results ] && echo docs/results || echo docs)/replay-checks.md"
echo
cat "$work/results.md"
