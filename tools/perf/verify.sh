#!/bin/sh
# Compare two 86Box builds for what a host-side optimization must not change,
# and report their speed. Exits non-zero if any check fails.
#   verify.sh <base 86Box binary> <new 86Box binary> [runs]
# Checks:
#   - fputest: the x87 results, independent of timing, are identical
#   - the synthetic guest does the same work in the same emulated time
#   - Chris's 3D Benchmark (FreeDOS disk, see make-dos-disk.sh) reports the
#     same score and finishes at the same emulated millisecond
# Speed (wall time for fixed emulated time) is printed, never checked: it is
# only meaningful on a quiet machine.
set -u
HERE=$(cd "$(dirname "$0")" && pwd)
BASE=$1
NEW=$2
RUNS=${3:-3}
OUT=$(mktemp -d)
fail=0

check() {
    if [ "$2" = "$3" ]; then
        echo "  ok    $1"
    else
        echo "  FAIL  $1"
        echo "        base: $2"
        echo "        new:  $3"
        fail=1
    fi
}

echo "== x87 results (fputest)"
b=$(python3 -I "$HERE/fputest.py" "$BASE" | python3 -c 'import json,sys; d=json.load(sys.stdin); print(d["results_sha"], d["xor_checksum"])')
n=$(python3 -I "$HERE/fputest.py" "$NEW" | python3 -c 'import json,sys; d=json.load(sys.stdin); print(d["results_sha"], d["xor_checksum"])')
check "fputest results" "$b" "$n"

echo "== synthetic guest"
for vm in p200_dyn p200_int at286; do
    python3 -I "$HERE/bench.py" "$BASE" "$HERE/vm/$vm" --runs "$RUNS" --step-ms 5000 >> "$OUT/syn-base.jsonl"
    python3 -I "$HERE/bench.py" "$NEW" "$HERE/vm/$vm" --runs "$RUNS" --step-ms 5000 >> "$OUT/syn-new.jsonl"
    b=$(grep "\"vm\": \"$vm\"" "$OUT/syn-base.jsonl" | python3 -c 'import json,sys; print(json.load(sys.stdin)["guest_iterations"])')
    n=$(grep "\"vm\": \"$vm\"" "$OUT/syn-new.jsonl" | python3 -c 'import json,sys; print(json.load(sys.stdin)["guest_iterations"])')
    check "$vm guest work" "$b" "$n"
done

if [ -f "$HERE/dos/dosbench-pristine.img" ]; then
    echo "== DOS: Chris's 3D Benchmark run to its end"
    b=$(python3 -I "$HERE/guestscore.py" "$BASE" chrisb)
    n=$(python3 -I "$HERE/guestscore.py" "$NEW" chrisb)
    check "chrisb score and finish time" "$b" "$n"
    echo "== DOS suite speed"
    "$HERE/dossuite.sh" "$BASE" "$OUT/dos-base.jsonl" "$RUNS" > /dev/null
    "$HERE/dossuite.sh" "$NEW" "$OUT/dos-new.jsonl" "$RUNS" > /dev/null
    python3 -I "$HERE/compare.py" "$OUT/dos-base.jsonl" "$OUT/dos-new.jsonl"
else
    echo "== DOS tests skipped: no dos/dosbench-pristine.img (make-dos-disk.sh)"
fi

echo "== synthetic speed"
python3 -I "$HERE/compare.py" "$OUT/syn-base.jsonl" "$OUT/syn-new.jsonl"

rm -rf "$OUT"
if [ $fail -ne 0 ]; then
    echo "VERIFY FAILED"
    exit 1
fi
echo "VERIFY OK"
