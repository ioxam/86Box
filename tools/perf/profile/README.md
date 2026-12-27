# profile: where 86Box's time goes

A profile of a Windows 98 or DOS run, for each test in it: how much of the CPU thread's time is the guest's own code, and
how much is jumps between its blocks, memory routines, drawing, sound, timers and so on. 86Box spends most of its time in code it
made itself, which an ordinary profiler shows as one nameless lump. `name-routines.patch` makes 86Box write down what is where.

## Needed

- `../hosts/config.sh`, and what `../hosts` needs for Windows runs.
- Mac: Xcode (its `xctrace` records). It can ask for a password on the screen and then waits for ever, above all when
  `DevToolsSecurity -status` says that developer mode is off: do the first run by hand, not in a queue.
  `COUNTS_ONLY=1` needs none of this.
- Linux: `perf`, `kernel.perf_event_paranoid` at 2 or less, an AMD Zen processor. For Intel the precise event in `record-linux.py`
  has to be another one; we have not tried it.
- A build with the names. The patch is for builds used in profiles only and was made for upstream of 27 December 2026
  (eb9020764). It costs nothing while the guest runs.

        . ../hosts/load.sh; git -C $PERF_REPO worktree add --detach $PERF_TREES/names upstream/master
        git -C $PERF_TREES/names apply $PWD/name-routines.patch
        ../hosts/measure.sh mac anna ../hosts/build-mac.sh names names
        ../hosts/measure.sh linux anna ../hosts/build-linux.sh names names

## Running it

On the Mac, with everything else quiet:

    ../hosts/measure.sh mac anna ./profile-mac.sh games1 names dos:light,q3,unreal:light unpaced
    ../hosts/heavy.sh mac ./read-mac.py games1

On the Linux host, with a disk made by `../hosts/win98-linux-disk.py`:

    ../hosts/measure.sh linux anna ./profile-linux.sh games names unpaced      # prints the run's name
    ../hosts/heavy.sh linux ./read-linux.py <run name> [<run name> ...]

Only the cost of the CPU thread, exactly counted, without a profiler (Mac):

    COUNTS_ONLY=1 ../hosts/measure.sh mac anna ./profile-mac.sh old1 old 7zip:light unpaced
    ./cycles.py old1 new1 old2 new2
    old1                 7zip 1356 (IPC 5.58)

That is millions of cycles for one second of guest time, and instructions per cycle. Fewer cycles = faster. It is steadier than the
speed, because it doesn't count waiting for other threads.

## Reading the table

- One column per test. `speed, %` is emulated time over real time.
- `Mcycles per guest second`: the CPU thread's cost from the samples. `the same, second count`: on the Mac the kernel's exact
  count, on Linux plain cycle samples. The samples gave 3-6% less than that on the Mac and 4-14% less on
  Linux; if it is much more, don't trust the run.
- `guest blocks` is code made from the guest's own instructions, the next four rows are the recompiler's shared routines, the rest is
  86Box's C code, grouped by function name (`GROUPS` in `sort_samples.py`: the first pattern that fits decides).
- On the Mac a function counts for the group of the nearest caller that fits a pattern; on Linux no callers are recorded, so `memmove` called while
  drawing is drawing on the Mac and memory access on Linux. Compare builds on one machine, not the two machines with each other.
- `left out: our recorder`: the screenshots the test itself takes; not in any other number.
- `--- threads`: the Voodoo's drawing threads and the sound beside the CPU thread. If a drawing thread uses about as much
  as the CPU thread, the CPU thread may be waiting for it, and making the CPU thread faster then helps little.

A profile shows where to look. Whether a change helps is decided by runs without a profiler.

## Checking the profiler itself

`JIT_CAL=<n>` puts a known cost, n steps of one cycle (0 to 64), in front of every direct jump between blocks. The added cost must
turn up in `jumps between blocks` and nowhere else. Compare with `JIT_CAL=0`, which has the same extra jump and no steps:

    ../hosts/measure.sh linux anna ./profile-linux.sh cpu names unpaced --env JIT_CAL=64

In our single runs, 83-96% of the cost of 64 steps showed up there, on both machines. With 32 steps it was 90-165%: a shift of a few
percent between two rows means nothing.

| File | What it does |
|---|---|
| `name-routines.patch` | for 86Box: names of the shared routines (`JIT_MAP=<file>`, set by the scripts), `JIT_CAL` |
| `profile-mac.sh`, `thread-counts.py` | one recorded run on the Mac; the kernel's counts of every thread |
| `profile-linux.sh`, `record-linux.py` | one recorded run on the Linux host; the part that runs there |
| `read-mac.py`, `read-linux.py`, `samples-linux.py` | from the recording to the table; the part that runs there |
| `sort_samples.py` | the groups, the names, the table |
| `cycles.py` | counted cycles of one or more Mac runs |
