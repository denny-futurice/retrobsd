/*
 * Copyright (c) 1986 Regents of the University of California.
 * All rights reserved.  The Berkeley software License Agreement
 * specifies the terms and conditions for redistribution.
 */

/*
 * CTL_MACHDEP definitions.
 */
#define CPU_CONSDEV             1       /* dev_t: console terminal device */
#define CPU_ERRMSG              2       /* get error message by errno */
#define CPU_NLIST               3       /* get name address */
#define CPU_KSTACK_FREE         4       /* int: least kernel stack left (D100) */
#define CPU_CLOCK_LATE_MAX      5       /* int: latest clock tick, us (D100) */
#define CPU_MAXID               6       /* number of valid machdep ids */

#ifndef KERNEL
#define CTL_MACHDEP_NAMES { \
    { 0, 0 }, \
    { "console_device", CTLTYPE_STRUCT }, \
    { 0, 0 }, \
    { 0, 0 }, \
    { "kstack_free", CTLTYPE_INT }, \
    { "clock_late_max", CTLTYPE_INT }, \
}
#endif
