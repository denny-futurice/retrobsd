/*
 * Copyright (c) 1986 Regents of the University of California.
 * All rights reserved.  The Berkeley software License Agreement
 * specifies the terms and conditions for redistribution.
 */
#include <sys/param.h>
#include <sys/systm.h>
#include <sys/user.h>
#include <sys/buf.h>
#include <sys/uio.h>

/*
 * Move data to/from user space.
 */
int
uiomove (caddr_t cp, u_int n, struct uio *uio)
{
    register struct iovec *iov;
    int error = 0;
    register u_int cnt;

    while (n > 0 && uio->uio_resid) {
        iov = uio->uio_iov;
        cnt = iov->iov_len;
        if (cnt == 0) {
            uio->uio_iov++;
            uio->uio_iovcnt--;
            continue;
        }
        if (cnt > n)
            cnt = n;
        if (uio->uio_segflg == UIO_USERSPACE) {
            if (uio->uio_rw == UIO_READ)
                error = copyout (cp, iov->iov_base, cnt);
            else
                error = copyin (iov->iov_base, cp, cnt);
            if (error)
                break;
        } else {
            if (uio->uio_rw == UIO_READ)
                bcopy ((caddr_t) cp, iov->iov_base, cnt);
            else
                bcopy (iov->iov_base, (caddr_t) cp, cnt);
        }
        iov->iov_base += cnt;
        iov->iov_len -= cnt;
        uio->uio_resid -= cnt;
        uio->uio_offset += cnt;
        cp += cnt;
        n -= cnt;
    }
    return (error);
}

/*
 * Give next character to user as result of read.
 */
int
ureadc (int c, struct uio *uio)
{
    register struct iovec *iov;

again:
    if (uio->uio_iovcnt == 0)
        panic("ureadc");
    iov = uio->uio_iov;
    if (iov->iov_len == 0 || uio->uio_resid == 0) {
        uio->uio_iovcnt--;
        uio->uio_iov++;
        goto again;
    }
    if (uio->uio_segflg == UIO_USERSPACE) {
        if (subyte (iov->iov_base, c) < 0)
            return (EFAULT);
    } else
        *iov->iov_base = c;

    iov->iov_base++;
    iov->iov_len--;
    uio->uio_resid--;
    uio->uio_offset++;
    return (0);
}

/*
 * Get next character written in by user from uio.
 */
int
uwritec(struct uio *uio)
{
    register struct iovec *iov;
    register int c;

    if (uio->uio_resid == 0)
        return (-1);
again:
    if (uio->uio_iovcnt <= 0)
        panic("uwritec");
    iov = uio->uio_iov;
    if (iov->iov_len == 0) {
        uio->uio_iov++;
        if (--uio->uio_iovcnt == 0)
            return (-1);
        goto again;
    }
    if (uio->uio_segflg == UIO_USERSPACE) {
        c = fubyte (iov->iov_base);
        if (c < 0)
            return (-1);
    } else
        c = (u_char) *iov->iov_base;

    iov->iov_base++;
    iov->iov_len--;
    uio->uio_resid--;
    uio->uio_offset++;
    return (c & 0377);
}

/*
 * Copy bytes to/from the kernel and the user.
 */
int
uiofmove(caddr_t cp, int n, struct uio *uio, struct iovec *iov)
{
    if (uio->uio_segflg == UIO_USERSPACE) {
        if (uio->uio_rw == UIO_READ)
            return copyout(cp, iov->iov_base, n);
        return copyin(iov->iov_base, cp, n);
    }
    if (uio->uio_rw == UIO_READ)
        bcopy(cp, iov->iov_base, n);
    else
        bcopy(iov->iov_base, cp, n);
    return(0);
}
