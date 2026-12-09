/*
 * WinUAE tests: GDB loads the test, sets SR to 0x2700 and starts it at
 * _start, then waits for it at done and prints result.  _start takes the
 * machine from the ROM: chip set interrupts and DMA off, PMMU and caches
 * off, its own stack and vector table.
 *
 * int probe(void (*fn)(void)) runs fn and returns 0 if it returns, or the
 * vector number of the exception it took, with the first 46 words of the
 * exception frame (a format $B frame is the longest) in probe_frame.
 */
    .text
    .globl _start, done, probe
_start:
    move.w  #0x2700,%sr
    lea     stack_top,%sp
    move.w  #0x7fff,0xdff09a        | INTENA: all off
    move.w  #0x7fff,0xdff09c        | INTREQ: all clear
    move.w  #0x7fff,0xdff096        | DMACON: all off
    clr.l   -(%sp)
    pmove   (%sp),%tc
    pmove   (%sp),%tt0
    pmove   (%sp),%tt1
    addq.l  #4,%sp
    moveq   #0,%d0
    movec   %d0,%cacr
    lea     __bss_start,%a0
1:  cmp.l   #__bss_end,%a0
    bcc.s   2f
    clr.b   (%a0)+
    bra.s   1b
2:  lea     vectors,%a0
    movec   %a0,%vbr
    jsr     start
done:
    bra.s   done

probe:
    movem.l %d2-%d7/%a2-%a6,-(%sp)
    move.l  48(%sp),%a0
    move.l  %sp,probe_sp
    jsr     (%a0)
    clr.l   probe_sp
    moveq   #0,%d0
3:  movem.l (%sp)+,%d2-%d7/%a2-%a6
    rts

exc:
    tst.l   probe_sp
    beq.s   4f
    lea     probe_frame,%a0
    move.l  %sp,%a1
    moveq   #45,%d0
5:  move.w  (%a1)+,(%a0)+
    dbra    %d0,5b
    move.w  6(%sp),%d0
    and.l   #0xfff,%d0
    lsr.l   #2,%d0
    move.l  probe_sp,%sp
    clr.l   probe_sp
    bra     3b
4:  move.l  #unexpected,result
    bra     done

    .section .rodata
unexpected:
    .asciz  "unexpected exception"

    .data
    .balign 4
probe_sp:
    .long   0
vectors:
    .rept   256
    .long   exc
    .endr

    .bss
    .balign 4
    .globl  probe_frame
probe_frame:
    .space  92
    .space  8192
stack_top:
