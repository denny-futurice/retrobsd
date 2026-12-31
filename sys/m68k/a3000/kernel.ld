/*
 * Linker script for the RetroBSD m68k kernel on the Amiga 3000.  It goes
 * through cpp with the build's options (D73), so the memory map comes
 * from sys/m68k/machparam.h: the kernel and the user window are in the
 * motherboard fast RAM, from KERNEL_DATA_START.
 *
 * A loader (M9) copies the image into place and jumps to the entry point,
 * so text and data are linked and loaded where they run.  The kernel owns
 * KERNEL_DATA_START to KERNEL_DATA_END (D16):
 *
 *      KERNEL_DATA_START       exception vector table (256 vectors, VBR)
 *      + 0x400                 kernel text, rodata, data, bss
 *      ...                     free
 *      u0                      swap buffer for u, no-MMU model only (USIZE)
 *      u_pa                    u area of the running process (USIZE)
 *      u_pa_end                = KERNEL_DATA_END
 *
 * The memory model gives the address of u, UADDR: u_pa in the no-MMU
 * model, a page the supervisor tables map to u_pa in the PMMU model
 * (D101, D102), where each process has a u page of its own and there is
 * no u0 (D104).  The kernel stack top is u_end, the end of u; startup.S
 * starts on u_pa_end, before any translation is on.
 *
 * With option MD_ROOT (D78) a root filesystem image follows, linked at
 * USER_DATA_END, above the user window, in a segment of its own: loadbsd
 * copies it into place with the kernel, and md1 uses it there.
 */
#include <machine/machparam.h>
#define LDSCRIPT
#include <sys/vmmodel.h>

OUTPUT_FORMAT("elf32-m68k")
OUTPUT_ARCH(m68k)
ENTRY(_start)

user_data_start = USER_DATA_START;      /* process 1 entry, startup.S */
user_data_end   = USER_DATA_END;        /* its user stack top */

u_pa_end = KERNEL_DATA_END;
u_pa     = u_pa_end - USIZE;
#ifdef VM_URESIDENT
u_low    = u_pa;
#else
u0       = u_pa - USIZE;
u_low    = u0;
#endif
u        = UADDR;
u_end    = u + USIZE;

PHDRS
{
  vectors PT_LOAD FLAGS (6);    /* RW: handlers may be installed at run time */
  text    PT_LOAD FLAGS (5);    /* RX */
  data    PT_LOAD FLAGS (6);    /* RW */
#ifdef MD_ROOT
  mdroot  PT_LOAD FLAGS (6);    /* RW: the root filesystem, md1 */
#endif
}

SECTIONS
{
  . = KERNEL_DATA_START;

  .vectors :
  {
    KEEP (*(.vectors))
    . = 0x400;
  } :vectors

  .text :
  {
    *(.text.startup .text.startup.*)
    *(.text .text.* .gnu.linkonce.t.*)
    *(.gnu.warning)
  } :text
  .rodata :
  {
    __rodata_start = .;
    *(.rodata .rodata.* .gnu.linkonce.r.*)
  }
  _etext = .;

  .data :
  {
    __data_start = .;
    *(.data .data.* .gnu.linkonce.d.*)
    . = ALIGN (4);
  } :data
  _edata = .;

  .bss :
  {
    __bss_start = .;
    *(.bss .bss.* .gnu.linkonce.b.*)
    *(COMMON)
    . = ALIGN (4);
  }
  __bss_end = .;
  _end = .;

#ifdef MD_ROOT
  .mdroot USER_DATA_END :
  {
    mdroot_start = .;
    KEEP (*(.mdroot))
    mdroot_end = .;
  } :mdroot
#endif

  ASSERT (SIZEOF (.vectors) == 0x400, "vector table overflows 0x400")
  ASSERT (_end <= u_low, "kernel does not fit below the u areas")

  .comment        0 : { *(.comment) }
  .debug          0 : { *(.debug) }
  .line           0 : { *(.line) }
  .debug_aranges  0 : { *(.debug_aranges) }
  .debug_pubnames 0 : { *(.debug_pubnames) }
  .debug_info     0 : { *(.debug_info .gnu.linkonce.wi.*) }
  .debug_abbrev   0 : { *(.debug_abbrev) }
  .debug_line     0 : { *(.debug_line .debug_line.* .debug_line_end) }
  .debug_frame    0 : { *(.debug_frame) }
  .debug_str      0 : { *(.debug_str) }
  .debug_loc      0 : { *(.debug_loc) }
  .debug_macinfo  0 : { *(.debug_macinfo) }
  .debug_ranges   0 : { *(.debug_ranges) }
  .debug_line_str 0 : { *(.debug_line_str) }
  .debug_loclists 0 : { *(.debug_loclists) }
  .debug_rnglists 0 : { *(.debug_rnglists) }
  .debug_addr     0 : { *(.debug_addr) }
  .debug_str_offsets 0 : { *(.debug_str_offsets) }

  /DISCARD/ :
  {
    *(.note.GNU-stack) *(.note.gnu.build-id) *(.note.*)
    *(.eh_frame) *(.gnu_debuglink)
    *(.interp) *(.dynamic) *(.dynsym) *(.dynstr) *(.hash) *(.gnu.hash)
    *(.got) *(.got.plt) *(.plt) *(.rela.*)
  }
}
