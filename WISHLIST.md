# 86Box wishlist

What we could work on next, and why each point is here. Started 24 December 2026, checked against upstream master `9de118367`.

**How points got here:** the project's issues, discussions, pull requests, blog, documentation and forks were read on 24 December 2026, and the speed ideas come from our own profiles of eight programs on two hosts (Apple M6 and Ryzen 9 9950X3D).
**How they are ordered:** by what they bring to users against the work and risk. Votes are few everywhere, so the order is a judgement.
**Status words:** *open*, *in work*, *waiting* (for what), *done*. "Read in the code" means nobody has reproduced it yet. Someone else having started is noted, not a reason to skip.

When a point changes, update its status and add a line to the log at the end. Points that are done move to section 3, with the link to the pull request. Points we won't do are deleted; the reason goes into the log.

## 1. Speed (our profiles)

### Next speed points, in order

Only points that can bring clearly more than a few percent in a real program are kept here (decided 2026-12-26).

From new profiles of upstream `2b487e162` plus S34 of 27 December 2026: 11 programs on both hosts, at normal speed and with no limit. M6 = Apple M6 (macOS, ARM64), 9950X3D = Ryzen 9 9950X3D (Linux, x86-64).

| | What | Why it is on the list | M6 | 9950X3D | Work / risk | Status |
|---|---|---|---|---|---|---|
| S34 | Writes to VGA memory in DOS games | every write goes through two or three C functions | measured, no limit: Doom +24% fps, Quake III 0% | measured, no limit: Doom +28% fps, Quake III -0.8% | medium / medium | sent: [#10518](https://github.com/86Box/86Box/pull/10518) |

Jumps between blocks are still the largest single cost we could work on (M6 17-29%, 9950X3D 15-20%, less in MP3), but our tries showed that the ways we know bring 1-4% (7-Zip up to 7% in a small test on the 9950X3D), so there is no new point for them.

### Keeping the speed we have

| | What | Why it is on the list | When | Status |
|---|---|---|---|---|
| S30 | Regression check: the same programs on current master and on a fixed reference, on both hosts | each change was compared with the master of its day, so small losses that add up, or a later merge by someone else, would go unseen | **only when necessary:** after a merge that touches the recompiler, memory access or the Voodoo card in a way our own tests did not cover; after `version/next` and master are merged (A16); or when a figure looks lower than before. Not after every merge, and not on a schedule. Short runs, 10 to 15 minutes a host | waiting for a reason. Reference: master `38bd9f438` (S18 included) |
| S31 | New profiles of current master on both hosts | the order above should come from what costs time now | after larger merges | done 2026-12-26 and again 2026-12-27; no program clearly slower than the day before |

## 2. Bugs and accuracy

Only points we can finish without old hardware (decided 2026-12-26).

### Bugs

A21 to A24 were found on 2026-12-27 by six reviewers who read the code of our pull requests without our texts and numbers. "Right" for the Voodoo means "as the interpreter draws it"; nothing was compared with a real card.

| | What | Why it is on the list | Size | Status |
|---|---|---|---|---|
| A11 | Voodoo textures on ARM64 are not rounded as on x86-64 and in the interpreter | 4-19% of the textured pixels differ slightly; reproduced | small | sent 2026-12-28: [#10551](https://github.com/86Box/86Box/pull/10551). Star Wars: Shadows of the Empire had broken text on the M6, now it is right |
| A21 | Voodoo on ARM64: seven drawing modes come out wrong | (1) with alpha test and blending off, the alpha mask, the alpha plane and the colour factor use wrong values; (2) colour combine: "add local alpha" is missing, and the other alpha is taken after its own combine; (3) a rotating stipple pattern turns the wrong way; (4) textures without perspective always use the sharpest mip level; (5) unfiltered clamped textures: left of the edge the last texel is drawn instead of the first; (6) alpha combine of the second texture unit reads a leftover register; (7) the combined texture colour is inverted before it is clamped | small each, one change | sent 2026-12-28: [#10552](https://github.com/86Box/86Box/pull/10552). 0 wrong pixels left on the M6 (with A11). Older than our changes. Quake III, Unreal and 3DMark2000 don't use these modes |
| A22 | Voodoo on x86-64: pattern stipple ignores the row | fake transparency with a checkerboard pattern draws other pixels than the interpreter; ARM64 is right | small | sent 2026-12-28 with A21: [#10552](https://github.com/86Box/86Box/pull/10552). Older than our changes |
| A23 | Voodoo3/Banshee: video shown without scaling | (1) the colour key is tested on one pixel for the whole line, so the video covers other windows, goes missing, or runs past its right edge; (2) with the filter on, a whole line gets the colour of its first pixel | small | sent 2026-12-28: [#10553](https://github.com/86Box/86Box/pull/10553). Older than our changes. Full-screen 3D uses the same path without showing the fault; no program found that shows a video at its original width |
| A24 | Interrupts: one of two devices on an edge-triggered line clears the other's request | the line would stay high on a real controller. A14 ([#10412](https://github.com/86Box/86Box/pull/10412)) covers only devices that don't hold the line | small, but needs the interrupt and timing checks again | open, low priority: shown in a small test only; no machine known that meets it |
| A25 | Voodoo 1 and 2: the "Dither subtraction" setting does nothing with the recompiler | it is on by default, but only the interpreter does it. 13% of the pixels in 35 recorded Voodoo 1/2 scenes differ from the interpreter for this reason alone, on ARM64 and x86-64 | medium, both recompilers; costs some speed | open, reproduced on both hosts |
| A26 | Voodoo3/Banshee: the 4x4 screen filter reads and writes past its line buffers | the buffers hold 2048 pixels, an overlay can be 4096 wide | small | open. Reading past the end is reproduced in a test at 2048 pixels, writing is only read in the code |
| A19 | 86Box crashes at start with an IBM 8514/A beside an S3 ViRGE (PCI) or the Bochs card | the 8514/A is an add-on card that works next to a normal VGA card, and the display settings offer it that way. Reproduced on both hosts; next to a Trident TGUI9400CXi it works. On the M6 the crash report shows the 8514/A code used before it is connected to the main card (`svga->dev8514` is empty in `ibm8514_accel_in()`) | small | open, low priority: a rare pair of cards. First find out why only some cards are affected |
| A20 | S3 86C801: the same start does not always end the same | a DOS test started from the same state should end the same each time. On this card one part (mode X with a split screen) now and then reads back other video memory: 6 of 69 runs of unchanged master on the two hosts. Guest time and some pictures also vary, there and on several other S3 cards (86C805, Vision, Trio). Guess from reading the code: the card draws in a thread of its own, and the guest sees how far that thread is | small to find the cause | open, low priority: no real program known that suffers. First repeat only that part until it shows |

### Accuracy and checks

| | What | Why it is on the list | Size | Status |
|---|---|---|---|---|
| A4 | Three CPU differences: IRET loads FLAGS bit 15; 16-bit SHLD/SHRD by 17-31; DR7 bit 10 on the 386/486 | read in the code, then compared with results recorded on a real 386 | small | all reproduced and fixed. SHLD/SHRD and DR7 are not sent; since 2026-12-25 we have DOS machines with a 386 and a 486 to test them in. IRET, on all processors: not sent, kept local |
| A9 | More differences from the real 386: LOCK on instructions that can't take it (3,500 of 1.34 million cases), POPAD's upper half of ESP, 32-bit returns past 64 KB, stack wraps | found by running 1.34 million cases recorded on a real 386 ([SingleStepTests](https://github.com/SingleStepTests/80386)); the LOCK check was switched off in the 386 code on purpose, so find out why first | small each | open: the right results are in those recordings, and since 2026-12-25 we have a DOS machine with a 386 to test in |
| A16 | Check our speed work once `version/next` and master are merged | the two branches differ by more than 190 commits each, and [#10359](https://github.com/86Box/86Box/pull/10359) (per-CPU state, for `version/next`) moves the code S18 changes: `cpu.h`, `mem.c`, both recompiler backends. A wrong merge could cost speed or break the limit tests without anyone noticing; look first at the two status bits (CPU_STATUS_NOTWIDE0DS/SS) and the `_hi` lookup tables | small | waiting for that merge. Then: recompiler checks, timing tests, random programs on all CPU families, DOS machines, one speed run on both hosts. Read 2026-12-26 (not built or run): 33 of our 39 changes are in `version/next`, and #10359 keeps them all with one emulated CPU. Two things to check: S23 (#10459) will not compile after the merge until six names are changed, and on ARM64 with the softfloat FPU a compiled FNSTSW AX (#10285) reads the upper half of EAX from the wrong place |

## 3. Done

All our pull requests to the project, newest first; every one of them is merged. Plus = faster. Point = the number it had on this list; those without one are from before the list started, or were never on it. The last row was a fault in our own test script, not a pull request.

| PR | Type | Point | What | Why | Result | Merged |
|---|---|---|---|---|---|---|
| [#10528](https://github.com/86Box/86Box/pull/10528) | Speed | S39 | Read the x87 tags and other small processor state with MOVZX (x86-64 only) | compiled code writes one tag byte and reads its neighbour; the load it used made the Ryzen restart its pipeline each time | 9950X3D, no limit: Cinebench +13%, Quake +11%, Half-Life +7%, Unreal +6%, Quake III and 3DMark2000 (low detail) +5%; Doom, 7-Zip, WinBench 0. ARM64 not affected | 2026-12-27 |
| [#10527](https://github.com/86Box/86Box/pull/10527) | Fix | A18 | WinBench 99 hangs in Windows 98 with an S3 ViRGE/DX | the loop that draws 2D polygons never ended when a line running to the left reached the left edge of the screen | reproduced and fixed on both hosts: WinBench finishes | 2026-12-27 |
| [#10510](https://github.com/86Box/86Box/pull/10510) | Speed | S35 | Voodoo3: writes to the command FIFO counted in batches | both threads waited for the same counter at every write; it costs most in programs that draw by themselves | Half-Life, frames with no limit, M6 / 9950X3D: +7% / +2.5%; the same frames at normal speed | 2026-12-27 |
| [#10504](https://github.com/86Box/86Box/pull/10504) | Speed | S32 | Voodoo render threads, second round | with the default two threads, Unreal was limited by them on the 9950X3D even at normal speed | frames, M6 / 9950X3D: Unreal +2% / +16% at normal speed, +59% / +44% with no limit; Quake III +18% / +17% with no limit. Time per pixel -50% / -44% | 2026-12-27 |
| [#10467](https://github.com/86Box/86Box/pull/10467) | Speed | S17 | Voodoo render threads | in Unreal as busy as the emulation thread (90%) | frames flat out, M6 / 9950X3D: Voodoo 2 Quake III +32% / +24%, Unreal +37% / +25%; two linked Voodoo 2 +9% / +9%, +19% / +11%; Voodoo 1 +2% / +1%, +18% / +6%. No pixel differences on any of them | 2026-12-26 |
| [#10465](https://github.com/86Box/86Box/pull/10465) | Fix | A17 | macOS: the VM Manager hangs at start when its list holds exactly one machine | found on 26 December on our own Mac after moving machine folders | reproduced (official build 6 of 6 starts) and fixed | 2026-12-26 |
| [#10461](https://github.com/86Box/86Box/pull/10461) | Speed | S27 | Screen drawing with a gamma table on x86-64 | three table reads per pixel; ARM64 already does it with vector instructions | its share of the emulation thread on the 9950X3D fell from 2.4 to 0.9% in Quake III and from 3.8 to 1.5% in Unreal | 2026-12-26 |
| [#10460](https://github.com/86Box/86Box/pull/10460) | Speed | S25 | 2D drawing on Voodoo3/Banshee by rows instead of pixels | 97-99% of the pixels in WinBench are plain copies and fills, but each goes through every test | WinBench +4% on the M6, +4.7% on the 9950X3D | 2026-12-26 |
| [#10459](https://github.com/86Box/86Box/pull/10459) | Speed | S23 | REP MOVSD to video memory: translate the address once a page | today once for every 4 bytes: 1.4 million page walks a second in DOS Quake | DOS Quake +9% on the M6, +5% on the 9950X3D; nothing clear elsewhere | 2026-12-26 |
| [#10458](https://github.com/86Box/86Box/pull/10458) | Speed | S22 | Voodoo card: the remaining fields that several threads write side by side | what S10 left: fields read at every write to the card stand next to ones another thread writes | M6: 3DMark2000 processor test +16%, its games +2 to +8%; 9950X3D: +3% and +2 to +4%, Quake III +4%, Unreal +2% | 2026-12-26 |
| [#10424](https://github.com/86Box/86Box/pull/10424) | Fix | – | Two K5 tests of the project didn't link | a variable was missing since [#10252](https://github.com/86Box/86Box/pull/10252) | both hosts: 13 of 13 tests pass again, before 11 | 2026-12-25 |
| [#10423](https://github.com/86Box/86Box/pull/10423) | Speed | S18 | Memory accesses and flag writes inside compiled blocks | a memory access takes about 11 host instructions, 40-50% of what the hottest blocks run. Large; dropping two of them before gave 0-1% | independently checked: a second lookup table that makes the segment and stack limit tests free. M6 / 9950X3D, plus = faster: Cinebench +10% / +8%, 7-Zip +1% / +7%, 3DMark2000 +5% / -1 to +6%, Half-Life +6% / no sure change, WinBench +3% / not measured, DOS games about the same. Guest timing unchanged | 2026-12-25 |
| [#10412](https://github.com/86Box/86Box/pull/10412) | Fix | A14 | Some ALi boards lose a waiting IRQ 13 | the ACPI timer shares IRQ 13 on this chipset unless the BIOS moves it; each time it wraps (every 2.3 s) 86Box lowers the line and wipes a request another device has pending | reproduced on unmodified upstream: ASUS P5A and Biostar M5ATA lose it 5 of 5 times, Gigabyte 5AX and MSI MS-5164 keep it. Fixed in `pic.c` (fix/idle-irq-lower) and independently checked | 2026-12-25 |
| [#10401](https://github.com/86Box/86Box/pull/10401) | Fix | A12 | A pending FPU error may freeze the recompiler | seen in our test runner: such an instruction takes no time, so the loop never ends; to be reproduced in the full program | reproduced: 86Box hung in 25 of 25 test cases on both hosts; no real program known that does it. Fixed and independently checked | 2026-12-25 |
| [#10400](https://github.com/86Box/86Box/pull/10400) | Speed | S19 | Jumps between compiled blocks, both hosts | still the largest single cost: 16-33% of the emulation thread on the 9950X3D. Each jump repeats checks that can only fail after something has changed | written and independently checked: 7-Zip +13 to +18% on the M6 and +16 to +27% on the 9950X3D, Doom, Cinebench, Quake and video faster on both | 2026-12-25 |
| [#10386](https://github.com/86Box/86Box/pull/10386) | Speed | S20 | Video playback on Voodoo3/Banshee: lines that did not change | 87% of the lines of a video are the same as at the last refresh, but were converted and scaled again | written and independently checked: video +8% on the M6, +5% on the 9950X3D | 2026-12-25 |
| [#10318](https://github.com/86Box/86Box/pull/10318) | Fix | A1 | Drive noise: sound data used after it is freed on a hard reset, threads not stopped on exit | may crash; drive sounds were a much asked for feature, so many use them. Read in the code | reproduced (very rare) and fixed, hard disk sounds only: the floppy side is not affected | 2026-12-24 |
| [#10317](https://github.com/86Box/86Box/pull/10317) | Speed | S14 | Block jumps on ARM64: the short way in more blocks | any call to C in a block rules it out, even one never taken; an earlier version gave 1-2% | +2 to +6% on the M6 where the CPU is the limit | 2026-12-24 |
| [#10311](https://github.com/86Box/86Box/pull/10311) | Speed | S16 | Fewer returns to the main loop: programs that read the CPU's time stamp | Unreal reads it 0.8 million times a second, and each time the next jump goes through the main loop. Small change | about 1% in Unreal on the M6, nothing on the 9950X3D | 2026-12-24 |
| [#10310](https://github.com/86Box/86Box/pull/10310) | Speed | S15 | Fewer returns to the main loop: jumps with many targets | 0.25-0.5 million times a second in 3DMark2000, Quake III and WinBench a block's target (a return, an indirect jump) is not among the four its exit remembers. Main loop and relinking together are 4-5% | 0-2% | 2026-12-24 |
| [#10309](https://github.com/86Box/86Box/pull/10309) | Speed | S5 | Graphics card access from the CPU | 9-16% in 3D programs and WinBench, up to 15% in video, 17% in DOS Doom (profiles of 24 December, after the merges): 3-5 million reads and writes a second walk the page tables and go through several C functions. A first try cached only the translation and gave nothing in 3DMark2000 on the M6; the whole path is the target now | 4-7% less processor time in 3D programs on the 9950X3D together with S15 and S16 | 2026-12-24 |
| [#10306](https://github.com/86Box/86Box/pull/10306) | Fix | A8 | Black pixels in scaled video on Voodoo3/Banshee | a pixel that falls exactly on a source pixel gets weight 0 instead of 1. Seen in Windows 98 Media Player: 1-2 pixels per frame; 1 in 4 if a driver scales by exactly 2 (calculated) | fixed: such a pixel now gets its full weight | 2026-12-24 |
| [#10304](https://github.com/86Box/86Box/pull/10304) | Speed | S12 | x87 in other rounding modes | 12% of the emulation thread in Quake and Half-Life's software renderer went to the interpreter | +5 to +8% there | 2026-12-24 |
| [#10303](https://github.com/86Box/86Box/pull/10303) | Speed | S6 | Jumps between compiled blocks on x86-64 | the largest single cost: 16-27% of the emulation thread on the 9950X3D. Two attempts gave nothing, so the cause came first: one shared jump the CPU mispredicts | Cinebench and Quake III +7% | 2026-12-24 |
| [#10302](https://github.com/86Box/86Box/pull/10302) | Speed | S3 | Sound Blaster AWE32 synth when silent | 0.5-1% in programs that play no MIDI | 1-2% | 2026-12-24 |
| [#10301](https://github.com/86Box/86Box/pull/10301) | Speed | S13 | Video playback on Voodoo3/Banshee | 27% of the emulation thread drew the video pixel by pixel | +25 to +33% | 2026-12-24 |
| [#10300](https://github.com/86Box/86Box/pull/10300) | Speed | S1 | Screen drawing on Voodoo3/Banshee | 4-7% of the emulation thread in every Windows program, on both hosts; pixels were converted one by one | +4 to +8% in Windows programs | 2026-12-24 |
| [#10299](https://github.com/86Box/86Box/pull/10299) | Speed | S4 | VGA writes in DOS games | about 25% of the emulation thread in DOS Doom | Doom +9 to +14% | 2026-12-24 |
| [#10298](https://github.com/86Box/86Box/pull/10298) | Speed | S10 | Threads sharing cache lines in the Voodoo card | found by accident on 24 December: two counters next to each other cost Half-Life 30% on Apple Silicon | Half-Life +30%, 3DMark2000 +12% on the M6 | 2026-12-24 |
| [#10285](https://github.com/86Box/86Box/pull/10285) | Speed | – | Softfloat FPU: compares and FNSTSW AX compiled | about 9% of the emulation thread in Cinebench | Cinebench +5.6% on the M6, +4.7% on the 9950X3D | 2026-12-24 |
| [#10263](https://github.com/86Box/86Box/pull/10263) | Fix | – | Settings window grows while going through its pages | each page was built when first shown | one size for all pages | 2026-12-23 |
| [#10262](https://github.com/86Box/86Box/pull/10262) | Fix | – | macOS: the VM Manager doesn't react after start | only Force Quit closed it | reproduced and fixed | 2026-12-23 |
| [#10254](https://github.com/86Box/86Box/pull/10254) | Fix | – | Build the CPU code without merged multiply and add | the compiler could round differently by host and build type | a safeguard, no result changes today; no change in speed | 2026-12-23 |
| [#10253](https://github.com/86Box/86Box/pull/10253) | Speed | – | x87: convert to integer without switching the host's rounding mode | games and Direct3D do this constantly | real programs within noise; a test loop +1.5% on the M6, 0 to +23% on the 9950X3D | 2026-12-23 |
| [#10252](https://github.com/86Box/86Box/pull/10252) | Speed | – | Softfloat FPU: x87 and MMX compiled | every such instruction called the interpreter | M6 / 9950X3D: Cinebench +27% / +19%, 3DMark2000 +45% / +44% | 2026-12-23 |
| [#10251](https://github.com/86Box/86Box/pull/10251) | Speed | – | Softfloat FPU: faster add, subtract, multiply and rounding | most of its time went into portable code | M6 / 9950X3D: Cinebench +18% / +11%, 3DMark2000 +27% / +13% | 2026-12-23 |
| [#10250](https://github.com/86Box/86Box/pull/10250) | Speed | – | ARM64: skip checks between blocks that can't have changed | a third of the emulation thread in Doom, almost never finding a change | M6: Doom +10%, Quake III +9%, Super Pi and Sandra +6%, 3DMark2000 +4% | 2026-12-23 |
| [#10249](https://github.com/86Box/86Box/pull/10249) | Speed | – | ARM64: memory reads and writes inside the block | every access called a shared routine, a fifth of the emulation thread | M6: 3DMark2000 +8%, Quake and Super Pi +7%, Quake III +6%, Doom +4% | 2026-12-23 |
| [#10248](https://github.com/86Box/86Box/pull/10248) | Speed | – | Own lookup entries for blocks that differ in FPU settings | both versions shared one entry and kept replacing each other | M6: Prime95 +10.5%, others within noise; tree searches 126 to 1.9 million a run | 2026-12-23 |
| [#10247](https://github.com/86Box/86Box/pull/10247) | Fix | – | x87 division of a signaling NaN by a denormal | compiled FDIV and FDIVR lost the invalid operation | fixed: 9 of 9 CPU types were wrong, now none; no change in speed | 2026-12-23 |
| [#10246](https://github.com/86Box/86Box/pull/10246) | Speed | – | ARM64: MMX multiply-add (PMADDWD) compiled | it went to the interpreter although the backend could do it | M6: SiSoft Sandra processor tests +17%, nothing in games | 2026-12-23 |
| [#10245](https://github.com/86Box/86Box/pull/10245) | Fix | – | ARM64: compiled blocks keep registers d8-d15 | C code that keeps a value there across a block got it back corrupted | reproduced with a timer value and fixed; costs 0.4-1.5% on the M6 | 2026-12-23 |
| [#10244](https://github.com/86Box/86Box/pull/10244) | Speed | – | x87 tags: don't load one that is about to be overwritten | on a Zen 5 the load often runs ahead of a recent store and the work after it is thrown away | 9950X3D: 3DMark2000 processor test +24%, Cinebench +16%; M6: no change | 2026-12-23 |
| none | Fix | A13 | Windows 98 benchmark: the program after Half-Life sometimes hangs | first taken for a sound fault in 86Box: the videos after it never ended, Unreal and Quake III did not start | found no sign of a fault in 86Box. Our own test script killed Half-Life at the end; its sound then sometimes played on and kept the card busy. Killed: 20 hangs in 171 starts, on both hosts. Quitting by itself: 0 in 62. The script now lets the game quit (bench/win98-suite) | – |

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
- 2026-12-26, late: S2, S7, S8, S9 and S11 moved from section 1 to section 6: small or unknown gain.
- 2026-12-26, late: A2, A3, A5, A7 and A15 moved from section 2 to section 6: they need old hardware or guests we don't have, are run, or have no known effect. A4, A9 and A11 can now be tested in our guests.
- 2026-12-26, late: section 5 cut to points with a clear task; U1, U2, U4, U5, U6, U7 and D2 moved to section 6.
- 2026-12-26, late: the section "Set aside" removed. Its points, with what was measured and why they were dropped, are in the [version before that](https://github.com/ioxam/86Box/blob/53d5b8693/WISHLIST.md).
- 2026-12-26, late: the sections "For users", "For developers" and "Later" removed (A6, A10, D1, U3 and the rest of A4); they are in the same earlier version. Done is section 3 now.
- 2026-12-26, late: S37 (four Voodoo render threads by default) dropped after measuring, two runs each at normal speed: Unreal +2% frames on the M6 and +16% on the 9950X3D, Quake III none, for 6-20% more processor time. The setting is there for those who want it.
- 2026-12-27: Done is one table now, with columns for the pull request and the type. The 15 merged pull requests that were missing were added; all 39 are there.
- 2026-12-27: S32 sent (#10504).
- 2026-12-27: S32 merged. S35 sent (#10510). S34 reviewed, last checks running.
- 2026-12-27: S35 merged. New profiling round started.
- 2026-12-27: S31 done again on both hosts. One new point, S38, measured with the existing setting (two runs each). Not added: less bookkeeping of the cycle count and flags inside compiled blocks, at most about +1 to +2.5% on the M6 and +4% on the 9950X3D (7-Zip there perhaps +5.5%), with a risk to the guest's timing.
- 2026-12-27: S34 sent (#10518).
- 2026-12-27: S38 dropped: extra switching logic that helps one game (Unreal), and only with no speed limit. The setting for four threads is there for those who want it.
- 2026-12-27: A18 added: found while testing S34 with an S3 ViRGE/DX; S34 is not the cause.
- 2026-12-27: profiled inside the compiled code on both hosts. S39 added. Not added: a better choice of which values stay in registers (the fault is real, but likely 1-3% on the 9950X3D and 1-2% on the M6).
- 2026-12-27: A19 added: found while testing S34 on all cards; S34 is not the cause, the old code crashes too.
- 2026-12-27: S39 (#10528) and A18 (#10527) sent.
- 2026-12-27: A20 added: found while testing S34 on all cards. The card never uses the new path of S34, and the old code does it too.
- 2026-12-27: A21, A22 and A23 fixed locally; A25 and A26 found while checking them.
- 2026-12-27: S39 (#10528) and A18 (#10527) merged. A21 to A24 added from a blind review of our own code; A21, A22 and A23 begun. Bugs have a table of their own now.
- 2026-12-28: A11 (#10551), A21 and A22 (#10552) and A23 (#10553) sent.
