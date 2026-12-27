#!/bin/zsh
# heavy.sh <mac|linux|both> <command...>: runs work that loads a machine without measuring (comparing pictures, long checks, small compilations)
# Waits while something is measured there; the next measurement waits until this is done. Several of these may run at once
. ${0:A:h}/load.sh; zmodload zsh/system
case $1 in mac|linux) A=($1);; both) A=(mac linux);; *) head -3 $0 >&2; exit 2;; esac; shift; N=()
for h in $A; do v=PERF_IN_LOCK_$h; w=PERF_IN_HEAVY_$h; [[ -z ${(P)v}${(P)w} ]] && N+=$h; mkdir -p $PERF_LOCKS/$h/queue $PERF_LOCKS/$h/heavy; touch $PERF_LOCKS/$h/guard; done
off() { for h in $N; do rm -f $PERF_LOCKS/$h/heavy/job.$$; done; }
trap off EXIT; trap 'exit 130' INT; trap 'exit 143' TERM
enter() { ( L=$PERF_LOCKS/$1; zsystem flock $L/guard || exit 1; [[ -f $L/pid ]] && kill -0 $(<$L/pid) 2>/dev/null && exit 1; echo "$2" > $L/heavy/job.$$ ) }
while :; do ok=1; for h in $N; do enter $h "$*" || { ok=0; break; }; done; (( ok )) && break; off; sleep 1; done
for h in $A; do export PERF_IN_HEAVY_$h=1; done
"$@"
