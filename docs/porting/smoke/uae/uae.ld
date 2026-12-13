/* WinUAE tests: a 512 KB Kickstart ROM image, data and stack in chip RAM. */
ENTRY(_start)
MEMORY {
    rom (rx) : ORIGIN = 0xf80000, LENGTH = 512K
    ram (rwx) : ORIGIN = 0x100000, LENGTH = 1M
}
SECTIONS {
    .text : { KEEP(*(.text.reset)) *(.text*) *(.rodata*) } > rom
    .data : { __data_start = .; *(.data*) . = ALIGN(4); __data_end = .; } > ram AT> rom
    __data_load = LOADADDR(.data);
    .bss (NOLOAD) : { __bss_start = .; *(.bss*) *(COMMON) __bss_end = .; } > ram
}
