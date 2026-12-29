/*
 * Copyright (c) 1990, 1992, 1993
 *	The Regents of the University of California.  All rights reserved.
 *
 * This software was developed by the Computer Systems Engineering group
 * at Lawrence Berkeley Laboratory under DARPA contract BG 91-66 and
 * contributed to Berkeley.
 *
 * All advertising materials mentioning features or use of this software
 * must display the following acknowledgement:
 *	This product includes software developed by the University of
 *	California, Lawrence Berkeley Laboratory.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 * 1. Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 * 2. Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in the
 *    documentation and/or other materials provided with the distribution.
 * 3. All advertising materials mentioning features or use of this software
 *    must display the following acknowledgement:
 *	This product includes software developed by the University of
 *	California, Berkeley and its contributors.
 * 4. Neither the name of the University nor the names of its contributors
 *    may be used to endorse or promote products derived from this software
 *    without specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE REGENTS AND CONTRIBUTORS ``AS IS'' AND
 * ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE
 * ARE DISCLAIMED.  IN NO EVENT SHALL THE REGENTS OR CONTRIBUTORS BE LIABLE
 * FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL
 * DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS
 * OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION)
 * HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT
 * LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY
 * OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF
 * SUCH DAMAGE.
 *
 *	@(#)sd.c	8.1 (Berkeley) 6/10/93
 *
 * from: $Header: sd.c,v 1.27 93/04/29 01:22:19 torek Exp $
 *
 * RetroBSD m68k: a 2.11BSD block driver for SCSI direct access disks (D82),
 * written for this port on the model of sys/m68k/virt/vd.c.  The parts
 * derived from 4.4BSD-Lite2 sys/dev/scsi/sd.c are the match and attach
 * flow (sdmatch, the READ CAPACITY in sdattach), the READ(10)/WRITE(10)
 * command built in sdgo, sderror and the retry logic of sdintr.  4.4BSD's
 * disksort, disk labels, formatting, crash dumps and block sizes other
 * than 512 bytes are left out.
 */

/*
 * SCSI disk.
 *
 * Disks are numbered in the order the hba probes find them, so the
 * Config lists the hba before sd0.  One request per disk is on the bus at
 * a time.  Any byte count is accepted, as by vd: a partial last sector
 * is a second command through the bounce buffer tail[], zero padded on
 * write; on read only the requested bytes are copied out.  The hba is
 * always handed the shadow buffer xbuf, which describes the sectors of
 * the current phase.
 *
 * Minor numbers, as for vd:
 *   0     sd0   the whole disk
 *   1-4   sd0a  MBR partitions (sys/m68k/disklabel.c)
 *   8     sd1   the whole second disk, 9-12 its partitions
 */
#include <sys/param.h>
#include <sys/systm.h>
#include <sys/buf.h>
#include <sys/conf.h>
#include <sys/user.h>
#include <sys/dk.h>
#include <sys/disk.h>
#include <sys/ioctl.h>
#include <sys/kconfig.h>
#include <machine/disklabel.h>
#include <machine/scsi/scsi.h>
#include <machine/scsi/disk.h>
#include <machine/scsi/scsivar.h>
#include <machine/scsi/sd.h>

#define NSD             4
#define sdunit(dev)     ((minor(dev) >> 3) & (NSD - 1))
#define sdpart(dev)     (minor(dev) & 7)

#define SDRETRY         2               /* retries of a recovered error */
#define SECSIZE         512

struct sdisk {
    struct device dev;                  /* first: the hba casts to it */
    struct unit unit;
    int     alive;                      /* attached */
    int     labelled;                   /* part[1..] read from the MBR */
    u_int   openpart;                   /* open partitions */
    int     dkindex;
    struct diskpart part[NPARTITIONS+1];
    struct buf *actf, *actl;            /* queue */
    struct buf *active;                 /* the request on the bus */
    u_int   sector;                     /* its first sector */
    int     tailphase;                  /* now moving the partial sector */
    int     errcnt;                     /* retries so far */
    struct scsi_sense sense;
    struct buf xbuf;                    /* what the hba moves */
    /* Bounce for a partial last sector, aligned for an hba's DMA. */
    u_char  tail[SECSIZE] __attribute__ ((aligned (4)));
};

static struct sdisk sddrives[NSD];
static int nsd;

static int  sdmatch(struct scsi_attach_args *);
static void sdattach(struct targ *, struct scsi_attach_args *);
static void sdreset(struct unit *);
static void sdgo(struct device *, struct scsi_cdb *);
static void sdintr(struct device *, int, int);

struct unitdriver sdunitdriver = {
    sdreset, sdmatch, sdattach,
};

/*
 * Take a unit if it is a disk of a kind we recognize.
 */
static int
sdmatch(struct scsi_attach_args *sa)
{
    if ((sa->sa_inq_status & STS_MASK) != STS_GOOD)
        return 0;
    switch (sa->sa_si.si_type & TYPE_TYPE_MASK) {
    case TYPE_DAD:              /* disk */
    case TYPE_WORM:             /* WORM */
    case TYPE_ROM:              /* CD-ROM */
    case TYPE_MO:               /* Magneto-optical */
        return 1;
    }
    return 0;
}

/*
 * Attach a disk found on target t.
 */
static void
sdattach(struct targ *t, struct scsi_attach_args *sa)
{
    struct hba_softc *hba = (struct hba_softc *) t->t_dev.dv_parent;
    struct sdisk *du;
    struct scsi_cdb cap;
    u_char capbuf[8];
    char vendor[10], drive[17], rev[5];
    u_int blks, blksize;
    int i, try;

    if (nsd >= NSD) {
        printf("%s target %d unit %d: too many disks\n",
            t->t_dev.dv_parent->dv_xname, sa->sa_targ, sa->sa_unit);
        return;
    }
    du = &sddrives[nsd];
    bzero(du, sizeof(*du));
    du->dev.dv_parent = &t->t_dev;
    du->dev.dv_xname[0] = 's';
    du->dev.dv_xname[1] = 'd';
    du->dev.dv_xname[2] = '0' + nsd;
    du->dkindex = -1;

    printf("%s at %s target %d unit %d", du->dev.dv_xname,
        t->t_dev.dv_parent->dv_xname, sa->sa_targ, sa->sa_unit);
    i = (sa->sa_si.si_version >> VER_ANSI_SHIFT) & VER_ANSI_MASK;
    if (i == 1 || i == 2) {
        scsi_inq_ansi((struct scsi_inq_ansi *) &sa->sa_si, vendor, drive, rev);
        printf(": %s %s", vendor, drive);
        if (rev[0])
            printf(" %s", rev);
    } else {
        printf(": type 0x%x, qual 0x%x, ver %d", sa->sa_si.si_type,
            sa->sa_si.si_qual, sa->sa_si.si_version);
    }

    /*
     * The capacity, trying again after a CHECK CONDITION: a unit
     * attention or a disk still spinning up.
     */
    bzero(&cap, sizeof(cap));
    CDB10(&cap)->cdb_cmd = CMD_READ_CAPACITY;
    CDB10(&cap)->cdb_lun_rel = sa->sa_unit << 5;
    for (try = 0; ; try++) {
        i = (*hba->hba_driver->hd_icmd)(hba, sa->sa_targ, &cap,
            (caddr_t) capbuf, sizeof(capbuf), B_READ);
        if (i != -1 && (i & STS_MASK) == STS_GOOD)
            break;
        if (try == 3 || i == -1 || (i & STS_MASK) != STS_CHECKCOND) {
            printf(": unable to determine drive capacity [sts=%x]\n", i);
            return;
        }
        scsi_request_sense(hba, sa->sa_targ, sa->sa_unit,
            (caddr_t) &du->sense, sizeof(du->sense));
    }
#define NUMBER(p) (((p)[0] << 24) | ((p)[1] << 16) | ((p)[2] << 8) | (p)[3])
    /* READ CAPACITY returns the last block, not the number of blocks. */
    blks = NUMBER(&capbuf[0]) + 1;
    blksize = NUMBER(&capbuf[4]);
    printf(", %u kbytes\n", blks / 2);
    if (blksize != SECSIZE) {
        printf("%s: %u byte blocks: cannot use\n", du->dev.dv_xname, blksize);
        return;
    }

    du->unit.u_driver = &sdunitdriver;
    scsi_establish(&du->unit, &du->dev, sa->sa_unit);
    du->part[RAWPART].dp_nsectors = blks;
    du->alive = 1;
    nsd++;
}

/*
 * The SCSI bus was reset.
 */
static void
sdreset(struct unit *u)
{
    printf(" %s", u->u_dev->dv_xname);
}

/*
 * Ask for the bus for the current phase of the active request.
 */
static void
sdsetup(struct sdisk *du)
{
    struct buf *bp = du->active;
    u_int whole = bp->b_bcount & ~(SECSIZE - 1);

    du->xbuf.b_flags = bp->b_flags & B_READ;
    du->xbuf.b_dev = bp->b_dev;
    if (! du->tailphase) {
        du->xbuf.b_addr = bp->b_addr;
        du->xbuf.b_bcount = whole;
    } else {
        if (! (bp->b_flags & B_READ)) {
            bcopy(bp->b_addr + whole, du->tail, bp->b_bcount - whole);
            bzero(du->tail + bp->b_bcount - whole,
                SECSIZE - (bp->b_bcount - whole));
        }
        du->xbuf.b_addr = (caddr_t) du->tail;
        du->xbuf.b_bcount = SECSIZE;
    }
    (*du->unit.u_start)(du->unit.u_updev, &du->unit.u_forw, &du->xbuf,
        sdgo, &du->dev);
}

/*
 * Start the first queued buffer.  Called at splbio.
 */
static void
sdstart(struct sdisk *du)
{
    struct buf *bp = du->actf;

    if (bp == 0 || du->active)
        return;
    du->actf = bp->av_forw;
    du->active = bp;
    du->sector = bp->b_cylin;           /* set by sdstrategy */
    du->tailphase = bp->b_bcount < SECSIZE;
    du->errcnt = 0;
#ifdef UCB_METER
    if (du->dkindex >= 0) {
        dk_busy |= 1 << du->dkindex;
        dk_xfer[du->dkindex]++;
        dk_bytes[du->dkindex] += bp->b_bcount;
    }
#endif
    sdsetup(du);
}

/*
 * Finish the active request and start the next one.
 */
static void
sddone(struct sdisk *du, int error)
{
    struct buf *bp = du->active;

    du->active = 0;
#ifdef UCB_METER
    if (du->dkindex >= 0)
        dk_busy &= ~(1 << du->dkindex);
#endif
    if (error) {
        bp->b_error = error;
        bp->b_flags |= B_ERROR;
        bp->b_resid = bp->b_bcount;
    } else
        bp->b_resid = 0;
    biodone(bp);
    sdstart(du);
}

/*
 * The hba has the bus for us: build the command and start it.
 */
static void
sdgo(struct device *dev, struct scsi_cdb *cdb)
{
    struct sdisk *du = (struct sdisk *) dev;
    u_int sector = du->sector, n = du->xbuf.b_bcount / SECSIZE;

    if (du->tailphase)
        sector += (du->active->b_bcount & ~(SECSIZE - 1)) / SECSIZE;
    CDB10(cdb)->cdb_cmd = (du->xbuf.b_flags & B_READ) ? CMD_READ10 :
        CMD_WRITE10;
    CDB10(cdb)->cdb_lun_rel = du->unit.u_unit << 5;
    CDB10(cdb)->cdb_lbah = sector >> 24;
    CDB10(cdb)->cdb_lbahm = sector >> 16;
    CDB10(cdb)->cdb_lbalm = sector >> 8;
    CDB10(cdb)->cdb_lbal = sector;
    CDB10(cdb)->cdb_xxx = 0;
    CDB10(cdb)->cdb_lenh = n >> 8;
    CDB10(cdb)->cdb_lenl = n;
    CDB10(cdb)->cdb_ctrl = 0;
    if ((*du->unit.u_go)(du->unit.u_updev, du->unit.u_targ, sdintr,
        &du->dev, &du->xbuf, 0) == 0)
        return;
    /* The hba could not start it: release the bus and fail the request. */
    (*du->unit.u_rel)(du->unit.u_updev);
    sddone(du, EIO);
}

/*
 * Report a failed command.  Return 1 if it is worth trying again.
 */
static int
sderror(struct sdisk *du, int stat)
{
    struct scsi_sense *sn = &du->sense;
    int retry = 0, key;

    if (stat == -1 || (stat & STS_MASK) != STS_CHECKCOND) {
        printf("%s: scsi status %x\n", du->dev.dv_xname, stat);
        return 0;
    }
    stat = scsi_request_sense(du->unit.u_hba, du->unit.u_targ,
        du->unit.u_unit, (caddr_t) sn, sizeof(*sn));
    if (stat == -1 || (stat & STS_MASK) != STS_GOOD) {
        printf("%s: sense failed, status %x\n", du->dev.dv_xname, stat);
        return 0;
    }
    printf("%s: scsi sense class %d, code %d", du->dev.dv_xname,
        SENSE_ECLASS(sn), SENSE_ECODE(sn));
    if (SENSE_ISXSENSE(sn) && XSENSE_ISSTD(sn)) {
        /*
         * Standard extended sense: can examine sense key
         * and (if valid) info.
         */
        key = XSENSE_KEY(sn);
        printf(", key %d", key);
        if (XSENSE_IVALID(sn))
            printf(", blk %d", XSENSE_INFO(sn));
        /* no sense, recovered error or unit attention: try again */
        if (key == 0 || key == 1 || key == 6)
            retry = 1;
    }
    printf("\n");
    return retry;
}

/*
 * A command finished; we are off the target and hba queues.  Try again,
 * move on to the partial sector, or finish the request.
 */
static void
sdintr(struct device *dev, int stat, int resid)
{
    struct sdisk *du = (struct sdisk *) dev;
    struct buf *bp = du->active;
    u_int whole;

    if (bp == 0)
        panic("sdintr");
    if (stat == -1 || (stat & STS_MASK) != STS_GOOD) {
        if (sderror(du, stat) && ++du->errcnt <= SDRETRY) {
            printf("%s: retry %d\n", du->dev.dv_xname, du->errcnt);
            sdsetup(du);
            return;
        }
        sddone(du, EIO);
        return;
    }
    if (resid != 0) {
        printf("%s: short transfer, %d bytes left\n", du->dev.dv_xname,
            resid);
        sddone(du, EIO);
        return;
    }
    whole = bp->b_bcount & ~(SECSIZE - 1);
    if (! du->tailphase && whole != bp->b_bcount) {
        du->tailphase = 1;
        du->errcnt = 0;
        sdsetup(du);
        return;
    }
    if (du->tailphase && (bp->b_flags & B_READ))
        bcopy(du->tail, bp->b_addr + whole, bp->b_bcount - whole);
    sddone(du, 0);
}

void
sdstrategy(struct buf *bp)
{
    struct sdisk *du = &sddrives[sdunit(bp->b_dev)];
    struct diskpart *p;
    long part_size, nblk = btod(bp->b_bcount);
    int s;

    if (! du->alive || sdpart(bp->b_dev) > NPARTITIONS) {
        bp->b_error = ENXIO;
        goto bad;
    }
    p = &du->part[sdpart(bp->b_dev)];
    part_size = p->dp_nsectors >> 1;
    if (bp->b_bcount == 0) {
        bp->b_resid = 0;
        biodone(bp);
        return;
    }
    /*
     * Make sure the transfer is within the partition: return an EOF
     * exactly at its end, or truncate if part of it fits.
     */
    if (bp->b_blkno + nblk > part_size) {
        if (bp->b_blkno == part_size) {
            bp->b_resid = bp->b_bcount;
            biodone(bp);
            return;
        }
        nblk = part_size - bp->b_blkno;
        if (nblk <= 0) {
            bp->b_error = EINVAL;
            goto bad;
        }
        bp->b_bcount = nblk << DEV_BSHIFT;
    }
    bp->b_cylin = p->dp_offset + bp->b_blkno * (DEV_BSIZE / SECSIZE);
    if (! (bp->b_flags & B_READ) && bp->b_cylin == 0) {
        /* Writes to the partition table. */
        bp->b_error = EROFS;
        goto bad;
    }

    s = splbio();
    bp->av_forw = 0;
    if (du->actf)
        du->actl->av_forw = bp;
    else
        du->actf = bp;
    du->actl = bp;
    sdstart(du);
    splx(s);
    return;

bad:
    bp->b_flags |= B_ERROR;
    biodone(bp);
}

/*
 * Read the partition table from sector 0.
 */
static int
sdlabel(dev_t dev)
{
    struct sdisk *du = &sddrives[sdunit(dev)];
    struct buf *bp;
    int error;

    bp = geteblk();
    bp->b_dev = makedev(major(dev), sdunit(dev) << 3 | RAWPART);
    bp->b_blkno = 0;
    bp->b_bcount = DEV_BSIZE;
    bp->b_flags |= B_READ;
    sdstrategy(bp);
    biowait(bp);
    error = geterror(bp);
    if (error == 0) {
        mbr_parse((u_char *) bp->b_addr, du->part);
        du->labelled = 1;
    }
    bp->b_flags |= B_INVAL;
    brelse(bp);
    return error;
}

int
sdopen(dev_t dev, int flag, int mode)
{
    int part = sdpart(dev);
    struct sdisk *du = &sddrives[sdunit(dev)];
    int error;

    if (part > NPARTITIONS || ! du->alive)
        return ENXIO;
    if (! du->labelled) {
        error = sdlabel(dev);
        if (error)
            return error;
    }
    if (part != RAWPART && du->part[part].dp_nsectors == 0)
        return ENXIO;
    du->openpart |= 1 << part;
    return 0;
}

int
sdclose(dev_t dev, int flag, int mode)
{
    struct sdisk *du = &sddrives[sdunit(dev)];

    du->openpart &= ~(1 << sdpart(dev));
    if (du->openpart == 0)
        du->labelled = 0;               /* read the MBR again on next open */
    return 0;
}

/*
 * Partition size in kbytes, 0 if the disk is not open.
 */
daddr_t
sdsize(dev_t dev)
{
    struct sdisk *du = &sddrives[sdunit(dev)];

    if (sdpart(dev) > NPARTITIONS || du->openpart == 0)
        return 0;
    return du->part[sdpart(dev)].dp_nsectors >> 1;
}

int
sdioctl(dev_t dev, u_int cmd, caddr_t addr, int flag)
{
    struct sdisk *du = &sddrives[sdunit(dev)];
    struct diskpart *dp = &du->part[sdpart(dev)];
    int i;

    switch (cmd) {
    case DIOCGETMEDIASIZE:
        *(int *) addr = dp->dp_nsectors >> 1;
        return 0;
    case DIOCGETPART:
        *(struct diskpart *) addr = *dp;
        return 0;
    case DIOCREINIT:
        for (i = 0; i <= NPARTITIONS; i++)
            bflush(makedev(major(dev), sdunit(dev) << 3 | i));
        return sdlabel(dev);
    }
    return EINVAL;
}

#ifdef SDROOT_ENABLED
/*
 * The sdroot service (D85), called before the root is mounted: the root
 * is partition 1 of the first disk whose MBR gives it as a 2.11BSD file
 * system, so that the disk is found behind an AmigaOS drive on a lower
 * SCSI ID too.  The Config puts the root on an sd partition, which gives
 * the major and stays the root when no disk has one.  The reads sleep,
 * so the interrupts are let in, as for the root mount that follows.
 */
void
sdrootattach(int n)
{
    int unit, s;
    dev_t dev;

    s = spl0();
    for (unit = 0; unit < NSD; unit++) {
        if (! sddrives[unit].alive)
            continue;
        dev = makedev(major(rootdev), unit << 3 | 1);
        if (sdopen(dev, 0, 0) != 0)
            continue;
        sdclose(dev, 0, 0);
        if (sddrives[unit].part[1].dp_type == PTYPE_BSDFFS) {
            rootdev = dev;
            printf("sdroot: root on %sa\n", sddrives[unit].dev.dv_xname);
            splx(s);
            return;
        }
    }
    splx(s);
    printf("sdroot: no disk with a 2.11BSD partition 1\n");
}
#endif

/*
 * The disks were attached by the hba probe, which comes first in the
 * Config; report whether this one was found.
 */
static int
sdprobe(void *arg)
{
    struct conf_device *config = arg;
    int unit = config->dev_unit;
    struct sdisk *du = &sddrives[unit];
    static char name[NSD][4];

    if (unit < 0 || unit >= NSD || ! du->alive)
        return 0;
#ifdef UCB_METER
    bcopy(du->dev.dv_xname, name[unit], 4);
    dk_alloc(&du->dkindex, 1, name[unit]);
#else
    (void) name;
#endif
    return 1;
}

struct driver sddriver = {
    "sd", sdprobe,
};
