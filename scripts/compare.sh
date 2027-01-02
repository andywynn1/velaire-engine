#!/usr/bin/env bash
# Times our ring buffer and FFT next to known libraries and writes the results to
# docs/results/library-comparison.md. Native C++ only. The first run downloads the libraries
# to build-libs/. Only this benchmark uses them, and git ignores that folder.
set -euo pipefail
cd "$(dirname "$0")/.."

libs="$PWD/build-libs"
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT

# Gets one exact commit, so everyone compares with the same code.
get() {
  local name=$1 commit=$2
  [ "$(git -C "$libs/$name" rev-parse HEAD 2>/dev/null)" = "$commit" ] && return
  echo "Downloading $name"
  git init -q "$libs/$name"
  git -C "$libs/$name" fetch -q --depth 1 "https://github.com/$3" "$commit"
  git -C "$libs/$name" -c advice.detachedHead=false checkout -q "$commit"
}
mkdir -p "$libs"
get SPSCQueue cd49c7cb430fbb298d981c1793c0d46348c4c9d5 rigtorp/SPSCQueue  # v2.0.1
get pffft cef2065eee08c3786020f2fa2e2a02db14157096 marton78/pffft         # v1.3.1
get boost 7b29ce9925907d4aa7c464f17207b49dd1c02d76 boostorg/boost         # 1.93.0
# Boost is split into many small repos. These are the ones that its queue needs.
parts="align assert config core lockfree mp11 mpl parameter predef preprocessor static_assert throw_exception type_traits utility"
boost_folders=() boost_includes=()
for part in $parts; do
  boost_folders+=("libs/$part")
  boost_includes+=(-isystem "$libs/boost/libs/$part/include")
done
git -C "$libs/boost" config remote.origin.url https://github.com/boostorg/boost
git -C "$libs/boost" submodule --quiet update --init --depth 1 --jobs 8 "${boost_folders[@]}"

echo "Building"
flags=(-O3 -DNDEBUG)
"${CXX:-c++}" -std=c++20 "${flags[@]}" -Wall -Wextra -pthread -Iinclude \
  -isystem "$libs/SPSCQueue/include" "${boost_includes[@]}" \
  bench/compare_queues.cpp -o "$work/queues" &
queues=$!
"${CC:-cc}" "${flags[@]}" -w -I"$libs/pffft/include/pffft" -c "$libs/pffft/src/pffft.c" -o "$work/pffft.o"
"${CC:-cc}" "${flags[@]}" -w -I"$libs/pffft/include/pffft" -c "$libs/pffft/src/pffft_common.c" -o "$work/common.o"
apple=()
[ "$(uname)" != Darwin ] || apple=(-framework Accelerate)
"${CXX:-c++}" -std=c++20 "${flags[@]}" -Wall -Wextra -Iinclude -isystem "$libs/pffft/include/pffft" \
  bench/compare_ffts.cpp src/fft.cpp src/real_fft.cpp "$work/pffft.o" "$work/common.o" \
  -o "$work/ffts" ${apple[@]+"${apple[@]}"} -lm
wait "$queues"

# The Mac command first, then the Linux one.
cpu=$(sysctl -n machdep.cpu.brand_string 2>/dev/null ||
  sed -n 's/^model name.*: //p' /proc/cpuinfo | head -1)
system=$(sw_vers -productVersion 2>/dev/null || uname -r)
commit=$(git rev-parse --short HEAD)
[ -z "$(git status --porcelain -- include src bench scripts)" ] || commit="$commit plus uncommitted changes"

cat > "$work/results.md" <<END
# Our queue and FFT next to known libraries

Made by \`bash scripts/compare.sh\`. Don't edit it by hand.

- Date: $(date -u +%Y-%m-%dT%H:%M:%SZ)
- Computer: $cpu, $(uname -sm), system version $system
- Compiler: $("${CXX:-c++}" --version | head -1), with ${flags[*]} for everything we build
- Commit: $commit
- Libraries: rigtorp SPSCQueue 2.0.1 (MIT), Boost 1.93.0 (Boost license), PFFFT 1.3.1 (BSD style).
  Apple's vDSP comes with macOS, already built.

## Queues

One thread sends 16 byte messages and one other thread reads and checks them. Both try again right
away when the queue is full or empty. Each number is the median of 21 rounds. Every round times all
the queues in a new random order, with new threads and after a warmup.

macOS does not let a program tie a thread to a core on Apple Silicon. Both threads ask for a fast
core, and macOS picks. Two cores that sit close together talk faster, so rounds differ.

rigtorp's queue remembers the other side's counter, like ours. Boost's reads it on every call. Round
trips are timed one by one, so each one includes reading the clock, about 40 ns on an M2 Pro.

END
echo "Timing the queues, under a minute"
"$work/queues" >> "$work/results.md"

cat >> "$work/results.md" <<END
## FFT

2,048 samples in, 1,025 complex numbers out, in order. Every answer is first checked against the slow
and simple \`dft\`. Each number is the median of 51 rounds of 2,000 FFTs each, in a new random order
every round. vDSP keeps its numbers in another order, so its rows include changing that, except where
the name says otherwise.

END
echo "Timing the FFTs, a few seconds"
"$work/ffts" >> "$work/results.md"

cp "$work/results.md" docs/results/library-comparison.md
echo
cat docs/results/library-comparison.md
