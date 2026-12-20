# Host performance benchmarks (macOS)

Tools for measuring how fast the host runs 86Box: wall time for a fixed
amount of emulated time, with 86Box held and unpaced through the automation
socket. Guest benchmark scores are no use for this: they time themselves with
the emulated clock, so they read the same whatever the host's speed.

Every run starts from the same machine state (template config, no saved
CMOS/RTC/flash, fresh disk copy, fixed `--automation-seed`), so the guest's
timeline repeats exactly. Each result carries a check that the guest did the
same work: the iteration counter of the synthetic guest, or a hash of all
16 MB of guest RAM plus the CPU and FPU registers for the DOS tests. A
timing comparison only counts if that check matches.

86Box runs under Qt's offscreen platform, so no window opens. Set
`BENCH_SHOW=1` to see it (that changes the timing: compare like with like).

## Setup

1. Build 86Box with `-D AUTOMATION=ON` (and `-D CMAKE_BUILD_TYPE=Optimized`
   for the fastest build).
2. ROMs: clone https://github.com/86Box/roms into `roms/` here, or point
   `BENCH_ROMS` at it. The VMs use `machines/p55t2p4`, `machines/ibmat`,
   `machines/se440bx2`, `machines/cubx`, `video/vga` and `video/cirruslogic`.
3. `./build-images.sh` assembles the boot-sector guests (`boot.S`,
   `fputest.S`) into floppy images.
4. For the DOS suite, download FreeDOS 1.4 (`FD14-LiteUSB.zip`,
   https://www.freedos.org/download/) and Phil's DOS Benchmark Pack 1.6
   (`dosbench_v1.6.zip`, https://philscomputerlab.com/dos-benchmark-pack.html),
   then `./make-dos-disk.sh FD14-LiteUSB.zip dosbench_v1.6.zip` (macOS, or Linux with
   mtools). Neither is redistributed here. Guest state hashes compare runs on the same disk image
   only.

## Tools

| Tool | What it does |
|---|---|
| `bench.py <86Box> vm/<vm>` | Synthetic guest (`boot.S`, 16-bit integer/memory/call mix): times `step` of N emulated ms. VMs: `p200_dyn` (Pentium 200, recompiler), `p200_int` (same, interpreter), `mmx233_dyn` (Pentium MMX 233, recompiler), `at286` (IBM AT, 8 MHz). |
| `dosbench.py <86Box> <test>` | One DOS test: doom, quake, pcpbench, 3dbench, chrisb, qloop (Quake's demos in a loop, for fast CPUs). VMs with `BENCH_DOS_VM`: `dos_p200` (default, Pentium 200, ISA VGA), `dos_mmx233`, `dos_p2_300` and `dos_p2_450` (Intel SE440BX-2), `dos_cel533` and `dos_c3_733` (ASUS CUBX); the last four with a Cirrus Logic GD5436 PCI. `dos_p200_sf` is `dos_p200` with the softfloat FPU. |
| `duration.py <86Box> <test>` | How long a test keeps rendering on a VM: the window must not run past it. |
| `dossuite.sh <86Box> <out.jsonl> [runs]` | All five DOS tests. |
| `compare.py <a.jsonl> <b.jsonl>` | Speedup per test, and whether the guest did the same work. |
| `abtest.sh <A 86Box> <B 86Box> <outdir> [runs]` | Interleaved A/B (A B A B) over DOS tests on the Pentium 200, Pentium II 450 and Celeron 533 VMs and the synthetic guest, so steady background load cancels out. |
| `nettest.py <86Box> <none\|slirp>` | NE2000 PCI on a network backend: the network thread's load while the VM is held, and how long 86Box takes to quit. |
| `verify.sh <base 86Box> <new 86Box> [runs]` | What a host-side change must not change, on two builds: fputest results, synthetic guest work, Chris's benchmark score and finish time. Fails if any differs; prints both builds' speed. |
| `guestscore.py <86Box> <test>` | Runs a DOS test to its end and prints the score the guest reports (timed by the emulated clock). |
| `fputest.py <86Box>` | x87 differential test (`fputest.S`): 48,000 iterations of FPU arithmetic under all 8 RC/PC combinations; a hash of the stored results, independent of timing. |
| `dosprofile.py <86Box> <test> <out.txt>` | macOS `sample` of the process during a DOS test. |
| `sampleself.py <sample.txt> <thread>` | Self time per function for one thread of a `sample` report (`main_thread` is the emulation thread). JIT code shows as `[JIT code]`. |
| `jitdump.py <86Box> <test> <dir>` | Samples a test, then disassembles the hottest JIT addresses in the live process with lldb. |
| `pgo-train.sh`, `pgo-train-dos.sh` | Train a PGO profile with an instrumented build (`-D PGO=GENERATE`); the DOS one holds Doom and Quake out. Build with `-D PGO=<file.profdata>`. |
| `tests/test_add_rc.c` | Checks `x87_add_rc()` against the host's directed addition (build lines below). |

`tests/test_add_rc.c` builds with:

```
clang -O3 -ffp-contract=fast -frounding-math -c tests/ref_add.c -o ref_add.o
clang -O3 -ffp-contract=fast -I ../../src/cpu tests/test_add_rc.c ref_add.o -o test_add_rc
./test_add_rc 200000000
```

## Other hosts: CI

`.github/workflows/perf_verify.yml` builds the branch and the upstream commit
it starts from on GitHub's x86-64 and arm64 Ubuntu runners and runs
`verify.sh` on both, so a change made and measured on Apple Silicon is also
checked on Intel/AMD. `make-dos-disk.sh` uses mtools on Linux.

## Results on an Apple M2 (December 2026)

Wall time for 20 emulated seconds (DOS) or 5 (synthetic), median of 5 runs,
86Box Optimized build with a window shown. Run-to-run noise is about ±1.5%.

FPU changes in this branch (`x87_add_rc`, `codegen_fpu_rc_any`):

| Test | Before | After | Faster | Guest |
|---|---|---|---|---|
| Quake timedemo | 1.989 s | 1.626 s | +22% | x87 results identical (fputest); timing model differs |
| Doom timedemo | 1.013 s | 1.001 s | noise | identical state |
| PC Player Benchmark | 1.155 s | 1.138 s | noise | identical state |
| 3DBench | 0.943 s | 0.941 s | noise | identical state |
| Chris's 3D Benchmark | 0.821 s | 0.825 s | noise | identical state |

Dispatch slice of 50us instead of 5us (`386_dynarec.c`), on top of the FPU
changes, measured headless:

| Test | Before | After | Faster | Guest |
|---|---|---|---|---|
| Doom timedemo | 0.965 s | 0.911 s | +5.9% | identical state |
| Quake timedemo | 1.528 s | 1.451 s | +5.3% | identical state |
| PC Player Benchmark | 1.062 s | 1.036 s | +2.5% | identical state |
| 3DBench | 0.867 s | 0.844 s | +2.7% | identical state |
| Chris's 3D Benchmark | 0.755 s | 0.741 s | +1.9% | same score, same finish time |

All three CPU-side changes together (FPU changes and the 50us slice) against
upstream, on the fastest Pentium the board takes (Pentium MMX 233), headless:

| Test | Upstream | This branch | Faster |
|---|---|---|---|
| Quake timedemo | 1.882 s | 1.482 s | +27% |
| Doom timedemo | 0.985 s | 0.935 s | +5% |
| PC Player Benchmark | 1.102 s | 1.067 s | +3% |
| 3DBench | 0.864 s | 0.856 s | noise |
| Chris's 3D Benchmark | 0.758 s | 0.750 s | noise |

Chris's benchmark reports the same score at the same emulated millisecond.
On this CPU's timing model the 50us slice moves where a quantum ends by up to
a block: after 30 s of Doom the guest state differs in 3 bytes of RAM and the
time stamp counter by 460 cycles (2 us), with no drift. The DOS benchmarks
here are largely bound by the emulated ISA VGA's wait states, so a faster
guest CPU gives them more host work per emulated second but few more frames.

PGO (before the FPU changes), profile trained on PC Player, 3DBench, Chris's
benchmark and the synthetic guest; Doom and Quake held out:

| Test | Gain |
|---|---|
| Doom (held out) | +8.2% |
| Quake (held out) | +3.2% |
| PC Player / 3DBench / Chris's (trained) | +6% / +12% / +11% |
| Synthetic: recompiler / interpreter / 286 | +8% / +25% / +49% |

## Toward saturating the host (December 2026, this branch)

Speed is emulated time over wall time, unpaced, on the M2: 1.0x is real
time. A Pentium II class CPU with a PCI card is the first load that comes
close: the guest stops waiting on ISA video and computes all the time.

| VM | Quake demo loop | PC Player | synthetic |
|---|---|---|---|
| Pentium 200, ISA VGA | 14.1x | 19.2x | 6.9x |
| Pentium MMX 233, ISA VGA | 13.7x | 18.6x | 6.3x |
| Pentium II 300, Cirrus GD5436 PCI | 3.7x | 4.8x | 2.7x |
| Pentium II 450, Cirrus GD5436 PCI | 3.3x | 4.1x | 1.85x |
| Celeron 533 (ASUS CUBX), Cirrus GD5436 PCI | 3.1x | 3.8x | 2.5x |
| VIA C3 733 (ASUS CUBX), Cirrus GD5436 PCI | 3.5x | 4.3x | 3.1x |

No VM falls below real time on the M2. At the Pentium II 450 JIT code is
74-82% of the emulation thread: the block link routine is 32-39% of it and
the memory access stubs 28-29%, the guest's own code the rest.

Two things these VMs work around:

- The Award BIOS of the ASUS CUBX and P3B-F runs a disk in CHS (NORMAL)
  mode when it has 1024 cylinders or fewer, or when its partition table has
  a CHS layout that fits, and its INT 13h extended read then fills the task
  file with an LBA but leaves the LBA bit clear: the drive, as the ATA
  standard says, reads that as CHS, a different sector. FreeDOS reads through
  INT 13h extensions and does not boot. 86Box does what the standard says
  here. A VM that declares a bigger disk than the image gets a sparse copy of
  that size with its partition's CHS end marked past CHS addressing
  (dosbench.py), which puts the BIOS in LBA mode.
- 86Box's S3 Trio64 runs its accelerator on a host thread, which makes
  runs with it differ by host timing; the Cirrus Logic GD5436 does not.

## Where the time goes (Quake, after the FPU changes)

About 57% of the emulation thread is JIT code, and of that about 28% is the
block link routine (run on every block-to-block jump) and about 22% the
shared memory access stubs, whose hottest instruction is the `readlookup2`
lookup. VGA byte writes (`svga_write_common`) are next at about 11%, then
REP MOVS helpers, the dispatch loop and the timers.

## Windows 98 (December 2026)

*Legacy:* these scripts drive the first Windows 98 snapshot (S3 ViRGE +
Voodoo 2, 64 MB) with keypresses from the host. The suite for the new
image is being built from scratch; see `PLAN.md`.

`win98/` drives a Windows 98 SE install through the automation socket.
Every run boots a fresh copy of a snapshot, so runs start from the same
disk and NVRAM. The disk, NVRAM and ROMs are not in the repository: put
`snap.VHD` and `nvr.snap` in `$BENCH_WIN98` (default `win98/data`) and point
`$BENCH_WIN98_ROMS` at the ROM set. `86box.cfg.template` is the snapshot's
machine: ASUS P3B-F, Pentium II 450, 64 MB, S3 ViRGE/GX + Voodoo 2,
AWE64 Gold, NE2000 PCI.

| Tool | What it does |
|---|---|
| `winbench.py <86Box> [--runs N] [--window-ms N]` | Boots, starts AIDA64's System Stability Test, then times N windows of emulated time, unpaced. |
| `compare-builds.sh <out.jsonl> name=<86Box> ...` | Quake on the Pentium 200 (x87 and softfloat) and the AIDA64 test for several builds, two passes in opposite order; `compare-summary.py` prints the table. |
| `p95run.py <86Box> <tag> [--softfloat]` | Prime95's torture test (Small FFTs): times windows of emulated time. `p95prof.sh` profiles it with Instruments' Discarded Sampling and `sample`; `pmisym.py` groups the samples by function and instruction. |
| `run3d.py <86Box> <tag>` | One 3DMark 99 run to its score screen. It stalls at "Processing textures" before Game 2 when started from the snapshot; cause not found. |
| `start.sh`, `ctl.py` | Start a VM folder (`$BENCH_WIN98_VM`) with its window and drive it by hand: screenshots, keys, speed. |
| `record.py`, `analyze.py` | While someone uses the VM: speed every 3 s and a `sample` profile every 30 s, then per-chunk speed and thread loads. |

### Builds before and after the upstream merge (Apple M2)

Upstream merged the two x87 commits and the rendition `poll` rename
(86Box/86Box#10098 and #10099). Compared on 20 December 2026:
*before* is upstream `cd7e3f5d0` (plus the `poll` rename, which the LTO
build needs for networking), *main* is upstream `4e40cf3d0`, *all* is main
plus the 50 µs slice and the two softfloat commits, *PGO* is *all* trained
with `pgo-train-dos.sh` (Quake held out). Optimized builds with LTO; median
of two passes of three runs, 20 s of emulated time each.

| Test | before | main | all | all + PGO |
|---|---|---|---|---|
| Quake, Pentium 200, x87 | 10.38× | 12.61× (+21.5%) | 13.43× (+29.3%) | 14.28× (+37.5%) |
| Quake, Pentium 200, softfloat | 7.60× | 7.56× (−0.5%) | 8.14× (+7.2%) | 8.09× (+6.6%) |
| AIDA64 stability test, Windows 98, Pentium II 450 | 1.74× | 1.62× | 1.73× | 1.65× |

Quake's end state differs between *before* and the rest (x87 ops that used
to fall back to the interpreter are compiled, so cycle timing changes) and
is identical from *main* on; under softfloat it is identical in all four.
The AIDA64 numbers do not separate the builds: each boot lands at about
11.0 s or about 12.2 s per window whatever the build, so two boots per
build cannot rank them.
