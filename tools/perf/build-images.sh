#!/bin/sh
# Assemble the boot-sector guests into floppy images (needs a clang with the x86 target).
set -eu
cd "$(dirname "$0")"
for g in boot fputest; do
    clang --target=i386-unknown-none-elf -c $g.S -o $g.o
done
python3 -I mkimg.py boot.o bench.img
python3 -I mkimg.py fputest.o fputest.img
# The IBM AT's 1985 BIOS boots 5.25" 1.2 MB disks only.
{ head -c 512 bench.img; head -c $((1228800 - 512)) /dev/zero; } > bench12.img
rm -f boot.o fputest.o
echo "built bench.img bench12.img fputest.img"
