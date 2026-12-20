#!/bin/sh
# Profile Prime95's torture test under the softfloat FPU: Instruments'
# Discarded Sampling (where speculation is thrown away) and a time profile
# (sample), symbolized while the VM runs. Output in $OUT (default $BENCH_WIN98/prof).
# Needs Xcode (xctrace) in /Applications.
# Usage: p95prof.sh <86Box binary> <tag>
set -e
BIN=$1; TAG=$2; HERE=$(cd "$(dirname "$0")" && pwd); DATA=${BENCH_WIN98:-$HERE/data}; OUT=${OUT:-$DATA/prof}
mkdir -p "$OUT"; export DEVELOPER_DIR=/Applications/Xcode.app/Contents/Developer
touch "$OUT/.mark-$TAG"
python3 -I "$HERE/p95run.py" "$BIN" "$TAG" --softfloat > "$OUT/$TAG.json" 2>&1 &
for i in $(seq 1 90); do [ "$DATA/shots/$TAG-p95-start.png" -nt "$OUT/.mark-$TAG" ] && break; sleep 3; done
sleep 15
PID=$(pgrep -f -- "-P $DATA/run" | head -1)
xcrun xctrace record --template 'CPU Counters' --show-recording-options 2>/dev/null | python3 -c "
import json,sys
d=json.load(sys.stdin)
d['CPU Counters']['selectedCountingMode']={'analysisMode':'bottleneck','countingMode':'discarded_sampling'}
d['CPU Counters']['selectedCountingModeDisplayName']='Discarded Sampling'
json.dump(d,open('$OUT/.discarded.json','w'))"
rm -rf "$OUT/$TAG-dis.trace"
xcrun xctrace record --template 'CPU Counters' --recording-options "$OUT/.discarded.json" --attach $PID --time-limit 15s --output "$OUT/$TAG-dis.trace" >/dev/null 2>&1
sample $PID 10 1 -mayDie -file "$OUT/$TAG-time.txt" >/dev/null 2>&1
xcrun xctrace export --input "$OUT/$TAG-dis.trace" --xpath '/trace-toc/run[@number="1"]/data/table[@schema="pmi-sample"]' > "$OUT/$TAG-pmi.xml" 2>/dev/null
python3 -I "$HERE/pmisym.py" "$OUT/$TAG-pmi.xml" $PID > "$OUT/$TAG-mispredicts.txt"
wait
cat "$OUT/$TAG.json"
