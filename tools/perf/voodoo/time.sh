#!/bin/zsh
# time.sh <mac|linux> <old> <new>...: ns per pixel of the scenes, <old> against each <new>, taking turns; best of ROUNDS (3)
. ${0:A:h}/../hosts/load.sh; [[ $1 = (mac|linux) && $# -ge 3 ]] || { head -2 $0 >&2; exit 2; }
H=$1; O=$2; shift 2; v=PERF_IN_LOCK_$H; [[ -n ${(P)v} ]] || exec $PERF_HOSTS/measure.sh $H voodoo ${0:A} $H $O "$@"
for n in "$@"; do
  c="cd voodoo/out && HARNESS_MODES=$HARNESS_MODES; [ -z \"\$HARNESS_MODES\" ] || export HARNESS_MODES; \$P ./harness-$n time lib-$O.so lib-$n.so ${ROUNDS:-3} ../scenes/*.bin"
  echo "== $H: $O -> $n"
  if [[ $H = mac ]]; then (cd $PERF_WORK && P= sh -c "$c"); else linux "P='taskset -c ${PERF_LINUX_CPUS%%[-,]*}'; $c"; fi
done
