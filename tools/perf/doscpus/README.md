# doscpus: does DOS still run the same on every CPU?

The Windows 98 suite only uses a Pentium II. This check starts DOS on 23 CPUs, one of every group 86Box has, from a 386DX with a 387 to a C3,
each on a board of its time, with two or more builds, and compares everything the guest shows. Use it for changes to the
recompiler, the x87, interrupts and timing. It finds differences between builds; it is not a speed test.

## Needed

- `../hosts/config.sh`, the golden Windows 98 image of `../win98suite` (it has the DOS games), the 86Box ROM set.
- `clang` that can make i386 code (Apple's can) and mtools, on the Mac.
- Linux: the golden image there; `../hosts/win98-linux-disk.py` sends it once.

## Running it

    ../hosts/heavy.sh mac ./make-disks.py                 # once; the disks share their space with the golden image
    ../hosts/heavy.sh linux ./make-disks.py --send        # once, for the Linux host
    ../hosts/heavy.sh linux ./dos-cpus.py linux old new
    ../hosts/heavy.sh mac ./dos-cpus.py mac --mode softfloat --cpus i386dx,pentium_p55c,k6_2 old new

`old` is the reference. Six machines run at a time (`--parallel`). Two builds on all CPUs take about
2 minutes on the Linux host with `--parallel 12`, about 4 on the Mac.

## What happens in each run

The guest is stepped in fixed amounts of emulated time from a fixed start, so two builds that emulate the same give the same
output and end at the same emulated millisecond.

1. `x87-errors.S`, a small DOS program controlled over COM1, raises an x87 error and lets IRQ 13 handle it: in fresh code and
   in code already compiled, at x87 and MMX instructions, right after STI.
2. Doom's and Quake's timed demos (no Quake on the 386), then their results on the screen.
3. The harder x87 errors: the interrupt masked, opened late or not cleared by its handler. The CPU has to wait there and still
   take the timer's interrupts. The last one has all interrupts off; it must end by a write to port F0h, and a hard reset must get the machine out of it.

## What it prints

    OK   cx5x86             atc1762     133 MHz  x87 errors 12 + 25 masked; Doom 6481 tics, Quake 8.4 fps; ended at 356918 ms; took [41.1, 39.9] s
    OK   i386dx             acc386       33 MHz  x87 errors 12 + 25 masked; Doom 13083 tics, Quake None fps; ended at 409416 ms; took [50.6, 50.9] s
    OK   pentium_p55c       p55t2p4     233 MHz  x87 errors 18 + 43 masked; Doom 734 tics, Quake 60.8 fps; ended at 64714 ms; took [27.6, 27.6] s
    default: 3 CPUs, 0 to look at, 51 s

- `OK`: every build got to the end, answered every case, and showed the same: answers, emulated times, screen.
- `LOOK`: what is wrong follows at the end of the line. Files of that run: `$PERF_RUNS/doscpus/<machine>-<time>/<cpu>-<build>/`
  (`result.json`, `end.png`, `86box.log`).
- `x87 errors 18 + 43 masked`: the number of cases. `Doom 734 tics`: the demo's time in guest time (35 tics = 1 s, fewer is
  faster), a property of the emulated CPU, not of the host.
- `took`: real seconds; the machines run side by side, so don't compare builds by it.
- The guest's numbers were the same on both computers for the CPUs we ran on both, so a difference between the two is worth a look too.

A change that is meant to alter the guest's timing gives `LOOK` everywhere with only `end_ms` and the scores different; then
read the differences instead. `other end_ms` alone, on a change that should not alter it, is a real finding.

A new CPU or board is one line in `CPUS`. If its BIOS wants its setup first, `SETUP` has the keys.
