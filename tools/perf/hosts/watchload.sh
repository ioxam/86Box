#!/bin/zsh
# watchload.sh <mac|linux> <file>: until it is stopped, notes every 3 s the programs over 20% of a core that are not 86Box
# Start it in the background beside a run and stop it after; undisturbed.py reads the file. A line "<time> 0 -" means: looked, nothing found
. ${0:A:h}/load.sh; [[ $# = 2 ]] || { head -3 $0 >&2; exit 2; }
if [[ $1 = mac ]]; then
  while :; do ps -Ao pcpu=,comm= -r | awk -v t=$(date +%s) '{p = $1; $1 = ""} p > 20 && !/86Box$/ {print t, p $0; n++} END {if (!n) print t, 0, "-"}'; sleep 3; done > $2
else
  # On Linux 86Box shows up as qt_thread, the name of its first thread
  exec ssh -n -o BatchMode=yes $PERF_LINUX 'export LC_ALL=C; timeout 7200 sh -c "while :; do top -b -n1 -d1 | awk -v t=\$(date +%s) \"NR > 7 && \\\$9 > 20 && \\\$12 !~ /86Box|qt_thre|perf|Xvfb/ {print t, \\\$9, \\\$12; n++} END {if (!n) print t, 0, \\\"-\\\"}\" || exit; sleep 3; done"' > $2
fi
