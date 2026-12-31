/*
 * 68030 PMMU primitives (M12, D101), declared in mmu030.h.  C calling
 * convention: arguments on the stack, d0/d1/a0/a1 scratch, result in d0.
 * MC68030 User's Manual, section 9, and the M68000 Family Programmer's
 * Reference Manual for pmove, pflush and ptest.
 */
#include <machine/asm.h>

ENTRY(mmu_settc)
        pmove   4(%sp), %tc
        rts
END(mmu_settc)

ENTRY(mmu_gettc)
        subq.l  #4, %sp
        pmove   %tc, (%sp)
        move.l  (%sp)+, %d0
        rts
END(mmu_gettc)

ENTRY(mmu_setcrp)
        move.l  4(%sp), %a0
        pmove   (%a0), %crp
        rts
END(mmu_setcrp)

ENTRY(mmu_setsrp)
        move.l  4(%sp), %a0
        pmove   (%a0), %srp
        rts
END(mmu_setsrp)

ENTRY(mmu_settt0)
        pmove   4(%sp), %tt0
        rts
END(mmu_settt0)

ENTRY(mmu_settt1)
        pmove   4(%sp), %tt1
        rts
END(mmu_settt1)

ENTRY(mmu_flushall)
        pflusha
        rts
END(mmu_flushall)

/* The mask compares only FC2, which is clear for function codes 0-3. */
ENTRY(mmu_flushuser)
        pflush  #0, #4
        rts
END(mmu_flushuser)

ENTRY(mmu_flushfc)
        move.l  4(%sp), %d0
        pflush  %d0, #7
        rts
END(mmu_flushfc)

ENTRY(mmu_flushva)
        move.l  4(%sp), %d0
        move.l  8(%sp), %a0
        pflush  %d0, #7, (%a0)
        rts
END(mmu_flushva)

/* A search of the tables (level 7) for va in function code fc. */
ENTRY(mmu_ptestr)
        move.l  4(%sp), %d1
        move.l  8(%sp), %a0
        ptestr  %d1, (%a0), #7
        subq.l  #2, %sp
        pmove   %psr, (%sp)
        moveq   #0, %d0
        move.w  (%sp)+, %d0
        rts
END(mmu_ptestr)
