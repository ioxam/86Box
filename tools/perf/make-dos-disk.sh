#!/bin/sh
# Build dos/dosbench-pristine.img: FreeDOS 1.4 with Phil's DOS Benchmark Pack
# in C:\DOSBENCH and an FDAUTO.BAT menu that dosbench.py drives with keys.
# macOS (hdiutil) or Linux (mtools). Neither download is redistributed here;
# get them from:
#   https://www.freedos.org/download/                  FD14-LiteUSB.zip
#   https://philscomputerlab.com/dos-benchmark-pack.html  dosbench_v1.6.zip
# Usage: make-dos-disk.sh <FD14-LiteUSB.zip> <dosbench_v1.6.zip>
set -eu
HERE=$(cd "$(dirname "$0")" && pwd)
FD=$1
PACK=$2
WORK=$(mktemp -d)
MNT="$WORK/mnt"
trap '[ "$(uname)" = Darwin ] && hdiutil detach "$MNT" >/dev/null 2>&1; rm -rf "$WORK"' EXIT
unzip -q "$FD" FD14LITE.img -d "$WORK"
unzip -q "$PACK" -d "$WORK/pack"
[ "$(uname)" = Darwin ] && xattr -cr "$WORK/pack"
mkdir -p "$HERE/dos"
# The installer's packages make room for the pack (it needs about 26 MB).
printf '%s\r\n' '@echo off' 'SET DOSDIR=\FREEDOS' 'SET PATH=\FREEDOS\BIN;\DOSBENCH' \
    'cd \DOSBENCH\MARKS' 'echo BENCH-MENU-READY' 'choice.exe /n /c:dqp3cl' \
    'if errorlevel 6 goto qloop' 'if errorlevel 5 goto chrisb' 'if errorlevel 4 goto bench3d' 'if errorlevel 3 goto pcpb' \
    'if errorlevel 2 goto quake' 'if errorlevel 1 goto doom' 'goto end' \
    ':doom' 'cd DOOMS' 'doom -config max.cfg -timedemo demo3' 'goto end' \
    ':quake' 'cd QUAKES' 'quake.exe +timedemo demo1 +exec mode0.cfg -nosound -nocdaudio' 'goto end' \
    ':pcpb' 'cd PCPBENCH' 'pcpbench /vgamode' 'goto end' \
    ':bench3d' 'cd 3DBENCH2' '3dbench2' 'goto end' \
    ':chrisb' 'cd CHRISB' 'bench' 'goto end' \
    ':qloop' 'cd QUAKES' 'quake.exe -nosound -nocdaudio +exec mode0.cfg' \
    ':end' 'echo BENCH-DONE' > "$WORK/fdauto.bat"
if [ "$(uname)" = Darwin ]; then
    mkdir -p "$MNT"
    hdiutil attach -imagekey diskimage-class=CRawDiskImage -mountpoint "$MNT" "$WORK/FD14LITE.img" >/dev/null
    rm -rf "$MNT/packages" "$MNT/setup.bat" "$MNT/freedos/setup"
    COPYFILE_DISABLE=1 cp -R "$WORK/pack" "$MNT/DOSBENCH"
    cp "$WORK/fdauto.bat" "$MNT/fdauto.bat"
    find "$MNT" -name '._*' -delete
    rm -rf "$MNT/.fseventsd"
    hdiutil detach "$MNT" >/dev/null
else
    # The FAT16 partition starts at sector 63
    IMG="$WORK/FD14LITE.img@@32256"
    export MTOOLS_SKIP_CHECK=1
    mdeltree -i "$IMG" ::packages ::freedos/setup
    mdel -i "$IMG" ::setup.bat
    mcopy -s -i "$IMG" "$WORK/pack" ::DOSBENCH
    mcopy -o -i "$IMG" "$WORK/fdauto.bat" ::fdauto.bat
fi
rm -f "$HERE/dos/dosbench-pristine.img"
mv "$WORK/FD14LITE.img" "$HERE/dos/dosbench-pristine.img"
chmod a-w "$HERE/dos/dosbench-pristine.img"
echo "built $HERE/dos/dosbench-pristine.img"
