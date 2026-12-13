/*
 * WinUAE tests run as the Kickstart ROM (D71): the test is linked at
 * 0xf80000 and WinUAE starts it from the reset vectors below, with no OS,
 * loader or debugger.  _start takes the machine: interrupts and DMA off,
 * the ROM overlay off (CIA-A OVL, or chip RAM at 0 is not writable), PMMU
 * and caches off, .data copied to chip RAM, .bss cleared, its own vector
 * table.  When start returns, report sends result to the serial port and
 * the test ends WinUAE with uaelib ExitEmu (function 13, a jsr to
 * RTAREA + 0xff60; RTAREA is set by the harness, it depends on the machine).
 *
 * int probe(void (*fn)(void)) runs fn and returns 0 if it returns, or the
 * vector number of the exception it took, with the first 46 words of the
 * exception frame (a format $B frame is the longest) in probe_frame.
 */
    .section .text.reset,"ax"
    .globl _start, go, done, probe
_start:
    .long   stack_top               | reset SSP
    .long   go                      | reset PC
go:
#ifdef UAE_DEBUG
    bra.s   go                      | wait for GDB: set $pc = go + 2
#endif
    move.w  #0x2700,%sr
    move.w  #0x7fff,0xdff09a        | INTENA: all off
    move.w  #0x7fff,0xdff09c        | INTREQ: all clear
    move.w  #0x7fff,0xdff096        | DMACON: all off
    move.b  #3,0xbfe201             | CIA-A DDRA: OVL and LED are outputs
    move.b  #2,0xbfe001             | OVL off: chip RAM at 0
    lea     stack_top,%sp
    clr.l   -(%sp)
    pmove   (%sp),%tc
    pmove   (%sp),%tt0
    pmove   (%sp),%tt1
    addq.l  #4,%sp
    moveq   #0,%d0
    movec   %d0,%cacr
    lea     __data_load,%a0
    lea     __data_start,%a1
1:  cmp.l   #__data_end,%a1
    bcc.s   2f
    move.b  (%a0)+,(%a1)+
    bra.s   1b
2:  lea     __bss_start,%a0
3:  cmp.l   #__bss_end,%a0
    bcc.s   4f
    clr.b   (%a0)+
    bra.s   3b
4:  lea     vectors,%a0
    movec   %a0,%vbr
    jsr     start
done:
    move.w  #0x2700,%sr
    lea     stack_top,%sp
    jsr     report
    move.l  #13,-(%sp)              | ExitEmu
    jsr     RTAREA + 0xff60
5:  bra.s   5b

    .text
probe:
    movem.l %d2-%d7/%a2-%a6,-(%sp)
    move.l  48(%sp),%a0
    move.l  %sp,probe_sp
    jsr     (%a0)
    clr.l   probe_sp
    moveq   #0,%d0
6:  movem.l (%sp)+,%d2-%d7/%a2-%a6
    rts

exc:
    tst.l   probe_sp
    beq.s   8f
    lea     probe_frame,%a0
    move.l  %sp,%a1
    moveq   #45,%d0
7:  move.w  (%a1)+,(%a0)+
    dbra    %d0,7b
    move.w  6(%sp),%d0
    and.l   #0xfff,%d0
    lsr.l   #2,%d0
    move.l  probe_sp,%sp
    clr.l   probe_sp
    bra     6b
8:  move.l  #unexpected,result
    bra     done

    .section .rodata
unexpected:
    .asciz  "unexpected exception"
    .balign 4
vectors:
    .rept   256
    .long   exc
    .endr

    .bss
    .balign 4
probe_sp:
    .space  4
    .globl  probe_frame
probe_frame:
    .space  92
    .space  8192
stack_top:
