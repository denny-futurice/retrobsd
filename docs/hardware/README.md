# Hardware documentation

Manuals the port's machine-dependent code is written against (M7). None of
them may be redistributed (D57), so they are not in git: this index links
to them and says what the port uses from each. `fetch.sh` downloads them
into `pdf/` (gitignored) and makes a searchable text copy of each:

```shell
docs/hardware/fetch.sh      # needs wget; pdftotext (poppler-utils) for the .txt
AMIGA_DEVCD=/mnt docs/hardware/fetch.sh   # also copy the Amiga HRM and RDB docs from the CD
```

Manuals that are not public (D59) cannot be downloaded: place them in
`pdf/` under the listed name and `fetch.sh` checks them and makes the text
copy.

Then read or grep `docs/hardware/pdf/<name>.txt`, and cite the manual by
name and section (for example "MC68030UM 8.4"). The text of MC68030UM is
OCR of a scan: words are sometimes split (`T r a n s l a t i o n`), so
grep for short fragments or section numbers.

## CPU

| Manual | Edition | Pages | Licence |
|---|---|---|---|
| [MC68030UM](https://www.nxp.com/docs/en/reference-manual/MC68030UM.pdf): MC68030 Enhanced 32-Bit Microprocessor User's Manual | Third edition (MC68030UM/AD Rev 2), Motorola | 599 | All rights reserved, no reproduction without written permission |
| [MC68000UM](https://www.nxp.com/docs/en/reference-manual/MC68000UM.pdf): M68000 8-/16-/32-Bit Microprocessors User's Manual | Ninth edition, Motorola 1993 | 189 | © Motorola, no permission granted |
| [M68000PRM](https://www.nxp.com/docs/en/reference-manual/M68000PRM.pdf): M68000 Family Programmer's Reference Manual (includes CPU32) | Motorola 1992 | 646 | © Motorola, no permission granted |
| [MC68881UM](https://www.nxp.com/docs/en/reference-manual/MC68881UM.pdf): MC68881/MC68882 Floating-Point Coprocessor User's Manual | Second edition, Motorola/Freescale 1989 | 409 | All rights reserved, no reproduction without written permission |

NXP (formerly Freescale, formerly Motorola Semiconductor) hosts all four.

### MC68030UM: what the port uses

- **2 Data organization and addressing, 3 Instruction set summary:** the
  CPU programming model; `startup.S`, `locore.S` and the libc machine layer.
- **4 Processing states:** supervisor and user mode, the status register
  and the vector table (`sys/m68k/virt/kernel.ld`, `startup.S`).
- **6 On-chip cache memories:** the instruction and data caches and the
  `CACR`/`CAAR` registers (`startup.S` clears and disables them, D34;
  enabling them needs flushing on exec and swap-in).
- **7 Bus operation:** bus error and retry cycles; background for the
  board drivers (M10).
- **8 Exception processing:** 8.1 the exception sequence, 8.2 bus fault
  recovery, 8.3 coprocessor considerations, 8.4 the stack frame formats
  (`trap.c`, `rte`, signal delivery). QEMU does not emulate bus/address
  error frames or `rte` format errors (D25): this section is the
  reference for that code until M11.
- **9 Memory management unit:** 9.1 translation tables, 9.3 transparent
  translation (`TT0`/`TT1`), 9.4 the ATC, 9.5 table details, 9.7 the
  registers (`CRP`, `SRP`, `TC`, `MMUSR`) and `PMOVE`/`PTEST`/`PFLUSH`;
  for the memory models (M8) and virtual memory (M12). QEMU has no 68030
  PMMU (D25).
- **10 Coprocessor interface:** how the CPU drives the 68881/68882.
- **Appendix A M68000 family summary:** instruction encodings.

### MC68000UM: what the port uses

The 68000/68010 manual fills gaps in MC68030UM, whose text is a noisy
scan: it is clean text, and describes the family-wide behaviour that the
'030 manual only summarises.

- **2 Introduction:** the user and supervisor programmer's models, the
  status register, data organization and the instruction set summary.
- **3 Signal description:** 3.5 interrupt control (`IPL`, autovectors) and
  3.7 M6800 peripheral control (`E`, `VPA`, `VMA`): the slow cycles the
  Amiga CIAs and the Atari MFP/ACIAs use (M10).
- **6 Exception processing:** 6.1 privilege modes, 6.2 vectors, kinds,
  priorities and stack frames, 6.3 each exception in turn (interrupts,
  uninitialized and spurious interrupts, traps, illegal and unimplemented
  instructions, privilege violations, tracing, bus and address errors),
  6.4 `rte` on the MC68010 (the format word the '030 frames extend).
- Not used: the 8-/16-bit bus timing, instruction timing, electrical and
  ordering sections (4, 5, 7-11) and appendix A (MC68010 loop mode).

### M68000PRM: what the port uses

The family instruction reference: the CPU manuals only summarise the
instructions, this one gives each with its operation, condition codes,
the processors that have it and its encoding. Clean text.

- **1 Introduction:** the user, FPU and supervisor programming models
  (`VBR`, `SFC`/`DFC`, `CACR`, the '030 MMU registers).
- **2 Addressing capabilities:** the effective address encodings and the
  extension words.
- **4, 5 and 6:** the integer, floating-point and supervisor instructions
  (`movec`, `moves`, `rte`, `stop`, `pmove`, `ptest`, `pflush`,
  `fsave`/`frestore`), for hand-written assembly and reading disassembly.
- **8 Instruction format summary:** the opcode map, for decoding faulting
  instructions and for the native assembler (M17).
- **Appendix A:** A.3 the MC68030 instruction set and addressing modes,
  A.5 the MC68881/MC68882 ones: what the 68030 build may use.
- **Appendix B:** exception vector assignments and stack frames for the
  whole family, and the floating-point state frames.
- Not used: 7 (CPU32) and appendix C (S-records).

### MC68881UM: what the port uses

- **2 Programming model, 3 Operand data formats:** `FP0`-`FP7`, `FPCR`,
  `FPSR`, `FPIAR` and the extended-precision format (the libm and the
  `double` precision notes in D44).
- **4 Instruction set:** the FPU instructions GCC emits with `-m68881`.
- **5.2 Systems programming:** 5.2.1 state frame sizes, 5.2.2 exception
  handler code, 5.2.4 detecting the coprocessor (the FPU is mandatory, D12; `machdep.c`
  reads its type from the bootinfo).
- **6 Exception processing:** 6.1 the FPU-detected exceptions (BSUN, SNAN,
  operand error, overflow, underflow, divide by zero, inexact) and their
  recovery, 6.2 the CPU-detected ones (F-line, protocol violations,
  format errors), 6.4 context switching with `FSAVE`/`FRESTORE` and the
  state frames. QEMU emulates neither FPU exceptions nor
  `fsave`/`frestore` frames (D25).
- **7 Coprocessor interface:** the protocol behind 6.2.

## Amiga

| Manual | Edition | Source | Licence |
|---|---|---|---|
| Amiga Hardware Reference Manual (HRM) | 3rd edition (Addison-Wesley 1991, ISBN 0-201-56776-8), AmigaGuide-to-HTML version | Amiga Developer CD v2.1, `Reference/HTML/Hardware_Manual.html` | "Copyright (c) 1985-1999 Amiga, Inc. All Rights Reserved" (the CD's `COPYRIGHTS` file) |

There is no public download, so `fetch.sh` copies it from a mounted
Developer CD (`AMIGA_DEVCD`, D58) into `amiga-hrm/` (gitignored): open
`amiga-hrm/Hardware_Manual.html` in a browser, or grep
`amiga-hrm/Hardware_Manual.txt`, which has every page as text under a
`==== nodeXXXX: title` line. Cite it as "HRM" with the chapter or
appendix and the page title, for example "HRM 7 / Interrupts / Interrupt
Control Registers". Three links into the CD's other manuals (Devices,
Libraries) are not copied and do not resolve.

### HRM: what the port uses

The manual covers the A1000, A500, A2000 and A3000 with the Original and
Enhanced Chip Sets (OCS/ECS), and Zorro II/III.

- **7 System control hardware:** Interrupts (`INTENA`/`INTREQ`, the
  mapping of the chip interrupts onto the 68000 levels, the NMI) and DMA
  Control (`DMACON`), for the interrupt and clock code (M9); Reset and
  Early Startup Operation (the ROM overlay at address 0, for the loader).
- **8 Interface hardware:** Serial I/O Interface (Paula's UART:
  `SERPER`, `SERDAT`, `SERDATR`), the early polled console and the TTY
  driver (M9, M10); The Keyboard and Floppy Disk Controller as background.
- **A, B Register summaries:** the custom chip registers by name and by
  address.
- **C Enhanced Chip Set:** the ECS registers (`BEAMCON0`, `DENISEID`).
- **D System memory maps:** the A1000/A500/A2000 and A3000 maps (chip RAM,
  the CIAs, the custom chips, the ROM): the board's `kernel.ld` and
  memory layout (M9).
- **F 8520 Complex Interface Adapters:** the register map, the timers
  (a clock interrupt source), the time-of-day counters, the interrupt
  control register (`ICR`) and the serial shift register (keyboard).
- **G Keyboard interface:** the keyboard protocol and keycodes, for the
  console on screen (M10).
- **I Hardware example include file:** `hw_examples.i`, the register
  offsets as assembler equates.
- **K Zorro expansion bus:** Zorro II/III and AUTOCONFIG, for finding
  expansion RAM and boards.
- Not used: the display, sprite, audio and blitter chapters (2-6) and the
  connector and pin appendices (E, H, J), except as background for the
  screen console.

Not covered by the HRM; the WD33C93, Gayle, Fat Gary, Ramsey and the
Rigid Disk Block are below. The rest has no manual here (AGA is not
needed); [netbsd-references.md](netbsd-references.md) maps these parts to
the NetBSD sources used instead (D60):
- the SCSI DMA chips (DMAC in the A2091, SDMAC in the A3000): no public
  documentation found, NetBSD's `ahscreg.h` is the register reference;
- the battery-backed clocks (MSM6242B, RP5C01): NetBSD's clock drivers;
- Super Buster (the Zorro III bus controller): needed only for a Zorro III
  card (M16, M18); AutoConfig is in HRM appendix K and NetBSD's `zbus.c`.
  The A3000 interrupt routing comes from the HRM (`INTREQ`), Fat Gary
  (autovectors) and NetBSD's `ahsc.c` (SCSI on level 2) (D65);
- 68030 accelerator boards: deferred, unless one is the target.

### WD33C93 SCSI controller

The SCSI controller of the A3000 and the A2091/A590 (with Commodore's
DMA chip in front of it, not covered here), for the disk driver (M10).
Western Digital data sheets, downloaded by `fetch.sh` into `pdf/` from
ardent-tool.com; they carry no licence and are not committed (D57).

| Manual | Edition | Pages | Text |
|---|---|---|---|
| [WD_WD33C93B](https://ardent-tool.com/datasheets/WD_WD33C93B.pdf): WD33C93B Enhanced SCSI Bus Interface Controller | Advance Information, 12/10/90 | 77 | OCR, with errors in the bit tables |
| [WD_WD33C93A](https://ardent-tool.com/datasheets/WD_WD33C93A.pdf): WD33C93A SCSI Bus Interface Controller | 12-12-90 | 65 | None (scan only) |

Use the B data sheet. Its 1.3 says the 33C93B is completely backward
compatible with the 33C93A unless the Really Advanced Features (RAF) bit
in the OWN ID register is set, and it documents both chips' modes:

- **1.3 Differences between the 33C93A and 33C93B,** and **4.3 33C93B
  specific features:** 4.3.1 Advanced Features (A and B, `EAF`), 4.3.2
  Really Advanced Features (`RAF`; mostly B only).
- **3 Registers:** the indirect register file (ADDRESS, then DATA), the
  AUXILIARY STATUS, SCSI STATUS and COMMAND registers, and the reset
  conditions (3.2).
- **4 Commands:** the level I commands and the level II and combination
  commands (Select-and-Transfer).

Caveats:
- The OCR is a search aid only: check register bits against the page
  image (in 3.1.1, bit 6 reads "BitS", and LCI and INT are labelled
  "DATA BUFFER READY").
- Machines have the original 33C93, the A or the B. Write the driver to
  the A's behaviour and leave the B-only features off (RAF, Fast SCSI
  `FSS`, FIFO `FFE`). NetBSD's `sys/dev/ic/wd33c93.c` tells them apart
  after a reset: the SCSI STATUS value (00 for the 33C93, 01 with
  advanced features), then whether the B-only QUEUE TAG register holds
  a written value.
- The B data sheet is preliminary ("Advance Information").

### Gayle gate array (IDE)

Commodore's specification of Gayle, the gate array of the A600 (then
called the A300) and, in a later revision, the A1200: address decoding,
the IDE interface, the PCMCIA ("credit card") slot and Gayle's own
registers. Not needed for an A3000 (no Gayle); the A4000's IDE at
`0xDD2020` is a different interface, not covered here.

| Manual | Edition | Pages | Text | Source |
|---|---|---|---|---|
| `gayle`: GAYLE Specification, Gate array for A300/A500+ | July 10, 1991 | 17 | OCR, usable | Not public (D59): place it in `pdf/` by hand; `fetch.sh` checks it |
| [Gayle_Gate_Array_Specifications](https://archive.org/download/gayle-gate-array-specifications/Gayle_Gate_Array_Specifications.pdf): the same, "A300/A500++" | June 24, 1991 | 14 (+ cover) | None (scan only) | archive.org, downloaded by `fetch.sh` |

Both are Commodore internal documents ("1990 CBM" part marking), with no
licence, and are not committed (D57). Use the July revision; the June one
has the same sections 1-17 but lacks the register pages (19 below).

What the port uses (July revision, page numbers of the document):
- **7 IDE hard drive (page 7):** the two chip-select windows and the 8/16
  bit timing ranges at `0xDA0000`-`0xDA7FFF`.
- **7.3 IDE register map (page 8):** the drive's `DA0`-`DA2` on `A2`-`A4`,
  so the ATA registers are 4 bytes apart.
- **19 GAYLE registers (pages 13-14):** `0xDA8000` status (the IDE
  interrupt line, card detect), `0xDA9000` change (bits latch until a 0
  is written), `0xDAA000` interrupt enable (see the caveats for the IDE level),
  `0xDAB000` configuration. Each is a byte at the even address: the
  document's bits 15-8 are bits 7-0 of that byte.
- **17 Memory map (page 15):** the A600 address map, including the real
  time clock at `0xDC0000`.

Caveats, against NetBSD (`sys/arch/amiga/dev/wdc_amiga.c` 1.43,
`sys/arch/amiga/amiga/gayle.h`), which drives the shipped A600/A1200
(D60: hardware is checked against NetBSD, not Linux):
- The IDE register map differs from 7.3. NetBSD maps the command block at
  `0xDA0002 + 4 * n` (n = 0-7, the data register at n = 0) and the
  control register (3F6) at `0xDA0002 + 4 * 0x406 = 0xDA101A`: the two
  windows are swapped, and the 8-bit registers are on the +2 byte lane,
  compared with the specification. Trust the shipped hardware (and the
  emulator) over 7.3.
- The `0xDAA000` text says bit 15 enables "an int3" for IDE while the
  register diagram says "int2 enable"; NetBSD takes the IDE interrupt at
  level 2 (`isr_ipl = 2`). Check on the emulator.
- Both documents are drafts ("Insert pinout here", open questions to
  "George"); the timing diagrams are not legible in the OCR.

### Fat Gary and Ramsey (A3000/A4000 system chips)

Commodore's specifications of the two gate arrays on the A3000 and A4000
motherboards: Fat Gary (address decoding, bus timeout, reset and the
interrupt master switch) and Ramsey (the DRAM controller for motherboard
fast RAM, with the SCSI DMA address counters). Both are chapter 6 extracts
of the A4000 Service Manual, downloaded by `fetch.sh` into `pdf/` from
megaburken.net; they carry no licence and are not committed (D57).

| Manual | Pages | Text |
|---|---|---|
| [390540-02_Gary_specification](https://megaburken.net/~patrik/A3000/390540-02_Gary_specification.pdf): FAT GARY Chip Specification | 13 (6-45 to 6-57) | None (scan only, legible) |
| [390541-0x_Ramsey_specification](https://megaburken.net/~patrik/A3000/390541-0x_Ramsey_specification.pdf): RAMSEY Chip Specification | 14 (6-29 to 6-42) | None (scan only, legible) |

What the port uses (the manual's page numbers; PDF page = 6-xx minus 44
for Gary, minus 28 for Ramsey):

- **Gary, address decoding (6-48 to 6-54):** ROM at `0xF80000` (and at 0
  while `OVL` is set after reset), chip RAM `0x000000`-`0x1FFFFF`, custom
  chips `0xDFC000`-`0xDFFFFF` (also seen at `0xC00000`), CIAs at
  `0xBFE000` (CIA0, odd bytes) and `0xBFD000` (CIA1, even bytes), the
  clock at `0xDC0000` (4 bits, odd word addresses), the SCSI/DMA
  controller at `0xDD0000`-`0xDD3FFF`, the FPU in CPU space and the local
  bus slot at `0x08000000`-`0x0FFFFFFF`. All of these are uncached.
- **Gary, bus timeout (6-54, 6-55):** byte registers at `0xDE0000` (bit 7:
  write 0 for a DSACK timeout after about 9 µs, the default, 1 for a bus
  error after about 250 ms; read: 1 if a timeout happened), `0xDE0001`
  (bit 7: 1 disables the timeout) and `0xDE0002` (bit 7: power-up detect).
  With the default DSACK mode an access to nothing completes with
  garbage instead of a bus error; the kernel's bus-error probing (D25)
  needs BERR mode.
- **Gary, autovector and interrupts (6-56):** interrupt acknowledge
  cycles are autovectored; a register at offset `0x09A` in
  `0xDF8000`-`0xDFBFFF` (bit 15, write 0) disables all interrupts to the
  CPU, alongside Paula's `INTENA`.
- **Ramsey, control register (6-32, 6-33):** a byte at `0xDE0003`: page
  mode, burst mode, wrap, RAM size and width (or Skip on the -07), and the
  refresh rate; writes take effect at the next refresh. Version register
  at `0xDE0043` (`0x0D` for -04, `0x0F` for -07).
- **Ramsey, memory map (6-33):** motherboard fast RAM ends at
  `0x07FFFFFF` and grows down (`0x07C00000` for 1 MB DRAMs per bank,
  `0x07000000` for 16 MB), so memory sizing works down from there.
- **Ramsey, page mode check and DMA (6-34, 6-35):** the procedure for
  detecting static-column DRAM before enabling page or burst mode, and the
  32-bit DMA address counter at `0xDD000C` used by the SCSI DMA.

Caveats:
- Gary's description says "used in the A4000" but also decodes the
  A3000's local bus slot and SCSI DMA controller; check the A4000 map
  (IDE at `0xDD2020` in the same range) against NetBSD (D60) and the
  emulator.
- Ramsey's bit table lists bit 4 twice (RAM width on the -04, Skip on the
  -07), and the -04 and -07 differ in DMA counter alignment (6-35).
- The timing diagrams are rotated scans and only partly legible.

### Rigid Disk Block (RDB)

The Amiga's hard disk partition format (M10), from the same CD and
licence. `fetch.sh` copies it into `amiga-rdb/` (gitignored):

| File | Source on the CD | What it is |
|---|---|---|
| `RKM_Devices_11_RDB.txt` | `Reference/HTML/Devices_Manual_guide/node0079`-`007E`: ROM Kernel Reference Manual: Devices, 3rd edition, 11 SCSI Device | RigidDiskBlock - Fields and Implementation, How A Driver Uses RDB, Alien Filing Systems; Amiga BootStrap, Bootblock Booting, Bootpoint Booting (as text, like the HRM) |
| `hardblocks.h` | `NDK/NDK_3.5/Include/include_h/devices/` (V44.2, 1999) | The block structures: `RigidDiskBlock` (`RDSK`), `BadBlockBlock` (`BADB`), `PartitionBlock` (`PART`), `FileSysHeaderBlock` (`FSHD`), `LoadSegBlock` (`LSEG`), `RDB_LOCATION_LIMIT` |
| `filehandler.h` | `NDK/NDK_3.5/Include/include_h/dos/` | `DosEnvec`, the partition geometry and `DosType` in `pb_Environment` |
| `HardBlocks.txt` | `NDK/NDK_1.3/Read-Me1.3/HardBlocks` (Commodore-Amiga 1988) | The original specification, field by field: checksums, block linking, the recommended disk layout |

What the port uses:
- **Finding the partitions:** scan the first `RDB_LOCATION_LIMIT` (16)
  blocks for `RDSK`, check the checksum (the longs in `SummedLongs` sum
  to zero), then follow `rdb_PartitionList` through the `PART` blocks.
  Every on-disk field is a big-endian long; block numbers of
  `0xffffffff` end a list.
- **Partition geometry:** `DosEnvec` (`de_LowCyl`, `de_HighCyl`,
  `de_Surfaces`, `de_BlocksPerTrack`, `de_SizeBlock`) gives the start
  and size; `de_DosType` identifies the filesystem, so the RetroBSD root
  and swap partitions need their own `DosType` values. NetBSD uses
  `NBR`, `NBS` and `NBU` (root, swap, user) with the filesystem type in
  the fourth byte (`DOST_*` in its `sys/sys/disklabel_rdb.h`, with the
  RDB structures again).
- **Booting (M9 loader):** the BootStrap pages describe bootblock and
  bootpoint booting from an RDB disk, an alternative to starting the
  kernel loader as an AmigaDOS program.
- Not used: `FSHD`/`LSEG` (AmigaDOS filesystems loaded from the disk) and
  `filesystem.resource`, except to leave them intact.

## Atari TT030

Atari's TT030 documentation and the data sheets of its chips, for the
TT030 only (not the Falcon or the ST). `fetch.sh` downloads them into
`pdf/atari/` from archive.org, bitsavers, info-coach.fr and (for the
Zilog specification, since zilog.com refuses scripts) the Wayback Machine.
All are vendor or Atari copyright with no licence and are not committed
(D57). Where a document exists as both a scan and an Internet Archive OCR
version, the OCR version (`_text`) is used. The page numbers below are PDF
pages.

| Manual | Edition | Pages | Text |
|---|---|---|---|
| `Atari_TT030_Hardware_Reference_Manual_1990-06_Toolkit_B1-90a`: Atari TT030 Hardware Reference Manual | June 1990 (Toolkit B1-90a) | 34 | OCR, fair; tables garbled |
| `TT030_Companion_1_Developers_Notes_rearc`: The TT030 Companion, Developer's Notes | Later printing (says 68882), undated | 20 | OCR, fair |
| `The_Atari_TT030_Companion_Developers_Notes_undated_text`: the same, earlier printing | Preliminary, undated (says 68881) | 16 | OCR, good |
| `TT030_TOS_Release_Notes_3rd_Edition_Sep_6_1991_text`: TT030 TOS Release Notes | Third edition, 6 September 1991 | 32 | OCR, many typos |
| `Atari_VME_Expansion_for_TT030_and_MegaSTE_Products_Jul_19_1991_text`: VME Expansion for TT030 and Mega STE | V1.1, 19 July 1991 | 4 | OCR, good |
| `Atari_ST_Engineering_Hardware_Specification_1986-01-07_Toolkit_B1-50`: Engineering Hardware Specification of the Atari ST | 7 January 1986 | 38 | OCR, fair |
| `Atari_Hitchhikers_Guide_to_the_BIOS_1990-03-05_Toolkit_B1-30`: A Hitchhiker's Guide to the BIOS | Rev 1.1, 5 March 1990 | 78 | OCR, fair |
| `Atari_GEMDOS_Reference_Manual_1990-03-07_Toolkit_B1-20`: GEMDOS Reference Manual | 4 April 1986 | 46 | OCR, fair |
| `Atari_Pexec_Cookbook_1991-09-06_Toolkit_B1-21`: Pexec Cookbook | Third edition, 6 September 1991 | 24 | OCR, good |
| `AHDI_3.00_Release_Notes_Apr_18_1990_text`: AHDI 3.00 Release Notes | 18 April 1990 | 20 | OCR, fair; offsets garbled |
| `Atari-Compendium`: The Atari Compendium (Scott D. Sanders) | 1992 draft cover, 1994 text; marked "Not for Public Distribution" | 842 | Native |
| `MC68901_Multi-Function_Peripheral_Jan84`: MC68901 MFP | Advance Information, Motorola January 1984 | 52 | OCR, good |
| `SP-1051_NCR_5380-53C80_SCSI_Interface_Chip_Design_Manual_Mar86`: NCR 5380/53C80 SCSI Interface Chip Design Manual | SP-1051, March 1986 | 61 | OCR, good |
| `ZiLOG_SCC_ESCC`: Zilog SCC/ESCC User's Manual | © 1998 | 315 | Native |
| `PS011708-0115_Zilog_Z80C30_Z85C30_Product_Specification`: Z85C30 product specification | PS0117 rev 08, January 2015 | 84 | Native |
| `MC146818_datasheet_revision_D`: MC146818 real-time clock plus RAM | Revision D, Motorola 1988 | 22 | Native |
| `Motorola_MC6850_ACIA_1985_text`: MC6850 ACIA | Motorola, 1985 | 12 | OCR, good |
| `Intelligent_Keyboard_ikbd_Protocol_Feb_26_1985_text`: Intelligent Keyboard (ikbd) Protocol | 26 February 1985 | 22 | OCR, good |
| `WD1772_text`: WD1770/1772 floppy disk controller | Preliminary | 18 | OCR, poor |

What the port uses:

- **TT HW manual p.21-23, memory map:** ST RAM and ROM in
  `0x00000000`-`0x00EFFFFF` (cacheable; ROM at `0x00E00000`), I/O in
  `0x00FF8000`-`0x00FFFFFF` (not cacheable, also seen at `0xFFFF8000`),
  TT RAM from `0x01000000` (up to 16 MB), VME A24 at `0xFE000000` and A16
  at `0xFEFF0000`. The first 2 KB of RAM and the I/O area are
  supervisor-only: user access is a bus error.
- **TT HW p.9, bus timer:** an access that is not terminated within
  16 µs is a bus error, so the kernel's bus-error probing (D25) works
  without a setup step.
- **TT HW p.8-9, 27, 29-30, interrupts:** level 6 is the two MFPs
  (vectored from each MFP's vector register), level 5 the SCC (vectored),
  levels 4 (VSYNC), 2 (HSYNC) and 1 (SCU) are autovectored, level 7 is VME
  `SYSFAIL`. The SCU masks at `0xFF8E01`/`0xFF8E0D` are cleared at reset.
  The table on p.29-30 gives each MFP input: on the second MFP, `GPIP7` is
  the 5380, `GPIP6` the RTC (cleared by reading RTC register C) and `GPIP5`
  the SCSI DMA.
- **TT HW p.9-11, 25, DMA:** the SCSI DMA controller at `0xFF8700`
  (pointer, count, residue and control on odd bytes) reaches ST and TT
  RAM but not VME; the ACSI/floppy DMA at `0xFF8604`-`0xFF860D` reaches
  ST RAM only, so disk buffers in TT RAM need bounce buffers. The 5380
  must not be used in block-mode DMA, and the Developer's Notes p.2 say
  the caches must be invalidated after DMA.
- **MC68901 sections 3-6:** the MFP's interrupt registers, vector register
  and end-of-interrupt modes, the timers (clock tick, M9) and the USART
  (serial console). Both MFPs are clocked at 2.4576 MHz (TT HW p.15).
- **NCR 5380 sections 6, 8, 10:** the registers (at `0xFF8781`, odd
  bytes), interrupts and DMA modes for the disk driver (M10).
- **Z85C30 (UM0109 1998 edition and PS0117):** the SCC at `0xFF8C81`-
  `0xFF8C87` as a second console option; PCLK is 8 MHz (TT HW p.13-14).
- **MC146818 p.11-16:** the RTC behind the register/data ports at
  `0xFF8961`/`0xFF8963`; its 50 bytes of RAM are the TT's NVRAM.
- **MC6850 and ikbd protocol:** the keyboard ACIA at `0xFFFC00`, 7812.5
  bit/s (TT HW p.16).
- **AHDI release notes p.3-7:** the root sector partition table (four
  12-byte entries at `0x1C6`, `GEM`/`BGM`/`XGM` ids, big-endian) for M10.
- **Pexec Cookbook p.5-9, GEMDOS Reference p.40-42:** the `.PRG` header,
  fixups and flags, if the kernel loader (M9) is a TOS program.
- **Hitchhiker's Guide p.32-38:** TOS system variables a loader reads
  (`phystop` at `0x42E`, `_p_cookies`); TT RAM size is at `0x5A4` when
  `0x5A8` holds `0x1357BD13` (NetBSD `sysinfo.c`).
- **ST Engineering HW Spec p.20-23, 29-31:** ACSI and floppy DMA
  programming, if ACSI or the floppy is used.

Caveats:
- The TT HW manual contradicts itself on the SCC port B ring indicator:
  p.14 says second MFP `GPIP6`, the p.30 table and the Compendium say
  `GPIP3` (`GPIP6` is the RTC). Use `GPIP3`.
- The TT HW memory map (p.21) shows only 4 MB of TT RAM; p.4 and the
  Developer's Notes say up to 16 MB.
- The GEMDOS Reference p.40 puts the start of text at `0x1E`; it is
  `0x1C` (Pexec Cookbook p.5).
- TT HW p.8 says the motherboard's IRQ5/IRQ6 cannot be masked in the
  SCU; the VME document p.2 says all interrupts can be.
- No Atari document describes the ACSI DMA chip beyond the ST
  specification. The 5380, MFP and SCC are documented; what the TT adds
  around them is only in the TT HW manual and NetBSD
  ([netbsd-references.md](netbsd-references.md)).
- EmuTOS is GPL and is not a reference (D60); Hatari may be read for
  emulator behaviour only.
