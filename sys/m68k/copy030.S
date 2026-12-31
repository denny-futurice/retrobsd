/*
 * User access with moves (M12, D67, D105): the kernel runs on SRP and
 * reaches user memory only in user data space (SFC/DFC = FC_UDATA),
 * through the process's user root, so a user page that is invalid or
 * write protected gives a bus error.  Each routine sets u.u_onfault to
 * its recovery point while it touches user memory; trap() resumes a
 * kernel bus error in user data space there, with the frame cut to
 * format 0 (trimframe), so the stack is as it was at the access.
 * machdep.c checks the range first; declared in pmap.h.
 *
 * A write's bus error can come after the next instructions have run
 * (MC68030UM 11.2.5.2, the write pending buffer): each write path ends
 * with a nop, which waits for pending bus cycles (3.5.4), before it
 * clears u_onfault.
 */
#include <machine/asm.h>

#define FC_UDATA        1
#define ENOENT          2
#define EFAULT          14
#define ONFAULT         u + 1002 + 332  /* u.u_onfault, CTASSERT in trap.c */

/* int vm_copyin(caddr_t ufrom, caddr_t kto, u_int n): 0 or EFAULT */
ENTRY(vm_copyin)
        move.l  %d2, -(%sp)
        move.l  8(%sp), %a0
        move.l  12(%sp), %a1
        move.l  16(%sp), %d1
        moveq   #FC_UDATA, %d0
        movec   %d0, %sfc
        move.l  #copyfault, ONFAULT
        move.l  %d1, %d2
        lsr.l   #2, %d2
        bra.s   2f
1:      moves.l (%a0)+, %d0
        move.l  %d0, (%a1)+
2:      subq.l  #1, %d2
        bcc.s   1b
        and.l   #3, %d1
        bra.s   4f
3:      moves.b (%a0)+, %d0
        move.b  %d0, (%a1)+
4:      subq.l  #1, %d1
        bcc.s   3b
        moveq   #0, %d0
copydone:
        clr.l   ONFAULT
        move.l  (%sp)+, %d2
        rts
copyfault:
        moveq   #EFAULT, %d0
        bra.s   copydone
END(vm_copyin)

/* int vm_copyout(caddr_t kfrom, caddr_t uto, u_int n): 0 or EFAULT */
ENTRY(vm_copyout)
        move.l  %d2, -(%sp)
        move.l  8(%sp), %a0
        move.l  12(%sp), %a1
        move.l  16(%sp), %d1
        moveq   #FC_UDATA, %d0
        movec   %d0, %dfc
        move.l  #copyfault, ONFAULT
        move.l  %d1, %d2
        lsr.l   #2, %d2
        bra.s   2f
1:      move.l  (%a0)+, %d0
        moves.l %d0, (%a1)+
2:      subq.l  #1, %d2
        bcc.s   1b
        and.l   #3, %d1
        bra.s   4f
3:      move.b  (%a0)+, %d0
        moves.b %d0, (%a1)+
4:      subq.l  #1, %d1
        bcc.s   3b
        nop                             /* the last write is done */
        moveq   #0, %d0
        bra.s   copydone
END(vm_copyout)

/*
 * int vm_copyinstr(caddr_t ufrom, caddr_t kto, u_int maxlength,
 *     u_int *lencopied): copystr() from user space, 0, ENOENT if maxlength
 * runs out first, or EFAULT; *lencopied, if lencopied is not 0, gets the
 * bytes stored, the null byte included.
 */
ENTRY(vm_copyinstr)
        move.l  4(%sp), %a0
        move.l  8(%sp), %a1
        move.l  12(%sp), %d1
        moveq   #FC_UDATA, %d0
        movec   %d0, %sfc
        move.l  #strfault, ONFAULT
        tst.l   %d1
        beq.s   2f
1:      moves.b (%a0)+, %d0
        move.b  %d0, (%a1)+
        beq.s   3f
        subq.l  #1, %d1
        bne.s   1b
2:      moveq   #ENOENT, %d0
        bra.s   strdone
3:      moveq   #0, %d0
        bra.s   strdone
strfault:
        moveq   #EFAULT, %d0
strdone:
        clr.l   ONFAULT
        move.l  16(%sp), %d1
        beq.s   4f
        move.l  %d1, %a0
        move.l  %a1, %d1
        sub.l   8(%sp), %d1
        move.l  %d1, (%a0)
4:      rts
END(vm_copyinstr)

/* int vm_fubyte(caddr_t addr): the byte, or -1 */
ENTRY(vm_fubyte)
        move.l  4(%sp), %a0
        moveq   #FC_UDATA, %d0
        movec   %d0, %sfc
        move.l  #fusufault, ONFAULT
        moveq   #0, %d0
        moves.b (%a0), %d0
fusudone:
        clr.l   ONFAULT
        rts
fusufault:
        moveq   #-1, %d0
        bra.s   fusudone
END(vm_fubyte)

/* int vm_subyte(caddr_t addr, int byte): 0, or -1 */
ENTRY(vm_subyte)
        move.l  4(%sp), %a0
        move.l  8(%sp), %d1
        moveq   #FC_UDATA, %d0
        movec   %d0, %dfc
        move.l  #fusufault, ONFAULT
        moves.b %d1, (%a0)
        nop                             /* the write is done */
        moveq   #0, %d0
        bra.s   fusudone
END(vm_subyte)

/* int vm_suword(caddr_t addr, int word): 0, or -1 */
ENTRY(vm_suword)
        move.l  4(%sp), %a0
        move.l  8(%sp), %d1
        moveq   #FC_UDATA, %d0
        movec   %d0, %dfc
        move.l  #fusufault, ONFAULT
        moves.l %d1, (%a0)
        nop                             /* the write is done */
        moveq   #0, %d0
        bra.s   fusudone
END(vm_suword)
