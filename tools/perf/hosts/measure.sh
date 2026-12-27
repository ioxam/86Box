#!/bin/zsh
# measure.sh <mac|linux> [--short] <who> <command...>: runs a command that measures time on that machine: one at a time, never beside heavy.sh work
# First come, first served. --short goes to the front of the queue, but its command is stopped after 60 s
. ${0:A:h}/load.sh; zmodload zsh/datetime zsh/system
H=$1; shift; P=5; [[ $1 = --short ]] && { P=0; shift; }; WHO=$1; shift
[[ $H = (mac|linux) && $# -gt 0 ]] || { head -3 $0 >&2; exit 2; }
v=PERF_IN_HEAVY_$H; [[ -z ${(P)v} ]] || { echo "measure.sh: called inside heavy.sh $H, it would wait for itself" >&2; exit 3; }
v=PERF_IN_LOCK_$H; [[ -z ${(P)v} ]] || { echo "measure.sh: called inside measure.sh $H, it would wait for itself" >&2; exit 3; }
L=$PERF_LOCKS/$H; mkdir -p $L/queue $L/heavy; touch $L/guard
T=$L/queue/$P-$(printf '%017.6f' $EPOCHREALTIME).$$; echo "$WHO: $*" > $T
trap 'rm -f $T' EXIT; trap 'exit 130' INT; trap 'exit 143' TERM
take() { ( zsystem flock $L/guard || exit 1                 # one process at a time looks at the queue and the lock
  for f in $L/queue/*(N) $L/heavy/*(N); do kill -0 ${f##*.} 2>/dev/null || rm -f $f; done
  f=($L/queue/*(N)); [[ $f[1] = $T ]] || exit 1
  [[ -f $L/pid ]] && kill -0 $(<$L/pid) 2>/dev/null && exit 1
  echo "$WHO: $*" > $L/who; echo $$ > $L/pid; rm -f $T ) }
until take "$@"; do sleep $(( P ? 2 : 0.3 )); done
trap 'rm -f $L/pid $L/who' EXIT
# Heavy work that was already running may finish, for at most 10 minutes; then test programs (harness-*) started past heavy.sh, for at most 60 s
beside() { for f in $L/heavy/*(N); do kill -0 ${f##*.} 2>/dev/null && return 0; done; return 1; }
t=$EPOCHSECONDS; while beside; do (( EPOCHSECONDS - t < 600 )) || { echo "measure.sh $H: heavy work is still running after 10 minutes, don't trust this run" >&2; break; }; sleep 0.5; done
testing() { if [[ $H = mac ]]; then pgrep '^harness-'; else ssh -n -o BatchMode=yes $PERF_LINUX "pgrep '^harness-'"; fi; } > /dev/null 2>&1
t=$EPOCHSECONDS; while testing; do (( EPOCHSECONDS - t < 60 )) || { echo "measure.sh $H: a test program is still running, don't trust this run" >&2; break; }; sleep 1; done
export PERF_IN_LOCK_$H=1; if (( P )); then "$@"; else timeout 60 "$@"; fi
