# Results

What our changes to the speed of 86Box gave, where the time goes now, and what we tried without success. Measured in December
2026 with the tools beside this folder.

## How it was measured

- **Hosts.** Apple M6 (macOS, ARM64) and Ryzen 9 9950X3D (Linux, x86-64), called M6 and 9950X3D below.
- **Guest.** Windows 98 SE on a Pentium II at 450 MHz with a Voodoo3, prepared by `win98suite`; Doom and Quake run in DOS. The
  default FPU, unless a line says softfloat.
- **Speed.** "Flat out": 86Box runs as fast as the host allows, and the gain is in emulated time per real second. "Frames": frames
  per real second, for games in which the Voodoo's render threads set the limit. "Normal speed": as a user runs it; there a
  change shows in the frame rate or in less processor time.
- **Compared with** the master branch of the day, one change at a time, mostly two runs of each, on a host that did nothing else.
- **The guest must not notice.** The recompiler changes were also checked for equal results and equal guest timing; a faster 86Box
  does not make the emulated PC faster.

## What the numbers can't tell

- One guest PC. Another processor, clock, graphics card or program can gain less, nothing or more.
- **Do not add gains up.** Each was measured against a different master, and changes that speed up the same part overlap.
- **Noise.** Changes of 1 to 2% are at the limit of two runs. The DOS tests last 3 to 4 seconds flat out and differ by up to 4%
  between rounds. Half-Life's processor time scatters by 5%.
- In Quake III and Unreal the emulation thread waits for the render threads when run flat out, so the emulated speed says little there.

## Results by change

Plus is faster. All our 40 pull requests to 86Box are listed, the newest first; every one is merged. The pull requests say more on
how each was tested.

### Speed

| Pull request | What it changes | M6 | 9950X3D |
|---|---|---|---|
| [#10504](https://github.com/86Box/86Box/pull/10504) | Voodoo cards: spans drawn in one go, shorter code for a pixel in both render recompilers | frames, flat out: Unreal +59%, Quake III +18%, 3DMark2000 games +8 to +29%; at normal speed Unreal 97 to 99 fps, Quake III no change | frames, flat out: Unreal +44%, Quake III +17%, 3DMark2000 games +5 to +16%; at normal speed Unreal 84 to 97.5 fps, Quake III no change |
| [#10467](https://github.com/86Box/86Box/pull/10467) | Voodoo cards: a pixel takes fewer instructions in the render recompilers | frames, flat out: Unreal +30%, Quake III +27%; Unreal at normal speed 90 to 97 fps | Unreal at normal speed 74 to 84 fps |
|  | the same, older cards, frames, flat out: Voodoo 2 | Quake III +32%, Unreal +37% | Quake III +24%, Unreal +25% |
|  | two linked Voodoo 2 | Quake III +9%, Unreal +19% | Quake III +9%, Unreal +11% |
|  | Voodoo Graphics | Quake III +2%, Unreal +18% | Quake III +1%, Unreal +6% |
| [#10461](https://github.com/86Box/86Box/pull/10461) | Voodoo3/Banshee: 16-bit screen lines with a gamma table by vector instructions on x86-64 | not affected | a line 515 to 261 ns; share of the emulation thread in Quake III 2.4 to 0.9%, in Unreal 3.8 to 1.5% |
| [#10460](https://github.com/86Box/86Box/pull/10460) | Voodoo3/Banshee: plain 2D copies and fills by rows, not by pixels | WinBench at normal speed +4% | WinBench at normal speed +4.7% |
| [#10459](https://github.com/86Box/86Box/pull/10459) | REP MOVSD to video memory translates the address once a page | DOS Quake +9% | DOS Quake +5% |
| [#10458](https://github.com/86Box/86Box/pull/10458) | Voodoo cards: every pixel is counted (a fix), the threads' data on separate cache lines | 3DMark2000 processor test +16%, its games +2 to +8% | 3DMark2000 processor test +3%, its games +2 to +4%, Quake III +4%, Unreal +2% |
| [#10423](https://github.com/86Box/86Box/pull/10423) | segment limits are tested on the slow path only | Cinebench +10%, Half-Life +6%, 3DMark2000 processor test +5%, WinBench +3%, video +2%, 7-Zip +1% | Cinebench +8%, 7-Zip +7%, 3DMark2000 games -1 to +6%, video +2%, Quake III +2%, Doom +1%, Half-Life no clear change |
| [#10400](https://github.com/86Box/86Box/pull/10400) | jumps between compiled blocks: one compare when nothing has changed | 7-Zip +13 to +18%, Doom +7 to +11%, Cinebench +7 to +8%, Half-Life +6 to +10%, video +4 to +10%, Quake +6%, 3DMark2000 processor test +7%, Quake III +2 to +6%, Unreal 0 to +2% | 7-Zip +16 to +27%, Doom +10 to +12%, Cinebench +4 to +6%, Half-Life 0 to +11%, video +5 to +9%, Quake +2 to +5%, Sandra +10%, WinBench +5%, 3DMark2000 games +2 to +4%, Quake III +4 to +5%, Unreal +1% |
| [#10386](https://github.com/86Box/86Box/pull/10386) | Voodoo3/Banshee: lines of a video that did not change are kept | video +8% | video +4 to +6% |
| [#10317](https://github.com/86Box/86Box/pull/10317) | ARM64: every block can use the short way to the next one | 3DMark2000 and 7-Zip +6%, Quake +5%, Half-Life +4%, Doom and video +3%, Cinebench and WinBench +2% | not affected |
| [#10311](https://github.com/86Box/86Box/pull/10311) | blocks that read the time stamp counter are linked like others | Unreal +1% | within noise |
| [#10310](https://github.com/86Box/86Box/pull/10310) | jumps with more than four targets find them without the main loop | Quake III +2% | within noise |
| [#10309](https://github.com/86Box/86Box/pull/10309) | the address translation of pages behind a handler (graphics cards) is kept | Unreal +3%, Half-Life +3%, Quake III +2%, WinBench +2%, 3DMark2000 +1% | Unreal +8%, 3DMark2000 +7%, Quake III +3%, Half-Life within noise; processor time at normal speed in Quake III and Unreal -4% |
| [#10304](https://github.com/86Box/86Box/pull/10304) | x87 instructions compiled in other rounding modes too | Half-Life +7%, Quake +5% | Half-Life +8%, Quake +8% |
| [#10303](https://github.com/86Box/86Box/pull/10303) | x86-64: every block exit has a jump of its own, which the processor predicts better | not affected | Cinebench +7%, Quake III +7%, Unreal +6%, 3DMark2000, Doom and Quake +2% |
| [#10302](https://github.com/86Box/86Box/pull/10302) | the AWE32 synthesizer costs less when it plays nothing | Doom +6%, Quake +3%, WinBench +2%, Quake III +1% | Doom +3%, Quake +3%, Windows programs within noise |
| [#10301](https://github.com/86Box/86Box/pull/10301) | Voodoo3/Banshee: scaled and YUV video lines faster | video +33% | video +25% |
| [#10300](https://github.com/86Box/86Box/pull/10300) | Voodoo3/Banshee: 16-bit screen lines faster | WinBench +8%, video +8%, 3DMark2000 +5%, Quake III +2% | WinBench +6%, video +6%, Quake III +4%, Unreal +4% |
| [#10299](https://github.com/86Box/86Box/pull/10299) | VGA: a short way for plain writes | Doom +14%, Quake +8% | Doom +9%, Quake +5% |
| [#10298](https://github.com/86Box/86Box/pull/10298) | Voodoo cards: counters of different threads on separate cache lines | Half-Life +30%, 3DMark2000 +12% | within noise |
| [#10285](https://github.com/86Box/86Box/pull/10285) | softfloat FPU: compares compiled | Cinebench +5.6% | Cinebench +4.7% |
| [#10253](https://github.com/86Box/86Box/pull/10253) | x87: conversion to integer without changing the host's rounding mode | no change; a test loop +1.5% | within noise; a test loop 0 to +23% |
| [#10252](https://github.com/86Box/86Box/pull/10252) | softfloat FPU: x87 and MMX compiled (includes [#10251](https://github.com/86Box/86Box/pull/10251)) | 3DMark2000 +45%, Cinebench +27% | 3DMark2000 +44%, Cinebench +19% |
| [#10251](https://github.com/86Box/86Box/pull/10251) | softfloat FPU: faster add, subtract, multiply and rounding | 3DMark2000 +27%, Cinebench +18% | 3DMark2000 +13%, Cinebench +11% |
| [#10250](https://github.com/86Box/86Box/pull/10250) | ARM64: checks between blocks that cannot have changed are skipped | Doom +10%, Quake III +9%, Super Pi and Sandra +6%, 3DMark2000 +4% | not affected |
| [#10249](https://github.com/86Box/86Box/pull/10249) | ARM64: memory is read and written inside the block | 3DMark2000 +8%, Quake and Super Pi +7%, Quake III +6%, Doom +4% | not affected |
| [#10248](https://github.com/86Box/86Box/pull/10248) | blocks that differ in FPU settings no longer push each other out of the lookup table | Prime95 +10.5%, others within 1.5% | within noise; Prime95 not run |
| [#10246](https://github.com/86Box/86Box/pull/10246) | ARM64: PMADDWD compiled | Sandra +17%, others -2 to +1% | not affected |
| [#10244](https://github.com/86Box/86Box/pull/10244) | x87: a tag that is about to be overwritten is not loaded | no change | 3DMark2000 processor test +24%, Cinebench +16% |

Some have a slower case: #10250 a loop that keeps missing the page lookup, about 10% on the M6; #10386 a video whose lines are all
new at every refresh, 5 to 11% longer for drawing it; #10459 elements of a REP MOVSD that cannot use the kept address, up to 3% on
the M6 and 10% on the 9950X3D; #10460 fills one pixel wide, about 4%.

### Fixes

| Pull request | What was wrong | Measured |
|---|---|---|
| [#10465](https://github.com/86Box/86Box/pull/10465) | macOS: the VM Manager hangs at start with exactly one machine in its list | 6 of 6 starts hung, then 0 of 6 |
| [#10424](https://github.com/86Box/86Box/pull/10424) | two K5 tests of the project did not link | 11 of 13 tests passed, then 13 of 13 |
| [#10412](https://github.com/86Box/86Box/pull/10412) | some ALi boards lost a waiting IRQ 13 when another device lowered the shared line | lost in 5 of 5 tries, then kept in 5 of 5 (ASUS P5A, Biostar M5ATA) |
| [#10401](https://github.com/86Box/86Box/pull/10401) | a waiting x87 instruction with IRQ 13 masked froze 86Box | 25 of 25 cases hung, then none |
| [#10318](https://github.com/86Box/86Box/pull/10318) | hard disk sounds were used after they were freed on a hard reset | use after free in 3 of 3 runs, then in none of 9 |
| [#10306](https://github.com/86Box/86Box/pull/10306) | Voodoo3/Banshee: black pixels in scaled video | - |
| [#10263](https://github.com/86Box/86Box/pull/10263) | the Settings window changed its size from page to page | - |
| [#10262](https://github.com/86Box/86Box/pull/10262) | macOS: the VM Manager did not react after start | - |
| [#10254](https://github.com/86Box/86Box/pull/10254) | the CPU code is built without merged multiply and add, so that no compiler rounds differently | no result changes today; speed -0.6 to +0.3% on the M6 |
| [#10247](https://github.com/86Box/86Box/pull/10247) | x87: a compiled division lost the invalid operation of a signaling NaN | speed -1.1 to +0.4% on the M6 |
| [#10245](https://github.com/86Box/86Box/pull/10245) | ARM64: compiled blocks overwrote registers d8-d15 of the C code | **costs** 0.4 to 1.5% on the M6 |

## Where the time goes

Upstream commit `2270f982b` of 26 December 2026, with code added that writes down the addresses of the generated code. It contains
every change above except #10467 and #10504. Flat out, average of two runs (one run: 3DMark2000 on both hosts; 7-Zip, video and MP3 on the
9950X3D). Shares of the emulation thread; the render threads are extra.

**M6** (Instruments, CPU Profiler)

| % of the emulation thread | Doom | Quake | Quake III | Unreal | Half-Life | 3DMark2000 | WinBench | Cinebench | 7-Zip | video | MP3 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| guest program, recompiled | 40 | 55 | 53 | 53 | 50 | 50 | 46 | 61 | 44 | 31 | 35 |
| jumps between blocks | 25 | 22 | 22 | 21 | 27 | 19 | 26 | 22 | 27 | 18 | 11 |
| memory access: shared routines, C, page tables | 12 | 3.8 | 7.2 | 8.2 | 6.1 | 9.4 | 7.7 | 1.9 | 15 | 12 | 16 |
| graphics card access | 12 | 2.2 | 2.1 | 2.8 | 0.8 | 2.2 | 0.5 | 0.0 | 0.0 | 2.8 | 0.4 |
| screen drawing | 1.5 | 1.4 | 2.4 | 2.9 | 3.5 | 5.5 | 2.3 | 1.4 | 0.8 | 9.6 | 6.8 |
| sound | 0.6 | 0.6 | 1.0 | 1.1 | 0.9 | 1.1 | 0.8 | 0.8 | 0.6 | 2.5 | 6.7 |
| timers and devices | 2.6 | 3.3 | 2.8 | 2.9 | 2.4 | 2.7 | 2.2 | 2.3 | 1.5 | 6.4 | 12 |
| main loop | 1.3 | 1.4 | 2.3 | 2.2 | 2.0 | 1.9 | 2.1 | 1.7 | 0.9 | 4.9 | 5.0 |
| compiling, upkeep of the code | 1.4 | 1.8 | 1.8 | 1.2 | 1.8 | 1.1 | 2.0 | 1.3 | 1.1 | 4.8 | 1.7 |
| interpreted instructions | 1.8 | 3.7 | 1.1 | 1.0 | 2.7 | 0.6 | 0.5 | 0.9 | 0.3 | 1.8 | 1.0 |
| segments, interrupts, flags; other shared routines | 1.1 | 1.3 | 1.8 | 1.4 | 1.0 | 1.9 | 6.3 | 1.5 | 0.5 | 2.7 | 2.0 |
| other | 0.5 | 2.7 | 0.6 | 0.2 | 0.5 | 1.9 | 1.9 | 0.2 | 0.2 | 2.0 | 0.5 |
| million cycles per emulated second | 832 | 847 | 1197 | 1123 | 1334 | 1014 | 1432 | 1361 | 1750 | 370 | 98 |

**9950X3D** (perf, IBS)

| % of the emulation thread | Doom | Quake | Quake III | Unreal | Half-Life | 3DMark2000 | WinBench | Cinebench | 7-Zip | video | MP3 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| guest program, recompiled | 46 | 62 | 58 | 59 | 56 | 61 | 54 | 74 | 72 | 39 | 36 |
| jumps between blocks | 20 | 16 | 19 | 18 | 18 | 17 | 20 | 15 | 19 | 17 | 9.8 |
| memory access: shared routines, C, page tables | 12 | 3.3 | 7.1 | 8.6 | 9.6 | 8.0 | 7.6 | 1.4 | 1.6 | 11 | 12 |
| graphics card access | 9.4 | 1.6 | 1.3 | 1.6 | 0.3 | 0.6 | 0.3 | 0.1 | 0.1 | 1.6 | 0.5 |
| screen drawing | 1.8 | 1.5 | 2.6 | 3.0 | 4.2 | 3.5 | 1.4 | 0.9 | 0.9 | 6.0 | 6.3 |
| sound | 1.1 | 0.9 | 1.3 | 1.3 | 1.1 | 1.0 | 1.0 | 0.9 | 1.0 | 3.5 | 9.9 |
| timers and devices | 2.4 | 2.6 | 2.1 | 2.0 | 1.8 | 1.8 | 1.5 | 1.5 | 1.5 | 5.8 | 13 |
| main loop | 2.3 | 2.4 | 2.7 | 2.4 | 2.3 | 2.4 | 2.2 | 2.3 | 1.6 | 4.1 | 4.8 |
| compiling, upkeep of the code | 1.4 | 1.4 | 1.9 | 1.3 | 1.5 | 1.3 | 1.8 | 1.2 | 1.1 | 3.7 | 1.1 |
| interpreted instructions | 0.9 | 3.7 | 1.1 | 1.0 | 2.6 | 0.5 | 0.5 | 0.8 | 0.3 | 1.7 | 1.5 |
| segments, interrupts, flags; other shared routines | 1.1 | 1.2 | 2.0 | 1.5 | 1.4 | 2.5 | 7.5 | 1.5 | 0.6 | 3.4 | 2.5 |
| other | 2.3 | 3.4 | 1.3 | 0.9 | 1.0 | 1.1 | 1.9 | 0.4 | 0.3 | 3.6 | 2.9 |
| million cycles per emulated second | 1226 | 1489 | 1789 | 1791 | 2168 | 2075 | 2578 | 2526 | 2087 | 645 | 226 |

- The cycle counts are those of the samples. Don't compare them between the hosts, whose cycles are not alike; 3DMark2000 also ran a
  different choice of tests on each.
- Up to 8% of the samples on the M6 (7-Zip) have no stack and are in no row.
- The share of the jumps is less certain than the others. We checked it by adding a known cost to every jump: the profile showed 0.8
  to 1.2 times that cost on the M6 and 0.8 to 1.7 times on the 9950X3D.
- "Memory access" is only what leaves the block; reads and writes made inside it count as guest program.

The Voodoo's two render threads at normal speed, load of each against the emulation thread, one run, before #10467:

| | M6 | 9950X3D |
|---|---|---|
| Quake III | 71 and 74% | 91 and 92% |
| Unreal | 125 and 133% | 166 and 168% |

In Unreal they do more work than the emulation thread. Four render threads instead of two (a setting, commit `7404cd965`), two or
three runs each:

| | M6 | 9950X3D |
|---|---|---|
| Unreal, normal speed | 97 to 99 fps | 84.5 to 98 fps |
| Quake III, normal speed | no change | no change |
| Processor time of all of 86Box, normal speed | Unreal +20%, Quake III +20% | Unreal +18%, Quake III +6% |

## Tried, and not worth it

So that nobody has to try again without a new idea. Gains are flat out in Windows programs unless a line says
otherwise; most of the lines without a host come from the M6.

| Idea | Result |
|---|---|
| **Jumps between blocks** | |
| Jumps written straight into the code instead of a shared routine | small tests only: +1 to +3% at most on the M6; mostly +1 to +3% on the 9950X3D, 7-Zip up to +7%; large and risky |
| Every check written into every exit | Cinebench 3 to 9% slower |
| Remembering for longer that nothing changed | 9950X3D: Cinebench +7 to +10%, nothing in eight other programs; M6 not measured. The gain comes from two busy blocks that happen to share a lookup entry |
| The short way also after a memory access through C | 9950X3D: DOS Doom about +4%, nothing elsewhere |
| A shorter link routine on x86-64, first form | Cinebench 152.0 and 154.3 to 146.4 and 149.1 (slower). The form that worked is #10400 |
| Loops that jump to themselves linked directly | 0 to +1% |
| Fetching the link data ahead on ARM64 | 2 to 3% slower in test loops |
| More address bits in the block lookup on ARM64 | -1.0 to +0.2% |
| Leaving out the empty instruction after conditional jumps on ARM64 | +1 to +5% in small loops; no figure from a program |
| **Code in the blocks** | |
| Segment base not added when it is 0 | 0 to +1% |
| Segment registers loaded inside the block | -1 to +1% |
| x87 registers written back later | +0.7 to +2.7% |
| Rarely run code moved out of the way on x86-64 | 7% fewer cache lines, 14% fewer taken branches, no gain |
| CMOV, string scans, FRNDINT, 80-bit FLD/FSTP compiled | not built: each under 0.3% of the time (REPE CMPS 1% in DOS Quake) |
| **Softfloat FPU** | |
| Host doubles where they are exact | not built, estimated 2 to 3%: only 18 to 19% of the operations in Super Pi and Prime95 qualify, 75% in Cinebench |
| Tag checks left out when the tag is known | Cinebench +0.3%, 3DMark2000 +0.7% |
| 32-bit loads and stores inside the block | 3DMark2000 +1.9%, Cinebench +1.4% |
| **Memory and self-modifying code** | |
| Less work when code is overwritten | 0 to +2% |
| Writes to pages that once held code made fast again | M6: 7-Zip about 7% less processor time, nothing in five other programs |
| **Timers, sound, threads** | |
| Faster insertion into the timer list | no measurable gain |
| Sound cards: one timer event per 20 ms instead of one per sample | 9950X3D, processor time: video -3.1%, MP3 -3.8%, no gain elsewhere; about 300 lines. M6, a first trial: +3 to +6% flat out in four programs |
| The other periodic timers in the same way | 9950X3D: 2 to 3% less processor time on top of the line above, MP3 9%. M6: +1 to +2.4% on top of it |
| Higher priority for the card and sound threads on macOS | no change |
