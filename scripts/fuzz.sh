#!/usr/bin/env bash
# Feeds broken replay files to the engine and stops at the first problem.
#   bash scripts/fuzz.sh            one minute
#   bash scripts/fuzz.sh 600 7      ten minutes, with other random numbers
#   bash scripts/fuzz.sh crash.bin  runs a saved input again
set -euo pipefail
input="${1:-60}"
# A file is named from where you are, so find it before moving to the repo.
if [[ -f "$input" ]]; then input="$(cd "$(dirname "$input")" && pwd)/$(basename "$input")"; fi
cd "$(dirname "$0")/.."
cmake -S . -B build-fuzz -DVELAIRE_FUZZ=ON > /dev/null
cmake --build build-fuzz --parallel --target velaire_fuzz_replay > /dev/null
"$(find build-fuzz -name velaire_fuzz_replay -type f)" "$input" "${2:-1}"
