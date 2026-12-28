# Hardware documents

Manuals and data sheets used or found while working on 86Box, with the place that matters. Each link worked on the date given. "Page looked at" means the value was read on the scanned page, not only in its text layer, which is often wrong.

## Processors

| Processor | Document | Link | What it says | Checked |
|---|---|---|---|---|
| Intel 80286 | 80286 and 80287 Programmer's Reference Manual, 1987 (210498-005) | [PDF](https://bitsavers.mirrorservice.org/components/intel/80286/210498-005_80286_and_80287_Programmers_Reference_Manual_1987.pdf) | Real mode raises interrupt 13 for a word at offset FFFFh: 5.2.3, Table 5-2 ([86Box/86Box#10575](https://github.com/86Box/86Box/pull/10575)) | 28 Dec 2026 |
| Intel 386DX | 386DX Programmer's Reference Manual, 1990 (230985-003) | [PDF](https://bitsavers.mirrorservice.org/components/intel/80386/230985-003_386DX_Microprocessor_Programmers_Reference_Manual_1990.pdf) | DR7 bit 10 is 0: Figure 12-1 | 28 Dec 2026 |
| Intel 386 | 80386 Programmer's Reference Manual as web pages | [Contents](https://pdos.csail.mit.edu/6.828/2018/readings/i386/toc.htm), [LOCK](https://pdos.csail.mit.edu/6.828/2018/readings/i386/LOCK.htm) | Instructions that may take LOCK, interrupt 6 for all others: chapter 17 | 28 Dec 2026 |
| Intel 486 | Embedded Intel486 Processor Family Developer's Manual (273021-001) | [PDF](https://datasheets.chipdb.org/Intel/x86/486/manuals/27302101.PDF) | DR7 is 0 after RESET and on entry to SMM: Tables 9-8 and 8-3; LOCK: Table 5-1 | 28 Dec 2026 |
| Intel Pentium | Pentium Processor specification update (242480-041) | [PDF](https://datasheets.chipdb.org/Intel/x86/Pentium/SpecUpdate/24248041.PDF) | Versions and voltages of the SL27S and SY045 | 28 Dec 2026 |
| AMD Am486DX/DX2 | Hardware Reference Manual, 1993 | [PDF](https://bitsavers.mirrorservice.org/components/amd/x86/1993_AM486_DX_DX2_Microprocessor_Hardware_Reference_Manual.pdf), [archive.org](https://archive.org/details/bitsavers_amdx861993essorHardwareReferenceManual_15715312) | DR7 is 0 after RESET: Table 6-2, page 6-17, page looked at | 28 Dec 2026 |
| Cyrix Cx486SLC | Data sheet, February 1992, preliminary | [PDF](https://bitsavers.mirrorservice.org/components/cyrix/Cyrix_Cx486SLC_Data_Sheet_Feb92.pdf) | DR7 0 after RESET: Table 2-1. **Wrong, corrected in the next one.** Page looked at | 28 Dec 2026 |
| Cyrix Cx486SLC/e | Data sheet, 1992 (94085) | [PDF](https://bitsavers.mirrorservice.org/components/cyrix/Cyrix_Cx486SLCe_Data_Sheet_1992.pdf) | DR7 400h after RESET: Table 2-1; the correction is listed in A.2. Page looked at | 28 Dec 2026 |
| Cyrix Cx486DLC | Data sheet, May 1992, preliminary (94076-01) | [PDF](https://bitsavers.mirrorservice.org/components/cyrix/Cyrix_Cx486DLC_Data_Sheet_May92.pdf) | DR7 400h after RESET: Table 2-1. Its Figure 2-13 draws bit 10 as 0. Page looked at | 28 Dec 2026 |
| Cyrix 6x86 | Data book | [PDF](https://datasheets.chipdb.org/Cyrix/M1/6x86/6X-DBOOK.PDF) | DR7 400h after RESET: Table 2-1, page looked at | 28 Dec 2026 |
| Cyrix, all | List of documents at ardent-tool.com | [Page](https://www.ardent-tool.com/CPU/Docs_Cyrix.html) | Where to look for more | 28 Dec 2026 |

## Recordings of real chips

| Chip | What | Link |
|---|---|---|
| Intel 80386EX | Registers and memory before and after each instruction, real mode | [SingleStepTests/80386](https://github.com/SingleStepTests/80386) |
| Intel 80286 | The same | [SingleStepTests/80286](https://github.com/SingleStepTests/80286) |

## Boards

| Board | Document | Link |
|---|---|---|
| ASUS P/I-P55T2P4 | User's manual | [PDF](https://mbmanuals.retropc.se/manuals/1/p55t2p4-311.pdf) |
