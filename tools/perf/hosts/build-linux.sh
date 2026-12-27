#!/bin/zsh
# build-linux.sh <commit or worktree> <name>: sends that source to the second computer and builds the app there, always from nothing
# A worktree is sent as it is, with changes not committed (new files must be known to git). Result there: build/<name>/src/86Box
. ${0:A:h}/load.sh; [[ $# = 2 && $2 != */* && -n $2 ]] || { head -3 $0 >&2; exit 2; }
n=$2; S=$1; [[ -d $S || ! -d $PERF_TREES/$1 ]] || S=$PERF_TREES/$1
ssh -n -o BatchMode=yes $PERF_LINUX "mkdir -p $PERF_LINUX_DIR" && linux "rm -rf src/$n build/$n; mkdir -p src/$n build" || exit 1
if [[ -d $S ]]; then (cd $S && git ls-files -z | COPYFILE_DISABLE=1 tar --null -T - -cf -); else git -C $PERF_REPO archive $S; fi |
  to_linux "tar --warning=no-unknown-keyword -xC src/$n"; [[ $pipestatus = '0 0' ]] || { echo "sending $S failed" >&2; exit 1; }
linux "{ cmake -S src/$n -B build/$n -G Ninja -D CMAKE_BUILD_TYPE=Optimized -D AUTOMATION=ON -D QT=ON -D USE_QT6=ON -D LIBRASHADER=OFF -D DISCORD=OFF &&
  nice cmake --build build/$n; } > build/$n.log 2>&1; rc=\$?; grep -E 'error:|undefined' build/$n.log | head; echo build $n rc=\$rc; exit \$rc"
