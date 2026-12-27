# Windows 98 suite

Repeatable Windows 98 SE runs on a golden image (a prepared disk that is only ever
copied): emulated machine ASUS P3B-F, Pentium II Deschutes, 256 MB, Voodoo3 3500 AGP,
AWE64 Gold. It runs on a Mac; for Linux see `../hosts`.

The guest and the host share nothing while the guest runs. The host writes
`C:\BENCH\JOB.INI` into the run's disk copy before boot and reads
`C:\BENCH\RESULTS` from it after Windows powers off; meanwhile it only watches
(speed, screenshots, 86Box's recording of the sound card's output). No serial
port, no network, no access to guest memory, no keys or clicks sent in.

## Start here: bench.py

First fill in `../hosts/config.sh`, make the golden image (below) and two builds, here called `old` and `new`:

```
../hosts/measure.sh mac anna ../hosts/build-mac.sh <worktree> new
../hosts/measure.sh mac anna python3 bench.py compare quick --builds old,new --rounds 2    # taking turns, ~2 min a run
```

Everything that starts 86Box goes through `../hosts/measure.sh` like this. More commands:

```
python3 bench.py list                                       # tests, variants, presets, builds
python3 bench.py run cpu --bin new                          # ~1 min: CPU work (integer, MMX, raytracing)
python3 bench.py run full --bin new --rounds 3              # final numbers for one build
python3 bench.py run superpi:light,dos:doom+quake --bin new # any tests, any variants
python3 bench.py compare fpu --softfloat --builds old,new --rounds 2    # the softfloat FPU
python3 bench.py summary <folder>                           # one run, or a folder of runs
python3 bench.py report <compare folder> --builds old,new   # Markdown tables
python3 bench.py build <branch> --name new                  # makes the worktree too
python3 bench.py pgo <name>                                 # profile-guided build <name>-pgo, trained on full + fpu
```

Results go to `$PERF_RUNS`; `run` and `compare` print the folder. `pgo` needs a worktree with the PGO option of the
branch `perf/pgo` of this fork.

Every benchmark has a `light` variant (the same kind of load, less repetition: for
iterating) and a `full` one (the whole benchmark: for final numbers):

| Test | light | full |
|---|---|---|
| `dos` | Doom max details, Quake 320x200 | + Doom min details, Quake 640x480, PC Player 320/640, Chris's 3D 320/640 |
| `superpi` | 256K digits | 1M digits |
| `prime95` | FFTs 512K..1024K (x87) | all FFTs 512K..4096K and trial factoring |
| `cinebench` | raytracing | raytracing, shading (C4D) |
| `q3` | demo four | demo four |
| `unreal` | 1 flyby cycle | 2 cycles |
| `3dmark99` | Synthetic CPU 3D Speed | all 26 tests |
| `3dmark2000` | CPU Speed | all 22 tests |
| `finalreality` | Robots, City scene | all 8 tests |
| `sandra` | CPU, CPU multimedia | + memory, drives |
| `winbench` | Business Graphics WinMark 99 | + High-End Graphics WinMark 99 |
| `aida64` | stability test, 60 guest s: CPU, FPU, caches and memory at once | the same, 300 s |
| `halflife` | tram ride, software renderer | the same |
| `7zip` | LZMA benchmark, 256 KB dictionary | 2 MB dictionary |
| `media` | two videos, MP3 for 20 s | the same, MP3 for 60 s |

Presets, each one boot:

| Preset | Tests | Unpaced on the M6 | Use |
|---|---|---|---|
| `cpu` | `dos:light`, `sandra:light`, `cinebench:light` | ~1 min a run | CPU and recompiler work: no FPU- or Voodoo-bound tests |
| `quick` | `dos:light`, `superpi:light`, `prime95:light`, `q3`, `3dmark2000:light` | ~2 min a run (324 emulated s) | checking a change while iterating |
| `light` | every test, light | ~5.5 min (836 emulated s) | a broader check |
| `full` | every test, full | ~17.5 min (~2640 emulated s) | final numbers |
| `fpu-fast` | `superpi:light`, `prime95:light`, `sandra:light`, `cinebench:light` | ~2–3 min | FPU iteration (recompiler x87, or `--softfloat`) |
| `fpu` | `dos:light`, `superpi:full`, `prime95:full`, `cinebench:full`, `q3`, `3dmark99:light`, `3dmark2000:light` | | FPU work; with `--softfloat` |

The VM uses the recompiler's x87 (host doubles), 86Box's default. `--softfloat`
(on `run`, `compare` or run.py) sets `fpu_softfloat = 1` in the run's config for
86Box's softfloat x87, which is exact and much slower. run.json records it as `fpu`, and summaries keep
the two apart.

`compare` runs the builds in turn (A B C A B C ...) and prints each result and
each test window's speed for every build, with the difference from the first;
differences inside the runs' spread are not marked, and with one run of a build
none are: use `--rounds 2` or more. Unpaced, only wall time and
speed % are host speed: the guest's own scores see emulated time (Quake III's fps
even drops when the host runs ahead of the Voodoo threads), so a difference there
is marked "changed" (the guest behaved differently), not better or worse.

## Requirements

86Box built with `-D AUTOMATION=ON`, mtools (`brew install mtools`), the 86Box
ROM set, and an installed Windows 98 machine with the programs below.

The scripts read `../hosts/config.sh` by themselves: ROMs, builds (`--bin new` means
`$PERF_BUILDS/new/src/86Box.app`), golden image, results, worktrees. A variable set
by hand goes first: `BENCH_ROMS`, `BENCH_BUILDS`, `BENCH_GOLDEN`, `BENCH_RUNS`,
`BENCH_REPO`, `BENCH_TREES`, `BENCH_SOCKETS` (a short path). Without config.sh
everything is looked for five folders above this one, and results go to `runs/` here.
`BENCH_TEMPLATE=<file>` takes the machine's settings from another file than
`86box.cfg.template`, for example with another video card.

### What must be on the disk

We can't pass on our disk: the programs belong to others. Install your own Windows 98 SE on the machine of
`86box.cfg.template`, with the drivers of the Voodoo3 and the AWE64. The machine's folder needs `86box.cfg`, `nvr/` and `hd1.vhd`,
a VHD of fixed size, 63 sectors, 16 heads, 16644 cylinders (8 GB), with FAT32 in its first partition. Only the
programs of the tests you run are needed, in exactly these folders and versions: the tests click their way through the windows.

| Program | Folder in the guest | Test |
|---|---|---|
| AutoIt 3.2.12.1, opens `.au3` files | any | all |
| PhilsComputerLab's DOS Benchmark Pack | `C:\dosbench` | `dos`, also `../doscpus` |
| Super PI 1.1e | `C:\Program Files\SUPER_PI` | `superpi` |
| Prime95 24.14 | `C:\Program Files\Prime95` | `prime95` |
| Cinebench 2000 | `C:\Program Files\Cinebench 2000` | `cinebench` |
| Quake III Arena 1.32 | `C:\Program Files\Quake III Arena` | `q3` |
| Unreal 226 | `C:\Program Files\Unreal` | `unreal` |
| 3DMark 99 Max Pro | `C:\Program Files\3DMark 99 Max` | `3dmark99` |
| 3DMark2000 Pro | `C:\Program Files\MadOnion.com\3DMark2000` | `3dmark2000` |
| Final Reality 1.01 | `C:\Program Files\Final Reality` | `finalreality` |
| SiSoft Sandra 2001 Professional | `C:\Program Files\SiSoftware\SiSoft Sandra 2001 Professional` | `sandra` |
| WinBench 99 1.0 | `C:\Program Files\ZDBENCH` | `winbench` |
| AIDA64 Extreme 5.99 | `C:\Program Files\aida64extreme599` | `aida64` |
| Half-Life 1.1.0.8 | `C:\Program Files\Sierra\Half-Life` | `halflife` (needs a demo, see below), `media` (its videos) |
| 7-Zip 9.20 | `C:\Program Files\7-Zip` | `7zip` |
| Winamp 2.76, with its `demo.mp3` | `C:\Program Files\Winamp` | `media`, background audio |
| Windows Media Player (`mplayer2.exe`) | `C:\Program Files\Windows Media Player` | `media` |

## Golden image

```
python3 golden.py <installed VM folder> <golden folder> --bin <build>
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
python3 run.py <golden folder> <test> --bin new [--mode paced|unpaced]
               [--opt q3.demo=four] [--mhz 450] [--out <folder>] [--keep-disk]
```

- `paced`: real time, as a user runs it; the speed trace (86Box's speed every
  second) shows whether the host keeps up. For the clock ladder.
- `unpaced`: fast forward (`ff on`), as fast as the host goes; the speed
  (emulated ms over wall ms, sampled every 0.25 s) is the host's headroom. For
  comparing builds.
- `--mhz`: 350, 400 or 450 on any build; 500 to 1200 in 50 MHz steps on a build
  with such entries added to the Pentium II Deschutes in `src/cpu/cpu_table.c`
  (86Box has none). The run stops if 86Box runs another speed than asked.

Each run folder has `run.json` (scores, every guest step in emulated time, speed
over each test's begin..end window: its wall time interpolated at both ends,
emulated over wall as `speed %`, and the spread of the 0.25 s samples, build commit, golden SHA-256, host), the
runner's `results/`, a frame every 5 emulated seconds in `frames/`, and the
sound streams in `audio/` only with `--audio` (about 2 GB per hour of run). The disk copy is deleted unless `--keep-disk`.
`run.json` and the golden image's `manifest.json` hold paths of your computer: don't publish them as they are.

Guest step times come from the guest clock. With time sync on, 86Box sets the
RTC from the host clock whenever emulation resumes (`src/runctl.c`), so a run is
one release from held, in both modes: the RTC is set once and then runs on
emulated time, and a guest clock reading minus that moment is emulated time, to
the RTC's whole second. (Stepping, `step 1000` in a loop, resyncs it every
emulated second and puts the guest clock on wall time.)

## The 86Box window

It opens at the top right of the desktop (86Box's own remembered position in the
run's config; `BENCH_WINDOW=x,y` moves it). 86Box takes the keyboard focus when
its window opens, and keys typed then reach the guest: at power-on the BIOS stops
on "Keyboard error". So the guest starts held and the runner gives the focus back
to the app that had it before releasing the guest. Clicking into the window and
typing during a run can still disturb it.

## Tests

| Test | What it runs | Results |
|---|---|---|
| `q3` | Quake III Arena 1.32 `timedemo` (`[q3] demo=four`) | `q3_frames`, `q3_seconds`, `q3_fps`; `Q3CONSOLE.LOG`, `Q3CONFIG.CFG` |
| `superpi` | Super PI 1.1e, `[superpi] digits=1M` (16K..32M) | `superpi_ms` (guest GetTickCount, start to finish), `superpi_rec_s` (Super PI's own, whole seconds); `PI_REC.TXT` |
| `prime95` | Prime95 24.14 Options > Benchmark: FFTs 512K..4096K, trial factoring 58..67 bits (x87) | `p95_fft_<size>_ms`, `p95_tf_<bits>_ms` (Prime95's RDTSC times), `p95_fft_sum_ms`, `p95_ms`; `P95RESULTS.TXT`. `prime95:check` runs its torture test instead, the suite's x87 accuracy check: the 1024K FFT length (~20 emulated min, at ~0.6x real time with softfloat), `p95_selftest=ok` or `failed`. For `--softfloat`: the default FPU fails it at once (rounding error 14), as its registers are host doubles; `P95TORTR.TXT` |
| `cinebench` | Cinebench 2000 `[cinebench] tests=raytracing,shading_c4d` (and `shading_gl`), clicked at fixed points of its window | `cb_<test>` (CB, from its Result To Clipboard report), `cb_<test>_ms`; `CINEBENCH.TXT` |
| `unreal` | Unreal 226 (Glide) `timedemo 1 0 <cycles>` on the intro flyby, typed on its command line | `unreal_c<n>_fps`, `_frames`, `_seconds` per cycle, `unreal_fps`; `UNREAL.LOG` |
| `3dmark2000` | 3DMark2000 Pro custom benchmark, `[3dmark2000] tests=all` or groups `game1,game2,cpu,fill,poly,texture,bump,quality`; 1024x768 16-bit, title screens off (`titles=1` keeps them) | every RESULTS row of Show Details: `3dm_score`, `3dm_cpu_speed`, `3dm_game_1_helicopter_low_detail`, ...; `3dm_ms`; `3DMARK2000.TXT` |
| `3dmark99` | 3DMark 99 Max Pro, `[3dmark99] tests=all` or groups `game1,game2,cpu,fill,texture,filter,polygons,quality,bump`; 800x600 16-bit, title screens off | `3dm99_score` (3DMarks, with both game tests), `3dm99_cpu` (CPU 3DMarks), `3dm99_ms`. The per-test numbers are only in its Result Browser's grid, which AutoIt cannot read |
| `finalreality` | Final Reality 1.01 Advanced Options, `[finalreality] tests=all` or `blur,chaos,pixel25,robots,fill,city,transfer2d,transfer3d`; once each, sound off | `fr_score` (Reality marks, with all 8), `fr_3d`, `fr_2d`, `fr_bus`, each test's raw speed (`fr_robots_fps`, `fr_fill_mpixels`, ...), `fr_ms`; `FR.TXT` (its results tabs, parsed by `scores.parse_fr`) |
| `sandra` | SiSoft Sandra 2001 Pro batch report (`sandra /r`), `[sandra] modules=CPUBench,CPUMMBench,MemBench` (also `DriveBench`, `VideoBench`, `CDROMBench`) | this machine's line of each module (`sandra_cpu_dhrystone_alu`, `sandra_cpu_whetstone_fpu`, `sandra_memory_int_alu_ram_bandwidth`, ...) and the breakdowns, `sandra_ms`; `SANDRA.TXT` (parsed by `scores.parse_sandra`) |
| `winbench` | WinBench 99 1.0 batch mode (`ZDBUI32 /auto=<.zdr>`), `[winbench] tests=business` or groups `business,highend,cpu,fpu,disk`; clicks through its System Configuration Problem wizard (the taskbar is always on top). Only the Graphics WinMarks are in the presets: Windows GDI drawing through the Voodoo3's 2D engine, which nothing else covers. CPUmark 99 (~6 emulated min) and FPU WinMark repeat the CPU and FPU tests; Disk WinMark measures the host's file cache | `winbench_business_graphics_winmark_99`, `winbench_high_end_graphics_winmark_99`, the High-End applications (`winbench_he_photoshop_4_0`, ...), `winbench_ms`; `WINBENCH.TXT` (its text exports, parsed by `scores.parse_winbench`) |
| `aida64` | AIDA64 Extreme 5.99's System Stability Test for a fixed guest time (`aida64.seconds`, `aida64.stress=cpu,fpu,cache,memory`). AIDA64 checks its own results. No score: the measure is the speed over the window, as `aida64 speed %` | `aida64_stress` (ok or failed), AIDA64.TXT |
| `halflife` | Half-Life 1.1.0.8 timedemo of the tram ride (your own recording, see below), software renderer, 640x480 | `halflife_fps`; `HLCONSOL.LOG` |
| `7zip` | 7-Zip 9.20's benchmark, one thread | `7zip_mips`, `7zip_compress_mips`, `7zip_decompress_mips`; `7ZIP.TXT` |
| `media` | Half-Life's sierra.avi and valve.avi in Media Player, then Winamp's demo.mp3; `--opt media.play=midi`: a MIDI file (`media.midi`, `media.midi_s`) on the sound card's synthesizer | none: the speed over `media_video`, `media_mp3`, `media_midi` |
| `dos` | real DOS before Windows (see below), `[dos] tests=doom,quake` or `dos:doom+quake` | `dos_<test>_fps`; `<TEST>.TXT` |
| `idle` | the desktop for `[idle] seconds` | — |
| `explore` | starts `[explore] run=` and logs its windows, text, controls and menu tree; `menu=A\|B` then picks a menu path, `clicks=x,y;x,y` clicks screen points; each wait is OCR'd and the clipboard logged | steps and `run.json` `ocr`: for writing new tests |
| `prep` | the golden image's one-time settings (golden.py only) | `prep=done` |

### Half-Life's demo

It is not in git: the file very probably holds a hash of the game's CD key, so everyone records their own and
**must not publish it**.

```
../hosts/measure.sh mac anna python3 bench.py run halflife --bin new --opt halflife.record=c0a0
mkdir -p guest/ASSETS; cp <run folder>/results/HLBENCH.DEM guest/ASSETS/      # git ignores it there
```

From then on every run gets it. Without it the presets leave `halflife` out and say so. Speeds are comparable only between
runs of the same recording.

### Adding a test

A new test is `guest/TESTS/<NAME>.AU3` with a `Test<Name>()` function, plus an
`#include` and a `Case` in `RunTest` in `guest/RUNNER.AU3`. run.py copies `guest/` from the
checkout into every run's disk copy (run.json records its hash and the suite
commit), so only a change to the prep settings needs a new golden image.

## DOS benchmarks (dos.py)

PhilsComputerLab's DOS Benchmark Pack (`C:\dosbench`) runs in real DOS mode, as
F8 > "Command prompt only" would boot it, still with nothing sent to the guest:
in the run's own disk copy (never the golden image) `MSDOS.SYS` gets `BootGUI=0`
and `AUTOEXEC.BAT` calls `C:\BENCH\DOSBENCH.BAT`, then `WIN`. Windows then starts
as usual and the runner does the rest of the job, so `dos` can be combined with
any other test (it always runs first). Results come from `C:\BENCH\DOSRES`.

| DOS test | Program | Result |
|---|---|---|
| `doom`, `doommin` | Doom 1.9 shareware `-timedemo demo3`, max / min details | `35 * gametics / realtics` |
| `quake`, `quake640` | Quake 1.06 `+timedemo demo1`, 320x200 / 640x480 (VESA) | its timedemo line (`-condebug`) |
| `pcpbench`, `pcpbench640` | PC Player benchmark `/once`, VGA / VESA 101 | its "fps" line |
| `chris`, `chris640` | Chris's 3D benchmark, 320x200 / 640x480 | OCR of its score screen |

Quake stays in its demo loop after a timedemo: a config waits out the demo's
frames (`wait` is one frame; nested aliases, since 1300 of them overflow Quake's
command buffer) and quits from the console. Each test's screen is held 9 s for
the OCR. Timestamps come from `RTCTIME.COM` (87 bytes of 8086 code assembled by
dos.py), which prints the CMOS clock at its next tick: DOS's own clock counts
timer ticks, and Doom and Quake reprogram the timer.

## Scores on the screen

For programs that only show their score, a test brackets the score screen with
`show <name>` / `hide <name>` steps (held for over two frame intervals; frames are
recorded every 5 emulated seconds, `--frame-ms`). After the run `scores.py` reads
the last frame in each window with `ocr.swift` (macOS Vision; built into
`$PERF_BUILDS/tools/ocr` on first use) and `scores.PARSERS[name]` turns the text into
results. `run.json` keeps the text; `python3 scores.py <run>` rereads a run.

## Summaries

```
python3 bench.py summary <folder>
```

Takes one run or a folder of runs, groups them by test, build, mode and clock and prints each numeric result and
each test window's speed as mean, min, max and coefficient of variation.

## AutoIt 3.2.12.1 on Windows 98: what bit us

- `Step` is a keyword (`For ... Step`): no function of that name.
- No `@MSEC`; the runner takes milliseconds from `GetLocalTime`.
- `RegRead` returns `REG_BINARY` as hex text without `0x`.
- `IniRead` strips the quotes around a value: give paths with spaces in their
  8.3 form in job options (`C:\PROGRA~1\SUPER_PI\SUPER_PI.EXE`).
- A script error opens a modal dialog and the guest never powers off: the run
  ends at its timeout with `timeout.png` showing the error. The runner includes
  every test, so a syntax error in any test file stops every run.
- No `? :` operator: `If ... Then ... Else`.
- Programs a test leaves open can stop Windows' shutdown with a "save changes?"
  prompt: the runner powers off with force (`Shutdown(13)`), after the results
  are written.

## First results (Apple M6, December 2026)

Quake III `demo four`, Pentium II 450:

| Build | Mode | fps (guest) | Speed in the demo | Run |
|---|---|---|---|---|
| new | paced | 58.0 / 58.1 | 100% throughout | 86 emulated s in 87 s |
| old | unpaced | 46.5 / 47.1 | median 237-242% | 92-96 emulated s in 31-33 s |
| new | unpaced | 46.4 / 46.9 | median 237-238% | 92 emulated s in 31 s |

Unpaced, the guest's own score drops from 58 to 47 fps: the Voodoo3 renders on
host threads that run on wall time, so when the emulated CPU runs ahead of real
time the guest waits longer, in emulated time, for the card. Guest scores are
only comparable between runs of the same mode.

### Background audio (`--opt bgaudio.wav=1`)
Winamp 2.76 (in the golden image) plays a generated 10-minute 44.1 kHz stereo WAV (`.bg.wav`, made once by
`run.bg_wav()`, copied to `C:\BENCH\BG.WAV`) minimized and on repeat from after the settle to the end of the job,
through the SB AWE64. Use it in a paced run, for example with Cinebench: a 0.25 s window below 100% speed is where the
sound can drop out. `../debug/sound-gaps.py` finds the gaps themselves. Example:
`python3 bench.py compare cinebench:light --builds old,new --rounds 2 --mode paced --opt bgaudio.wav=1`.
