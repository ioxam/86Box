# 86Box wishlist

What we could work on next, and why each point is here. Started 24 December 2026, checked against upstream master `9de118367`.

**How points got here:** the project's issues, discussions, pull requests, blog, documentation and forks were read on 24 December 2026, and the speed ideas come from our own profiles of eight programs on two hosts (Apple M6 and Ryzen 9 9950X3D).
**How they are ordered:** by what they bring to users against the work and risk. Votes are few everywhere, so the order is a judgement.
**Status words:** *open*, *in work*, *waiting* (for what), *done*, *set aside* (with the reason). "Read in the code" means nobody has reproduced it yet. Someone else having started is noted, not a reason to skip.

When a point changes, update its status and add a line to the log at the end. Don't delete points: set them aside with the reason.

## 1. Speed (our profiles)

| | What | Why it is on the list | Status |
|---|---|---|---|
| S1 | Screen drawing on Voodoo3/Banshee | 4-7% of the emulation thread in every Windows program, on both hosts; pixels were converted one by one | done: +4 to +8% in Windows programs; merged 2026-12-24, [#10300](https://github.com/86Box/86Box/pull/10300) |
| S2 | Timer insertion | 1-2% everywhere; each insertion walked a list through memory | set aside 2026-12-24: exact, but no measurable gain |
| S3 | Sound Blaster AWE32 synth when silent | 0.5-1% in programs that play no MIDI | done: 1-2%; merged 2026-12-24, [#10302](https://github.com/86Box/86Box/pull/10302) |
| S4 | VGA writes in DOS games | about 25% of the emulation thread in DOS Doom | done: Doom +9 to +14%; merged 2026-12-24, [#10299](https://github.com/86Box/86Box/pull/10299) |
| S5 | Graphics card access from the CPU | 9-16% in 3D programs and WinBench, up to 15% in video, 17% in DOS Doom (profiles of 24 December, after the merges): 3-5 million reads and writes a second walk the page tables and go through several C functions. A first try cached only the translation and gave nothing in 3DMark2000 on the M6; the whole path is the target now | done: 4-7% less processor time in 3D programs on the 9950X3D together with S15 and S16; merged 2026-12-24, [#10309](https://github.com/86Box/86Box/pull/10309) |
| S15 | Fewer returns to the main loop: jumps with many targets | 0.25-0.5 million times a second in 3DMark2000, Quake III and WinBench a block's target (a return, an indirect jump) is not among the four its exit remembers. Main loop and relinking together are 4-5% | done: 0-2%; merged 2026-12-24, [#10310](https://github.com/86Box/86Box/pull/10310) |
| S16 | Fewer returns to the main loop: programs that read the CPU's time stamp | Unreal reads it 0.8 million times a second, and each time the next jump goes through the main loop. Small change | done: about 1% in Unreal on the M6, nothing on the 9950X3D; merged 2026-12-24, [#10311](https://github.com/86Box/86Box/pull/10311) |
| S17 | Voodoo render threads | in Unreal as busy as the emulation thread (90%). No gain on our hosts; could be the limit on slower ones | written: Unreal and Quake III about +30% frames flat out on the M6, Unreal 74 to 84 fps at normal speed on the 9950X3D; set aside 2026-12-24: needs testing in a guest with a Voodoo 1 and a Voodoo 2, whose drawing it changes too; the branch is kept |
| S18 | Memory accesses and flag writes inside compiled blocks | a memory access takes about 11 host instructions, 40-50% of what the hottest blocks run. Large; dropping two of them before gave 0-1% | in work: looking for a new idea |
| S6 | Jumps between compiled blocks on x86-64 | the largest single cost: 16-27% of the emulation thread on the 9950X3D. Two attempts gave nothing, so the cause came first: one shared jump the CPU mispredicts | done: Cinebench and Quake III +7%; merged 2026-12-24, [#10303](https://github.com/86Box/86Box/pull/10303) |
| S7 | Thread priority on macOS | emulation, video and Rage 128 threads ask for a high priority; Voodoo, ViRGE and sound threads do not. Cheap to try | set aside: tried on the M6, no change |
| S10 | Threads sharing cache lines in the Voodoo card | found by accident on 24 December: two counters next to each other cost Half-Life 30% on Apple Silicon | done: Half-Life +30%, 3DMark2000 +12% on the M6; merged 2026-12-24, [#10298](https://github.com/86Box/86Box/pull/10298) |
| S11 | The same in the S3, ViRGE, Matrox and Mach64 command queues | they keep the same kind of counters side by side | set aside 2026-12-24: needs guests with those cards and their drivers |
| S12 | x87 in other rounding modes | 12% of the emulation thread in Quake and Half-Life's software renderer went to the interpreter | done: +5 to +8% there; merged 2026-12-24, [#10304](https://github.com/86Box/86Box/pull/10304) |
| S13 | Video playback on Voodoo3/Banshee | 27% of the emulation thread drew the video pixel by pixel | done: +25 to +33%; merged 2026-12-24, [#10301](https://github.com/86Box/86Box/pull/10301) |
| S14 | Block jumps on ARM64: the short way in more blocks | any call to C in a block rules it out, even one never taken; an earlier version gave 1-2% | done: +2 to +6% on the M6 where the CPU is the limit; merged 2026-12-24, [#10317](https://github.com/86Box/86Box/pull/10317) |
| S8 | Self-modifying code and very large programs in the recompiler | first on the project's own list of areas that need people ([blog, July 2026](https://86box.net/2026/07/03/help-needed.html)); [#8829](https://github.com/86Box/86Box/pull/8829) and [#8917](https://github.com/86Box/86Box/pull/8917) are open | in work |
| S9 | The four games still below full speed: Legend of Kyrandia II, Jewels of the Oracle, Adrenix, Fritz 5 | the only slow ones a user found among about 1200 ([discussion 5757](https://github.com/86Box/86Box/discussions/5757)); cause unknown | set aside 2026-12-24: needs the games |

## 2. Fixes and accuracy

| | What | Why it is on the list | Size | Status |
|---|---|---|---|---|
| A1 | Drive noise: sound data used after it is freed on a hard reset, threads not stopped on exit | may crash; drive sounds were a much asked for feature, so many use them. Read in the code | small | reproduced (very rare) and fixed, hard disk sounds only: the floppy side is not affected; merged 2026-12-24, [#10318](https://github.com/86Box/86Box/pull/10318) |
| A2 | x87 compares when the invalid-operand error is unmasked | [discussion 8877](https://github.com/86Box/86Box/discussions/8877); in code we changed this month. The project wants proof from a Pentium of the time, and we have a Pentium MMX | small | set aside 2026-12-24: needs a measurement on a real Pentium |
| A3 | CPU tests with results from real 386 and 286 chips ([SingleStepTests](https://github.com/SingleStepTests/80386)) | accuracy is the project's aim, and these need no old hardware | medium | run: 1.34 million 386 cases; the largest group is fixed (word SHLD/SHRD), the others are listed in A9; set aside 2026-12-24: the fix needs testing in a full 386 guest; the branch is kept |
| A4 | Four CPU differences: IRET loads FLAGS bit 15; 16-bit SHLD/SHRD by 17-31; DR7 bit 10 on the 386/486; a possible false page fault at the end of a page | read in the code; A3 would prove or refute them | small | all four reproduced; three fixed. SHLD/SHRD and DR7 set aside 2026-12-24: they need testing in 386 and 486 guests. IRET, on all processors: not sent, kept local. The page fault: section 5 |
| A5 | Measurements on real machines: 486, Pentium MMX, Pentium II, Voodoo2 SLI, S3 ViRGE, AWE64 Gold | our checks only show that nothing changed, not that it was right. Needed for A2, useful for timing and x87 results | medium | set aside 2026-12-24: needs the old machines set up |
| A8 | Black pixels in scaled video on Voodoo3/Banshee | a pixel that falls exactly on a source pixel gets weight 0 instead of 1. Seen in Windows 98 Media Player: 1-2 pixels per frame; 1 in 4 if a driver scales by exactly 2 (calculated) | small | done: merged 2026-12-24, [#10306](https://github.com/86Box/86Box/pull/10306) |
| A9 | More differences from the real 386: LOCK on instructions that can't take it (3,500 of 1.34 million cases), POPAD's upper half of ESP, 32-bit returns past 64 KB, stack wraps | found with A3; the LOCK check was switched off in the 386 code on purpose, so find out why first | small each | set aside 2026-12-24: needs a 386 guest |
| A11 | Voodoo textures on ARM64 are not rounded as on x86-64 and in the interpreter | 4-19% of the textured pixels differ slightly; reproduced | small | set aside 2026-12-24: needs testing in a guest with a Voodoo 1 and a Voodoo 2, as S17 |
| A12 | A pending FPU error may freeze the recompiler | seen in our test runner: such an instruction takes no time, so the loop never ends; to be reproduced in the full program | small | in work |
| A13 | Sound sometimes stops for good in Windows 98 (SB AWE64 Gold) | in 4 of 21 runs at full host speed where Media Player followed Half-Life, and in 0 of 97 without Half-Life before: both videos never ended, the MP3 test ran 50% faster than usual, and Quake III then stayed black. Seen on upstream of 24 and 25 December, only on the M6 so far. Cause unknown; whether it also happens at normal speed is not tested | small to find | open: reproduce it on its own first |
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
