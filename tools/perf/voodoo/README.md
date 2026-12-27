# voodoo: check and time the Voodoo triangle renderer without starting 86Box

The renderer (`src/video/vid_voodoo_render.c` with the generated code of `vid_voodoo_codegen_arm64.h` and
`vid_voodoo_codegen_x86-64.h`) of two source trees is built as two libraries. Both draw the same triangles, and every pixel,
depth value and counter is compared after every triangle. Both take about a minute.

## Needed

`../hosts/config.sh`. A C compiler on both computers; for `profile-loop.py` an AMD processor with `perf` and `objdump` on Linux.
Trees whose `voodoo_t` and `voodoo_params_t` are the same (the harness checks the sizes). Scenes, see below; without them
`compare.sh` still runs the random triangles.

## Use

    ./build-both.sh ~/86box-perf/wt/master master     # any 86Box source folder, any name; uncommitted changes are built too
    ./build-both.sh ~/86box-perf/wt/new new
    ./compare.sh master new                           # both computers; ends with "all equal" or "NOT EQUAL"
    ./time.sh mac master new                          # ns per pixel, scene by scene and in all
    ./time.sh linux master new
    ./profile-loop.py new scene-03-00040s.bin 0       # x86-64: time spent in each instruction of the most used mode

They take their turn through `../hosts/measure.sh` and `../hosts/heavy.sh` by themselves. Results and libraries are in
`$PERF_WORK/voodoo/out`. For a single part call the harness there: `./harness-new` with what the top of `harness.c` says,
for example `./harness-new modes lib-new.so ../scenes/*.bin` for a list of the modes a game uses.

**Compare the old one with itself first** (`./compare.sh master master`): it must say `all equal`. **Then plant a mistake in a copy**
and see it found; a check that never failed proves nothing. Two examples for upstream commit eb9020764, each
with its line for both hosts (later commits changed these lines). They are in `src/include/86box/`, in
`vid_voodoo_codegen_arm64.h` and `vid_voodoo_codegen_x86-64.h`:

| Planted | ARM64 | x86-64 | Found by |
|---|---|---|---|
| a register not saved | `ARM64_STP_OFF_X(25, 26, 31, 64)` -> `(25, 27, 31, 64)` | `voodoo_win64_xmm_saved[] = { 6, 7, 8, 9, 10, 15 }` -> `14` for `15` | the register check only: `REGISTER not kept`, all pixels equal |
| a wrong depth constant | `ARM64_MOVZ_W(10, 0xF001)` -> `0xF000` | `addlong(0xf001)` -> `0xf000` | the random triangles |

## What is checked

- `scenes`: 5000 real triangles each, with their textures. The modes and sizes that matter, but only those.
- `random`: 12 kinds of cards (Voodoo 1, 2, 3, both cards of an SLI pair, one or two texture units, no bilinear filter),
  1, 2 or 4 render threads, clipping on and off, lines up to 2000 pixels, colour and depth linear or tiled in every mix.
  Modes are random or taken from the scenes with one register changed. A third of the triangles have textures at the border
  of two mip levels, a third have values at the edges: W near powers of two, 0 and negative, colours just over 255, steps of
  any size. One in five has most steps of the pipeline on, so that the code generator runs out of registers: some of its
  paths are reached only then. The two texture units have the same W, a slightly different one or another one.
- Registers (`registers.h`, libraries `-check` and `-win`): random values in all registers before every call of the generated
  code, then those it must keep are compared. The two libraries get different random values, so a result that depends on a
  left over register shows up too. On x86-64 `-win` does the same with the Windows calling convention, on Linux.

A clean comparison of scenes alone proves little: in our tests it missed a wrong depth constant, a shared W that ignored one of
its steps and a missing part of the key of the generated code. The random triangles found all three.

Not checked: Windows itself, the size of a block of generated code, the threads against each other, the display, and
everything before a triangle reaches `voodoo_triangle()`. A tree with another compiler or `VOODOO_CFLAGS=-march=armv8-a`
(`build.sh` on that computer) takes other paths of the ARM64 code (no dot product).

Left out because today's code has no defined result there either (`defined()` in `random.h`): it uses a left over register
or reads behind a table. Those are the factor selections 6 and 7 of a texture unit, fog table sums over 255, alpha planes with
values over 255, and on ARM64 two modes that use an alpha or texture colour nobody computed.

## Reading the times

`ns per pixel 10.13 -> 7.41 (-26.9%)` is the time of all render threads together on one core, best of `ROUNDS` (3) with the two
taking turns; fills and texture changes are not in it. It is not the frame rate: a game gains only what waits for these threads.
A library against itself shows the noise; repeat anything under 2%. `HARNESS_MODES=1 ./time.sh ...` splits the time by mode
(the clock is then read around every triangle, so small triangles look too slow).

## Recording scenes

Scenes contain the textures of the game: record your own, and don't publish them. Record with the commit the patch was made for;
newer renderers can draw the scenes as long as their `voodoo_params_t` is the same. The tree with this patch is only for
recording: `build-both.sh` can't build it, so compare with a tree without the patch.

    . ../hosts/load.sh
    git -C $PERF_REPO worktree add --detach $PERF_TREES/record eb9020764
    git -C $PERF_TREES/record apply $PWD/record-scenes.patch
    ../hosts/measure.sh mac anna ../hosts/build-mac.sh record record
    mkdir -p $PERF_WORK/voodoo/scenes
    VOODOO_SCENES=$PERF_WORK/voodoo/scenes ../hosts/measure.sh mac anna ../win98suite/bench.py run q3:light --bin record

Every 10 s of emulated time it writes `scene-<number>-<seconds>s.bin`,
30 to 60 MB each. `VOODOO_SCENES_EVERY=<s>` changes that, `VOODOO_SCENES_CARD=1` takes the second card of an SLI pair. Use
an empty folder: the names start again at 00 in every run. Keep about ten scenes: a few of every game, and some of a Voodoo 1,
2 and SLI, and copy them to `voodoo/scenes` in the work folder of the Linux computer as well. Drawing by the processor and
blits between the triangles are not recorded, so a replay does not look exactly like the game; both libraries get the same.
A change of `voodoo_params_t` makes scenes useless.

| File | What it does |
|---|---|
| `build-both.sh`, `build.sh` | builds a tree on both computers; on this one |
| `compare.sh`, `time.sh`, `profile-loop.py` | see above |
| `harness.c`, `random.h` | the program that draws and compares; its random triangles |
| `render-library.c`, `registers.h` | the renderer as a library; the register check |
| `record-scenes.patch` | records scenes in 86Box |
