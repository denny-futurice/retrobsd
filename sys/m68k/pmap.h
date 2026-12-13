/*
 * The 68030 PMMU memory model (D66, D67, D68): separate supervisor and
 * user roots, each process in its own pages.  Included only from
 * <sys/vmmodel.h>.
 *
 * A stub for now: the operations are functions in pmap.c that panic, so
 * that the PMMU configuration (sys/m68k/virt-pmmu) builds.  The model is
 * written in M12.
 */
#ifndef _MACHINE_PMAP_H_
#define _MACHINE_PMAP_H_

#endif /* _MACHINE_PMAP_H_ */
