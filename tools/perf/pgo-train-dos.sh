#!/bin/sh
# Train a PGO profile on the training half of the suite; Doom and Quake are held out.
# Usage: pgo-train-dos.sh <instrumented 86Box binary> <output.profdata>
set -eu
BIN=$1
OUT=$2
HERE=$(cd "$(dirname "$0")" && pwd)
RAW=$(mktemp -d)
for t in pcpbench 3dbench chrisb; do
    LLVM_PROFILE_FILE="$RAW/dos-$t-%p.profraw" python3 -I "$HERE/dosbench.py" "$BIN" $t --runs 1
done
for vm in p200_dyn p200_int at286; do
    LLVM_PROFILE_FILE="$RAW/$vm-%p.profraw" \
        python3 -I "$HERE/bench.py" "$BIN" "$HERE/vm/$vm" --runs 1 --step-ms 3000
done
xcrun llvm-profdata merge -o "$OUT" "$RAW"/*.profraw
rm -rf "$RAW"
echo "profile: $OUT"
