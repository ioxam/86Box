#!/bin/sh
# Interleaved A/B: A B A B on each test, so steady background load cancels out.
# Usage: abtest.sh <A binary> <B binary> <outdir> [runs per pass]
set -u
A=$1; B=$2; OUT=$3; R=${4:-3}
HERE=$(cd "$(dirname "$0")" && pwd)
mkdir -p "$OUT"
for pass in 1 2; do
  for side in A B; do
    eval BIN=\$$side
    for spec in dos_p200:doom dos_p200:quake dos_p200:pcpbench dos_p2_450:qloop dos_p2_450:pcpbench dos_cel533:qloop; do
      vm=${spec%%:*}; t=${spec##*:}
      BENCH_DOS_VM=$vm python3 -I "$HERE/dosbench.py" "$BIN" $t --runs $R | sed "s/\"test\": \"$t\"/\"test\": \"$vm-$t\"/" >> "$OUT/$side.jsonl"
    done
    python3 -I "$HERE/bench.py" "$BIN" "$HERE/vm/p2_450_dyn" --runs $R --step-ms 5000 >> "$OUT/$side.jsonl"
  done
done
python3 - "$OUT" <<'PY'
import json, sys, collections, statistics
out = sys.argv[1]
def load(side):
    d = collections.defaultdict(list); st = collections.defaultdict(set)
    for r in map(json.loads, open(f'{out}/{side}.jsonl')):
        k = r.get('test') or r.get('vm'); d[k] += r['wall_s']
        st[k] |= set(r.get('end_state', [])) | ({str(r['guest_iterations'])} if 'guest_iterations' in r else set())
    return d, st
a, sa = load('A'); b, sb = load('B')
print(f"{'test':22} {'A median':>9} {'B median':>9}  B faster   same-guest")
for k in a:
    ma, mb = statistics.median(a[k]), statistics.median(b[k])
    print(f"{k:22} {ma:9.3f} {mb:9.3f}  {(ma / mb - 1) * 100:+6.1f}%   {sa[k] == sb[k] and len(sa[k]) == 1}")
PY
