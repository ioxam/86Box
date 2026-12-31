# How we test changes to the speed of 86Box

A change may only make 86Box faster. The emulated PC must not notice it: the same results, the same pictures, and every event at
the same moment of the guest's time. So we test two things apart: that nothing changed for the guest, and that a real program
gets clearly faster. The tools are in `tools/perf`; each folder has a README with the commands. What we found with them, also what
did not work, is in [tools/perf/results](tools/perf/results/README.md). How we choose what to work on is in [PROFILING.md](PROFILING.md).

**To start:** the tools are only on the branch `bench/testing` of the fork `ioxam/86Box`, not in master. Check it out in a worktree of
its own (`git worktree add <folder> bench/testing`); the 86Box you test stays in another one. Then follow
[tools/perf/hosts](tools/perf/hosts/README.md): it says what to install and how to fill in `config.sh`, which every tool reads.

Whole Windows and DOS programs need a Windows 98 disk of your own; `win98suite` lists what must be on it. Without it you can use the
recompiler tests, 86Box's `TIMING_TESTS`, `voodoo` with random triangles, and most of `debug` with any small machine.

Two hosts count equally: an Apple M6 (macOS, ARM64) and a Ryzen 9 9950X3D (Linux, x86-64). 86Box has a recompiler of its own for
each, and a gain on one is often nothing on the other. The usual guest is Windows 98 on a Pentium II 450 with a Voodoo3, and plain
DOS on the same disk.

## The order

Cheap steps first. A change that fails one doesn't get to the next.

| Step | Question | How |
|---|---|---|
| 1. Profile and research | Where does the time go? What are all the ways to do it better? | `profile`, then on paper, before any code |
| 2. Upper limit | What if this step cost nothing? | Make it as cheap as possible, wrong results allowed, and time a real program. A small limit ends the work here |
| 3. Small test | Which way is fastest, and is it exact? | One small C or assembly program with today's code and the new ways, taking turns, seconds a run. It must first show what real programs have already shown. `voodoo` is one of them |
| 4. Exactness | Is every result the same? | See "Correctness" |
| 5. Guest timing | Does the guest see the same time? | Recompiler tests with timing, `doscpus` |
| 6. Whole programs | Is it faster for a user? | `win98suite` on the Mac, `hosts` for the Linux host |
| 7. After several changes | Did any program get slower? | [`regress`](tools/perf/regress/README.md): 2 to 5 builds, about 30 programs, on Mac, Linux and Windows |

The bar for speed work: **clearly more than a few percent in a real program on at least one host, and no loss on the other.**
Otherwise we write the numbers down and stop. A clear "no" is a good result.

## Correctness

- **Compare everything, old against new:** every pixel, depth value, register, flag and byte.
- **Random states besides real scenes.** Scenes from games show only what those games do. In our trials they missed a wrong depth
  constant in the Voodoo code; random triangles found it on both hosts.
- **Plant a mistake.** A check counts only after it has found a mistake we put in, also in rarely used code. Compare the old
  build with itself too: that must show no difference.
- **Check what the result can't show.** A register that is not saved leaves all pixels right; only a check of the registers
  finds it.
- **Fix a bug only after a test has failed on unchanged 86Box.** The same test must then pass.

The recompiler has its own tests, on the branch `bench/recompiler-tests` (`src/codegen/tests`). They compare compiled code with the
interpreter in three FPU modes, and the guest's time after every pass with another build. Run them for every change to the
recompiler, the CPU or memory code. Also run 86Box's own timing tests: build with `-D TIMING_TESTS=ON`, then `ctest`.

## What to test for which change

| Change | Exactness and guest timing | Programs |
|---|---|---|
| CPU, recompiler, x87, interrupts | recompiler tests, `TIMING_TESTS`, **DOS on every CPU group** (`doscpus`: 23 CPUs, 386DX to C3, both hosts). For x87 also softfloat; at the end `prime95:check` with softfloat (slow) | Cinebench, 7-Zip, Doom, Quake, Half-Life, 3DMark2000 |
| Memory | the same. The two slow `code_memory` cases only if code memory changed | 7-Zip, Doom, Quake, Half-Life, video |
| Voodoo 3D | `voodoo`: all pixels and registers, random triangles for Voodoo 1, 2, 3 and SLI, on x86-64 also the Windows calling convention | Quake III, Unreal, 3DMark2000 |
| VGA, 2D, screen, video | a small test with random states, written for the change; guest pictures (`debug/compare-builds.py`); `doscpus` if the time of an access could change | Doom and Quake (VGA), WinBench (2D), video, Half-Life (draws by itself) |
| Sound | music at normal speed with `debug/sound-gaps`: no gaps; `debug/check-tune`: nothing lost or repeated | MP3, MIDI, Doom, video |
| Reset, exit, threads | `debug`: `stress-reset.py`, `find-hang.py`, builds that report memory and thread faults | - |

All programs run on both hosts, but runs on the Linux host have no sound, so music is tested on the Mac.

## When a speed result counts

- **Old and new take turns**, `base new new base`, at least two runs each. More if the difference is near the noise.
- **Larger than the noise.** With two runs each we can't see less than about 5% in Half-Life, Doom and Quake, or about 1.5% in
  Quake III and Unreal. In the Voodoo test program repeat anything under 2%.
- **Games in frames per real second** (`hosts/game-fps.py`), not in emulated speed. The emulated speed can rise while no more
  frames come out, because the Voodoo's drawing threads are the limit.
- **Flat out and at normal speed.** Flat out shows how much room there is. Normal speed is what a user gets: a higher frame rate,
  less processor time, or music without gaps. A benchmark at normal speed with music playing is the final judge.
- **Every number has a unit**, the host, and "flat out" or "normal speed" beside it. Say what was not tested.

## Nothing else may run

- `hosts/measure.sh` lets one measurement at a time run on a host; `hosts/heavy.sh` holds comparisons and long checks back meanwhile.
  Builds of 86Box take a turn of `measure.sh` too, because they load every core for minutes.
- `hosts/watchload.sh` notes what else runs, `hosts/undisturbed.py` judges it. If another program used more than 30% of a core, the
  run is thrown away and repeated.
- Compare only builds made the same way on the same machine, at the same guest clock. On the 9950X3D all timed runs stay on
  the cores with the large cache.
- Every run gets a fresh copy of the prepared disk.

## Known traps

- **The guest's own score is not the host's speed** when flat out: the guest measures with its own clock. A changed score means
  that the guest behaved differently.
- **Loading is not the game.** It runs at another speed; use only the part the game times itself. `game-fps.py` does, but it doesn't
  read 3DMark2000.
- **A share is not a gain.** A function with 10% of the time can't give more than 11%, and usually gives much less. Profilers
  also slow the program down or blame the wrong code: check them with a known extra cost.
- **Small loops promise too much.** They fit into the caches. One change gave up to 8% in loops and nothing clear in Windows.
- **An average of 100% can hide gaps.** Slow scenes fall below normal speed and the music breaks up.
- **86Box quietly takes another CPU or clock** if it lacks the one asked for. The tools check or print the clock.
- **A strange run may be our own fault.** When our script killed Half-Life after its test, the next program sometimes hung.
- **Check that the build contains the change.** We once compared old code with itself, and everything was "equal".
- **A full disk** spoils results without a clear message.
