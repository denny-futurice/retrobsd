/*
 * mkkmap - write a keymap compiled from sys/m68k/cons/kmap_*.c as the
 * file loadkmap loads (D95): the struct kmap's bytes, on standard
 * output.  A host program, built once for each map with -DKMAP=kmap_xx.
 */
#include <stdio.h>
#include <sys/kmap.h>

/* Bytes only: the same size, and the same file, on every host. */
typedef char kmap_size_check[sizeof(struct kmap) == KM_LAYERS * KM_NKEYS * 2 + KM_NDEAD * 3 ? 1 : -1];

extern const struct kmap KMAP;

int
main()
{
    if (fwrite(&KMAP, sizeof(KMAP), 1, stdout) != 1 || fflush(stdout) != 0) {
        perror("mkkmap");
        return 1;
    }
    return 0;
}
