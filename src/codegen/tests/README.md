# Recompiler tests

`dynarec_bench` links the recompiler, the interpreter and the memory code of 86Box without the rest of the emulator and runs small guest programs on them. It answers two questions about a change to the recompiler: does compiled code still do what the interpreter does, and does the guest still see the same time.

- `--validate`: 24 cases per FPU mode, run by the interpreter and by the recompiler; registers, flags, FPU and MMX state and memory must be the same at the end. Real mode, 16 and 32-bit protected mode, V86, ALU flags, x87, MMX and 3DNow!, faults, paging, code that changes itself. Some cases are also checked against computed values.
- `--timing`: the guest's time stamp counter at the end of every pass of about 70 guest programs (`timing/t*.s`) and of the cases above, on ten CPUs. It passes or fails nothing: the output of two builds is compared.
- `--random <a> <b>`: random programs with the seeds a to b - 1, one line each, also to compare two builds on the same host.

The runner is by chun-awa (86Box branch dynarec-playground), with its benchmark workloads (`--list`, `--all`); ARM64 and macOS, most of the cases, the timing and the random programs were added here. Several of the first timing cases (t01 to t16) follow cases that skiretic described in the review of 86Box PR 8829.

## Building

With what 86Box itself needs to build, on Linux x86-64:

    cmake -S . -B build/check -G Ninja -D CMAKE_BUILD_TYPE=Release -D DYNAREC=ON -D DYNAREC_BENCH=ON -D QT=OFF \
        -D FLUIDSYNTH=OFF -D MUNT=OFF -D RTMIDI=OFF -D DISCORD=OFF -D VNC=OFF
    cmake --build build/check --target dynarec_bench

On macOS ARM64 the same with

        -D CMAKE_OSX_ARCHITECTURES=arm64 -D LibArchive_ROOT=$(brew --prefix libarchive) \
        -D LIBSERIALPORT_ROOT=$(brew --prefix libserialport)

The program is `build/check/src/codegen/tests/dynarec_bench`. Without `DYNAREC_BENCH` (and `TIMING_TESTS`) 86Box is built as if this branch were not there.

## Checking a change

Merge this branch into the change and into the master it is based on, build both, then

    src/codegen/tests/check.sh <build of the change> <build of the base>

It runs all of the above and says what differs; the options are at its top, and what the programs printed is kept in `check.out` in the current folder. With both builds it takes about 5 to 15 minutes of processor time. `-j` spreads it, but on x86-64 more than about 4 at a time gained nothing.

The three FPU modes:

| Options | FPU |
|---|---|
| none | the default x87, on the host's doubles |
| `--softfloat` | the 80-bit softfloat x87 |
| `--softfloat --fpu-env` | the same with the instruction and data pointers recorded (`cpu_dyn_accurate_fpu_env`) |

With `--softfloat` the suite also fails when an x87 instruction that has a compiled form was only ever interpreted.

A block is marked on its first run, compiled on its second and runs compiled from the third, so a case is run three times (`--passes`), for the timing five times.

A timing line has the case, the CPU, the time of each pass under the interpreter (`I:`) and the recompiler (`D:`), and a hash of the final state for each. The two sides do not have the same time, only the two builds must. `STATE-DIFF` marks different hashes: expected where a program keeps the time or something the mode does not record (t27, t57, t59; t35_x87_handover_op32 without `--fpu-env`), and in t40_x87_mem_pages_faults and t41_mmx_mem_pages_wrap, see below. Compare runs made with the same options: some of the times, compiled ones too, depend on the cases that ran before.

Slow: `t42_code_memory_full` and `t43_code_memory_full_x87` fill the recompiler's whole code memory and take minutes. They run only when asked for, with `--timing --tcase code_memory`, for a change to how code memory is handed out or freed.

To add a timing case, write `timing/t<nr>_<name>.s` and run `timing/gen_timing_cases.py` (needs clang). Words in the name choose the setup: `x87`, `mmx`, `rdtsc` (CPUs that have it), `mem_pages` or `invlpg` (paging), `irq` (a timer interrupt), `fpuenv` (pointers recorded).

## Not covered

- Every instruction. Many forms never run compiled in any of the programs, so even a wrong result in one of them goes unseen: planted in the register form of MOVSX r32,r16, in PADDSW or in ADC AL,imm8, it passed all three steps. Wrong flags are found mostly by the random programs alone (planted in DEC r32 and SHR r32,imm). So run all three steps, and do not take "all the same" as proof that a changed instruction is right: give it a case of its own.
- Speed. Nothing here says how fast a change is.
- Whether the interpreter is right: it is the reference, but for the few cases with computed values.
- Devices, DMA, SMM and the rest of a PC, other hosts than ARM64 and x86-64, and the 286 and 386 recompiler tables beyond the real mode, V86 and i386dx cases.
- Known differences between the interpreter and compiled code: an FDIV or FDIVR m32 of a signalling NaN with a denormal in ST(0) in the default FPU (left out unless `--strict`); and an operand whose end passes 4 GB in a flat segment, which raises #GP in the interpreter and not in compiled x87 and MMX code of the default FPU mode (t40, t41).
- `t60_link_async` waits for another thread, so its time is never the same twice; `check.sh` leaves it out.
- The profile counters (`CODEGEN_PROFILE`) count only blocks linked by the link routine with every check, not by the direct ones, so their numbers of blocks run and links are too low.

## The CPU test harness

A second program, `cpu_harness`, compares the interpreter and the recompiler on many thousands of generated or given pieces of code, on any CPU of the table. It is other people's work and not in this branch: `src/cpu/harness` of skiretic/86box-cpu-experimental, branch cpu-experimental, commit f0a0ec64e. To build it on this master, copy that folder and

- apply `cpu-harness-master.patch` from here (`git apply --unidiff-zero`): stubs for functions master's CPU code has come to call;
- remove `pic_any_pending()` from its `stubs.c`, which is inline in `pic.h` now, and add a stub for `rom_read()`;
- add an option `CPU_HARNESS` to `CMakeLists.txt` and, at the end of `src/CMakeLists.txt`, `add_subdirectory(cpu/harness)` when it is on.
