# config.example.sh: settings of all tools in tools/perf. Copy it to config.sh (git-ignored) and fill in your own.
# How the tools read it: shell scripts source load.sh, Python scripts import config.py. PERF_CONFIG=<file> uses another file.

# --- The computer you sit at (here: a Mac, ARM64) ---
export PERF_WORK="$HOME/86box-perf"              # everything below lives here unless you say otherwise
export PERF_REPO="$PERF_WORK/86Box"              # git clone of 86Box
export PERF_TREES="$PERF_WORK/wt"                # its worktrees, one per branch
export PERF_BUILDS="$PERF_WORK/build"            # builds, one folder per name: $PERF_BUILDS/<name>
export PERF_RUNS="$PERF_WORK/runs"               # results
export PERF_LOCKS="$PERF_WORK/locks"             # queues of both machines
export PERF_GOLDEN="$PERF_WORK/golden/win98-v2"  # prepared Windows 98 disk (win98suite/golden.py); never started itself, only copies
export PERF_ROMS="$HOME/Library/Application Support/86Box/roms"

# --- The second computer (here: Linux, x86-64), used through ssh with a key ---
export PERF_LINUX="user@linux-host"              # as given to ssh
export PERF_LINUX_DIR="86box-perf"               # its work folder, relative to the home folder there
export PERF_LINUX_ROMS="86box-perf/roms"         # its ROM set, relative to the home folder there
export PERF_LINUX_CPUS="0-7,16-23"               # cores to measure on (taskset -c); on a Ryzen 9 9950X3D: those with the large cache
