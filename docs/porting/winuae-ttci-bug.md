# WinUAE bug report: the CI bit of the 68030's TT0/TT1 does not inhibit the caches

Draft for upstream (https://github.com/tonioni/WinUAE). Found while
enabling RetroBSD's 68030 caches on WinUAE's A3000 (M11, D99).

## Summary

On the 68030 with MMU emulation, a transparent translation register (TT0
or TT1) whose CI bit is set does not stop either cache from caching the
range it matches. Data reads and instruction fetches in that range are
still served from the data and instruction caches, so they return stale
values after the memory changes.

Real hardware caches nothing in a range matched by a TT register with CI
set (MC68030UM section 9.7.3: CI "inhibits caching of the matched
accesses", for both caches; TT matching works with translation on or off,
section 9.3). `PTEST` reports these accesses correctly, but the memory
accesses do not follow it.

## Environment

- WinUAE 6.1.1, Unix port, built from `tonioni/WinUAE` commit `91fade10`
  (2026-12-09, "Bump version"), on Debian Linux amd64. Not tried on
  Windows, but the code involved is the shared CPU and MMU core.
- No Kickstart and no AmigaOS: the reproduction is its own 512 KB ROM.
- The data cache is only emulated with `cpu_data_cache=true` (which needs
  `cpu_compatible=true`). The instruction cache is emulated in every
  `cpu_compatible` mode.

## Reproduction

Three files: `ttcibug.S` (the ROM), `ttcibug.uae` (the configuration) and
the commands to build and run it. The GNU binutils for m68k are needed
(Debian: `binutils-m68k-linux-gnu`).

It runs on an A3000 with 16 MB of motherboard fast RAM at `0x07000000`
and makes each cache go stale there. It does this first with no TT
register, then with TT0 and then TT1 matching `0x07xxxxxx` with CI set.
Translation stays off.

### ttcibug.S

```asm
| ttcibug.S: WinUAE, 68030: the CI bit of TT0/TT1 does not inhibit the
| caches.
|
| Runs as a 512 KB Kickstart ROM at 0xf80000, without AmigaOS, on an
| A3000 with 16 MB of motherboard fast RAM at 0x07000000.  It makes each
| 68030 cache go stale, in fast RAM, with no TT register, then with TT0
| and then TT1 matching that RAM with CI set (MC68030UM 9.7.3):
|   data: the data cache on without write allocate, a read in user data
|   space (FC 1), a write in supervisor data space (FC 5), the user read
|   again: 1 is the stale cached value, 2 is memory (MC68030UM 6.1.2)
|   code: "moveq #1,d0; rts" called, patched to moveq #2 and called
|   again with the instruction cache on: 1 is stale, 2 is memory
| With CI, the 68030 caches nothing in the matched range, so both must
| read 2.  The results go to the serial port; the screen turns green if
| the CI rows read 2, red if not, magenta on an unexpected exception.
|
| Build: m68k-linux-gnu-as -mcpu=68030 ttcibug.S -o ttcibug.o
|        m68k-linux-gnu-ld -Ttext=0xf80000 ttcibug.o -o ttcibug.elf
|        m68k-linux-gnu-objcopy -O binary --pad-to 0x1000000 ttcibug.elf ttcibug.rom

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
    .equ    TTSAVE, 0x8000          | pmove operand, in chip RAM
    .equ    DATA, 0x07000100        | in motherboard fast RAM
    .equ    CODE, 0x07000200
    .equ    TT_CI, 0x07008507       | 0x07xxxxxx, E, CI, RWM, any FC
    .equ    CACR_OFF, 0x0808        | CD, CI: both caches off and cleared
    .equ    CACR_D, 0x0900          | ED: data cache on, no write allocate
    .equ    CACR_I, 0x0809          | EI: instruction cache on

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
    move.l  #CACR_OFF,%d0
    movec   %d0,%cacr
    clr.l   TTSAVE
    pmove   TTSAVE,%tc              | translation off
    pmove   TTSAVE,%tt0
    pmove   TTSAVE,%tt1
    move.w  #372,SERPER(%a5)        | 9600 baud (PAL)
    lea     VECTORS,%a0             | every vector to "unexpected"
    move.w  #255,%d0
1:  move.l  #unexpected,(%a0)+
    dbra    %d0,1b
    lea     VECTORS,%a0
    movec   %a0,%vbr
    lea     msg_banner,%a0
    bsr     puts
    moveq   #0,%d7                  | failures

    lea     msg_none,%a0            | no TT: both caches go stale
    bsr     puts
    bsr     both

    move.l  #TT_CI,TTSAVE           | TT0 with CI
    pmove   TTSAVE,%tt0
    lea     msg_tt0,%a0
    bsr     puts
    bsr     both
    bsr     check
    clr.l   TTSAVE
    pmove   TTSAVE,%tt0

    move.l  #TT_CI,TTSAVE           | TT1 with CI
    pmove   TTSAVE,%tt1
    lea     msg_tt1,%a0
    bsr     puts
    bsr     both
    bsr     check
    clr.l   TTSAVE
    pmove   TTSAVE,%tt1

    move.w  #0x0f0,%d0              | green
    lea     msg_pass,%a0
    tst.l   %d7
    beq.s   2f
    move.w  #0xf00,%d0              | red
    lea     msg_fail,%a0
2:  move.w  %d0,COLOR00(%a5)
    bsr     puts
3:  bra.s   3b

| Both tests; print "data N  code N", results in d5 (data) and d6 (code).
both:
    lea     msg_data,%a0
    bsr     puts
    bsr     dtest
    move.l  %d0,%d5
    bsr     putd
    lea     msg_code,%a0
    bsr     puts
    bsr     itest
    move.l  %d0,%d6
    bsr     putd
    moveq   #10,%d0
    bra     putc

| A CI row must read 2 and 2.
check:
    cmp.l   #2,%d5
    bne.s   1f
    cmp.l   #2,%d6
    beq.s   2f
1:  addq.l  #1,%d7
2:  rts

dtest:
    lea     DATA,%a0
    moveq   #1,%d1
    movec   %d1,%sfc                | moves reads in user data space
    move.l  #CACR_OFF,%d0
    movec   %d0,%cacr
    move.l  #1,(%a0)
    move.l  #CACR_D,%d0
    movec   %d0,%cacr
    moves.l (%a0),%d0               | FC 1: cached, unless inhibited
    move.l  #2,(%a0)                | FC 5: no allocate, FC 1 line kept
    moves.l (%a0),%d0               | FC 1 again
    move.l  #CACR_OFF,%d1
    movec   %d1,%cacr
    rts

itest:
    lea     CODE,%a0
    move.l  #CACR_OFF,%d0
    movec   %d0,%cacr
    move.w  #0x7001,(%a0)           | moveq #1,d0
    move.w  #0x4e75,2(%a0)          | rts
    move.l  #CACR_I,%d0
    movec   %d0,%cacr
    jsr     (%a0)                   | cached, unless inhibited
    move.w  #0x7002,(%a0)           | moveq #2,d0
    jsr     (%a0)
    move.l  #CACR_OFF,%d1
    movec   %d1,%cacr
    rts

unexpected:
    move.w  #0xf0f,CUSTOM+COLOR00   | magenta
    lea     STACK,%sp
    lea     msg_unexp,%a0
    bsr     puts
1:  bra.s   1b

| Print the digit d0 (0-9).
putd:
    add.b   #'0',%d0
| Print the character d0.
putc:
1:  btst    #13-8,CUSTOM+SERDATR    | TBE
    beq.s   1b
    and.w   #0xff,%d0
    or.w    #0x100,%d0              | stop bit
    move.w  %d0,CUSTOM+SERDAT
    rts

| Print the string at a0.
puts:
    move.b  (%a0)+,%d0
    beq.s   1f
    bsr     putc
    bra.s   puts
1:  rts

msg_banner: .asciz  "ttcibug: does TT0/TT1 CI inhibit the 68030 caches? (1 cached, 2 not)\n"
msg_none:   .asciz  "no TT        (expect 1 1): "
msg_tt0:    .asciz  "TT0 with CI  (expect 2 2): "
msg_tt1:    .asciz  "TT1 with CI  (expect 2 2): "
msg_data:   .asciz  "data "
msg_code:   .asciz  "  code "
msg_unexp:  .asciz  "unexpected exception\n"
msg_pass:   .asciz  "PASS\n"
msg_fail:   .asciz  "FAIL\n"
```

### ttcibug.uae

```ini
use_gui=no
kickstart_rom_file=ttcibug.rom
chipset=ecs
chipset_compatible=A3000
fatgary=0
ramsey=15
chipmem_size=4
fastmem_size=0
a3000mem_size=16
cpu_model=68030
fpu_model=68881
mmu_model=68030
cpu_compatible=true
cpu_24bit_addressing=false
cpu_cycle_exact=false
cpu_data_cache=true
uaeboard=full+indirect
nr_floppies=0
unix.serial_port=serial.txt
```

### Build and run

```sh
m68k-linux-gnu-as -mcpu=68030 ttcibug.S -o ttcibug.o
m68k-linux-gnu-ld -Ttext=0xf80000 ttcibug.o -o ttcibug.elf
m68k-linux-gnu-objcopy -O binary --pad-to 0x1000000 ttcibug.elf ttcibug.rom
winuae -f ttcibug.uae      # quit after a second or two
cat serial.txt
```

On Windows, replace `unix.serial_port=serial.txt` with a serial port the
output can be read from (for example `serial_port=TCP://0.0.0.0:1234`), or
watch the screen colour.

### Expected output

```
ttcibug: does TT0/TT1 CI inhibit the 68030 caches? (1 cached, 2 not)
no TT        (expect 1 1): data 1  code 1
TT0 with CI  (expect 2 2): data 2  code 2
TT1 with CI  (expect 2 2): data 2  code 2
PASS
```

### Actual output

```
ttcibug: does TT0/TT1 CI inhibit the 68030 caches? (1 cached, 2 not)
no TT        (expect 1 1): data 1  code 1
TT0 with CI  (expect 2 2): data 1  code 1
TT1 with CI  (expect 2 2): data 1  code 1
FAIL
```

The first row shows that both caches are emulated. With CI set in either
TT register, both caches still return the stale value.

## Configurations tried

Each row changes `ttcibug.uae` as listed:

| Change from `ttcibug.uae` | Result (no TT / TT0 CI / TT1 CI, data and code) |
|---|---|
| none | `1 1` / `1 1` / `1 1`: FAIL |
| `cpu_memory_cycle_exact=true` | `1 1` / `1 1` / `1 1`: FAIL |
| `cpu_cycle_exact=true` | `1 1` / `1 1` / `1 1`: FAIL |
| `uaeboard` removed (the ROM needs no UAE boot ROM) | `1 1` / `1 1` / `1 1`: FAIL |
| `cpu_data_cache` removed | `2 1` / `2 1` / `2 1`: FAIL (no data cache emulation) |
| `mmu_model=` (no MMU) | `2 1` / `2 1` / `2 1`: FAIL (no data cache emulation) |
| `cpu_compatible=false` | `2 2` / `2 2` / `2 2`: PASS (no cache emulation) |

## Consequences

On a 68030 without an MMU table, the TT registers are the way to keep a
range out of the caches. RetroBSD's A3000 kernel uses TT1 with CI over the
low 16 MB, which covers chip RAM, the CIAs, the custom chips and the
SDMAC. With an MMU model, WinUAE makes chip RAM data-cacheable
(`set_memory_cacheable()`, `memory.cpp`, lines 3632-3642). So under
WinUAE, CPU reads of chip RAM after a blitter or DMA write can come from
the data cache, which real hardware with TT1 CI never does.

This was not tried with translation on, but the code path below is the
same.

## Analysis (from reading the source at `91fade10`)

Line numbers are at commit `91fade10`.

1. `cpummu30.cpp` has two TT matching functions. `mmu030_match_ttr()`
   (line 708) sets `mmu030_cache_state = CACHE_DISABLE_MMU` when a
   matching register has CI. `mmu030_match_ttr_access()` (line 726) only
   returns whether TT0 or TT1 matched.
2. The memory access functions (`mmu030_put_long()` at line 2102, and
   likewise `mmu030_put_word/byte()`, `mmu030_get_long/word/byte()`,
   `mmu030_get_ilong/iword()` up to line 2375), and
   `uae_mmu030_check_fc()` (line 2505), which the data cache calls as
   `dcache_check()` with an MMU model, start with
   `mmu030_cache_state = CACHE_ENABLE_ALL`. They call
   `mmu030_match_ttr_access()` and, on a match, skip the ATC. The CI bit
   is therefore never applied. `cacheablecheck()` (line 2096), or the end
   of `uae_mmu030_check_fc()`, then replaces `CACHE_ENABLE_ALL` with the
   memory bank's own cacheability.
3. The caches decide from that state whether to fill a line: the
   instruction cache in `fill_icache030()` (`newcpu.cpp`, line 8906), and
   the data cache in `read_dcache030_2()` (through `dcache_check()`,
   line 9233) and in `write_dcache030x()` (line 9028, write allocate). So
   a TT match with CI fills cache lines like an ordinary cacheable access.
4. `mmu030_match_ttr()` is used only by `PTEST`
   (`mmu030_ptest_atc_search()`, line 1654) and `mmu030_translate()`
   (line 2722). Page descriptor CI, found by a table search, does reach
   `mmu030_cache_state` through the ATC (for example line 1946).

## Possible fix (untested)

In `mmu030_match_ttr_access()`, set `mmu030_cache_state =
CACHE_DISABLE_MMU` when a matching TT register has CI, as
`mmu030_match_ttr()` does. Check the order with `cacheablecheck()`: it
only overrides `CACHE_ENABLE_ALL`, so the CI state set by the match
survives. The locked read-modify-write variant
(`mmu030_match_lrmw_ttr_access()`, line 738) needs the same change.
