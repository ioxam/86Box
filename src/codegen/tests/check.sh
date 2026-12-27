#!/usr/bin/env bash
# check.sh: does a recompiler change keep the guest's results and its timing?
#
# check.sh [-a] [-j jobs] [-n seeds] [-o folder] <build of the change> <build of the base>
#
# Both are 86Box build folders made with -D DYNAREC_BENCH=ON (or dynarec_bench
# programs), from trees with the same version of this suite. Three steps:
#   1. the change passes every case, compiled code against the interpreter, in
#      the three FPU modes;
#   2. the guest's time stamp after every pass of the timing cases is the
#      same in both builds;
#   3. random programs end in the same state, at the same time, in both.
# -a: the timing on all CPUs of the list, not on three; -j: programs run at a
# time (4); -n: random programs per FPU mode (100, 0 for none); -o: where the
# output goes (check.out). Exit status 0: all the same.
set -u

all= jobs=4 seeds=100 out=check.out
usage() { sed -n '4p' "$0" | cut -c3- >&2; exit 2; }
while getopts aj:n:o: o; do
    case $o in a) all=1 ;; j) jobs=$OPTARG ;; n) seeds=$OPTARG ;; o) out=$OPTARG ;; *) usage ;; esac
done
shift $((OPTIND - 1))
[ $# = 2 ] || usage

prog() {
    local p=$1
    [ -d "$p" ] && p=$p/src/codegen/tests/dynarec_bench
    [ -x "$p" ] || { echo "no dynarec_bench in $1" >&2; exit 2; }
    echo "$(cd "$(dirname "$p")" && pwd)/$(basename "$p")"
}
new=$(prog "$1") || exit 2
old=$(prog "$2") || exit 2
mkdir -p "$out" && cd "$out" && rm -f ./*.txt ./*.err || exit 2

cpus="pentium2_deschutes pentium_p55c k6_2"
[ "$all" ] && cpus="$cpus i386dx i486dx i486dx2 pentium_p54c k5_5k86 winchip2 cx6x86mx pentiumpro"
modes=("" "--softfloat" "--softfloat --fpu-env")
bad=0

# Reads lines "<output file> <command>" and runs them, $jobs at a time. A
# program that fails says so in its output, which then differs. (To xargs a
# blank at the end of a line goes on to the next.)
run() { sed 's/ *$//' | xargs -P "$jobs" -L 1 bash -c 'f=$0; "$@" > "$f" 2> "$f.err" || echo "exit status $?" >> "$f"'; }

echo "1. compiled code against the interpreter"
for m in 0 1 2; do
    echo "validate-$m.txt $new --validate ${modes[$m]}$([ $m = 2 ] && echo ' --strict')"
done | run
for m in 0 1 2; do
    n=$(grep -E 'FAIL|exit status' "validate-$m.txt" "validate-$m.txt.err" | wc -l)
    echo "   [${modes[$m]:-default}] $(grep 'summary' "validate-$m.txt" || echo 'did not end')"
    if [ "$n" -ne 0 ] || ! grep -q 'summary' "validate-$m.txt"; then
        bad=1
        grep -hE 'FAIL|exit status' "validate-$m.txt" "validate-$m.txt.err" | head -10 | sed 's/^/     /'
    fi
done

# compare <what>: new-*.txt against old-*.txt. t60 waits for another thread,
# its time is not the same from run to run; nor is, right after it, the time
# of the interpreter's timer interrupts in t61.
compare() {
    for b in new old; do
        cat $b-"$1"-*.txt | sed -E '/^t60_/d; /^t61_/s/ t:[0-9a-f]+/ t:-/' > "$b.$1"
    done
    # the side with more differing lines: the other one may just lack them
    local n=$(diff "old.$1" "new.$1" | awk '/^</ { a++ } /^>/ { b++ } END { print (a > b ? a : b) + 0 }')
    echo "   $(wc -l < "new.$1" | tr -d ' ') lines, $n differ"
    [ "$n" = 0 ] && [ -s "new.$1" ] && return
    bad=1
    diff "old.$1" "new.$1" | grep '^[<>]' | head -10 | cut -c1-200 | sed 's/^/     /'
    echo "     (< base, > change; all of it: diff $PWD/old.$1 $PWD/new.$1)"
}

echo "2. the guest's timing"
for b in new old; do
    for m in 0 1 2; do
        for c in $cpus; do
            echo "$b-timing-$m-$c.txt ${!b} --timing --passes 5 ${modes[$m]} --tcpu $c"
        done
    done
done | run
compare timing

if [ "$seeds" -gt 0 ]; then
    echo "3. random programs"
    for b in new old; do
        for m in 0 1 2; do
            for ((s = 0; s < seeds; s += 5)); do
                e=$((s + 5 < seeds ? s + 5 : seeds))
                echo "$b-random-$m-$(printf %05d $s).txt ${!b} --passes 5 ${modes[$m]} --random $s $e"
            done
        done
    done | run
    compare random
fi

[ $bad = 0 ] && echo "all the same" || echo "DIFFERENT"
exit $bad
