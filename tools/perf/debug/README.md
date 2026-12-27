# debug: finding faults

Tools for the faults that show up seldom or without a message: hangs, crashes on reset or exit, gaps in the sound, two builds
that don't do the same. They run on macOS and Linux unless a line says otherwise.

| Tool | What for |
|---|---|
| `stacks.py <process id>` | what every thread of a hung program is doing |
| `watchdog.py --limit 300 -- <command>` | runs a command and saves the stacks if it hangs |
| `find-hang.py <machine> <build> --runs 20` | runs a machine many times; tells which runs hung or crashed, and keeps the evidence |
| `stress-reset.py <machine> <build>` | hard resets and exits at random moments |
| `build-sanitized.sh address <source> <build>` | an 86Box that reports use of freed memory (`address`), undefined C (`undefined`), or data that two threads use without a lock (`thread`) |
| `compare-builds.py <machine> <A> <B>` | runs two builds in step and shows the first difference in registers, memory or picture |
| `sound-gaps.patch`, `sound-gaps.py` | finds the moments when 86Box did not deliver its sound in time |
| `check-tune.c` | finds missing or repeated pieces in a recording of the suite's music |
| `not-responding.swift` | macOS: how often does the app start and never react? |
| `thread-states.py` | macOS: when did a thread wait, how long and for what? |

## What is needed

- Python 3. On Linux also `gdb`, and `xvfb-run` in front of the command if there is no screen.
- An 86Box built with `-D AUTOMATION=ON` (`../hosts/build-mac.sh` and `build-linux.sh` do that).
- `../hosts/config.sh` for the folders (see `config.example.sh`): `PERF_WORK`, `PERF_BUILDS`, `PERF_RUNS` and `PERF_ROMS`; `PERF_TREES` if you
  name a source folder without its path. Without that file set `BENCH_ROMS` to the ROM folder and give full paths.
- `<machine>` is the folder of an 86Box machine, with its disk images inside. The scripts work on copies and never write to it.
  `<build>` is a name in `PERF_BUILDS` or the path of the program.

Results go to `$PERF_RUNS/<tool>-<date>` or to `--out`. Exit code 0 means nothing was found.

These tools load the machine, so beside measurements they take their turn: `find-hang.py`, `stress-reset.py` and
`compare-builds.py` through `../hosts/heavy.sh mac`, `build-sanitized.sh` through `../hosts/measure.sh mac <who>`, as every build of 86Box.

## A hang

    ../hosts/heavy.sh mac ./find-hang.py ~/machines/test my-build --runs 20 --parallel 4 --end-ms 120000

The machine should switch itself off when it is done; a run that has not done so after `--end-ms` of emulated time is reported.
The last line counts the ends: `20 runs of my-build: 18 powered off, 2 still on`. The four bad ends mean different things:

- *still on*: the guest hangs, 86Box works. Look at `end.png` and at the registers and interrupt masks in `state.json`.
- *stands still*: 86Box answers, but no emulated time passes.
- *no answer*: 86Box itself hangs. `stacks-<id>.txt` shows where.
- *exit -11* or another number: a crash. Try a build from `build-sanitized.sh`.

Always run the same number of runs with the build before the change. With no hang in 20 runs, one that comes in 1 of 10 runs is
still missed in 12% of all tries.

## A crash on reset or exit

    ../hosts/measure.sh mac anna ./build-sanitized.sh address ~/src/86Box asan
    ../hosts/heavy.sh mac ./stress-reset.py ~/machines/test asan --resets 200 --exits 20

Each bad end is printed with the first line of the report; the whole report is in `log-<n>.txt`.

## Two builds

    ../hosts/heavy.sh mac ./compare-builds.py ~/machines/test old-build old-build     # must say: no difference
    ../hosts/heavy.sh mac ./compare-builds.py ~/machines/test old-build new-build

## Sound

`sound-gaps.patch` makes 86Box write down when its sound was late. It is for the OpenAL output of upstream commit eb9020764, and for
looking only, not for a release. Build it, and run a program at normal speed with the suite's music in the background:

    . ../hosts/load.sh
    git -C $PERF_REPO worktree add --detach $PERF_TREES/sound eb9020764
    git -C $PERF_TREES/sound apply $PWD/sound-gaps.patch
    ../hosts/measure.sh mac anna ../hosts/build-mac.sh sound sound
    mkdir -p $PERF_WORK/gaps/1
    SOUND_GAPS_DIR=$PERF_WORK/gaps/1 ../hosts/measure.sh mac anna ../win98suite/bench.py run cinebench:light \
      --bin sound --mode paced --opt bgaudio.wav=1
    ./sound-gaps.py $PERF_WORK/gaps/1 <run folder>/run.json

Use an empty folder for every run. Look at the source with the most seconds `with sound`: that is the music. The others are silent, and don't matter.

| Column | Meaning | Good |
|---|---|---|
| `gaps`, `longest ms` | how often the source ran dry or came more than 0.1 s behind, and for how long: this is heard | 0 |
| `lost` | blocks thrown away because the queue was full: 86Box made sound faster than it was played; a piece is missing | 0 |
| `least ms left`, `usual` | the shortest reserve in the whole run, and in a usual second. Only an estimate by the clock: a little below 0 is no gap, OpenAL was still playing | does not get much worse than with the old build |

A good run on the M6 (Cinebench, 100% speed) gave for the music 0 gaps, 0 lost, least -36.5 ms, usual -1.8 ms. When the
machine switches off, the last blocks of all sources come at once and some are lost; the tool names them apart.

To check that no piece of the music was lost or repeated:

    cc -O2 -o check-tune check-tune.c -lm
    ./check-tune $PERF_WORK/gaps/1/<source>-<rate>.raw <rate>

It must say `0 windows with a jump`.

## Things to know

- Plant a fault before you trust a "nothing found": stop 86Box with `kill -STOP`, or compare with another CPU speed.
- macOS: `sample` can hang while a window that asks for the right to debug is open and nobody answers it. The scripts give up
  after 60 seconds and say so.
- Reading the stacks stops the program for a moment, on Linux up to 5 seconds. Don't do it in a run that measures time or sound.
- Linux: by default a debugger may only look into programs that allow it. Those that these scripts start themselves do.
