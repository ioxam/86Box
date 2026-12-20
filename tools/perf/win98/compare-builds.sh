#!/bin/sh
# Quake on a Pentium 200 (x87 and softfloat FPU) and AIDA64's stability test
# on Windows 98 (Pentium II 450) for several builds, two passes in opposite
# order so steady background load cancels out. Summary at the end.
# Usage: compare-builds.sh <out.jsonl> <name>=<86Box binary> [<name>=<binary> ...]
set -u
OUT=$1; shift
HERE=$(cd "$(dirname "$0")" && pwd); P=$(dirname "$HERE")
: > "$OUT"
FWD="$*"; REV=""; for s in "$@"; do REV="$s $REV"; done
for order in "$FWD" "$REV"; do
  for spec in $order; do
    b=${spec%%=*}; x=${spec#*=}
    tag() { sed "s/^{/{\"build\": \"$b\", \"bench\": \"$1\", /" >> "$OUT"; }
    BENCH_DOS_VM=dos_p200    python3 -I "$P/dosbench.py" "$x" quake --runs 3 | tail -1 | tag quake-x87
    BENCH_DOS_VM=dos_p200_sf python3 -I "$P/dosbench.py" "$x" quake --runs 3 | tail -1 | tag quake-softfloat
    python3 -I "$HERE/winbench.py" "$x" --runs 3 | tail -1 | tag aida64
    echo "$b done $(date +%H:%M)"
  done
done
python3 -I "$HERE/compare-summary.py" "$OUT"
