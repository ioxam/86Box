#!/bin/bash
# compare.sh <old> <new> [random states]: do two renderers draw the same? Scenes and random triangles, every pixel, registers too, on both computers
# Prints one line per part; exit code 0 only if every one says "equal". 160000 states without a number; SEED=<n> repeats a run
if [ "$1" = --here ]; then # <folder> <old> <new> <states> <seed>: the part that runs on each computer
    cd "$2/out" || exit 2; old=$3; new=$4; states=$5; seed=$6; kinds="check check check check"; [ "$(uname -m)" = x86_64 ] && kinds="check win check win"
    part() { name=$1; shift; nice "./harness-$new" "$@" > "result-$name.txt" 2>&1 || touch failed; }
    rm -f failed result-*.txt; shopt -s nullglob; all=(../scenes/*.bin); some=(); n=0
    for ((i = 0; i < ${#all[@]}; i += (${#all[@]} + 7) / 8)); do some+=("${all[$i]}"); done # up to 8 of them lend their modes to the random triangles
    for kind in $kinds; do
        mine=(); for ((i = n; i < ${#all[@]}; i += 4)); do mine+=("${all[$i]}"); done
        [ ${#mine[@]} = 0 ] || part "scenes-$n-$kind" compare "lib-$old-$kind.so" "lib-$new-$kind.so" "${mine[@]}" &
        part "random-$n-$kind" random "lib-$old-$kind.so" "lib-$new-$kind.so" $((seed + n)) $((states / 4)) "${some[@]}" &
        n=$((n + 1))
    done; wait
    for f in result-*.txt; do grep -hE '^REGISTER|^DIFFERENT: [0-9]+ values' "$f" | head -1; echo "$(uname -m) $(basename "$f" .txt | cut -c8-): $(tail -1 "$f")"; done
    [ ! -e failed ]; exit
fi
[ $# -ge 2 ] || { head -3 "$0" >&2; exit 2; }
here=$(cd "$(dirname "$0")" && pwd); . "$here/../hosts/load.sh"
[ -n "$PERF_IN_HEAVY_mac" ] || exec "$PERF_HOSTS/heavy.sh" both "$here/compare.sh" "$@"
seed=${SEED:-$((RANDOM * 32768 + RANDOM))}; echo "seed $seed"
linux "tools/voodoo/compare.sh --here voodoo $1 $2 ${3:-160000} $seed" > "$PERF_WORK/voodoo/linux.txt" 2>&1 & other=$!
"$here/compare.sh" --here "$PERF_WORK/voodoo" "$1" "$2" "${3:-160000}" $seed; a=$?
wait $other; b=$?; cat "$PERF_WORK/voodoo/linux.txt"
[ $a = 0 ] && [ $b = 0 ] && echo "all equal" || { echo "NOT EQUAL, or a part did not run"; exit 1; }
