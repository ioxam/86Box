# regress: did a program get slower?

One command compares 2 to 5 builds of 86Box on three computers and writes one table: which program got slower, by how much, how
sure that is, and what is not known. Plain Python 3.9, nothing to install.

It answers "is this build slower than that one for these programs". It does not say why, and it knows nothing about programs that
are not in its list.

## The commands

    ./regress prepare before dec27 now fixes          # sources and builds of builds.tsv, on all hosts
    ./regress calibrate now                           # once a day and host, before or after the runs of that day
    ./regress run quick before dec27 now fixes        # or: full, wide
    ./regress confirm full-20261230                   # only if the table says "slower"
    ./regress find dec27 now --program keen --host linux
    ./regress report full-20261230                    # the table again, also in out/<session>/report.md
    ./regress status full-20261230

- Builds are given oldest first. A name that is not in `builds.tsv` is taken as a build that is already there.
- `--hosts mac,linux` for some hosts only, `--rounds 6` for more rounds, `--only p2,keen` for some programs. With a session that is there,
  `--only` adds programs or rounds to it; what was measured before stays in the table.
- It can be stopped at any time. The same command goes on where it stopped (the session is named after the set and the date;
  on another day give the old name with `--name`). More rounds later: the same command with a larger `--rounds`.
- A failed run is tried once more and then left out; the rest goes on. The report lists it.
- A new kind of build: one line in `builds.tsv` (commit, plus branches to join). `prepare` stops for that build if they conflict.
- After a change of `builds.tsv` run `prepare` again: `run`, `calibrate` and `confirm` refuse a build that was made from something else.
  A session never mixes two builds under one name: if one was made again, start a new session with `--name`. The commits and the checksum
  of the program that ran stand under the table.
- After a change of `guest.py` or `base.cfg`: `python3 make_disks.py send <host> scripts`. A host with an old copy is stopped.
- STOPPED at the end = that host did not finish, and why.

First use on new computers: copy `config.example.ini` to `config.ini`, then `make_disks.py make`, and for each other host
`make_disks.py diff <host>` and `make_disks.py send <host>`. `config.ini`, `disks/`, `nvr/` and `out/` are private and stay out of git:
the disks hold games, and the Half-Life demo holds a hash of its owner's CD key.

## How it measures

- One start of 86Box per run, held and advanced in emulated milliseconds, so every build does the same work. Works on a copy of the disk.
- **No limit**: three rounds, the builds taking turns, round 2 in reverse order, and three more for a DOS program whose runs differ too much.
  Windows 98 runs take minutes: there ask for more yourself, `--only w98games --rounds 6`. Games are given in frames per real second of the part
  the game times itself. This is what the verdicts "slower" and "faster" come from.
- **100%**: how much of real speed is held, emulated seconds per second of processor time, and on the Mac the share of time
  in which the music played without gaps (needs `sound-gaps.patch`, which `prepare` puts in).
- **Instructions**: the host instructions of the emulation thread per emulated second, on the Mac and Linux. They repeat within about
  0.1% in DOS. More than 0.5% more = "look closer", never a loss of speed by itself. Not used for Windows 98 guests. The Windows host can't count them.
- A piece during which other programs used more than 30% of a core is thrown away and repeated, up to four tries. It is taken from the
  total of the computer, so many short programs (a compiler) are seen as well. On the Mac 20% of a core is taken off for the system's own kernel_task.
- **Calibration**: the same build under two names must show no difference, and the same file slowed down by 3.5% through
  `slow-on-purpose.patch` must be found. It is judged program by program. A program that could not show it today is named at the top, and its
  "no difference seen" becomes "not sure". The host as a whole has NOT PASSED if a program has no runs, if the slow build is found in half
  of the programs or fewer, or if the equal builds differ by 3% or in more than a quarter of the programs. Programs that were not in the
  calibration are named too (`calibrate now --only keen` adds one).

How long, four builds, three rounds, without waiting for the locks and without building: quick about 20 minutes a host (Windows PC 45), full about
two hours (Windows PC 2 h 15 min), and up to 20 minutes more if many DOS programs need more rounds. `calibrate` runs the quick set for three builds: 15 minutes
(Windows PC 35), up to twice that if the runs differ much.

## How to read the table

| Verdict | Means |
|---|---|
| slower | a suspicion: at least 3% lost, more than the noise, and no run of the one build lies among those of the other (of six runs one may). "not confirmed yet": run `confirm` |
| faster | at least 1% gained, by the same rules |
| no difference seen | what is left is within the noise, and the noise is under 3%. A loss smaller than the noise can still be there |
| not sure | the reason follows: runs that differ too much, one run far off, two groups of values, a small loss (1 to 3%), missing runs with their error |

How far to trust it, by simulation with the scatter of our stored runs (four builds, DOS programs; Mac / Linux / Windows PC): a loss of 3% is called
slower in 70 / 83 / 63% of cases, 5% in 91 / 100 / 84%; nearly all others say "not sure", 1 to 2% "no difference seen". Two equal builds are called slower
in 2 / 1 / 4% of lines: about one line in a full run, which is what `confirm` is for. With only two builds a loss of 3% is found in about half of the cases.

"Change" goes from each build to the next, then in all. A loss that follows a larger gain is still called slower, and the verdict names the two builds.
"Noise" is the size a difference can have by chance (95%), from the scatter of that day's runs of that program, and never less than what the
calibration saw between the two equal builds.
"The guest itself did not do the same" means guest timing changed between the builds: then compare with care.

`confirm` adds rounds and measures both builds again with 55 and with 967 empty instructions in front of the memory code, which moves everything behind it. A loss counts only
if the new build is slower at every position than the old one at any position, or by more than the positions scatter. On the M6 the position alone can
move the speed by up to 10%, so there two more positions follow if three do not decide it. "Not confirmed" on the M6 is not "no loss": where the
position moves the speed by 10%, a real loss of 5% is confirmed in about 80% of cases, and 15% of the false ones are.

Below the table: what is missing and why, and runs after which 86Box had to be killed or ended with an error. Picture, log and raw results of a failed
run are in `out/<session>/failed/`.

## The programs

quick = after a small merge; full = the verdict; wide = one processor of every group and other cards, only counted.
"Name" is what `--only` and `--program` take.

| Name | Program | Set | What it loads in 86Box |
|---|---|---|---|
| p2 | Doom, timedemo | quick, full | recompiler, VGA writes in chained and planar modes |
| p2 | Quake, timedemo | quick, full | recompiler, FPU |
| p2 | DOS prompt | quick, full | recompiler with many short blocks, interrupts, BIOS calls in real mode, keyboard ports |
| heretic | Heretic, demos 1 to 3 | full (Windows PC: wide) | recompiler, block copies to VGA memory |
| duke | Duke Nukem 3D, ScreenMode 2 | full (Windows PC: wide) | recompiler, block copies to VGA memory |
| duke0 | Duke Nukem 3D, ScreenMode 0 | full (Windows PC: wide) | recompiler, single writes to VGA memory |
| keen | Keen 4, story text | full | VGA writes in planar mode, VGA registers |
| bstone | Blake Stone, demo | full (Windows PC: wide) | recompiler, VGA planar writes |
| music | Doom with music and sound | full, 100% only, not on the Windows PC | OPL and Sound Blaster, timers, sound output; what a user sees |
| 386 | Doom on a 386 | quick, full | interpreter, exact timer chip, memory |
| emm386 | DOS prompt with EMM386 on a 386 | quick, full | interpreter, page tables, V86 mode, interrupts |
| 486 | Doom on a 486 | full (Windows PC: only c-i486dx2 in wide) | interpreter of the 486, cache timing, memory |
| basic | BASIC on a 286 without a disk | full (Windows PC: wide) | interpreter of the 286, software floating point in the guest, CGA |
| w98quick | 7-Zip, Quake III | quick | recompiler and memory; Voodoo3 command queue and render threads |
| w98cpu | 7-Zip, Cinebench 2000, WinBench 99 business | full | memory; FPU; 2D drawing and the emulation thread as a whole |
| w98soft | Cinebench with the softfloat FPU | full (Windows PC: wide) | the exact x87 in C |
| w98games | Quake III, Unreal, Half-Life, video | full | Voodoo3 threads; the same with MMX; software 3D and LFB writes; overlay and video |
| w98dm | 3DMark2000, helicopter and CPU test | full (Windows PC: wide) | Direct3D geometry in the guest's CPU, Voodoo3 |
| w98music | Cinebench with music, 100% only | full, two rounds, not on the Windows PC | sound output while the emulation thread is busy |
| c-, p-, q-`<cpu>` | Doom, DOS prompt, Quake on 23 processors | wide | timing tables, recompiler or interpreter of that processor, chipset |
| v-, k-`<card>` | Doom, Keen 4 on S3 Trio64, Cirrus GD5446, Mach64 GX | wide | the VGA part of those cards |
| w98voodoo1, 2, 2sli | WinBench, Quake III, Unreal | wide, Mac and Linux, in real time | S3 ViRGE 2D, Voodoo 1, Voodoo 2, two linked Voodoo 2 |

Which to take: recompiler or CPU changes: full and wide. Video card changes: full, and `wide --only v-s3,v-cl,...`. Voodoo: `w98games,w98dm,w98voodoo1,w98voodoo2,w98voodoo2sli`.
Memory: `p2,386,emm386,w98cpu`. Timers and interrupts: `p2,386,emm386,basic,music`. Sound: `music,w98music`.

## What it can't tell

- Losses under about 3%, or under 5% for a program whose runs scatter by 2% and more, and nothing about programs or cards that are not in the list.
- On the Mac the processor load at 100% says little, because the M6 lowers its clock. Such a row is never more than "not sure".
- One slow round of a whole PC is taken out if all builds have it; slow drift inside a round is not.
- The wide set is counted once: "time it" there is a hint to run that program with `run full --only <name>`, not a loss.
- Its Windows 98 runs (the Voodoo cards, and on the Windows PC 3DMark2000 and softfloat Cinebench) can't be counted: they are one run in real
  time, a second one if it differs by more than 5%, and so an even weaker hint. The same holds for processor cycles on the Windows PC.
- The wide set runs machines side by side on the Mac and Linux. The counts do not depend on it: alone and beside
  others they were the same within 0.0001% on Linux (six machines) and 0.02% on the Mac (four), while the runs took up to 1.3 times as long. The Windows PC runs them one after another, because processor time does depend on it.
- A processor or clock that a build does not have is a failed run (86Box would silently take another one).
- Windows 98 programs draw with threads of their own, so a slower emulation thread can stay hidden behind them. The calibration does not
  ask that the slow build is found in Quake III, Unreal, the video and 3DMark2000.
- `find` follows the program of that run that lost most, by speed; host instructions only if they explain the loss. It says "Found" only if the last
  step alone shows at least 60% of the loss. It measures, it does not prove: read the merge it names. It does not search the branches
  that a build has on top of its commit: give each a line of its own in `builds.tsv` and compare them.

## Files

`regress` the command; `programs.py` the programs; `guest.py` one run, the same file on all hosts; `judge.py` the comparison and the table;
`test_judge.py` its tests (with `stored_runs.json`); `test_regress.py` tests of the command with a made-up host, without 86Box (needs a `config.ini` with your clone of 86Box); `make_disks.py`, `diskblocks.py` the disks; `builds.tsv` the builds;
`slow-on-purpose.patch`, `sound-gaps.patch` go into every build and do nothing unless a run switches them on.
Results: `out/<session>/<host>/<program>/<build>-r<round>.json`, all tries of a run in one file.
