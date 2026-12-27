# load.sh: reads the settings; source it from any bash or zsh script: . "$(dirname "$0")/../hosts/load.sh"
if [ -n "$ZSH_VERSION" ]; then eval 'PERF_HOSTS=${${(%):-%x}:A:h}'; else PERF_HOSTS=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd); fi
export PERF_HOSTS PERF_CONFIG="${PERF_CONFIG:-$PERF_HOSTS/config.sh}"
[ -f "$PERF_CONFIG" ] || { echo "no $PERF_CONFIG: copy config.example.sh to config.sh and fill it in" >&2; exit 2; }
. "$PERF_CONFIG"
# The Windows 98 suite has its own names for them; one that is set already stays
export BENCH_ROMS="${BENCH_ROMS:-$PERF_ROMS}" BENCH_BUILDS="${BENCH_BUILDS:-$PERF_BUILDS}" BENCH_GOLDEN="${BENCH_GOLDEN:-$PERF_GOLDEN}"
export BENCH_RUNS="${BENCH_RUNS:-$PERF_RUNS}" BENCH_REPO="${BENCH_REPO:-$PERF_REPO}" BENCH_TREES="${BENCH_TREES:-$PERF_TREES}"
export BENCH_SOCKETS="${BENCH_SOCKETS:-$PERF_WORK/sock}"
# linux '<command>': runs it on the second computer, in its work folder
linux() { ssh -n -o BatchMode=yes "$PERF_LINUX" "cd $PERF_LINUX_DIR && $1"; }
# to_linux '<command>': the same, with our standard input passed on
to_linux() { ssh -o BatchMode=yes "$PERF_LINUX" "cd $PERF_LINUX_DIR && $1"; }
# send_tools: brings the copy of tools/perf on the second computer ($PERF_LINUX_DIR/tools) up to date, without settings and results
send_tools() { COPYFILE_DISABLE=1 tar -C "$PERF_HOSTS/.." --exclude config.sh --exclude runs --exclude __pycache__ --exclude '.bg.wav' -cf - . | ssh -o BatchMode=yes "$PERF_LINUX" "mkdir -p $PERF_LINUX_DIR/tools && tar -C $PERF_LINUX_DIR/tools --warning=no-unknown-keyword -xf -"; }
