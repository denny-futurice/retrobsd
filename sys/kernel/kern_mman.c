/*
 * Copyright (c) 1986 Regents of the University of California.
 * All rights reserved.  The Berkeley software License Agreement
 * specifies the terms and conditions for redistribution.
 */
#include <sys/param.h>
#include <sys/user.h>
#include <sys/proc.h>
#include <sys/vm.h>
#include <sys/systm.h>
#include <sys/vmmodel.h>

void
brk()
{
    struct a {
        int naddr;
    };
    register int newsize;

    /* set newsize to new data size */
    newsize = ((struct a*)u.u_arg)->naddr - u.u_procp->p_daddr;
    if (newsize < 0)
        newsize = 0;
    u.u_error = vm_resize (newsize, u.u_ssize);
    if (u.u_error)
        return;
    u.u_rval = u.u_procp->p_daddr + u.u_dsize;
}
