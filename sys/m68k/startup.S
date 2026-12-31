/*
 * Kernel startup for m68k (68030) on QEMU virt.
 *
 * QEMU loads the ELF image into RAM and jumps to _start in supervisor mode;
 * there is no boot ROM.  The memory map is in sys/m68k/machparam.h and the
 * board's kernel.ld (D16, D73); kernel.ld defines the symbols used here.
 */
#include <sys/vmmodel.h>

/*
 * Exception vector table, at KERNEL_DATA_START (kernel.ld).  Vectors 0
 * and 1 are the reset SSP and PC.  The FPU exceptions go to fpfault, every
 * other vector to trapentry; both are in locore.S, and trap() sorts them
 * out.
 */
        .section .vectors,"aw"
        .globl  vectors
vectors:
        .long   u_pa_end                /* 0: reset initial SSP */
        .long   _start                  /* 1: reset initial PC */
        .rept   46
        .long   trapentry               /* 2-47 */
        .endr
        .rept   7
        .long   fpfault                 /* 48-54: FPU exceptions */
        .endr
        .rept   201
        .long   trapentry               /* 55-255 */
        .endr

        .text

/*
 * Entry point.  QEMU's bootinfo records sit just after _end, so nothing
 * here writes above _end.
 */
#ifdef A3000
        /*
         * loadbsd reads the word before the entry point as the version of
         * the kernel startup interface; 3 is the fast RAM load (D75).
         */
        .word   0
        .word   3
#endif
        .globl  _start
        .type   _start, @function
_start:
        move.w  #0x2700, %sr            /* supervisor, interrupts masked */
#ifdef A3000
        /*
         * loadbsd copies the image to the start of the fast RAM it chose
         * and passes the machine in registers (D75).  The kernel is linked
         * for one address: anywhere else, stop before the first absolute
         * reference.
         */
        lea     _start(%pc), %a5
        cmpa.l  #_start, %a5
        beq.s   1f
0:      stop    #0x2700
        bra.s   0b
1:      movem.l %d0-%d7/%a0-%a7, bootregs
#endif
        lea     u_pa_end, %sp           /* kernel stack at the top of u */
#ifdef A3000
        /*
         * PMMU translation off, whatever the loader left: TC on the
         * 68030, the transparent translation registers on both it and the
         * 68EC030 (whose TT0/TT1 are its ACUs, and which has no TC).  A
         * PMMU kernel turns translation on later.  QEMU has no pmove, so
         * this is per board (D76).
         */
        clr.l   -(%sp)
#ifdef M68030
        pmove   (%sp), %tc
#endif
        pmove   (%sp), %tt0
        /*
         * TT1 inhibits caching of the low 16 MB, for any function code:
         * chip RAM, Zorro II, the CIAs, the custom chips and the SDMAC,
         * which DMA or the hardware change behind the CPU.  Fat Gary's
         * CIIN does the same, but a CPU card may not see it (D99,
         * MC68030UM 9.7.3: TT0/TT1 work with translation off).
         */
        move.l  #0x00008507, (%sp)      /* base 0, E, CI, RWM, any FC */
        pmove   (%sp), %tt1
        addq.l  #4, %sp
#endif
        lea     vectors, %a0
        movec   %a0, %vbr
        /*
         * CACR: clear both caches, whatever the bootloader left in them,
         * and turn them on with burst fill (D99).  Write allocation keeps
         * the data cache right when the kernel writes user memory: its
         * lines are tagged with the function code (MC68030UM 6.1.2.1).
         */
        move.l  #0x3919, %d0            /* WA DBE CD ED IBE CI EI */
        movec   %d0, %cacr

        lea     __bss_start, %a0        /* clear BSS */
        lea     __bss_end, %a1
1:      cmp.l   %a1, %a0
        bcc.s   2f
        clr.l   (%a0)+
        bra.s   1b
2:
#ifdef VM_BOOTSTRAP
        /*
         * The memory model turns translation on (D102); u is then at
         * UADDR, mapped to the page the stack is in so far.
         */
        jsr     vm_bootstrap
        lea     u_end, %sp
#endif
        jsr     main

        /*
         * main() returns in process 1, which has icode at USER_DATA_START:
         * enter it in user mode, as on PIC32.  The kernel stack starts
         * again at the top of u, the user stack at USER_DATA_END, and no
         * kernel value is left in a register.  SR 0 is user mode, IPL 0.
         */
        move.w  #0x2700, %sr
        lea     u_end, %sp
        lea     user_data_end, %a0
        move.l  %a0, %usp
        clr.w   -(%sp)                  /* format 0 */
        pea     user_data_start         /* PC */
        clr.w   -(%sp)                  /* SR */
        moveq   #0, %d0
        moveq   #0, %d1
        moveq   #0, %d2
        moveq   #0, %d3
        moveq   #0, %d4
        moveq   #0, %d5
        moveq   #0, %d6
        moveq   #0, %d7
        movea.l %d0, %a0
        movea.l %d0, %a1
        movea.l %d0, %a2
        movea.l %d0, %a3
        movea.l %d0, %a4
        movea.l %d0, %a5
        movea.l %d0, %a6
        rte
        .size   _start, . - _start

/*
 * User code for process 1, copied to USER_DATA_START by main(): exec
 * /sbin/init, and exit with the error if that fails.  It is position
 * independent, and builds argv on the user stack.  System calls follow
 * D23: the arguments above a return address slot, the number in d0.
 * main() patches initflags to "-s" for single user mode.
 */
#ifdef A3000
        /*
         * The registers from loadbsd, d0-d7 then a0-a7, in .data so that
         * clearing BSS keeps them.
         */
        .data
        .globl  bootregs
bootregs:
        .space  64
        .text
#endif
        .globl  icode, initflags, icodeend
icode:
        clr.l   -(%sp)                  /* argv[2] */
        pea     initflags(%pc)          /* argv[1] */
        pea     etcinit+6(%pc)          /* argv[0]: "init" */
        move.l  %sp, %a0
        move.l  %a0, -(%sp)             /* execv(path, argv) */
        pea     etcinit(%pc)
        clr.l   -(%sp)
        moveq   #11, %d0                /* SYS_execv */
        trap    #0
        move.l  %d0, -(%sp)             /* exit(errno) */
        clr.l   -(%sp)
        moveq   #1, %d0                 /* SYS_exit */
        trap    #0
etcinit:
        .asciz  "/sbin/init"
initflags:
        .asciz  "-"                     /* space for options */
        .space  10
        .balign 2
icodeend:
