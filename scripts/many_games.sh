#!/usr/bin/env bash
# Plays the same random games in native C++ and in WASM, and compares everything that happened.
#   bash scripts/many_games.sh                    one million games
#   bash scripts/many_games.sh 10000000           ten million or more also writes many-games.md to docs
#   bash scripts/many_games.sh 100000 5000001     100,000 games, starting at game 5,000,001
#   bash scripts/many_games.sh --self-test        changes one judgment in one game, and must find it
set -euo pipefail
cd "$(dirname "$0")/.."

plant=""
if [ "${1:-}" = "--self-test" ]; then plant=$((RANDOM * 3 + 1)); shift; set -- 100000; fi
count=${1:-1000000}
first=${2:-1}
per_block=25000  # games in one process

command -v emcmake > /dev/null || { echo "Emscripten is not installed, so there is no WASM to compare with"; exit 1; }
echo "Building"
cmake -S . -B build-bench -DCMAKE_BUILD_TYPE=Release > /dev/null
cmake --build build-bench --parallel --target velaire_many_games > /dev/null
emcmake cmake -S . -B build-wasm -DCMAKE_BUILD_TYPE=Release > /dev/null
cmake --build build-wasm --parallel --target velaire_many_games > /dev/null
native=$(find build-bench -name velaire_many_games -type f)
wasm="node $(find build-wasm -name velaire_many_games.js -type f)"

out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
cores=$(getconf _NPROCESSORS_ONLN)

# Sets a number for every process: its first game and how many.
blocks() {
  local game=$first end=$((first + count)) size
  while [ "$game" -lt "$end" ]; do
    size=$((end - game < per_block ? end - game : per_block))
    echo "$game $size"
    game=$((game + size))
  done
}

# Runs every block of one build, one process for each core. Only native gets the planted change.
play() {
  local name=$1 program=$2 change=$3
  mkdir "$out/$name"
  blocks | xargs -P "$cores" -L 1 bash -c \
    "$program \$1 \$2 '' $change > $out/$name/\$1 || { cat $out/$name/\$1; exit 255; }" _
  # In game order, with the totals of all blocks added up.
  (cd "$out/$name" && ls | sort -n | xargs cat) > "$out/$name.txt"
}

for build in native wasm; do
  echo "Playing $count games in $build"
  SECONDS=0
  if [ $build = native ]; then play native "$native" "$plant"; else play wasm "$wasm" ""; fi
  echo "  $SECONDS seconds"
done

if ! cmp -s "$out/native.txt" "$out/wasm.txt"; then
  # Find the thousand games that differ, then the game, then what happened in it.
  read -r from to < <(diff "$out/native.txt" "$out/wasm.txt" | awk '$2 == "games" { print $3, $4; exit }')
  $native "$from" $((to - from + 1)) each $plant > "$out/a" || true
  $wasm "$from" $((to - from + 1)) each > "$out/b" || true
  game=$(diff "$out/a" "$out/b" | awk '$2 == "games" { print $3; exit }' || true)  # diff "fails" when it finds something
  echo "DIFFERENT: game $game. Native is <, WASM is >."
  $native "$game" 1 show $plant > "$out/a" || true
  $wasm "$game" 1 show > "$out/b" || true
  diff "$out/a" "$out/b" > "$out/difference" || true
  head -20 "$out/difference"
  echo "See it again with: $native $game 1 show"
  if [ -n "$plant" ] && [ "$game" = "$plant" ]; then
    echo "Self-test passed: the change was in game $plant"
    exit 0
  fi
  exit 1
fi
if [ -n "$plant" ]; then echo "Self-test FAILED: nobody noticed the change in game $plant"; exit 1; fi

total=$(awk '$1 == "totals" { for (i = 2; i <= NF; i++) sum[i] += $i }
  END { printf "%.0f %.0f %.0f %.0f %.0f %.0f %.0f %.0f", sum[2], sum[3], sum[4], sum[5], sum[6], sum[7], sum[8], sum[9] }' "$out/native.txt")
read -r keys perfect great good ok miss broken refused <<< "$total"
# One number for all games, to compare with another computer.
fingerprint=$(git hash-object "$out/native.txt" | cut -c 1-16)
cpu=$(sysctl -n machdep.cpu.brand_string 2>/dev/null || sed -n 's/^model name.*: //p' /proc/cpuinfo | head -1)
commit=$(git rev-parse --short HEAD)
[ -z "$(git status --porcelain)" ] || commit="$commit plus uncommitted changes"

cat > "$out/results.md" <<END
# Many random games, native and WASM

Made by \`bash scripts/many_games.sh $count $first\`. Don't edit it by hand.

**$count games, 0 differences.** Every judgment, combo, score and saved file was the same in
both builds, and every replay ended like its live game.

- Date: $(date -u +%Y-%m-%dT%H:%M:%SZ)
- Computer: $cpu, $(uname -sm)
- Commit: $commit
- Games: $first to $((first + count - 1)). A game is made from its number, so any of them can be played again.
- Key events: $keys
- Judgments: $((perfect + great + good + ok + miss)) ($perfect Perfect, $great Great, $good Good, $ok OK, $miss Miss)
- Broken files: $broken. Both builds refused the same $refused.
- Fingerprint of all games: $fingerprint. Another computer that plays the same games must get this too.
END
cat "$out/results.md"
# A short run is only a check, so it doesn't replace the numbers of a long one.
if [ "$count" -ge 10000000 ]; then
  cp "$out/results.md" "$([ -d docs/results ] && echo docs/results || echo docs)/many-games.md"
fi
