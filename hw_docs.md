# Hardware documents

Manuals and data sheets used or found while working on 86Box, with the place that matters. Each link worked on the date given. "Page looked at" means the value was read on the scanned page, not only in its text layer, which is often wrong.

## Processors

| Processor | Document | Link | What it says | Checked |
|---|---|---|---|---|
| Intel 80286 | 80286 and 80287 Programmer's Reference Manual, 1987 (210498-005) | [PDF](https://bitsavers.mirrorservice.org/components/intel/80286/210498-005_80286_and_80287_Programmers_Reference_Manual_1987.pdf) | Real mode raises interrupt 13 for a word at offset FFFFh: 5.2.3, Table 5-2 ([86Box/86Box#10575](https://github.com/86Box/86Box/pull/10575)) | 28 Dec 2026 |
| Intel 386DX | 386DX Programmer's Reference Manual, 1990 (230985-003) | [PDF](https://bitsavers.mirrorservice.org/components/intel/80386/230985-003_386DX_Microprocessor_Programmers_Reference_Manual_1990.pdf) | DR7 bit 10 is 0: Figure 12-1 | 28 Dec 2026 |
| Intel 386SX | Data sheet, January 1994 (240187-008) | [PDF](https://datasheets.chipdb.org/Intel/x86/386/datashts/24018708.PDF) | DR7 bit 10 is only marked reserved: Figure 2.7, page looked at | 28 Dec 2026 |
| Intel 386SX | 386SX Programmer's Reference Manual, 1989 | [archive.org](https://archive.org/details/bitsavers_inteldataBsorProgrammersReference_26603591) | DR7 bit 10 is 0: Figure 12-1, page looked at | 28 Dec 2026 |
| Intel 386EX | User's Manual, 1996 (272485-002) | [PDF](https://datasheets.chipdb.org/Intel/x86/386/manuals/27248502.PDF) | DR7 bits 0 to 10 are cleared on entry to SMM: Table 7-2, page looked at | 28 Dec 2026 |
| Intel 386 | 80386 Programmer's Reference Manual as web pages | [Contents](https://pdos.csail.mit.edu/6.828/2018/readings/i386/toc.htm), [LOCK](https://pdos.csail.mit.edu/6.828/2018/readings/i386/LOCK.htm) | Instructions that may take LOCK, interrupt 6 for all others: chapter 17 | 28 Dec 2026 |
| Intel 486 | Embedded Intel486 Processor Family Developer's Manual (273021-001) | [PDF](https://datasheets.chipdb.org/Intel/x86/486/manuals/27302101.PDF) | DR7 is 0 after RESET and on entry to SMM: Tables 9-8 and 8-3; LOCK: Table 5-1 | 28 Dec 2026 |
| Intel 486, all kinds | Intel486 Microprocessors and Related Products, 1995 (241731-002) | [PDF](https://bitsavers.mirrorservice.org/components/intel/80486/241731-002_Intel486_Microprocessors_and_Related_Products_1995.pdf) | DR7 is 0 after RESET and on entry to SMM, bit 10 is 0: Tables 9-8 and 8-3, Figure 12-1, pages looked at | 28 Dec 2026 |
| Intel 486DX2 | Data book, July 1992 | [PDF](https://bitsavers.mirrorservice.org/components/intel/80486/Intel486_DX2_Microprocessor_Data_Book_Jul92.pdf) | DR7 is 0 after RESET: Table 6.2, page looked at | 28 Dec 2026 |
| IntelDX4, DX2, DX | Military Intel486 data sheet, November 1995 (271329-003) | [PDF](https://datasheets.chipdb.org/Intel/x86/486/datashts/27132903.PDF) | DR7 is 0 after RESET and on entry to SMM: Tables 9-3 and 8-3, pages looked at | 28 Dec 2026 |
| Intel 486DX | i486 Programmer's Reference Manual, 1990 | [PDF](https://bitsavers.mirrorservice.org/components/intel/80486/i486_Processor_Programmers_Reference_Manual_1990.pdf) | DR7 is 0 after RESET, bit 10 is 0: Table 10-1, Figure 11-1, pages looked at | 28 Dec 2026 |
| Intel 486DX, 486SX | Intel486 Programmer's Reference Manual, 1992 | [PDF](https://bitsavers.mirrorservice.org/components/intel/80486/1992_Intel_486_Programmers_Reference_Manual.pdf) | **Contradicts itself:** Figure 11-1 draws DR7 bit 10 as 1, but Table 10-1 gives 0 after RESET and Figure 4-4 draws 0. Pages looked at | 28 Dec 2026 |
| Intel 486 | Embedded Intel486 Hardware Reference Manual, 1997 (273025-001) | [PDF](https://datasheets.chipdb.org/Intel/x86/486/manuals/27302501.PDF) | DR7 bit 10 is 0: Figure 10-31, page looked at | 28 Dec 2026 |
| Intel Pentium | Pentium Processor specification update (242480-041) | [PDF](https://datasheets.chipdb.org/Intel/x86/Pentium/SpecUpdate/24248041.PDF) | Versions and voltages of the SL27S and SY045 | 28 Dec 2026 |
| Intel 386, 486, Pentium | Pentium Developer's Manual, Volume 3, 1995 (241430-004) | [PDF](https://datasheets.chipdb.org/Intel/x86/Pentium/24143004.PDF) | All three side by side: DR7 after power-up is 0 on the 386 and 486, 400h on the Pentium. Table 23-1, page looked at | 28 Dec 2026 |
| Intel Pentium, Pentium MMX | Pentium Developer's Manual, 1997 | [PDF](https://datasheets.chipdb.org/Intel/x86/Pentium/24142805.PDF) | DR7 is 400h after RESET: Table 3-2, page looked at | 28 Dec 2026 |
| Pentium OverDrive for 486 boards | Data sheet, June 1995 (290544-001) | [PDF](https://datasheets.chipdb.org/Intel/x86/Pentium/29054401.PDF) | Behaves like the Pentium: section 7.1. DR7 is not named. Page looked at | 28 Dec 2026 |
| Pentium OverDrive MMX | Data sheet, June 1997 (290607-001) | [PDF](https://datasheets.chipdb.org/Intel/x86/Pentium%20MMX/29060701.PDF) | After RESET the same as the Pentium: section 3.3.3, page looked at | 28 Dec 2026 |
| Intel Pentium Pro | Developer's Manual, Volume 3, January 1996 | [archive.org](https://archive.org/details/bitsavers_intelpentiumProFamilyDevelopersManualVolume3Jan96_26526400) | DR7 is 400h after RESET and on entry to SMM: Tables 8-1 and 9-2, pages looked at | 28 Dec 2026 |
| Intel Pentium II | Intel Architecture Developer's Manual, Volume 3, 1997 (243192) | [PDF](https://www.cs.princeton.edu/courses/archive/fall02/cs318/proj2/24319201.pdf) | DR7 is 400h after RESET, 0 on the 486: Table 8-1, page looked at | 28 Dec 2026 |
| Intel Pentium, Pentium MMX | Intel Architecture Optimization Manual, 1997 (242816-003) | [PDF](https://www.cl.cam.ac.uk/teaching/2006/CompArch/documents/all/processors/ia32/intel-opt.pdf) | For the capture program: which instructions run in pairs | 28 Dec 2026 |
| Intel Pentium MMX | MMX Technology Programmer's Reference Manual, March 1996 (243007-002) | [PDF](https://bitsavers.mirrorservice.org/components/intel/MMX/243007-002_Intel_Architecture_MMX_Technology_Programmers_Reference_Manual_Mar1996.pdf) | For the capture program: every MMX instruction | 28 Dec 2026 |
| Intel, all up to Pentium III | Intel Architecture Software Developer's Manual, Volume 2, 1999 (243191) | [PDF](https://www.cs.cornell.edu/courses/cs412/2000SP/resources/Intel%20Architecture%20Vol.%202.PDF) | For the capture program: every instruction and its flags | 28 Dec 2026 |
| AMD Am486DX/DX2 | Hardware Reference Manual, 1993 | [PDF](https://bitsavers.mirrorservice.org/components/amd/x86/1993_AM486_DX_DX2_Microprocessor_Hardware_Reference_Manual.pdf), [archive.org](https://archive.org/details/bitsavers_amdx861993essorHardwareReferenceManual_15715312) | DR7 is 0 after RESET: Table 6-2, page 6-17, page looked at | 28 Dec 2026 |
| AMD Am386DX, Am386SX | Data book, 1992 | [archive.org](https://archive.org/details/bitsavers_amddataBoocessorsforPersonalComputers_18732486) | DR7 bit 10 is 0 on the DX (Figure 13) and reserved on the SX (Figure 7); no value after RESET. Pages looked at | 28 Dec 2026 |
| AMD Am386DXLV | Data sheet, March 1993 (16306) | [PDF](https://www.ardent-tool.com/CPU/docs/AMD/386/386DX/Am386DXLV_final.pdf) | 386 with SMM; DR7 bit 12 allows the SMI instruction. Page looked at | 28 Dec 2026 |
| AMD Am386SXLV | Data sheet, October 1991 (16305) | [PDF](https://www.ardent-tool.com/CPU/docs/AMD/386/386SX/16305.pdf) | The same, page looked at | 28 Dec 2026 |
| AMD Am486, all | Software User's Manual, 1994 (18497) | [PDF](https://datasheets.chipdb.org/AMD/486_5x86/18497_1.pdf) | DR7 bits 10 to 15 are always 0: section 1.28, page 1-29, page looked at | 28 Dec 2026 |
| AMD Enhanced Am486 | Data sheet, March 1996 (19225) | [PDF](https://datasheets.chipdb.org/AMD/486_5x86/19225C.pdf) | DR7 is 400h on entry to SMM: Table 11, page looked at | 28 Dec 2026 |
| AMD Enhanced Am486DX | Data sheet, March 1997 (20736) | [PDF](https://datasheets.chipdb.org/AMD/486_5x86/20736B.pdf) | The same: Table 12, page looked at | 28 Dec 2026 |
| AMD Am5x86 | Data sheet, March 1996 (19751) | [PDF](https://datasheets.chipdb.org/AMD/486_5x86/19751C.pdf) | DR7 is 400h on entry to SMM: Table 11, page looked at | 28 Dec 2026 |
| AMD Am486DE2 | Data sheet, April 1996 (20037) | [PDF](https://datasheets.chipdb.org/AMD/486_5x86/20037A.pdf) | The same: Table 4, page looked at | 28 Dec 2026 |
| AMD Enhanced Am486, Am5x86 | BIOS Development Guide, August 1995 (19720) | [PDF](https://datasheets.chipdb.org/AMD/486_5x86/19720C.pdf) | DR7 bit 12 is kept on entry to SMM: Table 8-1, page looked at | 28 Dec 2026 |
| AMD K5 | Software Development Guide, September 1996 (20007) | [PDF](https://archive.org/download/bitsavers_amdx86K862SoftwareDevelopmentGuideSep96_2200535/20007D_AMD-K5_Processor_Software_Development_Guide_Sep96.pdf) | DR7 is 400h after RESET, bit 10 is fixed at 1: page 66, page looked at | 28 Dec 2026 |
| AMD K5 | Technical Reference Manual, November 1996 (18524) | [PDF](https://archive.org/download/bitsavers_amdK861852calReferenceManualNov96_5942831/18524C_K5_Processor_Technical_Reference_Manual_Nov96.pdf) | DR7 is 400h after RESET: Table 5-15, page looked at | 28 Dec 2026 |
| AMD K5, K6 | BIOS and Software Tools Guide, June 1997 (21062) | [PDF](https://bitsavers.mirrorservice.org/components/amd/x86/K86/21062E_AMD_K86_Family_BIOS_and_Software_Tools_Developers_Guide_Jun97.pdf) | DR7 is 400h after RESET and on entry to SMM: Tables 9 and 34, pages looked at | 28 Dec 2026 |
| AMD K6 | Data sheet, June 1997 (20695) | [PDF](https://archive.org/download/bitsavers_amdK862069rocessorDataSheetJun97_10209643/20695E_AMD-K6_MMX_Enhanced_Processor_Data_Sheet_Jun97.pdf) | The same: Tables 28 and 35, pages looked at | 28 Dec 2026 |
| AMD K6-2 | Data sheet, February 2000 (21850) | [PDF](https://web.archive.org/web/20241228144525id_/http://dosdays.co.uk/media/amd/AMD%20K6-2%20data%20sheet_Feb00.pdf) | The same: Tables 32 and 42, pages looked at | 28 Dec 2026 |
| AMD K6-2E | Data sheet, January 2000 (22529) | [PDF](https://www.amd.com/content/dam/amd/en/documents/archived-tech-docs/datasheets/22529.pdf) | The same: Tables 30 and 40, pages looked at | 28 Dec 2026 |
| AMD K6-2E+ | Data sheet, September 2000 (23542) | [PDF](https://www.amd.com/content/dam/amd/en/documents/archived-tech-docs/datasheets/23542a.pdf) | The same: Tables 35 and 45, pages looked at | 28 Dec 2026 |
| Cyrix Cx486SLC | Data sheet, February 1992, preliminary | [PDF](https://bitsavers.mirrorservice.org/components/cyrix/Cyrix_Cx486SLC_Data_Sheet_Feb92.pdf) | DR7 0 after RESET: Table 2-1. **Wrong, corrected in the next one.** Page looked at | 28 Dec 2026 |
| Cyrix Cx486SLC/e | Data sheet, 1992 (94085) | [PDF](https://bitsavers.mirrorservice.org/components/cyrix/Cyrix_Cx486SLCe_Data_Sheet_1992.pdf) | DR7 400h after RESET: Table 2-1; the correction is listed in A.2. Page looked at | 28 Dec 2026 |
| Cyrix Cx486DLC | Data sheet, May 1992, preliminary (94076-01) | [PDF](https://bitsavers.mirrorservice.org/components/cyrix/Cyrix_Cx486DLC_Data_Sheet_May92.pdf) | DR7 400h after RESET: Table 2-1. Its Figure 2-13 draws bit 10 as 0. Page looked at | 28 Dec 2026 |
| Cyrix 6x86 | Data book | [PDF](https://datasheets.chipdb.org/Cyrix/M1/6x86/6X-DBOOK.PDF) | DR7 400h after RESET: Table 2-1, page looked at | 28 Dec 2026 |
| Cyrix 486DX2, 486DX4, 5x86, 6x86 | SMM Programmer's Guide, March 1996 (94211-01) | [PDF](https://www.ardent-tool.com/CPU/docs/Cyrix/Smm6x86.pdf) | DR7 is 400h on entry to SMM: Table 3-1, page looked at | 28 Dec 2026 |
| Cyrix 6x86MX | Data book, 1997 (94329) | [PDF](https://www.ardent-tool.com/CPU/docs/Cyrix/6x86MX/94329.pdf) | DR7 400h after RESET: Table 2-1, page looked at | 28 Dec 2026 |
| Cyrix M II | Data book, 1999 (94329) | [PDF](https://www.ardent-tool.com/CPU/docs/Cyrix/MII/94329.pdf) | DR7 400h after RESET: Table 2-1, page looked at | 28 Dec 2026 |
| Cyrix MediaGX MMX | Data book, October 1998 | [PDF](https://datasheets.chipdb.org/Cyrix/MediaGX/gxmdb_v20.pdf) | DR7 400h after RESET: Table 3-1, page looked at | 28 Dec 2026 |
| National Geode GXm | Data sheet, April 2000 | [PDF](https://bitsavers.mirrorservice.org/components/national/geode/Geode_GXM_200004.pdf) | The same: Table 3-1, page looked at | 28 Dec 2026 |
| VIA Cyrix III (Joshua) | Data book, 2000 | [PDF](https://datasheets.chipdb.org/VIA/Joshua/cyrix3db.pdf) | DR7 400h after RESET: Table 2-1, page looked at | 28 Dec 2026 |
| VIA Cyrix III (Joshua) | SMM Design Guide, May 1999 | [PDF](https://datasheets.chipdb.org/VIA/Joshua/cyr3_smm.pdf) | DR7 is 400h on entry to SMM: page 34, page looked at | 28 Dec 2026 |
| Cyrix, all | List of documents at ardent-tool.com | [Page](https://www.ardent-tool.com/CPU/Docs_Cyrix.html) | Where to look for more | 28 Dec 2026 |
| ST 486 (Cyrix design) | ST486 core data sheet | [PDF](https://www.ardent-tool.com/CPU/docs/ST/486_5x86/st486.pdf) | DR7 400h after RESET, bit 10 is 1: Table 3-1, Figure 3-18, pages looked at | 28 Dec 2026 |
| ST 486DX | SMM Programming Manual, November 1994 | [PDF](https://www.ardent-tool.com/CPU/docs/ST/486_5x86/2513.pdf) | DR7 is 400h on entry to SMM: Table 3-3, page looked at | 28 Dec 2026 |
| ST STPC Atlas | Programming manual, September 2008 | [archive.org](https://archive.org/details/stpc-atlas-programming-manual) | Points to the ST486 core manual; nothing on DR7 | 28 Dec 2026 |
| ST STPC Vega | Programming manual, March 2003 | [archive.org](https://archive.org/details/stpc-vega-programming-manual) | The same | 28 Dec 2026 |
| ST STPC Client | Data sheet, February 2000 | [archive.org](https://archive.org/details/manuallib-id-2648379) | Pins and electrical data only | 28 Dec 2026 |
| TI486SLC/E, DLC/E (Cyrix design) | Reference Guide, 1993 | [PDF](https://archive.org/download/bitsavers_tiTI486199rReferenceGuide_13259023/1993_TI486_Microprocessor_Reference_Guide.pdf) | DR7 0 after RESET. The DLC/E figure draws bit 10 as 0, the SLC/E figure as 1: Tables 2-1 and 2-2, Figures 2-15 and 2-16, pages looked at | 28 Dec 2026 |
| TI486SXLC, SXL | Reference Guide, October 1994 | [PDF](https://www.ardent-tool.com/CPU/docs/TI/486sxlc.pdf) | The same: Tables 2-1 and 2-2, Figures 2-17 and 2-18, pages looked at | 28 Dec 2026 |
| TI486DX2 | SMM Programming Guide, 1996 | [PDF](https://www.ardent-tool.com/CPU/docs/TI/486dx2sm.pdf) | SMM; no number for DR7 | 28 Dec 2026 |
| TI486DX4 | SMM Programming Guide, 1996 | [PDF](https://www.ardent-tool.com/CPU/docs/TI/486dx4sm.pdf) | The same | 28 Dec 2026 |
| ALi M6117D | Data sheet | [PDF](https://web.archive.org/web/2024id_/https://dosdays.co.uk/media/ali/M6117D_Datasheet.pdf) | Runs all Intel 386SX programs: section 3.1; nothing on DR7. Page looked at | 28 Dec 2026 |
| ALi M6117C | Product brief, September 1997 | [PDF](https://web.archive.org/web/20010707121622id_/http://www.ali.com.tw:80/images/documentation/6117pbc1.PDF) | No registers | 28 Dec 2026 |
| IBM 386SLC, 486SLC2 | The Complete x86, Volume 1, 1994. A book by others, not by IBM | [PDF](https://bitsavers.mirrorservice.org/pdf/microDesign/Microdesign_-_The_Complete_X86_Volume_1_1994.pdf) | Programs see it like an Intel 486 without FPU, plus own registers: chapter 10; nothing on DR7. Page looked at | 28 Dec 2026 |
| IDT WinChip C6 | Data book, March 1998 | [PDF](https://datasheets.chipdb.org/IDT/x86/C6/c6_data_sheet.pdf) | Nothing on DR7 | 28 Dec 2026 |
| IDT WinChip 2 | Data sheet, September 1998 | [PDF](https://datasheets.chipdb.org/IDT/x86/WinChip2/wc2ds.pdf) | Nothing on DR7 | 28 Dec 2026 |
| IDT WinChip 2A | Data sheet, January 1999 | [PDF](https://datasheets.chipdb.org/IDT/x86/WinChip2/wc_2_datasheet_a2.pdf) | Nothing on DR7 | 28 Dec 2026 |
| IDT WinChip 2B | Data sheet, April 1999 | [PDF](https://datasheets.chipdb.org/IDT/x86/WinChip2/w2b_datasheet.pdf) | Nothing on DR7 | 28 Dec 2026 |

Not found yet: IBM's own technical reference of the 8514/A (S68X-2248), a manual of the IBM 386SLC, 486SLC and Blue Lightning, the Intel RapidCAD, the Cyrix Cx486S, and a data book of the Cyrix 486DX with the values after RESET.

## Video cards

| Chip | Document | Link | What it says | Checked |
|---|---|---|---|---|
| SiS 530 with SiS 6306 graphics | Data sheet, preliminary V1.0, November 1998 | [PDF](https://softpixel.com/~cwright/papers/tech/0530DS10.PDF) | Graphics registers from page 137: SR2 planes to write, SR6 enhanced modes (page 148), SRB packed 16-colour mode (page 150). Pages 148 and 150 looked at | 28 Dec 2026 |
| IBM 8514/A | Register list, from the VGADOC collection | [Text](https://pdos.csail.mit.edu/6.828/2014/readings/hardware/vgadoc/8514.TXT) | 4AE8h bit 0: VGA picture or 8514/A picture, bit 2: clock for 1024x768 interlaced or 640x480; 22E8h bit 4: interlaced | 28 Dec 2026 |
| IBM 8514/A | Port list, from "The PC Programmer's Sourcebook" | [PDF](https://www.ardent-tool.com/video/8514A_Registers.pdf) | All ports, with the DAC at 2EAh to 2EDh | 28 Dec 2026 |
| 3dfx Voodoo Banshee | 2D Databook, revision 1.01, March 1999 | [PDF](https://ftp.mirrorservice.org/sites/www.bitsavers.org/components/3dfx/Voodoo2_Banshee-2D_Databook_r1.0_199806.pdf) | Page 76: the tap and box filters do not filter at the right and bottom edge of an overlay. Status register: busy while any unit works or any FIFO is not empty | 28 Dec 2026 |
| 3dfx Voodoo3 | Avenger specification, revision 0.97, December 1999 | [PDF](https://ftp.kaist.ac.kr/NetBSD/misc/macallan/voodoo3_spec.pdf) | Registers of the 2D, 3D and video parts | 28 Dec 2026 |
| 3dfx Voodoo3 | Data Book, revision 1.0, August 1999 | [PDF](https://ftp.mirrorservice.org/sites/www.bitsavers.org/components/3dfx/Voodoo3_Data_Book_r1.0_199908.pdf) | Not used yet | 28 Dec 2026 |
| 3dfx Voodoo3 | Programming Guide, revision 1.4a, June 1999 | [PDF](https://bitsavers.mirrorservice.org/components/3dfx/Voodoo3_Programming_Guide_r1.4a_199906.pdf) | Section 6.2.1: status register; 12.2: how a program waits for idle | 28 Dec 2026 |

## Recordings of real chips

| Chip | What | Link |
|---|---|---|
| Intel 80386EX | Registers and memory before and after each instruction, real mode | [SingleStepTests/80386](https://github.com/SingleStepTests/80386) |
| Intel 80286 | The same | [SingleStepTests/80286](https://github.com/SingleStepTests/80286) |

## Boards

| Board | Document | Link |
|---|---|---|
| ASUS P/I-P55T2P4 | User's manual | [PDF](https://mbmanuals.retropc.se/manuals/1/p55t2p4-311.pdf) |

## Network cards

| Card | Document | Link |
|---|---|---|
| Intel PRO/100 (82557 to 82562) | 8255x Open Source Software Developer Manual, January 2006 | [PDF](https://pdos.csail.mit.edu/6.828/2010/readings/8255X_OpenSDM.pdf) |
| Any card with PXE | Preboot Execution Environment (PXE) Specification 2.1, September 1999 | [PDF](https://wiki.cs.umbc.edu/images/3/3d/Pxespec.pdf) |
