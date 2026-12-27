# How we decide what to make faster

The short version. How a finished change is tested is in [TESTING.md](TESTING.md); the tools are in `tools/perf/profile`.

## The order

| Step | Question | How | Go on only if |
|---|---|---|---|
| 1. Profile everything | Where does the time go? | the newest upstream code, the same programs on an ARM64 and an x86-64 computer, at normal speed and with no limit; all threads. Both computers are finished before any lead is followed | the profiler puts a known extra cost in the right place |
| 2. Look inside the compiled code | What kind of work is it? | see below | nearly all samples can be matched to code |
| 3. List candidates | What could be cheaper, and in all which ways? | on paper: share, the most it could give, ways, risk | it helps **several programs** by clearly more than a few percent on at least one computer, and slows nothing on the other |
| 4. Try to refute them | Is it true? | somebody else computes the numbers again and looks for earlier tries | the candidate survives |
| 5. Small test | Does it work, and is every result the same? | a small program outside 86Box, today's code against each way, seconds a run | it wins, and the test also shows what real programs have shown before |
| 6. Write it | | one small branch | see TESTING.md |

If nothing passes, we stop and profile again after larger merges.

## Looking inside the compiled code

86Box turns the guest's instructions into code of its own. In most programs 50 to 75% of the emulation thread's time is spent there, and an ordinary
profile shows it as one lump. Compiled code is also replaced all the time: at the end of a 7-Zip run on x86-64, 94% of it was gone.

1. **Save** each block when it is made: time, address, code, the guest's instructions, and which of the recompiler's operations each piece came from.
2. **Record** samples of the emulation thread with address and time, with no speed limit.
3. **Match** every sample to the code that was at that address at that moment. Goal: over 95%.
4. **Sort** by kind of work: finding and reading memory, writing memory, limit checks, flags, the guest's own calculations, FPU and MMX, loading and storing the guest's
   registers, cycle counting, state kept for errors, jumps, entering and leaving blocks, calls into C.
5. **Check:** make one kind more expensive on purpose; at least 80% of the added time must show up there. The code itself must be the same with and without
   the recording.
6. **Read** the hottest blocks of several programs line by line on both computers.

Status, 27 December 2026: this recorder is being written; the goals in 3 and 5 are not reached yet. Until now the code was saved at the end of a run.

## Rules that saved us from mistakes

- A share is not a gain: 10% of the time gives 11% at the very most.
- Something that helps one game only, or only with no speed limit, is not worth special code.
- Samples can sit an instruction or two late. Judge kinds of work, not single instructions.
- With no limit, also check whether the emulation thread works or waits for the Voodoo's drawing threads.
- Every table says for each column which unit it is in and which speed the guest ran at.
