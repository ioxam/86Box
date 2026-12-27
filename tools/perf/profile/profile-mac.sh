#!/bin/zsh
# profile-mac.sh <name> <build> <tests> <unpaced|paced> [more options of bench.py run]: one Windows 98 run with Xcode's CPU Profiler and the thread counters
# COUNTS_ONLY=1: without the profiler. Result: $PERF_RUNS/profile/<name>/, for read-mac.py and cycles.py
. ${0:A:h}/../hosts/load.sh; [[ $# -ge 4 && $1 != */* ]] || { head -3 $0 >&2; exit 2; }
O=$PERF_RUNS/profile/$1; B=$2; T=$3; M=$4; shift 4; [[ ! -e $O ]] || { echo "$O is there already" >&2; exit 2; }
mkdir -p $O $PERF_WORK/tmp; OLD=" $(pgrep -x 86Box | tr '\n' ' ')"
JIT_MAP=$O/map python3 $PERF_HOSTS/../win98suite/bench.py run $T --bin $B --mode $M --out $O/run "$@" > $O/run.log 2>&1 & R=$!
found() { for p in $(pgrep -x 86Box); do [[ $OLD = *" $p "* ]] || return 0; done; return 1; }     # ours, not one that was running before
until found || ! kill -0 $R 2>/dev/null; do sleep 0.1; done
found || { cat $O/run.log >&2; exit 1; }
python3 ${0:A:h}/thread-counts.py $p $O/count.json &
# xctrace keeps what it records in TMPDIR until the end; it stops when 86Box ends
[[ -n $COUNTS_ONLY ]] || DEVELOPER_DIR=${DEVELOPER_DIR:-/Applications/Xcode.app/Contents/Developer} TMPDIR=$PERF_WORK/tmp \
  xcrun xctrace record --template 'CPU Profiler' --attach $p --output $O/r.trace --no-prompt --time-limit 1500s > $O/xctrace.log 2>&1 &
wait $R; rc=$?; wait; echo "$O rc=$rc"; grep -E '^ +[0-9:]+ ' $O/run.log; exit $rc
