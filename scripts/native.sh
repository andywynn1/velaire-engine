#!/usr/bin/env bash
# Builds the Mac program and measures it. Each part is saved in docs/results/native-audio.md.
#   bash scripts/native.sh silent [buffer]     every buffer size (2 minutes) or one for longer (3 minutes), no sound
#   bash scripts/native.sh keys [buffer]       100 key presses, with ticks
#   bash scripts/native.sh mic [buffer]        checks it with the microphone, and plays 60 ticks
#   bash scripts/native.sh mic 64 chrome       the same, and then the latency page in Chrome (part of the website, not of this repo)
#   bash scripts/native.sh play song.mp3       plays a song, keys make hitsounds
set -euo pipefail
[ "$(uname)" = Darwin ] || { echo "This needs a Mac"; exit 1; }
mode=${1:-}
case "$mode" in silent | keys | mic | play) ;; *) sed -n '2,7s/^# *//p' "$0"; exit 2 ;; esac
[ "$mode" != play ] || [ -f "${2:-}" ] || { echo "Give it a song file"; exit 2; }
[ "$mode" != play ] || set -- play "$(cd "$(dirname "$2")" && pwd)/$(basename "$2")" "${@:3}"
cd "$(dirname "$0")/.."

echo "Building"
cmake -S . -B build-bench -DCMAKE_BUILD_TYPE=Release > /dev/null
cmake --build build-bench --target velaire_native > /dev/null
program=build-bench/velaire_native
if [ "$mode" = play ]; then exec "$program" "$@"; fi

# Each part gets its own file first, so a failed run never leaves half a result in docs/.
parts=build-bench/native-parts
mkdir -p "$parts"
results=$(mktemp)
trap 'rm -f "$results"' EXIT
"$program" "$@" > "$results" || { code=$?; echo "It did not finish, so nothing was saved" >&2; exit "$code"; }
commit=$(git rev-parse --short HEAD)
[ -z "$(git status --porcelain -- CMakeLists.txt include src bench native)" ] || commit="$commit plus uncommitted engine changes"
printf '\nMeasured %s at commit %s.\n\n' "$(date -u +%Y-%m-%dT%H:%M:%SZ)" "$commit" >> "$results"
part=$mode
[ "$mode" != silent ] || [ -z "${2:-}" ] || part=longer  # one buffer size, measured for longer
cp "$results" "$parts/$part.md"

{
  cat <<END
# Sound without a browser

Made by \`bash scripts/native.sh\`. Don't edit it by hand.
Half of the runs are at or below p50, and 99 of 100 are at or below p99.

- Computer: $(sysctl -n machdep.cpu.brand_string), macOS $(sw_vers -productVersion)
- "Reported" times come from CoreAudio's own clock and delays. "Heard" times come from the microphone.

END
  for part in silent longer keys mic; do
    [ ! -f "$parts/$part.md" ] || cat "$parts/$part.md"
  done
} > docs/results/native-audio.md
cat "$results"
echo "Saved in docs/results/native-audio.md"
