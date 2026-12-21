# Windows 98 suite

Repeatable Windows 98 SE runs on a golden image, for the plan in
`tools/perf/PLAN.md` (branch `bench/tools`): emulated machine ASUS P3B-F,
Pentium II Deschutes, 256 MB, Voodoo3 3500 AGP, AWE64 Gold.

The guest and the host share nothing while the guest runs. The host writes
`C:\BENCH\JOB.INI` into the run's disk copy before boot and reads
`C:\BENCH\RESULTS` from it after Windows powers off; meanwhile it only watches
(speed, screenshots, 86Box's recording of the sound card's output). No serial
port, no network, no access to guest memory.

## Requirements

86Box built with `-D AUTOMATION=ON`, mtools (`brew install mtools`), the 86Box
ROM set (`BENCH_ROMS`, default `~/Library/Application Support/86Box/roms`), an
installed Windows 98 VM folder (`86box.cfg`, `hd1.vhd`, `nvr/`) with AutoIt
3.2.12.1 and the test programs. `--bin base` or `--bin integration` means
`$BENCH_BUILDS/<name>/src/86Box.app` (default: `build/` beside the worktrees).

## Golden image

```
python3 golden.py <installed VM folder> <golden folder>
```

Clones the VM (the source is never changed), copies `guest/` to `C:\BENCH`
with `BENCH.AU3` in the StartUp folder, and boots once with the `prep` job:

- background startup programs off (registry checker, Task Monitor, 3dfx tools,
  Winamp agent) and the Task Scheduler off;
- power scheme "Always On" with idle, monitor and disk timeouts at never;
  screen saver off;
- delayed disk writes off, so each result line is on disk once written;
- ScanDisk after an unclean shutdown off.

It then checks all of that offline (the runner's log, the registry hives with
`creg.py`, `MSDOS.SYS`), removes the job's leftovers, and stores `hd1.vhd`,
`nvr/` and `manifest.json` (SHA-256s, source, build, suite commit) read-only.
A golden folder is never rebuilt in place. Never boot a golden image directly.

## Runs

```
python3 run.py <golden folder> <test> [--bin integration] [--mode paced|unpaced]
               [--opt q3.demo=four] [--mhz 450] [--out runs] [--keep-disk]
```

- `paced`: real time, as a user runs it; the speed trace (86Box's speed every
  second) shows whether the host keeps up. For the clock ladder.
- `unpaced`: held and stepped one emulated second at a time as fast as the host
  goes; the speed is the host's headroom. For comparing builds.

Each run folder has `run.json` (scores, every guest step in emulated time, speed
over each test's begin..end window, build commit, golden SHA-256, host), the
runner's `results/`, a frame every 15 emulated seconds in `frames/`, and the
sound streams in `audio/`. The disk copy is deleted unless `--keep-disk`.

Guest step times come from the guest clock: 86Box sets it from the host clock at
start-up (time sync on) and it then runs on emulated time, so its distance from
the launch time is emulated time, to about a second.

## Tests

| Test | What it runs | Results |
|---|---|---|
| `q3` | Quake III Arena 1.32 `timedemo` (`[q3] demo=four`) | `q3_frames`, `q3_seconds`, `q3_fps`; `Q3CONSOLE.LOG`, `Q3CONFIG.CFG` |
| `superpi` | Super PI 1.1e, `[superpi] digits=1M` (16K..32M) | `superpi_ms` (guest GetTickCount, start to finish), `superpi_rec_s` (Super PI's own, whole seconds); `PI_REC.TXT` |
| `prime95` | Prime95 24.14 Options > Benchmark: FFTs 512K..4096K, trial factoring 58..67 bits (x87) | `p95_fft_<size>_ms`, `p95_tf_<bits>_ms` (Prime95's RDTSC times), `p95_fft_sum_ms`, `p95_ms`; `P95RESULTS.TXT` |
| `idle` | the desktop for `[idle] seconds` | — |
| `explore` | starts `[explore] run=` and logs its windows, text, controls and menu tree; with `menu=A\|B` picks that menu path and logs again | steps only: for writing new tests |
| `prep` | the golden image's one-time settings (golden.py only) | `prep=done` |

A new test is `guest/TESTS/<NAME>.AU3` with a `Test<Name>()` function, plus an
`#include` and a `Case` in `guest/RUNNER.AU3`. run.py copies `guest/` from the
checkout into every run's disk copy (run.json records its hash and the suite
commit), so only a change to the prep settings needs a new golden image.

## Summaries

```
python3 summarize.py runs/<folder>/*
```

Groups runs by test, build, mode and clock and prints each numeric result and
each test window's speed as mean, min, max and coefficient of variation.

## AutoIt 3.2.12.1 on Windows 98: what bit us

- `Step` is a keyword (`For ... Step`): no function of that name.
- No `@MSEC`; the runner takes milliseconds from `GetLocalTime`.
- `RegRead` returns `REG_BINARY` as hex text without `0x`.
- `IniRead` strips the quotes around a value: give paths with spaces in their
  8.3 form in job options (`C:\PROGRA~1\SUPER_PI\SUPER_PI.EXE`).
- A script error opens a modal dialog and the guest never powers off: the run
  ends at its timeout with `timeout.png` showing the error.

## First results (Apple M6, December 2026)

Quake III `demo four`, Pentium II 450:

| Build | Mode | fps (guest) | Speed in the demo | Run |
|---|---|---|---|---|
| integration | paced | 58.0 / 58.1 | 100% throughout | 86 emulated s in 87 s |
| base | unpaced | 46.5 / 47.1 | median 237-242% | 92-96 emulated s in 31-33 s |
| integration | unpaced | 46.4 / 46.9 | median 237-238% | 92 emulated s in 31 s |

Unpaced, the guest's own score drops from 58 to 47 fps: the Voodoo3 renders on
host threads that run on wall time, so when the emulated CPU runs ahead of real
time the guest waits longer, in emulated time, for the card. Guest scores are
only comparable between runs of the same mode.
