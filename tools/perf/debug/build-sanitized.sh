#!/bin/bash
# build-sanitized.sh <address|undefined|thread> <worktree> <build>: builds 86Box with a checker of the compiler in it, here (macOS or Linux)
# address: use of freed or foreign memory; undefined: undefined C behaviour; thread: two threads at the same data without a lock.
# Result: $PERF_BUILDS/<build>. Without config.sh, set PERF_BUILDS. Such a build is several times slower: not for measuring.
D=$(cd "$(dirname "$0")" && pwd); [ -f "${PERF_CONFIG:-$D/../hosts/config.sh}" ] && . "$D/../hosts/load.sh"
[ $# = 3 ] && [ -n "$PERF_BUILDS" ] || { head -5 "$0" >&2; exit 2; }
S=$2; [ -d "$S" ] || S=$PERF_TREES/$2; [ -f "$S/CMakeLists.txt" ] || { echo "no 86Box source in $S" >&2; exit 2; }
B=$PERF_BUILDS/$3; mkdir -p "$PERF_BUILDS"; F="-g -fno-omit-frame-pointer"; O=()
case $1 in
  address)   O=(-D LIBASAN=ON);;
  undefined) F="$F -fsanitize=undefined -fno-sanitize=alignment,shift";;     # both are everywhere in an emulator, on purpose
  thread)    F="$F -fsanitize=thread";;
  *) head -5 "$0" >&2; exit 2;;
esac
if [ "$(uname)" = Darwin ]; then P=$(brew --prefix)/opt
  O+=(-D Qt6_ROOT="$P/qt" -D Qt6LinguistTools_ROOT="$P/qt" -D OpenAL_ROOT="$P/openal-soft" -D LIBSERIALPORT_ROOT="$P/libserialport" -D LibArchive_ROOT="$P/libarchive"); fi
{ [ -f "$B/build.ninja" ] || cmake -S "$S" -B "$B" -G Ninja -D CMAKE_BUILD_TYPE=Optimized -D CMAKE_C_FLAGS="$F" -D CMAKE_CXX_FLAGS="$F" \
    -D AUTOMATION=ON -D QT=ON -D USE_QT6=ON -D LIBRASHADER=OFF -D DISCORD=OFF "${O[@]}"; } > "$B.log" 2>&1 && nice cmake --build "$B" >> "$B.log" 2>&1
rc=$?; grep -E 'error:|undefined (reference|symbol)' "$B.log" | head; echo "build $3 with $1 checks: rc=$rc"; exit $rc
