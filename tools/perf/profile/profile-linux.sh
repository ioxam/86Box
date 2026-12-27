#!/bin/zsh
# profile-linux.sh <disk> <build> <unpaced|paced> [more options of win98-linux.py]: one Windows 98 run on the second computer with perf
# Prints the run's name for read-linux.py. The disk is made by hosts/win98-linux-disk.py
. ${0:A:h}/../hosts/load.sh; [[ $# -ge 3 ]] || { head -3 $0 >&2; exit 2; }
exec $PERF_HOSTS/win98-linux.py --runner profile/record-linux.py --disk $1 --mode $3 "${@:4}" $2
