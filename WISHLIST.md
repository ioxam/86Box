# 86Box wishlist

Last updated 31 December 2026 (upstream master `01844d3a8`). Finished points move to Done with their pull request; dropped ones to the short list at the end with the reason.

M6 = Apple M6 (macOS 27, ARM64), 9950X3D = Ryzen 9 9950X3D (Ubuntu 26.04, x86-64), 3970X = Threadripper 3970X (Win11, x86-64). Speed figures are with no limit, higher is better.

## 1. Speed

Only points that bring clearly more than a few percent, in several programs.

| | What | M6 | 9950X3D | 3970X | Status |
|---|---|---|---|---|---|
| S44 | Memory that once held program code stays watched, so every write to it takes a slow path, also when that code is gone. Felt in Internet Explorer and Explorer windows: 20 to 40% of the work of scrolling a long page. Plain text and games are not affected. Way: stop watching a page when its code is gone. It must work all the time: dropping all old code once helps only until the window opens again | 3.1 today, 4.0 | 1.6 today, 2.6 | 0.9 today, 1.3 | **in work since 31 December:** the ways are being compared, then small tests, then the fix. The cause is proven on the 9950X3D and the 3970X; on the M6 only one of two runs showed it. Figures: long page, times real speed, today and with all old code dropped once. The second figure shows what may be possible, not a promise. An early trial (S33) saved 7-Zip about 7% processor time and gave five games nothing |
| S45 | Short drops when a window opens: Windows loads the HTML code at another place in memory each time, so 86Box compiles it all again. Ways: make compiling cheaper, or recognise code that only moved. On ARM64 also a larger table for compiled code: about 17% less work while folders open on the M6 (estimate) | 86 to 93% | 75 to 87% | 54 to 61% | **cause proven,** waits for S44. Figures: lowest half second at normal speed while folders open, % of real speed; the 3970X with a Pentium II 233, the others with a Pentium II 450. Compiling a block later was tried and hardly helped |

S44 and S45 come from a report on Discord: HTML pages, Explorer and Windows Help are slow in Windows 98. Its main cause, too little room for compiled code, is already mended in master: with the old size a small page runs at 2.4 times real speed on the M6, today at 5.9 (9950X3D 1.9 and 4.6, 3970X 1.0 and 2.6). S44 and S45 are what is left. It is the drawing of HTML, not scrolling as such: plain text in WordPad scrolls at 13 to 18 times real speed on the 9950X3D. All figures: Pentium II 450 with a Voodoo3 unless noted, one to four runs. The 3970X figures here were too low before (the test counted its own waiting) and are corrected.

**Regression check, 30 December (was S30):** master of 20 December, of 27 December and of 30 December on all three PCs. Nothing got slower but the DOS prompt, mended with [#10729](https://github.com/86Box/86Box/pull/10729). To be repeated after larger merges.

## 2. Bugs and accuracy

| | What | Status |
|---|---|---|
| A35 | Early PCI boards that cannot reroute interrupts (12 machines): PCI cards sharing an IRQ clear each other's request, so one card's interrupt can get lost | open: reproduced with two network cards on an ASUS P/I-P5MP3, whose own BIOS puts both on IRQ 15, and on a Micronics 586is. Our own test only; no real driver tried yet. A trial fix works with the newer ASUS BIOS, not with the older one; all 12 machines must be tested |
| A25 | Voodoo 1 and 2: the "Dither subtraction" setting does nothing with the recompiler; 13% of the pixels in 35 recorded scenes differ from the interpreter for this reason | fixed locally, waiting for a comparison with real cards |
| A16 | Check our speed work once `version/next` and master are merged | waiting for that merge. Look first at S23 (#10459: six names changed) and, on ARM64 with the softfloat FPU, at FNSTSW AX (#10285) |

## 3. HW vs 86Box

What a real Pentium MMX 233 (one chip, ASUS P/I-P55T2P4) does, held against 86Box at the end of December 2026. Ordinary integer code gives the same results, apart from flags that Intel leaves undefined. No program is known that breaks, but none was tried: "Who feels it" is a guess. H1 and H2 (waits for an address) are merged; the chip has since shown in every form of address that H1 is right. H3, H5, H17 and H18 are in work; the rest is to be decided and still in master. **All planned tests have now run on this chip,** the last ones on 31 December: the state after a soft reset, and system management mode. Those two are being read and checked. At first sight ordinary programs meet no difference there but port 92h (H25); what is left concerns BIOS code, and gets its own points here once checked.

**Clocks.** These bring the pace of the emulated PC closer to the real one: some programs run faster, some slower. They do not make 86Box itself faster.

| | What | Real chip, clocks | 86Box, clocks | Who feels it | Processors changed | Size |
|---|---|---|---|---|---|---|
| H3 | FDIV in 24-bit precision. **In work:** written, in its final checks before the pull request. The price will follow the precision in force, so 53 bits (33 clocks) improves too. The chip confirms the plan | 19 | 34 to 39 | games that set 24 bits | Pentium | small |
| H4 | Integer work beside FDIV, FADD and others is paid on top instead of running meanwhile. **Simpler than thought:** the chip runs it beside the divide whatever errors are open, so 86Box need not look at the control word. Free beside FDIV: 18, 32 or 38 clocks by precision | FDIV and 38 short instructions: 39 | 73 | 3D games | Pentium | medium |
| H5 | **In work**, with H17 and H18. Written, in its final checks before the pull request. Of 1,583 clock figures that change, 1,181 come nearer to the chip and 382 go further away, mostly where a wrong figure had hidden another fault. Wrong table entries: NOT and NEG / SETcc / shift by CL / CALL by register | 1 / 1 to 2 / 4 / 2 | 3 / 3 / 1 / 4 | compiled code | Pentium | small |
| H6 | REP MOVS and REP STOS: too slow in the cache, too fast outside. Only both together | copy of 1 KB: 268; of 1 MB: 24 ms | 773; 3.4 ms | every program that copies or fills with REP | 486 and up, so it needs a branch for the Pentium | medium to large |
| H7 | MMX: EMMS and the change between MMX and x87. Only both together, today's sum is about right. But when an MMX instruction follows, the recompiler loses 99 of the 100 clocks of EMMS | EMMS 1; to MMX 38; back to x87 57 behind EMMS, 58 without | 100, 0 | programs that use EMMS often without x87 | Pentium MMX | small to medium |
| H8 | System work: page fault / #GP / task switch, each there and back; MOV to CR0 / to CR3. The first task switch costs more: 380 to 387 against 58 to 64 | 122 / 103 / 269; 22 / 73 | 43 / 76 / 46; 6 / 21 | Windows, DOS extenders; probably too rare to notice | Pentium | small |
| H9 | Branches: a wrong guess is free, a pair with a branch costs too much. Mending the pairs alone makes it worse; after H5 a loop over records is 12% too slow for that reason. How the chip's table is built is known now: 16 sets of 4 banks of 4, one entry for each 4 bytes | wrong guess 4 or 5, pair 1 | 0, 2 | all code, up to 21% in one small program | Pentium | medium to large; only after H3 to H6, costs host time |
| H10 | Any other read or write that misses the cache. **Larger than thought:** three compiled test programs with much data run 1.5 to 3.5 times too fast in 86Box when the data lie in the second level cache, 1.9 to 5.5 times when they come from memory; with data in the first cache they are right within 2%. They were written to miss, and our 15 small programs lose only 0.6%, so ordinary programs lie between | a miss: 16 to 20 more from the second level cache, 27 to 45 from memory | 0 | programs with much data | all | large, slows 86Box itself: not before H6 was tried. First count the misses of real programs |
| H17 | Two instructions that write the same register run side by side, on the chip they never do | 1 for each load | 0.8 | compiled code, rarely | Pentium | small; with H5 |
| H18 | Wrong or missing target registers, so the next instruction waits for nothing or does not wait: LES; by reading the code also MOVZX, BSWAP, SHLD and MOVD | LES in 16-bit code: 3.9 | 5.5 | 16-bit code with far pointers | all with the recompiler | small; with H5 |
| H19 | A row of 16-bit loads and stores costs about 10 clocks too much, once a row. Likely not because of the 16-bit code: 86Box charges about 9 clocks when a page is used for the first time, and a change of mode makes every page new. Read in the code, not tested yet | - | about 10 more | not known | not known | not known |
| H21 | 6x86: a wait for an address costs 0, 2 or 4 clocks, Cyrix's manual says 2. Found while working on H1 | 2, by the manual | 0, 2 or 4 | 32-bit code | 6x86, 6x86MX, MII | small |
| H22 | Small mistakes in how waits are counted: a wait is lost between two compiled blocks (Pentium); the second instruction of a pair is read with the 16 or 32-bit address size of the first (Pentium, WinChip 2); PUSH and POP in a row wait for each other, against Intel's and AMD's word (486, WinChip, 6x86); the x87 result still on its way is not counted on during a wait (Pentium). Read in the code while working on H1. **After H3 and H5.** First count how often each one happens in Doom, Quake and Windows 98; what hardly ever happens is dropped | - | - | not known | see left | small each |
| H23 | XCHG with memory, and instructions with LOCK, are far too cheap | 31 to 39 with the data in either cache, 59 to 63 from memory | 3 to 10 | programs that lock often; how often is not counted yet | Pentium | small |
| H24 | Two x87 instructions have a wrong price: FBLD, missing in the table / FRNDINT | 52 / 19 | 0 / 9 | programs that round or convert decimal numbers; rare | Pentium | small; after H3 |
| H28 | Writing to an I/O port: wide writes are far too cheap. Measured on port 84h, which only the board answers; 8 / 16 / 32 bits | 244 to 250 / 439 / 775 | 180 / 12 / 12 | programs that send much data through 16-bit ports; the price of other ports and cards is not known | not decided: it depends on the board, not on the processor alone | not known; decide together with the port reads below |
| H29 | FDIV on the other processors: many of them divide faster at low precision too, 86Box charges one price. H3 mends this only for the Pentium. The figures on the right come from the makers' manuals ([Intel 486](https://bitsavers.mirrorservice.org/components/intel/80486/i486_Processor_Programmers_Reference_Manual_1990.pdf), page 576; [AMD 486](https://datasheets.chipdb.org/AMD/486_5x86/18497_1.pdf), page 136; [ST 486](https://www.ardent-tool.com/CPU/docs/ST/486_5x86/st486.pdf), pages 98 and 99) and from published measurements, not from our own. A Cyrix 486 divides faster at any precision. **After H3**, in the same way | 64 / 53 / 24 bits. Intel and AMD 486: 73 / 62 / 35. Pentium Pro, II, III: 38 / 32 / 18. WinChip C6: 75 / 75 / 38. WinChip 2: 38 / 32 / 18. Cyrix III: 77 / 65 / 37. Cyrix, ST and TI 486: 28 to 41 | 73; 37; 72; 39; 72; 73, always | games that set 24 bits, most of all on a 486 | 486, Pentium Pro to III, WinChip, Cyrix III; not the K5, which is nearly the same at all three | small for each type; as with H3, 86Box may run such games a little slower |

**Results and exceptions**

| | What | Who feels it | Processors changed | Size |
|---|---|---|---|---|
| H11 | 16-bit call gate with parameters, called with ESP above 64 KB: the parameters are read from the wrong place. A plain mistake | 32-bit code that calls 16-bit system code through such a gate | 386 and up | small, 3 lines |
| H12 | ENTER with 32-bit operands on a 16-bit stack loses the upper half of ESP | DOS extenders | 386 and up | small |
| H13 | XLAT (interpreter only) and ENTER don't check every segment limit | 16-bit protected mode with small segments | 286 and up | small |
| H14 | Page faults: a wrong bit in the error code when the processor itself reads a descriptor or uses the ring 0 stack; CR2 up to 3 bytes too far; a missing accessed bit | the page fault handler of a system: a wrong hint, never a wrong page | 386 and up | small, about 10 lines |
| H15 | INT n in V86 mode with VME saves the wrong flags | DOS windows, if Windows 95/98 or EMM386 use VME: look at CR4 in a guest first | those with VME | small |
| H16 | Near jumps, gates, INT and IRETD out of the code segment, and instructions over 15 bytes, give no exception | debuggers, crash messages, copy protection | all | medium; a test at every jump may cost speed |
| H20 | FYL2X with a result too large for the register. **Confirmed on the chip:** 20 test cases, each in all four roundings, follow Intel's table ([PDF page 210](https://datasheets.chipdb.org/Intel/x86/Pentium/24143004.PDF#page=210)); 86Box always gives infinity. Overflow masked: infinity is right to nearest and when rounding away from zero, else it must be the largest finite number. Overflow not masked: the chip gives the true result with a smaller exponent, so infinity is always wrong | programs that set the rounding or the overflow error themselves and overflow in a logarithm: very rare | all with an x87, with Softfloat FPU on; without it 86Box gives infinity too, and this fix would not change that | small |
| H25 | Port 92h (address line 20 and soft reset) works in 86Box on this board, but the real one has no such port: it reads FFh, and a write does not switch address line 20 and gives no soft reset. 86Box adds the port with the chipset part PIIX3, so all its boards with that part have it. Before a change: look in Intel's book for the PIIX3, and check the older PIIX, which gets the port in the same way | nobody known: a program finds a port here that a real PC lacks. A program that relied on it would fail on the real board | none; about 47 boards with a PIIX3 | small |
| H26 | **IRETD in real mode can hang 86Box** when bit 17 (VM) is set in the flags it loads. The real chip goes on: in real mode it must not load VM, VIF and VIP. The clearest fault of this list | a program that leaves rubbish in the upper flags; none known | 386 and up | small, about two lines; read in the code, not tried |
| H27 | Recompiler: RDMSR of a register that does not exist raises exception 13 too late, with the address of a later instruction. It happens when the same code has run with a valid number before. WRMSR has the same lines, not tried | tools and systems that probe for registers | those with MSRs | small, two functions |

Measured on 30 December, to be decided: reading an I/O port, usual clocks on this board. Games wait on these ports.

| Port | Real PC | 86Box |
|---|---|---|
| 3DAh, screen | 77 | 7 |
| 61h, speaker and timer | 84 | 231 |
| 40h, timer | 140 | 231 |
| 201h, game port, no card there | 245 | 175 |

Left as they are:
- x87 with 53 instead of 64 bits, and no x87 pointers in the recompiler: chosen for speed, both have a setting.
- Last digits and flags of the softfloat x87, breakpoints in the debug registers: both settings are off by default, and hardly anybody would notice.
- RDTSC in a DOS window: this chip refuses it, 86Box allows it. Being exact would only break programs that work today.

### What the accuracy fixes cost in speed

How much faster (+) or slower (-) 86Box itself runs with each fix, with no speed limit. Up to about 1% is noise. Units: **frames** = frames of the game per real second; **time** = emulated seconds per real second.

| Fix | State | Program | Unit | M6 | 9950X3D | 3970X | Verdict |
|---|---|---|---|---|---|---|---|
| H1, H2: waits for an address, [#10730](https://github.com/86Box/86Box/pull/10730) | merged | Doom, Pentium MMX | frames | 0% | 0% | -1% | free |
| | | Quake, Pentium MMX | frames | 0% | 0% | 0% | free |
| | | DOS prompt, Pentium MMX | time | 0% | 0% | 0% | free |
| | | Keen 4, Pentium MMX | time | -4% | -4% | -4% | **expected:** Keen waits in a loop. A round now takes the right 6 clocks, not 8, so the emulated PC goes round more often. A Pentium II does not change |
| A9: stack limit of PUSHA and POPA, [#10577](https://github.com/86Box/86Box/pull/10577) | merged | DOS prompt, Pentium II | time | -6% | -4% | -5% | **a real loss, won back** by [#10729](https://github.com/86Box/86Box/pull/10729): now as fast as without the fix, on all three |
| A9: LOCK on the 386, [#10595](https://github.com/86Box/86Box/pull/10595) | merged | DOS and Doom, 386DX | time | +1% | 0% | not measured | free |
| Voodoo3 stays busy while it draws, [#10585](https://github.com/86Box/86Box/pull/10585) | merged | Quake III, Pentium II | time | 0% | -1% | -1% | free; only two runs each |
| H5, H17, H18: table, pairs, registers | in work | Doom, Pentium MMX | time | 0% | +1% | +1% | free |
| | | Quake, Pentium MMX | time | 0% | +1% | 0% | free |
| | | DOS prompt, Pentium MMX | time | +1% | +1% | 0% | free |
| | | Keen 4, Pentium MMX | time | +1% | -2% | -1% | a small loss on the 9950X3D, reason not known |
| H3: FDIV by precision | in work | Doom, Pentium MMX | time | 0% | -1% | +2% | free |
| | | Quake, Pentium MMX | time | -3.5% | -2.5% | -3.3% | **expected, to be decided:** divides take less guest time, so the emulated PC draws 68 frames/s, not 66, and the host has more to do in each emulated second |
| | | Quake, Pentium MMX | frames | -1% | +1% | 0% | free: each frame costs the host the same |
| | | DOS prompt, Pentium MMX | time | 0% | 0% | +1% | free |
| | | Keen 4, Pentium MMX | time | +1% | -1% | 0% | free |

**The other accuracy fixes** were not timed one by one. Those merged up to 30 December are in the comparison below, together with the speed work, so a small loss can hide behind a gain there.

**All changes together, 27 to 30 December:** 24 programs on the M6 and the 9950X3D, 13 on the 3970X, no limit. No program lost 3%. The DOS prompt was the only one that lost speed on all three; it is now 16 to 28% faster than on 27 December. Cinebench on the M6 seemed 2.4% down, but measured again, five runs each with H1 and H2 in, it is 0.5% (noise 1.7%): no difference seen.

**How it is tracked:** each fix that touches code used while a program runs is measured on all three PCs before it goes out, and gets its rows here. When H3 and H5 are merged, one more run compares everything with the master from before H1. A loss of 3% or more is decided on before the fix goes out. H6, H9, H10 and H16 need work while the program runs, so they are the ones that can cost speed.

## 4. Done

76 merged pull requests with our changes, newest first. Point = the number it had on this list.

| PR | Type | Point | What | Why | Result | Merged |
|---|---|---|---|---|---|---|
| [#10730](https://github.com/86Box/86Box/pull/10730) | Fix | H1, H2 | Timing: wait for the registers an address really uses | 16-bit addresses waited for the wrong registers, 32-bit ones not for a table index without a base, and some waits were paid twice | as the real Pentium MMX in every form of address asked. Doom, Quake and the DOS prompt keep their speed, Commander Keen 4 costs the host 4% more | 2026-12-30 |
| [#10729](https://github.com/86Box/86Box/pull/10729) | Speed | S43 | PUSHA with a 16-bit stack stores its frame at once | our own [#10577](https://github.com/86Box/86Box/pull/10577) had made the DOS prompt slower; its limit test stays | Pentium II, M6 / 9950X3D / 3970X, no limit: DOS prompt +6% / +4% / +5%, as fast again as before; Doom and Quake do not change | 2026-12-30 |
| [#10717](https://github.com/86Box/86Box/pull/10717) | Fix | A36 | Olivetti M240 and M19: "RT Clock Fail" in the self-test at some speeds | without the I/O wait states of these boards the self-test counts too few port reads | 105 starts: 6 failed before, none now | 2026-12-30 |
| [#10722](https://github.com/86Box/86Box/pull/10722) | Fix | A37 | IBM PC (both models), 3270 PC and Pravetz 16: empty screen with an 8088 at 7.16 MHz | they need the I/O wait states that only the IBM XT had | 96 starts: 8 hung before, none now | 2026-12-30 |
| [#10709](https://github.com/86Box/86Box/pull/10709) | Speed | S42 | Far jumps and interrupts in real mode without C calls | DOS and the BIOS use them all the time | Pentium II, M6 / 9950X3D / 3970X, no limit: DOS prompt +9% / +12% / +19%, QBasic +5% / +14% / +21%; together with S41 the prompt +17% / +20% / +32%. Games and Windows gain nothing | 2026-12-30 |
| [#10708](https://github.com/86Box/86Box/pull/10708) | Speed | S41 | Loading segment registers in real mode without a C call | the same | Pentium II, M6 / 9950X3D / 3970X, no limit: DOS prompt +8% / +8% / +13%, with EMM386 +5% / +4% / +10%. Games and Windows gain nothing | 2026-12-30 |
| [#10711](https://github.com/86Box/86Box/pull/10711) | Fix | – | IBM 5551: black screen at start ([#10710](https://github.com/86Box/86Box/issues/10710)) | new I/O wait states for all XT machines made its self-test count too few port reads | reproduced; it starts again | 2026-12-30 |
| [#10713](https://github.com/86Box/86Box/pull/10713) | Fix | – | The project's test `pc98_machine` did not compile | a variable was renamed, two lines of the test were missed | all tests pass again on three hosts | 2026-12-30 |
| [#10692](https://github.com/86Box/86Box/pull/10692) | Speed | S40 | 8088 to 386 with the exact timer chip: skip the timer event that no counter looks at | two events per timer clock, about 2.4 million a second | M6 / 9950X3D / 3970X, no limit: 386 Doom +9% / +9% / +10%, 386 DOS prompt with EMM386 +11% / +9% / +7%, 286 BASIC +14% / +9% / +12%; guest timing unchanged | 2026-12-30 |
| [#10691](https://github.com/86Box/86Box/pull/10691) | Fix | A31 | The clock counts the weekday like the real chips | the weekday worked out from the date was wrong on six days of seven, and one written by the guest was forgotten | error 109-02 of Compaq's diagnostics is gone, on three hosts | 2026-12-30 |
| [#10690](https://github.com/86Box/86Box/pull/10690) | Fix | A31 | The fail-safe timer of Compaq's 386 boards | the second timer chip was missing | errors 105-13 and 110-03 of Compaq's diagnostics are gone on the Deskpro 386 and the Portable III 386, on three hosts | 2026-12-30 |
| [#10689](https://github.com/86Box/86Box/pull/10689) | Fix | A9 | 386: POPAD with a 16-bit stack loads the upper half of ESP | a recorded 386EX does it, 86Box kept the old value | recorded cases: 2,207 of 2,500 wrong to 2, on three hosts. No program known that depends on it | 2026-12-30 |
| [#10518](https://github.com/86Box/86Box/pull/10518) | Speed | S34 | Writes to VGA memory in DOS games by compiled code | every write went through three C functions, 15 to 19% of the emulation thread in Doom | M6 / 9950X3D / 3970X, no limit: Doom +19% / +26% / +30%, Duke Nukem 3D +14% / +19% / +25%, Keen 4 story +5% / +6% / +18%; Quake and Windows games no change | 2026-12-30 |
| [#10670](https://github.com/86Box/86Box/pull/10670) | Fix | A28 | 15 to 32-bit colour: redraw wide lines when their right end changes | a row longer than 4096 bytes can touch three pages of video memory, but only two were checked | Windows 98 at 1600x1200 in 32 bits: 63 of 133 erased lines stayed visible at the right edge, now none; same drawing speed on three hosts, but a few microseconds more for a wide picture that changed in part | 2026-12-29 |
| [#10669](https://github.com/86Box/86Box/pull/10669) | Speed | S40 | 286 and 386: less work for each memory access | these run without the recompiler, so every access paid for a breakpoint test and a page table walk in C | M6 / 9950X3D / 3970X, no limit: 386 DOS prompt with EMM386 +46% / +31% / +28%, 386 Doom +16% / +9% / +3%; guest timing unchanged | 2026-12-29 |
| [#10663](https://github.com/86Box/86Box/pull/10663) | Fix | A27 | Voodoo3/Banshee: count the commands of the second command FIFO | the status register stayed busy for ever after some commands through it | busy for ever after 5 of 15 kinds of commands before, now none, on three hosts. No program known that does it | 2026-12-29 |
| [#10660](https://github.com/86Box/86Box/pull/10660) | Fix | A29 | Voodoo3/Banshee: wrap display addresses that run past the video memory | overlay, tiled desktop and cursor read past the end of a table or of the memory | reads past the end in 9 of 9 tested settings before, now in none; pictures inside the memory unchanged on three hosts. No program known that does it | 2026-12-29 |
| [#10595](https://github.com/86Box/86Box/pull/10595) | Fix | A9 | 386: refuse LOCK on forms with registers only | a real 386 stops with an invalid opcode, 86Box let several of them through | recorded cases with a LOCK: 3,586 wrong to 4; same speed | 2026-12-28 |
| [#10586](https://github.com/86Box/86Box/pull/10586) | Fix | – | 8514/A: draw the whole picture after a mode change | old text or the previous picture stayed on the screen until a program drew there | wrong pictures after a switch 16 of 16 to 0, on three hosts | 2026-12-28 |
| [#10585](https://github.com/86Box/86Box/pull/10585) | Fix | – | Voodoo3/Banshee: stay busy while triangles wait to be drawn | the card could say idle too early, so a program read old pixels | idle too early in more than half of 800 test rounds, now never, on three hosts; same speed | 2026-12-28 |
| [#10584](https://github.com/86Box/86Box/pull/10584) | Fix | A26 | Voodoo3/Banshee: screen filters at the edges of an overlay | line buffers too small for wide overlays; pixels left over from earlier lines | 20,000 random lines: 0 wrong. Quake III with the 2x2 filter, no limit: 0% on the M6, +5% on the 9950X3D, +9% on the 3970X | 2026-12-28 |
| [#10583](https://github.com/86Box/86Box/pull/10583) | Fix | A4 | DR7 bit 10 on the 386 and 486 | fixed at 1 only from the Pentium on, but 86Box did it on all | right on 48 processor types, compared with the makers' documents | 2026-12-28 |
| [#10582](https://github.com/86Box/86Box/pull/10582) | Fix | – | SiS 6306: 16-colour modes after a 256-colour mode | words and dwords went past the four planes | 9 of 31 orders of modes wrong before, now 0 | 2026-12-28 |
| [#10581](https://github.com/86Box/86Box/pull/10581) | Fix | A19 | Crash with an 8514/A or XGA next to some video cards | the card's reset lost the link to the 8514/A | 26 setups crashed on three hosts, now none | 2026-12-28 |
| [#10580](https://github.com/86Box/86Box/pull/10580) | Fix | A4 | 16-bit SHLD and SHRD by 17 to 31 on the 386 | a real 386 shifts the source in a second time | 7,274 of 1.34 million cases recorded on a real 386 are right now, none got worse | 2026-12-28 |
| [#10578](https://github.com/86Box/86Box/pull/10578) | Fix | A4 | IRET leaves FLAGS bit 15 clear | the bit is reserved and always 0, IRET loaded it from the stack | 8 of 8 cases wrong on 16 processor types, now 0 | 2026-12-28 |
| [#10577](https://github.com/86Box/86Box/pull/10577) | Fix | A9 | PUSHA and POPA test the stack limit | they wrote and read past the end of the stack segment, on every processor | 4,517 of 30,000 random cases wrong, now 0, on three hosts | 2026-12-28 |
| [#10575](https://github.com/86Box/86Box/pull/10575) | Fix | – | 286: exception 13, not 12, for the stack in real mode | recordings of a real 80286 have 13 in all 630 cases | now as recorded | 2026-12-28 |
| [#10553](https://github.com/86Box/86Box/pull/10553) | Fix | A23 | Voodoo3/Banshee: video shown without scaling | the colour key was tested on one pixel for the whole line, so the video covered other windows or went missing; with the filter on, a line got the colour of its first pixel | 260,000 random lines: 0 wrong | 2026-12-28 |
| [#10552](https://github.com/86Box/86Box/pull/10552) | Fix | A21, A22 | Voodoo recompilers: rarely used drawing modes, seven on ARM64 and pattern stipple on x86-64 | they drew other pixels than the interpreter | about 690 million random pixels on each host: 0 wrong (M6 together with A11). Quake III, Unreal and 3DMark2000 don't use these modes | 2026-12-28 |
| [#10551](https://github.com/86Box/86Box/pull/10551) | Fix | A11 | Voodoo on ARM64: round texture coordinates as on x86-64 | 4-19% of the textured pixels differed slightly | the broken text in Star Wars: Shadows of the Empire is right on the M6 | 2026-12-28 |
| [#10528](https://github.com/86Box/86Box/pull/10528) | Speed | S39 | Read the x87 tags and other small processor state with MOVZX (x86-64 only) | compiled code writes one tag byte and reads its neighbour; the load it used made the Ryzen restart its pipeline each time | 9950X3D, no limit: Cinebench +13%, Quake +11%, Half-Life +7%, Unreal +6%, Quake III and 3DMark2000 (low detail) +5%; Doom, 7-Zip, WinBench 0. ARM64 not affected | 2026-12-27 |
| [#10527](https://github.com/86Box/86Box/pull/10527) | Fix | A18 | WinBench 99 hangs in Windows 98 with an S3 ViRGE/DX | the loop that draws 2D polygons never ended when a line running to the left reached the left edge of the screen | reproduced and fixed on both hosts: WinBench finishes | 2026-12-27 |
| [#10510](https://github.com/86Box/86Box/pull/10510) | Speed | S35 | Voodoo3: writes to the command FIFO counted in batches | both threads waited for the same counter at every write; it costs most in programs that draw by themselves | Half-Life, frames with no limit, M6 / 9950X3D: +7% / +2.5%; the same frames at normal speed | 2026-12-27 |
| [#10504](https://github.com/86Box/86Box/pull/10504) | Speed | S32 | Voodoo render threads, second round | they limited Unreal on the 9950X3D even at normal speed | frames, M6 / 9950X3D: Unreal +2% / +16% at normal speed, +59% / +44% with no limit; Quake III +18% / +17% with no limit. Time per pixel -50% / -44% | 2026-12-27 |
| [#10467](https://github.com/86Box/86Box/pull/10467) | Speed | S17 | Voodoo render threads | in Unreal as busy as the emulation thread (90%) | frames flat out, M6 / 9950X3D: Voodoo 2 Quake III +32% / +24%, Unreal +37% / +25%; two linked Voodoo 2 +9% / +9%, +19% / +11%; Voodoo 1 +2% / +1%, +18% / +6%. No pixel differences on any of them | 2026-12-26 |
| [#10465](https://github.com/86Box/86Box/pull/10465) | Fix | A17 | macOS: the VM Manager hangs at start when its list holds exactly one machine | found on 26 December on our own Mac after moving machine folders | reproduced (official build 6 of 6 starts) and fixed | 2026-12-26 |
| [#10461](https://github.com/86Box/86Box/pull/10461) | Speed | S27 | Screen drawing with a gamma table on x86-64 | three table reads per pixel | its share of the emulation thread on the 9950X3D fell from 2.4 to 0.9% in Quake III and from 3.8 to 1.5% in Unreal | 2026-12-26 |
| [#10460](https://github.com/86Box/86Box/pull/10460) | Speed | S25 | 2D drawing on Voodoo3/Banshee by rows instead of pixels | 97-99% of the pixels in WinBench are plain copies and fills, but each goes through every test | WinBench +4% on the M6, +4.7% on the 9950X3D | 2026-12-26 |
| [#10459](https://github.com/86Box/86Box/pull/10459) | Speed | S23 | REP MOVSD to video memory: translate the address once a page | it was done for every 4 bytes, 1.4 million times a second in DOS Quake | DOS Quake +9% on the M6, +5% on the 9950X3D; nothing clear elsewhere | 2026-12-26 |
| [#10458](https://github.com/86Box/86Box/pull/10458) | Speed | S22 | Voodoo card: more fields that several threads write side by side | the threads kept slowing each other down | M6: 3DMark2000 processor test +16%, its games +2 to +8%; 9950X3D: +3% and +2 to +4%, Quake III +4%, Unreal +2% | 2026-12-26 |
| [#10424](https://github.com/86Box/86Box/pull/10424) | Fix | – | Two K5 tests of the project didn't link | a variable was missing since [#10252](https://github.com/86Box/86Box/pull/10252) | 13 of 13 tests pass again | 2026-12-25 |
| [#10423](https://github.com/86Box/86Box/pull/10423) | Speed | S18 | Memory accesses and flag writes inside compiled blocks | 40-50% of what the hottest blocks run | M6 / 9950X3D: Cinebench +10% / +8%, 7-Zip +1% / +7%, 3DMark2000 +5% / -1 to +6%, Half-Life +6% / no sure change, WinBench +3% / not measured, DOS games about the same | 2026-12-25 |
| [#10412](https://github.com/86Box/86Box/pull/10412) | Fix | A14 | Some ALi boards lose a waiting IRQ 13 | the ACPI timer shares IRQ 13 there and wiped another device's request every 2.3 s | ASUS P5A and Biostar M5ATA lost it 5 of 5 times, now never | 2026-12-25 |
| [#10401](https://github.com/86Box/86Box/pull/10401) | Fix | A12 | A pending FPU error froze the recompiler | such an instruction takes no time, so the loop never ended | hung in 25 of 25 test cases, now in none; no real program known that does it | 2026-12-25 |
| [#10400](https://github.com/86Box/86Box/pull/10400) | Speed | S19 | Jumps between compiled blocks | 16-33% of the emulation thread; each jump repeated checks that rarely fail | 7-Zip +13 to +18% on the M6, +16 to +27% on the 9950X3D; Doom, Cinebench, Quake and video faster on both | 2026-12-25 |
| [#10386](https://github.com/86Box/86Box/pull/10386) | Speed | S20 | Video playback on Voodoo3/Banshee: lines that did not change | 87% of the lines of a video are the same as at the last refresh, but were converted and scaled again | video +8% on the M6, +5% on the 9950X3D | 2026-12-25 |
| [#10318](https://github.com/86Box/86Box/pull/10318) | Fix | A1 | Drive noise: sound data used after it is freed on a hard reset, threads not stopped on exit | could crash | reproduced (very rare) and fixed; only hard disk sounds were affected | 2026-12-24 |
| [#10317](https://github.com/86Box/86Box/pull/10317) | Speed | S14 | Block jumps on ARM64: the short way in more blocks | any call to C in a block ruled it out, even one never taken | +2 to +6% on the M6 where the CPU is the limit | 2026-12-24 |
| [#10311](https://github.com/86Box/86Box/pull/10311) | Speed | S16 | Fewer returns to the main loop: programs that read the CPU's time stamp | Unreal reads it 0.8 million times a second | about 1% in Unreal on the M6, nothing on the 9950X3D | 2026-12-24 |
| [#10310](https://github.com/86Box/86Box/pull/10310) | Speed | S15 | Fewer returns to the main loop: jumps with many targets | an exit remembers only four targets, and returns have more | 0-2% | 2026-12-24 |
| [#10309](https://github.com/86Box/86Box/pull/10309) | Speed | S5 | Graphics card access from the CPU | 9-17% of the emulation thread in 3D programs, WinBench and Doom | 4-7% less processor time in 3D programs on the 9950X3D together with S15 and S16 | 2026-12-24 |
| [#10306](https://github.com/86Box/86Box/pull/10306) | Fix | A8 | Black pixels in scaled video on Voodoo3/Banshee | a pixel that falls exactly on a source pixel got weight 0; seen in Media Player | such a pixel now gets its full weight | 2026-12-24 |
| [#10304](https://github.com/86Box/86Box/pull/10304) | Speed | S12 | x87 in other rounding modes | 12% of the emulation thread in Quake and Half-Life's software renderer went to the interpreter | +5 to +8% there | 2026-12-24 |
| [#10303](https://github.com/86Box/86Box/pull/10303) | Speed | S6 | Jumps between compiled blocks on x86-64 | 16-27% of the emulation thread on the 9950X3D; one shared jump the CPU predicted wrongly | Cinebench and Quake III +7% | 2026-12-24 |
| [#10302](https://github.com/86Box/86Box/pull/10302) | Speed | S3 | Sound Blaster AWE32 synth when silent | 0.5-1% in programs that play no MIDI | 1-2% | 2026-12-24 |
| [#10301](https://github.com/86Box/86Box/pull/10301) | Speed | S13 | Video playback on Voodoo3/Banshee | 27% of the emulation thread drew the video pixel by pixel | +25 to +33% | 2026-12-24 |
| [#10300](https://github.com/86Box/86Box/pull/10300) | Speed | S1 | Screen drawing on Voodoo3/Banshee | 4-7% of the emulation thread in every Windows program, on both hosts; pixels were converted one by one | +4 to +8% in Windows programs | 2026-12-24 |
| [#10299](https://github.com/86Box/86Box/pull/10299) | Speed | S4 | VGA writes in DOS games | about 25% of the emulation thread in DOS Doom | Doom +9 to +14% | 2026-12-24 |
| [#10298](https://github.com/86Box/86Box/pull/10298) | Speed | S10 | Threads sharing cache lines in the Voodoo card | two counters next to each other slowed both threads | Half-Life +30%, 3DMark2000 +12% on the M6 | 2026-12-24 |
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
| [#10098](https://github.com/86Box/86Box/pull/10098) | Speed | – | Legacy x87: other rounding modes without the host's mode switch, and more of it compiled | Quake draws with rounding set to chop, and its x87 code ran in the interpreter | Quake timedemo +22% on an Apple M2. Two commits from our first branch, sent by another contributor | 2026-12-20 |
| [#10099](https://github.com/86Box/86Box/pull/10099) | Fix | – | macOS builds with link-time optimization: network threads and quitting | a function of the Rendition card named `poll` was called instead of the system's | 86Box hung for good when quitting, now it quits in 0.3 s. One commit from our first branch, sent by another contributor | 2026-12-20 |

## Dropped, and why

The full earlier log and all details are in the [version of 29 December](https://github.com/ioxam/86Box/blob/cd58c0494/WISHLIST.md).

| What | Why |
|---|---|
| S2, S21, S24: timers (cheaper insertion, fewer events) | exact, but the gain was too small |
| S26, S28, S29: more on jumps between blocks | 0-4% in most programs (more only in Cinebench, 7-Zip or Doom), for a large or risky change |
| S36: an empty instruction on ARM64 | too small |
| S8: self-modifying code and very large programs | costs 0.4 to 1.2% at most in games. In HTML pages and Explorer room for large programs did matter; master has it now, and still more brings nothing on x86-64 |
| S7, S37, S38: Voodoo thread priority, four threads by default, choosing the number of threads | no gain, or in one game only; the setting for four threads is there |
| Less bookkeeping of cycles and flags, a better choice of registers | 1-4%, with a risk to the guest's timing |
| S9, S11, A2, A5, A7, A15: need games, cards or old PCs we don't have, or nobody knows what a real CPU does | – |
| A24: two active ISA ports on one interrupt line, as COM1 and COM3 on IRQ 4 | they conflict on a real PC too, so there is no defined behaviour to copy. Programs written for sharing lose nothing, and none is known that needs it |
| A9: 32-bit returns past 64 KB on a 386 | they differ from a real 386, but no program is known that depends on it |
| A20: S3 cards, guest time and pictures differ from run to run | no fault of 86Box found: the wrong sums came from our own old DOS test. With the test repaired all memory sums are right, and times differ by at most 0.01% |
| A30: a RapidCAD with the recompiler stops with POST error 103 | the data for a true fix is missing |
| Two linked Voodoo 2 cards: lines from different frames with vsync off | reported on real cards too. `SET FX_GLIDE_SWAPINTERVAL=1` in the guest avoids it |
