#!/bin/bash
# build.sh <86Box tree> <name> <folder>: builds the tree's Voodoo renderer as libraries, and the harness, on this computer
set -e
[ $# = 3 ] || { echo "usage: build.sh <86Box tree> <name> <folder>" >&2; exit 2; }
here=$(cd "$(dirname "$0")" && pwd); tree=$(cd "$1" && pwd); name=$2; mkdir -p "$3"; cd "$3"
cc=${CC:-cc}; machine=$(uname -m)
# As 86Box's Optimized build; VOODOO_CFLAGS=-march=armv8-a and the like for another processor
case $machine in arm64|aarch64) native="-mcpu=native" ;; *) native="-march=native" ;; esac
common="${VOODOO_CFLAGS:-$native} -std=gnu11 -fno-strict-aliasing -w -DUSE_DYNAREC -I$tree/src/include -I$tree/src/cpu -I$tree/src/codegen"
lib() { # <file> <defines>
    $cc $common -O3 -ffp-contract=fast -fomit-frame-pointer -fvisibility=hidden -fPIC -shared "-DSRC_RENDER=\"$tree/src/video/vid_voodoo_render.c\"" $2 -o "$1" "$here/render-library.c" -lm -lpthread
}
lib "lib-$name.so"
lib "lib-$name-check.so" -DCHECK_REGISTERS
[ "$machine" != x86_64 ] || lib "lib-$name-win.so" "-DCHECK_REGISTERS -DCHECK_WINDOWS"
$cc $common -O2 -o "harness-$name" "$here/harness.c" -lm -ldl -lpthread
echo "built $name on $machine"
