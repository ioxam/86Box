# hosts: settings, sharing the two machines, building, runs on the second one

We measure on an Apple M6 (macOS, ARM64), where all scripts are started, and on a Ryzen 9 9950X3D (Linux, x86-64),
used through ssh. The scripts call them `mac` and `linux`.

## Needed

- A clone of 86Box in `$PERF_REPO` and a worktree with these tools (`~/86box-perf/tools/tools/perf` below); the source you test has a worktree of its own:

        git clone https://github.com/86Box/86Box.git ~/86box-perf/86Box; cd ~/86box-perf/86Box
        git remote rename origin upstream; git remote add tools https://github.com/ioxam/86Box.git; git fetch tools
        git worktree add ../tools --track -b bench/testing tools/bench/testing
        git worktree add --detach ../wt/old upstream/master

- The examples in all READMEs have remarks after a `#`: leave them out when you paste a line, or run `setopt interactive_comments`
  in zsh first.
- `cp config.example.sh config.sh` and fill it in. All tools in `tools/perf` use this one file; git ignores it.
  Shell scripts source `load.sh`, Python scripts import `config.py`. `PERF_CONFIG=<file>` takes another file.
- Mac: `brew install cmake ninja pkgconf qt openal-soft freetype libpng zstd libsndfile libslirp rtmidi fluidsynth libserialport
  libarchive mtools`; Xcode's Swift (reads scores off the screen). `measure.sh --short` needs the command `timeout`: macOS 27 has it,
  for an older one `brew install coreutils`.
- Linux: an ssh key, cmake, ninja, 86Box's build packages with Qt 6, python3, xvfb, `taskset`; the 86Box ROM set in `$PERF_LINUX_ROMS`.
- Windows host, planned: [windows-setup.txt](windows-setup.txt) prepares the disk, the build tools and a standard account for ssh. Our
  scripts don't use such a host yet, and the steps are not fully tested.
- Windows runs: the golden image of `../win98suite` in `$PERF_GOLDEN`, and AUTOMATION in the 86Box source.

## Taking turns

A compiler beside a measurement spoils it, so everything goes through one of two scripts:

    ./measure.sh mac anna ./my-timing.sh          # measures: one at a time, never beside heavy work
    ./measure.sh mac --short anna ./small-test    # goes first, stopped after 60 s
    ./heavy.sh mac|linux|both ./compare-pictures  # loads the machine, measures nothing; several may run at once

**Both scripts only take the turn. The command itself always runs here, on the Mac**, also with `linux`: it has to go to the other
computer by itself, as our tools do. For a program of your own: `./measure.sh linux anna ssh <host> <command>`.

Builds of 86Box go through `measure.sh`, although they measure nothing: they use every core for minutes, and one at a time is
faster than several. Everything else that loads a machine goes through `heavy.sh`. `heavy.sh both` starts when no
measurement runs on either machine; if both are busy for long, do the two halves one after the other.

Hold a turn for one run, not for a series. `heavy.sh` may be used inside `measure.sh`, not the other way round (it says
so and stops). If a measurement prints "don't trust this run", repeat it. `$PERF_LOCKS/mac/who` says who measures now.

    ./watchload.sh linux load.txt & w=$!; ./measure.sh linux anna ./win98-linux.py new; kill $w
    ./undisturbed.py load.txt $PERF_RUNS/linux/<run>/run.json

prints `quiet`, `DISTURBED` (another program used over 30% of a core: repeat the run) or `NOT WATCHED`. Write a new load.txt for every run.

## Building

    ./measure.sh mac anna ./build-mac.sh <worktree> new        # $PERF_BUILDS/new
    ./measure.sh linux anna ./build-linux.sh <commit> new      # build/new on the second computer

Both build the Qt app with `CMAKE_BUILD_TYPE=Optimized` and `AUTOMATION=ON`; the last line is `build new rc=0`.
The Optimized type compiles for the CPU of that machine, so compare only builds made in the same way.

## Windows 98 and DOS runs on the Linux host

    ./heavy.sh both ./win98-linux-disk.py games dos:doom+quake,q3,halflife    # once per set of tests
    ./measure.sh linux anna ./win98-linux.py --disk games base new new base
    ./game-fps.py base $PERF_RUNS/linux/*games*/run.json

The disk is made on the Mac and only differences to the golden image are sent. 86Box runs on a virtual screen, without
sound, on the cores in `PERF_LINUX_CPUS`. The changed disk blocks come back and the Mac reads the results, so nothing
but the emulator runs there. Every run prints:

    20270101-120000-games-new-default-unpaced OK powered off True, emulated 105.3 s in 35.4 s
      speed %: {'dos_quake': 337.0, ...}       emulated time over real time in each test: the host's speed
      scores (guest time): {...}               what the guest showed: not the host's speed in an unpaced run

(run names are in UTC). `--mode paced` runs at normal speed; `new:softfloat` uses the exact x87. On the Mac use
`../win98suite/bench.py compare`; `game-fps.py` reads its runs too.

`game-fps.py` gives the frames per second a person would see: the game's own frames in just the part it times itself,
against real time. `gain` is against the first build named.

| File | What it does |
|---|---|
| `config.example.sh`, `load.sh`, `config.py` | the settings and their readers |
| `measure.sh`, `heavy.sh` | taking turns |
| `watchload.sh`, `undisturbed.py` | was anything else running? |
| `build-mac.sh`, `build-linux.sh` | builds |
| `win98-linux-disk.py`, `win98-linux.py` | prepares a disk; runs it on the second computer |
| `guest-run.py`, `diskblocks.py` | their parts on the second computer |
| `game-fps.py` | real frames per second |
