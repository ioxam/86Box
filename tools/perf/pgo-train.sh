#!/bin/sh
# Train a PGO profile: run the instrumented 86Box on each VM, then merge.
# Usage: pgo-train.sh <instrumented 86Box binary> <output.profdata>
set -eu
BIN=$1
OUT=$2
HERE=$(cd "$(dirname "$0")" && pwd)
RAW=$(mktemp -d)
for vm in p200_dyn p200_int at286; do
    LLVM_PROFILE_FILE="$RAW/$vm-%p.profraw" \
        python3 -I "$HERE/bench.py" "$BIN" "$HERE/vm/$vm" --runs 1 --step-ms 3000
done
ls -la "$RAW"
xcrun llvm-profdata merge -o "$OUT" "$RAW"/*.profraw
rm -rf "$RAW"
echo "profile: $OUT"
