# Plan: a sustained-100% test suite on a dedicated Mac mini M6

Goal: raise the highest emulated Pentium II clock that holds a flat 100%
speed with no audio dropouts, and make P6 timing more accurate, measured
by a repeatable Windows 98 suite on a dedicated Mac mini M6. An Apple M2
stays as the second, slower Apple host; CI checks every change on x86-64
and arm64. Reference point: a review of the M6 with an 86Box 6.0 build
extended to 800 MHz passed 600 MHz and failed 650 MHz on Cinebench 2000
with Winamp playing a WAV (pass = 100% throughout, no audible dropout).

## Branches (fork)

Every branch starts from upstream main (86Box/86Box master) and holds one
topic; names say what a change is about, never which host it is for.

| Branch | Content |
|---|---|
| `bench/tools` | `tools/perf`: the DOS suite, `verify.sh`, the legacy Windows 98 scripts, this plan; the CI workflow (x86-64 and arm64) |
| `perf/dispatch-slice` | Dispatch slice 5 µs to 50 µs (upstream PR candidate) |
| `perf/pgo` | PGO build option (upstream PR candidate) |
| `fpu/softfloat` | Faster softfloat x87: inline exception and status handling, branchless rounding and add/subtract, 128-bit multiply, compiled FXCH and arithmetic |
| `integration` | Upstream main with every topic merged: what gets built, benchmarked and checked in CI |

- New work starts a new topic branch from upstream main: `perf/...`
  (emulator speed), `fpu/...`, `accuracy/...` (emulated timing),
  `bench/...` (measuring).
- `integration` is rebuilt, not patched: rebase the topics on the new main,
  merge them into a fresh `integration`, push. CI runs on every push to it.
- A topic is ready for an upstream pull request when `integration` passes
  CI on both hosts and the guest checks show no difference (results, end
  state, guest benchmark scores), unless the change is meant to make one.
  Code for one host only stays guarded so other hosts keep their path.
- Upstream already has the x87 rounding commits (#10098) and the
  Rendition `poll` rename (#10099). The old branches are kept as tags:
  `archive/apple-silicon-perf`, `archive/softfloat-recompiler`,
  `archive/all-on-main`, `archive/fix-net-null`.

## What carries over

- Still valid: the DOS suite (`dosbench.py`, fast and deterministic, guest
  end-state hashes), `verify.sh`, `abtest.sh`, `sampleself.py`,
  `jitdump.py`, the PGO training scripts.
- Legacy: `win98/`. It drives the first snapshot (S3 ViRGE + Voodoo 2,
  64 MB, AIDA64) with keypresses from the host, which proved fragile
  (3DMark 99 stalled; per-boot speed was bimodal). Reuse its pattern (boot
  an APFS clone of a snapshot, hold the VM, step emulated time over the
  automation socket) and drop the rest.

## The new suite, in order

1. **Counters in 86Box** (`bench/run-stats`): audio underruns at the
   output, with timestamps; lowest speed and emulation-thread lateness
   per 10 ms window; exposed through the automation socket and a log.
   First check which thread runs the AWE64's synthesis.
2. **Golden image**: the new VM on the M6, finished and never booted
   directly again; record its hash. Each run boots an APFS clone.
3. **Guest runner**: AutoIt 3.2.12.1 (last 9x release) in a StartUp script
   reads `job.txt` from a small FAT jobs disk, runs that test, writes
   scores and timestamps to a results disk and shuts down; the host reads
   it with mtools. GUI-only tests are driven inside the guest.
4. **Audio check**: a generated 16-bit 44.1 kHz test signal (plus an MP3
   and a MIDI file); 86Box's output captured through a loopback device
   (BlackHole) and compared with the source to find gaps, including gaps
   that start inside the guest.
5. **Clock ladder** (`bench/deschutes-ladder`, local, not for upstream):
   Pentium II entries at 100 MHz x 5.0 to 8.0 (500-800 MHz), memory and
   cache cycles scaled to keep latencies. N runs per step, builds
   alternating; report best and worst, not only medians.
6. **Host record**: `powermetrics` core clocks per run (throttling), macOS
   version, build commit, image hash.
7. **Baseline**: upstream main and `integration` on the M6 and the M2:
   highest passing clock and headroom at it. Then optimize (`perf/...`,
   `fpu/...`) and fix timing (`accuracy/p6-cache-timing`).

A run passes with 0 underruns, 0 gaps in the recording and a lowest speed
of 100% over the whole test.

## Emulated machine

ASUS P3B-F (`p3bf`: 66-150 MHz bus, multiplier up to 8.0, 1 GB, AGP + ISA,
nothing on board), Pentium II Deschutes 450 (fastest Slot 1 CPU in 86Box;
no Pentium III, SSE is not emulated), 256 MB, Voodoo3 3000 AGP 16 MB
(`voodoo3_3k_agp`, 2 render threads, recompiler on), AWE64 Gold
(`sbawe64_gold`, 4 MB, `nuked` OPL), NE2000 PCI (networking off for runs),
IDE fixed VHD, FAT32. ACPI is decided at install and never changed. Fixed
in every config: renderer, host clock sync off, Voodoo render threads, FM
driver.

## Guest software

Windows 98 SE (Windows Logon, blank password, auto logon), Voodoo3 driver
1.07.00, DirectX 7.0a, built-in AWE64 and RTL8029 drivers; AutoIt
3.2.12.1. Tests: Cinebench 2000; Winamp 2.76 with the generated test audio;
3DMark 2000; Unreal (patch 2.26, Glide, flyby `timedemo 1`); Quake II 3.20
(`timedemo 1`, demo1); Half-Life (OpenGL, 16-bit, a recorded demo); AIDA64;
Prime95 (benchmark for timing, torture test for x87 correctness); WinBench
99; Sandra 2000/2001; WCPUID; in MS-DOS mode Speedsys, Cachechk and the DOS
suite. Nothing that runs in the background (antivirus, tray tools).

## Open questions

- Which thread runs the AWE64's EMU8000 synthesis (updated from the sound
  buffer fill): if it is the CPU thread, it competes with the CPU.
- Why the old snapshot's AIDA64 speed landed at about 11.0 s or 12.2 s per
  20 s window per boot, whatever the build; check the new image for the
  same split before comparing builds with it.
- Cinebench 2000 on the emulated PII 450 scores about 61% above period
  results for a real one: P6 memory and cache timing is too fast.
- Whether a headless mini changes underruns or lowest speed; compare with
  a dummy display plug or a virtual display once the counters exist.
