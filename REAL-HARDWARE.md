# DRAFT: measuring a real PC to check 86Box

**Goal:** run the same tests on a real PC and on 86Box set up as the same PC, find where they differ, and fix 86Box where the difference is real and
matters. Until now we could only compare new 86Box code with old 86Box code.

Status, 27 December 2026: the PC is being set up. Nothing has been measured yet.

## The machine

| Part | What it is | In 86Box | Still to check |
|---|---|---|---|
| Board | ASUS P/I-P55T2P4, revision 3, Intel 430HX, 4 PCI and 3 ISA slots, AT power | `p55t2p4` | digit after "3." |
| BIOS | Award, ASUS 0207-2 (the last official one) | 0207 J.2, a patched 0207-2. Later a copy of the real board's BIOS; the board itself is not flashed | |
| Processor 1 | Pentium MMX 233, SL27S | the same, 543h | |
| Processor 2 | Pentium 200, SY045 | the same, 52Ch | |
| Second level cache | 512 KB | | |
| Memory | 32 MB | 32 MB | FPM or EDO, speed |
| 2D card | S3 ViRGE/DX, PCI | S3 ViRGE/DX, PCI | maker, BIOS version, memory |
| 3D card 1 | Voodoo 1, PCI | 3Dfx Voodoo Graphics | maker, memory |
| 3D card 2 | Voodoo 2, PCI | 3Dfx Voodoo 2 | maker, memory |
| Sound | Sound Blaster AWE64 Gold, ISA | the same | |
| Network | Intel PRO/100, PCI, with PXE | the same with 82557 or 82558; we have no boot ROM of it | chip |
| Disk | 16 GB industrial flash module | an image of it | model, contents |

Slots used: 3 of 4 PCI (ViRGE, Voodoo, network), 1 of 3 ISA (sound).

### The two processors

From Intel's Pentium Specification Update, order number 242480-041, January 1999. 86Box has the same chip versions.

| Processor | Marking | Version (CPUID) | Stepping | Bus and ratio | Core voltage |
|---|---|---|---|---|---|
| Pentium MMX 233 | SL27S | 543h | xB1 | 66 MHz x 3.5 | 2.7 to 2.9 V |
| Pentium 200 | SY045 | 52Ch | cC0 | 66 MHz x 3.0 | VRE, the higher of the two standard ranges |

Jumpers, from pages 9 and 10 of the board's manual 3.11. It is for revision 3.1; on another revision compare with the print on the board first.
A wrong voltage can destroy the processor. Always with the power off.

| Processor | JP8 | JP9 | JP10 | JP11 | JP12 | Voltage |
|---|---|---|---|---|---|---|
| Pentium MMX 233 | 2-3 | 1-2 | 2-3 | 1-2 | **1-2** | JP20 on 5-6 (2.8 V, default) |
| Pentium 200 | 2-3 | 1-2 | 2-3 | 1-2 | **2-3** | JP17 on 2-3 (VRE, 3.5 V; not the default) |

For a swap only JP12 changes: JP17 and JP20 can both stay set, the board uses the one that fits the processor.

### Remote control

| Part | What it does |
|---|---|
| Geekworm KVM-A8 with a Raspberry Pi 4, PiKVM | picture, keys, mouse, reset |
| VGA to HDMI adapter | turns the PC's picture into something the KVM can read |
| HIDman | turns the KVM's USB keyboard and mouse into the connectors of the board |

## How it is controlled

    Mac ---- network ---- KVM (Raspberry Pi) --- VGA to HDMI: picture
     |                                      |--- HIDman: keyboard and mouse
     |                                      '--- reset lead
     '------ network ---- Intel PRO/100 in the PC: tests in, results out

- **Network** carries the tests and results. **KVM** is for looking, typing and pressing reset when a test hangs.
- **PXE** starts a rescue system when the flash disk does not boot, and can start small test programs that run without DOS.
- The KVM picture is never used as a measurement: it goes through a converter and is compressed. Exact pixels are read from the card's memory by the test.
- The board has no soft power switch, so the KVM can reset it but not switch it off and on. A network power socket would close that gap.

## How one test runs

1. The PC starts DOS from flash, loads the network driver, fetches the next job and restarts.
2. It starts again **without** network driver, memory manager or cache program, runs the test and writes the result to flash.
3. It restarts, sends the result, and asks for the next job.
4. No answer in time: the Mac saves a screenshot, presses reset and marks the job as failed.
5. The same disk and job then run in 86Box. A script puts both results side by side.

## When a result counts

- Ten runs on the real PC agree. We note the spread, processor temperature is left to settle first, and BIOS settings are fixed and written down.
- A planted error is found by the comparison.
- One difference is one small test that shows it. Only then do we change 86Box, one fix at a time.
- What holds for one processor or card is not claimed for others.

## What we measure, in this order

| | Test | Compares | Why |
|---|---|---|---|
| 1 | Machine record | chip and card versions, BIOS settings, memory and cache timing registers | both sides must be the same PC |
| 2 | Doom, Quake, a memory speed test | real fps, MB/s | shows at once where 86Box is far off, so we start with the largest error |
| 3 | Processor results | every register, flag and FPU bit after millions of random instructions, also undefined flags, NaNs, sine and logarithm | wrong results can break programs; answers open questions about the CPU |
| 4 | Processor timing | cycles for each instruction, pairs, branches, first and second level cache, memory | 86Box uses tables made from manuals |
| 5 | Voodoo 1, then Voodoo 2 | the same triangles, every pixel read back | tells which texture rounding is right, dithering, blending, fog |
| 6 | Bus and cards | time per write and read of ViRGE memory, port access, timer, disk | 86Box uses fixed figures per card |
| 7 | ViRGE/DX | 2D copies and fills, 3D triangles, pixels and time | |
| 8 | AWE64 Gold | sample rates, DMA and interrupt times, wave table registers | through registers; sound is not recorded |

Tests 3 and 4 run on the Pentium MMX 233 first and then on the Pentium 200.

## Steps

1. **Check the setup by hand:** picture in the BIOS, in DOS text, in 320x200, in 640x480 and from the Voodoo; keys in the BIOS; reset; PXE; does the BIOS see the flash disk.
2. **Back up the flash disk**, then set it up: a small DOS partition of up to 2 GB for the tests; the rest stays free for Windows 98 later.
3. **Set up 86Box as its twin** and boot the same disk in it.
4. **Make the job loop work** in 86Box first, then on the real PC, with one trivial test, ten times without help.
5. **Tests 1 and 2.** Look at the result together and decide what comes next.

## Known risks

| Risk | What we do |
|---|---|
| The KVM's chip or the converter may not show DOS text (720x400 at 70 Hz) | check first; the loop does not need a picture, only fault finding does |
| The BIOS may not see all 16 GB. Version 0207-2 is reported to go up to 32 GB | check; the DOS partition stays inside the first 2 GB anyway |
| The BIOS has no network entry in its start order | the card's own setup usually offers to take over the start; otherwise iPXE from floppy or flash |
| A PXE server can disturb the home network | it only answers this PC's network card, and the router keeps giving out addresses |
| Changing the processor | power off, jumpers as in the table above |

## Still to find out

The digit after "revision 3." on the board and what is on the flash disk now. The makers of the cards are printed on them; the rest of the last column test 1
reads by itself.
