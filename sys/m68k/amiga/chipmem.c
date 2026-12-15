/*
 * Chip RAM allocator (D86, E5), see chipmem.h.  The board calls
 * chipmem_init() with the size loadbsd passes in d1.  The 68030 caches
 * are off (D34), so the CPU and the chips see the same memory; when they
 * are turned on, chip RAM must be cache-inhibited.
 */
#include <machine/amiga/chipmem.h>

static unsigned long chip_size, chip_end;

void
chipmem_init(unsigned long size)
{
    chip_size = chip_end = size;
}

/* size bytes aligned to align, a power of 2. */
void *
chipmem_alloc(unsigned long size, unsigned long align)
{
    unsigned long p;

    if (align < 2)
        align = 2;
    if (size > chip_end - CHIPMEM_LOW || chip_end < CHIPMEM_LOW)
        return 0;
    p = (chip_end - size) & ~(align - 1);
    if (p < CHIPMEM_LOW)
        return 0;
    chip_end = p;
    return (void *) p;
}

unsigned long
chipmem_size()
{
    return chip_size;
}

unsigned long
chipmem_free()
{
    return chip_end > CHIPMEM_LOW ? chip_end - CHIPMEM_LOW : 0;
}
