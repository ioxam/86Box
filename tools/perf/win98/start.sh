#!/bin/sh
# Start the Windows 98 VM in $BENCH_WIN98_VM (86box.cfg, disk, roms/) with its
# window and an automation socket; drive it with ctl.py. BIN is the 86Box binary.
# HOLD=1 starts it held (no emulated time passes until ctl.py steps it); HEADLESS=1 hides the window.
W=$(cd "${BENCH_WIN98_VM:-.}" && pwd)
rm -f "$W/auto.sock"
[ -n "$HEADLESS" ] && export QT_QPA_PLATFORM=offscreen
HOLDARG=""; [ -n "$HOLD" ] && HOLDARG=--automation-hold
cd "$W" && "${BIN:?set BIN to the 86Box binary}" \
    --automation "unix:$W/auto.sock" $HOLDARG -P "$W" -R "$W/roms" > "$W/86box.log" 2>&1
