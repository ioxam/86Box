# Next: a sustained-100% test bench (Mac mini M6)

Goal: raise the highest emulated Pentium II clock that holds a flat 100%
speed with no audio dropouts, and make P6 timing more accurate, measured
with a repeatable Windows 98 bench on a dedicated Mac mini M6 (the M2 stays
as the second, slower host). Reference point: a review of the M6 with an
86Box 6.0 build extended to 800 MHz passed 600 MHz and failed 650 MHz on
Cinebench 2000 with Winamp playing a WAV (pass = 100% throughout and no
audible dropout).

## Pass condition, measured instead of heard

- Audio underruns: count every time 86Box's output buffer runs dry, with
  the time it happened (to add in the sound output code).
- Worst-case speed: lowest speed and emulation-thread lateness per 10 ms
  window, not the averaged percentage (to add).
- Recording: capture 86Box's output through a loopback device (BlackHole)
  while Winamp plays a generated test signal; compare with the source to
  find gaps, including ones that start inside the guest.
- Host: `powermetrics` core clocks during the run, to catch throttling.

A run passes with 0 underruns, 0 gaps and a worst speed of 100%.

## Bench design

- One golden Windows 98 image, never booted directly: each run boots an
  APFS clone (as `win98/winbench.py` does). Record the image hash.
- A small FAT jobs disk (host writes `job.txt`) and a results disk (guest
  writes scores, then shuts down; host reads it with mtools). A StartUp
  script with AutoIt 3.2.12.1 (last 9x release) runs the job, so GUI-only
  tests are driven from inside the guest, not with host keypresses.
- Clock ladder: Deschutes table entries at 100 MHz x 5.0 to 8.0
  (500-800 MHz), memory and cache cycles scaled to keep latencies; N runs
  per step, builds alternating; report best and worst, not only medians.
- Fixed settings in every config: renderer, host clock sync off, Voodoo
  render threads, FM driver.

## Emulated machine

ASUS P3B-F (`p3bf`: 66-150 MHz bus, multiplier up to 8.0, 1 GB, AGP + ISA,
nothing on board), Pentium II Deschutes 450 (fastest Slot 1 CPU in 86Box;
no Pentium III, SSE is not emulated), 256 MB, Voodoo3 3000 AGP 16 MB
(`voodoo3_3k_agp`, 2 render threads, recompiler on), AWE64 Gold
(`sbawe64_gold`, 4 MB, `nuked` OPL), NE2000 PCI (networking off for runs),
IDE fixed VHD, FAT32. ACPI decided at install and never changed.

## Guest software

Windows 98 SE, Voodoo3 driver 1.07.00, DirectX 7.0a, built-in AWE64 and
RTL8029 drivers; AutoIt 3.2.12.1; Cinebench 2000; Winamp 2.76 with a
generated WAV test signal, an MP3 and a MIDI file; 3DMark 2000; Unreal
(patch 2.26, Glide, flyby timedemo); Quake II 3.20 (`timedemo 1`, demo1);
Half-Life (OpenGL, 16-bit, recorded demo); AIDA64; Prime95 (benchmark and
torture); WinBench 99; Sandra 2000/2001; WCPUID; Speedsys and Cachechk and
the DOS suite in MS-DOS mode.

## Open questions

- Which thread runs the AWE64's synthesis (EMU8000 is updated from the
  sound buffer fill): if it is the CPU thread, it competes with the CPU.
- AIDA64 speed per boot is bimodal (about 11.0 s or 12.2 s per 20 s window,
  any build): find why before using it to compare builds.
- 3DMark 99 stalls at "Processing textures" before Game 2 when started
  from the snapshot.
- Cinebench 2000 on the emulated PII 450 scores about 61% above period
  results for a real one: P6 memory/cache timing is too fast.
- Whether a headless mini (no display) changes underruns or worst speed;
  compare with a dummy plug or virtual display once the counters exist.
