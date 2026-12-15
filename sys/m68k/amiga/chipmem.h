/*
 * Chip RAM, the memory the custom chips reach by DMA (D86, E5): a bump
 * allocator from the top down, as NetBSD's chipmem_steal() (amiga/
 * amiga_init.c).  Nothing is freed; the M18 chipset interface (D56)
 * replaces it with a shared allocator.
 */
#ifndef _MACHINE_AMIGA_CHIPMEM_H_
#define _MACHINE_AMIGA_CHIPMEM_H_

/* Chip RAM is at 0; the vectors and AmigaOS's system area below this are not used. */
#define CHIPMEM_LOW     0x1000

void chipmem_init(unsigned long size);
void *chipmem_alloc(unsigned long size, unsigned long align);  /* 0 if none left */
unsigned long chipmem_size(void);
unsigned long chipmem_free(void);

#endif
