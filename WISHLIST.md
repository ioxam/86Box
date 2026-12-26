# 86Box wishlist

What we could work on next, and why each point is here. Started 24 December 2026, checked against upstream master `9de118367`.

**How points got here:** the project's issues, discussions, pull requests, blog, documentation and forks were read on 24 December 2026, and the speed ideas come from our own profiles of eight programs on two hosts (Apple M6 and Ryzen 9 9950X3D).
**How they are ordered:** by what they bring to users against the work and risk. Votes are few everywhere, so the order is a judgement.
**Status words:** *open*, *in work*, *waiting* (for what), *done*, *set aside* (with the reason). "Read in the code" means nobody has reproduced it yet. Someone else having started is noted, not a reason to skip.

When a point changes, update its status and add a line to the log at the end. Points that are done move to section 7. Don't delete points: set them aside with the reason.

## 1. Speed (our profiles)

| | What | Why it is on the list | Status |
|---|---|---|---|
| S2 | Timer insertion | 1-2% everywhere; each insertion walked a list through memory | set aside 2026-12-24: exact, but no measurable gain |
| S7 | Thread priority on macOS | emulation, video and Rage 128 threads ask for a high priority; Voodoo, ViRGE and sound threads do not. Cheap to try | set aside: tried on the M6, no change |
| S11 | The same in the S3, ViRGE, Matrox and Mach64 command queues | they keep the same kind of counters side by side | set aside 2026-12-24: needs guests with those cards and their drivers. Since 2026-12-26 we have one with an S3 ViRGE; the others are still missing |
| S8 | Self-modifying code and very large programs in the recompiler | first on the project's own list of areas that need people ([blog, July 2026](https://86box.net/2026/07/03/help-needed.html)); [#8829](https://github.com/86Box/86Box/pull/8829) and [#8917](https://github.com/86Box/86Box/pull/8917) are open | set aside 2026-12-25: measured on both hosts, not worth doing. Rewritten code costs at most 0.35% in real programs, very large programs at most 1.2% that could be avoided |
| S9 | The four games still below full speed: Legend of Kyrandia II, Jewels of the Oracle, Adrenix, Fritz 5 | the only slow ones a user found among about 1200 ([discussion 5757](https://github.com/86Box/86Box/discussions/5757)); cause unknown | set aside 2026-12-24: needs the games |

### Next speed points, in order

Only points that can bring clearly more than a few percent in a real program are kept here (decided 2026-12-26). Smaller ones are in section 6.

From new profiles of upstream `2270f982b` of 26 December 2026 on both hosts (S31). The figures are the most a point could give if its whole cost went away, unless marked "measured"; a finished change gives less, often much less. M6 = Apple M6 (macOS, ARM64), 9950X3D = Ryzen 9 9950X3D (Linux, x86-64).

| | What | Why it is on the list | M6 | 9950X3D | Work / risk | Status |
|---|---|---|---|---|---|---|
| S32 | Voodoo render threads, second round | with the default two threads, Unreal is limited by them on the 9950X3D: at normal speed each works harder than the emulation thread (load below), and the frame rate rises when they get lighter. Quake III is not limited by them | time to draw a pixel: shared C code -17%, ARM64 code about -30%, each alone. Load of a thread against the emulation thread: Unreal 94-117%, Quake III 49-56% | shared C code -12%, x86-64 code at least -24%, each alone. Load: Unreal 127-144%, Quake III 66-73% | large / medium | in work: being written as one branch. The figures come from a small test program that replays real scenes, not from 86Box; the parts overlap, so they don't add up. Total and frame rates to follow |
| S37 | Four Voodoo render threads by default on computers with enough cores | the setting exists (Render threads), the default is two. It takes the limit off Unreal on the 9950X3D | not measured | measured, two runs each: Unreal +16% frames at normal speed (84.5 to 98) and +46% flat out; Quake III none at normal speed, +12% flat out. Costs 18% more processor time in Unreal, 6% in Quake III | small / low | open: measure on the M6 first, then decide from how many cores on |
| S34 | Writes to VGA memory in DOS games | every write goes through two or three C functions | Doom up to +24% (19% of the time), Quake +2% | Doom up to +18% (15%), Quake +2% | medium / medium | open |
| S35 | Writes to the screen memory of the Voodoo3 | the same for Windows programs that draw by themselves | Half-Life up to +13% at normal speed, video +5%, Quake III and Unreal +2 to +4% | Half-Life up to +5%, video +4%, Quake III and Unreal +2 to +3% | medium / medium | open: a related attempt made Half-Life slower on the M6 |

Jumps between blocks are still the largest single cost (M6 19-27%, 9950X3D 13-20%, less in MP3), but S28 and S29 showed that the ways we know bring 1-4% (7-Zip up to 7% in a small test on the 9950X3D), so there is no new point for them.

### Keeping the speed we have

| | What | Why it is on the list | When | Status |
|---|---|---|---|---|
| S30 | Regression check: the same programs on current master and on a fixed reference, on both hosts | each change was compared with the master of its day, so small losses that add up, or a later merge by someone else, would go unseen | **only when necessary:** after a merge that touches the recompiler, memory access or the Voodoo card in a way our own tests did not cover; after `version/next` and master are merged (A16); or when a figure looks lower than before. Not after every merge, and not on a schedule. Short runs, 10 to 15 minutes a host | waiting for a reason. Reference: master `38bd9f438` (S18 included) |
| S31 | New profiles of current master on both hosts | the order above comes from profiles made before S18, S19 and S20 were merged; the estimates for S24 to S29 are the most likely to have changed | before starting S24 | done 2026-12-26: 6 runs on the M6, 11 on the 9950X3D; the points above come from it |

## 2. Fixes and accuracy

| | What | Why it is on the list | Size | Status |
|---|---|---|---|---|
| A2 | x87 compares when the invalid-operand error is unmasked | [discussion 8877](https://github.com/86Box/86Box/discussions/8877); in code we changed this month. The project wants proof from a Pentium of the time, and we have a Pentium MMX | small | set aside 2026-12-24: needs a measurement on a real Pentium |
| A3 | CPU tests with results from real 386 and 286 chips ([SingleStepTests](https://github.com/SingleStepTests/80386)) | accuracy is the project's aim, and these need no old hardware | medium | run: 1.34 million 386 cases; the largest group is fixed (word SHLD/SHRD), the others are listed in A9; set aside 2026-12-24: the fix needs testing in a full 386 guest; the branch is kept |
| A4 | Four CPU differences: IRET loads FLAGS bit 15; 16-bit SHLD/SHRD by 17-31; DR7 bit 10 on the 386/486; a possible false page fault at the end of a page | read in the code; A3 would prove or refute them | small | all four reproduced; three fixed. SHLD/SHRD and DR7 set aside 2026-12-24: they need testing in 386 and 486 guests. IRET, on all processors: not sent, kept local. The page fault: section 5 |
| A5 | Measurements on real machines: 486, Pentium MMX, Pentium II, Voodoo2 SLI, S3 ViRGE, AWE64 Gold | our checks only show that nothing changed, not that it was right. Needed for A2, useful for timing and x87 results | medium | set aside 2026-12-24: needs the old machines set up |
| A9 | More differences from the real 386: LOCK on instructions that can't take it (3,500 of 1.34 million cases), POPAD's upper half of ESP, 32-bit returns past 64 KB, stack wraps | found with A3; the LOCK check was switched off in the 386 code on purpose, so find out why first | small each | set aside 2026-12-24: needs a 386 guest |
| A11 | Voodoo textures on ARM64 are not rounded as on x86-64 and in the interpreter | 4-19% of the textured pixels differ slightly; reproduced | small | set aside 2026-12-24 for want of a guest with a Voodoo 1 or 2. Since 2026-12-26 we have both, so it can be tested |
| A15 | Reads and writes across 4 GB | the interpreter faults on some of them (FLD, TEST), not on others (MOVQ), and compiled code on fewer still, so a program can take another path depending on what is compiled. Only seen in random programs | none | reproduced on upstream master 2026-12-25, in all 59 CPU families. What a real CPU does with each has to be looked up first | open |
| A16 | Check our speed work once `version/next` and master are merged | the two branches differ by more than 190 commits each, and [#10359](https://github.com/86Box/86Box/pull/10359) (per-CPU state, for `version/next`) moves the code S18 changes: `cpu.h`, `mem.c`, both recompiler backends. A wrong merge could cost speed or break the limit tests without anyone noticing; look first at the two status bits (CPU_STATUS_NOTWIDE0DS/SS) and the `_hi` lookup tables | small | waiting for that merge. Then: recompiler checks, timing tests, random programs on all CPU families, DOS machines, one speed run on both hosts. Read 2026-12-26 (not built or run): 33 of our 39 changes are in `version/next`, and #10359 keeps them all with one emulated CPU. Two things to check: S23 (#10459) will not compile after the merge until six names are changed, and on ARM64 with the softfloat FPU a compiled FNSTSW AX (#10285) reads the upper half of EAX from the wrong place |
| A7 | Matrox bug list ([#4558](https://github.com/86Box/86Box/issues/4558)) | the oldest pinned issue; several of its 8 reports date from 2024 and may be fixed. Others are working on it | small to retest | set aside 2026-12-24: needs guests with a Matrox card and its drivers |

## 3. For users

All in section 5 for now.

## 4. For developers

All in section 5 for now.

## 5. Later

In this order, after what is in work (24 December 2026).

| | What | Why it is on the list | Size | Status |
|---|---|---|---|---|
| A10 | Two drives on one IDE position crash 86Box on every hard reset and exit | the drive's registers are freed twice; reproduced with a CD-ROM and a disk at 0:0 | small | open |
| A4 (rest) | A false page fault when an instruction ends exactly at the end of a page | on all processors; reproduced. Usually harmless, as the system maps the next page and goes on; needs a change in about ten places, the recompiler included | medium | open |
| U1 | Speed table in the [FAQ](https://86box.readthedocs.io/en/latest/usage/faq.html) | out of date, and "which PC do I need" keeps being asked; we have measured numbers | small | open |
| U3 | Paste host text into the guest | [discussion 4946](https://github.com/86Box/86Box/discussions/4946); timed key presses already exist, so half the work is done | small to medium | open |
| U2 | On-screen display: all drives, and a disk swap hotkey | only the first drive of each type can be controlled ([discussion 1923](https://github.com/86Box/86Box/discussions/1923), [9275](https://github.com/86Box/86Box/discussions/9275)); the project asks for help here | small to medium | open, design undecided upstream |
| U4 | A low-lag mouse option | asked for repeatedly ([discussion 3779](https://github.com/86Box/86Box/discussions/3779)); the lead developer does not object to a second mode | medium | open |
| D2 | Debugging with the recompiler on ([#8535](https://github.com/86Box/86Box/pull/8535)) | waiting since November; we could test its speed and correctness on two hosts | small to test | open |
| U6 | Mac networking without the manual setup | needs rights most users don't have, and wired Ethernet for bridging ([discussion 8167](https://github.com/86Box/86Box/discussions/8167)); few votes | medium | open |
| D1 | Automatic tests on Mac, ARM and Windows | they run on Linux x86-64 only, so the ARM64 recompiler is built but never tested | small to medium | open |
| U7 | Steady sound and game time on a slow host | wanted ([discussion 7247](https://github.com/86Box/86Box/discussions/7247)), but it departs from exact timing | large, risky | open |
| A6 | Sign of the NaN from invalid x87 operations on ARM64 | ARM gives a positive one, a real x87 a negative one; a guest can see it | small | waiting: our decision |
| U5 | Machine name and notes kept with the machine | copying a machine's folder loses them ([discussion 7202](https://github.com/86Box/86Box/discussions/7202)) | small | waiting: the settings rewrite upstream |

## 6. Set aside

| What | Why not now |
|---|---|
| Pentium III and SSE | the project says not before version 8.0; the Windows 98 games we looked at treat SSE as optional |
| Compiling CMOV, string scans and rare x87 instructions | below 0.3% of the time in every Windows program we profiled |
| Moving rarely used code away on x86-64 | built and measured: no gain |
| Fewer checks in x86-64 block jumps | built and measured: fewer instructions, no gain; see S6 |
| NVIDIA cards, save states, several CPUs, Sound Blaster Live! | large; declined, or in others' hands |
| Two linked Voodoo 2 cards (SLI): odd and even lines from different frames | only with vsync off in the guest, where each card swaps by itself; 31% of the screen refreshes in Unreal at normal speed, mostly a narrow band. Users report the same on real cards. Decided 2026-12-26: no change. `SET FX_GLIDE_SWAPINTERVAL=1` in the guest avoids it |

### Speed points of December 2026

M6 and 9950X3D: what quick trial versions promised; the status has what was measured.

| | What | Why it was on the list | M6 | 9950X3D | Work / risk | Status |
|---|---|---|---|---|---|---|
| S21 | Sound cards: one timer event per 20 ms instead of one per sample | five sound sources cause about half of all timer events (some 220,000 a second), and each sends the recompiler back to the main loop | Cinebench +4%, 7-Zip +6%, Quake +4%, 3DMark2000 +3% | processor time: Cinebench -5%, 7-Zip -4%, video -3.5%, MP3 -8% | medium / medium | set aside 2026-12-26: written and exact, but on the 9950X3D only video (-3.1% processor time) and MP3 (-3.8%) gain, for about 300 lines in the timer code. Even an inexact version saved only 6% and 12% there. Kept as tag `archive/perf/sound-count-timer` |
| S26 | Block jumps: forget the remembered state less often | 6-33% of Cinebench's jumps take the longer way because something they don't depend on changed | Cinebench +5% | Cinebench +1 to +3% | small / medium | set aside 2026-12-26: not enough benefit. A trial version gave Cinebench +7 to +10% on the 9950X3D (M6 not measured) and nothing in eight other programs. The gain comes from two busy blocks that share one lookup entry, which depends on luck; the change touches the checks of block links, and no test catches a mistake in its main part. Trial version and report are kept |
| S28 | Block jumps after a memory access through C | 21% of the jumps in Doom and Half-Life make every check for this reason alone | nothing | Doom +7% | small / medium to high | set aside 2026-12-26: a version limited to RAM and the graphics cards gave DOS Doom about +4% on the 9950X3D (two runs) and nothing elsewhere; the general form could silently break with a new device |
| S29 | Block jumps written straight into the code | the largest cost that is left: every exit still runs 16-20 shared instructions | unknown, macOS may make it too dear | perhaps 6-15%, a guess | large / high | set aside 2026-12-26: small tests show +1 to +3% at most on the M6 and mostly +1 to +3% on the 9950X3D (7-Zip up to +7%), too little for a large and risky change |
| S33 | Memory pages that once held code | after such a page is overwritten, writes to it keep taking the slow way. How much it costs varies from run to run | 7-Zip about 7% less processor time, measured (4 runs each way, 1325-1425 against 1349-1564 million cycles a guest second); nothing in Doom, Quake, Quake III, Unreal, Half-Life | not tried. The slow writes take 0.6% of 7-Zip, 0.9-4% of Half-Life, 2-2.5% of Doom | small / medium | set aside 2026-12-26: too small. Only 7-Zip gains; a quick trial on the M6, not checked for exactness |
| S36 | ARM64: the empty instruction left after most conditional jumps | it can simply be left out | +1 to +5% in small tests of single loops, not in a program | does not apply | small / low | set aside 2026-12-26: too small. The first trial in 86Box stopped at start, so there is no figure from a real program |
| S24 | The other periodic timers: memory refresh, screen lines, keyboard, the Voodoo 1/2 line timer on a Voodoo3 | most of the other half of the timer events; same method as S21 | +1 to +2.4% on top of S21 | 2-3% less processor time on top of S21, MP3 9% | small to medium / medium | set aside 2026-12-26: too small, and it leans on S21, which is set aside. Three of the four timers would be worth it, not the keyboard. All timers and devices together now take 1.5-3.3% in games and Windows programs, 6-7% in video, 12-13% in MP3 |

Tried for this list and dropped: longer blocks (guest timing changes, no sure gain on the M6), returning to the remembered block after a timer (S21 and S24 remove most of these returns), FDIV with chop rounding, a fast path for writes to the card's queue (Half-Life got slower on the M6), return prediction for CALL and RET, every check written into every exit (Cinebench 3-9% slower).

## 7. Done

Merged unless the row says otherwise. Plus = faster.

### Speed

| | What | Why it was on the list | Result |
|---|---|---|---|
| S1 | Screen drawing on Voodoo3/Banshee | 4-7% of the emulation thread in every Windows program, on both hosts; pixels were converted one by one | done: +4 to +8% in Windows programs; merged 2026-12-24, [#10300](https://github.com/86Box/86Box/pull/10300) |
| S3 | Sound Blaster AWE32 synth when silent | 0.5-1% in programs that play no MIDI | done: 1-2%; merged 2026-12-24, [#10302](https://github.com/86Box/86Box/pull/10302) |
| S4 | VGA writes in DOS games | about 25% of the emulation thread in DOS Doom | done: Doom +9 to +14%; merged 2026-12-24, [#10299](https://github.com/86Box/86Box/pull/10299) |
| S5 | Graphics card access from the CPU | 9-16% in 3D programs and WinBench, up to 15% in video, 17% in DOS Doom (profiles of 24 December, after the merges): 3-5 million reads and writes a second walk the page tables and go through several C functions. A first try cached only the translation and gave nothing in 3DMark2000 on the M6; the whole path is the target now | done: 4-7% less processor time in 3D programs on the 9950X3D together with S15 and S16; merged 2026-12-24, [#10309](https://github.com/86Box/86Box/pull/10309) |
| S6 | Jumps between compiled blocks on x86-64 | the largest single cost: 16-27% of the emulation thread on the 9950X3D. Two attempts gave nothing, so the cause came first: one shared jump the CPU mispredicts | done: Cinebench and Quake III +7%; merged 2026-12-24, [#10303](https://github.com/86Box/86Box/pull/10303) |
| S10 | Threads sharing cache lines in the Voodoo card | found by accident on 24 December: two counters next to each other cost Half-Life 30% on Apple Silicon | done: Half-Life +30%, 3DMark2000 +12% on the M6; merged 2026-12-24, [#10298](https://github.com/86Box/86Box/pull/10298) |
| S12 | x87 in other rounding modes | 12% of the emulation thread in Quake and Half-Life's software renderer went to the interpreter | done: +5 to +8% there; merged 2026-12-24, [#10304](https://github.com/86Box/86Box/pull/10304) |
| S13 | Video playback on Voodoo3/Banshee | 27% of the emulation thread drew the video pixel by pixel | done: +25 to +33%; merged 2026-12-24, [#10301](https://github.com/86Box/86Box/pull/10301) |
| S14 | Block jumps on ARM64: the short way in more blocks | any call to C in a block rules it out, even one never taken; an earlier version gave 1-2% | done: +2 to +6% on the M6 where the CPU is the limit; merged 2026-12-24, [#10317](https://github.com/86Box/86Box/pull/10317) |
| S15 | Fewer returns to the main loop: jumps with many targets | 0.25-0.5 million times a second in 3DMark2000, Quake III and WinBench a block's target (a return, an indirect jump) is not among the four its exit remembers. Main loop and relinking together are 4-5% | done: 0-2%; merged 2026-12-24, [#10310](https://github.com/86Box/86Box/pull/10310) |
| S16 | Fewer returns to the main loop: programs that read the CPU's time stamp | Unreal reads it 0.8 million times a second, and each time the next jump goes through the main loop. Small change | done: about 1% in Unreal on the M6, nothing on the 9950X3D; merged 2026-12-24, [#10311](https://github.com/86Box/86Box/pull/10311) |
| S17 | Voodoo render threads | in Unreal as busy as the emulation thread (90%) | merged 2026-12-26, [#10467](https://github.com/86Box/86Box/pull/10467). Frames flat out, M6 / 9950X3D: Voodoo 2 Quake III +32% / +24%, Unreal +37% / +25%; two linked Voodoo 2 +9% / +9%, +19% / +11%; Voodoo 1 +2% / +1%, +18% / +6%. No pixel differences on any of them |
| S18 | Memory accesses and flag writes inside compiled blocks | a memory access takes about 11 host instructions, 40-50% of what the hottest blocks run. Large; dropping two of them before gave 0-1% | merged 2026-12-25, [#10423](https://github.com/86Box/86Box/pull/10423), independently checked: a second lookup table that makes the segment and stack limit tests free (perf/limit-tables, on current upstream). M6 / 9950X3D, plus = faster: Cinebench +10% / +8%, 7-Zip +1% / +7%, 3DMark2000 +5% / -1 to +6%, Half-Life +6% / no sure change, WinBench +3% / not measured, DOS games about the same. Guest timing unchanged |
| S19 | Jumps between compiled blocks, both hosts | still the largest single cost: 16-33% of the emulation thread on the 9950X3D. Each jump repeats checks that can only fail after something has changed | written and independently checked: 7-Zip +13 to +18% on the M6 and +16 to +27% on the 9950X3D, Doom, Cinebench, Quake and video faster on both; merged 2026-12-25, [#10400](https://github.com/86Box/86Box/pull/10400) |
| S20 | Video playback on Voodoo3/Banshee: lines that did not change | 87% of the lines of a video are the same as at the last refresh, but were converted and scaled again | written and independently checked: video +8% on the M6, +5% on the 9950X3D; merged 2026-12-25, [#10386](https://github.com/86Box/86Box/pull/10386) |
| S22 | Voodoo card: the remaining fields that several threads write side by side | what S10 left: fields read at every write to the card stand next to ones another thread writes | done: M6: 3DMark2000 processor test +16%, its games +2 to +8%; 9950X3D: +3% and +2 to +4%, Quake III +4%, Unreal +2%; merged 2026-12-26, [#10458](https://github.com/86Box/86Box/pull/10458) |
| S23 | REP MOVSD to video memory: translate the address once a page | today once for every 4 bytes: 1.4 million page walks a second in DOS Quake | done: DOS Quake +9% on the M6, +5% on the 9950X3D; nothing clear elsewhere; merged 2026-12-26, [#10459](https://github.com/86Box/86Box/pull/10459) |
| S25 | 2D drawing on Voodoo3/Banshee by rows instead of pixels | 97-99% of the pixels in WinBench are plain copies and fills, but each goes through every test | done: WinBench +4% on the M6, +4.7% on the 9950X3D; merged 2026-12-26, [#10460](https://github.com/86Box/86Box/pull/10460) |
| S27 | Screen drawing with a gamma table on x86-64 | three table reads per pixel; ARM64 already does it with vector instructions | done: its share of the emulation thread on the 9950X3D fell from 2.4 to 0.9% in Quake III and from 3.8 to 1.5% in Unreal; merged 2026-12-26, [#10461](https://github.com/86Box/86Box/pull/10461) |

### Fixes and accuracy

| | What | Why it was on the list | Result |
|---|---|---|---|
| A1 | Drive noise: sound data used after it is freed on a hard reset, threads not stopped on exit | may crash; drive sounds were a much asked for feature, so many use them. Read in the code | reproduced (very rare) and fixed, hard disk sounds only: the floppy side is not affected; merged 2026-12-24, [#10318](https://github.com/86Box/86Box/pull/10318) |
| A8 | Black pixels in scaled video on Voodoo3/Banshee | a pixel that falls exactly on a source pixel gets weight 0 instead of 1. Seen in Windows 98 Media Player: 1-2 pixels per frame; 1 in 4 if a driver scales by exactly 2 (calculated) | done: merged 2026-12-24, [#10306](https://github.com/86Box/86Box/pull/10306) |
| A12 | A pending FPU error may freeze the recompiler | seen in our test runner: such an instruction takes no time, so the loop never ends; to be reproduced in the full program | reproduced: 86Box hung in 25 of 25 test cases on both hosts; no real program known that does it. Fixed and independently checked, merged 2026-12-25, [#10401](https://github.com/86Box/86Box/pull/10401) |
| A13 | Windows 98 benchmark: the program after Half-Life sometimes hangs | first taken for a sound fault in 86Box: the videos after it never ended, Unreal and Quake III did not start | done 2026-12-25: found no sign of a fault in 86Box. Our own test script killed Half-Life at the end; its sound then sometimes played on and kept the card busy. Killed: 20 hangs in 171 starts, on both hosts. Quitting by itself: 0 in 62. The script now lets the game quit (bench/win98-suite) |
| A14 | Some ALi boards lose a waiting IRQ 13 | the ACPI timer shares IRQ 13 on this chipset unless the BIOS moves it; each time it wraps (every 2.3 s) 86Box lowers the line and wipes a request another device has pending | reproduced on unmodified upstream: ASUS P5A and Biostar M5ATA lose it 5 of 5 times, Gigabyte 5AX and MSI MS-5164 keep it. Fixed in `pic.c` (fix/idle-irq-lower) and independently checked, merged, [#10412](https://github.com/86Box/86Box/pull/10412) |
| A17 | macOS: the VM Manager hangs at start when its list holds exactly one machine | found on 26 December on our own Mac after moving machine folders | done: reproduced (official build 6 of 6 starts) and fixed; merged 2026-12-26, [#10465](https://github.com/86Box/86Box/pull/10465) |

## Log

- 2026-12-24: list started. S1, S2, S3, S4 and S6 begun.
- 2026-12-24, morning: S1-S4, S6, S10, S12 and S13 written and measured, waiting for review. S7 tried and set aside. S11, S14 and A8 added.
- 2026-12-24, later: S1, S3, S4, S6, S10, S12 and S13 merged. S2 set aside. A8 measured and sent.
- 2026-12-24, noon: new profiles on current upstream, all threads. S5 updated, S15-S18 added.
- 2026-12-24, afternoon: S5, S15 and S16 written and measured, waiting for review.
- 2026-12-24, 13:00: S5, S15 and S16 sent.
- 2026-12-24, 13:40: A8 merged.
- 2026-12-24, 16:00: S5, S15, S16 merged. S14, S17, A1, A3 and A4 done, waiting for review. A9 to A12 added.
- 2026-12-24, 19:30: S14 and A1 merged. S17 and the fixes from A3 and A4 stay local for now.
- 2026-12-24, later: what needs hardware, guests or games we don't have is set aside: S9, S11, S17, A2, A3, A5, A7, A9, A11 and the 386/486 part of A4. They come back when we have the setup.
- 2026-12-24, 21:40: A12, S8 and S18 begun. Everything else that is open moved to section 5, Later.
- 2026-12-25, 14:40: A13 added.
- 2026-12-25, 15:20: new profiles on both hosts; S21-S29 added in order. S19, S20 and A12 written, waiting for review. S8 set aside. S18: idea chosen, being written.
- 2026-12-25, 19:00: S20 merged (#10386). S19 (#10400) and A12 (#10401) sent. Both tested on 23 CPUs in DOS machines and all 59 CPU families in the test runner, no difference. A14 added.
- 2026-12-25, 21:00: S19 (#10400) and A12 (#10401) merged. A14 fixed and sent (#10412).
- 2026-12-25, 22:10: S18 written and checked. A13 solved: our test script, not 86Box.
- 2026-12-25, night: A14 (#10412) and S18 (#10423) merged, and a fix for two K5 tests our softfloat work had left without a definition (#10424). A15 and A16 added.
- 2026-12-26: S22 in work. S30 (regression check, only when necessary) and S31 (new profiles after S21) added.
- 2026-12-26, 02:40: S21, S23, S25 and S27 in work, S24 to follow S21, S29 set aside.
- 2026-12-26, 15:30: S22 (#10458), S23 (#10459), S25 (#10460) and S27 (#10461) sent. S21, S26 and S28 set aside. Done points moved to section 7.
- 2026-12-26, later: the next speed points we are not doing (S21, S26, S28, S29) moved to section 6.
- 2026-12-26, evening: S22, S23, S25, S27 and the VM Manager fix (A17) merged. S17 tested on Voodoo 1, Voodoo 2 and SLI and sent (#10467). SLI pictures: cause found, no change. A11 can now be tested.
- 2026-12-26, night: S31 done on both hosts; S32 to S36 added from it.
- 2026-12-26, night: S17 merged.
- 2026-12-26, night: S32 measured again with S17 in; #10359 read for A16.
- 2026-12-26, late: only larger speed points kept: S24, S33 and S36 set aside as too small. S32 in work, S37 (four render threads) added.
