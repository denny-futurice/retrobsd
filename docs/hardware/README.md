# Hardware documentation

Manuals the port's machine-dependent code is written against (M7). None of
them may be redistributed (D57), so they are not in git: this index links
to them and says what the port uses from each. `fetch.sh` downloads them
into `pdf/` (gitignored) and makes a searchable text copy of each:

```shell
docs/hardware/fetch.sh      # needs wget; pdftotext (poppler-utils) for the .txt
```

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
