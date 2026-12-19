#!/bin/sh
# Run the whole DOS suite on one build. Usage: dossuite.sh <86Box binary> <out.jsonl> [runs]
set -eu
HERE=$(cd "$(dirname "$0")" && pwd)
: > "$2"
for t in doom quake pcpbench 3dbench chrisb; do
    python3 -I "$HERE/dosbench.py" "$1" $t --runs "${3:-3}" | tee -a "$2"
done
