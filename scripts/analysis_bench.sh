#!/usr/bin/env bash
# Times the analysis of whole songs with 1, 2, 4 threads and so on, and writes
# song-analysis.md to docs. Needs ffmpeg, or a Mac.
#   bash scripts/analysis_bench.sh a.mp3 b.mp3
set -euo pipefail
engine=$([ -d "$(dirname "$0")/../engine" ] && echo engine || echo .)
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT

[ $# -gt 0 ] || { echo "Give me some songs: bash scripts/analysis_bench.sh a.mp3 b.mp3"; exit 1; }
songs=()
for song in "$@"; do
  [ -f "$song" ] || { echo "No such song: $song"; exit 1; }
  raw="$work/${#songs[@]}.f32"
  if command -v ffmpeg > /dev/null; then
    ffmpeg -v error -i "$song" -map 0:a:0 -ac 1 -ar 48000 -f f32le "$raw" < /dev/null
  else
    # Comes with every Mac. It writes a WAV file, and the samples start after the word "data".
    afconvert -f WAVE -d LEF32@48000 -c 1 --mix "$song" "$work/song.wav"
    python3 - "$work/song.wav" "$raw" <<'PY'
import sys
wav = open(sys.argv[1], "rb").read()
at = 12
while wav[at:at + 4] != b"data":  # each part is a name, a size and that many bytes
    at += 8 + int.from_bytes(wav[at + 4:at + 8], "little") + wav[at + 4] % 2
size = int.from_bytes(wav[at + 4:at + 8], "little")
open(sys.argv[2], "wb").write(wav[at + 8:at + 8 + size])
PY
  fi
  songs+=("$raw")
done
cd "$(dirname "$0")/.."

build() {
  local compiler=$1 output=$2 files="" name
  shift 2
  for name in beat_detect fft onset song_analysis tempo_map workers; do files="$files $engine/src/$name.cpp"; done
  # real_fft.cpp is the one file that needs -msimd128 in WASM, as in CMakeLists.txt.
  $compiler -std=c++20 -O3 -DNDEBUG -pthread -I"$engine/include" \
    "$engine/bench/analysis_bench.cpp" "$engine/bench/bench.cpp" $files "$engine/src/real_fft.cpp" \
    -o "$output" "$@"
}

cpu=$(sysctl -n machdep.cpu.brand_string 2>/dev/null || sed -n 's/^model name.*: //p' /proc/cpuinfo | head -1)
commit=$(git rev-parse --short HEAD)
[ -z "$(git status --porcelain)" ] || commit="$commit plus uncommitted changes"
cat > "$work/results.md" <<END
# Song analysis on several threads

Made by \`bash scripts/analysis_bench.sh\`. Don't edit it by hand.

One analysis is everything the C++ does to a song before it gets charts: find every hit and the
whole tempo map. Decoding the MP3 is not in here. Each number is the median of 9 runs.

- Date: $(date -u +%Y-%m-%dT%H:%M:%SZ)
- Computer: $cpu, $(uname -sm), $(getconf _NPROCESSORS_ONLN) cores
- Commit: $commit

## Native C++

END
echo "Building"
build "${CXX:-c++}" "$work/native.out"
echo "Running native C++, up to a minute"
"$work/native.out" "${songs[@]}" >> "$work/results.md"
if command -v em++ > /dev/null; then
  echo "Building WASM"
  build em++ "$work/wasm.js" -msimd128 -sENVIRONMENT=node -sNODERAWFS -sALLOW_MEMORY_GROWTH \
    -sMAXIMUM_MEMORY=1gb -sEXIT_RUNTIME -Wno-pthreads-mem-growth -sPTHREAD_POOL_SIZE='require("os").cpus().length'
  echo "Running WASM, up to a minute"
  printf '\n## WASM in Node, with the same engine as Chrome\n\n' >> "$work/results.md"
  node "$work/wasm.js" "${songs[@]}" >> "$work/results.md"
fi

cp "$work/results.md" "$([ -d docs/results ] && echo docs/results || echo docs)/song-analysis.md"
echo
cat "$work/results.md"
