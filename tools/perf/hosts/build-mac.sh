#!/bin/zsh
# build-mac.sh <worktree> <name>: builds the 86Box app as we measure it; <worktree> is a folder or a name in $PERF_TREES
# Result: $PERF_BUILDS/<name>/src/86Box.app; messages: $PERF_BUILDS/<name>.log. Unchanged parts are not built again
. ${0:A:h}/load.sh; [[ $# = 2 && $2 != */* ]] || { head -3 $0 >&2; exit 2; }
S=$1; [[ -d $S ]] || S=$PERF_TREES/$1; [[ -f $S/CMakeLists.txt ]] || { echo "no 86Box source in $S" >&2; exit 2; }
B=$PERF_BUILDS/$2; P=$(brew --prefix)/opt; mkdir -p $PERF_BUILDS
{ [[ -f $B/build.ninja ]] || cmake -S $S -B $B -G Ninja -D CMAKE_BUILD_TYPE=Optimized -D AUTOMATION=ON -D QT=ON -D USE_QT6=ON \
    -D LIBRASHADER=OFF -D DISCORD=OFF -D Qt6_ROOT=$P/qt -D Qt6LinguistTools_ROOT=$P/qt -D OpenAL_ROOT=$P/openal-soft \
    -D LIBSERIALPORT_ROOT=$P/libserialport -D LibArchive_ROOT=$P/libarchive && nice cmake --build $B; } > $B.log 2>&1
rc=$?; grep -E 'error:|undefined' $B.log | head; echo "build $2 rc=$rc"; exit $rc
