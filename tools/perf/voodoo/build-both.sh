#!/bin/zsh
# build-both.sh <86Box tree> <name>: builds a tree's renderer and the harness on both computers, with build.sh
# Result: $PERF_WORK/voodoo/out on the Mac, voodoo/out in the work folder of the second computer
. ${0:A:h}/../hosts/load.sh; [[ $# = 2 && -f $1/src/video/vid_voodoo_render.c ]] || { head -3 $0 >&2; exit 2; }
[[ -n $PERF_IN_HEAVY_mac ]] || exec $PERF_HOSTS/heavy.sh both ${0:A} "$@"
T=${1:A}; N=$2; setopt pipefail
${0:A:h}/build.sh $T $N $PERF_WORK/voodoo/out || exit 1
send_tools && linux "rm -rf voodoo/src/$N; mkdir -p voodoo/src/$N" &&
  (cd $T && COPYFILE_DISABLE=1 tar -cf - src/include src/cpu src/codegen src/video) | to_linux "tar --warning=no-unknown-keyword -xC voodoo/src/$N" &&
  linux "tools/voodoo/build.sh voodoo/src/$N $N voodoo/out"
