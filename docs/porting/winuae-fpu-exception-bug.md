# WinUAE bug report: a pending 68881/68882 FPU exception starts its handler at the second word

Draft for upstream (https://github.com/tonioni/WinUAE). Found while
validating RetroBSD's 68030 port on WinUAE (M11, D98).

## Summary

On a 68020 or 68030 with a 68881 or 68882, when an enabled FPU arithmetic
exception (for example divide by zero with FPCR DZ set) is taken as a
pre-instruction exception at the next FPU instruction, the exception frame
is correct, but the CPU does not execute the handler's first instruction:
it starts with the second word of the handler, while the PC still points
at the handler's start. The rest of the handler runs out of step: the
words decoded as instructions and the PC no longer match.

Only CPU modes that emulate prefetch fail (`cpu_compatible=true`,
including cycle-exact and memory-cycle-exact). The fast CPU core and
the 68040 work. Other exceptions taken the same way (a `trap #0` in the
reproduction below) work.

Real hardware runs the handler from its first instruction (MC68030UM
section 8.1, MC68881UM section 5.1 and 6.1.6: a pre-instruction exception
frame, then the handler at the vector's address).

## Environment

- WinUAE 6.1.1, Unix port, built from `tonioni/WinUAE` commit `91fade10`
  (2026-12-09, "Bump version"), on Debian Linux amd64. Not tried on
  Windows, but the code involved is the shared CPU and FPU core.
- No Kickstart and no AmigaOS: the reproduction is its own 512 KB ROM.
- FPU exceptions need `fpu_softfloat=true`; with the host FPU, WinUAE
  raises no FPU arithmetic exceptions, so the bug does not show.

## Reproduction

Three files: `fpubug.S` (the ROM), `fpubug.uae` (the configuration) and
the commands to build and run it. The GNU binutils for m68k are needed
(Debian: `binutils-m68k-linux-gnu`); any m68k assembler will do with small
syntax changes.

The ROM sets its own vector table, then takes two exceptions whose handlers
are four one-word instructions (`moveq #1,d1` ... `moveq #4,d4`) and an
absolute jump back to the test:

1. `trap #0`, as a control;
2. an enabled divide by zero (`fdiv.l #0,fp0` with FPCR DZ set), taken as
   a pre-instruction exception (vector 50) at the next FPU instruction,
   an `fnop`.

It prints the registers each handler set to the serial port and turns the
screen green if both handlers set `1 2 3 4`, red if not, or magenta on an
unexpected exception.

### fpubug.S

```asm
| fpubug.S: WinUAE, 68030 + 68881: a pending FPU exception starts its
| handler out of step.
|
| Runs as a 512 KB Kickstart ROM at 0xf80000, without AmigaOS.  It takes
| two exceptions whose handlers are four one-word instructions, each
| setting a register, and an absolute jump back:
|   trap #0 (control)                                  markers in d1-d4
|   an enabled divide by zero, taken as a pre-instruction exception at
|   the next FPU instruction (vector 50, MC68881UM 6.1.6)  markers in d1-d4
| Each prints its markers to the serial port; the screen turns green if
| all are 1 2 3 4, red if not, magenta on an unexpected exception.
|
| Build: m68k-linux-gnu-as -mcpu=68030 -m68881 fpubug.S -o fpubug.o
|        m68k-linux-gnu-ld -Ttext=0xf80000 fpubug.o -o fpubug.elf
|        m68k-linux-gnu-objcopy -O binary --pad-to 0x1000000 fpubug.elf fpubug.rom

    .equ    CUSTOM, 0xdff000
    .equ    SERDATR, 0x018
    .equ    SERDAT, 0x030
    .equ    SERPER, 0x032
    .equ    DMACON, 0x096
    .equ    INTENA, 0x09a
    .equ    INTREQ, 0x09c
    .equ    COLOR00, 0x180
    .equ    VECTORS, 0x1000         | vector table in chip RAM
    .equ    STACK, 0x8000

    .text
    .globl  _start
_start:
    .long   STACK                   | reset SSP
    .long   go                      | reset PC

go: move.w  #0x2700,%sr
    lea     CUSTOM,%a5
    move.w  #0x7fff,INTENA(%a5)
    move.w  #0x7fff,INTREQ(%a5)
    move.w  #0x7fff,DMACON(%a5)
    move.b  #3,0xbfe201             | CIA-A DDRA: OVL and LED outputs
    move.b  #2,0xbfe001             | OVL off: chip RAM at 0
    lea     STACK,%sp
    moveq   #0,%d0
    movec   %d0,%cacr               | caches off
    move.w  #372,SERPER(%a5)        | 9600 baud (PAL)
    lea     VECTORS,%a0             | every vector to "unexpected"
    move.w  #255,%d0
1:  move.l  #unexpected,(%a0)+
    dbra    %d0,1b
    lea     VECTORS,%a0
    move.l  #trap_handler,32*4(%a0)
    move.l  #fpe_handler,50*4(%a0)
    movec   %a0,%vbr
    lea     msg_banner,%a0
    jsr     puts
    moveq   #0,%d7                  | failures

    | control: an ordinary exception
    bsr     clear
    trap    #0
trap_back:
    lea     msg_trap,%a0
    jsr     markers

    | an enabled divide by zero, taken at the next FPU instruction
    bsr     clear
    fmove.l #0x400,%fpcr            | DZ enabled
    fmove.l #1,%fp0
    fdiv.l  #0,%fp0
    fnop                            | vector 50 is taken here
    bra     unexpected
fpe_back:
    lea     null,%a0
    frestore (%a0)                  | FPU reset
    lea     msg_fpe,%a0
    jsr     markers

    tst.l   %d7
    bne.s   fail
    lea     msg_pass,%a0
    jsr     puts
    move.w  #0x0f0,COLOR00(%a5)     | green
    bra.s   halt
fail:
    lea     msg_fail,%a0
    jsr     puts
    move.w  #0xf00,COLOR00(%a5)     | red
halt:
    bra.s   halt

trap_handler:
    moveq   #1,%d1                  | first word of the handler
    moveq   #2,%d2
    moveq   #3,%d3
    moveq   #4,%d4
    lea     STACK,%sp
    jmp     (trap_back).l

fpe_handler:
    moveq   #1,%d1                  | first word of the handler
    moveq   #2,%d2
    moveq   #3,%d3
    moveq   #4,%d4
    lea     STACK,%sp
    jmp     (fpe_back).l

unexpected:
    move.w  6(%sp),%d5              | format/vector word
    move.l  2(%sp),%d6              | stacked PC
    lea     STACK,%sp
    lea     msg_unexp,%a0
    bsr     markers
    lea     msg_vec,%a0
    bsr     puts
    move.l  %d5,%d0
    and.l   #0xfff,%d0
    lsr.l   #2,%d0
    bsr     putdec
    lea     msg_pc,%a0
    bsr     puts
    move.l  %d6,%d0
    bsr     puthex
    move.w  #0xf0f,COLOR00(%a5)     | magenta
    bra.s   halt

clear:
    moveq   #0,%d1
    moveq   #0,%d2
    moveq   #0,%d3
    moveq   #0,%d4
    rts

| markers(a0): the title, then d1-d4; counts a failure in d7
markers:
    bsr     puts
    move.l  %d1,%d0
    bsr     putdigit
    move.l  %d2,%d0
    bsr     putdigit
    move.l  %d3,%d0
    bsr     putdigit
    move.l  %d4,%d0
    bsr     putdigit
    move.b  #10,%d0
    bsr     putc
    cmp.l   #1,%d1
    bne.s   1f
    cmp.l   #2,%d2
    bne.s   1f
    cmp.l   #3,%d3
    bne.s   1f
    cmp.l   #4,%d4
    beq.s   2f
1:  addq.l  #1,%d7
2:  rts

| puts(a0): NUL-terminated string
puts:
    move.b  (%a0)+,%d0
    beq.s   1f
    bsr.s   putc
    bra.s   puts
1:  rts

| putdigit(d0): one digit and a space
putdigit:
    add.b   #'0',%d0
    bsr.s   putc
    move.b  #' ',%d0
    bra.s   putc

| putdec(d0): 0-99, then a newline-less return
putdec:
    divu    #10,%d0
    tst.w   %d0
    beq.s   1f
    move.l  %d0,-(%sp)
    add.b   #'0',%d0
    bsr.s   putc
    move.l  (%sp)+,%d0
1:  swap    %d0
    add.b   #'0',%d0
    bra.s   putc

| puthex(d0): eight hex digits and a newline
puthex:
    move.l  %d0,%d5
    moveq   #7,%d6
1:  rol.l   #4,%d5
    move.l  %d5,%d0
    and.l   #15,%d0
    cmp.b   #10,%d0
    bcs.s   2f
    addq.b  #7,%d0
2:  add.b   #'0',%d0
    bsr.s   putc
    dbra    %d6,1b
    move.b  #10,%d0

| putc(d0.b): wait for TBE, write the byte with one stop bit
putc:
    btst    #13-8,CUSTOM+SERDATR
    beq.s   putc
    and.w   #0xff,%d0
    or.w    #0x100,%d0
    move.w  %d0,CUSTOM+SERDAT
    rts

    .align  2
null:       .long   0
msg_banner: .asciz  "fpubug: exception handlers run from their first instruction?\n"
msg_trap:   .asciz  "trap #0 handler (expect 1 2 3 4):        "
msg_fpe:    .asciz  "FPU exception handler (expect 1 2 3 4):  "
msg_unexp:  .asciz  "unexpected exception, markers:           "
msg_vec:    .asciz  "  vector "
msg_pc:     .asciz  ", PC 0x"
msg_pass:   .asciz  "PASS\n"
msg_fail:   .asciz  "FAIL\n"
```

### fpubug.uae

```ini
use_gui=no
kickstart_rom_file=fpubug.rom
chipset=aga
chipset_compatible=A1200
chipmem_size=4
fastmem_size=0
cpu_model=68030
fpu_model=68881
mmu_model=68030
cpu_compatible=true
cpu_24bit_addressing=false
cpu_cycle_exact=false
nr_floppies=0
unix.serial_port=serial.txt
fpu_softfloat=true
```

### Build and run

```sh
m68k-linux-gnu-as -mcpu=68030 -m68881 fpubug.S -o fpubug.o
m68k-linux-gnu-ld -Ttext=0xf80000 fpubug.o -o fpubug.elf
m68k-linux-gnu-objcopy -O binary --pad-to 0x1000000 fpubug.elf fpubug.rom
winuae -f fpubug.uae      # quit after a second or two
cat serial.txt
```

On Windows, replace `unix.serial_port=serial.txt` with a serial port the
output can be read from (for example a TCP port, `serial_port=TCP://0.0.0.0:1234`)
or watch the screen colour.

### Expected output

```
fpubug: exception handlers run from their first instruction?
trap #0 handler (expect 1 2 3 4):        1 2 3 4
FPU exception handler (expect 1 2 3 4):  1 2 3 4
PASS
```

### Actual output

```
fpubug: exception handlers run from their first instruction?
trap #0 handler (expect 1 2 3 4):        1 2 3 4
FPU exception handler (expect 1 2 3 4):  0 2 3 4
FAIL
```

`moveq #1,d1`, the FPU exception handler's first instruction, did not
run. The WinUAE log has `FPU ARITHMETIC EXCEPTION (50)` with the `fnop`'s
PC, and the exception frame (format 0, vector 50, the `fnop`'s PC) is right.

## Configurations tried

All with `fpu_softfloat=true`, the configuration above changed as listed:

| Change from `fpubug.uae` | Log line | Result |
|---|---|---|
| none | `CPU=68030, FPU=68881 (softfloat), MMU=68030 ... fake prefetch` | FAIL `0 2 3 4` |
| `mmu_model=` (no MMU) | `CPU=68030, FPU=68881, MMU=0 ... fake prefetch` | FAIL `0 2 3 4` |
| `fpu_model=68882` | `CPU=68030, FPU=68882 ... fake prefetch` | FAIL `0 2 3 4` |
| `cpu_cycle_exact=true` | `~cycle-exact` | FAIL `0 2 3 4` |
| `cpu_memory_cycle_exact=true` | `~memory-cycle-exact` | FAIL `0 2 3 4` |
| `cpu_model=68020`, `mmu_model=`, `fpu_model=68881` | `CPU=68020, FPU=68881 ... prefetch` | FAIL `0 2 3 4` |
| `cpu_compatible=false` | `CPU=68030, FPU=68881, MMU=68030` | PASS |
| `cpu_model=68040`, `mmu_model=68040`, `fpu_model=68040` | `CPU=68040, FPU=68040 ... fake prefetch` | PASS |
| `fpu_softfloat=false` | `FPU=68881 (host 64b)` | no FPU exception is taken |

(`cpu_model` clears `fpu_model`, so `fpu_model` has to come after it.)

## Consequences

Handlers that start with an instruction whose loss is harmless appear to
work, so this is easy to miss. RetroBSD's handler starts with
`clr.l -(sp)` followed by `movem.l d0-d7/a0-a7,-(sp)`. Losing the
`clr.l` leaves the saved register frame 4 bytes off, and the kernel
panics on an exception frame that does not exist. In earlier variants of
the reproduction, a PC-relative `jmp` later in the handler landed 2 bytes
before its target, and a `lea (d16,pc)` was followed by a line-F
exception on its own extension word. The decoded words and the PC no
longer agree.

## Analysis (from reading the source at `91fade10`)

Line numbers are at commit `91fade10`.

1. `fp_exception_pending()` (`fpp.cpp`, line 372) takes a pending
   arithmetic exception by calling `Exception(regs.fp_exp_pend)` and
   returns true. Unlike the other FPU paths that call `Exception()`
   (`fpu_format_error`, `fp_unimp_instruction`, `fp_unimp_datatype`,
   `fpu_op_illg`, `fpu_noinst`, around lines 937-1100), it does not set
   `regs.fp_exception = true`.
2. `Exception()` ends by loading the prefetch for the new PC. On the
   68030 this is `fill_prefetch_030_ntx()` (`newcpu.cpp`, line 10219),
   which fills `prefetch020[]` and then takes the handler's first word into
   `regs.irc` with `get_word_030_prefetch(0)`, which consumes it from
   the queue.
3. The generated opcode functions for the FPU instructions
   (`cpuemu_34.cpp`: `op_f280_34_ff`, line 45446, for FBcc/FNOP;
   `op_f200_34_ff`, line 44925, for the general FPU instructions) call
   `fpuop_bcc()` or `fpuop_arithmetic()` and return early only if
   `regs.fp_exception` is set. Since it is not, they finish like a
   completed instruction and load the next opcode into `regs.irc` with
   `get_iword_mmu030c_opcode_state(0)`. That consumes a second word from
   the queue, which now belongs to the handler.
4. The run loop (`m68k_run_mmu030`, `newcpu.cpp` line 5970; the other
   prefetch loops behave the same) takes the next opcode from `regs.irc`
   with `cpu_compatible`. It is the handler's second word, while the PC is
   the handler's start.

The fast core (`cpu_compatible=false`) reads opcodes at the PC and is
not affected. The 68040 FPU paths were not checked in detail, but the
68040 passes.

## Possible fix (untested)

Set `regs.fp_exception = true` in `fp_exception_pending()` after the
`Exception()` call, like the other FPU exception paths, so that the
opcode functions return without loading `regs.irc` again. The callers
should be checked: for example `fpuop_bcc()` clears `regs.fp_exception`
only after `fp_exception_pending()` returns false, and post-instruction
exceptions (the `fp_exception_pending(false, ...)` calls) also need the
opcode function to skip its final prefetch.
