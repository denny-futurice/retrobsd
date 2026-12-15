/*
 * SCSI disk driver (D82).
 */
#ifndef _MACHINE_SCSI_SD_H_
#define _MACHINE_SCSI_SD_H_

#ifdef KERNEL
struct buf;

int sdopen(dev_t dev, int flag, int mode);
int sdclose(dev_t dev, int flag, int mode);
void sdstrategy(struct buf *bp);
daddr_t sdsize(dev_t dev);
int sdioctl(dev_t dev, u_int cmd, caddr_t addr, int flag);
#endif

#endif /* _MACHINE_SCSI_SD_H_ */
